/* SPDX-License-Identifier: GPL-2.0 */
/*
 * lcd_kit_hybrid_aod.h
 *
 * head file for aod control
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
#ifndef LCD_KIT_HYBRID_AOD_H
#define LCD_KIT_HYBRID_AOD_H

#include "lcd_kit_hybrid_control.h"

/*
 * go to alpm high backlight mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_on_high_light(struct display_hybrid_ctrl *display_ctrl);

/*
 * go to alpm low backlight mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_on_low_light(struct display_hybrid_ctrl *display_ctrl);

/*
 * go to alpm middle backlight mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_on_middle_light(struct display_hybrid_ctrl *display_ctrl);

/*
 * go to alpm hbm backlight mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_on_hbm_light(struct display_hybrid_ctrl *display_ctrl);

/*
 * go to alpm no backlight mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_on_no_light(struct display_hybrid_ctrl *display_ctrl);

/*
 * change to send frames mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_send_frame(struct display_hybrid_ctrl *display_ctrl);

/*
 * exit aod mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_exit(struct display_hybrid_ctrl *display_ctrl);

/*
 * enter aod mode
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int alpm_enter(struct display_hybrid_ctrl *display_ctrl);

/*
 * set AOD to hybrid(MCU AOD)
 * @param display_ctrl the display control
 * @return >= 0 for success, otherwise fail
 */
int hybrid_alpm_on(struct display_hybrid_ctrl *display_ctrl);

#endif
