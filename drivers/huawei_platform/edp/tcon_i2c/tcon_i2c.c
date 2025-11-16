/**
 * Copyright (c) Huawei Technologies Co., Ltd. 2023-2024. All rights reserved.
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

#include <securec.h>
#include <linux/miscdevice.h>
#include <linux/i2c.h>
#include <linux/fs.h>
#include <linux/ioctl.h>
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/workqueue.h>
#include <linux/syscalls.h>
#include "edp_log.h"
#include "tcon_i2c_upgrade.h"
#include "tcon_i2c.h"

#define LEN_WR_MSG     1
#define LEN_RD_MSG     2
#define READ_REG_LOOP  1000
#define TCON_UPDATE_DELAY_MS 10000
#define WAIT_CHIP_PROD_MS 60000
#define WAIT_FIRMWARE 2000
#define CHECK_VENDOR_ENABLE     true
#define WRITE_DATA_LEN 10
#define WRITE_DATA_HEAD 0x5
#define WRITE_DATA_TAIL 0x1
#define READ_CMD_LEN 6
#define READ_VALUE_LEN 5
#define READ_CMD_HEAD 0x06
#define ADDR_IND 1
#define VAL_IND 5

static struct i2c_client *g_tcon_i2c_client = NULL;
static struct delayed_work g_work;
static struct fw_name_list g_fw_name;

static int tcon_i2c_write_block_without_cmd(struct i2c_client *client, u8 *buf, u32 buf_len)
{
    struct i2c_msg msg[LEN_WR_MSG];

    if (!client || !buf) {
		edp_err("client or buf is null\n");
		return -EINVAL;
	}
	/* flags: 0 is write data, from master to slave */
	msg[0].addr = client->addr;
	msg[0].flags = 0;
	msg[0].buf = buf;
	msg[0].len = buf_len;

	/* i2c_transfer return number of messages transferred */
	if (i2c_transfer(client->adapter, msg, LEN_WR_MSG) != LEN_WR_MSG) {
		edp_err("addr=%x write fail\n", client->addr);
		return -EIO;
	}
	return 0;
}

static int tcon_i2c_read_block_without_cmd(struct i2c_client *client,
	u8 *buf, u32 buf_len)
{
	struct i2c_msg msg;

	if (!client || !buf) {
		edp_err("client or buf is null\n");
		return -EINVAL;
	}

	/* flags: I2C_M_RD is read data, from slave to master */
	msg.addr = client->addr;
	msg.flags = I2C_M_RD;
	msg.buf = buf;
	msg.len = buf_len;

	if (i2c_transfer(client->adapter, &msg, 1) != 1) {
		edp_err("addr=%x read fail\n", client->addr);
		return -EIO;
	}

	return 0;
}

int tcon_i2c_write_block(u8 *value, u32 len)
{
    int ret = 0;

    if (!value) {
        edp_err("value is null\n");
        return -EINVAL;
    }
    ret = tcon_i2c_write_block_without_cmd(g_tcon_i2c_client, value, len);
    if (ret != 0)
        edp_err("edp i2c write fail\n");

    return ret;
}

int tcon_i2c_read_block(u8 *value, u32 value_len)
{
    int ret = 0;

    if (!value) {
        edp_err("value is null\n");
        return -EINVAL;
    }
    ret = tcon_i2c_read_block_without_cmd(g_tcon_i2c_client, value, value_len);
    if (ret != 0)
        edp_err("edp i2c read fail\n");

    return ret;
}

int tcon_i2c_write_addr(unsigned int addr, unsigned int value)
{
    unsigned char data[WRITE_DATA_LEN] = {0};
	int ret = 0;

	/* set data head&tail */
    data[0] = WRITE_DATA_HEAD;
	data[WRITE_DATA_LEN - 1] = WRITE_DATA_TAIL;
    *(unsigned int *)&data[ADDR_IND] = addr;
    *(unsigned int *)&data[VAL_IND] = value;
    ret = tcon_i2c_write_block(data, WRITE_DATA_LEN);
	if (ret != 0)
        edp_err("edp i2c write fail\n");
    udelay(200);
    return ret;
}

unsigned int tcon_i2c_read_addr(unsigned int addr)
{
	unsigned char cmd[READ_CMD_LEN] = { 0x0 };
	unsigned char value[READ_VALUE_LEN] = { 0x0 };
	int i;
	int ret = 0;

	cmd[0] = READ_CMD_HEAD;
	*((unsigned int *)&cmd[ADDR_IND]) = addr;
	cmd[READ_CMD_LEN - 1] = (unsigned char)(cmd[0] + cmd[1] + cmd[2] + cmd[3] + cmd[4]);
	for (i = 0; i < READ_REG_LOOP; i++) {
		ret = tcon_i2c_write_block(cmd, READ_CMD_LEN);
		if (ret < 0) {
			edp_warn("write block failed, try again!\n");
			continue;
		}
		mdelay(5);
		ret = tcon_i2c_read_block(value, READ_VALUE_LEN);
		if (ret < 0) {
			edp_warn("read block failed, try again!\n");
			continue;
		}
		if (value[READ_VALUE_LEN - 1] == (unsigned char)(value[0] + value[1] + value[2] + value[3] + cmd[0]))
			return *(unsigned int *)value;
		mdelay(1);
	}
	edp_err("get failed read %x!\n", addr);
	return 0xBADBEEF;
}

static void wait_chip_prod_mount(int timeout)
{
	int wait_time;
	unsigned long old_fs;
	const int schedule_time = 1000;
	const char *chip_prod_partition = "/chip_prod/etc/firmware";

	old_fs = get_fs();

	for (wait_time = 0; wait_time < timeout; wait_time += schedule_time) {
		if (!ksys_access(chip_prod_partition, 0))
			break;

		msleep(schedule_time);
	}

	set_fs(old_fs);
}

static void edp_tcon_update(struct work_struct *work)
{
	int i = 0;
	const char *fw_name = NULL;
	const struct firmware *fw;
	unsigned char enable_tcon_update = 0;
	uint16_t vendor = 0;
	uint16_t version = 0;
	int ret;

	edp_info("enter\n");
	wait_chip_prod_mount(WAIT_CHIP_PROD_MS);
	msleep(WAIT_FIRMWARE);
	ret = get_tconic_vendor(&vendor, &version);
    if (ret != 0) {
        edp_err("get vendor failed! stop upgrade\n");
		return;
	}

	for (i = 0; i < g_fw_name.count; i++) {
		fw_name = g_fw_name.name_list[i];
		ret = request_firmware(&fw, fw_name, &g_tcon_i2c_client->dev);
		if (ret) {
			edp_err("%s request firmware failed, ret: %d\n", fw_name, ret);
			continue;
		}
		ret = check_bin_valid(fw, vendor, version, CHECK_VENDOR_ENABLE);
		if (ret != 0) {
			edp_warn("upgrade bin %s is invalid, check next bin!\n", fw_name);
			release_firmware(fw);
			continue;
		}
		edp_info("upgrade bin %s is valid, request upgrade!\n", fw_name);
		break;
	}
	if (i >= g_fw_name.count) {
		edp_warn("no vaild bin, can not upgrade\n");
		return;
	}
	ret = update_tconic_fw_request(fw, vendor, version);
	if (ret != 0)
		edp_err("upgrade fail\n");
	else
		edp_info("edp tcon upgarde success!!!\n");
	release_firmware(fw);
}

static int tcon_i2c_probe(struct i2c_client *i2c, const struct i2c_device_id *id)
{
	int ret;
	int i;
	unsigned int enable_tcon_update;
	struct device *dev = &i2c->dev;
    g_tcon_i2c_client = i2c;

	ret = of_property_read_u32(dev->of_node, "enable-tcon-update", &enable_tcon_update);
	if (ret < 0) {
	    edp_warn("parse enable-tcon-update failed\n");
		enable_tcon_update = 0;
	}

	if (!enable_tcon_update) {
		edp_info("edp tcon update %d not support\n", enable_tcon_update);
		return 0;
	}
	g_fw_name.count = of_property_count_strings(dev->of_node, "firmware_name");
	if (g_fw_name.count <= 0) {
		edp_err("firmware_name not to config, can not upgrade!\n");
		return -EINVAL;
	}
	if (g_fw_name.count > TCON_BIN_MAX) {
		edp_warn("count = %d is oversize\n", g_fw_name.count);
		g_fw_name.count = TCON_BIN_MAX;
	}
	ret = of_property_read_string_array(dev->of_node, "firmware_name",
										g_fw_name.name_list, g_fw_name.count);
	if (ret < 0) {
		edp_err("get firmware_name failed, can not upgrade!\n");
		return -EINVAL;
	}
	INIT_DELAYED_WORK(&g_work, edp_tcon_update);
	queue_delayed_work(system_wq, &g_work, msecs_to_jiffies(TCON_UPDATE_DELAY_MS));

    edp_info("edp i2c probe success");

    return 0;
}

static const struct i2c_device_id tcon_i2c_id[] = {
    { "tcon_i2c", 0 },
    {},
};
MODULE_DEVICE_TABLE(i2c, tcon_i2c_id);

static const struct of_device_id tcon_i2c_match[] = {
    { .compatible = "huawei,edp-over-i2c", },
    {},
};

static struct i2c_driver tcon_i2c_driver = {
    .driver = {
        .name           = "edp-over-i2c",
        .owner          = THIS_MODULE,
        .of_match_table = of_match_ptr(tcon_i2c_match),
    },
    .probe  = tcon_i2c_probe,
    .remove = NULL,
    .id_table = tcon_i2c_id,
};

static int __init tcon_i2c_init(void)
{
    int ret;
    ret = i2c_add_driver(&tcon_i2c_driver);
    if (ret != 0)
        edp_err("[eDP]i2c_driver_register failed, %d\n", ret);

    return ret;
}

static void __exit tcon_i2c_exit(void)
{
    i2c_del_driver(&tcon_i2c_driver);
}

late_initcall(tcon_i2c_init);
module_exit(tcon_i2c_exit)