/**
 * Copyright (c) Huawei Technologies Co., Ltd. 2023-2023. All rights reserved.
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
#include "mipi_config_utils.h"
#include "mipi_cdphy_utils.h"
#include "dkmd_log.h"
#include "dkmd_object.h"
#include <dpu/soc_dpu_define.h>
#include "dpu_connector.h"

void mipi_dsi_reset_init(struct dpu_connector *connector)
{
	dpu_check_and_no_retval(!connector, err, "connector is NULL!");

	set_reg(DPU_DSI_GLB_DSI_RESET_EN_ADDR(connector->dpu_base + DPU_MIPI_DSI_GLB_OFFSET),
		1, 1, (uint8_t)get_connector_phy_id(connector->connector_id));
}

void mipi_dsi_reset_deinit(struct dpu_connector *connector)
{
	void_unused(connector);
}

void set_phy_ref_clk_ctl_en(struct dpu_connector *connector)
{
	void_unused(connector);
}

void set_phy_ref_clk_ctl_disable(struct dpu_connector *connector)
{
	void_unused(connector);
}

void mipi_dsi_mem_init(char __iomem *mipi_dsi_base)
{
	/* dsi_mem_ctrl bit[28:27] TRA = 0x01 */
	set_reg(DPU_DSI_MEM_CTRL_ADDR(mipi_dsi_base), 0x1, 2, 27);
}

/* TE_CTRL_3 is used by dacc */
void mipi_dsi_te_ctrl3_init(char __iomem *mipi_dsi_base, uint32_t te_pin_val, uint64_t lane_byte_clk)
{
	set_reg(DPU_DSI_TE_CTRL_3_ADDR(mipi_dsi_base), (0x1 << 17) | (te_pin_val << 6) | 0x1, 18, 0);

	set_reg(DPU_DSI_TE_HS_NUM_3_ADDR(mipi_dsi_base), 0x0, 32, 0);
	set_reg(DPU_DSI_TE_HS_WD_3_ADDR(mipi_dsi_base), 0x24024, 32, 0);

	set_reg(DPU_DSI_TE_VS_WD_3_ADDR(mipi_dsi_base), (uint32_t)((0x3FC << 12) | (2 * lane_byte_clk / 1000000)), 32, 0);
}

bool mipi_dsi_is_bypass_by_pg(uint32_t connector_id)
{
	void_unused(connector_id);
	return false;
}

void mipi_dsi_enable_hs_pkt_discontin_ctrl(char __iomem *mipi_dsi_base)
{
	dpu_check_and_no_retval(!mipi_dsi_base, err, "mipi_dsi_base is NULL!");

	dpu_pr_info("+");
	set_reg(DPU_DSI_CMD_HS_PKT_DISCONTIN_CTRL_ADDR(mipi_dsi_base), 0x1, 1, 0);
}

void mipi_dsi_dfr_print_debug_info(struct dpu_connector *connector)
{
	uint32_t is_count_vsync = 0;
	uint32_t is_frm_sent = 0;
	uint32_t te_counter = 0;
	uint32_t is_dsc_cmd = 0;
	uint32_t auxiliary_self_refresh = 0;
	uint32_t self_refresh_rate = 0;
	uint32_t self_refresh_te_count = 0;

	static ktime_t pre_te0_timestamp = 0;
	static ktime_t cur_te0_timestamp = 0;
	char __iomem *dpu_base;

	if (unlikely(!connector)) {
		dpu_pr_err("connectoris null\n");
		return;
	}

	dpu_base = connector->dpu_base;
	pre_te0_timestamp = cur_te0_timestamp;
	cur_te0_timestamp = ktime_get();
	dpu_pr_info("get te itr notify, connector_id is %d, te0 start diff=%lld, cur_te0_timestamp = %lld",
		connector->connector_id, ktime_us_delta(cur_te0_timestamp, pre_te0_timestamp), cur_te0_timestamp);
	if (g_debug_ltpo_by_mcu == 0)
		return;
	is_count_vsync = inp32(DPU_DM_LAYER_HEIGHT_ADDR(dpu_base +
		g_dm_tlb_info[DPU_SCENE_OFFLINE_2].dm_data_addr, 4));
	is_frm_sent = inp32(DPU_DM_LAYER_MASK_Y0_ADDR(dpu_base +
		g_dm_tlb_info[DPU_SCENE_OFFLINE_2].dm_data_addr, 4));
	te_counter = inp32(DPU_DM_LAYER_DMA_SEL_ADDR(dpu_base +
		g_dm_tlb_info[DPU_SCENE_OFFLINE_2].dm_data_addr, 4));
	is_dsc_cmd = inp32(DPU_DM_LAYER_SBLK_TYPE_ADDR(dpu_base +
		g_dm_tlb_info[DPU_SCENE_OFFLINE_2].dm_data_addr, 4));
	auxiliary_self_refresh = inp32(DPU_DM_LAYER_BOT_CROP_ADDR(dpu_base +
		g_dm_tlb_info[DPU_SCENE_OFFLINE_2].dm_data_addr, 4));
	self_refresh_rate = inp32(DPU_DM_LAYER_OV_CLIP_LEFT_ADDR(dpu_base +
		g_dm_tlb_info[DPU_SCENE_OFFLINE_2].dm_data_addr, 4));
	self_refresh_te_count = inp32(DPU_DM_LAYER_OV_DFC_CFG_ADDR(dpu_base +
		g_dm_tlb_info[DPU_SCENE_OFFLINE_2].dm_data_addr, 4));

	dpu_pr_debug("is_count_vsync:%u, is_frm_sent:%u, te_counter:%u, is_dsc_cmd:%u,"
		"auxiliary_self_refresh:%u,self_refresh_rate:%u,self_refresh_te_count:%u",
		is_count_vsync, is_frm_sent, te_counter, is_dsc_cmd, auxiliary_self_refresh,
		self_refresh_rate,self_refresh_te_count);
}

void mipi_config_div_set(char __iomem *mipi_dsi_base, uint32_t post_div, uint32_t pre_div)
{
	mipi_config_phy_test_code(mipi_dsi_base, (CDPHY_TEST_CTRL_TESTEN_BIT + 0x49),
		(post_div << 4) | pre_div);
}

void mipi_dsi_partial_update_set_display_region(struct dpu_connector *connector)
{
	struct dkmd_rect dirty_rect = connector->dirty_rect;

	if (is_dual_mipi_panel(&connector->conn_info->base)) {
		dirty_rect.x /= 2;
		dirty_rect.w /= 2;
	}

	pipeline_next_ops_handle(connector->conn_info->conn_device, connector->conn_info,
		LCD_SET_DISPLAY_REGION, &dirty_rect);
	dpu_pr_debug("set display region[%d %d %u %u]", dirty_rect.x, dirty_rect.y, dirty_rect.w, dirty_rect.h);
}