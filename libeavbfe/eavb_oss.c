/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include "eavb_internal.h"
#include <stdarg.h>

#define KPI_MARKER_NODE "/sys/kernel/boot_kpi/kpi_values"

extern eavb_ptp_status gptpStatus;


static inline u_int64_t ts_to_nsec(struct timespec ts)
{
    return (u_int64_t)((u_int64_t)ts.tv_sec * (u_int64_t)NSEC_PER_SEC + (u_int64_t)ts.tv_nsec);
}




u_int64_t diff_timespec(struct timespec start, struct timespec end)
{
    u_int64_t start_ns, end_ns;

    start_ns = ts_to_nsec(start);
    end_ns = ts_to_nsec(end);

    return end_ns - start_ns;
}




int msleep(long msec)
{
    struct timespec ts;
    int res;

    if (msec < 0) {
        errno = EINVAL;
        return -1;
    }

    ts.tv_sec = msec / 1000;
    ts.tv_nsec = (msec % 1000) * 1000000;

    do {
        res = nanosleep(&ts, &ts);
    } while (res && errno == EINTR);

    return res;
}


int nsleep(long nsec)
{
    struct timespec ts;
    int res;

    if (nsec < 0) {
        errno = EINVAL;
        return -1;
    }

    ts.tv_sec = nsec / 1000000000;
    ts.tv_nsec = nsec % 1000000000;

    do {
        res = nanosleep(&ts, &ts);
    } while (res && errno == EINTR);

    return res;
}


void timespec_add_us(struct timespec* ts, uint32_t us)
{
    u_int64_t ns = (uint64_t)ts->tv_nsec + (u_int64_t)((uint64_t)1000 * (us % 1000000));
    if (ns > 1000000000ULL) {
        ts->tv_nsec = (long)(ns - 1000000000ULL);
        ts->tv_sec += (us / 1000000) + 1;
    }
    else {
        ts->tv_nsec = ns;
        ts->tv_sec += us / 1000000;
    }
}




int printOL(const char* fmt, ...)
{
    int fd = -1;
    int ret = 0;
    va_list args;
    char buf[KPI_MARKER_MAX_LEN] = { 0 };
    static int error = 0;
    static int logtype = 0;

    if(error) return -1;
    if (fmt) {
        va_start(args, fmt);
        vsnprintf(buf + strlen(buf), KPI_MARKER_MAX_LEN - strlen(buf) - 1, fmt, args);
        va_end(args);
    }

    if (!logtype) {
        if (!access("/dev/mpm", F_OK)) {
            logtype = 1;
        }
        else {
            logtype = 2;
        }
    }

    if (logtype == 1) {
        fd = open("/dev/mpm", O_WRONLY);
    }
    else if (logtype == 2) {
        fd = open(KPI_MARKER_NODE, O_WRONLY);
    }
    if (fd < 0) {
        error = -1;
        syslog(LOG_ERR, "EAVB DIAG: open device failure, logtype %d", logtype);
        return -1;
    }
    ret = write(fd, buf, strlen(buf));
    close(fd);

    return ret;
}




void signal_init(eavb_signal* signal)
{
    if(!signal)
        return;
    EAVB_LOCK_INIT(&signal->eavb_signal_lock);
    pthread_condattr_init(&signal->eavb_signal_cattr);
    pthread_condattr_setclock(&signal->eavb_signal_cattr, CLOCK_MONOTONIC);
    pthread_cond_init(&signal->eavb_signal_cond, &signal->eavb_signal_cattr);
}




void signal_deinit(eavb_signal* signal)
{
    if(!signal)
        return;
    pthread_cond_destroy(&signal->eavb_signal_cond);
    EAVB_DESTROY(&signal->eavb_signal_lock);
    pthread_condattr_destroy(&signal->eavb_signal_cattr);
}

