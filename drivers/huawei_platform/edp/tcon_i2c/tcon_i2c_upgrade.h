/**
 * Copyright (c) Huawei Technologies Co., Ltd. 2023-2024. All rights reserved.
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

#ifndef _TCON_I2C_UPGRADE_H_
#define _TCON_I2C_UPGRADE_H_

#define TCON_BIN_MAX 5

struct fw_name_list {
    int count;
    const char *name_list[TCON_BIN_MAX];
};

int get_tconic_vendor(unsigned short *vendor, unsigned short *version);
int check_bin_valid(const struct firmware *fw, unsigned short tcon_vendor,
                    unsigned short tcon_version, bool vendor_check_enable);
int update_tconic_fw_request(const struct firmware *fw, unsigned short tcon_vendor, unsigned short tcon_version);
#endif /* _TCON_I2C_UPGRADE_H_ */
