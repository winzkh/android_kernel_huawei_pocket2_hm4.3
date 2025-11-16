/*
 * mem_ama_policy.h
 *
 * Copyright(C) 2024 Hisilicon Technologies Co., Ltd. All rights reserved.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#ifndef __MM_AMA_POLICY_H
#define __MM_AMA_POLICY_H

#include <linux/mempolicy.h>
#include <platform_include/basicplatform/linux/mem_ama.h>

struct mempolicy *get_ama_policy(ama_policy_type type);
void ama_policy_init(void);

#ifdef CONFIG_MM_AMA_V2
void ama_policy_defaut_to_perf(void);
void ama_policy_perf_to_default(void);
#else
static inline void ama_policy_defaut_to_perf(void) {}
static inline void ama_policy_perf_to_default(void) {}
#endif
#endif /* __MM_AMA_POLICY_H */
