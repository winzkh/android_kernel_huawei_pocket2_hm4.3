/*
 * Copyright (c) Hisilicon Technologies Co., Ltd. 2021-2022. All rights reserved.
 *
 * This program is free software and is provided to you under the terms of the
 * GNU General Public License version 2 as published by the Free Software
 * Foundation, and any use by you of this program is subject to the terms
 * of such GNU licence.
 */

#include <linux/bitmap.h>
#include <linux/types.h>

#include "hvgr_regmap.h"

#include "apicmd/hvgr_kmd_defs.h"
#include "hvgr_dm_api.h"
#include "hvgr_mmu_api.h"
#include "mem/hvgr_as.h"
#include "hvgr_mem_api.h"
#include "hvgr_asid_api.h"
#include "hvgr_log_api.h"
#include "hvgr_pm_api.h"
#include "hvgr_datan_api.h"

#include "hvgr_cq_schedule.h"
#include "hvgr_cq_driver_base.h"
#include "hvgr_wq.h"
#include "hvgr_msync.h"
#include "hvgr_softjob.h"
#include "hvgr_cq_queue.h"
#include "hvgr_cq_debug_switch.h"
#include "hvgr_cq.h"
#include "hvgr_assert.h"
#include "hvgr_sch_policy_manager.h"
#include "hvgr_cq_driver_adapt.h"
#include "hvgr_protect_mode.h"
#include "hvgr_hts_api.h"
#include "hvgr_cq_schedule_submit.h"

void hvgr_cq_schedule_channel_all(struct hvgr_device * const gdev, bool sch_switch)
{
	unsigned long flags;
	struct hvgr_cq_dev *gcqctx = NULL;

	gcqctx = &gdev->cq_dev;
	hvgr_info(gdev, HVGR_CQ, "%s in", __func__);

	hvgr_systrace_begin("%s-sync get submit_lock", __func__);
	mutex_lock(&gcqctx->submit_lock);
	hvgr_systrace_end();
	spin_lock_irqsave(&gcqctx->schedule_lock, flags);
	if (sch_switch)
		hvgr_sch_switch_on_request(gdev);
	hvgr_hts_wait_list_in_schedule(gdev, HVGR_SCH_ONLY_INQUQUE);
	if (hvgr_cq_schedule_queue_is_empty(&gdev->cq_dev) || (!gcqctx->submit_allow)) {
		hvgr_info(gdev, HVGR_CQ, "%s pending queue null or sch=%d off, return.\n",
			__func__, gcqctx->submit_allow);
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		mutex_unlock(&gcqctx->submit_lock);
		return;
	}

	if (atomic_cmpxchg(&gcqctx->pm_pwr_flag, 0, 1) == 0) {
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		hvgr_systrace_begin("sync:hvgr_pm_request_gpu, refcount=%d",
			atomic_read(&gcqctx->pm_pwr_flag));
		if (!hvgr_pm_request_gpu(gdev, false)) {
			hvgr_pm_release_gpu(gdev);
			atomic_set(&gcqctx->pm_pwr_flag, 0);
			hvgr_flush_pm_release_work(gcqctx);
			hvgr_err(gdev, HVGR_CQ, "%s power on gpu fail, return.\n", __func__);
			mutex_unlock(&gcqctx->submit_lock);
			hvgr_systrace_end();
			return;
		}
		hvgr_systrace_end();

		hvgr_systrace_begin("sync:hvgr_flush_pm_release_work");
		hvgr_flush_pm_release_work(gcqctx);
		hvgr_systrace_end();
		spin_lock_irqsave(&gdev->cq_dev.schedule_lock, flags);
	}

	hvgr_cq_schedule_channel_start_all(gdev);
	spin_unlock_irqrestore(&gdev->cq_dev.schedule_lock, flags);
	mutex_unlock(&gcqctx->submit_lock);
	hvgr_info(gdev, HVGR_CQ, "%s out", __func__);
}

long hvgr_cq_schedule_submit(struct hvgr_ctx * const ctx, uint32_t queue_id)
{
	unsigned long flags;
	struct hvgr_cq_dev *gcqctx = NULL;
	struct hvgr_cq_ctx *cq_ctx = NULL;
	struct hvgr_pm_pwr *pm_pwr = &ctx->gdev->pm_dev.pm_pwr;

	gcqctx = &ctx->gdev->cq_dev;
	hvgr_info(ctx->gdev, HVGR_SCH, "%s queue_id=%d\n", __func__, queue_id);
	/* Make sure the cq is legal. */
	cq_ctx = hvgr_cq_find_cqctx(ctx, queue_id);
	if (cq_ctx == NULL || cq_ctx->ctx == NULL)
		return -EINVAL;

	hvgr_datan_jobtrace(ctx, JOBTRACE_TYPE_OBJ, KDATAN_JD_DUMP_PT, ctx);
	hvgr_datan_jobtrace(ctx, JOBTRACE_TYPE_OBJ, KDATAN_SET_PUT_IDX, ctx, queue_id,
		hvgr_get_queue_put_index(cq_ctx));



	hvgr_systrace_begin("%s-sync get power_lock", __func__);
	mutex_lock(&pm_pwr->power_lock);
	hvgr_systrace_end();
	/* Here will not add schedule_lock, just make sure quickly submit.
	   It's not very accurate,so we will also submit task continue. */
	if ((hvgr_pm_get_gpu_status(ctx->gdev) == HVGR_PM_GPU_READY) &&
		(cq_ctx->status == CQ_STATUS_RUNNING))
		hvgr_cq_schedule_submit_change_to_hw(cq_ctx);
	mutex_unlock(&pm_pwr->power_lock);

	/* submit_lock make sure power on has done before submit job to hw. */
	hvgr_systrace_begin("%s-sync get submit_lock", __func__);
	mutex_lock(&gcqctx->submit_lock);
	hvgr_systrace_end();
	spin_lock_irqsave(&gcqctx->schedule_lock, flags);

	if (unlikely((cq_ctx->flags & CQ_KMD_CTX_START_SUBMIT) == 0)) {
		hvgr_err(ctx->gdev, HVGR_CQ, "qid(%d) flags=0x%x do not allow to submit\n",
			cq_ctx->queue_id, cq_ctx->flags);
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		mutex_unlock(&gcqctx->submit_lock);
		return -EINVAL;
	}

	if (hvgr_is_cqctx_in_protect_running_queue(cq_ctx)) {
		hvgr_info(ctx->gdev, HVGR_CQ, "%s do not allow in pending list", __func__);
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		mutex_unlock(&gcqctx->submit_lock);
		return 0;
	}

	if (!gcqctx->submit_allow) {
		hvgr_info(ctx->gdev, HVGR_CQ, "%s ctx_%u, qid=%d sch close, status=%u",
			__func__, ctx->id, cq_ctx->queue_id, cq_ctx->status);
		if (cq_ctx->status == CQ_STATUS_IDLE)
			(void)hvgr_cq_schedule_enqueue(gcqctx, cq_ctx);

		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		mutex_unlock(&gcqctx->submit_lock);
		return 0;
	}

#if defined(HVGR_WAITFENCE_LOWPOWER) && HVGR_WAITFENCE_LOWPOWER != 0
	if (hvgr_cq_is_deal_wait_fence(cq_ctx)) {
		hvgr_info(ctx->gdev, HVGR_CQ, "%s now is deal wait fence, not allow submit", __func__);
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		mutex_unlock(&gcqctx->submit_lock);
		return 0;
	}
#endif

	hvgr_systrace_begin("sync:hvgr_pm_request_gpu, refcount=%d", atomic_read(&gcqctx->pm_pwr_flag));
	if (atomic_cmpxchg(&gcqctx->pm_pwr_flag, 0, 1) == 0) {
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		if (!hvgr_pm_request_gpu(ctx->gdev, false)) {
			hvgr_pm_release_gpu(ctx->gdev);
			atomic_set(&gcqctx->pm_pwr_flag, 0);
		}
		/* flush workqueue make sure sched_pm_work completed since when gpu idle
		 * sched_pm_wq will re-queue to sched_pm_wq
		 */
		hvgr_systrace_begin("sync:hvgr_flush_pm_release_work");
		hvgr_flush_pm_release_work(gcqctx);
		hvgr_systrace_end();
		spin_lock_irqsave(&gcqctx->schedule_lock, flags);
	}
	hvgr_systrace_end();


	hvgr_cq_schedule_start(ctx, gcqctx, cq_ctx);
	hvgr_hts_wait_list_in_schedule(ctx->gdev, HVGR_SCH_SUBMIT_ALL);
	hvgr_datan_jobtrace(ctx, JOBTRACE_TYPE_OBJ, KDATAN_TL_SUBMIT_QUEUE, ctx, queue_id);
	spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
	mutex_unlock(&gcqctx->submit_lock);

	return 0;
}

long hvgr_cq_pm_wq_init(struct hvgr_device * const gdev)
{
	struct hvgr_cq_dev * const gcqctx = &gdev->cq_dev;

	atomic_set(&gcqctx->pm_pwr_flag, 0);

#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0))
	gcqctx->sched_pm_release_wq = alloc_workqueue("sched_pm_release_wq",
		WQ_MEM_RECLAIM | WQ_HIGHPRI | WQ_UNBOUND, 1);
	if (gcqctx->sched_pm_release_wq == NULL) {
		hvgr_err(gdev, HVGR_CQ, "alloc workqueue sched_pm_release_wq fail.\n");
		return -1;
	}
	INIT_WORK(&gcqctx->sched_pm_release_work, hvgr_schedule_pm_release_work);
#else
	gcqctx->sched_pm_release_wq = kthread_create_worker(0, "sched_pm_release_wq");
	if (IS_ERR(gcqctx->sched_pm_release_wq)) {
		hvgr_err(gdev, HVGR_CQ, "alloc workqueue sched_pm_release_wq fail.\n");
		return -1;
	}
	sched_set_fifo(gcqctx->sched_pm_release_wq->task);
	kthread_init_work(&gcqctx->sched_pm_release_work, hvgr_schedule_pm_release_work);
#endif
	return 0;
}

long hvgr_cq_pm_wq_term(struct hvgr_device * const gdev)
{
	struct hvgr_cq_dev * const gcqctx = &gdev->cq_dev;

#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0))
	if (gcqctx->sched_pm_release_wq != NULL)
		destroy_workqueue(gcqctx->sched_pm_release_wq);
#else
	if (gcqctx->sched_pm_release_wq != NULL)
		kthread_destroy_worker(gcqctx->sched_pm_release_wq);
#endif

	return 0;
}

#if defined(HVGR_WAITFENCE_LOWPOWER) && HVGR_WAITFENCE_LOWPOWER != 0
#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0))
static void hvgr_schedule_wait_fence_work(struct work_struct *data)
#else
static void hvgr_schedule_wait_fence_work(struct kthread_work *data)
#endif
{
	unsigned long flags;
	uint32_t chn;
	struct hvgr_cq_dev *gcqctx = NULL;
	struct hvgr_cq_ctx *cq_ctx = NULL;
	struct hvgr_device *gdev = container_of(data, struct hvgr_device, cq_dev.wait_fence_wq_work);

	gcqctx = &gdev->cq_dev;

	hvgr_systrace_begin("%s-sync get submit_lock", __func__);
	mutex_lock(&gcqctx->submit_lock);
	hvgr_systrace_end();
	spin_lock_irqsave(&gcqctx->schedule_lock, flags);
	if (hvgr_cq_schedule_queue_is_empty(&gdev->cq_dev) || (!gcqctx->submit_allow)) {
		hvgr_info(gdev, HVGR_CQ, "%s pending queue null or sch=%d off, return.\n",
			__func__, gcqctx->submit_allow);
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		mutex_unlock(&gcqctx->submit_lock);
		return;
	}

	if (atomic_cmpxchg(&gcqctx->pm_pwr_flag, 0, 1) == 0) {
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		hvgr_systrace_begin("sync:hvgr_pm_request_gpu, refcount=%d",
			atomic_read(&gcqctx->pm_pwr_flag));
		if (!hvgr_pm_request_gpu(gdev, false)) {
			hvgr_pm_release_gpu(gdev);
			atomic_set(&gcqctx->pm_pwr_flag, 0);
			mutex_unlock(&gcqctx->submit_lock);
			hvgr_systrace_end();
			return;
		}
		hvgr_systrace_end();
		hvgr_systrace_begin("sync:kthread_or_flush_workqueue");
#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0))
		flush_workqueue(gcqctx->sched_pm_release_wq);
#else
		kthread_flush_worker(gcqctx->sched_pm_release_wq);
#endif
		hvgr_systrace_end();
		spin_lock_irqsave(&gcqctx->schedule_lock, flags);
	}

	if (unlikely(!gcqctx->submit_allow) || unlikely(hvgr_pm_get_gpu_status(gdev) != HVGR_PM_GPU_READY)) {
		spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
		mutex_unlock(&gcqctx->submit_lock);
		return;
	}

	for (chn = 0; chn < CQ_CHANNEL_NUM; chn++) {
		cq_ctx = gcqctx->channel_info[chn].running_queue;
		if ((!gcqctx->channel_info[chn].available) || cq_ctx != NULL)
			continue;

		hvgr_cq_schedule_channel_start_no_check(gdev, chn);
	}
	spin_unlock_irqrestore(&gcqctx->schedule_lock, flags);
	mutex_unlock(&gcqctx->submit_lock);
}

long hvgr_cq_wait_fence_wq_init(struct hvgr_device * const gdev)
{
	struct hvgr_cq_dev * const gcqctx = &gdev->cq_dev;

#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0))
	gcqctx->wait_fence_wq = alloc_workqueue("hvgr_wait_fence", WQ_HIGHPRI | WQ_UNBOUND, 1);
	if (gcqctx->wait_fence_wq == NULL) {
		hvgr_err(gdev, HVGR_CQ, "alloc workqueue hvgr_wait_fence fail.");
		return -1;
	}
	INIT_WORK(&gcqctx->wait_fence_wq_work, hvgr_schedule_wait_fence_work);
#else
	gcqctx->wait_fence_wq = kthread_create_worker(0, "hvgr_wait_fence");
	if (IS_ERR(gcqctx->wait_fence_wq)) {
		hvgr_err(gdev, HVGR_CQ, "alloc workqueue hvgr_wait_fence fail.");
		return -1;
	}
	sched_set_fifo(gcqctx->wait_fence_wq->task);
	kthread_init_work(&gcqctx->wait_fence_wq_work, hvgr_schedule_wait_fence_work);
#endif
	return 0;
}

long hvgr_cq_wait_fence_wq_term(struct hvgr_device * const gdev)
{
	struct hvgr_cq_dev * const gcqctx = &gdev->cq_dev;

#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0))
	if (gcqctx->wait_fence_wq != NULL)
		destroy_workqueue(gcqctx->wait_fence_wq);
#else
	if (gcqctx->wait_fence_wq != NULL)
		kthread_destroy_worker(gcqctx->wait_fence_wq);
#endif

	return 0;
}
#endif

long hvgr_cq_schedule_submit_without_lock(struct hvgr_ctx * const ctx, struct hvgr_cq_ctx *cq_ctx,
	bool is_fence)
{
#if defined(HVGR_WAITFENCE_LOWPOWER) && HVGR_WAITFENCE_LOWPOWER != 0
	struct hvgr_cq_dev *gcqctx = &ctx->gdev->cq_dev;

	hvgr_cq_schedule_enqueue(gcqctx, cq_ctx);
#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0))
	(void)queue_work(gcqctx->wait_fence_wq, &gcqctx->wait_fence_wq_work);
#else
	(void)kthread_queue_work(gcqctx->wait_fence_wq, &gcqctx->wait_fence_wq_work);
#endif
#endif
	return 0;
}