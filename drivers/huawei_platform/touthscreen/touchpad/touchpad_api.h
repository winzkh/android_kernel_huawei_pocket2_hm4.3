/*
 * Huawei freetouch api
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

#ifndef __HUAWEI_TOUCHPAD_FW_UPDATE_IMPL_H__
#define __HUAWEI_TOUCHPAD_FW_UPDATE_IMPL_H__

#define HW_FREETOUCH_FW_VERSION_LENTH	4
#define FEATURE_CODE_LEN				3

#define MAIN_BIN	0
#define SLAVE_BIN	1

struct fw_version {
	u8 report_id;
	u8 version[HW_FREETOUCH_FW_VERSION_LENTH];
} __attribute__((packed));

int set_fw_feature_code(const u8 *feature_code, int len);

int touchpad_update_mcu_fw(struct hid_device *hid, const u8 *fw_data, u32 fw_len, int type, int mcu_status_gpio);

int touchpad_get_mcu_fw_version(struct hid_device *hdev, struct fw_version *ver);

int touchpad_get_package_version(const u8 *fw_data, u32 fw_len, struct fw_version *ver);

#endif
