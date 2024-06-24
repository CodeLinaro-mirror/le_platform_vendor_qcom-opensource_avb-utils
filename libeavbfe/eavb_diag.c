/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include "eavb_internal.h"
#include "eavb_diag.h"

#ifdef USE_GLIB
#include <glib.h>
#define strlcpy g_strlcpy
#define strlcat g_strlcat
#endif

int gEavbDiagRxKpiEnable = 0;

static eavb_dump_cfg gEavbDumpCfg[] = {
    {"listener_CSB_Stereo.ini", DEFAULT_DIAG_FILE_SIZE, DEFAULT_RAW_DATA_PATH, 1},
    {"listener_Secondary_Radio.ini", DEFAULT_DIAG_FILE_SIZE, DEFAULT_RAW_DATA_PATH, 1},
    {"listenerPCM-vlan120.ini", DEFAULT_DIAG_FILE_SIZE, DEFAULT_RAW_DATA_PATH, 1},
    {"listenerMPEG2TS.ini", DIAG_FILE_SIZE_50M, DEFAULT_RAW_DATA_SECOND_PATH, 1},
    {"listenerMPEG2TSDMBV.ini", DIAG_FILE_SIZE_50M, DEFAULT_RAW_DATA_SECOND_PATH, 1},
    {"listenerPCM.ini", DEFAULT_DIAG_FILE_SIZE, DEFAULT_RAW_DATA_PATH, 1},
};




int eavb_diag_size_get(struct eavb_lsmgr *qavb_lsmgr)
{
    FILE* fp = NULL;
    u_int32_t size_mb = 0;
    int ret = 0;
    u_int8_t targetFilePath[MAX_FILE_PATH_LENGTH] = { 0 };

    strlcpy(targetFilePath, DEFAULT_RAW_DATA_PATH, sizeof(targetFilePath) - 1);
    strlcat(targetFilePath, EAVB_DIAG_SIZE_FILE, sizeof(targetFilePath));
    targetFilePath[sizeof(targetFilePath) - 1] = '\0';

    fp = fopen(targetFilePath, "r");
    if (!fp) {
        /*try the second path*/
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "open path got failure: %s, try the second path.", targetFilePath);
        memset(targetFilePath, 0, sizeof(targetFilePath));
        strlcpy(targetFilePath, DEFAULT_RAW_DATA_SECOND_PATH, sizeof(targetFilePath) - 1);
        strlcat(targetFilePath, EAVB_DIAG_SIZE_FILE, sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';
        fp = fopen(targetFilePath, "r");
        if (!fp) {
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the second path %s", targetFilePath);
            ret = -1;
            goto exit;
        }
    }

    fscanf(fp, "%d", &size_mb);
    fclose(fp);

    if (!size_mb) {
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag disabled, size is %d in path %s", size_mb, targetFilePath);
        ret = 0;
        goto exit;
    }
    do {
        if (size_mb * 1024 * 1024 < DEFAULT_DIAG_FILE_SIZE) {
            qavb_lsmgr->eavb_dump_size = DEFAULT_DIAG_FILE_SIZE;
            qavb_lsmgr->eavb_dump_enable = 1;
            break;
        }
        if (size_mb * 1024 * 1024 > MAX_DIAG_FILE_SIZE) {
            qavb_lsmgr->eavb_dump_size = MAX_DIAG_FILE_SIZE;
            qavb_lsmgr->eavb_dump_enable = 1;
            break;
        }
        qavb_lsmgr->eavb_dump_enable = 1;
        qavb_lsmgr->eavb_dump_size = size_mb * 1024 * 1024;
    } while (0);
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "input size %d, final size %d", size_mb, qavb_lsmgr->eavb_dump_size);
    return ret;
exit:
    qavb_lsmgr->eavb_dump_enable = 0;
    qavb_lsmgr->eavb_dump_size = 0;
    return ret;
}




u_int8_t* eavb_file_name_get(u_int8_t* path)
{
    if (path == NULL)
        return NULL;

    u_int8_t* pFileName = path;
    for (u_int8_t* pCur = path; *pCur != '\0'; pCur++)
    {
        if (*pCur == '/' || *pCur == '\\')
            pFileName = pCur + 1;
    }

    return pFileName;
}




void eavb_stream_write(struct eavb_lsmgr *qavb_lsmgr, u_int8_t *data, u_int32_t len)
{
    u_int8_t tmp[8] = { 0 };
    u_int32_t size = 0;
    FILE* fp = qavb_lsmgr->file_info.fp;
    u_int32_t cur_data_written = qavb_lsmgr->file_info.cur_data_written;

    if ((len > sizeof(tmp)) ? (size = sizeof(tmp)) : (size = len));
    memcpy(tmp, data, size);

    if (cur_data_written + len > qavb_lsmgr->eavb_dump_size) {
        cur_data_written = 0;
        fseek(fp, 0, SEEK_SET);
        EAVB_RX_DIAG_CHECK(qavb_lsmgr, EAVB_DIAG_NEW_DUMP, 0, "hdr 0x%08x: end of dump", qavb_lsmgr->hdr.streamCtx);
        EAVB_RX_DIAG_CHECK(qavb_lsmgr, EAVB_DIAG_NEW_DUMP, 1, "hdr 0x%08x: new dump %02X %02X %02X %02X %02X %02X %02X %02X", \
            qavb_lsmgr->hdr.streamCtx, tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[5], tmp[6], tmp[7]);
        qavb_lsmgr->eavb_new_dump = 1;
    }
    else {
        EAVB_RX_DIAG_CHECK(qavb_lsmgr, EAVB_DIAG_NEW_DUMP, 1, "hdr 0x%08x: new dump %02X %02X %02X %02X %02X %02X %02X %02X", \
            qavb_lsmgr->hdr.streamCtx, tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[5], tmp[6], tmp[7]);
    }

    fwrite(data, 1, len, fp);
    if (qavb_lsmgr->eavb_new_dump) {
        fflush(fp);
        qavb_lsmgr->eavb_new_dump = 0;
    }
    cur_data_written += len;
    fflush(fp);// test
    qavb_lsmgr->file_info.cur_data_written = cur_data_written;
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_DEBUG, "write stream, data %p, len %d, total, %d", \
        data, len, qavb_lsmgr->file_info.cur_data_written);
}




void eavb_diag_read_config(struct eavb_lsmgr* qavb_lsmgr, char* cfgfilepath)
{
    u_int8_t *filename = NULL;
    int i, found = 0;
    u_int8_t targetFilePath[MAX_FILE_PATH_LENGTH]={0};
    eavb_dump_cfg *pEavbDumpCfg = &gEavbDumpCfg[0];
    int nCfgCnt = sizeof(gEavbDumpCfg) / sizeof(gEavbDumpCfg[0]);

    EavbEntry
        if (!qavb_lsmgr)
            return;

    if (eavb_diag_size_get(qavb_lsmgr)) {
        /*read cfg for dump size*/
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "start read eavb dump cfg");
        filename = eavb_file_name_get(cfgfilepath);
        if (!filename) {
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "error: invalide filename");
            qavb_lsmgr->eavb_dump_size = 0;
            qavb_lsmgr->eavb_dump_enable = 0;
            goto exit;
        }
        found = 0;
        for (i = 0; i < nCfgCnt; i++) {
            if (!strcmp(pEavbDumpCfg[i].cfgFileName, filename)) {
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb dump file size %d, target path %s, enable %d",
                    pEavbDumpCfg[i].dumpSize, pEavbDumpCfg[i].targetPath, pEavbDumpCfg[i].enable);
                found = 1;
                qavb_lsmgr->eavb_dump_size = pEavbDumpCfg[i].dumpSize;
                qavb_lsmgr->eavb_dump_enable = pEavbDumpCfg[i].enable;
                break;
            }
        }
        if (!found) {
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "error: no cfg for %s", filename);
            qavb_lsmgr->eavb_dump_size = 0;
            qavb_lsmgr->eavb_dump_enable = 0;
            goto exit;
        }
        strlcpy(targetFilePath, pEavbDumpCfg[i].targetPath, sizeof(targetFilePath) - 1);
        strlcat(targetFilePath, filename, sizeof(targetFilePath));
        strlcat(targetFilePath, ".raw", sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';
        qavb_lsmgr->file_info.fp = fopen(targetFilePath, "wb");
        if (!qavb_lsmgr->file_info.fp) {
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the path %s", targetFilePath);
            qavb_lsmgr->eavb_dump_size = 0;
            qavb_lsmgr->eavb_dump_enable = 0;
            goto exit;
        }
    }
    else {
        /*use eavb file size*/
        if (!qavb_lsmgr->eavb_dump_size) {
            qavb_lsmgr->eavb_dump_enable = 0;
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "disable eavb dump");
            goto exit;
        }
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "use customer eavb dump file size %d", qavb_lsmgr->eavb_dump_size);
        filename = eavb_file_name_get(cfgfilepath);
        strlcpy(targetFilePath, DEFAULT_RAW_DATA_PATH, sizeof(targetFilePath) - 1);
        strlcat(targetFilePath, filename, sizeof(targetFilePath));
        strlcat(targetFilePath, ".raw", sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';

        qavb_lsmgr->file_info.fp = fopen(targetFilePath, "wb");
        if (!qavb_lsmgr->file_info.fp) {
            /*try the second path*/
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the default path %s, try the second path.", targetFilePath);
            memset(targetFilePath, 0, sizeof(targetFilePath));
            strlcpy(targetFilePath, DEFAULT_RAW_DATA_SECOND_PATH, sizeof(targetFilePath) - 1);
            strlcat(targetFilePath, filename, sizeof(targetFilePath));
            strlcat(targetFilePath, ".raw", sizeof(targetFilePath));
            targetFilePath[sizeof(targetFilePath) - 1] = '\0';
            qavb_lsmgr->file_info.fp = fopen(targetFilePath, "wb");
            if (!qavb_lsmgr->file_info.fp) {
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the second path %s", targetFilePath);
                qavb_lsmgr->eavb_dump_size = 0;
                qavb_lsmgr->eavb_dump_enable = 0;
                goto exit;
            }
        }
    }
exit:
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb dump size %d, enalbe %d, path %s", qavb_lsmgr->eavb_dump_size, qavb_lsmgr->eavb_dump_enable, targetFilePath);
    EavbExit
    return;
}




int eavb_rx_kpi_cfg_read(void)
{
    FILE* fp = NULL;
    u_int32_t rx_kpi_enable = 0;
    u_int8_t targetFilePath[MAX_FILE_PATH_LENGTH] = { 0 };

    strlcpy(targetFilePath, DEFAULT_RAW_DATA_PATH, sizeof(targetFilePath) - 1);
    strlcat(targetFilePath, EAVB_RX_KPI_MEASUREMENT, sizeof(targetFilePath));
    targetFilePath[sizeof(targetFilePath) - 1] = '\0';

    fp = fopen(targetFilePath, "r");
    if (!fp) {
        /*try the second path*/
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "open path got failure: %s, try the second path.", targetFilePath);
        memset(targetFilePath, 0, sizeof(targetFilePath));
        strlcpy(targetFilePath, DEFAULT_RAW_DATA_SECOND_PATH, sizeof(targetFilePath) - 1);
        strlcat(targetFilePath, EAVB_RX_KPI_MEASUREMENT, sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';
        fp = fopen(targetFilePath, "r");
        if (!fp) {
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the second path %s", targetFilePath);
            return 0;
        }
    }
    fscanf(fp, "%d", &rx_kpi_enable);
    fclose(fp);
    if (rx_kpi_enable != 1) {
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag rx kpi measurement disabled in path %s, rx_kpi_enable %d", EAVB_RX_KPI_MEASUREMENT, rx_kpi_enable);
        return 0;
    }

    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag rx kpi measurement enabled!");
    return 1;
}




void eavb_rx_stat(struct eavb_lsmgr *qavb_lsmgr)
{
    u_int64_t cur_len = 0;
    u_int32_t cur_rx_process_cnt = 0;
    u_int64_t drain_cur_len = 0;
    u_int64_t eavb_rx_total_len = qavb_lsmgr->eavb_rx_total_len;
    u_int64_t eavb_rx_last_len = qavb_lsmgr->eavb_rx_last_len;
    u_int32_t eavb_null_data_cnt = qavb_lsmgr->eavb_null_data_cnt;
    u_int64_t eavb_rx_drain_total_len = qavb_lsmgr->eavb_rx_drain_total_len;
    u_int64_t eavb_rx_drain_last_len = qavb_lsmgr->eavb_rx_drain_last_len;
    u_int32_t eavb_rx_drain_receive_timeout = qavb_lsmgr->eavb_rx_drain_receive_timeout;
    u_int32_t eavb_rx_drain_cnt = qavb_lsmgr->eavb_rx_drain_cnt;
    u_int64_t eavb_rx_stale_total_len = qavb_lsmgr->eavb_rx_stale_total_len;
    u_int64_t eavb_rx_total_process_cnt = qavb_lsmgr->eavb_rx_total_process_cnt;
    u_int64_t eavb_rx_last_process_cnt = qavb_lsmgr->eavb_rx_last_process_cnt;
    u_int32_t eavb_rx_force_cnt = qavb_lsmgr->eavb_rx_force_cnt;
    u_int64_t eavb_rx_drain_buffering_total_len = 0;
    u_int32_t buf_ele_count = qavb_lsmgr->buf_ele_count;
    int flag = 0;

    if (qavb_lsmgr->mapping_type == PCM){
        eavb_rx_drain_buffering_total_len = eavb_rx_total_len - eavb_rx_drain_total_len - eavb_rx_stale_total_len;
    }

    do {
        qavb_lsmgr->eavb_rx_check_cnt++;
        cur_rx_process_cnt = eavb_rx_total_process_cnt - eavb_rx_last_process_cnt;
        qavb_lsmgr->eavb_rx_last_process_cnt = eavb_rx_total_process_cnt;
        (cur_rx_process_cnt == 0)?(qavb_lsmgr->is_force_rx_read = true):(qavb_lsmgr->is_force_rx_read = false);
        if (eavb_rx_total_len > eavb_rx_last_len) {
            cur_len = eavb_rx_total_len - eavb_rx_last_len;
            qavb_lsmgr->eavb_rx_last_len = eavb_rx_total_len;

            drain_cur_len = eavb_rx_drain_total_len - eavb_rx_drain_last_len;
            qavb_lsmgr->eavb_rx_drain_last_len = eavb_rx_drain_total_len;

            if ((qavb_lsmgr->mapping_type == PCM) && (!drain_cur_len)) {
                qavb_lsmgr->eavb_rx_drain_cnt_timeout++;
                if (qavb_lsmgr->eavb_rx_drain_cnt_timeout % EAVB_RX_DRAIN_TIMEOUT == 0) {
                    qavb_lsmgr->eavb_rx_drain_cnt_timeout = 0;
                    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_NOTICE, "eavb rx drain timeout, pause rx thread!");
                    eavb_receive_pause_internal(qavb_lsmgr);
                    eavb_receive_unpause_internal(qavb_lsmgr);
                    return;
                }
            }

            EAVB_RX_DIAG_CHECK(qavb_lsmgr, EAVB_RX_PKT_INCOMING, 1, "[%d]hdr 0x%08x, rx %lu Bps, rx drain %lu Bps, recv %lu, buffering %lu, null data %d times, rx drain: cnt %d, timeout %d, process %d, force %d, buf_ele_count %d", \
                __LINE__, qavb_lsmgr->hdr, cur_len, drain_cur_len, eavb_rx_total_len, eavb_rx_drain_buffering_total_len, eavb_null_data_cnt, eavb_rx_drain_cnt, eavb_rx_drain_receive_timeout, cur_rx_process_cnt, eavb_rx_force_cnt, buf_ele_count);
            if (gEavbDiagRxKpiEnable) {
                flag = 1;
                break;
            }
        }
        else {
            EAVB_RX_DIAG_CHECK(qavb_lsmgr, EAVB_RX_PKT_INCOMING, 0, "[%d]hdr 0x%08x, rx %lu Bps, rx drain %lu Bps, recv %lu, buffering %lu, null data %d times, rx drain: cnt %d, timeout %d, process %d, force %d, buf_ele_count %d", \
                __LINE__, qavb_lsmgr->hdr, cur_len, drain_cur_len, eavb_rx_total_len, eavb_rx_drain_buffering_total_len, eavb_null_data_cnt, eavb_rx_drain_cnt, eavb_rx_drain_receive_timeout, cur_rx_process_cnt, eavb_rx_force_cnt, buf_ele_count);
            flag = 1;
            break;
        }
        if (qavb_lsmgr->eavb_rx_check_cnt % EAVB_RX_CHECK_INTERVAL == 0) {
            qavb_lsmgr->eavb_rx_check_cnt = 0;
            flag = 1;
            break;
        }
    } while (0);
    if (flag)
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_NOTICE, "[%d]hdr 0x%08x, rx %lu Bps, rx drain %lu Bps, recv %lu, buffering %lu, null data %d times, rx drain: cnt %d, timeout %d, process %d, force %d, buf_ele_count %d", \
            __LINE__, qavb_lsmgr->hdr, cur_len, drain_cur_len, eavb_rx_total_len, eavb_rx_drain_buffering_total_len, eavb_null_data_cnt, eavb_rx_drain_cnt, eavb_rx_drain_receive_timeout, cur_rx_process_cnt, eavb_rx_force_cnt, buf_ele_count);
}

/**
 * @brief
 *
 * eavb_monitor_thread
 *
 * eavb monitor thread
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *
 * @return
 *
 *
 */
void *eavb_monitor_thread(void *context)
{
    struct eavb_lsmgr *qavb_lsmgr = (struct eavb_lsmgr*)context;
    int i, ret = 0;
    struct epoll_event *events;
    eavb_signal *sig = &qavb_lsmgr->monitor_thread.close_sig;
    int epfd = qavb_lsmgr->monitor_thread.epfd;
    int tfd = qavb_lsmgr->monitor_thread.tfd;
    int nfds = -1;
    u_int64_t evt;

    EavbEntry
    events = malloc(sizeof(struct epoll_event) * MAX_EVENTS_SIZE);
    if (!events) {
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "alloc event failure.");
        return NULL;
    }

    for (;;) {
        nfds = epoll_wait(epfd, events, MAX_EVENTS_SIZE, 1000);
        for (i = 0; i < nfds; i++) {
            if (events[i].events & EPOLLIN) {
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_DEBUG, "got event from fd %d", events[i].data.fd);
                ret = read(events[i].data.fd, &evt, sizeof(evt));
                if (ret < 0) {
                    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to read fd %d", events[i].data.fd);
                    continue;
                }
                if (evt == EAVB_EVT_THREAD_CLOSE) {
                    close(events[i].data.fd);
                    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "close eavb monitor thread");
                    goto exit;
                }
                if (events[i].data.fd == tfd) {
                    eavb_rx_stat(qavb_lsmgr);
                }
            }
            else {
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "unexpected event: fd %d, events 0x%08x", events[i].data.fd, events[i].events);
            }
        }
    }
exit:
    free(events);
    EAVB_SIGNAL_SET(sig);
    EavbExit
    pthread_exit(NULL);
    return NULL;
}


/**
 * @brief
 *
 * eavb_rx_stat_monitor_attach
 *
 * create eavb rx stat monitor thread
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *
 * @return
 *
 *
 */
void eavb_rx_stat_monitor_attach(struct eavb_lsmgr* qavb_lsmgr)
{
    int ret = 0;
    int epfd = -1;
    struct itimerspec its = {0};
    eavb_signal *sig = &qavb_lsmgr->monitor_thread.close_sig;
    EavbEntry

    if(!qavb_lsmgr)
        return;
    gEavbDiagRxKpiEnable = eavb_rx_kpi_cfg_read();

    epfd = epoll_create1(EPOLL_CLOEXEC);
    if(epfd == -1){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "epoll_create1 tfd got failure");
        return;
    }
    qavb_lsmgr->monitor_thread.epfd = epfd;
    qavb_lsmgr->monitor_thread.tfd = eavb_timer_create(epfd, 1000000);
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb rx state entry: epfd %d, tfd %d, gEavbDiagRxKpiEnable %d", epfd, qavb_lsmgr->monitor_thread.tfd, gEavbDiagRxKpiEnable);
    signal_init(sig);
    ret = pthread_create(&qavb_lsmgr->monitor_thread.thread_id, NULL, eavb_monitor_thread, (void *)qavb_lsmgr);
    if(ret != 0){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create eavb monitor thread failure, ret %d", ret);
        goto error;
    }
    EavbExit
    return;
error:
    signal_deinit(sig);
    close(qavb_lsmgr->monitor_thread.tfd);
    close(epfd);
    return;
}

/**
 * @brief
 *
 * eavb_rx_stat_monitor_detach
 *
 * destroy eavb rx stat monitor thread
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *
 * @return
 *
 *
 */
void eavb_rx_stat_monitor_detach(struct eavb_lsmgr* qavb_lsmgr)
{
    int ret = 0;
    pthread_t thread_id;
    struct timespec waittime;
    eavb_signal *sig = &qavb_lsmgr->monitor_thread.close_sig;
    EavbEntry

    if(!qavb_lsmgr)
        return;
    clock_gettime(CLOCK_MONOTONIC, &waittime);
    timespec_add_us(&waittime, 8000);
    eavb_event_send(qavb_lsmgr->monitor_thread.epfd, EAVB_EVT_THREAD_CLOSE);
    EAVB_LOCK(&sig->eavb_signal_lock);
    ret = pthread_cond_timedwait(&sig->eavb_signal_cond, &sig->eavb_signal_lock, &waittime);
    if (ret == ETIMEDOUT) {
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_WARNING, "monitor thread close timeout");
        msleep(8);
    }else{
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_NOTICE, "monitor thread close");
    }
    EAVB_UNLOCK(&sig->eavb_signal_lock);
    thread_id = qavb_lsmgr->monitor_thread.thread_id;
    if(thread_id != -1){
        ret = pthread_join(thread_id, NULL);
        if(ret){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "monitor thread pthread_join fail, ret %d", ret);
        }
    }
    signal_deinit(sig);
    EavbExit
    return;
}


/**
 * @brief
 *
 * eavb_rx_diag_dump_handle
 *
 * This Function enqueue rx packets
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *             recv: Pointer to rx packets
 *             len:  Pointer to recv length
 *
 * @return
 *
 *
 */
void eavb_rx_diag_dump_handle(struct eavb_lsmgr* qavb_lsmgr, u_int64_t *recv, u_int32_t len)
{
    u_int64_t *raw_data = NULL;
    eavb_rx_entry* pentry = NULL;

    if(!qavb_lsmgr)
        return;

    if (!recv)
        return;

    if(len){
        qavb_lsmgr->eavb_rx_total_len += len;
    }else{
        qavb_lsmgr->eavb_null_data_cnt++;
        return;
    }

    if(!qavb_lsmgr->eavb_dump_enable)
        return;

    if(qavb_lsmgr->eavb_rx_diag_state != EAVB_STATUS_RUN){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "packets dropped for eavb rx diag state %d", qavb_lsmgr->eavb_rx_diag_state);
        return;
    }

    do{
        raw_data = (u_int64_t *)malloc(len);
        if(!raw_data){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "alloc memory failure, len %d", len);
            return;
        }
        memset(raw_data, 0, len);
        memcpy((u_int8_t *)raw_data, (u_int8_t *)recv, len);

        pentry = eavb_rx_entry_alloc(qavb_lsmgr);
        if(!pentry){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "alloc rx entry failure\n");
            free(raw_data);
            raw_data = NULL;
            break;
        }
        pentry->elem.data = raw_data;
        pentry->elem.datalen = len;
        pentry->elem.ptp_timestamp_ns = 0;

        EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
        TAILQ_INSERT_TAIL(&qavb_lsmgr->eavb_rx_list, pentry, rx_elem);
        qavb_lsmgr->eavb_rx_pkts++;
        EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);
        eavb_event_send(qavb_lsmgr->diag_thread.epfd, EAVB_EVT_RX);
    }while(0);

    return;
}

/**
 * @brief
 *
 * eavb_rx_dump
 *
 * This Function save rx packet into raw data file
 *
 * @param [in] qavb_lsmgr: Pointer to eavb_lsmgr context
 *
 * @return
 *
 *
 */
void eavb_rx_dump(struct eavb_lsmgr *qavb_lsmgr)
{
    eavb_rx_entry* eavb_entry = NULL;

    EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    while (!TAILQ_EMPTY(&qavb_lsmgr->eavb_rx_list)){
        eavb_entry = TAILQ_FIRST(&qavb_lsmgr->eavb_rx_list);
        TAILQ_REMOVE(&qavb_lsmgr->eavb_rx_list, eavb_entry, rx_elem);
        qavb_lsmgr->eavb_rx_pkts--;
        EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);
        if ((eavb_entry->elem.data) && (eavb_entry->elem.datalen)){
            eavb_stream_write(qavb_lsmgr, eavb_entry->elem.data, eavb_entry->elem.datalen);
            free(eavb_entry->elem.data);
            eavb_entry->elem.data = NULL;
            eavb_entry->elem.datalen = 0;
            eavb_entry->elem.ptp_timestamp_ns = 0;
        }else{
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "invalid element, data %p, datalen %d, eavb_rx_pkts %d",    \
                    eavb_entry->elem.data, eavb_entry->elem.datalen, qavb_lsmgr->eavb_rx_pkts);
        }
        eavb_rx_entry_free(qavb_lsmgr, eavb_entry);
        EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    }
    EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);

    if(qavb_lsmgr->eavb_rx_diag_state == EAVB_STATUS_RX_STOPPING){
        qavb_lsmgr->eavb_rx_diag_state = EAVB_STATUS_RX_STOPPED;
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb rx stopped, qavb_lsmgr %p", qavb_lsmgr);
    }
}

/**
 * @brief
 *
 * eavb_dump_thread
 *
 * This Function save rx packet into raw data file
 *
 * @param [in] context: Pointer to qavb_lsmgr context
 *
 * @return
 *
 *
 */
void *eavb_dump_thread(void *context)
{
    struct eavb_lsmgr *qavb_lsmgr = (struct eavb_lsmgr*)context;
    int i, ret = 0;
    struct epoll_event *events;
    int epfd = qavb_lsmgr->diag_thread.epfd;
    eavb_signal *sig = &qavb_lsmgr->diag_thread.close_sig;
    int nfds = -1;
    u_int64_t evt;

    EavbEntry

    events = malloc(sizeof(struct epoll_event) * MAX_EVENTS_SIZE);
    if(!events){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "alloc event failure.");
        return NULL;
    }

    for(;;){
        nfds = epoll_wait(epfd, events, MAX_EVENTS_SIZE, 1000);
        for(i = 0; i < nfds; i++){
            if(events[i].events & EPOLLIN){
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_DEBUG, "got event from fd %d", events[i].data.fd);
                ret = read(events[i].data.fd, &evt, sizeof(evt));
                if(ret < 0){
                    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to read fd %d", events[i].data.fd);
                    continue;
                }
                close(events[i].data.fd);
                switch(evt){
                    case EAVB_EVT_RX:
                    eavb_rx_dump(qavb_lsmgr);
                    break;

                    case EAVB_EVT_THREAD_CLOSE:
                    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "close eavb main thread");
                    goto exit;
                    break;

                    default:
                    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "Unknown event %d", evt);
                }
            }
        }
    }
exit:
    free(events);
    EAVB_SIGNAL_SET(sig);
    EavbExit
    pthread_exit(NULL);
    return NULL;
}

/**
 * @brief
 *
 * eavb_diag_thread_create
 *
 * create eavb dump thread
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *
 * @return
 *
 *
 */
int eavb_diag_thread_create(struct eavb_lsmgr* qavb_lsmgr)
{
    int ret = 0;
    struct sched_param param;
    int policy;
    int rc;
    EavbEntry
    ret = pthread_create(&qavb_lsmgr->diag_thread.thread_id, NULL, eavb_dump_thread, (void *)qavb_lsmgr);
    if(ret != 0){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create eavb diag thread failure, ret %d", ret);
        goto error;
    }
    ret = pthread_getschedparam(qavb_lsmgr->diag_thread.thread_id, &policy, &param);
    if(ret != 0){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "get thread info failure, ret %d", ret);
    }
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "create thread successfully and priority is %d", param.sched_priority);
    EavbExit
    return 0;

error:
    return ret;
}


/**
 * @brief
 *
 * eavb_diag_thread_destroy
 *
 * destroy eavb dump thread
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *
 * @return
 *
 *
 */
int eavb_diag_thread_destroy(struct eavb_lsmgr* qavb_lsmgr)
{
    int ret = 0;
    struct timespec waittime;
    pthread_t thread_id;
    eavb_signal *sig = &qavb_lsmgr->diag_thread.close_sig;
    EavbEntry
    if(!qavb_lsmgr) {
        return -1;
    }
    thread_id = qavb_lsmgr->diag_thread.thread_id;

    clock_gettime(CLOCK_MONOTONIC, &waittime);
    timespec_add_us(&waittime, 8000);
    eavb_event_send(qavb_lsmgr->diag_thread.epfd, EAVB_EVT_THREAD_CLOSE);
    EAVB_LOCK(&sig->eavb_signal_lock);
    ret = pthread_cond_timedwait(&sig->eavb_signal_cond, &sig->eavb_signal_lock, &waittime);
    if (ret == ETIMEDOUT) {
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_WARNING, "diag thread close timeout");
        msleep(8);
    }else{
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_NOTICE, "diag thread close");
    }
    EAVB_UNLOCK(&sig->eavb_signal_lock);

    if(thread_id != -1){
        ret = pthread_join(thread_id, NULL);
        if(ret){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "diag thread pthread_join fail, ret %d", ret);
        }
    }
    signal_deinit(sig);

    EavbExit
    return ret;
}

/**
 * @brief
 *
 * eavb_diag_dump_attach
 *
 * This Function is eavb dump entry
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *
 * @return
 *
 *
 */
int eavb_diag_dump_attach(struct eavb_lsmgr* qavb_lsmgr)
{
    int epfd = -1;
    int ret = 0;
    eavb_signal *sig = &qavb_lsmgr->diag_thread.close_sig;
    EavbEntry
    if(!qavb_lsmgr)
        return -1;
  /*create epoll event*/
    epfd = epoll_create1(EPOLL_CLOEXEC);
    if(epfd == -1){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "epoll_create1 epfd got failure");
        return -1;
    }
    qavb_lsmgr->diag_thread.epfd = epfd;
    signal_init(sig);
    /*create eavb diagnose thread*/
    ret = eavb_diag_thread_create(qavb_lsmgr);
    if(ret){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create thread failure");
        goto error;
    }

    /*set eavb rx status */
    qavb_lsmgr->eavb_rx_diag_state = EAVB_STATUS_RUN;
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag init successfully, qavb_lsmgr %p, streamCtx 0x%08x, epfd %d", \
                        qavb_lsmgr, qavb_lsmgr->hdr.streamCtx, qavb_lsmgr->diag_thread.epfd);

    EavbExit
    return 0;
error:
    qavb_lsmgr->diag_thread.epfd = 0;
    signal_deinit(sig);
    close(epfd);
    return -1;
}

/**
 * @brief
 *
 * eavb_diag_dump_detach
 *
 * detach and destroy eavb dump thread
 *
 * @param [in] qavb_lsmgr: Pointer to qavb_lsmgr
 *
 * @return
 *
 *
 */
void eavb_diag_dump_detach(struct eavb_lsmgr* qavb_lsmgr)
{
    EavbEntry
    if(!qavb_lsmgr)
        return;
    /*destroy eavb diag thread*/
    eavb_diag_thread_destroy(qavb_lsmgr);
    EavbExit
}
