/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2021-2022. All rights reserved.
 * Description: profiling_driver.h
 * Create: 2022-05-17
 */

#ifndef __PROFILING_DRIVER_H
#define __PROFILING_DRIVER_H

#include <linux/types.h>

bool profiling_hwts_profiling_en(void);
bool profiling_hwts_log_en(void);
void profiling_update_hwts_ptr(uint32_t type);

#endif