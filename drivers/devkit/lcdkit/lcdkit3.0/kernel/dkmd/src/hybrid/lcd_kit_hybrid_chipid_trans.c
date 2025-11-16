// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_kit_hybrid_chipid_trans.c
 *
 * source file for sending lcd id to mcu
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
#include <linux/delay.h>
#include <linux/slab.h>
#include "securec.h"
#include "lcd_kit_common.h"
#include "lcd_kit_hybrid_chipid_trans.h"
#include "lcd_kit_disp.h"
#include "lcd_kit_hybrid_parse.h"
#include "ext_sensorhub_api.h"

#define TID 0x20
#define DEFAULT_DDIC_ID 0x4E
#define SEND_RETRY_DELAY 3000
#define RESND_CNT_AFT_SUCCESS 3
#define SCHD_WORK_RT_COUNT 5
#define SCHD_WORK_RT_DELAY_L 5000
#define SCHD_WORK_RT_DELAY_H 5001

static struct DDICMap ddic_map_[MAX_DDICMAP_SIZE];
static struct work_struct send_work_;

static uint32_t get_chip_id(void)
{
	int i;
	int panel_id = lcd_kit_get_active_panel_id();

	for (i = 0; i < MAX_DDICMAP_SIZE; i++) {
		if (ddic_map_[i].compatible == NULL)
			continue;

		if (!strcmp(disp_info->compatible, ddic_map_[i].compatible))
			return ddic_map_[i].ddicID;
	}
	return DEFAULT_DDIC_ID;
}

static int send_id_to_mcu(enum ext_channel_id channel, u8 subcmd,
	uint32_t chipid, u8 sid, u8 cid, int retry)
{
	int i = 0, j = 0, ret = LCD_KIT_FAIL;
	struct command cmd;
	unsigned char *buffer = NULL;

	buffer = kzalloc(sizeof(subcmd) + sizeof(chipid), GFP_KERNEL);
	if (!buffer)
		return LCD_KIT_FAIL;

	if (memcpy_s(buffer, sizeof(subcmd), &subcmd, sizeof(subcmd)) != EOK) {
		kfree(buffer);
		buffer = NULL;
		return LCD_KIT_FAIL;
	}
	if (memcpy_s(buffer + sizeof(subcmd), sizeof(chipid), &chipid, sizeof(chipid)) != EOK) {
		kfree(buffer);
		buffer = NULL;
		return LCD_KIT_FAIL;
	}

	cmd.send_buffer = buffer;
	cmd.send_buffer_len = sizeof(subcmd) + sizeof(chipid);
	cmd.service_id = sid;
	cmd.command_id = cid;

	for (i = 0; i < retry; ++i) {
		ret = send_command(channel, &cmd, false, NULL);
		LCD_KIT_INFO("send chipid[%d] ret: %d\n", chipid, ret);
		if (ret < 0)
			msleep(SEND_RETRY_DELAY);
		else
			break;
	}

	if (i >= retry) {
		LCD_KIT_INFO("send err after retry\n");
		kfree(buffer);
		buffer = NULL;
		return LCD_KIT_FAIL;
	}

	for (j = 0; j < RESND_CNT_AFT_SUCCESS; ++j) {
		msleep(SEND_RETRY_DELAY);
		send_command(channel, &cmd, false, NULL);
	}

	kfree(buffer);
	buffer = NULL;
	return LCD_KIT_OK;
}

static void send_work(struct work_struct *work)
{
	int ret;
	u8 sid = 0x01;
	u8 cid = 0x9F;
	u8 subcmd = 0x00;
	uint32_t value = get_chip_id();
	int retry = 10;

	ret = send_id_to_mcu(DISPLAY_CHANNEL, subcmd, value, sid, cid, retry);
	LCD_KIT_INFO("send chip id ret: %d\n", ret);
}

void lcd_kit_hybrid_chipid_trans_init(void)
{
	hybrid_parse_ddic_id(ddic_map_);
	INIT_WORK(&send_work_, send_work);
}

void lcd_kit_hybrid_chipid_trans_start(void)
{
	int i = 0;

	for (i = 0; i < SCHD_WORK_RT_COUNT; ++i) {
		if (!schedule_work(&send_work_)) {
			LCD_KIT_INFO("schedule send chipid work fail, retry: %d\n", i);
			usleep_range(SCHD_WORK_RT_DELAY_L, SCHD_WORK_RT_DELAY_H);
			continue;
		}
		break;
	}
}
