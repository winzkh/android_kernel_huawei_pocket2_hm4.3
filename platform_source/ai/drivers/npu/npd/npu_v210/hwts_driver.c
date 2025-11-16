/*
 * hwts_driver.c
 *
 * about hwts driver
 *
 * Copyright (c) Huawei Technologies Co., Ltd. 2012-2022. All rights reserved.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 */
#include "hwts_driver.h"
#include <asm/io.h>
#include "npu_hwts_plat.h"
#include "npu_soc_defines.h"
#include "npu_shm.h"
#include "profiling_driver.h"
#include "npu_log.h"
#define ts_bitmap_clr(val, pos) ((val) &= (~(1ULL << (pos))))

void hwts_driver_reset_cq_head(uint16_t cq_idx)
{
	uint16_t cq_tail;
	SOC_NPU_HWTS_HWTS_CQ_CFG2_UNION cq_cfg = { 0 };
	SOC_NPU_HWTS_HWTS_CQ_DB_UNION cq_db = { 0 };
	uint64_t hwts_base_addr = npu_hwts_get_base_addr();

	cond_return_void(hwts_base_addr == 0ULL, "hwts_base_addr is NULL\n");

	cq_cfg.value = readl((const volatile void *)(uintptr_t)SOC_NPU_HWTS_HWTS_CQ_CFG2_ADDR(hwts_base_addr, cq_idx));
	cq_tail = cq_cfg.reg.cq_tail;

	cq_db.value = readl((const volatile void *)(uintptr_t)SOC_NPU_HWTS_HWTS_CQ_DB_ADDR(hwts_base_addr, cq_idx));
	cq_db.reg.cq_head = cq_tail;
	writel(cq_db.value, (volatile void *)(uintptr_t)SOC_NPU_HWTS_HWTS_CQ_DB_ADDR(hwts_base_addr, cq_idx));
}

void hwts_driver_clear_channel_sq_en(uint16_t channel_id)
{
	uint32_t reg_val;
	uint64_t hwts_base_addr = npu_hwts_get_base_addr();

	cond_return_void(hwts_base_addr == 0ULL, "hwts_base_addr is NULL\n");

	reg_val = readl((uintptr_t)SOC_NPU_HWTS_HWTS_SQ_CFG5_ADDR(hwts_base_addr, channel_id));
	ts_bitmap_clr(reg_val, SOC_NPU_HWTS_HWTS_SQ_CFG5_sq_en_START);
	writel(reg_val, (uintptr_t)SOC_NPU_HWTS_HWTS_SQ_CFG5_ADDR(hwts_base_addr, channel_id));
}

void hwts_driver_hwts_task_terminate(uint16_t rtsq)
{
	SOC_NPU_HWTS_HWTS_TASK_CTRL0_UNION task_ctrl = { 0 };
	uint64_t hwts_base = npu_hwts_get_base_addr();

	cond_return_void(hwts_base == 0ULL, "hwts_base is NULL\n");

	task_ctrl.reg.task_terminate = 0x1;
	writel(task_ctrl.value, (volatile void *)(uintptr_t)SOC_NPU_HWTS_HWTS_TASK_CTRL0_ADDR(hwts_base, rtsq));
	npu_drv_warn("write hwts task ctrl:value:0x%x", task_ctrl.value);
}
#ifdef CONFIG_NPU_SWTS
void hwts_driver_reset_event_table(uint16_t event_id)
{
	uint64_t hwts_base_addr = npu_hwts_get_base_addr();

	cond_return_void(hwts_base_addr == 0ULL, "hwts_base_addr is NULL\n");

	writel(0, SOC_NPU_HWTS_HWTS_EVENT_TABLE_ADDR(hwts_base_addr, event_id));
	return;
}

void hwts_driver_start_exec_swap_buff_cfg(struct hwts_sq_cq *sqcq_info, uint16_t channel_id)
{
	struct npu_hwts_static_swap_buff* swap_buff =
		(struct npu_hwts_static_swap_buff *)get_shm_virt_addr(0, NPU_SWAP_BUFF_MEM) + channel_id;
	npu_drv_debug("swap_buff channel_id %u", channel_id);

	/* sq base addr */
	swap_buff->sq_base_addr0.reg.sq_base_addr_l = sqcq_info->schedule_sq.base_addr & UINT32_MAX;
	swap_buff->sq_base_addr1.reg.sq_base_addr_h = (sqcq_info->schedule_sq.base_addr >> 32) & MAX_UINT16_NUM;
	swap_buff->sq_base_addr1.reg.sq_base_addr_is_virtual = 0;
	/* sq cfg */
	swap_buff->sq_cfg0.reg.sq_smmu_substream_id =  sqcq_info->smmu_substream_id;
	swap_buff->sq_cfg1.reg.sq_cqid = channel_id;
	swap_buff->sq_cfg1.reg.sq_sdma_poolid = 0;
	swap_buff->sq_cfg1.reg.sq_vec_poolid = 0;
	swap_buff->sq_cfg1.reg.sq_vec_poolid = 0;
	swap_buff->sq_cfg1.reg.sq_aic_poolid = 0;
	swap_buff->sq_cfg1.reg.sq_log_en = 0;
	swap_buff->sq_cfg1.reg.sq_pct_en = 0;
	swap_buff->sq_cfg1.reg.sq_profile_en = 0;
	swap_buff->sq_cfg1.reg.sq_ban_wr_cqe = 0;
	swap_buff->sq_cfg1.reg.sq_smmu_two_stage_en = 0;
	swap_buff->sq_cfg3.reg.sq_length = sqcq_info->schedule_sq.length;
	/* cq cfg  */
	swap_buff->cq_base_addr0.reg.cq_base_addr_l = (uint32_t)(sqcq_info->schedule_cq.base_addr & UINT32_MAX);
	swap_buff->cq_base_addr1.reg.cq_base_addr_h = (sqcq_info->schedule_cq.base_addr >> 32) & UINT32_MAX;
	swap_buff->cq_base_addr1.reg.cq_base_addr_is_virtual = 0;
	swap_buff->cq_cfg0.reg.cq_length = HWTS_CQ_LENGTH;

	npu_drv_warn("sq_base_addr 0x%lx 0x%lx, cfg0 0x%lx, cfg1 0x%lx, cfg3 0x%lx "
		"cq_base_addr 0x%lx 0x%lx, cfg0 0x%lx",
		swap_buff->sq_base_addr0.value, swap_buff->sq_base_addr1.value,
		swap_buff->sq_cfg0.value, swap_buff->sq_cfg1.value, swap_buff->sq_cfg3.value,
		swap_buff->cq_base_addr0.value, swap_buff->cq_base_addr1.value,
		swap_buff->cq_cfg0.value);
}

void hwts_driver_start_exec_write_sq_dynamic_info(struct hwts_sq_cq *sqcq_info, uint16_t channel_id)
{
	npu_drv_info("begin hwts_driver_start_exec_write_sq_dynamic_info");
	uint64_t hwts_base_addr = npu_hwts_get_base_addr();

	cond_return_void(hwts_base_addr == 0ULL, "hwts_base_addr is NULL\n");
	npu_drv_info("get hwts base addr end");
	SOC_NPU_HWTS_HWTS_SQ_CFG6_UNION sq_cfg6;
	sq_cfg6.reg.sq_host_id = SOC_MID_NPU_HWTS_LITE;
	writel(sq_cfg6.value, SOC_NPU_HWTS_HWTS_SQ_CFG6_ADDR(hwts_base_addr, channel_id));

	SOC_NPU_HWTS_HWTS_SQ_CFG4_UNION sq_cfg4;
	sq_cfg4.reg.sq_head = 0;
	writel(sq_cfg4.value, SOC_NPU_HWTS_HWTS_SQ_CFG4_ADDR(hwts_base_addr, channel_id));

	SOC_NPU_HWTS_HWTS_SQ_DB_UNION sq_db;
	sq_db.reg.sq_tail = 0;
	writel(sq_db.value, SOC_NPU_HWTS_HWTS_SQ_DB_ADDR(hwts_base_addr, channel_id));

	SOC_NPU_HWTS_HWTS_SQ_CFG5_UNION sq_cfg5;
	sq_cfg5.reg.sq_priority = sqcq_info->priority;
	sq_cfg5.reg.sq_en = 1;
	writel(sq_cfg5.value, SOC_NPU_HWTS_HWTS_SQ_CFG5_ADDR(hwts_base_addr, channel_id));
	npu_drv_info("end hwts_driver_start_exec_write_sq_dynamic_info");
}

void hwts_driver_start_exec_dfx_cfg(struct hwts_sq_cq *sqcq_info, uint16_t channel_id)
{
	struct npu_hwts_static_swap_buff* swap_buff =
		(struct npu_hwts_static_swap_buff *)get_shm_virt_addr(0, NPU_SWAP_BUFF_MEM) + channel_id;
	if (swap_buff == NULL) {
		npu_drv_err("swap_buff is NULL!");
		return;
	}
	npu_drv_warn("prof_en = %u", sqcq_info->prof_en);
	if (profiling_hwts_log_en() && sqcq_info->prof_en == true)
		swap_buff->sq_cfg1.reg.sq_log_en = 1;
	else
		swap_buff->sq_cfg1.reg.sq_log_en = 0;

	if (profiling_hwts_profiling_en() && sqcq_info->prof_en == true)
		swap_buff->sq_cfg1.reg.sq_profile_en = 1;
	else
		swap_buff->sq_cfg1.reg.sq_profile_en = 0;
}

void hwts_driver_start_exec_enable_sq_db(struct hwts_sq_cq *sqcq_info, uint16_t channel_id)
{
	npu_drv_info("enter hwts_driver_start_exec_enable_sq_db");
	uint64_t hwts_base_addr = npu_hwts_get_base_addr();

	cond_return_void(hwts_base_addr == 0ULL, "hwts_base_addr is NULL\n");
	npu_drv_info("get hwts base addr end");

	SOC_NPU_HWTS_HWTS_SQ_DB_UNION sq_db;
	sq_db.reg.sq_tail = sqcq_info->schedule_sq.tail;
	npu_drv_info("addr 0x%pK, channel id %d, sq_tail %d",
		SOC_NPU_HWTS_HWTS_SQ_DB_ADDR(hwts_base_addr, channel_id), channel_id, sqcq_info->schedule_sq.tail);

	npu_drv_info("begin wrtie");
	writel(sq_db.value, SOC_NPU_HWTS_HWTS_SQ_DB_ADDR(hwts_base_addr, channel_id));
	npu_drv_info("end wrtie");

	npu_drv_info("begin read");
	npu_drv_info("sq_db val 0x%lx", readl(SOC_NPU_HWTS_HWTS_SQ_DB_ADDR(hwts_base_addr, channel_id)));
	npu_drv_info("end read");
}

void hwts_driver_schedule_sq(struct hwts_sq_cq *sqcq_info, uint16_t channel_id)
{
	npu_drv_info("channel_id=%u, sq id=%u, cq id=%u, priority=0x%u, prof_en=%u",
		channel_id, sqcq_info->schedule_sq.id, sqcq_info->schedule_cq.id, sqcq_info->priority, sqcq_info->prof_en);
	npu_drv_info("sq head=%u, sq tail=%u, cq head=%u, cq tail=0x%u",
		sqcq_info->schedule_sq.head, sqcq_info->schedule_sq.tail, sqcq_info->schedule_cq.head, sqcq_info->schedule_cq.tail);

	/* step 1. write hwts sq static info into DDR */
	hwts_driver_start_exec_swap_buff_cfg(sqcq_info, channel_id);

	/* step 2. write hwts sq dynamic info into register */
	hwts_driver_start_exec_write_sq_dynamic_info(sqcq_info, channel_id);

	/* step 3. configure sq secure attribute */
	/* step 4. configure the CQ information corresponding to the SQ */
	/* step 5. configure aic pool information corresponding to the SQ */
	/* step 6. configure aiv pool information corresponding to the SQ */
	/* step 7. configure SDMA pool information corresponding to the SQ */
	/* step 8. configure HWTS inturrupt reporting */
	/* stpe 9. configure DFX information corresponding to the SQ */
	/* stpe 10. configure DFX information corresponding to the SQ */
	hwts_driver_start_exec_dfx_cfg(sqcq_info, channel_id);

	/* step 11. fill SQE */
	/* step 12. enable SQ doorbell */
	hwts_driver_start_exec_enable_sq_db(sqcq_info, channel_id);
}

int hwts_driver_cancel_exec(struct hwts_sq_cq *model_sq_cq)
{
	SOC_NPU_HWTS_HWTS_SQ_CFG5_UNION sq_cfg5 = { 0 };
	SOC_NPU_HWTS_HWTS_TASK_CTRL0_UNION task_ctrl = { 0 };
	uint16_t acsq_id;
	int ret = 0;

	npu_drv_warn("hwts cancel, model_id = %u channel_id = %u priority = %u",
		model_sq_cq->model_id, model_sq_cq->channel_id, model_sq_cq->priority);
	cond_return_error(model_sq_cq->channel_id == NULL, -1,
		"channel is null, channel id: %u", model_sq_cq->channel_id);

	uint64_t hwts_base = npu_hwts_get_base_addr();

	cond_return_error(hwts_base == 0ULL, -1, "hwts_base is NULL\n");

	/* check sq en */
	sq_cfg5.value =
		readl((const volatile void *)(uintptr_t)SOC_NPU_HWTS_HWTS_SQ_CFG5_ADDR(
		hwts_base, model_sq_cq->channel_id));
	if (sq_cfg5.reg.sq_en == 0) {
		npu_drv_warn("sq_en is NULL! No Task required to be canceled");
		return 0;
	}

	/* 1.0 send task kill */
	task_ctrl.reg.task_kill = 0x1;

	writel(task_ctrl.value,
		(volatile void *)(uintptr_t)SOC_NPU_HWTS_HWTS_TASK_CTRL0_ADDR(hwts_base,
		model_sq_cq->channel_id));
	npu_drv_warn("hwts task ctrl: read value:0x%x", task_ctrl.value);
	task_ctrl.reg.task_kill = 0x0;

	acsq_id = hwts_get_acsq_id_by_rtsq_id(model_sq_cq->channel_id);
	if (acsq_id != MAX_UINT16_NUM) {
		ret = npu_hwts_cancel_swapped_in_task(acsq_id);
	} else {
		npu_drv_warn("this sq is not swapped");
	}
	/* 1.3.1 stop sq */
	sq_cfg5.reg.sq_en = 0;

	writel(sq_cfg5.value,
		(volatile void *)(uintptr_t)SOC_NPU_HWTS_HWTS_SQ_CFG5_ADDR(hwts_base,
		model_sq_cq->channel_id));

	/* 1.3.2  send terminate task */
	hwts_driver_hwts_task_terminate(model_sq_cq->channel_id);

	return 0;
}
#endif