/*
 * Copyright (c) 2024-2024 HiSilicon Technologies Co., Ltd.
 *
 * This source code is released for free distribution under the terms of the
 * GNU General Public License
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * File Name:    mem_ama_policy.c
 */

#include <linux/kernel.h>
#include <linux/kfifo.h>
#include <linux/nodemask.h>
#include <linux/notifier.h>
#include <linux/seqlock.h>
#include <linux/vmstat.h>
#include <linux/workqueue.h>
#include <platform_include/basicplatform/linux/ipc_rproc.h>
#include <platform_include/basicplatform/linux/ipc_msg.h>
#include "mem_ama_policy.h"

static DEFINE_SEQLOCK(policy_seqlock);
static struct mempolicy ama_policy[NR_AMA_TYPE];

struct mempolicy *get_ama_policy(ama_policy_type type)
{
	unsigned int seq;
	struct mempolicy *pol = NULL;

	if (type >= NR_AMA_TYPE)
		return NULL;

	do {
		seq = read_seqbegin(&policy_seqlock);
		pol = &ama_policy[type];
	} while (read_seqretry(&policy_seqlock, seq));

	return pol;
}

static void ama_v1_policy_init(void)
{
	int i;

	for (i = 0; i < NR_AMA_TYPE; i++) {
		struct mempolicy *pol = &ama_policy[i];

		atomic_set(&pol->refcnt, 1);
		pol->mode = MPOL_PREFERRED;
		/* sometimes need to be MPOL_F_LOCAL */
		pol->flags = MPOL_F_MOF | MPOL_F_MORON;

		nodes_setall(pol->w.cpuset_mems_allowed);

		if (i == AMA_MEDIA || i == AMA_ZRAM)
			pol->v.preferred_node = LOCAL_NODE1;
		else
			pol->v.preferred_node = LOCAL_NODE0;
	}
}

#ifdef CONFIG_MM_AMA_V2
enum ama_policy_state {
	AMA_POLICY_DEFAULT,
	AMA_POLICY_PERF,
	AMA_POLICY_BALANCE,
	NR_AMA_POLICY_STATE,
};

enum ama_policy_action {
	AMA_POLICY_DEFAULT_TO_PERF,
	AMA_POLICY_PERF_TO_DEFAULT,
	AMA_POLICY_DEFAULT_TO_BALANCE,
	AMA_POLICY_BALANCE_TO_DEFAULT,
	NR_AMA_POLICY_ACTION,
};

typedef void (*ama_policy_update)(void);
typedef void (*ama_policy_handler)(void);
struct ama_policy_ops {
	const char *name;
	ama_policy_update update;
	ama_policy_handler handler;
};

static enum ama_policy_state ama_curr_policy_state = AMA_POLICY_DEFAULT;

static const bool ama_policy_state_trans_table[NR_AMA_POLICY_STATE][NR_AMA_POLICY_ACTION] = {
	{true, false, true, false},
	{false, true, false,false},
	{false, false, false, true}
};

static void ama_perf_policy_update(void)
{
	ama_policy[AMA_FILE].v.preferred_node = LOCAL_NODE1;
	ama_policy[AMA_ANON_FG].v.preferred_node = LOCAL_NODE2;
	ama_policy[AMA_ANON_BG].v.preferred_node = LOCAL_NODE2;
	ama_policy[AMA_KALLOC].v.preferred_node = LOCAL_NODE2;
	ama_policy[AMA_MEDIA].v.preferred_node = LOCAL_NODE1;
	ama_curr_policy_state = AMA_POLICY_PERF;
	count_vm_event(AMA_PERF_ENABLE_SUCC);
}

static void ama_balance_policy_update(void)
{
	ama_policy[AMA_FILE].v.preferred_node = LOCAL_NODE1;
	ama_policy[AMA_ANON_FG].v.preferred_node = LOCAL_NODE1;
	ama_policy[AMA_KALLOC].v.preferred_node = LOCAL_NODE1;
	ama_policy[AMA_MEDIA].v.preferred_node = LOCAL_NODE1;
	ama_curr_policy_state = AMA_POLICY_BALANCE;
	count_vm_event(DDR_AC_OVERFLOW_SUCC);
}

static void ama_balance_policy_handler(void)
{
	wake_ama_kworker(LOCAL_NODE0);
}

static void ama_default_policy_update(void)
{
	int i;
	struct mempolicy *pol = NULL;

	for (i = 0; i < NR_AMA_TYPE; i++) {
		pol = &ama_policy[i];

		if (i == AMA_ANON_BG || i == AMA_ZRAM) {
			pol->v.preferred_node = LOCAL_NODE1;
		} else if (i == AMA_BIGBW) {
			pol->v.preferred_node = LOCAL_NODE2;
		} else if (i == AMA_INTERLEAVE) {
			nodes_clear(pol->v.nodes);
			node_set(LOCAL_NODE0, pol->v.nodes);
			node_set(LOCAL_NODE1, pol->v.nodes);
		} else {
			pol->v.preferred_node = LOCAL_NODE0;
		}
	}
	ama_curr_policy_state = AMA_POLICY_DEFAULT;
	count_vm_event(AMA_DEFAULT_POLICY_SUCC);
}

static const struct ama_policy_ops ama_policy_ops[NR_AMA_POLICY_ACTION] = {
	{
		.name = "default_to_perf",
		.update = ama_perf_policy_update,
		.handler = NULL,
	},
	{
		.name = "perf_to_default",
		.update = ama_default_policy_update,
		.handler = NULL,
	},
	{
		.name = "default_to_balance",
		.update = ama_balance_policy_update,
		.handler = ama_balance_policy_handler,
	},
	{
		.name = "balance_to_default",
		.update = ama_default_policy_update,
		.handler = NULL,
	},
};

static void do_ama_policy(enum ama_policy_action action)
{
	if (action >= NR_AMA_POLICY_ACTION)
		return;

	write_seqlock(&policy_seqlock);
	if (!ama_policy_state_trans_table[ama_curr_policy_state][action])
		goto exit;

	if (ama_policy_ops[action].update)
		ama_policy_ops[action].update();
	write_sequnlock(&policy_seqlock);

	if (ama_policy_ops[action].handler)
		ama_policy_ops[action].handler();

	return;
exit:
	write_sequnlock(&policy_seqlock);
	pr_info("can't do action %s\n", ama_policy_ops[action].name);
}

void ama_policy_defaut_to_perf(void)
{
	if (!get_ama_ch24_intlv_en())
		return;

	do_ama_policy(AMA_POLICY_DEFAULT_TO_PERF);
	count_vm_event(AMA_PERF_ENABLE_TOTAL);
}

void ama_policy_perf_to_default(void)
{
	if (!get_ama_ch24_intlv_en())
		return;

	do_ama_policy(AMA_POLICY_PERF_TO_DEFAULT);
	count_vm_event(AMA_PERF_DISABLE_TOTAL);
}

void ama_perf_policy(struct task_struct *tsk)
{
	if (!tsk || !tsk->mm)
		return;

	if (strncmp(tsk->comm, "om.miHoYo.hkrpg", TASK_COMM_LEN))
		return;

	if (!test_and_set_bit(MMF_AMA_PERF, &tsk->mm->flags))
		ama_policy_defaut_to_perf();
}

void ama_defaut_policy(struct mm_struct *mm)
{
	if (!mm)
		return;

	if (test_bit(MMF_AMA_PERF, &mm->flags)) {
		ama_policy_perf_to_default();
		clear_bit(MMF_AMA_PERF, &mm->flags);
	}
}

#define PERF_CTRL_GAME_EXIT  0
#define PERF_CTRL_GAME_START 1

int perf_ctrl_ama_policy_update(void __user *arg)
{
	unsigned int state;

	if (arg == NULL)
		return -EINVAL;

	if (copy_from_user(&state, arg, sizeof(unsigned int))) {
		pr_err("%s: failed to copy_from_user\n", __func__);
		return -EFAULT;
	}

	if (state > PERF_CTRL_GAME_START) {
		pr_err("%s: invalid state %u\n", __func__, state);
		return -EINVAL;
	}

	if (state == PERF_CTRL_GAME_START)
		ama_policy_defaut_to_perf();
	else
		ama_policy_perf_to_default();

	return 0;
}

struct ddr_intr_ipc_msg {
	unsigned int flow_type;
	unsigned int ch;
};

#define DDR_INTR_KFIFO_MAX 32
static DEFINE_KFIFO(ddr_intr_kfifo, struct ddr_intr_ipc_msg, DDR_INTR_KFIFO_MAX);
static struct work_struct ddr_intr_handler_work;
static struct notifier_block ddr_intr_nb;

static int ama_intr_msg_from_ddrxpu(
	struct notifier_block *nb, unsigned long len, void *msg)
{
	if (kfifo_in(&ddr_intr_kfifo, msg, 1) != 1) {
		count_vm_event(DDR_INTR_KFIFO_FULL);
		pr_err("%s: kfifo full\n", __func__);
	}
	queue_work(system_long_wq, &ddr_intr_handler_work);
	return 0;
}

static void ddr_intr_handler(struct work_struct *work)
{
	struct ddr_intr_ipc_msg ipc_msg;

	while(kfifo_out(&ddr_intr_kfifo, &ipc_msg, 1)) {
		if (ipc_msg.flow_type == 1) {
			if (ipc_msg.ch == 0 || ipc_msg.ch == 2) {
				do_ama_policy(AMA_POLICY_DEFAULT_TO_BALANCE);
				count_vm_event(DDR_AC_OVERFLOW_TOTAL);
			} else if (ipc_msg.ch == 1 || ipc_msg.ch == 3) {
				/* do not handle bd ch overflow, just stat */
				count_vm_event(DDR_BD_OVERFLOW_TOTAL);
			}
		} else if (ipc_msg.flow_type == 2) {
			if (ipc_msg.ch == 0 || ipc_msg.ch == 2) {
				do_ama_policy(AMA_POLICY_BALANCE_TO_DEFAULT);
				count_vm_event(DDR_AC_UNDERFLOW_TOTAL);
			} else if (ipc_msg.ch == 1 || ipc_msg.ch == 3) {
				/* do not handle bd ch underflow, just stat */
				count_vm_event(DDR_BD_UNDERFLOW_TOTAL);
			}
		} else {
			pr_err("%s: invalid flow\n", __func__);
		}
	}
}

static void ama_ddr_ipc_register(void)
{
	int ret;

	ddr_intr_nb.next = NULL;
	ddr_intr_nb.notifier_call = ama_intr_msg_from_ddrxpu;

	/* register the rx notify callback */
	ret = RPROC_MONITOR_REGISTER(IPC_DXPU_ACPU_MBX_0, &ddr_intr_nb);
	if (ret)
		pr_err("%s: RPROC_MONITOR_REGISTER failed\n", __func__);
}

static void ama_balance_init(void)
{
	if (!get_ama_ch24_intlv_en())
		return;

	INIT_WORK(&ddr_intr_handler_work, ddr_intr_handler);
	ama_ddr_ipc_register();
}

static void ama_v2_policy_init(void)
{
	int i;
	struct mempolicy *pol = NULL;

	for (i = 0; i < NR_AMA_TYPE; i++) {
		pol = &ama_policy[i];

		atomic_set(&pol->refcnt, 1);
		pol->mode = MPOL_PREFERRED;
		/* sometimes need to be MPOL_F_LOCAL */
		pol->flags = MPOL_F_MOF | MPOL_F_MORON;

		nodes_setall(pol->w.cpuset_mems_allowed);
	}

	ama_default_policy_update();
}
#endif /* CONFIG_MM_AMA_V2 */

void ama_policy_init(void)
{
#ifdef CONFIG_MM_AMA_V2
	if (!get_ama_ch24_intlv_en()) {
		pr_err("%s: ama_ch24_intlv_en %u\n", __func__, get_ama_ch24_intlv_en());
		ama_v1_policy_init();
		return;
	}

	ama_v2_policy_init();
	ama_balance_init();
#else
	ama_v1_policy_init();
#endif
}
