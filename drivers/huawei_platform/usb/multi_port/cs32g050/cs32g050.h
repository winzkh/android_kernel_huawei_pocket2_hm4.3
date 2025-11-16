/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2024. All rights reserved.
 *
 * cs32g050.c
 *
 * cs32g050 multi port driver
 *
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, pmicstributed, and mopmicfied under those terms.
 *
 * This program is pmicstributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 */
#ifndef _CS32G050_MULTI_PORT_H_
#define _CS32G050_MULTI_PORT_H_

#include <linux/list.h>
#include <linux/i2c.h>
#include <linux/platform_device.h>
#include <linux/workqueue.h>

#define CS32G050_CONTROL_REG                                   0X50
#define CS32G050_STATUS_REG                                    0X5F
#define CS32G050_STATUS_REG_LEN                                (5 + 1) // 5 byte data + 1 byte datalen
#define CS32G050_CLEAN_I2C_IRQ_CMD                             0x04
#define CS32G050_CLEAN_HPD_IRQ_CMD                             0x2000
#define CS32G050_CLEAN_IRQ_CMD_LEN                             0x06
#define CS32G050_READ_STATUS_FAIL                              0xFFFF

#define bit(x)								                   ((u16)(1 << (x)))

/* CS32G050_STATUS_REG BIT */
#define CS32G050_DATA_CONNECTION                               bit(0)
#define CS32G050_CONNECT_ORIENTATION                           bit(1)
#define CS32G050_USB2_CONNECT_STATE                            bit(4)
#define CS32G050_USB3_CONNECT_STATE                            bit(5)
#define CS32G050_USB_DATA_ROLE                                 bit(7)
#define CS32G050_DP_CONNECTION                                 bit(8)
#define CS32G050_HPD_IRQ                                       bit(14)
#define CS32G050_HPD_LEVEL_STATE                               bit(15)

#define CS32G050_FIRMWARE_UPDATE_DELAY                         120000
#define CS32G050_FIRMWARE_UPDATE_DEFAULT_MODE                  1
#define CS32G050_FIRMWARE_UPDATE_FIRST_ADDR                    0x50

#define EIGHT_BIT                                              8
#define LOW_ONE_BYTE                                           0XFF
#define I2C_WRITE_LEN                                          7
#define I2C_DATA_MAX_LEN                                       32

union cs32g050_reg_data {
	u64 data;
	u8 u8_data[I2C_WRITE_LEN];
};

enum cs32g050_event_notify_type {
	IRQ_HPD_IN_AND_DP_MODE_AND_DP_IN = 0,
	IRQ_HPD_IN_AND_DP_MODE_AND_HOST_IN = 1,
	IRQ_HPD_IN_AND_USB31_MODE_AND_HOST_IN = 2,
	IRQ_HPD_IN_AND_USB31_MODE_AND_DEVICE_IN = 3,
	IRQ_HPD_IN_AND_USB31DP_MODE_AND_HOST_IN = 4,
	IRQ_SHORT_HPD_AND_DP_MODE_AND_DP_IN = 5,
	IRQ_HPD_OUT_AND_DP_MODE_AND_DP_OUT = 6,
	IRQ_HPD_OUT_AND_NC_MODE_AND_HOST_OUT = 7,
	IRQ_HPD_OUT_AND_NC_MODE_AND_DEVICE_OUT = 8,
	IRQ_HPD_OUT_AND_USB31_MODE_AND_HOST_OUT = 9,
	IRQ_HPD_OUT_AND_USB31_MODE_AND_DEVICE_OUT = 10,
};

struct cs32g050_dispatcher {
	atomic_t ref;
	struct list_head node;
	struct list_head dev_list;
	int gpio;
	int irq;
	struct workqueue_struct *wq;
	struct work_struct work;
	struct i2c_client *client;
};

struct cs32g050_port_device {
	struct list_head node;
	struct i2c_client *client;
	struct device *dev;
	struct cs32g050_dispatcher *dispatcher;
	struct delayed_work fw_update_work;
	int port_id;
	int first_update_addr;
	int firmware_update_delay;
	int firmware_update_mode;
	u16 last_port_status;
	bool plug_orien;
};

int cs32g050_get_dp_status(void);

#endif