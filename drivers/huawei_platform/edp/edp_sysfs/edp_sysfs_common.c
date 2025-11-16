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
#include <linux/slab.h>
#include <securec.h>
#include "dkmd_dp_interface.h"
#include "edp_drv/edp_panel_drv.h"
#include "edp_sysfs.h"
#include "edp_sysfs_fact.h"
#include "edp_log.h"
#include "tcon_i2c/tcon_i2c_upgrade.h"
#include "tcon_i2c/tcon_i2c.h"
#include "edp_sysfs_common.h"

#define MAX_EDID_INFO_LEN (6 * 128)
#define MAX_ELEMENT_NUM 4
#define FACTORY_EDID_MAX_LEN 20
#define HEX_BIT_LEN 8
#define GET_FPS_DATA 0xFF00CA84
#define GET_DRIVER_LOCK1 0xff00c098
#define GET_DRIVER_LOCK2 0xff200300
#define GET_START_TIME 0xF10100D8
#define GET_MUTE_STATE 0xF10100DC
#define GET_DEMURA_STATE 0xFF01B84C
#define GET_DBV_DATA 0xFF01C034
#define GET_EDPRX_DATA1 0xFF400210
#define GET_EDPRX_DATA2 0xFF400214
#define GET_EDPRX_TRAINING_STATE1 0xFF500584
#define GET_EDPRX_TRAINING_STATE2 0xFF400214
#define GET_EDPRX_ERROR 0xFF500ECC
#define GET_EDPRX_FPS_COUNT 0xFF50147C
#define GET_DPCD_PSR_SWITCH 0xFF400170
#define GET_DPCD_PSR_STATE  0xFF402008
#define GET_EDPRX_SIGNAL_STATE 0xFF600010

static int parse_factory_info(uint8_t* factory_edid_info, uint32_t len, struct edp_edid_info* edid_info)
{
    unsigned int vendor_data;
    char vendor_name[MAX_ELEMENT_NUM] = {0};
    const size_t char_num = 3;
    int current_Index;
    const unsigned int bits5 = 5;
    const unsigned int lower_boundary = 1;
    const unsigned int upper_boundary = 26;
	int ret = 0;

    if (!factory_edid_info || len < FACTORY_EDID_MAX_LEN) {
        edp_err("factory edid info is null");
        return -EINVAL;
    }
    vendor_data = factory_edid_info[0] << HEX_BIT_LEN | factory_edid_info[1];
    for (current_Index = 0; current_Index < char_num; current_Index++) {
        vendor_name[char_num - current_Index - 1] = vendor_data & 0x001F;
        vendor_data >>= bits5;
        if (vendor_name[char_num - current_Index - 1] > upper_boundary ||
            vendor_name[char_num - current_Index - 1] < lower_boundary) {
            edp_err("vendor data out of boundary,data:%c", vendor_name[char_num - current_Index - 1]);
            return -EINVAL;
        }
        vendor_name[char_num - current_Index - 1] = vendor_name[char_num - current_Index - 1] - 1 + 'A';
    }

    vendor_name[char_num] = '\0';
    ret = snprintf_s(edid_info->sncode, PANEL_SNCODE_LEN, PANEL_SNCODE_LEN - 1, "%02X%02X%02X%02X",
                     factory_edid_info[4], factory_edid_info[5], factory_edid_info[6], factory_edid_info[7]);
    if (ret != PANEL_SNCODE_LEN - 1) {
        edp_err("snprintf sncode fail, errlen = %d\n", ret);
        return ret;
    }
    ret = snprintf_s(edid_info->hardwareid, HARD_WARE_LEN, HARD_WARE_LEN - 1, "%c%c%c%02X%02X",
                     vendor_name[0], vendor_name[1], vendor_name[2], factory_edid_info[2], factory_edid_info[3]);
    if (ret != HARD_WARE_LEN - 1) {
        edp_err("snprintf hardware id fail, errlen = %d\n\n", ret);
        return ret;
    }
    edp_info("panel_sn_code %s, hardware_id %s", edid_info->sncode, edid_info->hardwareid);
    return 0;
}

int parse_edp_info(struct edp_edid_info* edid_info)
{
    uint32_t port_id;
    int ret = 0;
    struct dp_link_info dp_edid_info;

    if (!edid_info) {
        edp_err("dp_edid_info is null");
        return -EINVAL;
    }
    dp_edid_info.edid =  kmalloc(MAX_EDID_INFO_LEN, GFP_KERNEL);
    if (dp_edid_info.edid == NULL) {
        edp_err("malloc edid fail");
        return -ENOMEM;
    }
    port_id = get_edp_port_id();
    ret = get_dp_edid_info(port_id, &dp_edid_info);
    if (ret) {
        edp_err("get_dp_edid_info fail\n");
        goto err;
    }
    edid_info->xres = dp_edid_info.xres;
    edid_info->yres = dp_edid_info.yres;
    edid_info->fps = dp_edid_info.fps;
    ret = parse_factory_info(dp_edid_info.factory_edid_info, sizeof(dp_edid_info.factory_edid_info), edid_info);
    if (ret) {
        edp_err("parse_factory_info fail\n");
        goto err;
    }
    kfree(dp_edid_info.edid);
    return 0;
err:
    kfree(dp_edid_info.edid);
    return -EINVAL;
}

static ssize_t edp_panel_sncode_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
    int ret;
    struct edp_edid_info edid_info;

    if (!buf) {
        edp_err("sncode show buf null\n");
        return 0;
    }
    ret = parse_edp_info(&edid_info);
    if (ret || !edid_info.sncode) {
        edp_err("[eDP] edp sn code is null\n");
        return 0;
    }
    return snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "%s\n", edid_info.sncode);
}

static ssize_t edp_panel_hardware_id_show(struct device *dev,
    struct device_attribute *attr, char *buf)
{
    int ret;
    struct edp_edid_info edid_info;

    if (!buf) {
        edp_err("hardware id show buf null\n");
        return 0;
    }
    ret = parse_edp_info(&edid_info);
    if (ret || !edid_info.hardwareid) {
        edp_err("[eDP] edp hardware id is null\n");
        return 0;
    }
    return snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "%s\n", edid_info.hardwareid);
}

static ssize_t edp_panel_res_fps_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
    int ret;
    struct edp_edid_info edid_info;

	if (!buf) {
        edp_err("res fps show buf null\n");
        return 0;
    }
    ret = parse_edp_info(&edid_info);
    if (ret || !edid_info.xres || !edid_info.yres || !edid_info.fps) {
        edp_err("edp_sn_code is null\n");
        return 0;
    }
    return snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "xres = %d yres = %d fps = %d\n", edid_info.xres, edid_info.yres, edid_info.fps);
}

static ssize_t edp_panel_tconic_vendor_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
    int ret;
    uint16_t vendor = 0;
    uint16_t version = 0;

	if (!buf) {
        edp_err("tconic vendor show buf null\n");
        return 0;
    }
    if (edp_get_panel_on_state()) {
        ret = get_tconic_vendor(&vendor, &version);
        if (ret) {
            edp_err("get tconic vendor fail %d\n", ret);
            return 0;
        }
    }
    return snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "vendor=%x version=%x\n", vendor, version);
}

static ssize_t edp_panel_brightness_path_show(struct device *dev,
    struct device_attribute *attr, char *buf)
{
    int ret;
    int port_id;
    char bkl_path[10];
	if (!buf) {
        edp_err("edp_panel_brightness_path_show buf is null\n");
        return 0;
    }
    port_id = get_edp_port_id();
    ret = get_dp_name(port_id, bkl_path);
    if (ret) {
        edp_err("get_dp_name fail!\n");
        return 0;
    }
    return snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "/sys/class/%s/%s/brightness", bkl_path, bkl_path);
}

static int parse_tcon_maintenance_info(struct edp_tcon_maintenance_info* tinfo)
{
    int ret = 0;
    ret = get_tconic_vendor(&tinfo->vendor, &tinfo->version);
    if (ret) {
        edp_err("get tconic vendor fail %d\n", ret);
        return ret;
    }

    tinfo->fps = tcon_i2c_read_addr(GET_FPS_DATA);
    tinfo->driver_lock1 = tcon_i2c_read_addr(GET_DRIVER_LOCK1);
    tinfo->driver_lock2 = tcon_i2c_read_addr(GET_DRIVER_LOCK2);
    tinfo->start_time = tcon_i2c_read_addr(GET_START_TIME);
    tinfo->mute_state = tcon_i2c_read_addr(GET_MUTE_STATE);
    tinfo->demura_state = tcon_i2c_read_addr(GET_DEMURA_STATE);
    tinfo->dbv = tcon_i2c_read_addr(GET_DBV_DATA);
    tinfo->edprx_err_data1 = tcon_i2c_read_addr(GET_EDPRX_DATA1);
    tinfo->edprx_err_data2 = tcon_i2c_read_addr(GET_EDPRX_DATA2);
    tinfo->edprx_train_state1 = tcon_i2c_read_addr(GET_EDPRX_TRAINING_STATE1);
    tinfo->edprx_train_state2 = tcon_i2c_read_addr(GET_EDPRX_TRAINING_STATE2);
    tinfo->edprx_interrupts = tcon_i2c_read_addr(GET_EDPRX_ERROR);
    tinfo->edprx_fps_count = tcon_i2c_read_addr(GET_EDPRX_FPS_COUNT);
    tinfo->dpcd_psr_switch = tcon_i2c_read_addr(GET_DPCD_PSR_SWITCH);
    tinfo->dpcd_psr_state = tcon_i2c_read_addr(GET_DPCD_PSR_STATE);
    tinfo->edprx_signal_state = tcon_i2c_read_addr(GET_EDPRX_SIGNAL_STATE);
    return 0;
}

static ssize_t edp_tcon_debug_show(struct device *dev,
    struct device_attribute *attr, char *buf)
{
    int ret = 0;
    struct edp_tcon_maintenance_info tinfo;

    if (!buf) {
        edp_err("edp_tcon_debug_show buf is null\n");
        return 0;
    }
    if (!edp_get_panel_on_state()) {
        edp_err("tcon is not on state!\n");
        ret = snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "tcon is not on state!");
        if (ret < 0) {
            edp_err("snprintf_s fail\n");
            return 0;
        }
        return ret;
    }

    ret = parse_tcon_maintenance_info(&tinfo);
    if (ret)
        edp_warn("parse tcon maintenance info error\n");

    edp_info("vendor=%04x version=%04x fps = 0x%08x driver_lock1 = 0x%08x driver_lock2 = 0x%08x\n",
        tinfo.vendor, tinfo.version, tinfo.fps, tinfo.driver_lock1, tinfo.driver_lock2);
    edp_info("start_time = 0x%08x, mute_state = 0x%08x demura_state = 0x%08x dbv = 0x%08x\n",
        tinfo.start_time, tinfo.mute_state, tinfo.demura_state, tinfo.dbv);
    edp_info("edprx_err_data1 = 0x%08x edprx_err_data2 = 0x%08x\n",
        tinfo.edprx_err_data1, tinfo.edprx_err_data2);
    edp_info("edprx_train_state1 = 0x%08x edprx_train_state2 = 0x%08x\n",
        tinfo.edprx_train_state1, tinfo.edprx_train_state2);
    edp_info("edprx_interrupts = 0x%08x edprx_fps_count = 0x%08x dpcd_psr_switch = 0x%08x dpcd_psr_state = 0x%08x\n",
        tinfo.edprx_interrupts, tinfo.edprx_fps_count, tinfo.dpcd_psr_switch, tinfo.dpcd_psr_state);
    edp_info("edprx_signal_state = 0x%08x\n", tinfo.edprx_signal_state);

    ret = snprintf_s(buf, PAGE_SIZE, PAGE_SIZE - 1, "success\n");
    if (ret < 0) {
        edp_err("snprintf_s fail\n");
        return 0;
    }
    return ret;
}

static int edp_check_support(int index)
{
    switch (index) {
        case EDP_SN_CODE:
            return SYSFS_SUPPORT;
        case EDP_PIXELS:
            return SYSFS_SUPPORT;
        case EDP_TCON_VENDOR:
            return SYSFS_SUPPORT;
        case EDP_HARDWARE_ID:
            return SYSFS_SUPPORT;
        case EDP_BKL_PATH:
            return SYSFS_SUPPORT;
        case EDP_TCON_DEBUG:
            return SYSFS_SUPPORT;
        default:
            return SYSFS_NOT_SUPPORT;
    }
}

static struct edp_sysfs_ops g_edp_sysfs_ops = {
    .check_support = edp_check_support,
    .panel_sncode_show = edp_panel_sncode_show,
    .panel_tconic_vendor_show = edp_panel_tconic_vendor_show,
    .panel_hardware_id_show = edp_panel_hardware_id_show,
    .panel_res_fps_show = edp_panel_res_fps_show,
    .panel_brightness_path_show = edp_panel_brightness_path_show,
    .panel_tcon_debug_show = edp_tcon_debug_show,
};

int32_t edp_sysfs_init(struct device *dev)
{
	int ret;

	edp_sysfs_ops_register(&g_edp_sysfs_ops);
	ret = edp_create_sysfs(&dev->kobj);
	if (ret) {
		edp_err("[eDP] create sysfs node fail\n");
		return ret;
	}

#ifdef EDP_FACTORY_MODE
	/* create factory fs */
	ret = edp_sysfs_fact_init(dev);
	if (ret) {
		edp_err("[eDP] create factory sysfs node fail\n");
		return ret;
	}
#endif

	return 0;
}

MODULE_AUTHOR("huawei");
MODULE_DESCRIPTION("huawei driver");
MODULE_LICENSE("GPL");