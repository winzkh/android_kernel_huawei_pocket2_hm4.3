/*
 * watch_low_power_manager.h
 *
 *
 * Copyright (c) Huawei Technologies Co., Ltd. 2016-2024. All rights reserved.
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

#ifndef WATCH_LOW_POWER_MANAGER_H
#define WATCH_LOW_POWER_MANAGER_H

#include <linux/notifier.h>
#define WATCH_LOW_POWER_ENTER 1  /* enter str state */
#define WATCH_LOW_POWER_EXIT 0  /* exit str state */

/* If device need to switch when str state change, devcie can call this interface.
 * When str state change, it will call the device notifier_block callback
 */
int register_watch_low_power_notifier(struct notifier_block *nb);

/* If device do not need to concern to str state after regsiter, device can call this interface */
int unregister_watch_low_power_notifier(struct notifier_block *nb);

/* identify the devie power state */
bool is_watch_low_power_state(void);
#endif // WATCH_LOW_POWER_MANAGER_H