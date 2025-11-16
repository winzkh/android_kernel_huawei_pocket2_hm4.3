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

#include <linux/delay.h>
#include <linux/time.h>
#include <linux/rtc.h>
#include <dpu/dpu_dm.h>
#include <dpu/soc_dpu_define.h>
#include "dpu_comp_abnormal_handle.h"
#include "dksm_dmd.h"
#include "dksm_debug.h"
#include "dpu_comp_mgr.h"
#include "dpu_conn_mgr.h"
#include "dpu_comp_abnormal_handle.h"
#include "dksm_debug.h"
#include "dpu_comp_config_utils.h"

#define DM_SCENE_INFO_OFFSET      0x50
#define DM_SROT0_OFFSET      0xA0
#define DM_SCL0_OFFSET      0xF0
#define DM_DPP_OFFSET      0x140
#define DM_DSC_OFFSET      0x170
#define DM_ITF_OFFSET      0x190
#define DM_UVUP_OFFSET      0x90
#define DM_HEMCD_OFFSET      0xE0
#define DM_SCL4_OFFSET      0x130
#define DM_DDIC_OFFSET      0x150
#define DM_WCH_OFFSET      0x180

// range example:[DM_SCENE_INFO_OFFSET, DM_UVUP_OFFSET)
struct dpu_dsm_dm_dump dsm_dm_dump_range[] = {
	{DM_SCENE_INFO_OFFSET, DM_UVUP_OFFSET},
	{DM_SROT0_OFFSET, DM_HEMCD_OFFSET},
	{DM_SCL0_OFFSET, DM_DDIC_OFFSET},
	{DM_DSC_OFFSET, DM_WCH_OFFSET},
};

uint32_t dpu_comp_get_dsm_dm_dump_cnt(void)
{
	return ARRAY_SIZE(dsm_dm_dump_range);
}

static void dpu_comp_abnormal_dsm_dump_reg_layer(uint32_t *dm_addr, uint32_t start_layer_index,
		uint32_t layer_cnt, uint32_t ldi_vstate)
{
	uint32_t i = 0;
	uint32_t cnt = 0;
	uint32_t *current_addr = NULL;
	uint32_t layer_index = 0;
	uint32_t inc_step = 4;
	uint32_t val1, val2, val3, val4;

	while((dsm_client_ocuppy(dsm_lcd_client) != 0) && (cnt < DSM_OCCUPY_RETRY_TIMES)) {
		dpu_pr_warn("dsm_client_ocuppy failed, retry %d times", ++cnt);
		usleep_range(500, 600);
	}

	if (cnt == DSM_OCCUPY_RETRY_TIMES) {
		dpu_pr_warn("dsm_client_ocuppy failed");
		return;
	}

	for (layer_index = start_layer_index; layer_index < layer_cnt; ++layer_index) {
		current_addr = dm_addr + (DM_LAYER_HEIGHT_OFFSET + layer_index * INPUT_LAYER_OFFSET) / 4;
		for (i = (DM_LAYER_HEIGHT_OFFSET + layer_index * INPUT_LAYER_OFFSET) / (inc_step * 4);
				i < (DM_LAYER_HEIGHT_OFFSET + layer_index * INPUT_LAYER_OFFSET + VALID_DUMP_LAYER_INFO) / (inc_step * 4); ++i) {
			val1 = inp32(current_addr++);
			val2 = inp32(current_addr++);
			val3 = inp32(current_addr++);
			val4 = inp32(current_addr++);
			dsm_client_record(dsm_lcd_client, "%x|%x|%x|%x|", val1, val2, val3, val4);
		}
	}

	if (ldi_vstate == LDI_VSTATE_V_WAIT_TE0)
		dsm_client_notify(dsm_lcd_client, DSM_LCD_TE_TIME_OUT_ERROR_NO);
	else
		dsm_client_notify(dsm_lcd_client, DSM_LCD_LDI_UNDERFLOW_NO);
}

void dpu_comp_abnormal_dsm_dump_reg_dm(struct dpu_composer *dpu_comp, uint32_t scene_id)
{
	uint32_t i = 0;
	uint32_t dump_cnt= 0;
	uint32_t layer_index = 0;
	uint32_t inc_step = 4;
	uint32_t val1, val2, val3, val4, ldi_vstate;
	uint32_t *dm_addr = NULL;
	uint32_t *current_addr = NULL;
	uint32_t cnt = 0;
	uint32_t layer_cnt = 0;
	uint64_t timestamp;
	struct timespec64 tv;
	char __iomem *dpu_base = NULL;
	DPU_DM_LAYER_NUMBER_UNION reg_layer_number;

	if (!dpu_comp) {
		dpu_pr_err("dpu_comp is nullptr");
		return;
	}

	if (unlikely(scene_id >= DPU_SCENE_MAX)) {
		dpu_pr_err("scene_id = %u is out of range", scene_id);
		return;
	}

	dpu_base = dpu_comp->comp_mgr->dpu_base;
	dm_addr = (uint32_t *)(dpu_base + g_dm_tlb_info[scene_id].dm_data_addr);
	reg_layer_number.value = inp32(DPU_DM_LAYER_NUMBER_ADDR(
								(char __iomem *)(dpu_base + g_dm_tlb_info[scene_id].dm_data_addr)));
	layer_cnt = reg_layer_number.reg.layer_number;

	dpu_check_and_no_retval(!dsm_lcd_client, info, "dsm_lcd_client is null!");

	while((dsm_client_ocuppy(dsm_lcd_client) != 0) && (cnt < DSM_OCCUPY_RETRY_TIMES)) {
		dpu_pr_warn("dsm_client_ocuppy failed, retry %d times", ++cnt);
		usleep_range(500, 600);
	}

	if (cnt == DSM_OCCUPY_RETRY_TIMES) {
		dpu_pr_warn("dsm_client_ocuppy failed");
		return;
	}

	ktime_get_real_ts64(&tv);
	timestamp = (uint64_t)((tv.tv_sec * 1000 * 1000) + (tv.tv_nsec / 1000));

	ldi_vstate = inp32(DPU_DSI_VSTATE_ADDR(dpu_base));
	dsm_client_record(dsm_lcd_client, "dpu_dmd %llu|%d|%d|", timestamp, ldi_vstate, scene_id);

	dpu_comp_abnormal_dsm_dump_dvfs(dpu_comp);

	dsm_client_record(dsm_lcd_client, "%d|", layer_cnt);

	for (dump_cnt = 0; dump_cnt < dpu_comp_get_dsm_dm_dump_cnt(); ++dump_cnt) {
		current_addr = dm_addr + dsm_dm_dump_range[dump_cnt].start_addr / 4;
		for (i = dsm_dm_dump_range[dump_cnt].start_addr / (inc_step * 4);
				i < (dsm_dm_dump_range[dump_cnt].end_addr / (inc_step * 4)); ++i) {
			val1 = inp32(current_addr++);
			val2 = inp32(current_addr++);
			val3 = inp32(current_addr++);
			val4 = inp32(current_addr++);
			dsm_client_record(dsm_lcd_client, "%x|%x|%x|%x|", val1, val2, val3, val4);
		}
	}

	for (layer_index = 0; layer_index < MAX_DUMP_LAYER_CNT; ++layer_index) {
		current_addr = dm_addr + (DM_LAYER_HEIGHT_OFFSET + layer_index * INPUT_LAYER_OFFSET) / 4;
		for (i = (DM_LAYER_HEIGHT_OFFSET + layer_index * INPUT_LAYER_OFFSET) / (inc_step * 4);
				i < (DM_LAYER_HEIGHT_OFFSET + layer_index * INPUT_LAYER_OFFSET + VALID_DUMP_LAYER_INFO) / (inc_step * 4); ++i) {
			val1 = inp32(current_addr++);
			val2 = inp32(current_addr++);
			val3 = inp32(current_addr++);
			val4 = inp32(current_addr++);
			dsm_client_record(dsm_lcd_client, "%x|%x|%x|%x|", val1, val2, val3, val4);
		}
	}

	if (ldi_vstate == LDI_VSTATE_V_WAIT_TE0)
		dsm_client_notify(dsm_lcd_client, DSM_LCD_TE_TIME_OUT_ERROR_NO);
	else
		dsm_client_notify(dsm_lcd_client, DSM_LCD_LDI_UNDERFLOW_NO);

	if (layer_cnt >= MAX_DUMP_LAYER_CNT)
		dpu_comp_abnormal_dsm_dump_reg_layer(dm_addr, MAX_DUMP_LAYER_CNT, layer_cnt, ldi_vstate);
}

void dpu_comp_dsm_notify(struct dpu_composer *dpu_comp, uint32_t scene_id)
{
	void_unused(dpu_comp);
	void_unused(scene_id);
}