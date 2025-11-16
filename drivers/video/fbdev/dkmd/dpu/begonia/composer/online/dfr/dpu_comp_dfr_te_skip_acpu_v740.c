/**
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2024. All rights reserved.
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

#include <linux/ktime.h>
#include <linux/types.h>
#include <linux/wait.h>
#include <linux/spinlock.h>
#include <linux/notifier.h>
#include <linux/kthread.h>
#include <linux/gpio.h>

#include "controller/hidptx/hidptx_reg.h"
#include "controller/psr/psr_config_base.h"
#include "dpu_comp_dfr_te_skip_acpu.h"
#include <dpu/soc_dpu_define.h>
#include "dpu_comp_mgr.h"
#include "dp/dp_drv.h"
#include "dkmd_lcd_interface.h"
#include "dkmd_isr.h"
#include "dkmd_peri.h"
#include "dpu_conn_mgr.h"
#include "dpu_comp_hardware_cursor.h"
#include "controller/dsc/dsc_config_base.h"

#define DELAY_MIN_DURATION_US 2000
#define DELAY_MAX_DURATION_US 4000

#define SDP_INFOFRAME_DATA_LEN 28

#define THREAD_HIGH_PRIORITY (-20)

#define FPS_120HZ 120

static struct dfr_te_skip_acpu_ctrl g_te_skip_acpu_ctrl = { 0 };

static uint32_t get_skip_te_num(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	if ((dfr_ctrl->cur_te_rate >= dfr_ctrl->cur_frm_rate) && (dfr_ctrl->cur_frm_rate != 0))
		return dfr_ctrl->cur_te_rate / dfr_ctrl->cur_frm_rate;
	
	dpu_pr_warn("[dfr] invalid skip te number, return default value 1");
	return 1;
}

static bool need_to_delay_a_te(struct dfr_te_skip_acpu_ctrl *priv)
{
	/* between receiving a te and triggering an edp to display */
	uint64_t response_duration_us = (uint64_t)ktime_us_delta(ktime_get(), priv->dfr_acpu_maintain.te_report_timestamp);

	return (DELAY_MIN_DURATION_US < response_duration_us) && (response_duration_us < DELAY_MAX_DURATION_US)? true : false;
}

static uint32_t dimming_process(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	/* Need to follow dimming sequence */
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	priv->dfr_acpu_dimming_ctrl.dimming_cnt = 1;

	return 0;
}

static void dfr_te_skip_acpu_enable_ldi(struct dpu_comp_dfr_ctrl *dfr_ctrl, struct dp_ctrl *dptx)
{
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	struct dkmd_connector_info *pinfo = dfr_ctrl->dpu_comp->conn_info;

	if (!dfr_ctrl->dpu_comp->conn_info->enable_ldi) {
		dpu_pr_err("[dfr] enable_dptx_ldi is null");
		return;
	}

	if (priv->first_frame) {
		dpu_pr_info("[dfr] First frame update and PPS manually send one time");
		dptx_dsc_sdp_manul_send(dptx, true);
	}

	if (is_edp_psr2_cmd_mode(pinfo)) {
		dptx_psr_update_handler(dptx);
	} else {
		dpu_pr_debug("[dfr] Normal update");
		dfr_ctrl->dpu_comp->conn_info->enable_ldi(dfr_ctrl->dpu_comp->conn_info);
	}
}

static void dfr_te_skip_acpu_send_backlight(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dpu_bl_ctrl *bl_ctrl = NULL;

	dpu_check_and_no_retval(!dfr_ctrl, err, "dfr_ctrl is null");
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;

	dpu_pr_debug("+");

	if (!priv->backlight_with_frame) {
		dpu_pr_debug("[dfr] don't need to send_backlight(with frame)\n");
		dpu_pr_debug("-");
		return;
	}

	bl_ctrl = &dfr_ctrl->dpu_comp->bl_ctrl;

	pipeline_next_ops_handle(bl_ctrl->conn_info->conn_device, bl_ctrl->conn_info, SET_BACKLIGHT, &bl_ctrl->bl_level);
	priv->backlight_with_frame = false;

	dpu_pr_debug("[dfr] send_backlight success(with frame), bl_level = %u\n", bl_ctrl->bl_level);
	dpu_pr_debug("-");
}

static void enable_ldi_process(struct dpu_comp_dfr_ctrl *dfr_ctrl, struct dp_ctrl *dptx)
{
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;

	dpu_pr_debug("+");

	dfr_te_skip_acpu_enable_ldi(dfr_ctrl, dptx);

	if (need_to_delay_a_te(priv))
		dpu_pr_debug("[dfr] display will be delayed by one Multi-TE");

	dfr_te_skip_acpu_send_backlight(dfr_ctrl);

	dfr_ctrl->pre_frm_rate = dfr_ctrl->cur_frm_rate;

	/* frame_rate switching takes effect on the next frame */
	dfr_ctrl->cur_frm_rate = dfr_ctrl->next_frm_rate;
	dfr_ctrl->cur_te_rate = dfr_ctrl->next_te_rate;

	priv->frame_update = false;
	priv->te_cnt = 0;
	dptx->is_new_frame_update = false;

	dpu_pr_debug("-");
}

static void set_hardware_cursor_coord_by_te_isr(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dpu_composer *dpu_comp = dfr_ctrl->dpu_comp;
	char __iomem *dpu_base = dpu_comp->comp_mgr->dpu_base + DACC_OFFSET + DM_INPUTDATA_ST_ADDR6;
	unsigned long flags;
	int32_t x;
	int32_t y;
	uint32_t coord;

	spin_lock_irqsave(&dpu_comp->cursor_coord.lock, flags);

	if (!dpu_comp->cursor_coord.update) {
		spin_unlock_irqrestore(&dpu_comp->cursor_coord.lock, flags);
		dpu_pr_debug("no new cursor coord");
		return;
	}

	x = dpu_comp->cursor_coord.x;
	y = dpu_comp->cursor_coord.y;
	dpu_comp->cursor_coord.update = false;
	spin_unlock_irqrestore(&dpu_comp->cursor_coord.lock, flags);

	coord = make_hardware_cursor_coord(x, y);
	dpu_pr_debug("[hw cursor] need to update cursor coord in te, x: %d, y: %d, coord: %u", x, y, coord);

	outp32(DPU_DM_LAYER_STRIDE2_ADDR(dpu_base, CURSOR_PRIMARY_PANEL_OFFSET), coord);
	outp32(DPU_DM_LAYER_STRIDE1_ADDR(dpu_base, CURSOR_PRIMARY_PANEL_OFFSET), 1U);
}

static void report_vsync_by_te_isr(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	struct ukmd_isr *isr_ctrl = &dfr_ctrl->dpu_comp->isr_ctrl;
	ktime_t cur_vsync_timestamp;
	ktime_t vsync_duration_ms;

	dpu_pr_debug("+");

	cur_vsync_timestamp = ktime_get();
	vsync_duration_ms = ktime_us_delta(cur_vsync_timestamp, priv->vsync_timestamp);

	if (priv->first_frame) {
		if (priv->frame_update) {
			ukmd_isr_notify_listener(isr_ctrl, DSI_INT_VSYNC_COUNT_BY_TE);
			priv->vsync_timestamp = cur_vsync_timestamp;
			dpu_pr_info("[dfr] valid vsync(first frame) timestamp = %llu us", ktime_to_us(cur_vsync_timestamp));

			/* handle hardware cursor */
			set_hardware_cursor_coord_by_te_isr(dfr_ctrl);
		} else {
			dpu_pr_debug("[dfr] first frame, do not need to report vsync in te isr");
		}
		return;
	}

	if ((priv->frame_update) && (priv->fast_frm_rate_rise)) {
		ukmd_isr_notify_listener(isr_ctrl, DSI_INT_VSYNC_COUNT_BY_TE);
		priv->vsync_timestamp = cur_vsync_timestamp;
		dpu_pr_debug("[dfr] valid vsync timestamp = %llu us, vsync_diff = %llu us", ktime_to_us(cur_vsync_timestamp), vsync_duration_ms);

		/* handle hardware cursor */
		set_hardware_cursor_coord_by_te_isr(dfr_ctrl);

		dpu_pr_debug("-");
		return;
	}

	/* report the vsync according to the frame rate(skip_te_num),
	 * special case: if frame rate equal to te rate, vsync need be reportted in each te isr.
	 */
	if ((get_skip_te_num(dfr_ctrl) == 1) || (priv->te_cnt % get_skip_te_num(dfr_ctrl) == 0)) {
		ukmd_isr_notify_listener(isr_ctrl, DSI_INT_VSYNC_COUNT_BY_TE);
		priv->vsync_timestamp = cur_vsync_timestamp;
		dpu_pr_debug("[dfr] valid vsync timestamp = %llu us, vsync_diff = %llu us", ktime_to_us(cur_vsync_timestamp), vsync_duration_ms);

		/* handle hardware cursor */
		set_hardware_cursor_coord_by_te_isr(dfr_ctrl);
	} else {
		dpu_pr_debug("[dfr] count TE timestamp = %llu us", ktime_to_us(cur_vsync_timestamp));
	}
	dpu_pr_debug("-");
}

static void set_enable_ldi_by_te_isr(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	ktime_t cur_vsync_timestamp;
	struct dkmd_connector_info *pinfo = dfr_ctrl->dpu_comp->conn_info;
	struct dp_ctrl *dptx = NULL;

	dpu_pr_debug("+");

	if (!(dptx = dp_get_dptx(pinfo)) || !dp_get_enable_status(pinfo))
		return;

	cur_vsync_timestamp = ktime_get();

	if (priv->first_frame) {
		if (priv->frame_update) {
			dpu_pr_info("[dfr] first frame, te isr set enable_ldi, timestamp = %llu us", ktime_to_us(cur_vsync_timestamp));
			enable_ldi_process(dfr_ctrl, dptx);
			priv->first_frame = false;
		} else {
			dpu_pr_debug("[dfr] first frame, do not enable ldi in te isr");
		}
		return;
	}

	if ((priv->frame_update) && (priv->fast_frm_rate_rise)) {
		dpu_pr_debug("[dfr] The current scene needs a fast frame-up, te isr set enable_ldi, timestamp = %llu us", ktime_to_us(cur_vsync_timestamp));
		(void)dptx_psr_set_update_status(dptx, true);
		enable_ldi_process(dfr_ctrl, dptx);
		priv->fast_frm_rate_rise = false;
		return;
	}

	/* When no new frames are being sent down, need to dimming */
	if (priv->te_cnt % get_skip_te_num(dfr_ctrl) == 0) {
		if (priv->frame_update || dptx->is_new_frame_update) {
			dpu_pr_debug("[dfr] te isr set enable_ldi, timestamp = %llu us", ktime_to_us(cur_vsync_timestamp));
			(void)dptx_psr_set_update_status(dptx, true);
			enable_ldi_process(dfr_ctrl, dptx);
		} else {
			/* When no new frames are being sent, need to dimming */
			(void)dptx_psr_set_update_status(dptx, false);
			dimming_process(dfr_ctrl);
			enable_ldi_process(dfr_ctrl, dptx);
		}
	}

	dpu_pr_debug("-");
}

static irqreturn_t dfr_te_skip_acpu_te_isr_handle_work(int32_t irq, void *ptr)
{
	struct dpu_comp_dfr_ctrl *dfr_ctrl = NULL;
	struct dfr_te_skip_acpu_ctrl *priv = NULL;
	struct task_struct *tsk = current;

	dpu_pr_debug("+");

	set_user_nice(tsk, THREAD_HIGH_PRIORITY);

	dfr_ctrl = (struct dpu_comp_dfr_ctrl *)ptr;
	dpu_check_and_return(!dfr_ctrl, IRQ_NONE, err, "dfr_ctrl is null!");
 
	priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	dpu_check_and_return(!priv, IRQ_NONE, err, "priv is null");

	down(&priv->dfr_acpu_sem);

	priv->dfr_acpu_maintain.te_report_timestamp = ktime_get();
	priv->te_cnt++;

	dpu_pr_debug("[dfr] timestamp = %llu us, te_cnt = %u, cur_te_rate = %u hz, cur_frm_rate = %u hz, next_te_rate = %u hz, next_frm_rate = %u hz",
				ktime_to_us(priv->dfr_acpu_maintain.te_report_timestamp), priv->te_cnt,
							dfr_ctrl->cur_te_rate, dfr_ctrl->cur_frm_rate, dfr_ctrl->next_te_rate, dfr_ctrl->next_frm_rate);

	/* report vsync when required */
	report_vsync_by_te_isr(dfr_ctrl);

	/* set enable_ldi when required */
	set_enable_ldi_by_te_isr(dfr_ctrl);

	dpu_pr_debug("[dfr] takes %llu us in te isr handle", ktime_us_delta(ktime_get(), priv->dfr_acpu_maintain.te_report_timestamp));

	up(&priv->dfr_acpu_sem);

	dpu_pr_debug("-");
	return IRQ_HANDLED;
}

static int32_t dfr_te_skip_acpu_get_te_rate(struct dpu_comp_dfr_ctrl *dfr_ctrl, uint32_t frame_rate, uint32_t *te_level)
{
	uint32_t idx;
	struct dfr_info *dinfo = dkmd_get_dfr_info(dfr_ctrl->dpu_comp->conn_info);

	dpu_check_and_return(!dinfo, 0, err, "dfr info is null");
	dpu_check_and_return(dinfo->oled_info.ltps_info.te_freq_num == 0, 0, err, "invalid te freq");

	/* Ensure that cur_frm_rate is in the supported frame rate set */
	for (idx = 0; idx < dinfo->oled_info.ltps_info.te_freq_num; idx++) {
		if (dinfo->oled_info.ltps_info.te_freqs[idx] % frame_rate == 0) {
			*te_level = idx;
			return (int32_t)dinfo->oled_info.ltps_info.te_freqs[idx];
		}
	}

	dpu_pr_err("[dfr] frm rate is %u hz, no valid te freq to devide", frame_rate);
	return -1;
}

static irqreturn_t dfr_te_skip_acpu_te_isr_handle_check(int32_t irq, void *ptr)
{
	void_unused(irq);
	void_unused(ptr);
	return IRQ_WAKE_THREAD;
}

static int32_t dfr_te_gpio_setup(struct dp_ctrl *dptx, struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	int32_t ret;
	int32_t irq_num;
	struct dp_private *dp_priv = NULL;
 
	mutex_lock(&dptx->dptx_mutex);
	dp_priv = to_dp_private(dptx->connector->conn_info);
	dpu_check_and_return(!dp_priv, IRQ_NONE, err, "DPTX is null!");
 
	ret = gpio_request(dp_priv->te_from_tcon_gpio, "te_from_tcon_gpio");
	if (ret) {
		dpu_pr_err("[dfr] fail[%d] request te gpio:%d\n", ret, dp_priv->te_from_tcon_gpio);
		mutex_unlock(&dptx->dptx_mutex);
		return ret;
	}
	
	ret = gpio_direction_input(dp_priv->te_from_tcon_gpio);
	if (ret < 0) {
		gpio_free(dp_priv->te_from_tcon_gpio);
		dpu_pr_err("[dfr] failed to set te_gpio direction\n");
		mutex_unlock(&dptx->dptx_mutex);
		return ret;
	}
	
	irq_num = (int32_t)gpio_to_irq(dp_priv->te_from_tcon_gpio); 
	if (irq_num < 0) {
		gpio_free(dp_priv->te_from_tcon_gpio);
		dpu_pr_err("[dfr] failed to request te_gpio irq\n");
		ret = -EINVAL;
		mutex_unlock(&dptx->dptx_mutex);
		return ret;
	}
 
	dp_priv->te_irq_no = (uint32_t)irq_num;
	dpu_pr_info("[dfr] te_irq_no = %u\n", dp_priv->te_irq_no);

	ret = request_threaded_irq(dp_priv->te_irq_no, dfr_te_skip_acpu_te_isr_handle_check, dfr_te_skip_acpu_te_isr_handle_work,
			IRQF_TRIGGER_RISING | IRQF_ONESHOT, "te_from_tcon_irq", (void *)dfr_ctrl);
	if (ret) {
		gpio_free(dp_priv->te_from_tcon_gpio);
		dpu_pr_err("[dfr] failed to request te interupt handler!\n");
		mutex_unlock(&dptx->dptx_mutex);
		return ret;
	}

	mutex_unlock(&dptx->dptx_mutex);
	return 0;
}

int32_t dfr_te_setup_irq(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	int32_t ret;
	int32_t irq_num;
	struct dp_ctrl *dptx = NULL;

	dpu_check_and_return(!dfr_ctrl, -1, err, "dfr_ctrl is null!");
	struct dkmd_connector_info *pinfo = dfr_ctrl->dpu_comp->conn_info;

	dpu_check_and_return(!pinfo, -1, err, "pinfo is null!");
	struct dpu_connector *connector = get_primary_connector(pinfo);

	dpu_check_and_return(!connector, -1, err, "connector is null!");
	dpu_check_and_return(!connector->conn_info, -1, err, "conn_info is null!");
	struct dp_private *dp_priv = to_dp_private(connector->conn_info);

	dpu_check_and_return(!dp_priv, IRQ_NONE, err, "DPTX is null!");
	dptx = &dp_priv->dp[MASTER_DPTX_IDX];
	dpu_check_and_return(!dptx, -1, err, "DPTX is null!");
 
	mutex_lock(&dptx->dptx_mutex);
	irq_num = (int32_t)gpio_to_irq(dp_priv->te_from_tcon_gpio); 
	if (irq_num < 0) {
		dpu_pr_err("[dfr] failed to request te_gpio irq\n");
		ret = -EINVAL;
		mutex_unlock(&dptx->dptx_mutex);
		return ret;
	}
 
	dp_priv->te_irq_no = (uint32_t)irq_num;
	dpu_pr_info("[dfr] te_irq_no = %u\n", dp_priv->te_irq_no);
 
	ret = request_threaded_irq(dp_priv->te_irq_no, dfr_te_skip_acpu_te_isr_handle_check, dfr_te_skip_acpu_te_isr_handle_work,
			IRQF_TRIGGER_RISING | IRQF_ONESHOT, "te_from_tcon_irq", (void *)dfr_ctrl);
	if (ret) {
		dpu_pr_err("[dfr] failed to request te interupt handler!\n");
		mutex_unlock(&dptx->dptx_mutex);
		return ret;
	}
 
	mutex_unlock(&dptx->dptx_mutex);
	return 0;
}
 
void dfr_te_release_irq(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	dpu_check_and_no_retval(!dfr_ctrl, err, "dfr_ctrl is null!");
	struct dkmd_connector_info *pinfo = dfr_ctrl->dpu_comp->conn_info;

	dpu_check_and_no_retval(!pinfo, err, "pinfo is null!");
	struct dpu_connector *connector = get_primary_connector(pinfo);

	dpu_check_and_no_retval(!connector, err, "connector is null!");
	dpu_check_and_no_retval(!connector->conn_info, err, "conn_info is null!");
	struct dp_private *dp_priv = to_dp_private(connector->conn_info);
 
	dpu_check_and_no_retval(!dfr_ctrl, err, "dfr_ctrl is null");
 
	dpu_pr_info("[dfr] dp_remove te_from_tcon_gpio: %d, te_irq_no: %d",
	dp_priv->te_from_tcon_gpio, dp_priv->te_irq_no);
 
	free_irq(dp_priv->te_irq_no, (void *)dfr_ctrl);
}
 
static int32_t dfr_te_skip_acpu_register_te_isr(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dp_ctrl *dptx = NULL;
	struct dkmd_connector_info *pinfo = dfr_ctrl->dpu_comp->conn_info;
	struct dpu_connector *connector = get_primary_connector(pinfo);
	struct dp_private *dp_priv = to_dp_private(connector->conn_info);
 
	dpu_pr_debug("+");
 
	dptx = &dp_priv->dp[MASTER_DPTX_IDX];
	if (!dptx) {
		dpu_pr_err("[dfr] dptx is NULL\n");
		return -1;
	}
 
	if (dfr_te_gpio_setup(dptx, dfr_ctrl) != 0)	{
		dpu_pr_err("[dfr] request te_gpio irq failed");
		return -1;
	}

	dpu_pr_debug("-");
	return 0;
}

static void dfr_te_skip_acpu_print_dfr_info_params(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	uint8_t i;
	struct dfr_info *dinfo = dkmd_get_dfr_info(dfr_ctrl->dpu_comp->conn_info);

	dpu_pr_info("[dfr] dfr_info mode = %d\n", dinfo->dfr_mode);

	for (i = 0; i < dinfo->oled_info.fps_sup_num; i++)
		dpu_pr_info("[dfr] dfr_info fps_sup_num[%u] = %u\n", i, dinfo->oled_info.fps_sup_seq[i]);

	if (dinfo->oled_info.oled_type == PANEL_OLED_LTPS) {
		for (i = 0; i < dinfo->oled_info.ltps_info.te_freq_num; i++)
			dpu_pr_info("[dfr] dfr_info ltps_info te_freq[%u] = %u\n", i, dinfo->oled_info.ltps_info.te_freqs[i]);
	} else if (dinfo->oled_info.oled_type == PANEL_OLED_LTPO) {
		for (i = 0; i < dinfo->oled_info.ltpo_info.te_freq_num; i++)
			dpu_pr_info("[dfr] dfr_info ltpo_info te_freq[%u] = %u\n", i, dinfo->oled_info.ltpo_info.te_freqs[i]);
	}
}

void dfr_te_skip_acpu_setup_priv_data(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	uint32_t te_level = 0;
	struct dfr_te_skip_acpu_ctrl *priv = NULL;
	dpu_check_and_no_retval(!dfr_ctrl, err, "dfr_ctrl is null");

	dpu_pr_debug("+");

	priv = &g_te_skip_acpu_ctrl;
	priv->te_cnt = 0;
	priv->frame_update = false;
	priv->first_frame = true;
	priv->backlight_with_frame = false;
	priv->fast_frm_rate_rise = false;
	sema_init(&priv->dfr_acpu_sem, 1);

	dfr_ctrl->priv_data = priv;
	dfr_ctrl->cur_frm_rate = FPS_120HZ;
	dfr_ctrl->cur_te_rate = (uint32_t)dfr_te_skip_acpu_get_te_rate(dfr_ctrl, dfr_ctrl->cur_frm_rate, &te_level);
	dfr_ctrl->next_frm_rate = dfr_ctrl->cur_frm_rate;
	dfr_ctrl->next_te_rate = dfr_ctrl->cur_te_rate;

	if (!priv->inited) {
		if (dfr_te_skip_acpu_register_te_isr(dfr_ctrl) != 0) {
			dpu_pr_err("[dfr] failed to register te isr!\n");
			return;
		}
		priv->inited = true;
	}

	priv->routine_enabled = true;
	dfr_te_skip_acpu_print_dfr_info_params(dfr_ctrl);

	dpu_pr_info("[dfr] dfr_ctrl->priv: cur_te_rate = %u hz, cur_frm_rate = %u hz", dfr_ctrl->cur_te_rate, dfr_ctrl->cur_frm_rate);

	dpu_pr_debug("-");
}

void dfr_te_skip_acpu_release_priv_data(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dfr_te_skip_acpu_ctrl *priv = NULL;
	struct dkmd_connector_info *pinfo = dfr_ctrl->dpu_comp->conn_info;
	struct dpu_connector *connector = get_primary_connector(pinfo);
	struct dp_private *dp_priv = to_dp_private(connector->conn_info);
	struct dp_ctrl *dptx = &dp_priv->dp[MASTER_DPTX_IDX];

	dpu_pr_debug("+");
	dpu_check_and_no_retval(!dfr_ctrl, err, "dfr_ctrl is null");

	priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	dpu_check_and_no_retval(!priv, err, "priv is null");

	dpu_pr_info("[dfr] dp_remove te_from_tcon_gpio: %d, te_irq_no: %d",
	dp_priv->te_from_tcon_gpio, dp_priv->te_irq_no);

	gpio_free(dp_priv->te_from_tcon_gpio);
	free_irq(dp_priv->te_irq_no, (void *)dfr_ctrl);

	priv->routine_enabled = false;
	priv->inited = false;

	if (is_dpu_pu_support(&pinfo->base))
		dptx_send_psr2_entry_event(dptx, 0);

	dpu_pr_debug("-");
}

void dfr_te_skip_acpu_exit_idle_status(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dfr_te_skip_acpu_ctrl *priv = NULL;

	dpu_pr_debug("+");
	dpu_check_and_no_retval(!dfr_ctrl, err, "dfr_ctrl is null");

	priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	dpu_check_and_no_retval(!priv, err, "priv is null");

	priv->te_cnt = 0;
	priv->frame_update = false;
	priv->first_frame = true;
	dpu_pr_debug("-");
}

static int32_t dfr_te_sdp_config(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	int32_t ret;
	uint32_t data = 0;
	struct dp_ctrl *dptx = NULL;
	struct dkmd_connector_info *pinfo = dfr_ctrl->dpu_comp->conn_info;
	struct dpu_connector *connector = get_primary_connector(pinfo);
	struct dp_private *dp_priv = to_dp_private(connector->conn_info);
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;

	dptx = &dp_priv->dp[MASTER_DPTX_IDX];
	if (!dptx) {
		dpu_pr_err("[dfr] dfr_acpu dptx is NULL\n");
		return -1;
	}

	data = dfr_ctrl->next_frm_level | dfr_ctrl->next_te_level << 3;
	dpu_pr_debug("[dfr] dptx VSC SDP payload DB18 is config: 0x%x", data);
	if (dptx->dptx_psr_sdp_te_config) {
		ret = dptx->dptx_psr_sdp_te_config(dptx, data);
		if (ret) {
			dpu_pr_err("[dfr] dptx_psr_sdp_te_config is fail\n");
			return ret;
		}
		dpu_pr_debug("[dfr] dfr_te_sdp_config is success");
		priv->switch_te_rate = true;
	}

	return 0;
}

static int32_t get_frame_rate_idx(struct dpu_comp_dfr_ctrl *dfr_ctrl, uint32_t frame_rate, uint32_t *frame_level)
{	
	uint8_t i;
	struct dfr_info *dinfo = NULL;

	dinfo = dkmd_get_dfr_info(dfr_ctrl->dpu_comp->conn_info);
	dpu_check_and_return(!dinfo, -1, err, "dinfo is null");

	for (i = 0; i < dinfo->oled_info.fps_sup_num; i++) {
		if (frame_rate == dinfo->oled_info.fps_sup_seq[i]) {
			*frame_level = i;
			return i;
		}
	}
	return -1;
}

int32_t dfr_te_skip_acpu_switch_frm_rate(struct dpu_comp_dfr_ctrl *dfr_ctrl, uint32_t frame_rate)
{
	uint32_t frame_level = 0;
	uint32_t te_level = 0;
	struct dfr_te_skip_acpu_ctrl *priv = NULL;
	int32_t next_te_rate;
	uint32_t frame_rate_temp = frame_rate;

	dpu_pr_debug("+");
	dpu_check_and_return(!dfr_ctrl, -1, err, "dfr_ctrl is null");
	
	priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	dpu_check_and_return(!priv, -1, err, "priv is null");

	if (g_debug_dpu_frm_rate != 0)
		frame_rate_temp = g_debug_dpu_frm_rate;

	if (get_frame_rate_idx(dfr_ctrl, frame_rate_temp, &frame_level) == -1) {
		dpu_pr_err("[dfr] not support frm rate = %u hz, using default 120 hz\n", frame_rate_temp);
		frame_rate_temp = FPS_120HZ;
	}

	next_te_rate = dfr_te_skip_acpu_get_te_rate(dfr_ctrl, frame_rate_temp, &te_level);
	if (next_te_rate == -1) {
		dpu_pr_err("[dfr] not support te rate!\n");
		return -1;
	}

	/* after dfr_te_skip_acpu_enable_ldi, dfr_ctrl->cur_te_rate = dfr_ctrl->next_frm_rate */
	dfr_ctrl->next_frm_level = frame_level;
	dfr_ctrl->next_frm_rate = frame_rate_temp;
	dfr_ctrl->next_te_rate = (uint32_t)next_te_rate;
	dfr_ctrl->next_te_level = te_level;
	dpu_pr_debug("[dfr] cur_frm_rate = %u, cur_te_rate = %u, next_frm_rate = %u, next_te_rate = %u",
				dfr_ctrl->cur_frm_rate, dfr_ctrl->cur_te_rate, dfr_ctrl->next_frm_rate, dfr_ctrl->next_te_rate);

	if (dfr_te_sdp_config(dfr_ctrl) == 0) {
		dpu_pr_debug("[dfr] switch frame rate from %u hz to %u hz, switch te rate from %u hz to %u hz, waiting to be config",
			dfr_ctrl->cur_frm_rate, dfr_ctrl->next_frm_rate, dfr_ctrl->cur_te_rate, dfr_ctrl->next_te_rate);
	} else {
		dpu_pr_err("[dfr] sdp send failed");
		return -1;
	}

	if (dfr_ctrl->cur_frm_rate < dfr_ctrl->next_frm_rate)
		priv->fast_frm_rate_rise = true;

	dpu_pr_debug("-");
	return 0;
}

int32_t dfr_te_skip_acpu_commit(struct dpu_comp_dfr_ctrl *dfr_ctrl)
{
	struct dfr_te_skip_acpu_ctrl *priv = NULL;

	dpu_check_and_return(!dfr_ctrl, -1, err, "dfr_ctrl is null");

	priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;
	dpu_check_and_return(!priv, -1, err, "priv is null");

	dpu_pr_debug("+");
	dpu_pr_debug("[dfr] commit te_cnt: %u", priv->te_cnt);

	down(&priv->dfr_acpu_sem);
	
	priv->frame_update = true;

	up(&priv->dfr_acpu_sem);

	dpu_pr_debug("-");
	return 0;
}

int32_t dfr_te_skip_acpu_set_backlight(struct dpu_comp_dfr_ctrl *dfr_ctrl, struct disp_effect_params *effect_params)
{
	if (g_debug_pc_dfr_backlight_with_frame) {
		effect_params->effect_num = 1;
		effect_params->delay = 0;
		effect_params->params[0].effect_type = DISP_EFFECT_WITH_BL;
		effect_params->params[0].effect_len = 1;
		effect_params->params[0].effect_values[0] = (int32_t)g_debug_pc_dfr_backlight_with_frame;
	}

	dpu_check_and_return(!dfr_ctrl, -1, err, "dfr_ctrl is null");
	dpu_check_and_return(!effect_params, -1, err, "effect_params is null");
	dpu_check_and_return(effect_params->effect_num > EFFECT_PARAMS_MAX_NUM, -1, err, "effect num exceeds max num");

	struct dpu_bl_ctrl *bl_ctrl = NULL;
	struct dfr_te_skip_acpu_ctrl *priv = (struct dfr_te_skip_acpu_ctrl *)dfr_ctrl->priv_data;

	dpu_pr_debug("+");

	if (effect_params->delay != 0 || effect_params->effect_num == 0) {
		priv->backlight_with_frame = false;
		dpu_pr_debug("[dfr] no backlight(with frame) params to set\n");
		return -1;
	}

	bl_ctrl = &dfr_ctrl->dpu_comp->bl_ctrl;

	dpu_backlight_update_level(bl_ctrl, effect_params);
	priv->backlight_with_frame = true;
	dpu_pr_info("[dfr] set backlight(with frame) params success, bl_level = %u, will be sent after enable_ldi\n",
				bl_ctrl->bl_level);

	dpu_pr_debug("-");
	return 0;
}

int32_t dfr_te_skip_acpu_set_safe_frm_rate(struct dpu_comp_dfr_ctrl *dfr_ctrl, uint32_t safe_frm_rate)
{
	void_unused(dfr_ctrl);
	void_unused(safe_frm_rate);
	return 0;
}

int32_t dfr_te_skip_acpu_send_safe_frm_rate(struct dpu_comp_dfr_ctrl *dfr_ctrl, uint32_t safe_frm_rate)
{
	void_unused(dfr_ctrl);
	void_unused(safe_frm_rate);
	return 0;
}

static struct dfr_ctrl_ops g_dfr_ctrl_ops = {
	.setup_data = dfr_te_skip_acpu_setup_priv_data,
	.release_data = dfr_te_skip_acpu_release_priv_data,
	.setup_irq = dfr_te_setup_irq,
	.release_irq = dfr_te_release_irq,
	.switch_frm_rate = dfr_te_skip_acpu_switch_frm_rate,
	.commit = dfr_te_skip_acpu_commit,
	.set_safe_frm_rate = dfr_te_skip_acpu_set_safe_frm_rate,
	.send_safe_frm_rate = dfr_te_skip_acpu_send_safe_frm_rate,
	.exit_idle_status = dfr_te_skip_acpu_exit_idle_status,
	/* PC */
	.send_dcs_cmds_with_frm = dfr_te_skip_acpu_set_backlight,
};

void dfr_te_skip_acpu_register_ops(struct dpu_comp_dfr_ctrl *dfr_ctrl) {
	dfr_ctrl->ops = &g_dfr_ctrl_ops;
}