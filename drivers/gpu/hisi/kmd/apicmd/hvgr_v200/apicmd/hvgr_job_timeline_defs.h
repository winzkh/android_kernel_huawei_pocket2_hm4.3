/*
 * Copyright (c) Hisilicon Technologies Co., Ltd. 2024-2024. All rights reserved.
 *
 * This program is free software and is provided to you under the terms of the
 * GNU General Public License version 2 as published by the Free Software
 * Foundation, and any use by you of this program is subject to the terms
 * of such GNU licence.
 */

#ifndef HVGR_JOB_TIMELINE_DEFS_H
#define HVGR_JOB_TIMELINE_DEFS_H

#include "linux/types.h"

typedef enum {
	JOB_TIMELINE_DEP_INFO = 0,
	JOB_TIMELINE_SPECIAL_NOTIFY,
	JOB_TIMELINE_PHYCHN_STATE,
	JOB_TIMELINE_SVD,
	JOB_TIMELINE_FENCE,
	JOB_TIMELINE_VK_SUBMIT,
	JOB_TIMELINE_CMD_BUF_BUILD,
	JOB_TIMELINE_END,
} job_timeline_msg;

#define HVGR_DATAN_MAX_JOB_TYPE              3
#define HVGR_DATAN_MAX_DEPS_COUNT            50

struct hvgr_ioctl_timeline_dep_info {
	uint32_t token;
	uint32_t token_id;
	uint32_t queue_id;
	uint32_t chain_type;
	uint16_t job_cnt[HVGR_DATAN_MAX_JOB_TYPE];
	uint64_t begin_chain_build_timestamp;
	uint64_t end_chain_build_timestamp;
	uint64_t end_cmar_sched_timestamp;
	uint16_t *deps_list;
	uint16_t deps_num;
};

struct hvgr_ioctl_timeline_special_notify {
	uint32_t token_id;
	uint32_t queue_id;
	uint16_t deps_num;
	uint16_t *deps_list;
	uint64_t end_cmar_sched_timestamp;
};

struct hvgr_datan_timeline_dep_info {
	uint32_t token;
	uint32_t token_id;
	uint32_t queue_id;
	uint32_t chain_type;
	uint16_t job_cnt[HVGR_DATAN_MAX_JOB_TYPE];
	uint16_t deps_num;
	uint16_t deps_list[HVGR_DATAN_MAX_DEPS_COUNT];
	uint64_t begin_chain_build_timestamp;
	uint64_t end_chain_build_timestamp;
	uint64_t end_cmar_sched_timestamp;
};

struct hvgr_datan_timeline_special_notify {
	uint32_t token_id;
	uint32_t queue_id;
	uint16_t deps_num;
	uint16_t deps_list[HVGR_DATAN_MAX_DEPS_COUNT];
	uint64_t end_cmar_sched_timestamp;
};

struct hvgr_datan_timeline_phychn_state {
	uint16_t channel_id;
	uint16_t bind_state;
	uint32_t queue_id;
	uint64_t phychn_timestamp;
};

struct hvgr_datan_timeline_chain_boundary {
	uint16_t boundary;
	uint16_t chain_type;
	uint32_t token;
	uint32_t queue_id;
	uint32_t chain_id;
	uint64_t boundary_timestamp;
};

struct hvgr_datan_timeline_fence {
	uint32_t token_id;
	uint64_t wait_fence_timestamp;
};

struct hvgr_datan_timeline_vk_submit {
	uint64_t submit_begin_time;
	uint64_t submit_end_time;
};

struct hvgr_datan_timeline_cmd_buf_build {
	uint64_t cmd_buf_begin_time;
	uint64_t cmd_buf_end_time;
};

struct hvgr_ioctl_timelime_submit {
	job_timeline_msg msg_type;
	union {
		struct hvgr_ioctl_timeline_dep_info dep_info;
		struct hvgr_ioctl_timeline_special_notify speical_notify;
		struct hvgr_datan_timeline_vk_submit vk_submit;
		struct hvgr_datan_timeline_cmd_buf_build cmd_buf_build;
	} timeline_msg;
};

struct hvgr_datan_timeline_entry {
	uint32_t msg_type;
	uint64_t tgid;
	union {
		struct hvgr_datan_timeline_dep_info dep_info;
		struct hvgr_datan_timeline_special_notify sepcial_notify;
		struct hvgr_datan_timeline_phychn_state phychn_state;
		struct hvgr_datan_timeline_chain_boundary svd;
		struct hvgr_datan_timeline_fence fence;
		struct hvgr_datan_timeline_vk_submit vk_submit;
		struct hvgr_datan_timeline_cmd_buf_build cmd_buf_build;
	} timeline_info;
};

struct kmd_ioctl_timeline_buf {
	uint32_t chain_buf_size;
	uint64_t chain_buf_addr;
	uint32_t start_buf_size;
	uint64_t start_buf_addr;
	uint32_t end_buf_size;
	uint64_t end_buf_addr;
};

#endif
