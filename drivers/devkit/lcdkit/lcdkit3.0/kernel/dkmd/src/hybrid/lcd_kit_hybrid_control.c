// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_kit_hybrid_control.c
 *
 * source file for hybrid switch control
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
#include "lcd_kit_hybrid_control.h"

#include <linux/mutex.h>
#include "securec.h"
#include "lcd_kit_hybrid_swctrl.h"
#include "lcd_kit_hybrid_aod.h"
#include "lcd_kit_hybrid_force.h"
#include "lcd_kit_hybrid_core.h"
#include "huawei_ts_kit_hybrid_core.h"
#include "ext_sensorhub_inner_cmd.h"
#include "lcd_kit_adapt.h"

#define CREATE_TRACE_POINTS
#include "lcd_kit_hybrid_trace.h"

#define STATUS_IDLE 0xdc
#define STATUS_NORMAL 0x9c
#define STATUS_POWERON 0x08
#define STATUS_NOPOWER 0x00

enum display_ddic_id {
	UNKNOWN_DDIC_ID = 0,
	VXN_DDIC_ID = 1,
	OTHER_DDIC_ID = 2,
};

static bool hybrid_check_power_on(struct display_hybrid_ctrl *display_ctrl)
{
	if (!display_ctrl || !display_ctrl->dpu_composer)
		return false;

	return display_ctrl->dpu_composer->comp.power_on;
}

static void hybrid_dss_on(struct display_hybrid_ctrl *display_ctrl)
{
	if (!display_ctrl || !display_ctrl->dpu_composer || !display_ctrl->composer_on)
		return;

	display_ctrl->skip_panel_onoff = true;
	display_ctrl->composer_on(&display_ctrl->dpu_composer->comp);
	display_ctrl->skip_panel_onoff = false;
}

static void hybrid_dss_off(struct display_hybrid_ctrl *display_ctrl)
{
	if (!display_ctrl || !display_ctrl->dpu_composer || !display_ctrl->composer_off)
		return;

	display_ctrl->skip_panel_onoff = true;
	display_ctrl->dpu_composer->comp.is_fake_power_off = true;
	display_ctrl->composer_off(&display_ctrl->dpu_composer->comp, 0);
	display_ctrl->skip_panel_onoff = false;
}

static bool lcd_kit_check_vxn_panel(struct display_hybrid_ctrl *display_ctrl)
{
	int ret;
	u8 read_value = 0;
	int panel_id = lcd_kit_get_active_panel_id();
	static enum display_ddic_id ddic_id = UNKNOWN_DDIC_ID;

	LCD_KIT_INFO("get in\n");

	if (ddic_id == VXN_DDIC_ID)
		return true;

	if (ddic_id)
		return false;

	ret = lcd_kit_cmds_rx(panel_id, NULL, &read_value, sizeof(read_value),
				  &display_ctrl->hybrid_info.ddic_id_cmds);
	if (ret) {
		LCD_KIT_WARNING("mipi rx failed!\n");
		return false;
	}

	LCD_KIT_INFO("ddic_id 0x%x\n", read_value);

	if (read_value == display_ctrl->hybrid_info.vxn_id) {
		ddic_id = VXN_DDIC_ID;
		return true;
	}

	ddic_id = OTHER_DDIC_ID;
	return false;
}

static int lcd_kit_set_off(struct display_hybrid_ctrl *display_ctrl)
{
	int ret;
	u8 read_value = 0;
	int panel_id = lcd_kit_get_active_panel_id();

	if (!hybrid_control_check()) {
		LCD_KIT_WARNING("do not hold !\n");
		return 0;
	}
	/* power on */
	if (display_ctrl->display_sw_ops)
		display_ctrl->display_sw_ops->power_control(display_ctrl->display_sw_ops, 1);
	hybrid_dss_on(display_ctrl);

	ret = lcd_kit_cmds_rx(panel_id, NULL, &read_value, sizeof(read_value),
				  &display_ctrl->hybrid_info.status_cmds);
	if (ret)
		LCD_KIT_WARNING("mipi rx failed!\n");
	LCD_KIT_INFO("get LCD status:%02x!\n", read_value);

	ret = 0;
	if (read_value != STATUS_POWERON) {
		if (get_hybrid_common_ops()->panel_off_lp)
			ret = get_hybrid_common_ops()->panel_off_lp(panel_id, NULL);
	}

	hybrid_dss_off(display_ctrl);
	/* power off */
	if (display_ctrl->display_sw_ops)
		display_ctrl->display_sw_ops->power_control(display_ctrl->display_sw_ops, 0);

	return ret;
}

int lcd_kit_set_normal(struct display_hybrid_ctrl *display_ctrl)
{
	int ret;
	u8 read_value = 0;
	bool vxn_panel = false;
	int panel_id = lcd_kit_get_active_panel_id();

	if (!hybrid_control_check()) {
		LCD_KIT_WARNING("do not hold !\n");
		return 0;
	}

	ret = lcd_kit_cmds_rx(panel_id, NULL, &read_value, sizeof(read_value),
				  &display_ctrl->hybrid_info.status_cmds);
	if (ret)
		LCD_KIT_WARNING("mipi rx failed!\n");

	LCD_KIT_INFO("get LCD status:%02x!\n", read_value);
	ret = 0;
	switch (read_value) {
	case 0x1c:
	case STATUS_NORMAL:
		LCD_KIT_INFO("get normal status\n");
		ret = lcd_kit_cmds_tx(panel_id, NULL, &display_ctrl->hybrid_info.te_on_cmds);
		break;
	case STATUS_IDLE:
		LCD_KIT_INFO("get idle status\n");
		ret = lcd_kit_cmds_tx(panel_id, NULL, &display_ctrl->hybrid_info.alpm_exit_cmds);
		if (ret)
			break;
		/* te on */
		ret = lcd_kit_cmds_tx(panel_id, NULL, &display_ctrl->hybrid_info.te_on_cmds);
		break;
	case STATUS_NOPOWER:
		if (get_hybrid_common_ops()->panel_power_on)
			ret = get_hybrid_common_ops()->panel_power_on(panel_id, NULL);
		/* fall-through */
	default:
		vxn_panel = lcd_kit_check_vxn_panel(display_ctrl);
		LCD_KIT_INFO("end initial code, vxn_panel:%d\n", vxn_panel);
		lcd_kit_set_aod_panel_state(panel_id, 0);
		if (get_hybrid_common_ops()->panel_on_lp)
			ret = get_hybrid_common_ops()->panel_on_lp(panel_id, NULL);
		lcd_kit_set_aod_panel_state(panel_id, 1);
	}

	return ret;
}

static int hybrid_on_switch_mcu_with_aim_state(struct display_hybrid_ctrl *display_ctrl,
	u8 aim_state)
{
	int ret;
	int panel_id = lcd_kit_get_active_panel_id();

	LCD_KIT_INFO("get in\n");

	mutex_lock(&display_ctrl->hybrid_lock);
	LCD_HYBRID_TRACE_BEGIN(__func__);
	if (!hybrid_control_check()) {
		LCD_KIT_INFO("do not hold display control, do nothing\n");
		LCD_HYBRID_TRACE_END(__func__);
		mutex_unlock(&display_ctrl->hybrid_lock);
		return 0;
	}

	display_ctrl->hybrid_control_switching = true;
	/* send ts event */
	send_hybrid_ts_cmd(TS_KIT_HYBRID_NORMAL_TO_MCU);
	/* te off & irq */
	if (hybrid_check_power_on(display_ctrl)) {
		ret = lcd_kit_cmds_tx(panel_id, NULL, &display_ctrl->hybrid_info.te_off_cmds);
		if (ret != LCD_KIT_OK)
			LCD_KIT_ERR("send te off cmds error\n");
	}

	/* real dss off */
	hybrid_dss_off(display_ctrl);
	/* send on state to mcu */
	if (display_ctrl->display_sw_ops)
		display_ctrl->display_sw_ops->send_hybrid_state(display_ctrl->display_sw_ops,
			aim_state);
	/* request control to mcu */
	hybrid_request_display(0);
	display_ctrl->hybrid_control_switching = false;
	LCD_HYBRID_TRACE_END(__func__);
	mutex_unlock(&display_ctrl->hybrid_lock);
	/* need display off by hybrid FWK */
	return 0;
}

int hybrid_on_switch_mcu(struct display_hybrid_ctrl *display_ctrl)
{
	hybrid_on_switch_mcu_with_aim_state(display_ctrl, DISPLAY_ON);
	return 0;
}

int hybrid_str_switch_mcu(struct display_hybrid_ctrl *display_ctrl)
{
	hybrid_on_switch_mcu_with_aim_state(display_ctrl, DISPLAY_ON_STR);
	return 0;
}

int hybrid_idle_switch_mcu(struct display_hybrid_ctrl *display_ctrl)
{
	return 0;
}

int hybrid_off_switch_mcu(struct display_hybrid_ctrl *display_ctrl)
{
	int ret;
	int panel_id = lcd_kit_get_active_panel_id();

	LCD_KIT_INFO("get in\n");

	mutex_lock(&display_ctrl->hybrid_lock);
	if (!hybrid_control_check()) {
		LCD_KIT_INFO("do not hold display control, do nothing\n");
		mutex_unlock(&display_ctrl->hybrid_lock);
		return 0;
	}

	display_ctrl->hybrid_control_switching = true;
	/* send ts event */
	send_hybrid_ts_cmd(TS_KIT_HYBRID_SLEEP_TO_MCU);
	/* te off & irq */
	if (hybrid_check_power_on(display_ctrl)) {
		ret = lcd_kit_cmds_tx(panel_id, NULL, &display_ctrl->hybrid_info.te_off_cmds);
		if (ret != LCD_KIT_OK)
			LCD_KIT_ERR("send te off cmds error\n");
	}

	/* real dss off */
	hybrid_dss_off(display_ctrl);
	/* send on state to mcu */
	if (display_ctrl->display_sw_ops)
		display_ctrl->display_sw_ops->send_hybrid_state(display_ctrl->display_sw_ops, DISPLAY_OFF);
	/* request control to mcu */
	hybrid_request_display(0);
	display_ctrl->hybrid_control_switching = false;
	mutex_unlock(&display_ctrl->hybrid_lock);
	return 0;
}

int hybrid_on_switch_ap(struct display_hybrid_ctrl *display_ctrl)
{
	LCD_KIT_INFO("get in\n");

	mutex_lock(&display_ctrl->hybrid_lock);
	LCD_HYBRID_TRACE_BEGIN(__func__);
	if (hybrid_control_check())
		LCD_KIT_INFO("already hold display control, do nothing\n");

	display_ctrl->hybrid_control_switching = true;
	send_hybrid_ts_cmd(TS_KIT_HYBRID_NORMAL_TO_AP);
	/* request control to ap */
	hybrid_request_display(1);
	/* power on */
	if (display_ctrl->display_sw_ops)
		display_ctrl->display_sw_ops->power_control(display_ctrl->display_sw_ops, 1);

	hybrid_dss_on(display_ctrl);
	/* initial code */
	lcd_kit_set_normal(display_ctrl);

	display_ctrl->hybrid_control_switching = false;
	LCD_HYBRID_TRACE_END(__func__);
	mutex_unlock(&display_ctrl->hybrid_lock);
	return 0;
}

int hybrid_off_switch_ap(struct display_hybrid_ctrl *display_ctrl)
{
	LCD_KIT_INFO("get in\n");

	mutex_lock(&display_ctrl->hybrid_lock);

	if (hybrid_control_check())
		LCD_KIT_INFO("already hold display control, do nothing\n");

	display_ctrl->hybrid_control_switching = true;
	send_hybrid_ts_cmd(TS_KIT_HYBRID_SLEEP_TO_AP);
	/* request control to ap */
	hybrid_request_display(1);

	/* initial code */
	lcd_kit_set_off(display_ctrl);

	display_ctrl->hybrid_control_switching = false;
	mutex_unlock(&display_ctrl->hybrid_lock);
	return 0;
}

int hybrid_idle_switch_ap(struct display_hybrid_ctrl *display_ctrl)
{
	return 0;
}

int lcd_kit_status_check(struct display_hybrid_ctrl *display_ctrl)
{
	u8 read_value52 = 0;
	u8 read_value54 = 0;
	u8 read_value0d = 0;
	u8 read_value0e = 0;
	u8 read_value0f = 0;
	u8 all_pixel_on = 0x10; /* register value 0x10 for all pixel on */

	int panel_id = lcd_kit_get_active_panel_id();

	if (!hybrid_control_check()) {
		LCD_KIT_INFO("control not at\n");
		return 0;
	}

	lcd_kit_cmds_rx(panel_id, NULL, &read_value52, sizeof(read_value52),
		&display_ctrl->hybrid_info.status_cmds_52);
	lcd_kit_cmds_rx(panel_id, NULL, &read_value54, sizeof(read_value54),
		&display_ctrl->hybrid_info.status_cmds_54);
	lcd_kit_cmds_rx(panel_id, NULL, &read_value0d, sizeof(read_value0d),
		&display_ctrl->hybrid_info.status_cmds_0d);
	lcd_kit_cmds_rx(panel_id, NULL, &read_value0e, sizeof(read_value0e),
		&display_ctrl->hybrid_info.status_cmds_0e);
	lcd_kit_cmds_rx(panel_id, NULL, &read_value0f, sizeof(read_value0f),
		&display_ctrl->hybrid_info.status_cmds_0f);

	LCD_KIT_INFO("read value, 0x52:0x%02x, 0x54:0x%02x, 0x0d:0x%02x, 0x0e:0x%02x, 0x0f:0x%02x\n",
		read_value52, read_value54, read_value0d, read_value0e, read_value0f);

	if ((read_value0d & all_pixel_on) != 0x00) {
		LCD_KIT_ERR("0x0D reg is all pixel on\n");
		return -EFAULT;
	}

	return 0;
}
