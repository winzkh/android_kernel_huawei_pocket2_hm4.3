/* SPDX-License-Identifier: GPL-2.0 */
/*
 * lcd_kit_hybrid_core.h
 *
 * head file for hybrid switch core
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
#ifndef __LCD_KIT_HYBRID_CORE_H_
#define __LCD_KIT_HYBRID_CORE_H_

#include <linux/types.h>

enum hybrid_mode {
	/* AOD enum */
	HYBRID_ALPM_ON_HIGH_LIGHT = 1,
	HYBRID_ALPM_ON_LOW_LIGHT = 3,
	HYBRID_ALPM_ON_MIDDLE_LIGHT = 6,
	HYBRID_ALPM_ON_HBM_LIGHT = 16,
	HYBRID_ALPM_ON_NO_LIGHT = 17,

	HYBRID_ALPM_ENTER = 0,
	HYBRID_ALPM_EXIT = 2,
	HYBRID_ALPM_TE_ON = 11,

	/* lcd on/off enum inner usage */
	HYBRID_LCD_ON = 13,
	HYBRID_LCD_OFF = 14,
	HYBRID_LCD_IDLE = 0,

	/* hybrid ctrl enum */
	HYBRID_OFF_SWITCH_MCU = 7,
	HYBRID_ON_SWITCH_MCU = 8,
	HYBRID_IDLE_SWITCH_MCU = 4,

	HYBRID_OFF_SWITCH_AP = 9,
	HYBRID_ON_SWITCH_AP = 10,
	HYBRID_IDLE_SWITCH_AP = 15,

	HYBRID_ON_SWITCH_STR = 18,
	HYBRID_OFF_SWITCH_STR = 19
};

enum display_state {
	DISPLAY_OFF = 0,
	DISPLAY_ON = 1,
	DISPLAY_AOD = 2,

	AP_DISPLAY_ON = 11,
	AP_DISPLAY_AOD = 12,

	DISPLAY_ON_STR = 21,
	DISPLAY_OFF_STR = 22,
};

/*
 * initialize the lcd hybrid
 * @param panel the display panel to initialize
 */
void lcd_kit_hybrid_init(void);

/*
 * request mipi switch
 * @param value 0 for release, 1 for request.
 */
void hybrid_request_display(int value);

/*
 * check if AP hold display mipi
 * @return true for display at AP, false otherwise.
 */
bool hybrid_control_check(void);

int lcd_kit_get_active_panel_id(void);

struct lcd_kit_common_ops *get_hybrid_common_ops(void);

void lcd_kit_set_aod_panel_state(int panel_id, uint32_t status);

int lcd_kit_hybrid_mode(u32 panel_id, enum hybrid_mode mode);

#endif
