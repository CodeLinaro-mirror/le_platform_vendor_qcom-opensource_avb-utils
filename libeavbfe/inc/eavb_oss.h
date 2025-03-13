/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/
#ifndef __EAVB_OSS_H__
#define __EAVB_OSS_H__


#define KPI_MARKER_MAX_LEN             (256)
#define NSEC_PER_SEC                   (1000000000LL)
#define EAVB_LOCK_INIT(lock)        pthread_mutex_init(lock, PTHREAD_PROCESS_PRIVATE)
#define EAVB_LOCK(lock)             pthread_mutex_lock(lock)
#define EAVB_UNLOCK(lock)           pthread_mutex_unlock(lock)
#define EAVB_DESTROY(lock)          pthread_mutex_destroy(lock)

u_int64_t diff_timespec(struct timespec start, struct timespec end);
void timespec_add_us(struct timespec *ts, uint32_t us);
int msleep(long msec);
int nsleep(long nsec);
int printOL(const char *fmt, ...);
void signal_init(eavb_signal* signal);
void signal_deinit(eavb_signal* signal);

static inline uint64_t get_current_monotonic_time(void){
    struct timespec ts;

    if( clock_gettime(CLOCK_MONOTONIC, &ts) == -1 ) {
        return 0;
    }
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

#define EAVB_SIGNAL_SET(sig)                                                        \
            EAVB_LOCK(&sig->eavb_signal_lock);                                      \
            pthread_cond_signal(&sig->eavb_signal_cond);                            \
            EAVB_UNLOCK(&sig->eavb_signal_lock)



#endif
