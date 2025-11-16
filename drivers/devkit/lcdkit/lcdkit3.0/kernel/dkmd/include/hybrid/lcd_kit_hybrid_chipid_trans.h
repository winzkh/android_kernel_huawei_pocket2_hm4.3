/* SPDX-License-Identifier: GPL-2.0 */
/*
 * lcd_kit_hybrid_chipid_trans.h
 *
 * head file for lcd id send to mcu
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
#ifndef LCD_KIT_HYBRID_INFO_H
#define LCD_KIT_HYBRID_INFO_H

/*
 * Init chipid sending work and resource
 */
void lcd_kit_hybrid_chipid_trans_init(void);

/*
 * Start chipid sending work
 */
void lcd_kit_hybrid_chipid_trans_start(void);

#endif

