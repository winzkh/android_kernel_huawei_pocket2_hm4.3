// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_kit_hybrid_aod.c
 *
 * source file for hybrid aod control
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
#include "lcd_kit_hybrid_aod.h"

#include "huawei_ts_kit_hybrid_core.h"
#include "lcd_kit_hybrid_swctrl.h"
#include "lcd_kit_adapt.h"

int lcd_kit_get_active_panel_id(void);

static int alpm_on_light(struct display_hybrid_ctrl *display_ctrl,
			 struct lcd_kit_dsi_panel_cmds *cmds)
{
	return 0;
}

int alpm_on_high_light(struct display_hybrid_ctrl *display_ctrl)
{
	return alpm_on_light(display_ctrl, &display_ctrl->hybrid_info.alpm_on_hl_cmds);
}

int alpm_on_low_light(struct display_hybrid_ctrl *display_ctrl)
{
	return alpm_on_light(display_ctrl, &display_ctrl->hybrid_info.alpm_on_ll_cmds);
}

int alpm_on_middle_light(struct display_hybrid_ctrl *display_ctrl)
{
	return alpm_on_light(display_ctrl, &display_ctrl->hybrid_info.alpm_on_ml_cmds);
}

int alpm_on_hbm_light(struct display_hybrid_ctrl *display_ctrl)
{
	return alpm_on_light(display_ctrl, &display_ctrl->hybrid_info.alpm_on_hbml_cmds);
}

int alpm_on_no_light(struct display_hybrid_ctrl *display_ctrl)
{
	return alpm_on_light(display_ctrl, &display_ctrl->hybrid_info.alpm_on_nl_cmds);
}

int alpm_send_frame(struct display_hybrid_ctrl *display_ctrl)
{
	return 0;
}

int alpm_exit(struct display_hybrid_ctrl *display_ctrl)
{
	return 0;
}

int alpm_enter(struct display_hybrid_ctrl *display_ctrl)
{
	return 0;
}

int hybrid_alpm_on(struct display_hybrid_ctrl *display_ctrl)
{
	return 0;
}
