/* SPDX-License-Identifier: GPL-2.0 */
/*
 * lcd_kit_hybrid_control.h
 *
 * head file for hybrid control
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
#ifndef __LCD_KIT_HYBRID_CONTROL_H_
#define __LCD_KIT_HYBRID_CONTROL_H_

#include "dpu_comp_mgr.h"
#include "lcd_kit_hybrid_parse.h"

struct display_hybrid_ctrl {
	// struct dsi_panel *panel;
	struct dpu_composer *dpu_composer;

	struct lcd_kit_hybrid_info hybrid_info;
	/* lock for hybrid mode */
	struct mutex hybrid_lock;
	struct hybrid_sw_ops *display_sw_ops;

	bool skip_frame_commit;
	/* flag for AP aod and set normal to MCU */
	int current_state;

	bool skip_panel_onoff;
	bool hybrid_control_switching;
	/* SR sema */
	struct semaphore sr_wake_sema;

	/* record real func for composer */
	int32_t (*composer_on)(struct composer *comp);
	int32_t (*composer_off)(struct composer *comp, int32_t off_mode);
	int32_t (*composer_present)(struct composer *comp, void *frame);
};

int hybrid_on_switch_mcu(struct display_hybrid_ctrl *display_ctrl);
int hybrid_idle_switch_mcu(struct display_hybrid_ctrl *display_ctrl);
int hybrid_off_switch_mcu(struct display_hybrid_ctrl *display_ctrl);

int hybrid_on_switch_ap(struct display_hybrid_ctrl *display_ctrl);
int hybrid_off_switch_ap(struct display_hybrid_ctrl *display_ctrl);
int hybrid_idle_switch_ap(struct display_hybrid_ctrl *display_ctrl);

int lcd_kit_set_normal(struct display_hybrid_ctrl *display_ctrl);
int hybrid_str_switch_mcu(struct display_hybrid_ctrl *display_ctrl);

#endif
