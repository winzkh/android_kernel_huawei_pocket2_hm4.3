/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2024. All rights reserved.
 *
 * cs32g050_fw.c
 *
 * cs32g050 firmware update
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

#include "cs32g050_fw.h"

static void cs32g050_invert_uint8(uint8_t *dst_buf, const uint8_t src_buf)
{
	uint8_t tmp = 0;
	uint8_t i;

	if (!dst_buf) {
		hwlog_err("invert uint8 dst_buf null\n");
		return;
	}

	for (i = 0; i < CS32G050_UINT8_LENGTH; i++) {
		if (src_buf & (1 << i))
			tmp |= 1 << (CS32G050_UINT8_LENGTH - i - 1);
	}
	*dst_buf = tmp;
}

static void cs32g050_invert_uint16(uint16_t *dst_buf, const uint16_t src_buf)
{
	uint16_t tmp = 0;
	uint16_t i;

	if (!dst_buf) {
		hwlog_err("invert uint16 dst_buf null\n");
		return;
	}

	for (i = 0; i < CS32G050_UINT16_LENGTH; i++) {
		if (src_buf & (1 << i))
			tmp |= 1 << (CS32G050_UINT16_LENGTH - i - 1);
	}
	*dst_buf = tmp;
}

static uint16_t cs32g050_crc_func(const int size, uint8_t *content, const uint32_t crc_poly, const uint16_t init_value, const uint8_t ref_flag)
{
	uint16_t crc_reg = init_value;
	uint16_t tmp = 0;
	uint8_t data_byte = 0;
	int j;
	int i;

	if (!content) {
		hwlog_err("crc func content null\n");
		return 0;
	}

	for (i = 0; i < size; i++) {
		data_byte = content[i];
		if (ref_flag)
			cs32g050_invert_uint8(&data_byte, data_byte);
		crc_reg ^= data_byte << CS32G050_UINT8_LENGTH;
		for (j = 0; j < CS32G050_UINT8_LENGTH; j++) {
			tmp = crc_reg & CS32G050_CRC16_CALCULATE_VALUE;
			crc_reg <<= 1;
			if (tmp)
				crc_reg ^= crc_poly;
		}
	}

	if (ref_flag)
		cs32g050_invert_uint16(&crc_reg, crc_reg);

	return crc_reg;
}

static bool cs32g050_update_param_init(struct device_node *node, struct update_para *update_param)
{
	char *bin_file1;
	char *bin_file2;
	struct file *f_bin1 = NULL;
	struct file *f_bin2 = NULL;
	mm_segment_t fs;
	loff_t pos_a = 0;
	loff_t pos_b = 0;

	if (!node || !update_param) {
		hwlog_err("update param input params null\n");
		return false;
	}

	f_bin1 = filp_open(CS32G050_BIN_FILE_PATH_1, O_RDONLY, 0);
	if (IS_ERR(f_bin1)) {
		hwlog_err("file %s open fail,PTR_ERR = %d\n", CS32G050_BIN_FILE_PATH_1, PTR_ERR(f_bin1));
		return false;
	}
	f_bin2 = filp_open(CS32G050_BIN_FILE_PATH_2, O_RDONLY, 0);
	if (IS_ERR(f_bin2)) {
		hwlog_err("file %s open fail,PTR_ERR = %d\n", CS32G050_BIN_FILE_PATH_2, PTR_ERR(f_bin2));
		return false;
	}

	update_param->bin_file1_size = f_bin1->f_inode->i_size;
	update_param->bin_file2_size = f_bin2->f_inode->i_size;
	bin_file1 = kzalloc(update_param->bin_file1_size, GFP_KERNEL);
	bin_file2 = kzalloc(update_param->bin_file2_size, GFP_KERNEL);

	fs = get_fs();
	set_fs(KERNEL_DS);
	hwlog_info("file read begin\n");
	if (vfs_read(f_bin1, bin_file1, update_param->bin_file1_size, &pos_a) != update_param->bin_file1_size ||
		vfs_read(f_bin2, bin_file2, update_param->bin_file2_size, &pos_b) != update_param->bin_file2_size) {
		set_fs(fs);
		filp_close(f_bin1, NULL);
		filp_close(f_bin2, NULL);
		hwlog_info("file read fail\n");
		return false;
	}
	hwlog_info("file read end\n");
	update_param->bin_file1 = bin_file1;
	update_param->bin_file2 = bin_file2;

	set_fs(fs);
	filp_close(f_bin1, NULL);
	filp_close(f_bin2, NULL);

	update_param->crc_check_enable = CS32G050_CRC_SEND_BACK_DEFAULT_VALUE;
	update_param->firmware_version = CS32G050_FIRMWARE_VERSION_DEFAULT;
	of_property_read_u8(node, "crc_check_enable", &update_param->crc_check_enable);
	of_property_read_u32(node, "firmware_version", &update_param->firmware_version);
	return true;
}

static int cs32g050_i2c_firmware_read(struct i2c_client *client, u8 *value, u16 num_bytes)
{
	int i;
	struct i2c_msg msg[CS32G050_I2C_MSG_LEN];

	if (!client || !value) {
		hwlog_err("i2c read input params null\n");
		return 0;
	}

	msg[0].addr = client->addr;
	msg[0].flags = I2C_M_RD;
	msg[0].buf = value;
	msg[0].len = num_bytes;

	for (i = 0; i < CS32G050_MAX_RETRY_TIME; i++) {
		if (i2c_transfer(client->adapter, msg, CS32G050_I2C_MSG_LEN) == CS32G050_I2C_MSG_LEN)
			return CS32G050_I2C_MSG_LEN;
	}

	hwlog_err("i2c read fail\n");
	return 0;
}

static int cs32g050_i2c_firmware_write(struct i2c_client *client, u8 *value, u16 num_bytes)
{
	int i;
	struct i2c_msg msg[CS32G050_I2C_MSG_LEN];

	if (!client || !value) {
		hwlog_err("i2c write input params null\n");
		return 0;
	}

	msg[0].addr = client->addr;
	msg[0].flags = 0;
	msg[0].buf = value;
	msg[0].len = num_bytes;

	for (i = 0; i < CS32G050_MAX_RETRY_TIME; i++) {
		if (i2c_transfer(client->adapter, msg, CS32G050_I2C_MSG_LEN) == CS32G050_I2C_MSG_LEN)
			return CS32G050_I2C_MSG_LEN;
	}

	hwlog_err("i2c write fail\n");
	return 0;
}

static bool cs32g050_wait_ping_complete(struct i2c_client *client, uint8_t *ping_ret)
{
	int err_retry = 0;
	uint8_t buf;

	if (!client || !ping_ret) {
		hwlog_err("wait ping complete input params null\n");
		return false;
	}

	while (err_retry < CS32G050_MAX_RETRY_TIME) {
		if (!cs32g050_i2c_firmware_read(client, &buf, CS32G050_I2C_PING_BUF_LEN)) {
			hwlog_err("wait ping complete fail\n");
			return false;
		}

		if ((buf & CS32G050_PING_STA_FLAG) == CS32G050_PING_STA_COMPLETE) {
			hwlog_info("wait ping complete success\n");
			ping_ret[0] = buf & CS32G050_PING_STA_FLAG;
			ping_ret[1] = buf >> CS32G050_PING_STA_HIGH_VALUE_OFFSET;
			return true;
		}

		if ((buf & CS32G050_PING_STA_FLAG) == CS32G050_PING_STA_ERROR) {
			err_retry += 1;
			hwlog_err("wait ping complete fail err_retry =%d\n", err_retry);
			msleep(CS32G050_SHORT_SLEEP);
		}
	}
	return false;
}

static bool cs32g050_get_status(struct i2c_client *client, uint8_t *info)
{
	uint8_t buf[CS32G050_GET_IC_STATUS_BUF_LEN] = {CS32G050_GET_IC_STATUS, CS32G050_IC_STATUS_LEN};
	uint8_t ping_result[CS32G050_PING_RET_NUM];
	uint8_t get_info[CS32G050_I2C_STATUS_INFO_LEN] = {CS32G050_GET_INFO};
	int read_info_len;

	if (!client || !info) {
		hwlog_err("get status input params null\n");
		return false;
	}

	if (!cs32g050_i2c_firmware_write(client, buf, CS32G050_GET_IC_STATUS_BUF_LEN)) {
		hwlog_err("get status fail\n");
		return false;
	}

	msleep(CS32G050_SHORT_SLEEP);
	if (!cs32g050_wait_ping_complete(client, ping_result)) {
		hwlog_err("get status wait ping complete fail\n");
		return false;
	}
	if (ping_result[0] != CS32G050_PING_STA_COMPLETE) {
		hwlog_err("get status ping result fail\n");
		return false;
	}

	read_info_len = ping_result[1] + 1;
	if (!cs32g050_i2c_firmware_write(client, get_info, CS32G050_I2C_STATUS_INFO_LEN) ||
		!cs32g050_i2c_firmware_read(client, info, read_info_len)) {
			hwlog_err("get status fail\n");
			return false;
		}

	hwlog_info("get status datalen = %x, chip_id = %x, run_bank = %x, bootversion0 = %x, bootversion1 = %x,\
		bootversion2 = %x, bootversion3 = %x, app_version0 = %x, app_version1 = %x, app_version2 = %x, app_version3 = %x\n",
		info[0], info[1], info[2], info[3], info[4], info[5], info[6], info[7], info[8], info[9], info[10]);
	return true;
}

static bool cs32g050_set_mcu(struct i2c_client *client, const uint8_t ctr_info)
{
	uint8_t buf[CS32G050_CMD_MCU_CTRL_LEN] = {CS32G050_CMD_MCU_CTRL, ctr_info};
	uint8_t ping_result[CS32G050_PING_RET_NUM];

	if (!client) {
		hwlog_err("set mcu input params null\n");
		return false;
	}

	if (!cs32g050_i2c_firmware_write(client, buf, CS32G050_CMD_MCU_CTRL_LEN)) {
		hwlog_err("set mcu fail\n");
		return false;
	}

	msleep(CS32G050_LONG_SLEEP);
	if (!cs32g050_wait_ping_complete(client, ping_result)) {
		hwlog_err("set mcu wait ping complete fail\n");
		return false;
	}
	if (ping_result[0] != CS32G050_PING_STA_COMPLETE) {
		hwlog_err("set mcu ping result fail\n");
		return false;
	}
	hwlog_err("set mcu success\n");
	return true;
}

static bool cs32g050_flash_check(struct i2c_client *client, uint8_t *data, int crc_check_enable)
{
	uint8_t ping_result[CS32G050_PING_RET_NUM];
	int read_info_len;
	uint8_t get_info[CS32G050_I2C_STATUS_INFO_LEN] = {CS32G050_GET_INFO};
	uint8_t *info;

	if (!client) {
		hwlog_err("flash check input params null\n");
		return false;
	}

	if (!cs32g050_wait_ping_complete(client, ping_result)) {
		hwlog_err("flash check wait ping complete fail\n");
		return false;
	}

	if (ping_result[0] == CS32G050_PING_STA_COMPLETE) {
		if (!crc_check_enable) {
			return true;
		} else {
			read_info_len = ping_result[1] + 1;
			info = kmalloc(read_info_len, GFP_KERNEL);
			if (!cs32g050_i2c_firmware_write(client, get_info, CS32G050_I2C_STATUS_INFO_LEN) ||
				!cs32g050_i2c_firmware_read(client, info, read_info_len)) {
				hwlog_err("flash check fail\n");
				kfree(info);
				info = NULL;
				return false;
			}

			// check crc value
			if (info[CS32G050_INFO_CRC_HIGH_INDEX] == data[CS32G050_DATA_CRC_HIGH_INDEX] &&
				info[CS32G050_INFO_CRC_LOW_INDEX] == data[CS32G050_DATA_CRC_LOW_INDEX]) {
				hwlog_err("flash check crc return success\n");
				kfree(info);
				info = NULL;
				return true;
			}
			kfree(info);
			info = NULL;
			hwlog_err("flash check crc send back return fail\n");
			return false;
		}
	}
	if (ping_result[0] == CS32G050_PING_STA_CRC_ERR)
		hwlog_err("flash check ping result fail\n");

	return false;
}

static bool cs32g050_flash_block(struct i2c_client *client, uint8_t *block_data, uint8_t block_size, const bool first_block, int crc_check_enable)
{
	int j;
	int data_len = block_size + CS32G050_BLOCK_DATA_HEADER_LEN;
	uint16_t crc_result;
	uint8_t *data;

	if (!client || !block_data) {
		hwlog_err("flash block input params null\n");
		return false;
	}

	crc_result = cs32g050_crc_func(block_size, block_data, CS32G050_CRC_POLICY_VALUE, CS32G050_CRC_INIT_VALUE, 0);
	data = kmalloc(data_len, GFP_KERNEL);
	data[0] = CS32G050_CMD_FLASH_WRITE;
	data[1] = block_size + CS32G050_BLOCK_DATA_INFO_LEN;
	data[2] = (uint8_t)(crc_result & 0xFF);
	data[3] = (uint8_t)(crc_result >> CS32G050_BYTE_LENGTH);
	data[4] = block_size;
	for (j = 0; j < block_size; j++)
		data[j + CS32G050_BLOCK_DATA_HEADER_LEN] = block_data[j];

	if (!cs32g050_i2c_firmware_write(client, data, data_len)) {
		hwlog_err("i2c flash block fail\n");
		kfree(data);
		data = NULL;
		return false;
	}
	msleep(CS32G050_UPDATE_FLASH_BLOCK_DELAY);

	if (first_block)
		msleep(CS32G050_LONG_SLEEP);
	if (!cs32g050_flash_check(client, data, crc_check_enable)) {
		hwlog_err("flash block check fail\n");
		kfree(data);
		data = NULL;
		return false;
	}
	kfree(data);
	data = NULL;
	return true;
}

static bool cs32g050_flash_fw(struct i2c_client *client, const uint8_t *fw, const int length, const int crc_check_enable)
{
	int fw_len;
	int i;
	int j;
	uint8_t *block;

	if (!client || !fw) {
		hwlog_err("flash fw input params null\n");
		return false;
	}

	for (i = 0; i < length; i += CS32G050_FW_BLOCK_SIZE) {
		if (length - i > CS32G050_FW_BLOCK_SIZE) {
			fw_len = CS32G050_FW_BLOCK_SIZE;
		} else {
			fw_len = length - i;
		}
		block = kmalloc(fw_len, GFP_KERNEL);
		for (j = 0; j < fw_len; j++)
			block[j] = fw[i + j];
		if (!cs32g050_flash_block(client, block, fw_len, i == 0, crc_check_enable)) {
			hwlog_err("flash block fail\n");
			kfree(block);
			block = NULL;
			return false;
		}
		kfree(block);
		block = NULL;
	}
	return true;
}

static bool cs32g050_flash_validate(struct i2c_client *client)
{
	uint8_t data[CS32G050_CMD_VALIDATION_LEN] = {CS32G050_CMD_VALIDATION};
	uint8_t ping_result[CS32G050_PING_RET_NUM];

	if (!client) {
		hwlog_err("flash validate input params null\n");
		return false;
	}

	if (!cs32g050_i2c_firmware_write(client, data, CS32G050_CMD_VALIDATION_LEN)) {
		hwlog_err("flash validate fail\n");
		return false;
	}

	msleep(CS32G050_REBOOT_SLEEP);

	if (!cs32g050_wait_ping_complete(client, ping_result)) {
		hwlog_err("flash validate ping fail\n");
		return false;
	}

	if (ping_result[0] != CS32G050_PING_STA_COMPLETE) {
		hwlog_err("flash validate ping result fail\n");
		return false;
	}

	return true;
}

static bool cs32g050_mcu_reboot(struct i2c_client *client)
{
	uint8_t data[CS32G050_MCU_REBOOT_BUF_LEN] = {CS32G050_CMD_RESET_TO_FLASH};

	if (!client) {
		hwlog_err("mcu reboot input params null\n");
		return false;
	}

	if (!cs32g050_i2c_firmware_write(client, data, CS32G050_MCU_REBOOT_BUF_LEN)) {
		hwlog_err("mcu reboot fail\n");
		return false;
	}

	msleep(CS32G050_REBOOT_SLEEP);
	return true;
}

static bool cs32g050_version_check(const struct update_para *update_param, uint8_t *ic_status)
{
	int ic_version;

	if (!ic_status || !update_param) {
		hwlog_err("version check input params null\n");
		return false;
	}
	// ic_status : {datalen , chip_id, run_bank, bootversion0, bootversion1, bootversion2, bootversion3,
	// app_version0, app_version1, app_version2, app_version3}
	ic_version = (ic_status[CS32G050_APP_VERSION3_INDEX] << CS32G050_APP_VERSION3_MOVED_BITS) |
		(ic_status[CS32G050_APP_VERSION2_INDEX] << CS32G050_APP_VERSION2_MOVED_BITS) |
		(ic_status[CS32G050_APP_VERSION1_INDEX] << CS32G050_APP_VERSION1_MOVED_BITS) |
		ic_status[CS32G050_APP_VERSION0_INDEX];
	hwlog_info("begin check version, ic_version = %x, firmware_version = %x\n", ic_version, update_param->firmware_version);
	if (ic_version >= update_param->firmware_version) {
		hwlog_err("ic firmware version is newest, no need update\n");
		return false;
	}

	return true;
}

static int cs32g050_flash_proc(struct i2c_client *client, const struct update_para *update_param, bool update_mode)
{
	uint8_t ic_status[CS32G050_IC_STATUS_LEN + 1];
	uint8_t *fw_file = NULL;
	int fw_size;

	if (!client || !update_param) {
		hwlog_err("flash proc input params null\n");
		return 0;
	}

	if (!cs32g050_get_status(client, ic_status)) {
		hwlog_err("flash proc get status fail\n");
		return 0;
	}

	if (!cs32g050_version_check(update_param, ic_status))
		return 0;

	if (ic_status[CS32G050_BANK_PARTITION_INDEX] == CS32G050_BANK_PARTITION_A) {
		fw_file = update_param->bin_file2;
		fw_size = update_param->bin_file2_size;
	} else if (ic_status[CS32G050_BANK_PARTITION_INDEX] == CS32G050_BANK_PARTITION_B) {
		fw_file = update_param->bin_file1;
		fw_size = update_param->bin_file1_size;
	} else {
		hwlog_err("not BANK_PARTITION_A or BANK_PARTITION_B ic_status[2] = %d\n", ic_status[CS32G050_BANK_PARTITION_INDEX]);
		return 0;
	}

	if (!cs32g050_set_mcu(client, CS32G050_CMD_CTRL_FLASH_INIT)) {
		hwlog_err("flash proc set mcu fail\n");
		return 0;
	}

	if (!cs32g050_flash_fw(client, fw_file, fw_size, update_param->crc_check_enable)) {
		hwlog_err("flash fw fail\n");
		return 0;
	}
	if (!cs32g050_flash_validate(client)) {
		hwlog_err("flash validate fail\n");
		return 0;
	}
	if (!update_mode) {
		if (!cs32g050_mcu_reboot(client)) {
			hwlog_err("mcu reboot fail\n");
			return 0;
		}
	} else {
		hwlog_info("firmware silent update success\n");
	}

	if (!cs32g050_get_status(client, ic_status)) {
		hwlog_err("flash proc get status fail\n");
		return 0;
	}

	return update_param->firmware_version;
}

/***
 *
 * @param client i2c_client
 * @param update_mode 1 silent update, reboot to effect;0 effect Immediately,usb may disconnect
 * @return
 */
int cs32g050_update(struct i2c_client *client, struct device_node *node, bool update_mode)
{
	int ret;
	struct update_para update_param = {-1, -1, 0, 0, 0, 0, 0};

	if (!client || !node) {
		hwlog_err("update firmware input params fail\n");
		return 0;
	}

	hwlog_info("cs32g050 update begin!!!\n");
	if (!cs32g050_update_param_init(node, &update_param)) {
		hwlog_err("update param init fail!!!\n");
		return 0;
	}

	ret = cs32g050_flash_proc(client, &update_param, update_mode);
	kfree(update_param.bin_file2);
	kfree(update_param.bin_file1);
	update_param.bin_file1 = NULL;
	update_param.bin_file2 = NULL;
	if (!ret) {
		hwlog_err("update firmware version fail\n");
		return ret;
	}

	hwlog_info("flash proc success, final firmware version = %x\n", ret);
	msleep(CS32G050_LONG_SLEEP);

	return ret;
}
