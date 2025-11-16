/*
 * hw_smart_usb.c
 *
 * smart usb driver
 *
 * Copyright (c) 2023-2024 Huawei Technologies Co., Ltd.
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
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/err.h>
#include <linux/platform_device.h>
#include <linux/of.h>

#include <scsi/scsi.h>
#include <scsi/scsi_device.h>
#include <scsi/scsi_host.h>

#include "hw_smart_usb.h"

#define SAFE_MODE_STORAGE_NORMAL 0x0
#define SAFE_MODE_STORAGE_READONLY 0x1
#define SAFE_MODE_STORAGE_REJECTED 0x2

static u32 hw_usb_safe_mode;

bool hw_set_usb_safe_mode(u32 safe_mode)
{
	if ((safe_mode != SAFE_MODE_STORAGE_NORMAL) &&
	(safe_mode != SAFE_MODE_STORAGE_READONLY) &&
	(safe_mode != SAFE_MODE_STORAGE_REJECTED))
		return false;

	hw_usb_safe_mode = safe_mode;
	return true;
}

u32 hw_get_usb_safe_mode(void)
{
	return hw_usb_safe_mode;
}

bool check_readonly_status(struct scsi_device *sdev)
{
	struct scsi_device *sdev_tmp = sdev;
	u32 safe_mode;

	if (sdev_tmp->host->hostt->name == NULL)
		return false;

	safe_mode = hw_get_usb_safe_mode();
	smartusb_info("[read only] get safe mode: [%x] succ\n", safe_mode);

	if (safe_mode == SAFE_MODE_STORAGE_READONLY) {
		if (!strcmp(sdev_tmp->host->hostt->name, "usb-storage"))
			return true;
	}

	return false;
}

bool check_storage_rejects_status(void)
{
	u32 safe_mode;

	safe_mode = hw_get_usb_safe_mode();
	smartusb_info("[storage rejects] get safe mode: [%x] succ\n", safe_mode);

	if (safe_mode == SAFE_MODE_STORAGE_REJECTED)
		return true;

	return false;
}

static int smart_usb_probe(struct platform_device *pdev)
{
	int ret;
	u32 safe_mode = 0x0;
	struct device *dev = &pdev->dev;
	struct device_node *np = dev->of_node;

	smartusb_info("smart usb ++\n");
	ret = of_property_read_u32(np, "value", &safe_mode);
	if (ret) {
		smartusb_err("failed to get 'value' resource\n");
		return ret;
	}
	smartusb_info("get smart usb safe mode : [%x] succ\n", safe_mode);

	if (!hw_set_usb_safe_mode(safe_mode))
		smartusb_err("set usb safe mode faile!\n");

	smartusb_info("smart usb --\n");
	return 0;
}

static int smart_usb_remove(struct platform_device *pdev)
{
	smartusb_info("smart usb remove\n");

	return 0;
}

static const struct of_device_id hw_smart_usb_match[] = {
	{ .compatible = "trans,bios_setup_variable" },
	{},
};


static struct platform_driver smart_usb_driver = {
	.probe          = smart_usb_probe,
	.remove         = smart_usb_remove,
	.driver         = {
		.name   = "hw_smart_usb",
		.owner = THIS_MODULE,
		.of_match_table = of_match_ptr(hw_smart_usb_match),
		},
};

static int __init hw_smart_usb_init(void)
{
	return platform_driver_register(&smart_usb_driver);
}

static void __exit hw_smart_usb_exit(void)
{
	platform_driver_unregister(&smart_usb_driver);
}

fs_initcall(hw_smart_usb_init);
module_exit(hw_smart_usb_exit);

MODULE_LICENSE("GPL v2");
MODULE_DESCRIPTION("smart usb module driver");
MODULE_AUTHOR("Hw Technologies Co., Ltd.");
