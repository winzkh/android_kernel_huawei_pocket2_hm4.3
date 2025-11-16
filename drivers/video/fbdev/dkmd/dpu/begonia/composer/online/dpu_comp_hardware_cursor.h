/**
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2024. All rights reserved.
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

#ifndef DPU_COMP_HARDWARE_CURSOR_H
#define DPU_COMP_HARDWARE_CURSOR_H

#include <linux/types.h>

#define CURSOR_PRIMARY_PANEL_OFFSET 3      /* primary panel reserved interactive regs offset */
#define CURSOR_EXTERNAL_PANEL_OFFSET 4     /* external panel reserved interactive regs offset */

/*
 * coordinate = {v: 2, y: 15, x: 15}, v = 0b11: 2, x/y = {x/y_sign: 1, x/y_abs: 14}
 * a valid coordinate is like: {0b11, 0x0064, 0x400F}, indicate (-15, 100)
 */
uint32_t make_hardware_cursor_coord(int32_t x, int32_t y);

#endif
