// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_kit_hybrid_core.c
 *
 * source file for hybrid switch core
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
#include "lcd_kit_hybrid_core.h"

#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/device.h>
#include <linux/mutex.h>
#ifdef CONFIG_HISYSEVENT
#include <dfx/hiview_hisysevent.h>
#endif
#include "securec.h"
#include "lcd_kit_hybrid_swctrl.h"
#include "lcd_kit_hybrid_aod.h"
#include "lcd_kit_hybrid_force.h"
#include "huawei_ts_kit_hybrid_core.h"
#include "ext_sensorhub_inner_cmd.h"
#include "lcd_kit_adapt.h"
#include "lcd_kit_hybrid_control.h"
#include "lcd_kit_hybrid_chipid_trans.h"
#include "lcd_kit_hybrid_force.h"

#define MAX_BUF_LEN 60
#define DISPLAY_STR_CTRL  0x07
#ifdef CONFIG_HISYSEVENT
#define HISYSEVENT_BUF_SIZE 100
#endif

static DEFINE_MUTEX(ctrl_hybrid_mode_lock);

struct hybrid_handler {
	enum hybrid_mode mode;
	int (*hybrid_handle)(struct display_hybrid_ctrl *display_ctrl);
};

static struct lcd_kit_common_ops hybrid_common_ops;

static struct display_hybrid_ctrl *display_ctrl;

static struct hybrid_handler handle_table[] = {
	/* switch to mcu */
	{ HYBRID_ON_SWITCH_MCU, hybrid_on_switch_mcu },
	{ HYBRID_IDLE_SWITCH_MCU, hybrid_idle_switch_mcu },
	{ HYBRID_OFF_SWITCH_MCU, hybrid_off_switch_mcu },
	/* switch to ap */
	{ HYBRID_ON_SWITCH_AP, hybrid_on_switch_ap },
	{ HYBRID_OFF_SWITCH_AP, hybrid_off_switch_ap},
	{ HYBRID_IDLE_SWITCH_AP, hybrid_idle_switch_ap},

	/* aod on */
	{ HYBRID_ALPM_ON_HIGH_LIGHT, alpm_on_high_light },
	{ HYBRID_ALPM_ON_LOW_LIGHT, alpm_on_low_light },
	{ HYBRID_ALPM_ON_MIDDLE_LIGHT, alpm_on_middle_light },
	{ HYBRID_ALPM_ON_HBM_LIGHT, alpm_on_hbm_light },
	{ HYBRID_ALPM_ON_NO_LIGHT, alpm_on_no_light },
	/* aod send frame */
	{ HYBRID_ALPM_TE_ON, alpm_send_frame },
	{ HYBRID_ALPM_EXIT, alpm_exit },
	{ HYBRID_ALPM_ENTER, alpm_enter },

	/* enter str mode */
	{ HYBRID_ON_SWITCH_STR, hybrid_str_switch_mcu },
	{ HYBRID_OFF_SWITCH_STR, hybrid_on_switch_ap },
};

struct lcd_kit_common_ops *get_hybrid_common_ops(void)
{
	return &hybrid_common_ops;
}

static int32_t hybrid_composer_on_hook(struct composer *comp)
{
	LCD_KIT_INFO("get in\n");
	if (display_ctrl->hybrid_control_switching || !hybrid_control_check())
		return 0;

	return display_ctrl->composer_on(comp);
}

static int32_t hybrid_composer_off_hook(struct composer *comp, int32_t off_mode)
{
	LCD_KIT_INFO("get in\n");
	if (display_ctrl->hybrid_control_switching || !hybrid_control_check())
		return 0;

	return display_ctrl->composer_off(comp, off_mode);
}

static int32_t hybrid_composer_present_hook(struct composer *comp, void *frame)
{
	if (display_ctrl->hybrid_control_switching || !hybrid_control_check())
		return 0;

	return display_ctrl->composer_present(comp, frame);
}

static void mipi_switch_handle(int cmd, int data)
{
	u32 panel_id = lcd_kit_get_active_panel_id();

	if ((cmd == DISPLAY_STR_CTRL) && (data == 0))
		lcd_kit_hybrid_mode(panel_id, HYBRID_OFF_SWITCH_STR);
}

static int lcd_kit_hybrid_power_on(int panel_id, void *hld)
{
	int ret = 0;

	LCD_KIT_INFO("get in");
	if (display_ctrl && display_ctrl->skip_panel_onoff)
		return 0;

	if (!hybrid_control_check())
		return 0;
	if (display_ctrl->display_sw_ops) {
		LCD_KIT_INFO("Send power on cmd to mcu...\n");
		ret = display_ctrl->display_sw_ops->power_control(display_ctrl->display_sw_ops, 1);
		if (ret >= 0)
			return ret;
	}
	LCD_KIT_INFO("power on in mcu, ret: %d, fallback to ap side\n", ret);
	return hybrid_common_ops.panel_power_on(panel_id, hld);
}

static int lcd_kit_hybrid_power_off(int panel_id, void *hld)
{
	int ret = 0;

	LCD_KIT_INFO("get in");
	if (display_ctrl && display_ctrl->skip_panel_onoff)
		return 0;

	if (!hybrid_control_check())
		return 0;

	if (display_ctrl->display_sw_ops) {
		LCD_KIT_INFO("Send power off cmd to mcu...\n");
		ret = display_ctrl->display_sw_ops->power_control(display_ctrl->display_sw_ops, 0);
		if (ret >= 0)
			return ret;
	}
	LCD_KIT_INFO("power off in mcu, ret: %d, fallback to ap side\n", ret);
	return hybrid_common_ops.panel_power_off(panel_id, hld);
}

static int lcd_kit_hybrid_on_lp(int panel_id, void *hld)
{
	int ret;

	LCD_KIT_INFO("get in");
	if (display_ctrl && display_ctrl->skip_panel_onoff)
		return 0;

	if (!hybrid_control_check())
		return 0;

	ret = hybrid_common_ops.panel_on_lp(panel_id, hld);
	send_hybrid_ts_cmd(TS_KIT_HYBRID_RESUME);

	return ret;
}

static int lcd_kit_hybrid_mipi_switch(int panel_id, void *hld)
{
	if (display_ctrl->hybrid_control_switching || !hybrid_control_check())
		return 0;

	/* power on */
	if (display_ctrl->display_sw_ops)
		display_ctrl->display_sw_ops->power_control(display_ctrl->display_sw_ops, 1);

	return 0;
}

static int lcd_kit_hybrid_mipi_switch_on_lp(int panel_id, void *hld)
{
	if (display_ctrl->hybrid_control_switching || !hybrid_control_check())
		return 0;

	lcd_kit_set_normal(display_ctrl);
	send_hybrid_ts_cmd(TS_KIT_HYBRID_RESUME);

	return 0;
}

static int lcd_kit_hybrid_off_lp(int panel_id, void *hld)
{
	LCD_KIT_INFO("get in");
	if (display_ctrl && display_ctrl->skip_panel_onoff)
		return 0;

	if (!hybrid_control_check())
		return 0;

	send_hybrid_ts_cmd(TS_KIT_HYBRID_SUSPEND);
	return hybrid_common_ops.panel_off_lp(panel_id, hld);
}

int lcd_kit_hybrid_mode(u32 panel_id, enum hybrid_mode mode)
{
	int i;
	int ret = 0;

	LCD_KIT_INFO("get in mode send:%u\n", mode);
	if (!display_ctrl)
		return -EFAULT;

	mutex_lock(&ctrl_hybrid_mode_lock);
	if (display_ctrl->current_state == HYBRID_ON_SWITCH_STR &&
		mode != HYBRID_OFF_SWITCH_STR) {
		mutex_unlock(&ctrl_hybrid_mode_lock);
		LCD_KIT_INFO("cur mode: STR, err mode:%u\n", mode);
		return -EFAULT;
	}
	display_ctrl->current_state = mode;

	/* match mode and handle */
	for (i = 0; i < ARRAY_SIZE(handle_table); ++i) {
		if (mode != handle_table[i].mode)
			continue;
		if (handle_table[i].hybrid_handle)
			ret = handle_table[i].hybrid_handle(display_ctrl);

		mutex_unlock(&ctrl_hybrid_mode_lock);
		LCD_KIT_INFO("get out mode send:%u\n", mode);
		return ret;
	}
	mutex_unlock(&ctrl_hybrid_mode_lock);
	return -EINVAL;
}

static int lcd_kit_hybrid_sr_notify(struct notifier_block *notify_block,
	unsigned long mode, void *unused)
{
	if (!display_ctrl) {
		LCD_KIT_ERR("display_ctrl is invalid!\n");
		return 0;
	}

	switch (mode) {
	case PM_POST_SUSPEND:
		LCD_KIT_INFO("get in PM_POST_SUSPEND, resume");
		up(&display_ctrl->sr_wake_sema);
		break;
	case PM_SUSPEND_PREPARE:
		LCD_KIT_INFO("get in PM_SUSPEND_PREPARE, suspend");
		if (down_interruptible(&display_ctrl->sr_wake_sema))
			LCD_KIT_ERR("down sr wake sema error");
		break;
	default:
		break;
	}

	return 0;
}

static struct notifier_block g_lcdkit_sr_notifier = {
	.notifier_call = lcd_kit_hybrid_sr_notify,
	.priority = INT_MIN,
};

static void lcd_kit_set_common_ops(void)
{
	if (!common_ops)
		return;

	common_ops->panel_power_on = lcd_kit_hybrid_power_on;
	common_ops->panel_power_off = lcd_kit_hybrid_power_off;
	common_ops->panel_on_lp = lcd_kit_hybrid_on_lp;
	common_ops->panel_off_lp = lcd_kit_hybrid_off_lp;
	common_ops->panel_mipi_switch = lcd_kit_hybrid_mipi_switch;
	common_ops->panel_mipi_switch_on_lp = lcd_kit_hybrid_mipi_switch_on_lp;
}

static ssize_t lcd_kit_hybrid_read(struct file *file, char __user *buf, size_t count, loff_t *pos)
{
	int ret;
	/* 2 char string */
	char str[2] = { 0 };
	bool control = hybrid_control_check();

	LCD_KIT_INFO("get in\n");
	if (count < sizeof(str)) {
		LCD_KIT_ERR("param count is invalid\n");
		return -EINVAL;
	}

	str[0] = control ? '1' : '0';

	ret = copy_to_user(buf, str, sizeof(str));
	if (ret != 0) {
		LCD_KIT_ERR("copy to user buffer failed\n");
		return -EFAULT;
	}

	return count;
}

static ssize_t lcd_kit_hybrid_write(struct file *file, const char __user *data,
	size_t len, loff_t *ppos)
{
	int ret;
	int mode = 0;
	char buf[MAX_BUF_LEN];
	u32 panel_id = lcd_kit_get_active_panel_id();

	LCD_KIT_INFO("get in len:%d\n", len);

	if (len >= MAX_BUF_LEN) {
		LCD_KIT_ERR("buf overflow!\n");
		return -EINVAL;
	}

	if (copy_from_user(buf, data, len))
		return -EFAULT;

	ret = sscanf_s(buf, "%d", &mode);
	if (ret != 1) {
		LCD_KIT_ERR("sscanf return invaild:%d\n", ret);
		return -EFAULT;
	}

	ret = lcd_kit_hybrid_mode(panel_id, mode);
	LCD_KIT_INFO("get mode:%d, ret:%d\n", mode, ret);

	return ret;
}

static const struct file_operations lcd_kit_hybrid_ops = {
	.owner = THIS_MODULE,
	.read = lcd_kit_hybrid_read,
	.write = lcd_kit_hybrid_write,
};

static struct miscdevice lcd_kit_hybrid_miscdev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "lcd_kit_hybrid",
	.fops = &lcd_kit_hybrid_ops,
};

static void report_mipi_timeout(int value)
{
#ifdef CONFIG_HISYSEVENT
	int ret;
	struct hiview_hisysevent *event = NULL;
	s8 record_buf[HISYSEVENT_BUF_SIZE] = {'\0'};

	event = hisysevent_create("LCD", "DSM_LCD_MIPI_TRANSMIT_ERROR_NO", FAULT);
	if (!event) {
		LCD_KIT_ERR("failed to create event\n");
		return;
	}

	ret = snprintf_s(record_buf, HISYSEVENT_BUF_SIZE,
			 HISYSEVENT_BUF_SIZE - 1, "mipi request:%d timeout\n", value);
	if (ret < 0) {
		LCD_KIT_ERR("snprintf happened error!\n");
		goto hisysevent_end;
	}

	hisysevent_put_string(event, "DESCRIPTION", record_buf);
	hisysevent_put_string(event, "MODULE_NAME", "lcd_kit_hybrid");

	ret = hisysevent_write(event);
	if (ret != 0)
		LCD_KIT_ERR("report_mipi_timeout fail, ret: %d\n", ret);

hisysevent_end:
	hisysevent_destroy(&event);
#endif
}

void hybrid_request_display(int value)
{
	int ret;

	if (!display_ctrl)
		return;

	/* get mipi switch interface to request mipi */
	if (!display_ctrl->display_sw_ops)
		return;

	if (hybrid_control_check() == !!value)
		LCD_KIT_INFO("control state already match!\n");

	ret = display_ctrl->display_sw_ops->request_control(display_ctrl->display_sw_ops, value);
	if (ret == -ETIME)
		report_mipi_timeout(value);
}

bool hybrid_control_check(void)
{
	/* get mipi switch interface to check mipi status */
	if (display_ctrl && display_ctrl->display_sw_ops)
		return display_ctrl->display_sw_ops->sw_status_check(display_ctrl->display_sw_ops);

	return false;
}

void lcd_kit_hybrid_init(void)
{
	struct composer_manager *mgr = NULL;
	struct dpu_composer *dpu_composer = NULL;

	LCD_KIT_INFO("+\n");
	mgr = get_dpu_composer_manager();
	if (!mgr || !(mgr->dpu_comps[DEVICE_COMP_PRIMARY_ID]))
		return;

	dpu_composer = mgr->dpu_comps[DEVICE_COMP_PRIMARY_ID];
	if (is_offline_panel(&dpu_composer->comp.base))
		return;

	display_ctrl = kzalloc(sizeof(*display_ctrl), GFP_KERNEL);
	if (!display_ctrl)
		return;

	/* get the mipi switch interface */
	display_ctrl->display_sw_ops = hybrid_swctrl_init(mipi_switch_handle,
		"display", DISPLAY_CHANNEL);
	if (!display_ctrl->display_sw_ops) {
		LCD_KIT_ERR("init mipi switch failed!\n");
		kfree(display_ctrl);
		display_ctrl = NULL;
		return;
	}

	display_ctrl->dpu_composer = dpu_composer;
	mutex_init(&display_ctrl->hybrid_lock);
	sema_init(&display_ctrl->sr_wake_sema, 1);

	hybrid_parse_dt(&display_ctrl->hybrid_info);

	if (register_pm_notifier(&g_lcdkit_sr_notifier) < 0)
		LCD_KIT_ERR("register lcd hybrid pm_notifier failed!");

	lcd_kit_hybrid_str_init();

	/* get composer info */
	display_ctrl->composer_on = dpu_composer->comp.on;
	display_ctrl->composer_off = dpu_composer->comp.off;
	if (display_ctrl->composer_on && display_ctrl->composer_off) {
		dpu_composer->comp.on = hybrid_composer_on_hook;
		dpu_composer->comp.off = hybrid_composer_off_hook;
	}
	display_ctrl->composer_present = dpu_composer->comp.present;
	if (display_ctrl->composer_present)
		dpu_composer->comp.present = hybrid_composer_present_hook;

	/* lcd kit ops */
	memcpy_s(&hybrid_common_ops, sizeof(hybrid_common_ops),
		common_ops, sizeof(hybrid_common_ops));
	/* power on of lpon lp off hooks */
	lcd_kit_set_common_ops();

	if (misc_register(&lcd_kit_hybrid_miscdev) != 0) {
		LCD_KIT_ERR("cannot register miscdev\n");
		return;
	}

	lcd_kit_hybrid_chipid_trans_init();
	lcd_kit_hybrid_chipid_trans_start();

	LCD_KIT_INFO("-\n");
}
