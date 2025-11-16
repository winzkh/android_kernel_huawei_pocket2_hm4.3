/*
 * watch_low_power_manager.c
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

#include "watch_low_power_manager.h"

#include <linux/kernel.h>
#include <linux/module.h>

#include "ext_sensorhub_commu.h"
#include "ext_sensorhub_inner_cmd.h"
#include "str.h"

/* define commux serivceId and commandId after exit low power state */
#define SERVICE_ID_COMMU_EXIT_LOW_POWER 0x90
#define SERVICE_COMMU_EXIT_LOW_POWER 0x88
#define SENSOR_DATA_MAX 0x03
struct work_struct exit_low_power_notify_worker;

static void handle_exit_low_power_task(struct work_struct *work)
{
	char data[SENSOR_DATA_MAX] = {0, };
	int ret = send_inner_command(SERVICE_ID_COMMU_EXIT_LOW_POWER, SERVICE_COMMU_EXIT_LOW_POWER, data, sizeof(data));
	printk(KERN_INFO "handle exit low power ret =%d", ret);
	return;
}

/* If device need to switch when str state change, devcie can call this interface.
 * When str state change, it will call the device notifier_block callback
 */
int register_watch_low_power_notifier(struct notifier_block *nb)
{
	return register_pm_str_notifier(nb);
}
EXPORT_SYMBOL_GPL(register_watch_low_power_notifier);

/* If device do not need to concern to str state after regsiter, device can call this interface */
int unregister_watch_low_power_notifier(struct notifier_block *nb)
{
	return unregister_pm_str_notifier(nb);
}
EXPORT_SYMBOL_GPL(unregister_watch_low_power_notifier);

bool is_watch_low_power_state(void)
{
	return is_str();
}
EXPORT_SYMBOL_GPL(is_watch_low_power_state);

static int watch_low_power_manager_notify(struct notifier_block __always_unused *nb,
	unsigned long mode,
	void __always_unused *data)
{
	printk(KERN_INFO "receive watch low power manager notify mode =%d\n", mode);
	switch (mode) {
	case WATCH_LOW_POWER_ENTER:
		/* enter str mode */
		printk(KERN_INFO "receive watch low power manager notify enter\n");
		break;
	case WATCH_LOW_POWER_EXIT:
		/* exit str mode */
		printk(KERN_INFO "receive watch low power manager notify exit\n");
		schedule_work(&exit_low_power_notify_worker);
		break;
	default:
		break;
	}

	return 0;
}

/* If the service has high requirements on the execution priority,
*  you can set the priority value.
*  The priority value ranges from 0 to INT_MAX,
*  where INT_MAX indicates the highest priority and 0 indicates the lowest priority (default value).
*/
static struct notifier_block watch_low_power_manager_nb = {
	.notifier_call = watch_low_power_manager_notify,
	.priority = INT_MAX,
};

static int __init watch_low_power_manager_init(void)
{
	int ret = register_watch_low_power_notifier(&watch_low_power_manager_nb);
	printk(KERN_INFO "register low power manager notifer ret = %d\n", ret);
	INIT_WORK(&exit_low_power_notify_worker, handle_exit_low_power_task);
	return 0;
}

static void __exit watch_low_power_manager_exit(void)
{
	int ret = unregister_watch_low_power_notifier(&watch_low_power_manager_nb);
	printk(KERN_INFO "unregister low power manager notifer ret = %d\n", ret);
}

module_init(watch_low_power_manager_init);
module_exit(watch_low_power_manager_exit);