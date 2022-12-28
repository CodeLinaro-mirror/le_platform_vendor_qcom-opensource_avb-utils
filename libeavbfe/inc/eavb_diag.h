/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __EAVB_DIAG_H__
#define __EAVB_DIAG_H__

#define MAX_FILE_PATH_LENGTH           ( 128  )
#define DEFAULT_DIAG_FILE_SIZE         (20 * 1024 * 1024)     //20M
#define DIAG_FILE_SIZE_50M             (50 * 1024 * 1024)     //50M
#define MAX_DIAG_FILE_SIZE             (100 * 1024 * 1024)    //100M
#define EAVB_RX_CHECK_INTERVAL         (60)                   //60 seconds
#define DEFAULT_RAW_DATA_PATH          "/run/tuner-service/gstreamer-1.0/"
#define DEFAULT_RAW_DATA_SECOND_PATH   "/run/tuner-tv-service/gstreamer-1.0/"
#define EAVB_DIAG_SIZE_FILE            "eavb"
#define EAVB_RX_KPI_MEASUREMENT        "eavb_rx_kpi"

#define EAVB_RX_PKT_INCOMING           (0x00000001)
#define EAVB_DIAG_NEW_DUMP             (0x00000002)

#define EAVB_SET_PKT_STATE(_qavb_diag, rx_diag_state)        (_qavb_diag->eavb_rx_diag |= rx_diag_state)
#define EAVB_CLEAR_PKT_STATE(_qavb_diag, rx_diag_state)      (_qavb_diag->eavb_rx_diag &= ~(rx_diag_state))

#define EAVB_RX_DIAG_CHECK(_qavb_diag, rx_diag_state, new_state, msg, ...)                    \
do                                                                                                \
{                                                                                                 \
    int old_state;                                                                                \
    if(_qavb_diag->eavb_rx_diag & (rx_diag_state)){                                           \
        old_state = 1;                                                                            \
    }else{                                                                                        \
        old_state = 0;                                                                            \
    }                                                                                             \
    if(new_state != old_state){                                                                   \
        if(new_state){                                                                            \
            EAVB_SET_PKT_STATE(_qavb_diag, rx_diag_state);                                         \
        }else{                                                                                    \
            EAVB_CLEAR_PKT_STATE(_qavb_diag, rx_diag_state);                                       \
        }                                                                                         \
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_NOTICE, msg, ##__VA_ARGS__);                               \
    }                                                                                             \
}while(0)

typedef struct _eavb_dump_cfg_t {
    u_int8_t cfgFileName[MAX_FILE_PATH_LENGTH];
    u_int32_t dumpSize;
    u_int8_t targetPath[MAX_FILE_PATH_LENGTH];
    u_int32_t enable;
}eavb_dump_cfg;


int eavb_diag_size_get(struct eavb_lsmgr *qavb_lsmgr);
int eavb_rx_kpi_cfg_read(void);
u_int8_t* eavb_file_name_get(u_int8_t* path);
void eavb_stream_write(struct eavb_lsmgr *qavb_lsmgr, u_int8_t *data, u_int32_t len);
void eavb_diag_read_config(struct eavb_lsmgr* qavb_lsmgr, char* cfgfilepath);
int eavb_diag_dump_attach(struct eavb_lsmgr* qavb_lsmgr);
void eavb_diag_dump_detach(struct eavb_lsmgr* qavb_lsmgr);
#endif


