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

#ifndef __QAVB_DIAG_H__
#define __QAVB_DIAG_H__

#include <sys/queue.h>
#include "qavblib.h"
#define EAVB_DIAG_ENABLE               ( 1  )
#define EAVB_LOCK_INIT(lock)        pthread_mutex_init(lock, PTHREAD_PROCESS_PRIVATE)
#define EAVB_LOCK(lock)             pthread_mutex_lock(lock)
#define EAVB_UNLOCK(lock)           pthread_mutex_unlock(lock)
#define EAVB_DESTROY(lock)          pthread_mutex_destroy(lock)

#define EAVB_MAX_STREAM_COUNT          ( 8    )
#define EAVB_RX_POOL_INIT_SIZE         ( 1000 )
#define MAX_EVENTS_SIZE                ( 1024 )
#define MAX_FILE_PATH_LENGTH           ( 128  )
#define DEFAULT_DIAG_FILE_SIZE         (20 * 1024 * 1024)     //20M
#define MAX_DIAG_FILE_SIZE             (100 * 1024 * 1024)     //100M


#define DEFAULT_RAW_DATA_PATH          "/run/tuner-service/gstreamer-1.0/"
#define DEFAULT_RAW_DATA_SECOND_PATH   "/run/tuner-tv-service/gstreamer-1.0/"
#define EAVB_DIAG_SIZE_FILE            "/data/eavb"

#define EAVB_DIAG_GET(_hdr, _qavb_diag)                                                           \
    do{                                                                                           \
        int found = 0;                                                                            \
        for(int i=0; i < EAVB_MAX_STREAM_COUNT; i++) {                                            \
            _qavb_diag = qavb_stream_diag[i];                                                     \
            if(_qavb_diag){                                                                       \
                if (_qavb_diag->hdr.streamCtx == _hdr->streamCtx){                                \
                    found = 1;                                                                    \
                    break;                                                                        \
                }                                                                                 \
            }                                                                                     \
        }                                                                                         \
        if(!found){                                                                               \
            EAVB_FE_DIAG_PRINTF(EAVB_VERBOSE_ERROR, "not fond, qavb_diag %p, streamCtx %p", _qavb_diag, _hdr->streamCtx); \
            _qavb_diag = NULL;                                                                    \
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
}eavb_evt;

typedef enum {
    EAVB_STATUS_RUN = 0,
    EAVB_STATUS_RX_STOPPING,
    EAVB_STATUS_RX_STOPPED,
}eavb_rx_status;

typedef struct _eavb_data {
    u_int8_t *data;
    u_int32_t datalen;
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

struct eavb_diag{
    struct eavb_ioctl_hdr hdr;
    struct {
        pthread_t thread_id;
        int epfd;
    }diag_thread;
    struct {
        eavb_rx_union* free_entry_list;
        pthread_mutex_t rx_pool_lock;
    }rx_pool;
    pthread_mutex_t eavb_rx_queue_lock;
    TAILQ_HEAD(, _eavb_rx_entry) eavb_rx_list;
    u_int32_t eavb_rx_pkts;
    eavb_rx_status eavb_rx_state;
    struct{
        FILE *fp;
        u_int32_t cur_data_written;
    }file_info;
};


void eavb_diag_init(char* cfgfilepath, qavb_handler* hdr);
void eavb_diag_deinit(qavb_handler* hdr);
void eavb_diag_rx_handle(qavb_handler* hdr, u_int64_t *recv, u_int32_t len);
void eavb_rx_entry_free(struct eavb_diag* qavb_diag, eavb_rx_entry * rx_entry);
int eavb_thread_create(struct eavb_diag* qavb_diag);
int eavb_thread_destroy(struct eavb_diag* qavb_diag);
eavb_rx_entry* eavb_rx_entry_alloc(struct eavb_diag* qavb_diag);
void eavb_stream_write(struct eavb_diag *qavb_diag, u_int8_t *data, u_int32_t len);



#endif
