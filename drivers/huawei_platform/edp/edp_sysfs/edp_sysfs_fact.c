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
 
#include <linux/module.h>
#include <linux/kobject.h>
#include <linux/device.h>
#include <linux/delay.h>
#include <securec.h>
#include "edp_drv/edp_panel_drv.h"
#include "edp_sysfs.h"
#include "edp_factory.h"
#include "tcon_i2c/tcon_i2c.h"
#include "edp_log.h"
 
#define PSR_ADDR 0xff400170
#define CHECKSUM_ADDR_1 0xff00569c
#define CHECKSUM_ADDR_2 0xff0046c0
#define ERR_RATE_1 0xff400210
#define ERR_RATE_2 0xff400214
#define ERR_RATE_VALID_1 0x8000
#define ERR_RATE_VALID_2 0x80000000
#define ERR_RATE_DATA_1 0x7fff
#define ERR_RATE_DATA_2 0x7fff0000
#define DDRT_START_ADDR 0x10d0000
#define DDRT_TEST_LEN 0x1030000
#define DDRT_ADDR_1 0xFF810020
#define DDRT_ADDR_2 0xFF810010
#define DDRT_ADDR_3 0xFF810018
#define DDRT_ADDR_4 0xFF810000
#define DDRT_TIME_OUT 0xFF810004
#define DDRT_CRACK_ADDR 0xF1010024
#define DDRT_CHECK_TIMES 10
#define CHECK_LOOP_CNT 30
#define TESTNUM 300
#define ERR_CNT_THD 10
#define EDP_MUTE_STATE 0xFF500EF0
#define UNSIGNED_INT_BIT_LENGTH 16
#define FIFTH_HEX_FLAG 0x10

struct i2c_uint {
    uint32_t reg_addr;
    uint32_t val;
    uint32_t msdelay;
};

// output colorbar
static struct i2c_uint g_ddrt_step1[] = {
    {0xff00000c, 0x0, 100},
    {0xff3100f8, 0x0, 100},
    {0xff00c000, 0xC0001011, 2},
    {0xff00c028, 0x01141401, 2},
    {0xff01ac00, 0x84840B40, 20},
};

// disable the frame buffer and algorithm IP read/write memory.
static struct i2c_uint g_ddrt_step2[] = {
    {0xff004600, 0x0, 2},
    {0xff004800, 0x0, 2},
    {0xff004A00, 0x0, 2},
    {0xff004B00, 0x0, 2},
    {0xff004C00, 0x0, 2},
    {0xff004D00, 0x0, 2},
    {0xff004E00, 0x0, 2},
    {0xff005300, 0x0, 2},
    {0xff005600, 0x0, 2},
    {0xff005A00, 0x0, 2},
    {0xff005C00, 0x0, 2},
    {0xff00000C, 0x0, 20},
};

// bus mux switched to ddrt operation
static struct i2c_uint g_ddrt_step3[] = {
    {0xf8a20008, 0x1, 20},
};

// reset 1 time ddrt
static struct i2c_uint g_ddrt_step4[] = {
    {0xf8a221EC, 0xf, 2},
    {0xf8a221EC, 0x3, 20},
};

// common DDRT configuration
static struct i2c_uint g_ddrt_step5[] = {
    {0xFF810008, 0x4f, 2},
    {0xFF810024, 0x100, 20},
};

// prbs
static struct i2c_uint g_ddrt_step6[] = {
    {0xFF810040, 0xdeadbeef, 2},
    {0xFF810044, 0x6954ed71, 2},
    {0xFF810048, 0x11251986, 2},
    {0xFF81004c, 0xa9b7c5d3, 2},
    {0xFF810050, 0xf1e0d9c2, 2},
    {0xFF810054, 0xb8a39a94, 2},
    {0xFF810058, 0x39f67d3c, 2},
    {0xFF81005c, 0x20160917, 2},
    {0xFF810030, 0x00000000, 20},
};

static void send_i2c_seq(struct i2c_uint* seq, uint8_t len)
{
	int i;
    int ret;

    for (i = 0; i < len; i++) {
        ret = tcon_i2c_write_addr(seq[i].reg_addr, seq[i].val);
        if (ret < 0)
			edp_warn("write addr failed\n");
        mdelay(seq[i].msdelay);
    }
}

static bool checksum_result(void)
{
    int i = 0;
    unsigned int read_buff_w[3] = {0};
    unsigned int read_buff_r[3] = {0};

    for (i = 0; i < CHECK_LOOP_CNT; i++) {
		edp_debug("check cnt %d\n", i);
		read_buff_w[0] = tcon_i2c_read_addr(CHECKSUM_ADDR_1);
		read_buff_r[0] = tcon_i2c_read_addr(CHECKSUM_ADDR_2);
		edp_info("checksumw: %x checksumr: %x\n", read_buff_w[0], read_buff_r[0]);
        if (read_buff_w[0] != read_buff_r[0]) {
            edp_err("Result : PSR RAM check Failed!! check cnt %d read_buff_w %x read_buff_r %x\n",
                i, read_buff_w[0], read_buff_r[0]);
            return false;
        }
		mdelay(1); // delay 1 ms
		read_buff_w[1] = tcon_i2c_read_addr(CHECKSUM_ADDR_1);
		read_buff_r[1] = tcon_i2c_read_addr(CHECKSUM_ADDR_2);
		edp_info("checksumw: %x checksumr: %x\n", read_buff_w[1], read_buff_r[1]);
		mdelay(1); // delay 1 ms
		read_buff_w[2] = tcon_i2c_read_addr(CHECKSUM_ADDR_1);
		read_buff_r[2] = tcon_i2c_read_addr(CHECKSUM_ADDR_2);
		edp_info("checksumw: %x checksumr: %x\n", read_buff_w[2], read_buff_r[2]);
		if ((read_buff_w[0] == read_buff_w[1] && read_buff_w[1] == read_buff_w[2]) &&
			(read_buff_r[0] == read_buff_r[1] && read_buff_r[1] == read_buff_r[2])) {
            edp_info("Result : PSR RAM check Sucess!! check cnt %d read_buff_w %x read_buff_r %x\n",
                i, read_buff_w[0], read_buff_r[0]);
            return true;
		}
		mdelay(1); // delay 1 ms
	}

	edp_err("The number of times exceeds the limit!\n");
	return false;
}

static bool check_i2c_psr_ram(void)
{
	unsigned char cmd_write_buff[1] = {WRITE_CMD_HEAD};
	unsigned char read_buff[12] = {0};
	unsigned int psr_state = 0;
	int i2c_status = 0;
    int ret;

	ret = tcon_i2c_write_block(cmd_write_buff, ARRAY_SIZE(cmd_write_buff));
    if (ret < 0)
		edp_warn("write block failed\n");
	mdelay(5); // delay 5 ms
	i2c_status = tcon_i2c_read_block(read_buff, ARRAY_SIZE(read_buff));
	if (i2c_status) {
		edp_err("i2c_status=%d, the path of I2C is no nomal.\n", i2c_status);
		return false;
	}
	// check psr status
	psr_state = tcon_i2c_read_addr(PSR_ADDR);
	edp_info("psr_state: 0x%x\n", psr_state);
	return checksum_result();
}

static uint16_t query_error_count(void)
{
	unsigned int lane0 = 0;
	unsigned int lane1 = 0;
	unsigned int lane2 = 0;
	unsigned int lane3 = 0;
    int i;
    unsigned int read_buff[2] = { 0 };
    unsigned int mute_state = 0;

    for (i = 0; i < TESTNUM; i++) {
        read_buff[0] = tcon_i2c_read_addr(ERR_RATE_1);
        read_buff[1] = tcon_i2c_read_addr(ERR_RATE_2);
        mute_state = tcon_i2c_read_addr(EDP_MUTE_STATE);
        if ((mute_state & FIFTH_HEX_FLAG) == FIFTH_HEX_FLAG) {
            edp_err("err rate check result is failed\n");
            return 0;
        }
        if (!(read_buff[0] & ERR_RATE_VALID_1) || !(read_buff[0] & ERR_RATE_VALID_2)
            || !(read_buff[1] & ERR_RATE_VALID_1) || !(read_buff[1] & ERR_RATE_VALID_2)) {
                edp_err("lane data is invalid, try again!\n");
                return 2; // 2 is invalid data, try again
        }

        lane0 = lane0 + (read_buff[0] & ERR_RATE_DATA_1);
        if (lane0)
            edp_err("lane0 error:%u \n", lane0);
        lane1 = lane1 + ((read_buff[0] & ERR_RATE_DATA_2) >> UNSIGNED_INT_BIT_LENGTH);
        if (lane1)
            edp_err("lane1 error:%u \n", lane1);
        lane2 = lane2 + (read_buff[1] & ERR_RATE_DATA_1);
        if (lane2)
            edp_err("lane2 error:%u \n", lane2);
        lane3 = lane3 + ((read_buff[1] & ERR_RATE_DATA_2) >> UNSIGNED_INT_BIT_LENGTH);
        if (lane3)
            edp_err("lane3 error:%u \n", lane3);
    }

    if ((lane0 + lane1 + lane2 + lane3) > ERR_CNT_THD) {
        edp_err("err rate check result is failed\n");
        return 0; // failed
    }
    edp_info("err rate check result success!\n");
    return 1; //success
}

static ssize_t edp_panel_gram_check_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	int ret = 0;
	bool checksum_result;

	if (edp_get_panel_on_state()) {
		checksum_result = check_i2c_psr_ram();
		ret = snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "%d\n", checksum_result);
	}

	return ret;
}

static ssize_t edp_panel_gram_check_store(struct device *dev,
	struct device_attribute *attr, const char *buf, size_t count)
{
	if (!buf) {
		edp_err("buf is null\n");
		return 0;
	}

	return count;
}

static ssize_t edp_panel_err_rate_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	int ret = 0;
	int test_result = 0;

	if (edp_get_panel_on_state()) {
		test_result = query_error_count();
        ret = snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "%d\n", test_result);
	}

	return ret;
}

static bool timeout_check(const char* check_num)
{
    unsigned int res0 = 0;
    const unsigned int result_check = 0x3;

    res0 = tcon_i2c_read_addr(DDRT_TIME_OUT);
    if (res0 != result_check) {
        edp_err("all %s check failed.\n", check_num);
        return false;
    }
    edp_info("all %s check success.\n", check_num);
    return true;
}
 
static bool ddrt_check(unsigned int startAddr, unsigned int test_len)
{
	int i;
    unsigned int ddrt_data_1 = test_len / 0x100 - 1;
    const unsigned int ddrt_data_2 = 0x1;
    const unsigned int ddrt_data_3 = 0x5001;
    const unsigned int ddrt_data_4 = 0x6001;
    int ret;

    send_i2c_seq(g_ddrt_step1, ARRAY_SIZE(g_ddrt_step1));
    send_i2c_seq(g_ddrt_step2, ARRAY_SIZE(g_ddrt_step2));
    send_i2c_seq(g_ddrt_step3, ARRAY_SIZE(g_ddrt_step3));
    send_i2c_seq(g_ddrt_step4, ARRAY_SIZE(g_ddrt_step4));
    send_i2c_seq(g_ddrt_step5, ARRAY_SIZE(g_ddrt_step5));
    /* set startadd & test len & test range */
    ret = tcon_i2c_write_addr(DDRT_ADDR_1, startAddr);
    if (ret < 0)
			edp_warn("write addr failed\n");
    ret = tcon_i2c_write_addr(DDRT_ADDR_2, ddrt_data_1);
    if (ret < 0)
			edp_warn("write addr failed\n");
    ret = tcon_i2c_write_addr(DDRT_ADDR_3, ddrt_data_2);
    if (ret < 0)
			edp_warn("write addr failed\n");
    msleep(20); // timing requirement: delay 20 ms before i2c write
    send_i2c_seq(g_ddrt_step6, ARRAY_SIZE(g_ddrt_step6));

    for (i = 0; i < DDRT_CHECK_TIMES; i++) {
        edp_debug("test %dth\n", i + 1);
        ret = tcon_i2c_write_addr(DDRT_ADDR_4, ddrt_data_3);
        if (ret < 0) {
            edp_warn("write addr failed\n");
            continue;
        }
        msleep(50); // timing requirement: delay 50 ms before i2c write
        if (!timeout_check("0x00000000"))
            return false;
        ret = tcon_i2c_write_addr(DDRT_ADDR_4, ddrt_data_4);
        if (ret < 0) {
            edp_warn("write addr failed\n");
            continue;
        }
        msleep(50); // timing requirement: delay 50 ms before i2c write
        if (!timeout_check("0xFFFFFFFF"))
            return false;
    }
    return true;
}

static ssize_t edp_panel_ddrt_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	int ret = 0;
	int test_result = 0;

	if (edp_get_panel_on_state()) {
        if (ddrt_check(DDRT_START_ADDR, DDRT_TEST_LEN)) {
		    edp_info("result:pass\n");
		    test_result = 1;
	    } else {
            edp_info("result:fail\n");
            test_result = 0;
        }
        return snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "%d\n", test_result);
	}

	return 0;
}

static bool edp_crack_check(void)
{
    unsigned int crack_value;

    crack_value = tcon_i2c_read_addr(DDRT_CRACK_ADDR);
    if (crack_value & 0x1) {
	    edp_info("edp crack check fail errcode = %x", crack_value);
	    return false;
    }
	return true;
}

static ssize_t edp_panel_crack_show(struct device *dev,
    struct device_attribute *attr, char *buf)
{
    int test_result = 0;

    if (edp_get_panel_on_state()) {
        if (edp_crack_check()) {
            edp_info("result:pass\n");
            test_result = 1;
        } else {
            edp_info("result:fail\n");
            test_result = 0;
        }
        return snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "%d\n", test_result);
	}
	return 0;
}

static ssize_t edp_panel_test_config_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	int ret;

	ret = edp_get_test_config(buf);
	edp_info("buf is %s\n", buf);
	if (ret < 0) {
		edp_err("not find test item\n");
		return 0;
	}
	return ret;
}

static ssize_t edp_panel_test_config_store(struct device *dev,
	struct device_attribute *attr, const char *buf, size_t count)
{
	if (edp_set_test_config(buf) < 0)
		edp_err("set_test_config failed\n");
	return count;
}

static struct edp_fact_ops g_edp_sysfs_fact_ops = {
	.gram_check_show = edp_panel_gram_check_show,
	.gram_check_store = edp_panel_gram_check_store,
	.err_rate_show = edp_panel_err_rate_show,
	.ddrt_show = edp_panel_ddrt_show,
    .crack_show = edp_panel_crack_show,
    .test_config_show = edp_panel_test_config_show,
	.test_config_store = edp_panel_test_config_store,
};

int32_t edp_sysfs_fact_init(struct device *dev)
{
	int ret;

	edp_fact_ops_register(&g_edp_sysfs_fact_ops);
	ret = edp_create_fact_sysfs(&dev->kobj);
	if (ret) {
		edp_err("create sysfs node fail\n");
		return ret;
	}

	return 0;
}

MODULE_AUTHOR("huawei");
MODULE_DESCRIPTION("huawei driver");
MODULE_LICENSE("GPL");