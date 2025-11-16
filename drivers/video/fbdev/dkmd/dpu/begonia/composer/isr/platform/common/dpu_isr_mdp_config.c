/**
 * Copyright (c) Huawei Technologies Co., Ltd. 2023-2024. All rights reserved.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 and
 * only version 2 as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */
#include <linux/ktime.h>
#include <linux/of_irq.h>
#include <linux/kernel.h>
#include "ukmd_listener.h"
#include "dpu_comp_mgr.h"
#include "dpu_isr.h"
#include "dpu_isr_mdp.h"

void dpu_mdp_dacc_async_tx_isr_handler(struct composer_manager *comp_mgr, struct ukmd_isr *isr_ctrl)
{
	void_unused(comp_mgr);
	void_unused(isr_ctrl);
}

void dpu_mdp_dacc_isr_handler(char __iomem *dpu_base, struct ukmd_isr *isr_ctrl)
{
	uint32_t isr2_state = inp32(DPU_GLB_DACC_NS_INT_O_ADDR(dpu_base + DPU_GLB0_OFFSET));
	outp32(DPU_GLB_DACC_NS_INT_O_ADDR(dpu_base + DPU_GLB0_OFFSET), isr2_state);

	dpu_pr_debug("isr2 intr:%#x", isr2_state);

	if ((isr2_state & DPU_DACC_NS_SCENE0) == DPU_DACC_NS_SCENE0) {
		dpu_mdp_dacc_dfr_isr_handler(dpu_base, isr_ctrl);
		dpu_mdp_dacc_ppc_isr_handler(dpu_base, isr_ctrl);
	}
}

void dkmd_mdp_isr_enable(struct composer_manager *comp_mgr)
{
	uint32_t mask = ~0;
	struct ukmd_isr *isr_ctrl = &comp_mgr->mdp_isr_ctrl;
	char __iomem *dpu_base = comp_mgr->dpu_base;

	dpu_pr_info("+");

	if (unlikely(!isr_ctrl)) {
		dpu_pr_err("isr_ctrl is null ptr");
		return;
	}

	if (unlikely(!isr_ctrl->handle_func)) {
		dpu_pr_warn("isr_ctrl->handle_func is null ptr");
		return;
	}

	if (unlikely(isr_ctrl->irq_no <= 0)) {
		dpu_pr_warn("irq_no[%d] is invalid, maybe no need", isr_ctrl->irq_no);
		return;
	}

	/* 1. interrupt mask */
	outp32(DPU_GLB_NS_MDP_TO_GIC_MSK_ADDR(dpu_base + DPU_GLB0_OFFSET), mask);
	outp32(DPU_GLB_WCH0_NS_INT_MSK_ADDR(dpu_base + DPU_GLB0_OFFSET), mask);

	/* 2. enable irq */
	isr_ctrl->handle_func(isr_ctrl, UKMD_ISR_ENABLE);

	/* 3. interrupt clear */
	outp32(DPU_GLB_NS_MDP_TO_GIC_O_ADDR(dpu_base + DPU_GLB0_OFFSET), mask);

	/* 4. interrupt umask */
	dpu_pr_info("unmask 0x%x", isr_ctrl->unmask);
	outp32(DPU_GLB_NS_MDP_TO_GIC_MSK_ADDR(dpu_base + DPU_GLB0_OFFSET), isr_ctrl->unmask);
	set_reg(DPU_GLB_DACC_NS_INT_MSK_ADDR(dpu_base + DPU_GLB0_OFFSET), 0x0, 1, 0);
	outp32(DPU_GLB_WCH0_NS_INT_MSK_ADDR(dpu_base + DPU_GLB0_OFFSET), ~(WCH_FRM_END_INTS));

	dpu_pr_info("-");
}
