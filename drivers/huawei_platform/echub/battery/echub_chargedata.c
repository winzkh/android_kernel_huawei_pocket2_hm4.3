/*
 * echub_chargedata.c
 *
 * driver for echub charge-log and big data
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
#include "echub_chargedata.h"
#include <chipset_common/hwpower/common_module/power_log.h>

static struct echub_chargedata_device_info *g_ec_chargedata_di;

static const char* const g_echub_chargelog_head[ECHUB_CHARGELOG_END] = {
	[ECHUB_CHARGEDATA_TEMPERATURE] = "Temp",
	[ECHUB_CHARGEDATA_VOLTAGE] = "Vbat",
	[ECHUB_CHARGEDATA_CURRENT] = "Ibat",
	[ECHUB_CHARGEDATA_AVERAGE_CURRENT] = "AvgIbat",
	[ECHUB_CHARGEDATA_RSOC] = "RSoc",
	[ECHUB_CHARGEDATA_ASOC] = "ASoc",
	[ECHUB_CHARGEDATA_REMAINING_CAPACITY] = "RmCap",
	[ECHUB_CHARGEDATA_FULL_CHARGE_CAPACITY] = "FulCap",
	[ECHUB_CHARGEDATA_CHARGING_CURRENT] = "Imax",
	[ECHUB_CHARGEDATA_CHARGING_VOLTAGE] = "Vmax",
	[ECHUB_CHARGEDATA_BATTERY_STATUS] = "BatSta",
	[ECHUB_CHARGEDATA_CYCLE_COUNT] = "Cycle",
	[ECHUB_CHARGEDATA_CELL_VOLTAGE1] = "Vcell1",
	[ECHUB_CHARGEDATA_CELL_VOLTAGE2] = "Vcell2",
	[ECHUB_CHARGEDATA_CELL_VOLTAGE3] = "Vcell3",
	[ECHUB_CHARGEDATA_CELL_VOLTAGE4] = "Vcell4",
	[ECHUB_CHARGEDATA_STATE_OF_HEALTH] = "SoH",
	[ECHUB_CHARGEDATA_SAFETY_STATUS] = "SafSta",
	[ECHUB_CHARGEDATA_PF_STATUS] = "PFSta",
	[ECHUB_CHARGEDATA_OPERATION_STATUS] = "OPSta",
	[ECHUB_CHARGEDATA_CHARGING_STATUS] = "ChgSta",
	[ECHUB_CHARGEDATA_GAUING_STATUS] = "GauSta",
	[ECHUB_CHARGEDATA_INNER_TEMP] = "InTemp",
	[ECHUB_CHARGEDATA_TS1TEMP] = "Ts1Temp",
	[ECHUB_CHARGEDATA_TS2TEMP] = "Ts2Temp",
	[ECHUB_CHARGEDATA_TS3TEMP] = "Ts3Temp",
	[ECHUB_CHARGEDATA_TS4TEMP] = "Ts4Temp",
	[ECHUB_CHARGEDATA_CELL_TEMP] = "CelTemp",
	[ECHUB_CHARGEDATA_FET_TEMP] = "FetTemp",
	[ECHUB_CHARGEDATA_ALGO_TEMP] = "AlgoTemp",
	[ECHUB_CHARGEDATA_CHG_OP0] = "ChgOP0",
	[ECHUB_CHARGEDATA_CHG_OP1] = "ChgOP1",
	[ECHUB_CHARGEDATA_CHG_OP2] = "ChgOP2",
	[ECHUB_CHARGEDATA_CHG_OP3] = "ChgOP3",
	[ECHUB_CHARGEDATA_CHG_OP4] = "ChgOP4",
	[ECHUB_CHARGEDATA_CHG_OP5] = "ChgOP5",
	[ECHUB_CHARGEDATA_CHG_PROCHOTOP0] = "ChgPOp0",
	[ECHUB_CHARGEDATA_CHG_PROCHOTOP1] = "ChgPOp1",
	[ECHUB_CHARGEDATA_CHG_PROCHOTSTATUS] = "ChgPSta",
	[ECHUB_CHARGEDATA_CHG_STATUS] = "ChgSta",
	[ECHUB_CHARGEDATA_CHG_STATUS2] = "ChgSta2",
	[ECHUB_CHARGEDATA_CHG_VSYSMIN] = "ChgVsmin",
	[ECHUB_CHARGEDATA_CHG_VOLTAGE] = "ChgV",
	[ECHUB_CHARGEDATA_CHG_CURRENT] = "ChgI",
	[ECHUB_CHARGEDATA_CHG_INPUTCURRENT] = "ChgInC",
	[ECHUB_CHARGEDATA_CHG_INPUTVOLTAGE] = "ChgInV",
	[ECHUB_CHARGEDATA_CHG2_OP0] = "Chg2OP0",
	[ECHUB_CHARGEDATA_CHG2_OP1] = "Chg2OP1",
	[ECHUB_CHARGEDATA_CHG2_OP2] = "Chg2OP2",
	[ECHUB_CHARGEDATA_CHG2_OP3] = "Chg2OP3",
	[ECHUB_CHARGEDATA_CHG2_OP4] = "Chg2OP4",
	[ECHUB_CHARGEDATA_CHG2_OP5] = "Chg2OP5",
	[ECHUB_CHARGEDATA_CHG2_PROCHOTOP0] = "Chg2POp0",
	[ECHUB_CHARGEDATA_CHG2_PROCHOTOP1] = "Chg2POp1",
	[ECHUB_CHARGEDATA_CHG2_PROCHOTSTATUS] = "Chg2PSta",
	[ECHUB_CHARGEDATA_CHG2_STATUS] = "Chg2Sta",
	[ECHUB_CHARGEDATA_CHG2_STATUS2] = "Chg2Sta2",
	[ECHUB_CHARGEDATA_CHG2_VSYSMIN] = "Chg2Vsmin",
	[ECHUB_CHARGEDATA_CHG2_VOLTAGE] = "Chg2V",
	[ECHUB_CHARGEDATA_CHG2_CURRENT] = "Chg2I",
	[ECHUB_CHARGEDATA_CHG2_INPUTCURRENT] = "Chg2InC",
	[ECHUB_CHARGEDATA_CHG2_INPUTVOLTAGE] = "Chg2InV",
	[ECHUB_CHARGEDATA_PD_VBUS] = "PDVbus",
	[ECHUB_CHARGEDATA_PDO] = "PDO",
	[ECHUB_CHARGEDATA_SOC_NTC] = "SOCNTC",
	[ECHUB_CHARGEDATA_CHARGER_NTC] = "ChgNTC",
	[ECHUB_CHARGEDATA_AMBIENCE_NTC] = "AmbNTC",
	[ECHUB_CHARGEDATA_FAN0_SPEED] = "Fan0S",
	[ECHUB_CHARGEDATA_FAN1_SPEED] = "Fan1S",
};

static const struct echub_batt_info g_echub_batt_info[] = {
	{ ECHUB_CHARGEDATA_RSOC, 1, 2 },
	{ ECHUB_CHARGEDATA_VOLTAGE, 3, 2 },
	{ ECHUB_CHARGEDATA_BATTERY_STATUS, 9, 2 },
	{ ECHUB_CHARGEDATA_CURRENT, 11, 2 },
	{ ECHUB_CHARGEDATA_AVERAGE_CURRENT, 13, 2 },
	{ ECHUB_CHARGEDATA_TEMPERATURE, 15, 2 },
	{ ECHUB_CHARGEDATA_CHARGING_CURRENT, 17, 2 },
	{ ECHUB_CHARGEDATA_CHARGING_VOLTAGE, 19, 2 },
	{ ECHUB_CHARGEDATA_CELL_VOLTAGE1, 31, 2 },
	{ ECHUB_CHARGEDATA_CELL_VOLTAGE2, 33, 2 },
	{ ECHUB_CHARGEDATA_CELL_VOLTAGE3, 35, 2 },
	{ ECHUB_CHARGEDATA_CELL_VOLTAGE4, 37, 2 },
	{ ECHUB_CHARGEDATA_TS1TEMP, 39, 2 },
	{ ECHUB_CHARGEDATA_TS2TEMP, 41, 2 },
	{ ECHUB_CHARGEDATA_TS3TEMP, 43, 2 },
	{ ECHUB_CHARGEDATA_TS4TEMP, 45, 2 },
	{ ECHUB_CHARGEDATA_SAFETY_STATUS, 49, 4 },
	{ ECHUB_CHARGEDATA_PF_STATUS, 53, 4 },
	{ ECHUB_CHARGEDATA_OPERATION_STATUS, 57, 4 },
	{ ECHUB_CHARGEDATA_STATE_OF_HEALTH, 61, 2 },
	{ ECHUB_CHARGEDATA_CHARGING_STATUS, 63, 4 },
	{ ECHUB_CHARGEDATA_ASOC, 67, 2 },
	{ ECHUB_CHARGEDATA_REMAINING_CAPACITY, 69, 2 },
	{ ECHUB_CHARGEDATA_FULL_CHARGE_CAPACITY, 71, 2 },
	{ ECHUB_CHARGEDATA_CYCLE_COUNT, 73, 2 },
	{ ECHUB_CHARGEDATA_INNER_TEMP, 155, 2 },
	{ ECHUB_CHARGEDATA_CELL_TEMP, 157, 2 },
	{ ECHUB_CHARGEDATA_GAUING_STATUS, 161, 4 },
};

static int echub_chargedata_convert2int(u8 *para, int length)
{
	int i;
	int res = 0;

	if (!para)
		return -EINVAL;

	for (i = 0; i < length; i++) {
		res += para[i] << (i * ECHUB_BITS_PER_BYTE);
	}

	return res;
}

static void echub_chargedata_hmi_read_word(struct echub_chargedata_device_info *di, int index, int *target)
{
	int ret;
	u8 rev_buf[ECHUB_HMI_REV_BUFF_LEN_WORD] = { 0 };

	if (!di || !target) {
		echub_err("%s: di NULL\n", __func__);
		return;
	}

	ret = hmi_transfer(index, NULL, 0, rev_buf, ECHUB_HMI_REV_BUFF_LEN_WORD);
	if (ret) {
		echub_err("%s: hmi read err\n", __func__);
		return;
	}

	*target = echub_chargedata_convert2int(rev_buf, ECHUB_PARA_LEN_4BYTES);
}

static int echub_chargedata_convert_temp(int tempK)
{
	return tempK / ECHUB_CAHRGEDATA_BAT_TEMP_UNIT - ECHUB_CAHRGEDATA_BAT_TEMP_ZERO;
}

static void echub_chargedata_hmi_get_batt_info(struct echub_chargedata_device_info *di)
{
	int i, ret;
	u8 input_buff = 0;
	u8 rev_buf[ECHUB_HMI_REV_BUFF_LEN_BLOCK] = { 0 };

	if (!di) {
		echub_err("%s: di NULL\n", __func__);
		return;
	}

	ret = hmi_transfer(GET_BATTART_DFX_LOG, &input_buff, 1, rev_buf, ECHUB_HMI_REV_BUFF_LEN_BLOCK);
	if (ret) {
		echub_err("%s: hmi read err\n", __func__);
		return;
	}

	for (i = 0; i < ARRAY_SIZE(g_echub_batt_info); i++)
		di->charge_data[g_echub_batt_info[i].para] =
			echub_chargedata_convert2int(rev_buf + g_echub_batt_info[i].index, g_echub_batt_info[i].length);

	/* convert temp °K to °C */
	di->charge_data[ECHUB_CHARGEDATA_TEMPERATURE] = echub_chargedata_convert_temp(di->charge_data[ECHUB_CHARGEDATA_TEMPERATURE]);
	di->charge_data[ECHUB_CHARGEDATA_TS1TEMP] = echub_chargedata_convert_temp(di->charge_data[ECHUB_CHARGEDATA_TS1TEMP]);
	di->charge_data[ECHUB_CHARGEDATA_TS2TEMP] = echub_chargedata_convert_temp(di->charge_data[ECHUB_CHARGEDATA_TS2TEMP]);
	di->charge_data[ECHUB_CHARGEDATA_TS3TEMP] = echub_chargedata_convert_temp(di->charge_data[ECHUB_CHARGEDATA_TS3TEMP]);
	di->charge_data[ECHUB_CHARGEDATA_TS4TEMP] = echub_chargedata_convert_temp(di->charge_data[ECHUB_CHARGEDATA_TS4TEMP]);
	di->charge_data[ECHUB_CHARGEDATA_INNER_TEMP] = echub_chargedata_convert_temp(di->charge_data[ECHUB_CHARGEDATA_INNER_TEMP]);
	di->charge_data[ECHUB_CHARGEDATA_CELL_TEMP] = echub_chargedata_convert_temp(di->charge_data[ECHUB_CHARGEDATA_CELL_TEMP]);

	/* correct wrong Ibat to negative number */
	di->charge_data[ECHUB_CHARGEDATA_CURRENT] = (short)di->charge_data[ECHUB_CHARGEDATA_CURRENT];
	di->charge_data[ECHUB_CHARGEDATA_AVERAGE_CURRENT] = (short)di->charge_data[ECHUB_CHARGEDATA_AVERAGE_CURRENT];
}

static void echub_chargedata_hmi_get_chager_info(struct echub_chargedata_device_info *di)
{
	int i, ret;
	int index = 1;
	u8 input_buff = 0;
	u8 rev_buf[ECHUB_HMI_REV_BUFF_LEN_BLOCK] = { 0 };

	if (!di) {
		echub_err("%s: di NULL\n", __func__);
		return;
	}

	ret = hmi_transfer(GET_CHARGE_DFX_LOG, &input_buff, 1, rev_buf, ECHUB_HMI_REV_BUFF_LEN_BLOCK);
	if (ret) {
		echub_err("%s: hmi read err\n", __func__);
		return;
	}

	for (i = ECHUB_CHARGEDATA_CHG_OP0; i <= ECHUB_CHARGEDATA_CHG_INPUTVOLTAGE; i++) {
		di->charge_data[i] = echub_chargedata_convert2int(rev_buf + index, ECHUB_PARA_LEN_2BYTES);
		index += ECHUB_PARA_LEN_2BYTES;
	}

	/* modify parameter */
	di->charge_data[ECHUB_CHARGEDATA_CHG_INPUTCURRENT] =
		(di->charge_data[ECHUB_CHARGEDATA_CHG_INPUTCURRENT] >> ECHUB_BITS_PER_BYTE) * INPUT_CURR_UNIT;
	di->charge_data[ECHUB_CHARGEDATA_CHG_INPUTVOLTAGE] += INPUT_VOLT_INCREMENT;

    /* The last 128 kbit/s indicates charge2 */
    index = ECHUB_HMI_CHARGER2_OFFSET + 1;    // skip log_version
	for (i = ECHUB_CHARGEDATA_CHG2_OP0; i <= ECHUB_CHARGEDATA_CHG2_INPUTVOLTAGE; i++) {
		di->charge_data[i] = echub_chargedata_convert2int(rev_buf + index, ECHUB_PARA_LEN_2BYTES);
		index += ECHUB_PARA_LEN_2BYTES;
	}

	/* modify parameter */
	di->charge_data[ECHUB_CHARGEDATA_CHG2_INPUTCURRENT] =
		(di->charge_data[ECHUB_CHARGEDATA_CHG2_INPUTCURRENT] >> ECHUB_BITS_PER_BYTE) * INPUT_CURR_UNIT;
	di->charge_data[ECHUB_CHARGEDATA_CHG2_INPUTVOLTAGE] += INPUT_VOLT_INCREMENT;
}

static int echub_chargedata_dump_head(char *buffer, int size, void *dev_data)
{
	int i, ret;
	char front_space[] = "    ";
	char head_buff[ECHUB_CHARGELOG_HEAD_BUF_LEN] = { 0 };
	struct echub_chargedata_device_info *di = dev_data;

	if (!buffer || !di)
		return -EPERM;

	ret = snprintf_s(buffer, size, size - 1, "%s", front_space);
	if (ret < 0) {
			echub_err("%s:snprintf err\n", __func__);
			return ret;
	}
	size -= strlen(front_space);

	for (i = 0; i < ECHUB_CHARGELOG_END; i++) {
		ret = snprintf_s(head_buff, ECHUB_CHARGELOG_HEAD_BUF_LEN, ECHUB_CHARGELOG_HEAD_BUF_LEN - 1,
			"%-12s", g_echub_chargelog_head[i]);
		if (ret < 0) {
			echub_err("%s:snprintf err\n", __func__);
			return ret;
		}

		ret = strcat_s(buffer, size, head_buff);
		if (ret < 0) {
			echub_err("%s:strcat err\n", __func__);
			return ret;
		}
		size -= strlen(head_buff);
	}

	return 0;
}

static int echub_chargedata_dump_content(char *buffer, int size, void *dev_data)
{
	int i, ret;
	char front_space[] = "    ";
	char content_buff[ECHUB_CHARGELOG_CONTENT_BUF_LEN] = { 0 };
	struct echub_chargedata_device_info *di = dev_data;

	if (!buffer || !di) {
		echub_err("%s di is NULL\n", __func__);
		return -EPERM;
	}

	echub_chargedata_hmi_get_batt_info(di);
	echub_chargedata_hmi_get_chager_info(di);

	ret = snprintf_s(buffer, size, size - 1, "%s", front_space);
	if (ret < 0) {
			echub_err("%s:snprintf err\n", __func__);
			return ret;
	}
	size -= strlen(front_space);

	for (i = 0; i < ECHUB_CHARGELOG_END; i++) {
		if (((i >= ECHUB_CHARGEDATA_SAFETY_STATUS) && (i <= ECHUB_CHARGEDATA_GAUING_STATUS)) ||
			((i >= ECHUB_CHARGEDATA_CHG_OP0) && (i <= ECHUB_CHARGEDATA_CHG_STATUS2)) ||
			((i >= ECHUB_CHARGEDATA_CHG2_OP0) && (i <= ECHUB_CHARGEDATA_CHG2_STATUS2))) {
			ret = snprintf_s(content_buff, ECHUB_CHARGELOG_CONTENT_BUF_LEN, ECHUB_CHARGELOG_CONTENT_BUF_LEN - 1,
				"0x%-10x", di->charge_data[i]);
			if (ret < 0) {
				echub_err("%s:snprintf err\n", __func__);
				return ret;
			}
		} else {
			ret = snprintf_s(content_buff, ECHUB_CHARGELOG_CONTENT_BUF_LEN, ECHUB_CHARGELOG_CONTENT_BUF_LEN - 1,
				"%-12d", di->charge_data[i]);
			if (ret < 0) {
				echub_err("%s:snprintf err\n", __func__);
				return ret;
			}
		}
		ret = strcat_s(buffer, size, content_buff);
		if (ret < 0) {
			echub_err("%s:strcat err\n", __func__);
			return ret;
		}
		size -= strlen(content_buff);
	}

	return 0;
}

static struct power_log_ops echub_chargelog_ops = {
	.dev_name = "echub_chargedata",
	.dump_log_head = echub_chargedata_dump_head,
	.dump_log_content = echub_chargedata_dump_content,
};

static int echub_chargedata_probe(struct platform_device *pdev)
{
	int ret;
	struct device_node *np = NULL;
	struct device *dev = NULL;
	struct echub_chargedata_device_info *di = NULL;

	echub_info("[%s] enter\n", __func__);
	if (!pdev || !pdev->dev.of_node)
		return -ENODEV;

	di = devm_kzalloc(&pdev->dev, sizeof(*di), GFP_KERNEL);
	if (!di)
		return -ENOMEM;

	platform_set_drvdata(pdev, di);
	g_ec_chargedata_di = di;
	di->pdev = pdev;
	dev = &pdev->dev;
	np = dev->of_node;

	echub_chargelog_ops.dev_data = (void *)di;
	ret = power_log_ops_register(&echub_chargelog_ops);
	if (ret < 0) {
		echub_err("%s:power log ops register fail\n", __func__);
		goto FERR_DEVICE_INFO;
	}

	echub_info("%s ok\n", __func__);
	return 0;

FERR_DEVICE_INFO:
	platform_set_drvdata(pdev, NULL);
	devm_kfree(&pdev->dev, di);
	g_ec_chargedata_di = NULL;
	echub_err("%s fail\n", __func__);
	return ret;
}

static int echub_chargedata_remove(struct platform_device *pdev)
{
	struct echub_chargedata_device_info *di = NULL;

	if (!pdev)
		return -ENODEV;

	di = platform_get_drvdata(pdev);
	platform_set_drvdata(pdev, NULL);
	devm_kfree(&pdev->dev, di);
	g_ec_chargedata_di = NULL;
	return 0;
}

static const struct of_device_id echub_chargedata_match_table[] = {
	{ .compatible = "huawei,echub_chargedata" },
	{},
};

static struct platform_driver echub_chargedata_driver = {
	.probe = echub_chargedata_probe,
	.remove = echub_chargedata_remove,
	.driver = {
		.name = "huawei,echub_chargedata",
		.owner = THIS_MODULE,
		.of_match_table = of_match_ptr(echub_chargedata_match_table),
	},
};

static int __init echub_chargedata_init(void)
{
	echub_info("[%s] enter\n", __func__);
	return platform_driver_register(&echub_chargedata_driver);
}

static void __exit echub_chargedata_exit(void)
{
	platform_driver_unregister(&echub_chargedata_driver);
}

late_initcall(echub_chargedata_init);
module_exit(echub_chargedata_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("echub chargedata driver");
MODULE_AUTHOR("Huawei Technologies Co., Ltd.");