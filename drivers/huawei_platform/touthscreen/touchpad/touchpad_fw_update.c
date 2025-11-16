/*
 * Huawei touchpad fw update driver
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

#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <linux/firmware.h>
#include <linux/hid.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>
#include <linux/fs.h>
#include <linux/syscalls.h>
#include "touchpad_func.h"
#include "touchpad_api.h"
#include "touchpad_tp_ic_update.h"
#include "touchpad_log.h"

struct touchpad_fw_update_data {
	int mcu_status_gpio;
	int chip_type;
	u8 feature_code[FEATURE_CODE_LEN];
	struct delayed_work work;
	struct i2c_client *client;
};

static struct touchpad_fw_update_data *g_tp_update_data = NULL;

static int hid_dev_match(struct device *dev, const void *data)
{
	const struct i2c_client *client = data;
	struct hid_device *hid = to_hid_device(dev);

	return (hid->bus == BUS_I2C) && (hid->driver_data == client);
}

static int check_version(struct hid_device *hdev, const u8 *fw_data, u32 fw_len)
{
	int i;
	int ret;
	struct fw_version mcu_ver;
	struct fw_version pkg_ver;

	ret = touchpad_get_mcu_fw_version(hdev, &mcu_ver);
	if (ret) {
		tp_log_err("get mcu fw version failed, ret: %d\n", ret);
		return ret;
	}
	tp_log_info("mcu fw version: %d.%d.%d.%d\n",
		mcu_ver.version[0], mcu_ver.version[1], mcu_ver.version[2], mcu_ver.version[3]);

	ret = touchpad_get_package_version(fw_data, fw_len, &pkg_ver);
	if (ret) {
		tp_log_err("get package version failed, ret: %d\n", ret);
		return ret;
	}
	tp_log_info("package version: %d.%d.%d.%d\n",
		pkg_ver.version[0], pkg_ver.version[1], pkg_ver.version[2], pkg_ver.version[3]);

#ifdef TOUCHPAD_FACTORY_ENABLE
	for (i = 0; i < HW_FREETOUCH_FW_VERSION_LENTH; i++)
		if (mcu_ver.version[i] != pkg_ver.version[i])
			return 0;
#else
	for (i = 0; i < HW_FREETOUCH_FW_VERSION_LENTH; i++) {
		if (mcu_ver.version[i] > pkg_ver.version[i])
			return -EINVAL;
		else if (mcu_ver.version[i] < pkg_ver.version[i])
			return 0;
	}
#endif

	return -EINVAL;
}

static void update_mcu_firmware(struct hid_device *hdev)
{
	int ret;
	const struct firmware *fw = NULL;
	struct fw_version ver;
	struct i2c_client *client = hdev->driver_data;

	if (!client)
		return;

	ret = request_firmware_direct(&fw, "freetouch_mcu_fw.bin", &client->dev);
	if (ret) {
		tp_log_err("request firmware failed, ret: %d\n", ret);
		return;
	}
	tp_log_info("firmware size: %lld\n", fw->size);

	ret = check_version(hdev, fw->data, fw->size);
	if (ret) {
		tp_log_err("check version failed, ret: %d\n", ret);
		goto err_firmware;
	}

	(void)set_fw_feature_code(g_tp_update_data->feature_code, sizeof(g_tp_update_data->feature_code));

	(void)disable_irq(client->irq);
	ret = touchpad_update_mcu_fw(hdev, fw->data, fw->size, MAIN_BIN, g_tp_update_data->mcu_status_gpio);
	(void)enable_irq(client->irq);
	tp_log_info("firmware update: %d\n", ret);

	/* wait mcu ready */
	msleep(2000);

	(void)touchpad_get_mcu_fw_version(hdev, &ver);
	tp_log_info("version after update: %d.%d.%d.%d\n", ver.version[0], ver.version[1], ver.version[2], ver.version[3]);

err_firmware:
	release_firmware(fw);
}

static void update_tp_ic_firmware(struct i2c_client *client, int chip_type)
{
	int ret;
	const struct firmware *fw = NULL;
	const struct firmware *cfg = NULL;
	const struct tp_ic_update_ops *ops = get_tp_ic_update_ops(chip_type);

	if (!client || !ops || !ops->check_version || !ops->update_fw)
		return;

	tp_log_info("%s enter!\n", __func__);
	ret = request_firmware_direct(&fw, ops->fw_name, &client->dev);
	if (ret) {
		tp_log_err("request firmware failed, name: %s, ret: %d\n", ops->fw_name, ret);
		return;
	}
	tp_log_info("firmware size: %lld\n", fw->size);

	if (ops->cfg_name) {
		ret = request_firmware_direct(&cfg, ops->cfg_name, &client->dev);
		if (ret) {
			tp_log_err("request cfg failed, name: %s, ret: %d\n", ops->cfg_name, ret);
			goto err_firmware;
		}
	}

	(void)disable_irq(client->irq);
	ret = ops->check_version(client, fw->data, fw->size, cfg ? cfg->data : NULL, cfg ? cfg->size : 0);
	if (ret) {
		(void)enable_irq(client->irq);
		tp_log_err("check version failed, ret: %d\n", ret);
		goto err_firmware;
	}
	ret = ops->update_fw(client, fw->data, fw->size, cfg ? cfg->data : NULL, cfg ? cfg->size : 0);
	(void)enable_irq(client->irq);
	tp_log_info("tp ic firmware update: %d\n", ret);

err_firmware:
	release_firmware(cfg);
	release_firmware(fw);
}

static void wait_chip_prod_mount(int timeout)
{
	int wait_time;
	unsigned long old_fs;
	const int schedule_time = 1000;
	const char *chip_prod_partition = "/chip_prod/lost+found";

	old_fs = get_fs();

	for (wait_time = 0; wait_time < timeout; wait_time += schedule_time) {
		if (!ksys_access(chip_prod_partition, 0))
			break;

		msleep(schedule_time);
	}

	set_fs(old_fs);
}

static void touchpad_fw_update(struct work_struct *work)
{
	struct device *dev;
	struct hid_device *hdev;

	tp_log_info("%s enter\n", __func__);

	dev = bus_find_device(&hid_bus_type, NULL, g_tp_update_data->client, hid_dev_match);
	if (dev == NULL) {
		tp_log_err("cannot find hid device\n");
		return;
	}

	/* 600000: Wait for chip_prod image mount complete, timeout 60s */
	wait_chip_prod_mount(60000);

	hdev = to_hid_device(dev);
	tp_log_err("delay 2s before mcu update!\n");
	msleep(2000); // 2000: Wait for 2s until the MCU ready, The MCU maybe processing the nfc work
	update_mcu_firmware(hdev);
	update_tp_ic_firmware(g_tp_update_data->client, g_tp_update_data->chip_type);
}

static int touchpad_fw_update_probe(struct i2c_client *client)
{
	int ret;

	if (client == NULL || g_tp_update_data != NULL)
		return -EINVAL;

	g_tp_update_data = kmalloc(sizeof(struct touchpad_fw_update_data), GFP_KERNEL);
	if (g_tp_update_data == NULL)
		return -ENOMEM;

	/* mcu feature code, distinguish between different projects */
	ret = of_property_read_u8_array(client->dev.of_node, "feature-code",
		g_tp_update_data->feature_code, sizeof(g_tp_update_data->feature_code));
	if (ret) {
		tp_log_err("feature code not provided\n");
		goto err;
	}

	ret = of_property_read_u32(client->dev.of_node, "mcu-status-gpio", &g_tp_update_data->mcu_status_gpio);
	if (ret) {
		tp_log_err("mcu status gpio not provided\n");
		goto err;
	}

	ret = of_property_read_u32(client->dev.of_node, "chip-type", &g_tp_update_data->chip_type);
	if (ret) {
		tp_log_err("chip type not provided\n");
		g_tp_update_data->chip_type = TP_IC_TYPE_UNKNOWN;
	}

	g_tp_update_data->client = client;

	INIT_DELAYED_WORK(&g_tp_update_data->work, touchpad_fw_update);
	queue_delayed_work(system_wq, &g_tp_update_data->work, msecs_to_jiffies(10000)); // 10000: delay 10s
	return 0;

err:
	kfree(g_tp_update_data);
	g_tp_update_data = NULL;
	return ret;
}

static void touchpad_fw_update_remove()
{
	if (g_tp_update_data) {
		kfree(g_tp_update_data);
		g_tp_update_data = NULL;
	}
}

static struct touchpad_func tp_fw_update = {
	.name = "tp_fw_update",
	.type = TOUCHPAD_FW_UPDATE,
	.probe = touchpad_fw_update_probe,
	.remove = touchpad_fw_update_remove,
};

static int __init touchpad_fw_update_init(void)
{
	return touchpad_register_func(&tp_fw_update);
}

static void __exit touchpad_fw_update_exit(void)
{
	touchpad_unregister_func(&tp_fw_update);
}

late_initcall(touchpad_fw_update_init);
module_exit(touchpad_fw_update_exit);

MODULE_AUTHOR("Huawei Technologies Co., Ltd");
MODULE_DESCRIPTION("touchpad module driver");
MODULE_LICENSE("GPL");