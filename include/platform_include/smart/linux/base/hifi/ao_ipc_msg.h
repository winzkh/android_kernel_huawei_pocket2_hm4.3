/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2020. All rights reserved.
 * Description: soc_dsp ao ipc msg head file
 * Create: 2020-9-18
 */

#ifndef _AO_IPC_MSF_H_
#define _AO_IPC_MSF_H_

#include "typedef.h"

enum ao_ipc_msg_tag {
	TAG_PS = 0x5,
	TAG_ORIENTATION = 0x8,
	TAG_MOTION = 0x2E,
	TAG_HIFI = 0x97,
	TAG_BT_OFFLOAD = 203,
	TAG_AUDIO_FUSION = 210,
	TAG_ULTRA_MISTOUCH_ACC = 211,
};

enum hifi2sensor_hub_msg {
	HIFI_SEND_TO_IOM3_CMD = 7,
	IPC_TO_SENSORHUB_CMD_SCENE_DENOISE_OPEN = 0x61,
	IPC_TO_SENSORHUB_CMD_SCENE_DENOISE_DATA_READY = 0x62,
	IPC_TO_SENSORHUB_CMD_SCENE_DENOISE_CLOSE = 0x63,
	IPC_TO_SENSORHUB_CMD_SCENE_DENOISE_CHECK_BUFFER = 0x65,

	IPC_TO_SENSORHUB_CMD_SED_OPEN = 0x81,
	IPC_TO_SENSORHUB_CMD_SED_DATA_READY = 0x82,
	IPC_TO_SENSORHUB_CMD_SED_CLOSE = 0x83,
	IPC_TO_SENSORHUB_CMD_SED_CHECK_BUFFER = 0x85,
	IPC_TO_SENSORHUB_CMD_SED_RESET_BUFFER = 0x87,

	IPC_TO_SENSORHUB_CMD_PICKUP_START = 0x88,
	IPC_TO_SENSORHUB_CMD_PICKUP_STOP = 0x89,

	/* ipc for wear gt mode */
	IPC_TO_SENSORHUB_LOCAL_PLAYER_START_RESP_CMD = 0x90,
	IPC_TO_SENSORHUB_LOCAL_PLAYER_STOP_RESP_CMD,
	IPC_TO_SENSORHUB_LOCAL_PLAYER_PLAY_DONE,
	IPC_TO_SENSORHUB_LOCAL_PLAYER_POSITION_RESP_CMD,
	IPC_TO_SENSORHUB_LOCAL_RECORD_START_RESP_CMD,
	IPC_TO_SENSORHUB_LOCAL_RECORD_STOP_RESP_CMD,
	IPC_TO_SENSORHUB_LOCAL_RECORD_NOTIFY_CMD,
	IPC_TO_SENSORHUB_LOCAL_NOTIFICATION_START_RES_CMD,
	IPC_TO_SENSORHUB_LOCAL_NOTIFICATION_UPDATE_REQ_CMD,
	IPC_TO_SENSORHUB_LOCAL_NOTIFICATION_STOP_RES_CMD,
	IPC_TO_SENSORHUB_GET_EFFECT_PARAM_RES_CMD,
};

enum sensor_hub2hifi_msg {
	AO_IPC_LIGHT_MSG_TYPE = 0,
	AO_IPC_SEND_TO_SENSERHUB_ULTRA_STATUS_TYPE,

	/* add for ultra mtp */
	AP_IPC_START_MTP,
	AP_IPC_UPDATE_MTP_CALIB_VAL,
	AP_IPC_SEND_MTP_STATUS,
	IPC_FROM_SENOSRHUB_CMD_PS_STATE_PNR = 5,
	IPC_FROM_SENSORHUB_CMD_SCENE_DENOISE_GET_ADDR = 0x60,
	IPC_FROM_SENSORHUB_CMD_SCENE_DENOISE_GET_PARAM = 0x64,
	IPC_FROM_SENSORHUB_CMD_SCENE_DENOISE_BUFFER_READY = 0x66,

	IPC_FROM_SENSORHUB_CMD_SED_GET_ADDR = 0x80,
	IPC_FROM_SENSORHUB_CMD_SED_GET_PARAM = 0x84,
	IPC_FROM_SENSORHUB_CMD_SED_BUFFER_READY = 0x86,
	/* TAG_ORIENTATION */
    IPC_FROM_SENSORHUB_ORIENTATION_CMD = 0x89,
	/* TAG motion */
	MOTION_TO_HIFI_CMD = 0x90,
	/* TAG_PS */
    IPC_FROM_SENSORHUB_PS_CMD = 0x91,
	/* ipc for wear gt mode */
	IPC_FROM_SENSORHUB_LOCAL_PLAYER_START_CMD = 0x92,
	IPC_FROM_SENSORHUB_LOCAL_PLAYER_STOP_CMD,
	IPC_FROM_SENSORHUB_LOCAL_PLAYER_UPDATE_DATA_CMD,
	IPC_FROM_SENSORHUB_LOCAL_PLAYER_GET_POSITION_CMD,
	IPC_FROM_SENSORHUB_LOCAL_RECORDER_START_CMD,
	IPC_FROM_SENSORHUB_LOCAL_RECORDER_STOP_CMD,
	IPC_FROM_SENSORHUB_LOCAL_RECORDER_DONE_CMD,
	IPC_FROM_SENSORHUB_LOCAL_NOTIFICATION_START_CMD,
	IPC_FROM_SENSORHUB_LOCAL_NOTIFICATION_STOP_CMD,
	IPC_FROM_SENSORHUB_LOCAL_NOTIFICATION_UPDATE_DATA_CMD,
	IPC_FROM_SENSORHUB_AUDIO_SET_VOL_CMD,
	IPC_FROM_SENSORHUB_AUDIO_SET_DEVICE_CMD,
	IPC_FROM_SENSORHUB_AUDIO_SET_SOURCE_CMD,
	IPC_FROM_SENSORHUB_SET_EFFECT_PARAM_CMD,
	IPC_FROM_SENSORHUB_GET_EFFECT_PARAM_CMD,
	IPC_FROM_SENSORHUB_ULTRASONIC_MISTOUCH_OPEN_CMD,
	IPC_FROM_SENSORHUB_ULTRASONIC_MISTOUCH_CLOSE_CMD,

	/* ipc for ultrasonic_proximity */
	IPC_FROM_SENSORHUB_ULTRASONIC_PROXIMITY_OPEN_CMD = 0xC0,
	IPC_FROM_SENSORHUB_ULTRASONIC_PROXIMITY_CLOSE_CMD
};

enum ultrasonic_hifi_ctrl_msg {
	/* add for ultra proximity */
	IPC_TO_SENSORHUB_ULTRA_DATA_FLG = 0,
	IPC_TO_SENSORHUB_ULTRA_OPEN_FLG,
	IPC_TO_SENSORHUB_ULTRA_CLOSE_FLG,
	IPC_TO_SENSORHUB_ULTRA_CLOSE_LIGHT,
	IPC_TO_SENSORHUB_FLG_IDX,

	/* add for ultra mtp */
	IPC_TO_SENSORHUB_MTP_DATA = 0x20,
	IPC_TO_SENSORHUB_MTP_OPEN,
	IPC_TO_SENSORHUB_MTP_CLOSE,

	IPC_TO_SENSORHUB_MTP_ANALOG_OPEN,
	IPC_TO_SENSORHUB_MTP_ANALOG_CLOSE,
	IPC_TO_SENSORHUB_MTP_START_FAIL,
	IPC_TO_SENSORHUB_MTP_UPDATE_CALIB_VAL_FAIL,
	IPC_TO_SENSORHUB_MTP_NOTHING_FLG,

	/* add for ultrasonic mistouch */
	IPC_TO_SENSORHUB_ULTRASONIC_MISTOUCH_OPEN = 0x30,
	IPC_TO_SENSORHUB_ULTRASONIC_MISTOUCH_CLOSE,
	IPC_TO_SENSORHUB_ULTRASONIC_MISTOUCH_SEND_ALGO_DATA,
	IPC_TO_SENSORHUB_ULTRASONIC_MISTOUCH_CLOSE_FUSION
};

/* msg header */
struct ao_ipc_msg_header {
	uint8_t tag;
	uint8_t cmd;
	uint8_t resp : 1;
	uint8_t rsv : 3;
	uint8_t core : 4;
	uint8_t partial_order;
	uint16_t tranid;
	uint16_t length; /* size of ao ipc para */
};

/* ultrasonic msg body */
struct ps_sound_para_t {
	uint32_t sh_ctrl;
	uint32_t hifi_ctrl;
	uint32_t sound_data_0_3;
	uint32_t sound_data_4_7;
	uint32_t sound_data_8_11;
	uint32_t sound_data_12_15;
};

/* ultrasonic msg */
struct pkt_ps_sound_req_t {
	struct ao_ipc_msg_header hd;
	struct ps_sound_para_t para;
};

/* scene_denoise msg body */
struct audio_scene_denoise_ao_ipc_param {
	uint32_t batch_num;
	uint32_t size;
};

/* scene_denoise msg */
struct audio_scene_denoise_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	struct audio_scene_denoise_ao_ipc_param para;
};

/* sound event detect msg body */
struct sound_event_detect_ao_ipc_param {
	uint32_t batch_num;
	uint32_t size;
};

/* sound event detect msg */
struct sound_event_detect_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	struct sound_event_detect_ao_ipc_param para;
};

/* ---local player--- */
struct update_share_buf {
    uint32_t buffer_addr;
    uint32_t buffer_size;
    uint8_t last_block;
    uint8_t reserved[3];
};

enum {
    IPC_AUDIO_CODECTYPE_SBC,
    IPC_AUDIO_CODECTYPE_AAC,
    IPC_AUDIO_CODECTYPE_MP3,
    IPC_AUDIO_CODECTYPE_MSBC,
    IPC_AUDIO_CODECTYPE_CVSD,
    IPC_AUDIO_CODECTYPE_PCM,
    IPC_AUDIO_CODECTYPE_WAV,
    IPC_AUDIO_CODECTYPE_WAV_FLOAT,
    IPC_AUDIO_CODECTYPE_ALAC,
    IPC_AUDIO_CODECTYPE_FLAC,
    IPC_AUDIO_CODECTYPE_OPUS,
    IPC_AUDIO_CODECTYPE_SILK,
    IPC_AUDIO_CODECTYPE_BUTT,
};

enum {
    RESULT_SUCCESS = 0,
    RESULT_FAIL,
    RESULT_BUTT,
};

enum {
    IPC_STOP_NOW,
    IPC_STOP_DELAY,
    IPC_STOP_BUTT,
};

typedef struct {
    uint32_t 						format;
    uint16_t 						bitdepth;
    uint16_t 						channel_num;
	uint16_t 						volume;
	uint16_t 						reverse;
    uint32_t 						sample_rate_in;
    uint32_t 						sample_rate_out;
    uint32_t 						total_size;
    uint32_t 						start_pos; /* Actual audio stream played time */
    uint32_t 						actual_time; /* Actual audio stream header time */
    struct update_share_buf 		update_buffer;
    uint32_t 						extra_size;  /* hiby Decoder private data size */
    uint8_t 						extra_data[0]; /* hiby Decoder private data */
} mcu_hifi_local_player_start_t;

typedef struct {
    uint16_t delay;
	uint16_t reserve;
} mcu_hifi_local_player_stop_t;

typedef struct {
    struct update_share_buf update_buf;
} mcu_hifi_local_player_update_buf_t;

typedef struct {
    uint32_t result;
    uint32_t played_size;
} hifi_mcu_local_player_stop_response_t;

enum {
    LOCAL_PLAYER_DONE_NORMAL = 0,
    LOCAL_PLAYER_DONE_COMPLETE,
    LOCAL_PLAYER_DONE_ABNORMAL,
    LOCAL_PLAYER_USER_STOP_DELAY,
    LOCAL_PLAYER_USER_STOP_NOW,
    LOCAL_PLAYER_DONE_BUTT
};

typedef struct {
    uint32_t play_done;
} hifi_mcu_local_player_done_indication_t;

typedef struct {
    uint32_t played_size;
} hifi_mcu_local_player_progess_response_t;

/* ---local record--- */
typedef struct {
    uint16_t channel_num;
	uint16_t reserve;
    uint32_t bitdepth;
    uint32_t sample_rate;
    uint32_t codec_type;
} mcu_hifi_record_start_t;

typedef struct {
	uint16_t        record_done;
	uint16_t        reserve;
} mcu_hifi_record_data_done_t;

typedef struct {
    uint32_t result;
} hifi_mcu_comm_response_t;

typedef struct {
	uint32_t record_done;
	uint32_t len;
} hifi_mcu_record_notify_t;

/* ---notification--- */
typedef struct {
    uint32_t 						codec_type;
    uint16_t 						bitdepth;
    uint16_t 						channel_num;
    uint16_t 						volume;
	uint16_t 						reserve;
    uint32_t 						sample_rate;
    uint32_t 						total_size;
} mcu_hifi_notification_start_t;

typedef struct {
    uint16_t len; // length of data
    uint16_t is_last; // 1 if is last frame, else is not last frame
} mcu_hifi_notification_send_data_t;

enum {
    NOTIFICATION_PLAY_COMPLETE = 0,
    NOTIFICATION_PLAY_ABNORMAL,
    NOTIFICATION_USER_STOP,
    NOTIFICATION_BUTT
};

typedef struct {
    uint32_t result;
} hifi_mcu_notification_stop_t;

typedef struct {
    uint32_t len; // length of data
} hifi_mcu_notification_req_data_t;

/* ---dynamic changes--- */
typedef struct {
    uint16_t vol_type;
	uint16_t reserve;
    uint32_t volume; /* 音量值 */
} mcu_hifi_set_volume_t;

enum {
    DEVICE_PA = 0x2,
    DEVICE_BT = 0x80,
};

typedef struct {
    uint32_t value;
} mcu_hifi_set_device_source_t;

enum {
    SOURCE_MIC = 1,
    SOURCE_BT = 40000,
};

enum {
    USE_IPC,
    USE_SHAREMEM,
};  /* trans type */

typedef struct {
    uint32_t trans_type;
    uint16_t effect_id;
    uint16_t len;
    uint8_t param[0];
} mcu_hifi_effect_param_t;

typedef struct {
    uint16_t effect_id;
    uint16_t len;
    uint8_t param[0];
} hifi_mcu_effect_param_t;

struct local_player_start_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_comm_response_t para;
};

struct local_player_stop_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_local_player_stop_response_t para;
};

struct local_player_done_indication_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_local_player_done_indication_t para;
};

struct local_player_progess_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_local_player_progess_response_t para;
};
struct record_start_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_comm_response_t para;
};

struct record_stop_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_comm_response_t para;
};

struct record_notifty_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_record_notify_t para;
};

struct notification_stop_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_notification_stop_t para;
};

struct notification_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_comm_response_t para;
};

struct notification_req_data_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_notification_req_data_t para;
};

struct get_param_response_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	hifi_mcu_effect_param_t para;
};

struct a2dp_offload_data_param {
	uint16_t count;
	uint16_t size;
};

struct a2dp_offload_data_ao_ipc_pkt {
	struct ao_ipc_msg_header hd;
	struct a2dp_offload_data_param para;
};
#endif
