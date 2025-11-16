
#include "nfc_watch_commu.h"
#include "stdbool.h"
#include <linux/printk.h>
#include <linux/delay.h>
#include "linux/slab.h"
#include "../TMS_THN31_64/watch_thn31.h"
#ifdef CONFIG_EXT_INPUTHUB
#include "ext_sensorhub_api.h"
#endif

#define RECV_DATA_MAX_LEN 512

unsigned char receive_data[RECV_DATA_MAX_LEN] = {0};
uint16_t receive_data_len = 0;

static struct sid_cid g_nfc_read_mcu_cid[1] = {
    { NFC_WATCH_COMMUX_SVR, NFC_WATCH_DATA_CMD },
};

static struct subscribe_cmds g_nfc_read_mcu_cmds = {
    g_nfc_read_mcu_cid, NFC_SID_CID_COUNT
};

unsigned char* get_receive_data(void)
{
    return receive_data;
}

uint16_t get_receive_data_len(void)
{
    return receive_data_len;
}

int nfc_commu_send_msg(const char *buf, int len, uint16_t msg)
{
    int ret = NFC_COMMON_NOK;
    nfc_commu_msg *reqmsg = (nfc_commu_msg *)kzalloc(sizeof(nfc_commu_msg) + len, GFP_KERNEL);
    if (reqmsg == NULL) {
        pr_info("%s: reqmsg alloc fail\n", __func__);
        return ret;
    }
    (void*)memset_s(reqmsg, sizeof(nfc_commu_msg) + len, 0x00, sizeof(nfc_commu_msg) + len);

    reqmsg->msgtype = msg;
    reqmsg->buff_len = len;
    if (len > 0 && buf != NULL) {
        if(memcpy_s(reqmsg->buff, len ,buf, len) != EOK) {
            pr_err("%s:reqmsg buff memcpy_s err\n", __func__);
            goto err;
        }
    }

    struct command command_info = {0};
    command_info.service_id = NFC_WATCH_COMMUX_SVR;
    command_info.command_id = NFC_WATCH_DATA_CMD;
    command_info.send_buffer = (unsigned char *)reqmsg;
    command_info.send_buffer_len = sizeof(nfc_commu_msg) + reqmsg->buff_len;

    pr_info("%s command_info:msgtype->%d, buffer_len->%d\n", __func__, reqmsg->msgtype, reqmsg->buff_len);
    ret = send_command(NFC_CHANNEL, &command_info, false, NULL);
    if (ret < 0) {
        pr_err("%s:commux send %d err ret = %d\n", __func__, msg, ret);
    }
err:
    kfree(reqmsg);
    return ret;
}

static int watch_nfc_recv_mcu_cb(unsigned char service_id, unsigned char command_id, unsigned char *data, int data_len)
{
    if ((service_id != NFC_WATCH_COMMUX_SVR) || (command_id != NFC_WATCH_DATA_CMD)) {
        pr_info("%s: err, service_id:%d, command_id:%d!\n", __func__, service_id, command_id);
        return NFC_COMMON_NOK;
    }

    if ((data == NULL) || (data_len < sizeof(nfc_commu_msg))) {
        pr_err("%s:data is NULL or data_len is illegal!\n", __func__);
        return NFC_COMMON_NOK;
    }
    nfc_commu_msg *msgdata = (nfc_commu_msg *)data;
    if (msgdata->msgtype == NFC_COMMUX_READ) {
        receive_data_len = msgdata->buff_len;
        int cpy_len = RECV_DATA_MAX_LEN < receive_data_len ? RECV_DATA_MAX_LEN : receive_data_len;
        if (memcpy_s(receive_data, RECV_DATA_MAX_LEN, msgdata->buff, cpy_len) != EOK) {
            pr_err("%s:msgdata buff cpy fail!\n", __func__);
            return NFC_COMMON_NOK;
        }
        pr_info("%s:up nfc_read_data_sem\n", __func__);
        up(get_nfc_read_data_sem());
    } else {
        pr_err("%s:unknown msgtype id %d!\n", __func__, msgdata->msgtype);
        return NFC_COMMON_NOK;
    }

    return NFC_COMMON_OK;
}

void register_watch_mcu_nfc_callback(void)
{
    pr_info("%s: enter",__func__);
    register_data_callback(NFC_CHANNEL, &g_nfc_read_mcu_cmds, watch_nfc_recv_mcu_cb);
}