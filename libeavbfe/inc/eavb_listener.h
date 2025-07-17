/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __QAVB_MAIN_H__
#define __QAVB_MAIN_H__
#include <stdbool.h>
#include <sys/queue.h>
#include "qavblib.h"
#include <semaphore.h>

#define EAVB_MAX_STREAM_COUNT          ( 8    )
#define EAVB_RX_POOL_INIT_SIZE         ( 1000 )
#define MAX_EVENTS_SIZE                ( 1024 )
#define EAVB_RX_DRAIN_TIMEOUT          ( 1 )
#define EAVB_MAX_STALE_MS              ( 500 )
#define EAVB_RECEIVE_500_MSEC          (500 * 1000 * 1000)

#define EAVB_LSMGR_GET(_hdr, _qavb_lsmgr)                                                           \
    do{                                                                                           \
        int found = 0;                                                                            \
        for(int i=0; i < EAVB_MAX_STREAM_COUNT; i++) {                                            \
            _qavb_lsmgr = qavb_stream_mgr[i];                                                     \
            if(_qavb_lsmgr){                                                                       \
                if (_qavb_lsmgr->hdr.streamCtx == _hdr->streamCtx){                                \
                    found = 1;                                                                    \
                    break;                                                                        \
                }                                                                                 \
            }                                                                                     \
        }                                                                                         \
        if(!found){                                                                               \
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "not fond, qavb_diag %p, streamCtx 0x%llx", _qavb_lsmgr, _hdr->streamCtx); \
            _qavb_lsmgr = NULL;                                                                    \
        }                                                                                         \
    }while(0);

#define TAILQ_FOREACH_WALK(var, head, field, tvar)                                                \
    for ((var) = TAILQ_FIRST((head));                                                             \
        (var) && ((tvar) = TAILQ_NEXT((var), field), 1);                                          \
        (var) = (tvar))

typedef enum {
    EAVB_EVT_NONE = 0,
    EAVB_EVT_RX,
    EAVB_EVT_THREAD_CLOSE,
    EAVB_EVT_TIMER,
}eavb_evt;

typedef enum {
    EAVB_STATUS_RUN = 0,
    EAVB_STATUS_RX_STOPPING,
    EAVB_STATUS_RX_STOPPED,
    EAVB_STATUS_RX_PAUSING,
    EAVB_STATUS_RX_PAUSED,
}eavb_rx_status;

typedef struct _eavb_data {
    u_int8_t *data;
    u_int32_t datalen;
    u_int64_t ptp_timestamp_ns;
}eavb_data;

typedef struct _eavb_rx_entry{
    TAILQ_ENTRY(_eavb_rx_entry) rx_elem;
    eavb_data elem;
} eavb_rx_entry;

typedef struct _eavb_rx_union {
    union {
        eavb_rx_entry rx_entry;
        struct _eavb_rx_union* next;
    };
} eavb_rx_union;

typedef struct _eavb_signal {
    pthread_mutex_t eavb_signal_lock;
    pthread_cond_t eavb_signal_cond;
    pthread_condattr_t eavb_signal_cattr;
} eavb_signal;

typedef void (*timer_callback)(void* arg);
typedef struct os_timer {
    timer_t timer_id;
    struct sigevent event;
    struct sigaction sig_action;
    void* callback_arg;
    timer_callback callback;
    sem_t wake_sem;
} os_timer_t;

typedef struct {
    pthread_t thread_id;
    uint32_t period_us;
    bool running;
    eavb_signal close_sig;
    os_timer_t timer;
    sem_t done_sem;
}rx_dispatch_thread_t;

/*live stream manager*/
struct eavb_lsmgr{
    int fd;
    void *eavb_addr;
    struct eavb_ioctl_hdr hdr;
    enum stream_mapping_type mapping_type;
    u_int32_t wakeup_period_us;
    u_int32_t payload_size;
    qavb_buf* buff;
    u_int32_t received;
    u_int32_t max_stale_ns;
    u_int32_t qavb_ring_buffer_size;
    u_int32_t buf_ele_count;
    struct {
        eavb_rx_union* free_entry_list;
        pthread_mutex_t rx_pool_lock;
    }rx_pool;
    pthread_mutex_t eavb_rx_queue_lock;
    TAILQ_HEAD(, _eavb_rx_entry) eavb_rx_list;
    u_int32_t eavb_rx_pkts;
    u_int32_t eavb_rx_flush_pkts;
    eavb_rx_status eavb_rx_state;
    eavb_rx_status eavb_rx_diag_state;
    struct{
        FILE *fp;
        u_int32_t cur_data_written;
    }file_info;
    struct {
        pthread_t thread_id;
        int epfd;
        int tfd;
        eavb_signal close_sig;
    }monitor_thread;
    struct {
        pthread_t thread_id;
        int epfd;
        eavb_signal close_sig;
    }diag_thread;
    struct {
        pthread_t thread_id;
        int epfd;
        int tfd;
        rx_dispatch_thread_t dispatch_worker;
        int thread_started;
        eavb_signal stream_connect_sig;
        eavb_signal receive_sig;
        eavb_signal close_sig;
    }receive_thread;
    u_int32_t eavb_dump_size;
    u_int32_t eavb_dump_enable;
    u_int64_t eavb_rx_last_len;
    u_int64_t eavb_rx_total_len;
    u_int32_t eavb_null_data_cnt;
    u_int32_t eavb_rx_drain_receive_timeout;
    u_int64_t eavb_rx_drain_last_len;
    u_int64_t eavb_rx_drain_total_len;
    u_int32_t eavb_rx_drain_cnt;
    u_int32_t eavb_rx_drain_cnt_timeout;
    u_int64_t eavb_rx_stale_total_len;
    u_int32_t eavb_rx_check_cnt;
    u_int32_t eavb_rx_last_process_cnt;
    u_int32_t eavb_rx_total_process_cnt;
    u_int32_t eavb_rx_evt_fd_cnt;
    u_int32_t eavb_rx_diag;
    u_int32_t eavb_new_dump;
    bool is_first_rx_pkt;
    bool is_first_rx_drain_pkt;
    bool is_first_rx_read;
};


int eavb_rx_dispatch_create(void* ctx);
int eavb_rx_dispatch_terminate(void* ctx);
int os_timer_init(os_timer_t* timer, u_int64_t wakeup_interval_ns, timer_callback callback, void* callback_arg);
int os_timer_start(os_timer_t* timer, u_int64_t wakeup_interval_ns);
int os_periodic_timer_start(os_timer_t* timer, u_int64_t wakeup_interval_ns);
int os_timer_stop(os_timer_t* timer);
void os_timer_cleanup(os_timer_t* timer);

void eavb_stream_mgr_init(int fd, char* cfgfilepath, qavb_handler* hdr);
void eavb_stream_mgr_deinit(qavb_handler* hdr);
void eavb_rx_entry_free(struct eavb_lsmgr* qavb_lsmgr, eavb_rx_entry * rx_entry);
eavb_rx_entry* eavb_rx_entry_alloc(struct eavb_lsmgr* qavb_lsmgr);
int eavb_event_send(int epfd, u_int64_t evt);
int eavb_receive(int fd, qavb_handler* hdr, qavb_buf* buff);
void eavb_connect_stream(int fd, qavb_handler* hdr);
int eavb_get_stream_info(int fd, qavb_handler* hdr, qavb_stream_info* info);
int eavb_rx_process(struct eavb_lsmgr *qavb_lsmgr);
int eavb_receive_stop(int fd, qavb_handler* hdr);
void eavb_receive_pause_internal(struct eavb_lsmgr *qavb_lsmgr);
int eavb_receive_unpause_internal(struct eavb_lsmgr *qavb_lsmgr);
int eavb_receive_unpause(int fd, qavb_handler* hdr);
int eavb_receive_pause(int fd, qavb_handler* hdr);
int eavb_rx_entry_attach(struct eavb_lsmgr* qavb_lsmgr);
int eavb_receive_done_ioctl(int fd, qavb_handler* hdr, qavb_buf* buff);
#endif


