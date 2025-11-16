/*
 * echub_log.c
 *
 * echub log interface
 *
 * Copyright (c) 2023-2023 Huawei Technologies Co., Ltd.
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

#include <linux/fs.h>
#include <linux/init.h>
#include <linux/delay.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/of.h>
#include <linux/i2c.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include "../echub.h"
#include "../echub_i2c.h"

/* config for KLV */
#define ECLOG_DUMP_SIZE            256
#define ECLOG_DUMP_CMD             0xdb01
#define ECLOG_DUMP_START_ADDR      0x2000
#define ECLOG_DUMP_TIMES           64
#define ECLOG_CMD_TYPE             1
#define ECLOG_OUTPUT_SIZE          (128 * 1024)

/* config for Harden and later  product */
#define ECLOG_QUERY_DATA_SIZE      253
#define ECLOG_SHUTDOWN_DATA_SIZE   128
#define ECLOG_QUERY_CMD            0x02b7
#define ECLOG_QUERY_SHUTDOWN_CODE  0x02b8
#define ECLOG_LOG_TYPE_SHUTDOWN    0x00
#define ECLOG_LOG_TYPE_TRACE       0x02
#define ECLOG_LOG_TYPE_FP          0x03
#define ECLOG_LOG_TYPE_CRITICAL    0x05
#define ECLOG_LOG_TYPE_FLASH       0x06
#define ECLOG_LOG_TYPE_PD          0x07

#define EC_SHUTDOWN_DUMP_TIMES     8
#define EC_FP_LOG_DUMP_TIMES       48
#define EC_CRITICAL_DUMP_TIMES     32

#define ECLOG_ONE_LINE_BYTES       16

#define EC_MAIN_VERSION_CMD        0x0681
#define EC_SUB_VERSION_CMD         0x0691
#define EC_VERSION_SIZE            0x05
#define EC_VERSION_OUTPUT_SIZE     0x0E

#define upper_byte(n) ((u8)(((u16)(n)) >> 8))
#define lower_byte(n) ((u8)(u16)(n))

typedef struct {
	char *name;
	int (*get_log)(struct seq_file *m, void *v);
} ec_log_t;

static int g_eclog_cmd_type = 0;

static int query_echub_log(struct i2c_client *client, u8 *buf, int size, int index)
{
	u8 write_buf[4] = {0}; /* echub log query cmd, 4 byte */
	u16 query_addr = ECLOG_DUMP_START_ADDR + index * ECLOG_DUMP_SIZE;

	if (!buf || size != ECLOG_DUMP_SIZE) {
		echub_err("%s, query echub log failed\n", __func__);
		return -EFAULT;
	}

	write_buf[0] = upper_byte(ECLOG_DUMP_CMD);
	write_buf[1] = lower_byte(ECLOG_DUMP_CMD);
	write_buf[2] = upper_byte(query_addr);
	write_buf[3] = lower_byte(query_addr);

	struct i2c_msg msgs[] = {
		{
			.addr = client->addr,
			.buf = write_buf,
			.len = sizeof(write_buf),
			.flags = 0,
		}, {
			.addr = client->addr,
			.buf = buf,
			.len = size,
			.flags = I2C_M_RD,
		}
	};

	if (i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs)) != ARRAY_SIZE(msgs)) {
		echub_err("%s, transfer data failed\n", __func__);
		return -EIO;
	}
	return 0;
}

static inline int get_log_dump_times(u8 log_type)
{
	switch (log_type) {
		case ECLOG_LOG_TYPE_TRACE:
		case ECLOG_LOG_TYPE_FLASH:
			return ECLOG_DUMP_TIMES + 1;
		case ECLOG_LOG_TYPE_CRITICAL:
			return EC_CRITICAL_DUMP_TIMES + 1;
		case ECLOG_LOG_TYPE_FP:
			return EC_FP_LOG_DUMP_TIMES + 1;
		case ECLOG_LOG_TYPE_PD:
			return 1;
		case ECLOG_LOG_TYPE_SHUTDOWN:
			return EC_SHUTDOWN_DUMP_TIMES + 1;
		default:
			break;
	}
	return 0;
}

static int get_ec_log_info(struct seq_file *m, u8 log_type)
{
	u8 log_buf[ECLOG_DUMP_SIZE] = {0};
	char *buffer = NULL;
	size_t size;
	int ret;
	int cmd = ECLOG_QUERY_CMD;
	int dump_size = ECLOG_QUERY_DATA_SIZE;
	int dump_times;
	u8 write_buf[2] = {log_type, 0};
	struct echub_i2c_dev *echub_dev = (struct echub_i2c_dev *)m->private;

	if (!echub_dev || !echub_dev->transfer_func) {
		echub_err("%s, invalid value\n", __func__);
		return -EINVAL;
	}

	size = seq_get_buf(m, &buffer);
	if (size < ECLOG_OUTPUT_SIZE) {
		seq_commit(m, -1);
		return 0;
	}

	dump_times = get_log_dump_times(log_type);
	if (log_type == ECLOG_LOG_TYPE_SHUTDOWN) {
		cmd = ECLOG_QUERY_SHUTDOWN_CODE;
		dump_size = ECLOG_SHUTDOWN_DATA_SIZE;
	}

	for (int i = 0; i < dump_times; i++) {
		write_buf[1] = i;
		ret = echub_dev->transfer_func(echub_dev, cmd, write_buf, 2, log_buf, dump_size);
		if (ret) {
			echub_err("%s, query_echub_log failed: %d\n", __func__, ret);
			break;
		}
		seq_hex_dump(m, "", DUMP_PREFIX_NONE, ECLOG_ONE_LINE_BYTES, 1, log_buf, dump_size, 0);
	}
	return ret;
}

static int echub_get_trace_log(struct seq_file *m, void *v)
{
	struct echub_i2c_dev *echub_dev = (struct echub_i2c_dev *)m->private;
	u8 log_buf[ECLOG_DUMP_SIZE] = {0};
	char *buffer = NULL;
	size_t size;
	int ret;

	if (!echub_dev) {
		echub_err("%s, invalid value\n", __func__);
		return -EINVAL;
	}

	size = seq_get_buf(m, &buffer);
	if (size < ECLOG_OUTPUT_SIZE) {
		seq_commit(m, -1);
		return 0;
	}

	if (g_eclog_cmd_type) {
		for (int i = 0; i < ECLOG_DUMP_TIMES; i++) {
			ret = query_echub_log(echub_dev->client, log_buf, ECLOG_DUMP_SIZE, i);
			if (ret) {
				echub_err("%s, query_echub_log failed: %d\n", __func__, ret);
				break;
			}
			seq_hex_dump(m, "", DUMP_PREFIX_NONE, ECLOG_ONE_LINE_BYTES * 2, 1, log_buf, ECLOG_DUMP_SIZE, 0);
		}
	} else {
		ret = get_ec_log_info(m, ECLOG_LOG_TYPE_TRACE);
	}

	return ret;
}

static int get_ec_trace_log(struct seq_file *m, void *v)
{
	int ret = get_ec_log_info(m, ECLOG_LOG_TYPE_TRACE);
	if (ret) {
		echub_err("%s, query ec trace log failed: %d\n", __func__, ret);
	}

	return ret;
}

static int get_ec_flash_log(struct seq_file *m, void *v)
{
	int ret = get_ec_log_info(m, ECLOG_LOG_TYPE_FLASH);
	if (ret) {
		echub_err("%s, query ecflash log failed: %d\n", __func__, ret);
	}

	return ret;
}

static int get_ec_critical_log(struct seq_file *m, void *v)
{
	int ret = get_ec_log_info(m, ECLOG_LOG_TYPE_CRITICAL);
	if (ret) {
		echub_err("%s, query ec critical log failed: %d\n", __func__, ret);
	}

	return ret;
}

static int get_ec_fp_log(struct seq_file *m, void *v)
{
	int ret = get_ec_log_info(m, ECLOG_LOG_TYPE_FP);
	if (ret) {
		echub_err("%s, query ec fp log failed: %d\n", __func__, ret);
	}

	return ret;
}

static int get_ec_pd_log(struct seq_file *m, void *v)
{
	int ret = get_ec_log_info(m, ECLOG_LOG_TYPE_PD);
	if (ret) {
		echub_err("%s, query ec pd log failed: %d\n", __func__, ret);
	}

	return ret;
}

static int get_ec_shutdowncause_log(struct seq_file *m, void *v)
{
	int ret = get_ec_log_info(m, ECLOG_LOG_TYPE_SHUTDOWN);
	if (ret) {
		echub_err("%s, query ec shutdown cause log failed: %d\n", __func__, ret);
	}

	return ret;
}

static int get_ec_version(struct seq_file *m, void *v)
{
	u8 main_version_buf[EC_VERSION_SIZE + 1] = {0};
	u8 sub_version_buf[EC_VERSION_SIZE + 1] = {0};
	char *buffer = NULL;
	size_t size;
	int ret;
	struct echub_i2c_dev *echub_dev = (struct echub_i2c_dev *)m->private;

	if (!echub_dev || !echub_dev->transfer_func) {
		echub_err("%s, invalid value\n", __func__);
		return -EINVAL;
	}

	size = seq_get_buf(m, &buffer);
	if (size < EC_VERSION_OUTPUT_SIZE) {
		seq_commit(m, -1);
		return 0;
	}

	ret = echub_dev->transfer_func(echub_dev, EC_MAIN_VERSION_CMD, NULL, 0, main_version_buf, EC_VERSION_SIZE);
	msleep(10);
	ret |= echub_dev->transfer_func(echub_dev, EC_SUB_VERSION_CMD, NULL, 0, sub_version_buf, EC_VERSION_SIZE);
	if (ret) {
		echub_err("%s, get ec version failed: %d\n", __func__, ret);
	}
	seq_printf(m, "v%s-%s\n", main_version_buf, sub_version_buf);
	return ret;
}

static const ec_log_t ec_log_tab[] = {
	{"ec_trace_log", get_ec_trace_log},
	{"ec_critical_log", get_ec_critical_log},
	{"ec_flash_log", get_ec_flash_log},
	{"ec_shutdowncause_log", get_ec_shutdowncause_log},
	{"ec_fp_log", get_ec_fp_log},
	{"ec_pd_log", get_ec_pd_log},
	{"ec_version", get_ec_version},
};

static int echub_log_probe(struct platform_device *pdev)
{
	int ret;
	struct echub_i2c_dev *echub_dev;
	struct proc_dir_entry *echub_dir = NULL;

	if (!pdev || !pdev->dev.parent || !pdev->dev.of_node)
		return -ENODEV;

	echub_dev = dev_get_drvdata(pdev->dev.parent);
	if (!echub_dev) {
		echub_err("echub_dev is NULL\n");
		return -ENODEV;
	}

	ret = of_property_read_u32(pdev->dev.of_node, "eclog_cmd_type", &g_eclog_cmd_type);
	if(ret < 0)
		g_eclog_cmd_type = 0;

	if (!proc_create_single_data("echub_log", 0440, NULL, echub_get_trace_log, echub_dev)) {
		echub_err("create echub log proc node failed\n");
		return -ENOMEM;
	}

	echub_dir = proc_mkdir("echub", NULL);
	if (echub_dir == NULL) {
		echub_err("create echub proc node failed\n");
		return -ENOMEM;
	}

	for (int i = 0; i < sizeof(ec_log_tab) / sizeof(ec_log_t); i++) {
		if (!proc_create_single_data(ec_log_tab[i].name, 0440, echub_dir, \
			ec_log_tab[i].get_log, echub_dev)) {
			echub_err("create ec log proc node failed, index = %d\n", i);
		}
	}

	return 0;
}

static const struct of_device_id of_echub_log_match_tbl[] = {
	{ .compatible = "huawei,echub-log" },
	{},
};

static struct platform_driver echub_log_driver = {
	.driver = {
		.name = "echub-log",
		.owner = THIS_MODULE,
		.of_match_table = of_match_ptr(of_echub_log_match_tbl),
	},
	.probe = echub_log_probe,
};


static int __init echub_log_init(void)
{
	return platform_driver_register(&echub_log_driver);
}

static void __exit echub_log_exit(void)
{
	platform_driver_unregister(&echub_log_driver);
}

module_init(echub_log_init);
module_exit(echub_log_exit);

MODULE_DESCRIPTION("echub log driver");
MODULE_LICENSE("GPL");
