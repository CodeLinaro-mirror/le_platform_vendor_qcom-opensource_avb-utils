/* 
Copyright (c) 2021 Qualcomm Innovation Center, Inc. All rights reserved.
 
Redistribution and use in source and binary forms, with or without
modification, are permitted (subject to the limitations in the
disclaimer below) provided that the following conditions are met:

    * Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.

    * Redistributions in binary form must reproduce the above
      copyright notice, this list of conditions and the following
      disclaimer in the documentation and/or other materials provided
      with the distribution.

    * Neither the name of Qualcomm Innovation Center, Inc. nor the names of its
      contributors may be used to endorse or promote products derived
      from this software without specific prior written permission.

NO EXPRESS OR IMPLIED LICENSES TO ANY PARTY'S PATENT RIGHTS ARE
GRANTED BY THIS LICENSE. THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT
HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <sched.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <sys/stat.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#ifdef USE_GLIB
#include <glib.h>
#define strlcpy g_strlcpy
#define strlcat g_strlcat
#endif
#include "eavbdiag.h"

struct eavb_diag *qavb_stream_diag[EAVB_MAX_STREAM_COUNT] = {0};
pthread_mutex_t qavb_stream_diag_mutex = PTHREAD_MUTEX_INITIALIZER;
int gEavbDiagRxKpiEnable = 0;

static eavb_dump_cfg gEavbDumpCfg[] = {
    {"listener_CSB_Stereo.ini", DEFAULT_DIAG_FILE_SIZE, DEFAULT_RAW_DATA_PATH, 1},
    {"listener_Secondary_Radio.ini", DEFAULT_DIAG_FILE_SIZE, DEFAULT_RAW_DATA_PATH, 1},
    {"listenerPCM-vlan120.ini", DEFAULT_DIAG_FILE_SIZE, DEFAULT_RAW_DATA_PATH, 1},
    {"listenerMPEG2TS.ini", DIAG_FILE_SIZE_50M, DEFAULT_RAW_DATA_SECOND_PATH, 1},
    {"listenerMPEG2TSDMBV.ini", DIAG_FILE_SIZE_50M, DEFAULT_RAW_DATA_SECOND_PATH, 1},
};

int eavb_diag_size_get(struct eavb_diag *qavb_diag)
{
    FILE *fp = NULL;
    u_int32_t size_mb = 0;
    int ret = 0;
    u_int8_t targetFilePath[MAX_FILE_PATH_LENGTH]={0};

    strlcpy(targetFilePath, DEFAULT_RAW_DATA_PATH, sizeof(targetFilePath)-1);
    strlcat(targetFilePath, EAVB_DIAG_SIZE_FILE, sizeof(targetFilePath));
    targetFilePath[sizeof(targetFilePath) - 1] = '\0';

    fp = fopen(targetFilePath, "r");
    if(!fp){
         /*try the second path*/
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "open path got failure: %s, try the second path.", targetFilePath);
        memset(targetFilePath, 0, sizeof(targetFilePath));
        strlcpy(targetFilePath, DEFAULT_RAW_DATA_SECOND_PATH, sizeof(targetFilePath)-1);
        strlcat(targetFilePath, EAVB_DIAG_SIZE_FILE, sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';
        fp = fopen(targetFilePath, "r");
        if(!fp){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the second path %s", targetFilePath);
            ret = -1;
            goto exit;
        }
    }

    fscanf(fp, "%d", &size_mb);
    fclose(fp);

    if(!size_mb){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag disabled, size is %d in path %s", size_mb, targetFilePath);
        ret = 0;
        goto exit;
    }
    do{
        if (size_mb * 1024 * 1024 < DEFAULT_DIAG_FILE_SIZE){
            qavb_diag->eavb_dump_size = DEFAULT_DIAG_FILE_SIZE;
            qavb_diag->eavb_dump_enable = 1;
            break;
        }
        if (size_mb * 1024 * 1024 > MAX_DIAG_FILE_SIZE){
            qavb_diag->eavb_dump_size = MAX_DIAG_FILE_SIZE;
            qavb_diag->eavb_dump_enable = 1;
            break;
        }
        qavb_diag->eavb_dump_enable = 1;
        qavb_diag->eavb_dump_size = size_mb * 1024 * 1024;
    }while(0);
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "input size %d, final size %d", size_mb, qavb_diag->eavb_dump_size);
    return ret;
exit:
    qavb_diag->eavb_dump_enable = 0;
    qavb_diag->eavb_dump_size = 0;
    return ret;
}

int eavb_rx_kpi_cfg_read(void)
{
    FILE *fp = NULL;
    u_int32_t rx_kpi_enable = 0;
    u_int8_t targetFilePath[MAX_FILE_PATH_LENGTH]={0};

    strlcpy(targetFilePath, DEFAULT_RAW_DATA_PATH, sizeof(targetFilePath)-1);
    strlcat(targetFilePath, EAVB_RX_KPI_MEASUREMENT, sizeof(targetFilePath));
    targetFilePath[sizeof(targetFilePath) - 1] = '\0';

    fp = fopen(targetFilePath, "r");
    if(!fp){
         /*try the second path*/
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "open path got failure: %s, try the second path.", targetFilePath);
        memset(targetFilePath, 0, sizeof(targetFilePath));
        strlcpy(targetFilePath, DEFAULT_RAW_DATA_SECOND_PATH, sizeof(targetFilePath)-1);
        strlcat(targetFilePath, EAVB_RX_KPI_MEASUREMENT, sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';
        fp = fopen(targetFilePath, "r");
        if(!fp){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the second path %s", targetFilePath);
            return 0;
        }
    }
    fscanf(fp, "%d", &rx_kpi_enable);
    fclose(fp);
    if(rx_kpi_enable != 1){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag rx kpi measurement disabled in path %s, rx_kpi_enable %d", EAVB_RX_KPI_MEASUREMENT, rx_kpi_enable);
        return 0;
    }

    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag rx kpi measurement enabled!");
    return 1;
}

u_int8_t* eavb_file_name_get(u_int8_t* path)
{
    if( path == NULL )
        return NULL;

    u_int8_t* pFileName = path;
    for( u_int8_t* pCur = path; *pCur != '\0'; pCur++)
    {
        if( *pCur == '/' || *pCur == '\\' )
            pFileName = pCur+1;
    }

    return pFileName;
}


void eavb_stream_write(struct eavb_diag *qavb_diag, u_int8_t *data, u_int32_t len)
{
    u_int8_t tmp[8]={0};
    u_int32_t size = 0;
    FILE *fp = qavb_diag->file_info.fp;
    u_int32_t cur_data_written = qavb_diag->file_info.cur_data_written;

    if((len > sizeof(tmp)) ? (size = sizeof(tmp)): (size = len));
    memcpy(tmp, data, size);

    if(cur_data_written + len > qavb_diag->eavb_dump_size){
        cur_data_written = 0;
        fseek(fp, 0, SEEK_SET);
        EAVB_RX_DIAG_CHECK(qavb_diag, EAVB_DIAG_NEW_DUMP, 0, "hdr 0x%08x: end of dump", qavb_diag->hdr.streamCtx);
        EAVB_RX_DIAG_CHECK(qavb_diag, EAVB_DIAG_NEW_DUMP, 1, "hdr 0x%08x: new dump %02X %02X %02X %02X %02X %02X %02X %02X", \
            qavb_diag->hdr.streamCtx, tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[5], tmp[6], tmp[7]);
        qavb_diag->eavb_new_dump = 1;
    }else{
        EAVB_RX_DIAG_CHECK(qavb_diag, EAVB_DIAG_NEW_DUMP, 1, "hdr 0x%08x: new dump %02X %02X %02X %02X %02X %02X %02X %02X", \
            qavb_diag->hdr.streamCtx, tmp[0], tmp[1], tmp[2], tmp[3], tmp[4], tmp[5], tmp[6], tmp[7]);
    }

    fwrite(data, 1, len, fp);
    if(qavb_diag->eavb_new_dump){
        fflush(fp);
        qavb_diag->eavb_new_dump = 0;
    }
    cur_data_written += len;

    qavb_diag->file_info.cur_data_written = cur_data_written;
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_DEBUG, "write stream, data %p, len %d, total, %d", \
          data, len, qavb_diag->file_info.cur_data_written);
}



void eavb_event_send(int epfd, u_int64_t evt)
{
    struct epoll_event event;
    int efd = -1;
    int ret = -1;

    efd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if(efd == -1){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create eventfd failure");
        return;
    }
    event.data.fd = efd;
    event.events = EPOLLIN | EPOLLET;
    ret = epoll_ctl(epfd, EPOLL_CTL_ADD, efd, &event);
    if(ret){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "eventfd add failure");
        return;
    }
    ret = write(efd, &evt, sizeof(u_int64_t));
    if(ret != sizeof(u_int64_t)){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "write eventfd failure, ret %d", ret);
    }
}

/**
 * @brief
 *
 * eavb_diag_rx_handle
 *
 * This Function save rx packets into list.
 *
 * @param [in] hdr: Pointer to stream context
 *             recv: Pointer to rx packets
 *             len:  Pointer to recv length
 *
 * @return
 *
 *
 */
void eavb_diag_rx_handle(qavb_handler* hdr, u_int64_t *recv, u_int32_t len)
{
    struct eavb_diag *qavb_diag = NULL;
    u_int64_t *raw_data = NULL;
    eavb_rx_entry* pentry = NULL;

    if (!recv)
        return;

    EAVB_DIAG_GET(hdr, qavb_diag);
    if(!qavb_diag){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx 0x%08x", hdr);
        return;
    }
    if(len){
        qavb_diag->eavb_rx_total_len += len;
    }else{
        qavb_diag->eavb_null_data_cnt++;
        return;
    }

    if(!qavb_diag->eavb_dump_enable)
        return;

    if(qavb_diag->eavb_rx_state != EAVB_STATUS_RUN){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "packets dropped for eavb rx state %d", qavb_diag->eavb_rx_state);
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

        pentry = eavb_rx_entry_alloc(qavb_diag);
        if(!pentry){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "alloc rx entry failure\n");
            free(raw_data);
            raw_data = NULL;
            break;
        }
        pentry->elem.data = raw_data;
        pentry->elem.datalen = len;

        EAVB_LOCK(&qavb_diag->eavb_rx_queue_lock);
        TAILQ_INSERT_TAIL(&qavb_diag->eavb_rx_list, pentry, rx_elem);
        qavb_diag->eavb_rx_pkts++;
        EAVB_UNLOCK(&qavb_diag->eavb_rx_queue_lock);
        eavb_event_send(qavb_diag->diag_thread.epfd, EAVB_EVT_RX);
    }while(0);

    return;
}


void eavb_rx_process(struct eavb_diag *qavb_diag)
{
    eavb_rx_entry* eavb_entry = NULL;

    EAVB_LOCK(&qavb_diag->eavb_rx_queue_lock);
    while (!TAILQ_EMPTY(&qavb_diag->eavb_rx_list)){
        eavb_entry = TAILQ_FIRST(&qavb_diag->eavb_rx_list);
        TAILQ_REMOVE(&qavb_diag->eavb_rx_list, eavb_entry, rx_elem);
        qavb_diag->eavb_rx_pkts--;
        EAVB_UNLOCK(&qavb_diag->eavb_rx_queue_lock);
        if ((eavb_entry->elem.data) && (eavb_entry->elem.datalen)){
            eavb_stream_write(qavb_diag, eavb_entry->elem.data, eavb_entry->elem.datalen);
            free(eavb_entry->elem.data);
            eavb_entry->elem.data = NULL;
            eavb_entry->elem.datalen = 0;
        }else{
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "invalid element, data %p, datalen %d, eavb_rx_pkts %d",    \
                    eavb_entry->elem.data, eavb_entry->elem.datalen, qavb_diag->eavb_rx_pkts);
        }
        eavb_rx_entry_free(qavb_diag, eavb_entry);
        EAVB_LOCK(&qavb_diag->eavb_rx_queue_lock);
    }
    EAVB_UNLOCK(&qavb_diag->eavb_rx_queue_lock);

    if(qavb_diag->eavb_rx_state == EAVB_STATUS_RX_STOPPING){
        qavb_diag->eavb_rx_state = EAVB_STATUS_RX_STOPPED;
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb rx stopped, qavb_diag %p", qavb_diag);
    }
}

/**
 * @brief
 *
 * eavb_main_thread
 *
 * This Function save rx packet into raw data file
 *
 * @param [in] diag: Pointer to eavb_diag context
 *
 * @return
 *
 *
 */
void *eavb_main_thread(void *diag)
{
    struct eavb_diag *qavb_diag = (struct eavb_diag*)diag;
    int i, ret = 0;
    struct epoll_event *events;
    int epfd = qavb_diag->diag_thread.epfd;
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
                    eavb_rx_process(qavb_diag);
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
    EavbExit
    pthread_exit(NULL);
    return NULL;
}


void eavb_rx_stat(struct eavb_diag *qavb_diag)
{
    u_int64_t cur_len = 0;
    u_int64_t eavb_rx_total_len = qavb_diag->eavb_rx_total_len;
    u_int64_t eavb_rx_last_len = qavb_diag->eavb_rx_last_len;
    u_int32_t eavb_null_data_cnt = qavb_diag->eavb_null_data_cnt;
    int flag = 0;

    do{
        qavb_diag->eavb_rx_check_cnt++;
        if (eavb_rx_total_len > eavb_rx_last_len){
            cur_len = eavb_rx_total_len - eavb_rx_last_len;
            qavb_diag->eavb_rx_last_len = eavb_rx_total_len;
            EAVB_RX_DIAG_CHECK(qavb_diag, EAVB_RX_PKT_INCOMING, 1, "hdr 0x%08x, rx rate %lu bytes/sec, recv %lu bytes, null data %d times", \
                qavb_diag->hdr, cur_len, eavb_rx_total_len, eavb_null_data_cnt);
            if (gEavbDiagRxKpiEnable){
                flag = 1;
                break;
            }
        }else{
            EAVB_RX_DIAG_CHECK(qavb_diag, EAVB_RX_PKT_INCOMING, 0, "hdr 0x%08x, rx rate %lu bytes/sec, recv %lu bytes, null data %d times", \
                qavb_diag->hdr, cur_len, eavb_rx_total_len, eavb_null_data_cnt);
        }
        if(qavb_diag->eavb_rx_check_cnt % EAVB_RX_CHECK_INTERVAL == 0){
            qavb_diag->eavb_rx_check_cnt = 0;
            flag = 1;
            break;
        }
    }while(0);

    if(flag)
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "hdr 0x%08x, rx rate %lu bytes/sec, recv %lu bytes, null data %d times", \
            qavb_diag->hdr, cur_len, eavb_rx_total_len, eavb_null_data_cnt);
}

void eavb_timer_create(struct eavb_diag *qavb_diag)
{
    struct epoll_event event;
    struct itimerspec its;
    int epfd, tfd = -1;
    int ret = -1;

    EavbEntry

    epfd = qavb_diag->monitor_thread.tfd;
    if(!epfd){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "tfd is invalid");
        return;
    }

    its.it_value.tv_sec = 1;
    its.it_value.tv_nsec = 0;
    its.it_interval.tv_sec = 1;
    its.it_interval.tv_nsec = 0;

    tfd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    if(tfd == -1){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create tfd failure");
        return;
    }
    event.data.fd = tfd;
    event.events = EPOLLIN | EPOLLET;
    ret = epoll_ctl(epfd, EPOLL_CTL_ADD, tfd, &event);
    if(ret){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "eventfd add failure");
        return;
    }
    ret = timerfd_settime(tfd, 0, &its, NULL);
    if(ret != 0){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "timerfd set time failure, ret %d", ret);
    }
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb_timer_create: it_value: tv_sec %lu tv_nsec %lu, it_interval: tv_sec %lu tv_nsec %lu", \
        its.it_value.tv_sec, its.it_value.tv_nsec, its.it_interval.tv_sec, its.it_interval.tv_nsec);
    EavbExit
}


void *eavb_monitor_thread(void *diag)
{
    struct eavb_diag *qavb_diag = (struct eavb_diag*)diag;
    int i, ret = 0;
    struct epoll_event *events;
    int epfd = qavb_diag->monitor_thread.tfd;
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
                if (evt == EAVB_EVT_THREAD_CLOSE){
                    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "close eavb monitor thread");
                    goto exit;
                }
                eavb_rx_stat(diag);
            }else{
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "unexpected event: fd %d, events 0x%08x", events[i].data.fd, events[i].events);
            }
        }
    }
exit:
    free(events);
    EavbExit
    pthread_exit(NULL);
    return NULL;
}

void eavb_rx_stat_monitor_attach(struct eavb_diag* qavb_diag)
{
    int ret = 0;
    int epfd = -1;
    EavbEntry

    if(!qavb_diag)
        return;

    epfd = epoll_create1(EPOLL_CLOEXEC);
    if(epfd == -1){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "epoll_create1 tfd got failure");
        return;
    }
    qavb_diag->monitor_thread.tfd = epfd;

    ret = pthread_create(&qavb_diag->monitor_thread.thread_id, NULL, eavb_monitor_thread, (void *)qavb_diag);
    if(ret != 0){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create eavb monitor thread failure, ret %d", ret);
        return;
    }
    gEavbDiagRxKpiEnable = eavb_rx_kpi_cfg_read();
    eavb_timer_create(qavb_diag);
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb rx state entry: tfd %d, gEavbDiagRxKpiEnable %d", epfd, gEavbDiagRxKpiEnable);
    EavbExit
    return;
}

void eavb_rx_stat_monitor_detach(struct eavb_diag* qavb_diag)
{
    int ret = 0;
    pthread_t thread_id;
    EavbEntry

    if(!qavb_diag)
        return;
    eavb_event_send(qavb_diag->monitor_thread.tfd, EAVB_EVT_THREAD_CLOSE);
    thread_id = qavb_diag->monitor_thread.thread_id;
    if(thread_id != -1){
        ret = pthread_join(thread_id, NULL);
        if(ret){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "monitor thread pthread_join fail, ret %d", ret);
        }
    }
    EavbExit
    return;
}


int eavb_thread_create(struct eavb_diag* qavb_diag)
{
    int ret = 0;
    struct sched_param param;
    int policy;
    int rc;
    ret = pthread_create(&qavb_diag->diag_thread.thread_id, NULL, eavb_main_thread, (void *)qavb_diag);
    if(ret != 0){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create eavb diag thread failure, ret %d", ret);
        goto error;
    }
    ret = pthread_getschedparam(qavb_diag->diag_thread.thread_id, &policy, &param);
    if(ret != 0){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "get thread info failure, ret %d", ret);
    }
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "create thread successfully and priority is %d", param.sched_priority);

    return 0;

error:
    return ret;
}


int eavb_thread_destroy(struct eavb_diag* qavb_diag)
{
    int ret = 0;
    pthread_t thread_id = qavb_diag->diag_thread.thread_id;
    EavbEntry

    eavb_event_send(qavb_diag->diag_thread.epfd, EAVB_EVT_THREAD_CLOSE);
    if(thread_id != -1){
        ret = pthread_join(thread_id, NULL);
        if(ret){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "diag thread pthread_join fail, ret %d", ret);
        }
    }

    EavbExit
    return ret;
}


eavb_rx_entry* eavb_rx_entry_alloc(struct eavb_diag* qavb_diag)
{
    eavb_rx_union * p_union = NULL;

    EAVB_LOCK(&qavb_diag->rx_pool.rx_pool_lock);
    if(qavb_diag->rx_pool.free_entry_list){
        p_union = qavb_diag->rx_pool.free_entry_list;
        qavb_diag->rx_pool.free_entry_list =
           qavb_diag->rx_pool.free_entry_list->next;
    }
    EAVB_UNLOCK(&qavb_diag->rx_pool.rx_pool_lock);

    if(p_union == NULL){
        p_union = (eavb_rx_union*)malloc(sizeof(*p_union));
    }

    if(p_union){
        memset(p_union, 0, sizeof(*p_union));
    }
    return (eavb_rx_entry *)p_union;
}


void eavb_rx_entry_free(struct eavb_diag* qavb_diag, eavb_rx_entry * rx_entry)
{
    eavb_rx_union * p_union = (eavb_rx_union *)rx_entry;
    EAVB_LOCK(&qavb_diag->rx_pool.rx_pool_lock);
    p_union->next = qavb_diag->rx_pool.free_entry_list;
    qavb_diag->rx_pool.free_entry_list = p_union;
    EAVB_UNLOCK(&qavb_diag->rx_pool.rx_pool_lock);
    return;
}

/**
 * @brief
 *
 * eavb_diag_init
 *
 * This Function creates dump file, rx pool and diagnose main thread
 *
 *
 * @param [in] hdr: Pointer to stream context
 *             cfgfilepath: ini file path
 *
 * @return
 *
 *
 */
void eavb_diag_init(char* cfgfilepath, qavb_handler* hdr)
{
    int epfd = -1;
    int ret = 0;
    u_int32_t i, j = 0;
    u_int8_t *filename;
    u_int8_t targetFilePath[MAX_FILE_PATH_LENGTH]={0};
    struct eavb_diag *qavb_diag = NULL;
    int found = 0;
    eavb_rx_union* p_union, *p_next = NULL;
    eavb_dump_cfg *pEavbDumpCfg = &gEavbDumpCfg[0];
    int nCfgCnt = sizeof(gEavbDumpCfg) / sizeof(gEavbDumpCfg[0]);

    EavbEntry

    EAVB_LOCK(&qavb_stream_diag_mutex);
    for(j=0; j< EAVB_MAX_STREAM_COUNT; j++) {
        if(qavb_stream_diag[j] == 0){
            found = 1;
            break;
        }
    }
    if(!found){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "error: max stream number is %d", EAVB_MAX_STREAM_COUNT);
        EAVB_UNLOCK(&qavb_stream_diag_mutex);
        return;
    }
    qavb_diag = malloc(sizeof(*qavb_diag));
    if(!qavb_diag){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "alloc eavb_diag failure.");
        EAVB_UNLOCK(&qavb_stream_diag_mutex);
        return;
    }
    memset(qavb_diag, 0, sizeof(struct eavb_diag));
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "qavb_diag %p added", qavb_diag);
    qavb_stream_diag[j] = qavb_diag;
    EAVB_UNLOCK(&qavb_stream_diag_mutex);

    qavb_diag->hdr = *hdr;

    eavb_rx_stat_monitor_attach(qavb_diag);

    if(eavb_diag_size_get(qavb_diag)){
        /*read cfg for dump size*/
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "start read eavb dump cfg");
        filename = eavb_file_name_get(cfgfilepath);
        if(!filename){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "error: invalide filename");
            qavb_diag->eavb_dump_size = 0;
            qavb_diag->eavb_dump_enable = 0;
            return;
        }
        found = 0;
        for(i = 0; i< nCfgCnt; i++){
            if(!strcmp(pEavbDumpCfg[i].cfgFileName, filename)){
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb dump file size %d, target path %s, enable %d",
                    pEavbDumpCfg[i].dumpSize, pEavbDumpCfg[i].targetPath, pEavbDumpCfg[i].enable);
                found = 1;
                qavb_diag->eavb_dump_size = pEavbDumpCfg[i].dumpSize;
                qavb_diag->eavb_dump_enable = pEavbDumpCfg[i].enable;
                break;
            }
        }
        if(!found){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "error: no cfg for %s", filename);
            qavb_diag->eavb_dump_size = 0;
            qavb_diag->eavb_dump_enable = 0;
            return;
        }
        strlcpy(targetFilePath, pEavbDumpCfg[i].targetPath, sizeof(targetFilePath)-1);
        strlcat(targetFilePath, filename, sizeof(targetFilePath));
        strlcat(targetFilePath, ".raw", sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';
        qavb_diag->file_info.fp = fopen(targetFilePath, "wb");
        if(!qavb_diag->file_info.fp){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the path %s", targetFilePath);
            qavb_diag->eavb_dump_size = 0;
            qavb_diag->eavb_dump_enable = 0;
            return;
        }
    }else{
        /*use eavb file size*/
        if(!qavb_diag->eavb_dump_size){
            qavb_diag->eavb_dump_enable = 0;
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "disable eavb dump");
            return;
        }
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "use customer eavb dump file size %d", qavb_diag->eavb_dump_size);
        filename = eavb_file_name_get(cfgfilepath);
        strlcpy(targetFilePath, DEFAULT_RAW_DATA_PATH, sizeof(targetFilePath)-1);
        strlcat(targetFilePath, filename, sizeof(targetFilePath));
        strlcat(targetFilePath, ".raw", sizeof(targetFilePath));
        targetFilePath[sizeof(targetFilePath) - 1] = '\0';

        qavb_diag->file_info.fp = fopen(targetFilePath, "wb");
        if(!qavb_diag->file_info.fp){
            /*try the second path*/
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the default path %s, try the second path.", targetFilePath);
            memset(targetFilePath, 0, sizeof(targetFilePath));
            strlcpy(targetFilePath, DEFAULT_RAW_DATA_SECOND_PATH, sizeof(targetFilePath)-1);
            strlcat(targetFilePath, filename, sizeof(targetFilePath));
            strlcat(targetFilePath, ".raw", sizeof(targetFilePath));
            targetFilePath[sizeof(targetFilePath) - 1] = '\0';
            qavb_diag->file_info.fp = fopen(targetFilePath, "wb");
            if(!qavb_diag->file_info.fp){
                EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to open the second path %s", targetFilePath);
                qavb_diag->eavb_dump_size = 0;
                qavb_diag->eavb_dump_enable = 0;
                return;
            }
        }
    }

    EAVB_LOCK_INIT(&qavb_diag->eavb_rx_queue_lock);
    EAVB_LOCK_INIT(&qavb_diag->rx_pool.rx_pool_lock);
    TAILQ_INIT(&qavb_diag->eavb_rx_list);

    /*alloc rx pool*/
    for(i = 0; i < EAVB_RX_POOL_INIT_SIZE; i++){
        p_union = (eavb_rx_union *)malloc(sizeof(*p_union));
        if(!p_union){
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "fail to alloc %d length.", sizeof(*p_union));
            break;
        }
        memset(p_union, 0, sizeof(*p_union));
        eavb_rx_entry_free(qavb_diag, &p_union->rx_entry);
    }

    /*create epoll event*/
    epfd = epoll_create1(EPOLL_CLOEXEC);
    if(epfd == -1){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "epoll_create1 epfd got failure");
        goto error2;
    }
    qavb_diag->diag_thread.epfd = epfd;

    /*create eavb diagnose main thread*/
    ret = eavb_thread_create(qavb_diag);
    if(ret)
    {
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "create thread failure");
        goto error2;
    }

    /*set eavb rx status */
    qavb_diag->eavb_rx_state = EAVB_STATUS_RUN;
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag init successfully, qavb_diag %p, streamCtx 0x%08x, epfd %d, tfd %d, targetFilePath %s", \
                 qavb_diag, qavb_diag->hdr.streamCtx, qavb_diag->diag_thread.epfd , qavb_diag->monitor_thread.tfd, targetFilePath);

    EavbExit
    return;
error2:
    /*destroy eavb rx pool*/
    EAVB_LOCK(&qavb_diag->rx_pool.rx_pool_lock);
    p_union = qavb_diag->rx_pool.free_entry_list;
    while(p_union){
        p_next = p_union->next;
        free(p_union);
        p_union = p_next;
    }
    qavb_diag->rx_pool.free_entry_list = NULL;
    EAVB_UNLOCK(&qavb_diag->rx_pool.rx_pool_lock);
    EAVB_DESTROY(&qavb_diag->rx_pool.rx_pool_lock);
error1:
    eavb_rx_stat_monitor_detach(qavb_diag);
    free(qavb_diag);
    qavb_diag = NULL;
    qavb_stream_diag[j] = NULL;
    EavbExit
    return;
}

/**
 * @brief
 *
 * eavb_diag_deinit
 *
 * This Function free eavb_rx_list, destroy eavb diagnose thread and close the dump file
 *
 * @param [in] hdr: Pointer to stream context
 *
 * @return
 *
 *
 */
void eavb_diag_deinit(qavb_handler* hdr)
{
    struct eavb_diag *qavb_diag = NULL;
    int i, found = 0;
    EavbEntry

    EAVB_LOCK(&qavb_stream_diag_mutex);
    for(i=0; i < EAVB_MAX_STREAM_COUNT; i++) {
        qavb_diag = qavb_stream_diag[i];
        if(qavb_diag){
            if (qavb_diag->hdr.streamCtx == hdr->streamCtx){
                found = 1;
                break;
            }
        }
    }
    if(!found){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "not fond, qavb_diag %p, streamCtx %p", qavb_diag, hdr->streamCtx);
        EAVB_UNLOCK(&qavb_stream_diag_mutex);
        return;
    }
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "qavb_diag %p removed", qavb_stream_diag[i]);
    qavb_stream_diag[i] = 0;
    EAVB_UNLOCK(&qavb_stream_diag_mutex);

    eavb_rx_stat_monitor_detach(qavb_diag);

    if(!qavb_diag->eavb_dump_enable){
        EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb diag %p disabled", qavb_diag);
        goto exit;
    }
    /*wait for eavb rx complete*/
    qavb_diag->eavb_rx_state = EAVB_STATUS_RX_STOPPING;
    eavb_event_send(qavb_diag->diag_thread.epfd, EAVB_EVT_RX);
    while(qavb_diag->eavb_rx_state != EAVB_STATUS_RX_STOPPED){
        usleep(1000);
    }
    EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_INFO, "eavb rx stopped, eavb_rx_pkts %d", qavb_diag->eavb_rx_pkts);

    /*free eavb rx list*/
    eavb_rx_union *p_union_p = NULL, *p_next_p = NULL;
    EAVB_LOCK(&qavb_diag->eavb_rx_queue_lock);
    if(!TAILQ_EMPTY(&qavb_diag->eavb_rx_list)){
        eavb_rx_entry *p_entry = NULL, *tmp = NULL;
        TAILQ_FOREACH_WALK(p_entry, &qavb_diag->eavb_rx_list, rx_elem, tmp){
            TAILQ_REMOVE(&qavb_diag->eavb_rx_list, p_entry, rx_elem);
            if((p_entry->elem.data) && (p_entry->elem.datalen)){
                free(p_entry->elem.data);
                p_entry->elem.data = NULL;
                p_entry->elem.datalen = 0;
            }
            eavb_rx_entry_free(qavb_diag, p_entry);
        }
    }
    EAVB_UNLOCK(&qavb_diag->eavb_rx_queue_lock);
    EAVB_DESTROY(&qavb_diag->eavb_rx_queue_lock);

    /*destroy eavb rx pool*/
    EAVB_LOCK(&qavb_diag->rx_pool.rx_pool_lock);
    p_union_p = qavb_diag->rx_pool.free_entry_list;
    while(p_union_p){
        p_next_p = p_union_p->next;
        free(p_union_p);
        p_union_p = p_next_p;
    }
    qavb_diag->rx_pool.free_entry_list = NULL;
    EAVB_UNLOCK(&qavb_diag->rx_pool.rx_pool_lock);
    EAVB_DESTROY(&qavb_diag->rx_pool.rx_pool_lock);

    /*destroy eavb main thread*/
    eavb_thread_destroy(qavb_diag);

    /*close dump file*/
    fclose(qavb_diag->file_info.fp);
exit:
    free(qavb_diag);
    qavb_diag = NULL;
    EavbExit
    return;
}
