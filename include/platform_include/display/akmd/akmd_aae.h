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

#ifndef AKMD_AAE_H
#define AKMD_AAE_H

#include <linux/types.h>

#define RES_IOCTL_MAGIC 'R'
#define AAE_IOCTL_MAGIC 'A'

// for res_mgr ioctl
#define RES_REGISTER_TYPES   _IOWR(RES_IOCTL_MAGIC, RES_IOCTL_REGISTER_TYPES, uint64_t) // enum res_types
#define RES_MAP_IOVA         _IOWR(RES_IOCTL_MAGIC, RES_IOCTL_MAP_IOVA, struct aae_dma_buf)
#define RES_UNMAP_IOVA       _IOWR(RES_IOCTL_MAGIC, RES_IOCTL_UNMAP_IOVA, struct aae_dma_buf)

enum {
	RES_IOCTL_REGISTER_TYPES = 0x10,
	RES_IOCTL_MAP_IOVA,
	RES_IOCTL_UNMAP_IOVA,
	RES_IOCTL_CMD_MAX,
};

#define AAE_COMMIT _IOW(AAE_IOCTL_MAGIC, AAE_IOCTL_COMMIT, struct aae_commit)

enum {
	AAE_IOCTL_COMMIT = 0x10,
};

enum color_mode {
	COLOR_MODE_NATIVE = 0,
	COLOR_MODE_STANDARD_BT601_625 = 1,
	COLOR_MODE_STANDARD_BT601_625_UNADJUSTED = 2,
	COLOR_MODE_STANDARD_BT601_525 = 3,
	COLOR_MODE_STANDARD_BT601_525_UNADJUSTED = 4,
	COLOR_MODE_STANDARD_BT709 = 5,
	COLOR_MODE_DCI_P3 = 6,
	COLOR_MODE_SRGB = 7,
	COLOR_MODE_ADOBE_RGB = 8,
	COLOR_MODE_DISPLAY_P3 = 9,
	COLOR_MODE_BT2020 = 10,
	COLOR_MODE_BT2100_PQ = 11,
	COLOR_MODE_BT2100_HLG = 12,
};

static inline const char* ColorModeToStr(int type)
{
	switch (type) {
		case COLOR_MODE_DISPLAY_P3:
			return "P3";
		case COLOR_MODE_SRGB:
			return "SRGB";
		case COLOR_MODE_STANDARD_BT709:
			return "BT709";
		case COLOR_MODE_BT2020:
			return "BT2020";
		default:
			return "UNKNOWN";
	}
}
#define COLOR_MODE_COUNT_MAX 5

#define AAE_HW_TYPE_FPGA 0
#define AAE_HW_TYPE_ASIC 1
#define AAE_SOC_TYPE_ES  0
#define AAE_SOC_TYPE_CS  1

enum aae_version_code {
	AAE_ACCEL_V100 = 0x8000,
};

union aae_version {
	uint64_t value;
	struct {
		uint64_t version   : 32;     /* serial number */
		uint64_t reserved1 : 16;
		uint64_t hw_type   : 1;      /* fpga or asic */
		uint64_t soc_type  : 1;     /* es or cs */
		uint64_t reserved2 : 14;
	} info;
};

enum res_types {
	RES_OPERATORS = BIT(0),
	RES_DVFS = BIT(1),
	RES_MAPPER = BIT(2),
};

struct aae_dma_buf {
	int32_t share_fd;
	uint64_t iova;
	uint64_t size;
};

struct aae_layer {
	int32_t share_fd;
	int32_t acquired_fence;
	uint32_t format;
	uint32_t stride;
	bool is_protected_mode;
};

#define AAE_LAYER_MAX_COUNT 6
struct aae_commit {
	uint32_t scene_id;
	uint32_t cmdlist_id;
	uint32_t layer_count;
	int32_t protected_wch_id;  // add for drm layers config
	struct aae_layer layer[AAE_LAYER_MAX_COUNT];
	uint32_t commit_index;
	uint32_t perf_level;
};

#endif
