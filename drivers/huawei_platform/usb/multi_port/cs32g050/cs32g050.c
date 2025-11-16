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
#include <linux/device.h>
#include <linux/pm.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/delay.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/interrupt.h>
#include <linux/of_gpio.h>
#include <linux/irq.h>
#include <linux/time.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/platform_drivers/usb/tca.h>
#include <securec.h>
#include "cs32g050.h"
#include "cs32g050_fw.h"
#include <platform_include/cee/linux/ulsr.h>

#define I2C_RETRY_TIME 5
#define MAX_PORT_NUM 3
#define MAX_DEBUGMODE_SIZE 7
#define STR_HOST_MODE "host"
#define STR_DEVICE_MODE "device"
#define STR_DEBUG_NODE "hdc_usb_debug_mode"

// port have external screen connected; false: no, true: yes
bool g_dp_status[MAX_PORT_NUM] = {false, false, false};
u16 g_last_port_status[MAX_PORT_NUM] = {0, 0, 0};
static struct class *g_class = NULL;
static dev_t g_devno;
static struct cdev  g_cdev;
char debug_mode[MAX_DEBUGMODE_SIZE] = {0};
bool g_debug_switch = true;
bool g_debug_node_exist = false;
u8 port0_plug_orien = false;

u8 port0_debug_state = 0; // 0:default: host in or not connected; 1:device in and debug_switch on; 2:device in bug debug_switch off;
u8 change_last_status_flag = 0; // 0:default; 1:device in; 2:host in

static DECLARE_COMPLETION(g_cs32g050_comp);


static bool is_data_connected(u16 port_status)
{
	return ((port_status & CS32G050_DATA_CONNECTION) != 0) ? true : false;
}

static bool get_plug_orien(u16 port_status)
{
	return ((port_status & CS32G050_CONNECT_ORIENTATION) != 0) ? true : false;
}

static bool is_usb2_connected(u16 port_status)
{
	return ((port_status & CS32G050_USB2_CONNECT_STATE) != 0) ? true : false;
}

static bool is_usb3_connected(u16 port_status)
{
	return ((port_status & CS32G050_USB3_CONNECT_STATE) != 0) ? true : false;
}

static bool is_mode_device(u16 port_status)
{
	return ((port_status & CS32G050_USB_DATA_ROLE) != 0) ? true : false;
}

static bool is_dp_connected(u16 port_status)
{
	return ((port_status & CS32G050_DP_CONNECTION) != 0) ? true : false;
}

static bool is_hpd_irq(u16 port_status)
{
	return ((port_status & CS32G050_HPD_IRQ) != 0) ? true : false;
}

static bool is_hpd_high(u16 port_status)
{
	return ((port_status & CS32G050_HPD_LEVEL_STATE) != 0) ? true : false;
}

static void set_dp_status(int port_id, bool status)
{
	if ((port_id >= 0) && (port_id < MAX_PORT_NUM))
		g_dp_status[port_id] = status;
    else 
		pr_err("%s: invalid port_id\n", __func__);    
}

static int cs32g050_i2c_write(struct i2c_client *client, u8 *value, u16 num_bytes)
{
	struct i2c_msg msg[1];
	u8 buf[I2C_DATA_MAX_LEN] = {0};
	if ((!client) || (!value) || (num_bytes > (I2C_DATA_MAX_LEN - 1))) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	buf[0] = CS32G050_CONTROL_REG;
	if (memcpy_s(&buf[1], num_bytes, value, num_bytes) != 0) {
		pr_err("%s: memcpy_s failed\n", __func__);
		return -ENOMEM;
	}

	msg[0].addr = client->addr;
	msg[0].flags = 0;
	msg[0].buf = buf;
	msg[0].len = num_bytes + 1;

	if (i2c_transfer(client->adapter, msg, 1) != 1) {
		pr_err("%s: i2c_transfer failed\n", __func__);
		return -EIO;
	}

	return 0;
}

static int cs32g050_i2c_read(struct i2c_client *client, u8 *value, u16 num_bytes)
{
	struct i2c_msg msg[2];
	u8 reg = CS32G050_STATUS_REG;
	if ((!client) || (!value) || (num_bytes > CS32G050_STATUS_REG_LEN)) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	msg[0].addr = client->addr;
	msg[0].flags = 0;
	msg[0].buf = &reg;
	msg[0].len = 1;

	msg[1].addr = client->addr;
	msg[1].flags = I2C_M_RD;
	msg[1].buf = value;
	msg[1].len = num_bytes;

	if (i2c_transfer(client->adapter, msg, 2) != 2) {
		pr_err("%s: i2c_transfer failed\n", __func__);
		return -EIO;
	}

	return 0;
}

static uint8_t cs32g050_get_dpline(u16 port_status)
{
	uint8_t dp_line  = TCPC_USB31_AND_DP_2LINE;
	if (is_usb3_connected(port_status))
		dp_line = TCPC_USB31_AND_DP_2LINE; // usb & dp 2 line
	else
		dp_line = TCPC_DP; // dp 4 line

	return dp_line;
}

static int cs32g050_event_notify_by_type(struct cs32g050_port_device *port_dev, int type, u16 last_port_status)
{
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	pr_err("%s: type = %d\n", __func__, type);
	switch (type) {
	case IRQ_HPD_IN_AND_DP_MODE_AND_DP_IN:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_IN,
			(enum tcpc_mux_ctrl_type)cs32g050_get_dpline(port_dev->last_port_status), TCA_DP_IN, port_dev->plug_orien);
	case IRQ_HPD_IN_AND_DP_MODE_AND_HOST_IN:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_IN,
			(enum tcpc_mux_ctrl_type)cs32g050_get_dpline(port_dev->last_port_status), TCA_ID_FALL_EVENT, port_dev->plug_orien);
	case IRQ_HPD_IN_AND_USB31_MODE_AND_HOST_IN:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_IN,
			TCPC_USB31_CONNECTED, TCA_ID_FALL_EVENT, port_dev->plug_orien);
	case IRQ_HPD_IN_AND_USB31_MODE_AND_DEVICE_IN:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_IN,
			TCPC_USB31_CONNECTED, TCA_CHARGER_CONNECT_EVENT, port_dev->plug_orien);
	case IRQ_HPD_IN_AND_USB31DP_MODE_AND_HOST_IN:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_IN,
			TCPC_USB31_AND_DP_2LINE, TCA_ID_FALL_EVENT, port_dev->plug_orien);
	case IRQ_SHORT_HPD_AND_DP_MODE_AND_DP_IN:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_SHORT,
			(enum tcpc_mux_ctrl_type)cs32g050_get_dpline(port_dev->last_port_status), TCA_DP_IN, port_dev->plug_orien);
	case IRQ_HPD_OUT_AND_DP_MODE_AND_DP_OUT:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_OUT,
			(enum tcpc_mux_ctrl_type)cs32g050_get_dpline(last_port_status), TCA_DP_OUT, port_dev->plug_orien);
	case IRQ_HPD_OUT_AND_NC_MODE_AND_HOST_OUT:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_OUT, TCPC_NC, TCA_ID_RISE_EVENT, port_dev->plug_orien);
	case IRQ_HPD_OUT_AND_NC_MODE_AND_DEVICE_OUT:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_OUT,
			TCPC_NC, TCA_CHARGER_DISCONNECT_EVENT, port_dev->plug_orien);
	case IRQ_HPD_OUT_AND_USB31_MODE_AND_HOST_OUT:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_OUT,
			TCPC_USB31_CONNECTED, TCA_ID_RISE_EVENT, port_dev->plug_orien);
	case IRQ_HPD_OUT_AND_USB31_MODE_AND_DEVICE_OUT:
		return pd_event_notify_by_portid(port_dev->port_id, TCA_IRQ_HPD_OUT,
			TCPC_USB31_CONNECTED, TCA_CHARGER_DISCONNECT_EVENT, port_dev->plug_orien);
	default:
		pr_err("%s: invalid type = %d\n", __func__, type);
		break;
	}

	return -EINVAL;
}

static int cs32g050_clean_irq(struct i2c_client *client, u16 clean_irq_cmd)
{
	union cs32g050_reg_data regdata;
	if (!client) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	regdata.data = 0;
	regdata.u8_data[0] = CS32G050_CLEAN_IRQ_CMD_LEN;
	regdata.u8_data[1] = clean_irq_cmd & LOW_ONE_BYTE;

	if (clean_irq_cmd == CS32G050_CLEAN_HPD_IRQ_CMD)
		regdata.u8_data[2] = clean_irq_cmd >> EIGHT_BIT;
	pr_err("%s: cmd = 0X%X\n", __func__, regdata.data);

	for (int i = 0; i < I2C_RETRY_TIME; i++) {
		if (cs32g050_i2c_write(client, (u8 *)&(regdata.data), I2C_WRITE_LEN) != 0) {
			pr_err("%s: cs32g050_i2c_write failed, retry time %d. \n", __func__, i + 1);
			msleep(50);
			if (i >= I2C_RETRY_TIME - 1) {
				return -EIO;
			}
		} else {
			break;
		}
	}

	return 0;
}

static u16 cs32g050_read_port_status(struct i2c_client *client)
{
	u16 u16_port_status = 0;
	u64 u64_port_status = 0;
	if (!client) {
		pr_err("%s: invalid parameter\n", __func__);
		return CS32G050_READ_STATUS_FAIL;
	}
 
	if (cs32g050_i2c_read(client, (u8 *)&u64_port_status, CS32G050_STATUS_REG_LEN) != 0) {
		pr_err("%s: cs32g050_i2c_read failed\n", __func__);
		return CS32G050_READ_STATUS_FAIL;
	}

	u64_port_status >>= EIGHT_BIT; // delete length
	u16_port_status = u64_port_status & CS32G050_READ_STATUS_FAIL; // cut low 16 bit
	return u16_port_status;
}

// record debug_switch state and update port0 Reported port status
static void switch_debug_state(bool debug_switch) {
	g_debug_switch = debug_switch;
	if (port0_debug_state == 1 && !g_debug_switch) { // debug off & port0_debug_state 1, notify device out and host in.
		pr_err("%s debug state off\n", __func__);
		pd_event_notify_by_portid(0, TCA_IRQ_HPD_OUT, TCPC_USB31_CONNECTED, TCA_CHARGER_DISCONNECT_EVENT, port0_plug_orien);
		msleep(100);
		pd_event_notify_by_portid(0, TCA_IRQ_HPD_IN, TCPC_USB31_CONNECTED, TCA_ID_FALL_EVENT, port0_plug_orien);
		port0_debug_state = 2;
		change_last_status_flag = 1;
	} else if (port0_debug_state == 2 && g_debug_switch) { // debug on & port0_debug_state 2, notify host out and device in.
		pr_err("%s debug state on\n", __func__);
		pd_event_notify_by_portid(0, TCA_IRQ_HPD_OUT, TCPC_USB31_CONNECTED, TCA_ID_RISE_EVENT, port0_plug_orien);
		msleep(100);
		pd_event_notify_by_portid(0, TCA_IRQ_HPD_IN, TCPC_USB31_CONNECTED, TCA_CHARGER_CONNECT_EVENT, port0_plug_orien);
		port0_debug_state = 1;
		change_last_status_flag = 2;
	}
}

// usb_debug_mode write callback
static ssize_t usb_hdc_debug_mode_write(struct file *file,
				const char __user *buffer,
				size_t size, loff_t *off)
{
	pr_err("%s write enter.\n", __func__);
	if ((size > MAX_DEBUGMODE_SIZE) || (file == NULL) || (buffer == NULL)) {
		pr_err("%s input parameter is invalid\n", __func__);
		return -EINVAL;
	}

	if (memset_s(debug_mode, sizeof(debug_mode), 0, sizeof(debug_mode)) != EOK) {
		pr_err("%smemset_s debug_mode fail.\n", __func__);
		return -EINVAL;
	}
 
	if (copy_from_user(debug_mode, buffer, size)) {
		pr_err("%s copy_from_user failed\n", __func__);
		return -EINVAL;
	}
	pr_err("%s copy_from_user success; debug_mode:%s\n", __func__, debug_mode);

	if (strncmp(debug_mode, STR_HOST_MODE, max(sizeof(STR_HOST_MODE) - 1, size)) == 0) {
		switch_debug_state(false);
	} else if (strncmp(debug_mode, STR_DEVICE_MODE, max(sizeof(STR_DEVICE_MODE) - 1, size)) == 0) {
		switch_debug_state(true);
	} else {
		pr_err("%s invalid debugmode from user\n", __func__);
		return -EINVAL;
	}
	return size;
}

// usb_debug_mode open callback
static int usb_hdc_debug_mode_open(struct inode *inode, struct file *file)
{
	int ret = 0;
	pr_err("%s open enter.\n", __func__);
	if ((inode == NULL) || (file == NULL)) {
		pr_err("%s, invalid arguments\n", __func__);
		return -EINVAL;
	}
	ret = nonseekable_open(inode, file);
	if (ret < 0) {
		pr_err("%s nonseekable_open ret = %d failed\n", __func__, ret);
	}
	return ret;
}

// update port_status
static void cs32g050_modify_port_status (struct cs32g050_port_device *port_dev, u16 *port_status)
{
	if ((port_dev->port_id == 0 && !g_debug_switch) || port_dev->port_id != 0) {
		*port_status &= (~CS32G050_USB_DATA_ROLE);
	}
}

static void cs32g050_hpd_step_in_handle(struct cs32g050_port_device *port_dev, u16 last_port_status)
{
	int type = IRQ_HPD_IN_AND_DP_MODE_AND_DP_IN;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	if ((is_hpd_high(last_port_status)) ^ (is_hpd_irq(last_port_status)))
		return;

	set_dp_status(port_dev->port_id, true);
	if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
		pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
}

static void cs32g050_hpd_step_out_handle(struct cs32g050_port_device *port_dev, u16 last_port_status)
{
	int type = IRQ_HPD_OUT_AND_DP_MODE_AND_DP_OUT;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
		pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
}

static void cs32g050_hpd_specific_handle(struct cs32g050_port_device *port_dev, u16 port_status, u16 last_port_status)
{
	int type = -EPERM;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	if (is_usb3_connected(port_status)) // dp & usb
		type = IRQ_HPD_IN_AND_USB31DP_MODE_AND_HOST_IN;
	else // dp
		type = IRQ_HPD_IN_AND_DP_MODE_AND_HOST_IN;

	if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
		pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
}

static int cs32g050_dp_dev_handle(struct cs32g050_port_device *port_dev, u16 port_status, u16 last_port_status)
{
	int type = IRQ_SHORT_HPD_AND_DP_MODE_AND_DP_IN;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	// hpd irq err case
	if (is_hpd_irq(port_status)) {
		// clean hpd irq
		if (cs32g050_clean_irq(port_dev->client, CS32G050_CLEAN_HPD_IRQ_CMD) != 0)
			pr_err("%s: clean_hpd_irq fail!\n", __func__);

		if (!is_data_connected(last_port_status)) {
			set_dp_status(port_dev->port_id, true);
			cs32g050_hpd_specific_handle(port_dev, port_status, last_port_status);
			msleep(100);
		}

		if (!is_hpd_irq(last_port_status)) {
			set_dp_status(port_dev->port_id, true);
			if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
				pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
		}
		return 0;
	}

	// hpd step in
	if (is_hpd_high(port_status)) {
		if (!is_data_connected(last_port_status)) {
			set_dp_status(port_dev->port_id, true);
			cs32g050_hpd_specific_handle(port_dev, port_status, last_port_status);
			msleep(100);
		}

		cs32g050_hpd_step_in_handle(port_dev, last_port_status);
		return 0;
	}

	// hpd step out
	if (is_hpd_high(last_port_status)) {
		cs32g050_hpd_step_out_handle(port_dev, last_port_status);
		return 0;
	}

	return -EINVAL;
}

static void cs32g050_dock_dev_handle(struct cs32g050_port_device *port_dev, u16 port_status, u16 last_port_status)
{
	int type = -EPERM;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	if (!is_dp_connected(last_port_status)) { // dp step in
		if (is_usb3_connected(port_status)) // dp & usb
			type = IRQ_HPD_IN_AND_USB31DP_MODE_AND_HOST_IN;
		else // dp
			type = IRQ_HPD_IN_AND_DP_MODE_AND_HOST_IN;

		if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
			pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
	}
}

static void cs32g050_usb_dev_handle(struct cs32g050_port_device *port_dev, u16 port_status, u16 last_port_status)
{
	int type = -EPERM;
	bool usb2_connected = false;
	bool last_usb2_connected = false;
	bool mode_device = false;
	bool last_mode_device = false;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	usb2_connected = is_usb2_connected(port_status);
	last_usb2_connected = is_usb2_connected(last_port_status);
	mode_device = is_mode_device(port_status);
	last_mode_device = is_mode_device(last_port_status);
	if ((last_mode_device) && (!mode_device)) { // charger device mode out
		type = IRQ_HPD_OUT_AND_USB31_MODE_AND_DEVICE_OUT;
		if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
			pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
		last_usb2_connected = false;
		msleep(100);
	}

	if ((last_usb2_connected) && (!usb2_connected)) { // usb step out
		if (last_mode_device)
			type = IRQ_HPD_OUT_AND_USB31_MODE_AND_DEVICE_OUT;
		else
			type = IRQ_HPD_OUT_AND_USB31_MODE_AND_HOST_OUT;
	} else if ((!last_usb2_connected) && (usb2_connected)) { // usb step in
		if (mode_device)
			type = IRQ_HPD_IN_AND_USB31_MODE_AND_DEVICE_IN;
		else
			type = IRQ_HPD_IN_AND_USB31_MODE_AND_HOST_IN;
	} else {
		return;
	}

	if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
		pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
}

static void usb2_plug_out_handle(struct cs32g050_port_device *port_dev, u16 last_port_status)
{
	int type = -EPERM;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	if (is_mode_device(last_port_status))
		type = IRQ_HPD_OUT_AND_NC_MODE_AND_DEVICE_OUT;
	else
		type = IRQ_HPD_OUT_AND_NC_MODE_AND_HOST_OUT;

	if (cs32g050_event_notify_by_type(port_dev, type, last_port_status) != 0)
		pr_err("%s: cs32g050_event_notify_by_type failed type = %d\n", __func__, type);
}

static void cs32g050_port_status_parse(struct cs32g050_port_device *port_dev, u16 port_status)
{
	u16 last_port_status = 0;
	if (!port_dev) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}
	// update port0 last_port_status to adapt port0 out conditon
	if (port_dev->port_id == 0 && change_last_status_flag != 0) {
		if (change_last_status_flag == 1) {
			port_dev->last_port_status = port_dev->last_port_status & (~CS32G050_USB_DATA_ROLE); //set last_port_status bit 7 to 0,host
		} else {
			port_dev->last_port_status = port_dev->last_port_status | CS32G050_USB_DATA_ROLE; //set last_port_status bit 7 to 1,device
		}
		change_last_status_flag = 0;
	}

	last_port_status = port_dev->last_port_status;
	port_dev->last_port_status = port_status;
	if (is_data_connected(port_status)) {
		port_dev->plug_orien = get_plug_orien(port_status);

		if (is_dp_connected(port_status)) { // dp or dock device in
			if (cs32g050_dp_dev_handle(port_dev, port_status, last_port_status) != 0)
				cs32g050_dock_dev_handle(port_dev, port_status, last_port_status);
		} else { // usb device in
			cs32g050_usb_dev_handle(port_dev, port_status, last_port_status);
		}
	} else {
		port_dev->plug_orien = get_plug_orien(last_port_status);

		if (is_hpd_high(last_port_status)) { // hpd step out
			set_dp_status(port_dev->port_id, false);
			cs32g050_hpd_step_out_handle(port_dev, last_port_status);
			msleep(100);
		}

		if (is_usb2_connected(last_port_status)) // usb device out
			usb2_plug_out_handle(port_dev, last_port_status);
	}
}

static void cs32g050_port_handle(struct cs32g050_port_device *port_dev)
{
	u16 port_status = 0;
	if ((!port_dev) || (!(port_dev->client))) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	if (cs32g050_clean_irq(port_dev->client, CS32G050_CLEAN_I2C_IRQ_CMD) != 0) {
		pr_err("%s: clean_i2c_irq failed\n", __func__);
		return;
	}

	port_status = cs32g050_read_port_status(port_dev->client);
	if (port_status == CS32G050_READ_STATUS_FAIL) {
		pr_err("%s: cs32g050_read_port_status failed\n", __func__);
		return;
	}
	pr_err("%s: origin read port[%d] status = 0X%X\n", __func__, port_dev->port_id, port_status);
	if (port_dev->port_id == 0) {
		if (is_mode_device(port_status)) {
			if (g_debug_switch) {
				port0_debug_state = 1;
			} else {
				port_status &= (~CS32G050_USB_DATA_ROLE);
				port0_debug_state = 2;
			}
		} else {
			port0_debug_state = 0;
		}
		port0_plug_orien = port_dev->plug_orien;
	} else {
		port_status &= (~CS32G050_USB_DATA_ROLE);
	}
	pr_err("%s: after modify port[%d] status = 0X%X\n", __func__, port_dev->port_id, port_status);

	cs32g050_port_status_parse(port_dev, port_status);
}

static irqreturn_t cs32g050_port_irq_handler(int irq, void *data)
{
	struct cs32g050_dispatcher *dispatcher = NULL;
	if (!data)
		return IRQ_HANDLED;

	dispatcher = (struct cs32g050_dispatcher *)data;
	queue_work(dispatcher->wq, &dispatcher->work);
	return IRQ_HANDLED;
}

static void cs32g050_port_handle_work(struct work_struct *work)
{
	struct cs32g050_port_device *port_dev = NULL;
	struct cs32g050_port_device *tmp = NULL;
	struct cs32g050_dispatcher *dispatcher = NULL;
	if (!work) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	dispatcher = container_of(work, struct cs32g050_dispatcher, work);
    if (!dispatcher) {
		pr_err("%s: dispatcher is null\n", __func__);
		return;       
    }
	list_for_each_entry_safe(port_dev, tmp, &dispatcher->dev_list, node)
		cs32g050_port_handle(port_dev);
}

static struct cs32g050_dispatcher
	*cs32g050_create_dispatcher(struct cs32g050_port_device *port_dev, int gpio)
{
	int ret = -EPERM;
	int irq = -EPERM;
	struct cs32g050_dispatcher *dispatcher = NULL;
	if ((!gpio_is_valid(gpio)) || (!port_dev)) {
		pr_err("%s: invalid parameter\n", __func__);
		return NULL;
	}

	ret = gpio_request_one(gpio, GPIOF_IN, "cs32-multi-port");
	if (ret < 0) {
		pr_err("%s: failed to request gpio %d\n", __func__, gpio);
		return NULL;
	}

	dispatcher = kzalloc(sizeof(struct cs32g050_dispatcher), GFP_KERNEL);
	if (!dispatcher) {
		pr_err("%s: no memory for dispatcher\n", __func__);
		gpio_free(gpio);
		return NULL;
	}

	irq = gpio_to_irq(gpio);
	dispatcher->irq = irq;
	dispatcher->gpio = gpio;
	dispatcher->client = port_dev->client;
	INIT_LIST_HEAD(&dispatcher->dev_list);
	INIT_WORK(&dispatcher->work, cs32g050_port_handle_work);
	dispatcher->wq = create_singlethread_workqueue("cs32-multi-port");
	if (!(dispatcher->wq)) {
		pr_err("%s: no workqueue for dispatcher\n", __func__);
		gpio_free(gpio);
		kfree(dispatcher);
		return NULL;
	}

	ret = request_threaded_irq(irq, NULL, cs32g050_port_irq_handler,
		IRQF_SHARED | IRQF_TRIGGER_FALLING | IRQF_NO_SUSPEND | IRQF_ONESHOT,
		"cs32-multi-port", dispatcher);
	if (ret < 0) {
		pr_err("%s: request irq failed\n", __func__);
		gpio_free(gpio);
		destroy_workqueue(dispatcher->wq);
		kfree(dispatcher);
		return NULL;
	}

	return dispatcher;
}

static struct list_head dispatcher_list = LIST_HEAD_INIT(dispatcher_list);

static struct cs32g050_dispatcher *cs32g050_get_dispatcher(int gpio)
{
	struct cs32g050_dispatcher *dispatcher = NULL;
	if (!gpio_is_valid(gpio)) {
		pr_err("%s: invalid parameter\n", __func__);
		return NULL;
	}

	list_for_each_entry(dispatcher, &dispatcher_list, node) {
		if (dispatcher->gpio == gpio)
			return dispatcher;
	}
	return NULL;
}

static int cs32g050_assign_dispatcher(struct cs32g050_port_device *port_dev)
{
	int gpio = -EPERM;
	struct device_node *np = NULL;
	struct cs32g050_dispatcher *dispatcher = NULL;
	if ((!port_dev) || (!(port_dev->dev)) || (!(port_dev->dev->of_node))) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	np = port_dev->dev->of_node;
	gpio = of_get_named_gpio(np, "gpio_int", 0);
	if (gpio < 0) {
		pr_err("%s: failed to get gpio %d\n", __func__, gpio);
		return -EINVAL;
	}

	if (gpio_direction_input(gpio) < 0) {
		pr_err("%s: failed to set gpio %d as input pin\n", __func__, gpio);
		return -EINVAL;
	}

	dispatcher = cs32g050_get_dispatcher(gpio);
	if (dispatcher != NULL) {
		pr_err("%s: already have dispatcher\n", __func__);
		goto assign_dispatcher;
	}

	dispatcher = cs32g050_create_dispatcher(port_dev, gpio);
	if (!dispatcher) {
		pr_err("%s: failed to create dispatcher\n", __func__);
		return -EFAULT;
	}
	list_add_tail(&dispatcher->node, &dispatcher_list);

assign_dispatcher:
	port_dev->dispatcher = dispatcher;
	list_add_tail(&port_dev->node, &dispatcher->dev_list);
	atomic_inc(&dispatcher->ref);
	return 0;
}

static int cs32g050_parse_dts(struct cs32g050_port_device *port_dev)
{
	struct device_node *np = NULL;
	int ret;

	if ((!port_dev) || (!(port_dev->dev)) || (!(port_dev->dev->of_node))) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	np = port_dev->dev->of_node;
	port_dev->first_update_addr = CS32G050_FIRMWARE_UPDATE_FIRST_ADDR;
	port_dev->firmware_update_delay = CS32G050_FIRMWARE_UPDATE_DELAY;
	port_dev->firmware_update_mode = CS32G050_FIRMWARE_UPDATE_DEFAULT_MODE;
	ret = of_property_read_u32(np, "first_update_addr", &port_dev->first_update_addr);
	ret += of_property_read_u32(np, "firmware_update_delay", &port_dev->firmware_update_delay);
	ret += of_property_read_u32(np, "firmware_update_mode", &port_dev->firmware_update_mode);
	ret += of_property_read_u32(np, "port_id", &port_dev->port_id);
	if (ret != 0) {
		pr_err("%s: of_property_read_u32 failed\n", __func__);
		return -EIO;
	}

	return 0;
}

static void cs32g050_fw_update_work(struct work_struct *work)
{
	struct device_node *node = NULL;
	struct cs32g050_port_device *port_dev = NULL;

	if (!work) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}

	port_dev = container_of(work, struct cs32g050_port_device, fw_update_work.work);
	if ((!port_dev) || (!(port_dev->client)) || (!(port_dev->dev)) || (!(port_dev->dev->of_node))) {
		pr_err("%s: port_dev is invalid parameter\n", __func__);
		return;
	}

	node = port_dev->dev->of_node;
	if (port_dev->client->addr != port_dev->first_update_addr)
		wait_for_completion(&g_cs32g050_comp);

	pr_err("%s: firmware update begin client_addr = 0X%X\n", __func__, port_dev->client->addr);
	cs32g050_update(port_dev->client, node, port_dev->firmware_update_mode);
	if (!completion_done(&g_cs32g050_comp))
		complete(&g_cs32g050_comp);

	pr_err("%s: firmware update done client_addr = 0X%X\n", __func__, port_dev->client->addr);
}

static struct file_operations usb_hdc_debug_mode_fops = {
	.owner = THIS_MODULE,
	.open = usb_hdc_debug_mode_open,
	.write = usb_hdc_debug_mode_write,
};

static int usb_hdc_debug_mode_probe()
{
	int ret = 0;
	struct device *i_device = NULL;
	ret = alloc_chrdev_region(&g_devno, 0, 1, STR_DEBUG_NODE);
	if (ret < 0) {
		pr_err("%s: alloc_chrdev_region fail.\n", __func__);
		return ret;
	}
	cdev_init(&g_cdev, &usb_hdc_debug_mode_fops);
	ret = cdev_add(&g_cdev, g_devno, 1);
	if (ret < 0) {
		pr_err("%s: cdev_add fail.\n", __func__);
		return ret;
	}
	g_class = class_create(THIS_MODULE, STR_DEBUG_NODE);
	if (!g_class) {
		pr_err("%s: class_create fail.\n", __func__);
		cdev_del(&g_cdev);
		unregister_chrdev_region(&g_cdev, 1);
		return -EINVAL;
	}
	i_device = device_create(g_class, NULL, g_devno, NULL, STR_DEBUG_NODE);
	if (!i_device) {
		pr_err("%s: device_create fail.\n", __func__);
		cdev_del(&g_cdev);
		unregister_chrdev_region(&g_cdev, 1);
		class_destroy(g_class);
		return -EINVAL;
	}
	pr_err("%s: device create success.\n", __func__);
	return 0;
}

static void usb_hdc_debug_mode_remove()
{
	pr_err("%s: node remove enter.\n", __func__);
	device_destroy(g_class, g_devno);
	cdev_del(&g_cdev);
	class_destroy(g_class);
	unregister_chrdev_region(g_devno, 1);
	pr_err("%s: device remove success.\n", __func__);
}

static int cs32g050_multi_port_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	int ret = -EPERM;
	struct cs32g050_port_device *port_dev = NULL;
	if (!client) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	pr_err("%s: client_addr = 0X%X\n", __func__, client->addr);

	port_dev = devm_kzalloc(&client->dev, sizeof(struct cs32g050_port_device), GFP_KERNEL);
	if (!port_dev) {
		pr_err("%s: devm_kzalloc port_dev failed\n", __func__);
		return -ENOMEM;
	}
	port_dev->dev = &client->dev;
	port_dev->client = client;
	port_dev->last_port_status = 0;

	ret = cs32g050_parse_dts(port_dev);
	if (ret != 0) {
		pr_err("%s: cs32g050 parse dts failed\n", __func__);
		devm_kfree(&client->dev, port_dev);
		return ret;
	}
	pr_err("%s: port_id = %d\n", __func__, port_dev->port_id);

	ret = cs32g050_assign_dispatcher(port_dev);
	if (ret != 0) {
		pr_err("%s: cs32g050_assign_dispatcher failed\n", __func__);
		devm_kfree(&client->dev, port_dev);
		return ret;
	}

	i2c_set_clientdata(client, port_dev);
	INIT_DELAYED_WORK(&port_dev->fw_update_work, cs32g050_fw_update_work);
    if (!(port_dev->dispatcher)) {
        pr_err("%s: port_dev->dispatcher is null\n", __func__);
		return -EINVAL;
    }
	queue_work(port_dev->dispatcher->wq, &port_dev->dispatcher->work);
	(void)flush_work(&port_dev->dispatcher->work);
	schedule_delayed_work(&port_dev->fw_update_work, msecs_to_jiffies(port_dev->firmware_update_delay));

	pr_err("%s: port[%d] success\n", __func__, port_dev->port_id);
	return 0;
}

static int cs32g050_multi_port_remove(struct i2c_client *client)
{
	pr_err("%s: driver remove enter\n", __func__);
	struct cs32g050_port_device *port_dev = NULL;
	struct cs32g050_dispatcher *dispatcher = NULL;
	if (!client) {
		pr_err("%s: invalid parameter\n", __func__);
		return -EINVAL;
	}

	port_dev = i2c_get_clientdata(client);
    if ((!port_dev) || (!(port_dev->dispatcher))) {
		pr_err("%s: port_dev is invalid parameter\n", __func__);
		return -EINVAL;    
    }
	dispatcher = port_dev->dispatcher;

	list_del(&port_dev->node);

	if (atomic_dec_return(&port_dev->dispatcher->ref) == 0) {
		list_del(&dispatcher->node);
		gpio_free(dispatcher->gpio);
		destroy_workqueue(dispatcher->wq);
		kfree(dispatcher);
	}
	return 0;
}

int cs32g050_get_dp_status(void)
{
	return g_dp_status[0] | g_dp_status[1] | g_dp_status[2];
}

MODULE_DEVICE_TABLE(i2c, cs32g050_multi_port_drv);
const static struct of_device_id cs32g050_multi_port_of_match[] = {
	{
		.compatible = "cs32g050,multi-port",
		.data = NULL,
	},
	{},
};

static int cs32g050_dev2irq(struct cs32g050_port_device *port_dev)
{
    struct device_node *np = NULL;
    np = port_dev->dev->of_node;
    int gpio = of_get_named_gpio(np, "gpio_int", 0);
    int irq = gpio_to_irq(gpio);
    return irq;
}

static void cs32g050_last_port_storage(struct cs32g050_port_device *port_dev)
{
	u16 port_status = 0;
	if ((!port_dev) || (!(port_dev->client))) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}
	if (cs32g050_clean_irq(port_dev->client, CS32G050_CLEAN_I2C_IRQ_CMD) != 0) {
		pr_err("%s: clean_i2c_irq failed\n", __func__);
		return;
	}
	port_status = cs32g050_read_port_status(port_dev->client);
	if (port_status == CS32G050_READ_STATUS_FAIL) {
		pr_err("%s: cs32g050_read_port_status failed\n", __func__);
		return;
	}
	cs32g050_modify_port_status(port_dev, &port_status);
	g_last_port_status[port_dev->port_id] = port_status;
	pr_err("%s: storage port[%d] status = 0X%X\n", __func__, port_dev->port_id, port_status);
}
 
static void cs32g050_last_port_update(struct cs32g050_port_device *port_dev)
{
	u16 port_status = 0;
	if ((!port_dev) || (!(port_dev->client))) {
		pr_err("%s: invalid parameter\n", __func__);
		return;
	}
	if (cs32g050_clean_irq(port_dev->client, CS32G050_CLEAN_I2C_IRQ_CMD) != 0) {
		pr_err("%s: clean_i2c_irq failed\n", __func__);
		return;
	}
	port_status = cs32g050_read_port_status(port_dev->client);
	if (port_status == CS32G050_READ_STATUS_FAIL) {
		pr_err("%s: cs32g050_read_port_status failed\n", __func__);
		return;
	}
	cs32g050_modify_port_status(port_dev, &port_status);
	if (port_status == g_last_port_status[port_dev->port_id]) {
		pr_err("%s: port[%d] status = 0X%X, did not change\n", __func__, port_dev->port_id, port_status);
		return;
	}
	port_dev->last_port_status = g_last_port_status[port_dev->port_id];
	pr_err("%s: port[%d] status = 0X%X, different from last_status = 0X%X \n", __func__, port_dev->port_id, port_status, port_dev->last_port_status);
	if (is_data_connected(port_status) && is_data_connected(port_dev->last_port_status)) {
		cs32g050_port_status_parse(port_dev, 0);
		msleep(100);
	}
	cs32g050_port_status_parse(port_dev, port_status);
}

static int cs32g050_multi_port_pm_freeze(struct device *dev)
{
	struct cs32g050_port_device *port_dev = (struct cs32g050_port_device*)(dev->driver_data);
	struct cs32g050_dispatcher *dispatcher = port_dev->dispatcher;
	struct cs32g050_port_device *port_dev_index = NULL;
	struct cs32g050_port_device *tmp = NULL;
	if (!dispatcher) {
		pr_err("%s: dispatcher is null\n", __func__);
		return 0;
    }
	list_for_each_entry_safe(port_dev_index, tmp, &dispatcher->dev_list, node) {
		cs32g050_last_port_storage(port_dev_index);
	}
	return 0;
}
 
static int cs32g050_multi_port_pm_restore(struct device *dev)
{
	struct cs32g050_port_device *port_dev = (struct cs32g050_port_device*)(dev->driver_data);
	struct cs32g050_dispatcher *dispatcher = port_dev->dispatcher;
	struct cs32g050_port_device *port_dev_index = NULL;
	struct cs32g050_port_device *tmp = NULL;
	if (!dispatcher) {
		pr_err("%s: dispatcher is null\n", __func__);
		return 0;
    }
	list_for_each_entry_safe(port_dev_index, tmp, &dispatcher->dev_list, node) {
		cs32g050_last_port_update(port_dev_index);
	}
	return 0;
}

static int cs32g050_multi_port_pm_suspend(struct device *dev)
{
	if (!is_ulsr()) {
		return 0;
	}
	cs32g050_multi_port_pm_freeze(dev);

	struct cs32g050_port_device *port_dev = (struct cs32g050_port_device*)(dev->driver_data);
	int irq = cs32g050_dev2irq(port_dev);
	disable_irq(irq);
	pr_err("%s: disable irq %d\n", __func__, irq);
	return 0;
}
 
static int cs32g050_multi_port_pm_resume(struct device *dev)
{
	if (!is_ulsr()) {
		return 0;
	}
	struct cs32g050_port_device *port_dev = (struct cs32g050_port_device*)(dev->driver_data);
	int irq = cs32g050_dev2irq(port_dev);
	enable_irq(irq);
	pr_err("%s: enable irq %d\n", __func__, irq);

	cs32g050_multi_port_pm_restore(dev);
	return 0;
}

static const struct dev_pm_ops cs32g050_multi_port_pm_ops = {
    .suspend = cs32g050_multi_port_pm_suspend,
    .resume = cs32g050_multi_port_pm_resume,
    .freeze = cs32g050_multi_port_pm_freeze,
    .restore = cs32g050_multi_port_pm_restore,
};

static struct i2c_driver cs32g050_multi_port_driver = {
	.probe = cs32g050_multi_port_probe,
	.remove = cs32g050_multi_port_remove,
	.driver = {
		.name = "cs32g050_multi_port_drv",
		.owner = THIS_MODULE,
		.pm = &cs32g050_multi_port_pm_ops,
		.of_match_table = of_match_ptr(cs32g050_multi_port_of_match),
	},
};

static int __init cs32g050_multi_port_init(void)
{
	int ret = i2c_add_driver(&cs32g050_multi_port_driver);
	if (!g_debug_node_exist) {
		if (usb_hdc_debug_mode_probe() == 0) {
			g_debug_node_exist = true;
		}
	}
	if (ret != 0)
		pr_err("%s: i2c_add_driver error!!!\n", __func__);
	return ret;
}

static void __exit cs32g050_multi_port_exit(void)
{
	i2c_del_driver(&cs32g050_multi_port_driver);
	if (g_debug_node_exist) {
		usb_hdc_debug_mode_remove();
		g_debug_node_exist = false;
	}
}


late_initcall(cs32g050_multi_port_init);
module_exit(cs32g050_multi_port_exit);

MODULE_LICENSE("GPL v2");
MODULE_DESCRIPTION("cs32g050 multi port driver");
MODULE_AUTHOR("Huawei Technologies Co., Ltd.");