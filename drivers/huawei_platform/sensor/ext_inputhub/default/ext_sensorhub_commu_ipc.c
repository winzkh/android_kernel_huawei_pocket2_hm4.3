/*
 * ext_sensorhub_commu_ipc.c
 *
 * code for ipc communication with sensorhub core
 *
 * Copyright (c) 2024-2024 Huawei Technologies Co., Ltd.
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

#include "ext_sensorhub_commu.h"

#include <linux/syscore_ops.h>
#include <linux/syscalls.h>
#include <linux/delay.h>
#include <uapi/linux/sched/types.h>
#include <linux/pm_wakeup.h>
#include <linux/suspend.h>
#include <linux/spinlock.h>
#include <linux/types.h>
#include <linux/wait.h>
#include <linux/preempt.h>

#include <platform_include/smart/linux/base/ap/protocol.h>
#include <platform_include/smart/linux/iomcu_ipc.h>
#include <huawei_platform/log/hw_log.h>
#include <huawei_platform/log/hwlog_kernel.h>

#include "securec.h"
#include "ext_sensorhub_frame.h"

#define HWLOG_TAG ext_sensorhub_commu_ipc
HWLOG_REGIST();

struct ext_sensorhub_commu_list {
	struct work_struct worker;
	unsigned int trans_cnt;
	unsigned int transid;
	unsigned int read_cnt;
	unsigned char *buffer;
};

/* enum coumm driver */
static struct commu_data *commu_data_tbl[COMMU_DRIVER_COUNT];
static struct ext_sensorhub_commu_list commu_recv_ipc_head;
static struct workqueue_struct *ext_ipc_notifier_wq;
static DEFINE_SPINLOCK(ext_ipc_spin_lock);
static bool ext_mcu_first_ready = true;

static int commu_read_check(struct commu_data *commu_data)
{
	enum commu_driver driver = commu_data->driver;
	if (!commu_data->initialed) {
		pr_err("%s driver:%d commu data not init\n", __func__, driver);
		return -EINVAL;
	}

	 return 0;
}

ssize_t commu_write(struct commu_data *commu_data, unsigned char *buf, size_t len)
{
	int ret;
	struct write_info winfo;

	if ((!commu_data) || (len == 0) || (!buf))
		return -EINVAL;

	mutex_lock(&commu_data->commu_op_lock);
	ret = memset_s(&winfo, sizeof(winfo), 0, sizeof(winfo));
	if (ret != EOK) {
		hwlog_err("commu write memset_s winfo err\n");
		mutex_unlock(&commu_data->commu_op_lock);
		return -EINVAL;
	}

	winfo.tag = TAG_WEAR_COMMU;
	winfo.cmd = CMD_CMN_IPCSHM_REQ;
	winfo.wr_buf = buf;
	winfo.wr_len = len;

	ret = write_customize_cmd(&winfo, NULL, false);
	if (ret < 0) {
		hwlog_err("commu write error, ret is %d!\r\n", ret);
		mutex_unlock(&commu_data->commu_op_lock);
		return ret;
	}
	mutex_unlock(&commu_data->commu_op_lock);

	return 0;
}

static int commu_handle_response(const struct pkt_header *head, enum commu_driver driver)
{
	int ret = -EFAULT;

	unsigned char *data = (unsigned char *)head + sizeof(struct pkt_header);

	ret = decode_frame_resp(data, head->length, driver);
	if (ret < 0)
		hwlog_err("%s driver:%d decode resp error: %d", __func__, driver, ret);

	return ret;
}

static int mcu_sys_ready_callback(const struct pkt_header *head)
{
	struct commu_data *commu_data = get_commu_data(IPC_DRIVER);

	if (((pkt_sys_statuschange_req_t *) head)->status == ST_MINSYSREADY) {
		if (ext_mcu_first_ready == false) {
			pr_err("%s mcu is rebooting, clear init flag", __func__);
			notify_mcu_reboot(commu_data->driver);
		} else {
			pr_err("%s mcu is first ready", __func__);
			ext_mcu_first_ready = false;
		}
	}

	return 0;
}

static void commu_read_worker(struct work_struct *work)
{
	int ret = -EFAULT;
	unsigned long flags = 0;
	struct commu_data *commu_data = get_commu_data(IPC_DRIVER);
	struct ext_sensorhub_commu_list *buf_node = container_of(work,
		struct ext_sensorhub_commu_list, worker);

	if (!buf_node || !buf_node->buffer) {
		hwlog_err("[%s] buf_node->buffer is null\n", __func__);
		goto err;
	}
	if (!commu_data || commu_read_check(commu_data) != 0) {
		hwlog_err("[%s] commu_data is null\n", __func__);
		goto err;
	}

	mutex_lock(&commu_data->commu_op_lock);
	__pm_stay_awake(commu_data->wake_lock);
	spin_lock_irqsave(&ext_ipc_spin_lock, flags);
	commu_recv_ipc_head.trans_cnt--;
	spin_unlock_irqrestore(&ext_ipc_spin_lock, flags);
	if (ext_sensorhub_data_print_get()) {
		hwlog_info("%s buf_node len 0x%x, transid:%d, trans_cnt:%d", __func__,
			buf_node->read_cnt, buf_node->transid,
			commu_recv_ipc_head.trans_cnt);
	}

	ret = decode_frame_resp(buf_node->buffer, buf_node->read_cnt, IPC_DRIVER);
	if (ret < 0)
		hwlog_err("%s decode resp error: %d", __func__, ret);
	mutex_unlock(&commu_data->commu_op_lock);
	__pm_relax(commu_data->wake_lock);

err:
	if (buf_node->buffer)
		kfree(buf_node->buffer);
	if (buf_node)
		kfree(buf_node);
}

static void process_data_in_irq(const struct pkt_header *head)
{
	unsigned long flags = 0;
	static struct ext_sensorhub_commu_list *buf_node = 0;
	unsigned char *data = (unsigned char *)head + sizeof(struct pkt_header);

	if (!head || head->length == 0) {
		pr_err("[%s] head or work handler len is NULL\n", __func__);
		return;
	}

	hwlog_info("%s: tag:%x, cmd:%x, len:0x%x, transid:%d, trans_cnt:%d\n",
		__func__, head->tag, head->cmd, head->length,
		commu_recv_ipc_head.transid, commu_recv_ipc_head.trans_cnt);

	buf_node = kmalloc(sizeof(*buf_node), GFP_ATOMIC);
	if (!buf_node) {
		hwlog_err("%s cannot alloc buf_node->buffer", __func__);
		return;
	}

	buf_node->transid = commu_recv_ipc_head.transid;
	buf_node->read_cnt = head->length;
	buf_node->buffer = kmalloc(buf_node->read_cnt + 1, GFP_ATOMIC);
	if (!buf_node->buffer) {
		kfree(buf_node);
		hwlog_err("%s cannot alloc buf_node->buffer", __func__);
		return;
	}
	if (memcpy_s(buf_node->buffer, buf_node->read_cnt,
			data, buf_node->read_cnt) != EOK) {
		kfree(buf_node->buffer);
		kfree(buf_node);
		hwlog_err("%s cannot copy to idle buffer node", __func__);
		return;
	}

	spin_lock_irqsave(&ext_ipc_spin_lock, flags);
	commu_recv_ipc_head.transid++;
	commu_recv_ipc_head.trans_cnt++;
	spin_unlock_irqrestore(&ext_ipc_spin_lock, flags);
	INIT_WORK(&buf_node->worker, commu_read_worker);
	queue_work(ext_ipc_notifier_wq, &buf_node->worker);
}

int process_data_from_mcu(const struct pkt_header *head)
{
	int ret;
	struct commu_data *commu_data;

	if (!head || head->length == 0) {
		pr_err("[%s] head or work handler len is NULL\n", __func__);
		return -EINVAL;
	}

	commu_data = get_commu_data(IPC_DRIVER);
	if (commu_read_check(commu_data) != 0)
		return -EINVAL;

	if (in_interrupt()) {
		process_data_in_irq(head);
		return 0;
	}

	mutex_lock(&commu_data->commu_op_lock);
	__pm_stay_awake(commu_data->wake_lock);

	hwlog_info("%s: tag:%x, cmd:%x, len:%x\n", __func__,
			head->tag,head->cmd, head->length);

	ret = commu_handle_response(head, commu_data->driver);
	if (ret < 0)
		hwlog_info("handle commu response err no is %d\n", ret);

	mutex_unlock(&commu_data->commu_op_lock);
	__pm_relax(commu_data->wake_lock);

	return 0;
}

static void read_work_init_task(struct commu_data *commu_data)
{
	memset_s(&commu_recv_ipc_head, sizeof(commu_recv_ipc_head), 0, sizeof(commu_recv_ipc_head));
	ext_ipc_notifier_wq = alloc_workqueue("ext_shb_ipc_recv", WQ_HIGHPRI, 0);
	spin_lock_init(&ext_ipc_spin_lock);
}

static bool check_resume_irq(struct commu_data *commu_data)
{
	return false;
}

static void record_commu_wakeup(void)
{
	int i;

	for (i = 0; i < COMMU_DRIVER_COUNT; ++i) {
		if (commu_data_tbl[i] && check_resume_irq(commu_data_tbl[i])) {
			pr_info("will record for dubai");
			notify_commu_wakeup(true, i);
			return;
		}
	}
}

static int record_commu_suspend(void)
{
	return 0;
}

static struct syscore_ops dubai_pm_syscore_ops = {
	.resume = record_commu_wakeup,
	.suspend = record_commu_suspend,
};

int commu_init(struct device *dev, struct commu_data *commu_data)
{
	int ret;

	sema_init(&commu_data->sr_wake_sema, 1);
	commu_data->initialed = true;
	commu_data->commu_direct_mode = 0;
	commu_data->resumed = true;
	pr_info("%s begin", __func__);
	mutex_init(&commu_data->commu_op_lock);
	read_work_init_task(commu_data);

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 4, 0))
	commu_data->wake_lock = wakeup_source_register(NULL, "mcu_commu");
	commu_data->user_wake_lock = wakeup_source_register(NULL, "mcu_user_commu");
#else
	commu_data->wake_lock = wakeup_source_register("mcu_commu");
	commu_data->user_wake_lock = wakeup_source_register("mcu_user_commu");
#endif

	ret = register_mcu_event_notifier(TAG_WEAR_COMMU, CMD_ALL, process_data_from_mcu);
	if (ret < 0 )
		hwlog_err("%sregister mcu data callback fail\n", __func__);

	ret = register_mcu_event_notifier(TAG_SYS, CMD_SYS_STATUSCHANGE_REQ, mcu_sys_ready_callback);
	if (ret < 0 )
		hwlog_err("%sregister mcu system satatus callback fail\n", __func__);

	return ret;
}

void commu_exit(struct commu_data *commu_data)
{
	int ret = 0;

	ret += unregister_mcu_event_notifier(TAG_WEAR_COMMU, CMD_ALL, process_data_from_mcu);
	ret += unregister_mcu_event_notifier(TAG_SYS, CMD_SYS_STATUSCHANGE_REQ, mcu_sys_ready_callback);

	if (ret)
		hwlog_err("%s commu exit unregister error\n", __func__);
}

/* for global init */
void ext_sensorhub_commu_init(void)
{
	int i;

	/* init NULL */
	for (i = 0; i < COMMU_DRIVER_COUNT; ++i)
		commu_data_tbl[i] = NULL;

	register_syscore_ops(&dubai_pm_syscore_ops);
}

/* for global exit */
void ext_sensorhub_commu_exit(void)
{
	unregister_syscore_ops(&dubai_pm_syscore_ops);
}

static void commu_data_ipc_init(struct commu_data *commu_data)
{
	if(!commu_data)
		return;

	commu_data->commu_ops.op_commu_init = NULL;
	commu_data->commu_ops.op_commu_exit = NULL;
	commu_data->commu_ops.op_read_count = NULL;
	commu_data->commu_ops.op_commu_read = NULL;
	commu_data->commu_ops.op_write_count = NULL;
	commu_data->commu_ops.op_commu_write = NULL;
	commu_data->commu_ops.op_commu_rx_irq = NULL;
	commu_data->commu_ops.op_commu_wake_irq = NULL;
	commu_data->commu_ops.op_read_ready = NULL;
	commu_data->commu_ops.op_write_ready = NULL;
	commu_data->driver = IPC_DRIVER;
	commu_data->active_handshake = 1;
}

static bool init_commu_data(enum commu_driver driver)
{
	struct commu_data *commu_data = NULL;

	if (commu_data_tbl[driver])
		return true;

	commu_data = kmalloc(sizeof(*commu_data), GFP_KERNEL);
	if (!commu_data)
		return false;

	commu_data_ipc_init(commu_data);

	commu_data_tbl[driver] = commu_data;
	return true;
}

static void init_commu_driver(void)
{
	static int once;

	if (once)
		return;
	
	once = 1;

	if (!init_commu_data(IPC_DRIVER))
		once = 0;
}

struct commu_data *get_commu_data(enum commu_driver driver)
{
	init_commu_driver();

	return commu_data_tbl[driver];
}