/**
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
#include "edp_safe_fm_rate.h"

#include <linux/kernel.h>
#include <linux/kthread.h>
#include <linux/mutex.h>
#include <linux/module.h>
#include <linux/workqueue.h>

#include <securec.h>
#include "edp_sysfs/edp_sysfs_common.h"
#include "edp_log.h"
#include "display_engine_interface.h"
#include "edp_drv/edp_panel_drv.h"

#define BIT(nr) ((1UL) << (nr))
#define DISPLAY_ENGINE_SAFE_FRAME_RATE  BIT(15)
#define PANEL_DP                        BIT(7) /* DisplayPort */
#define SFR_60_HZ 60

static struct mutex sfr_mutex;

static unsigned int current_brightness_sfr_full = 60; /* full refresh mode sfr */
static unsigned int current_brightness_sfr_partial = 60; /* partial refresh mode sfr */
static unsigned int current_afr;  /* current rs refresh rate */
static unsigned int last_final_sfr = 0; /* last sfr */

static bool is_sfr_use_afr = false; /* final sfr need use afr */
static bool force_send_sfr = false; /* need to send sfr even sfr doesn't change */

/* update safe frm rate by brightness */
static void edp_upt_safe_frm_rate_by_brightness(unsigned int full_mode_sfr, unsigned int partial_mode_sfr)
{
    current_brightness_sfr_full = full_mode_sfr;
    current_brightness_sfr_partial = partial_mode_sfr;
}

/* get final safe frame rate */
static unsigned int get_final_safe_frm_rate(void)
{
    unsigned int final_sfr;
    final_sfr = current_brightness_sfr_full;

    if (is_sfr_use_afr) {
        final_sfr = current_afr;
        is_sfr_use_afr = false;
    }

	edp_info("edp_safe_frm:current_sfr_full[%u], final[%u]\n",
	    current_brightness_sfr_full, final_sfr);
	return final_sfr;
}

/* send final safe frm rate */
static int edp_send_safe_frm_rate(unsigned int safe_frm_rate)
{
    uint32_t edp_port_id = get_edp_port_id();

    dkmd_dfr_send_safe_frm_rate(edp_port_id, PANEL_DP, safe_frm_rate);

    edp_info("edp_safe_frm:edp_port_id[%d],safe_frm[%d]", edp_port_id, safe_frm_rate);
	return EOK;
}

/* get final sfr and send */
static int edp_send_final_safe_frm_rate(void)
{
	int ret;
	unsigned int final_safe_frm_rate;

	mutex_lock(&sfr_mutex);
	final_safe_frm_rate = get_final_safe_frm_rate();
	mutex_unlock(&sfr_mutex);

	if (!final_safe_frm_rate) {
		edp_err("final_safe_frm_rate[%d] not valid\n", final_safe_frm_rate);
		return -EINVAL;
	}
	if (final_safe_frm_rate == last_final_sfr && !force_send_sfr) {
		edp_info("edp_safe_frm:[%u] doesn't change, no need to send", final_safe_frm_rate);
		return EOK;
	}

	force_send_sfr = false;
	last_final_sfr = final_safe_frm_rate;
	ret = edp_send_safe_frm_rate(final_safe_frm_rate);
	if (ret) {
		edp_err("send edp_safe_frm fail\n");
		return -EINVAL;
	}
	return ret;
}

/* update birghtness sfr and trigger send */
static int edp_brightness_trigger_send_sfr(unsigned int full_mode_sfr, unsigned int partial_mode_sfr)
{
    int ret;

    mutex_lock(&sfr_mutex);
    edp_upt_safe_frm_rate_by_brightness(full_mode_sfr, partial_mode_sfr);
    mutex_unlock(&sfr_mutex);

    ret = edp_send_final_safe_frm_rate();
    return ret;
}

static int display_engine_set_param_safe_frame_rate(int panel_id, uint32_t safe_frame_rate, uint32_t safe_partial_frame_rate)
{
    int ret = EOK;
    if (!edp_get_panel_on_state()) {
        edp_err("panel is power off\n");
        return -EINVAL;
    }
    edp_info("edp_safe_frm:%d safe partial frame:%d\n", safe_frame_rate, safe_partial_frame_rate);

    ret = edp_brightness_trigger_send_sfr(safe_frame_rate, safe_partial_frame_rate);
    return ret;
}

int display_engine_set_safe_frame_rate(struct display_engine_param* de_param)
{
    if (de_param->modules & DISPLAY_ENGINE_SAFE_FRAME_RATE) {
        if(display_engine_set_param_safe_frame_rate(de_param->panel_id,
			de_param->safe_frame_rate, de_param->safe_partial_frame_rate)) {
                edp_warn("display_engine_set_safeframe failed!\n");
                return -EINVAL;
            }
    }
    return EOK;
}

static void edp_get_second_decision(void)
{
    uint32_t afr_support;
    afr_support = get_edp_afr_support_mode();

    if (afr_support) {
        edp_info("edp_safe_frm afr_support[%d]", afr_support);
        if (current_afr % SFR_60_HZ != 0) {
            is_sfr_use_afr = true;
        } else if (current_afr == SFR_60_HZ) {
            is_sfr_use_afr = true;
        }
    }
    
    edp_info("edp_safe_frm get second decision sfr[%d], is_sfr_use_afr[%d]",
        current_brightness_sfr_full, is_sfr_use_afr);
}

/* update safe frm rate info by dkmd */
static void edp_upt_current_sfr_info(const struct sfr_info *info)
{
	edp_info("edp_safe_frm get info_type[%d] from dkmd", info->info_type);
    if (info->info_type & INFO_TYPE_AFR_SEND) {
		current_afr = info->afr;
        edp_get_second_decision();
	}
	if (info->info_type & INFO_TYPE_SFR_RESEND) {
        force_send_sfr = true;
    }

    edp_info("edp_safe_frm current_afr[%d], force_send_sfr[%d]", current_afr, force_send_sfr);
}

/* safe frame rate second decision, time delay is not allowed in this function */
int edp_safe_frm_rate_ctrl(const struct sfr_info *sfr_info)
{
    int ret;

	if (!sfr_info) {
		edp_err("sfr_info is NULL!\n");
		return -EINVAL;
	}

	mutex_lock(&sfr_mutex);
	edp_upt_current_sfr_info(sfr_info);
	mutex_unlock(&sfr_mutex);

	ret = edp_send_final_safe_frm_rate();
	return ret;
}