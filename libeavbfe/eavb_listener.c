/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include "eavb_internal.h"
#include "eavb_listener.h"

struct eavb_lsmgr *qavb_stream_mgr[EAVB_MAX_STREAM_COUNT] = {0};
pthread_mutex_t qavb_stream_mgr_mutex = PTHREAD_MUTEX_INITIALIZER;

static void timer_callback_handler(int sig, siginfo_t* info,void* ucontext)
{
    os_timer_t* timer = (os_timer_t*)info->si_value.sival_ptr;
     EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_DEBUG, "timer_id 0x%lx, sig %d, ucontext %p",(unsigned long)timer->timer_id, sig, ucontext);
    if (timer && timer->callback) {
        timer->callback(timer->callback_arg);
        sem_post(&timer->wake_sem);
    }
}


static int os_timer_update(os_timer_t* timer, u_int64_t wakeup_interval_ns, int once)
{
    struct itimerspec timerSpec;
    timerSpec.it_value.tv_sec = wakeup_interval_ns / 1000000000LL;
    timerSpec.it_value.tv_nsec = wakeup_interval_ns % 1000000000LL;
    timerSpec.it_interval.tv_sec = once ? 0 : timerSpec.it_value.tv_sec;
    timerSpec.it_interval.tv_nsec = once ? 0 : timerSpec.it_value.tv_nsec;

    if (timer_settime(timer->timer_id, 0, &timerSpec, NULL) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "timer id 0x%lx update failed: tv_sec %ld, tv_nsec %ld",
            (unsigned long)timer->timer_id, timerSpec.it_value.tv_sec, timerSpec.it_value.tv_nsec);
        return -1;
    }
    return 0;
}


int os_timer_init(os_timer_t* timer, u_int64_t wakeup_interval_ns, timer_callback callback, void* callback_arg)
{
    if (!timer || !callback) {
        return -1;
    }

    memset(timer, 0, sizeof(os_timer_t));
    timer->timer_id = -1;
    timer->callback = callback;
    timer->callback_arg = callback_arg;

    if (sem_init(&timer->wake_sem, 0, 0) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "timer id 0x%lx, sem_init failed!", (unsigned long)timer->timer_id);
        return -1;
    }

    timer->sig_action.sa_flags = SA_SIGINFO;
    timer->sig_action.sa_sigaction = timer_callback_handler;
    if (sigaction(SIGRTMAX, &timer->sig_action, NULL) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "sigaction failed!");
        sem_destroy(&timer->wake_sem);
        return -1;
    }

    timer->event.sigev_notify = SIGEV_SIGNAL;
    timer->event.sigev_signo = SIGRTMAX;
    timer->event.sigev_value.sival_ptr = timer;
    if (timer_create(CLOCK_MONOTONIC, &timer->event, &timer->timer_id) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "timer_id 0x%lx, wakeup %lu ns, create failed!", (unsigned long)timer->timer_id, wakeup_interval_ns);
        sem_destroy(&timer->wake_sem);
        return -1;
    }
    EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "timer id 0x%lx created successfully, wakeup %lu ns", (unsigned long)timer->timer_id, wakeup_interval_ns);
    return os_timer_update(timer, wakeup_interval_ns, 0);
}


int os_timer_start(os_timer_t* timer, u_int64_t wakeup_interval_ns)
{
    struct itimerspec timerSpec;

    if (!timer) {
        return -1;
    }
    if (timer_gettime(timer->timer_id, &timerSpec) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "timer_id 0x%lx gettime failed!", (unsigned long)timer->timer_id);
        return -1;
    }
    return os_timer_update(timer, wakeup_interval_ns, 1);
}


int os_periodic_timer_start(os_timer_t* timer, u_int64_t wakeup_interval_ns)
{
    struct itimerspec timerSpec;

    if (!timer) {
        return -1;
    }
    if (timer_gettime(timer->timer_id, &timerSpec) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "periodic timer_id 0x%lx gettime failed", (unsigned long)timer->timer_id);
        return -1;
    }
    return os_timer_update(timer, wakeup_interval_ns, 0);
}


int os_timer_stop(os_timer_t* timer)
{
    if (!timer) {
        return -1;
    }

    struct itimerspec timerSpec = { {0, 0}, {0, 0} };
    if (timer_settime(timer->timer_id, 0, &timerSpec, NULL) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "timer_id 0x%lx settime failed!", (unsigned long)timer->timer_id);
        return -1;
    }
    EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "timer id 0x%lx stopped", (unsigned long)timer->timer_id);
    return 0;
}


void os_timer_cleanup(os_timer_t* timer)
{
    if (!timer)
        return;
    if (timer->timer_id != -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "timer id 0x%lx cleanup", (unsigned long)timer->timer_id);
        timer_delete(timer->timer_id);
        timer->timer_id = -1;
    }
    sem_destroy(&timer->wake_sem);
}

static void eavb_rx_disp_handler(void* arg)
{
    struct eavb_lsmgr* qavb_lsmgr = (struct eavb_lsmgr*)arg;
    int ret = 0;
    if (qavb_lsmgr->receive_thread.thread_started) {
        ret = eavb_event_send(qavb_lsmgr->receive_thread.epfd, EAVB_EVT_TIMER);
        if (!ret) {
            qavb_lsmgr->eavb_rx_evt_fd_cnt++;
        }
    }
}


static void* eavb_rx_dispatch_thread(void* context)
{
    struct eavb_lsmgr* qavb_lsmgr = (struct eavb_lsmgr*)context;
    rx_dispatch_thread_t* dispatch_worker = &qavb_lsmgr->receive_thread.dispatch_worker;
    eavb_signal* sig = &qavb_lsmgr->receive_thread.dispatch_worker.close_sig;
    u_int32_t wakeup_period_ns = dispatch_worker->period_us * 1000;
    u_int64_t cycle_start_ns = 0;
    u_int64_t next_cycle_ns = 0;
    u_int64_t current_time_ns = 0;
    u_int64_t pass_time_ns = 0;
    u_int64_t duration_ns = 0;
    os_timer_t* timer = &dispatch_worker->timer;
    EavbEntry

    if (sem_init(&dispatch_worker->done_sem, 0, 0) == -1) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "init done_sem failed.\n");
        return NULL;
    }

    if (os_timer_init(timer, wakeup_period_ns, eavb_rx_disp_handler, context) != 0) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "Failed to initialize timer id 0x%lx", (unsigned long)timer->timer_id);
        sem_destroy(&dispatch_worker->done_sem);
        return NULL;
    }

    cycle_start_ns = get_current_monotonic_time();
    while (dispatch_worker->running)
    {
        while (sem_trywait(&timer->wake_sem) == 0);
        while (sem_trywait(&dispatch_worker->done_sem) == 0);

        next_cycle_ns = cycle_start_ns + wakeup_period_ns;
        if (pass_time_ns < wakeup_period_ns) {
            duration_ns = wakeup_period_ns - pass_time_ns;
            if (os_timer_start(timer, duration_ns) != 0) {
                EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "timer id 0x%lx fail to start", (unsigned long)timer->timer_id);
                break;
            }
            while (sem_wait(&timer->wake_sem) == -1) {
                if (errno == EINTR) {
                    continue;
                }
                EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "timer id 0x%lx sem_wait failed", (unsigned long)timer->timer_id);
                break;
            }
        }
        else {
            eavb_rx_disp_handler((void*)qavb_lsmgr);
        }

        if (qavb_lsmgr->receive_thread.thread_started) {
            struct timespec ts;
            clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_sec += 1;
            while (sem_timedwait(&dispatch_worker->done_sem, &ts) == -1) {
                if (errno == EINTR) {
                    clock_gettime(CLOCK_REALTIME, &ts);
                    ts.tv_sec += 1;
                    continue;
                }
                if (errno == ETIMEDOUT) {
                    EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "time id 0x%lx timeout for 1 seconds", (unsigned long)timer->timer_id);
                    break;
                }
                EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "time id 0x%lx, done_sem wait error", (unsigned long)timer->timer_id);
                break;
            }
        }

        current_time_ns = get_current_monotonic_time();
        pass_time_ns = current_time_ns - cycle_start_ns;
        cycle_start_ns = next_cycle_ns > current_time_ns ? next_cycle_ns : current_time_ns;
    }
    os_timer_stop(timer);
    os_timer_cleanup(timer);
    sem_destroy(&dispatch_worker->done_sem);
    EAVB_SIGNAL_SET(sig);
    EavbExit
    pthread_exit(NULL);
    return NULL;
}


int eavb_rx_dispatch_create(void* ctx)
{
    int ret = 0;
    eavb_signal* sig = NULL;
    rx_dispatch_thread_t* dispatch_worker = NULL;
    struct eavb_lsmgr* qavb_lsmgr = (struct eavb_lsmgr*)ctx;
    struct sched_param schedp;
    pthread_attr_t attr;
    int policy = SCHED_FIFO;
    int prio = 1;
    EavbEntry

    if (!qavb_lsmgr)
        return -1;

    sig = &qavb_lsmgr->receive_thread.dispatch_worker.close_sig;
    signal_init(sig);

    dispatch_worker = &qavb_lsmgr->receive_thread.dispatch_worker;
    dispatch_worker->period_us = qavb_lsmgr->wakeup_period_us;
    dispatch_worker->running = true;

    /*create RT thread*/
    pthread_attr_init(&attr);
    memset(&schedp, 0, sizeof(schedp));
    ret = pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    if (ret != 0) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "pthread_attr_setinheritsched error: %d", ret);
        goto error;
    }
    ret = pthread_attr_setschedpolicy(&attr, policy);
    if (ret) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "pthread_attr_setschedpolicy error: %d", ret);
    }
    schedp.sched_priority = prio;
    ret = pthread_attr_setschedparam(&attr, &schedp);
    if (ret) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "pthread_attr_setschedparam error: %d", ret);
    }
    ret = pthread_create(&dispatch_worker->thread_id, NULL, eavb_rx_dispatch_thread, (void*)qavb_lsmgr);
    if (ret != 0) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "create eavb timer thread failure, ret %d", ret);
        goto error;
    }

    EavbExit
    return 0;
error:
    signal_deinit(sig);
    return -1;
}


int eavb_rx_dispatch_terminate(void* ctx)
{
    struct eavb_lsmgr* qavb_lsmgr = (struct eavb_lsmgr*)ctx;
    rx_dispatch_thread_t* dispatch_worker = NULL;
    eavb_signal* sig = NULL;
    struct timespec waittime;
    int ret = 0;
    EavbEntry

    if (!qavb_lsmgr)
        return -1;

    clock_gettime(CLOCK_MONOTONIC, &waittime);
    timespec_add_us(&waittime, 8000);
    sig = &qavb_lsmgr->receive_thread.dispatch_worker.close_sig;
    dispatch_worker = &qavb_lsmgr->receive_thread.dispatch_worker;
    dispatch_worker->running = false;

    EAVB_LOCK(&sig->eavb_signal_lock);
    ret = pthread_cond_timedwait(&sig->eavb_signal_cond, &sig->eavb_signal_lock, &waittime);
    if (ret == ETIMEDOUT) {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_WARNING, "timer thread close timeout");
        msleep(8);
    }
    else {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_NOTICE, "timer thread close");
    }
    EAVB_UNLOCK(&sig->eavb_signal_lock);
    signal_deinit(sig);

    EavbExit
    return 0;
}

int eavb_event_send(int epfd, u_int64_t evt)
{
    struct epoll_event event;
    int efd = -1;
    int ret = -1;

    efd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if(efd == -1){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "create eventfd failure");
        if (errno == EMFILE) {
            return EMFILE;
        }
        return -1;
    }
    event.data.fd = efd;
    event.events = EPOLLIN | EPOLLET;
    ret = epoll_ctl(epfd, EPOLL_CTL_ADD, efd, &event);
    if(ret){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "eventfd add failure");
        close(efd);
        return -1;
    }
    ret = write(efd, &evt, sizeof(u_int64_t));
    if(ret != sizeof(u_int64_t)){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "write eventfd failure, ret %d", ret);
        return -1;
    }
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_DEBUG, "eavb evt %lu sent to epfd %d, ret %d", evt, epfd, ret);

    return 0;
}




void eavb_rx_flush(struct eavb_lsmgr *qavb_lsmgr)
{
    int eavb_rx_flush_pkts = 0;
    eavb_rx_entry* eavb_entry = NULL;

    EavbEntry
    EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    while (!TAILQ_EMPTY(&qavb_lsmgr->eavb_rx_list)){
        eavb_entry = TAILQ_FIRST(&qavb_lsmgr->eavb_rx_list);
        TAILQ_REMOVE(&qavb_lsmgr->eavb_rx_list, eavb_entry, rx_elem);
        eavb_rx_flush_pkts++;
        EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);
        if ((eavb_entry->elem.data) && (eavb_entry->elem.datalen)){
            qavb_lsmgr->eavb_rx_stale_total_len += eavb_entry->elem.datalen;
            EAVB_FE_RX_PRINTF(EAVB_VERBOSE_WARNING, "Packets dropped, reason: flush, len %u, ts %lu", eavb_entry->elem.datalen, eavb_entry->elem.ptp_timestamp_ns);
            free(eavb_entry->elem.data);
            eavb_entry->elem.data = NULL;
            eavb_entry->elem.datalen = 0;
            eavb_entry->elem.ptp_timestamp_ns = 0;
        }else{
            EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "invalid element, data %p, datalen %u, eavb_rx_pkts %u",    \
                    eavb_entry->elem.data, eavb_entry->elem.datalen, qavb_lsmgr->eavb_rx_pkts);
        }
        eavb_rx_entry_free(qavb_lsmgr, eavb_entry);
        EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    }
    EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_NOTICE, "eavb rx flush packets %d", eavb_rx_flush_pkts);
    EavbExit
    return;
}




int eavb_rx_process(struct eavb_lsmgr* qavb_lsmgr)
{
    int received = 0;
    eavb_rx_entry* eavb_entry = NULL;
    u_int32_t total_len = qavb_lsmgr->payload_size;
    char* pbuf = (char *)qavb_lsmgr->buff->pbuf;
#ifdef USE_GPTP
    u_int64_t ptp_timestamp_ns, cur_ptp_timestamp_ns, delta_ns = 0;
#endif

    EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    while (!TAILQ_EMPTY(&qavb_lsmgr->eavb_rx_list)) {
        eavb_entry = TAILQ_FIRST(&qavb_lsmgr->eavb_rx_list);
        if (received + eavb_entry->elem.datalen > total_len) {
            break;
        }
        TAILQ_REMOVE(&qavb_lsmgr->eavb_rx_list, eavb_entry, rx_elem);
        qavb_lsmgr->eavb_rx_pkts--;
        EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);
        do {
#ifdef USE_GPTP
            ptp_timestamp_ns = eavb_entry->elem.ptp_timestamp_ns;
            if ((qavb_lsmgr->max_stale_ns) && (ptp_timestamp_ns)) {
                cur_ptp_timestamp_ns = eavb_avtp_timestamp_ns();
                delta_ns = cur_ptp_timestamp_ns - ptp_timestamp_ns;
                /*stale old packets*/
                if (delta_ns > qavb_lsmgr->max_stale_ns) {
                    qavb_lsmgr->eavb_rx_stale_total_len += eavb_entry->elem.datalen;
                    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_WARNING, "Packets dropped, reason: stale, current ptp ts %lu, ptp ts %lu, delta %lu, len %u, ts %lu",
                                             cur_ptp_timestamp_ns, ptp_timestamp_ns, delta_ns, eavb_entry->elem.datalen, eavb_entry->elem.ptp_timestamp_ns );
                    free(eavb_entry->elem.data);
                    eavb_entry->elem.data = NULL;
                    eavb_entry->elem.datalen = 0;
                    eavb_entry->elem.ptp_timestamp_ns = 0;
                    break;
                }
            }
#endif
            if ((eavb_entry->elem.data) && (eavb_entry->elem.datalen)) {
                received += eavb_entry->elem.datalen;
                memcpy(pbuf, eavb_entry->elem.data, eavb_entry->elem.datalen);
                pbuf += eavb_entry->elem.datalen;
                free(eavb_entry->elem.data);
                eavb_entry->elem.data = NULL;
                eavb_entry->elem.datalen = 0;
                eavb_entry->elem.ptp_timestamp_ns = 0;
            }
            else {
                qavb_lsmgr->received = 0;
                EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "invalid element, data %p, datalen %u, eavb_rx_pkts %u", \
                    eavb_entry->elem.data, eavb_entry->elem.datalen, qavb_lsmgr->eavb_rx_pkts);
            }
        } while (0);
        eavb_rx_entry_free(qavb_lsmgr, eavb_entry);
        EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    }
    EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);

    return received;
}




int eavb_timer_create(int fd, uint32_t period_us)
{
    struct epoll_event event;
    struct itimerspec its;
    int epfd, tfd = -1;
    int ret = -1;
    uint32_t ns;
    uint32_t sec;

    EavbEntry
    epfd = fd;
    if (!epfd) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "tfd is invalid");
        return -1;
    }

    tfd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    if (tfd == -1) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "create tfd failure");
        return -1;
    }
    event.data.fd = tfd;
    event.events = EPOLLIN | EPOLLET;
    ret = epoll_ctl(epfd, EPOLL_CTL_ADD, tfd, &event);
    if (ret) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "eventfd add failure");
        return -1;
    }

    sec = period_us / 1000000;
    ns = (period_us - (sec * 1000000)) * 1000;
    its.it_interval.tv_sec = sec;
    its.it_interval.tv_nsec = ns;
    its.it_value.tv_sec = sec;
    its.it_value.tv_nsec = ns;

    ret = timerfd_settime(tfd, 0, &its, NULL);
    if (ret != 0) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "timerfd set time failure, ret %d", ret);
    }
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb_timer_create: tfd %d, it_value: tv_sec %ld tv_nsec %ld, it_interval: tv_sec %ld tv_nsec %ld", \
        tfd, its.it_value.tv_sec, its.it_value.tv_nsec, its.it_interval.tv_sec, its.it_interval.tv_nsec);

    EavbExit

    return tfd;
}

int eavb_receive_stop(int fd __unused, qavb_handler* hdr)
{
    struct eavb_lsmgr* qavb_lsmgr = NULL;
    int stop = 0;
    int retry = 5;

    EavbEntry
    EAVB_LSMGR_GET(hdr, qavb_lsmgr);
    if (!qavb_lsmgr) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx %p", hdr);
        return -1;
    }
    if (qavb_lsmgr->mapping_type == PCM) {
        /*wait for eavb rx complete*/
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_NOTICE, "eavb rx is going to stop...");
        qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RX_STOPPING;
        eavb_event_send(qavb_lsmgr->receive_thread.epfd, EAVB_EVT_RX);
        do {
            msleep(4);
            if (qavb_lsmgr->eavb_rx_state == EAVB_STATUS_RX_STOPPED) {
                stop = 1;
                break;
            }
        } while (retry--);

        if (!stop) {
            qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RX_STOPPED;
        }
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb rx stopped, eavb_rx_pkts %u", qavb_lsmgr->eavb_rx_pkts);
    }
    if ((qavb_lsmgr->mapping_type == MPEG2TS) || (qavb_lsmgr->mapping_type == H264)) {
        if ((qavb_lsmgr->eavb_dump_enable) && (qavb_lsmgr->eavb_dump_size)) {
            EAVB_FE_RX_PRINTF(EAVB_VERBOSE_NOTICE, "eavb rx diag is going to stop...");
            /*wait for eavb rx complete*/
            qavb_lsmgr->eavb_rx_diag_state = EAVB_STATUS_RX_STOPPING;
            eavb_event_send(qavb_lsmgr->diag_thread.epfd, EAVB_EVT_RX);
            do {
                msleep(4);
                if (qavb_lsmgr->eavb_rx_diag_state == EAVB_STATUS_RX_STOPPED) {
                    stop = 1;
                    break;
                }
            } while (retry--);

            if (!stop) {
                qavb_lsmgr->eavb_rx_diag_state = EAVB_STATUS_RX_STOPPED;
            }
            EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb rx diag stopped, eavb_rx_pkts %u", qavb_lsmgr->eavb_rx_pkts);
        }
    }

    EavbExit
    return 0;
}




void eavb_receive_pause_internal(struct eavb_lsmgr *qavb_lsmgr)
{
    int paused = 0;
    int retry = 5;

    EavbEntry

    if (qavb_lsmgr->eavb_rx_state == EAVB_STATUS_RX_PAUSED)
        return;

    qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RX_PAUSING;
    do {
        msleep(4);
        if (qavb_lsmgr->eavb_rx_state == EAVB_STATUS_RX_PAUSED) {
            paused = 1;
            break;
        }
    } while (retry--);

    if (!paused) {
        qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RX_PAUSED;
    }
    eavb_rx_flush(qavb_lsmgr);
    EavbExit
}




int eavb_receive_pause(int fd __unused, qavb_handler* hdr)
{
    struct eavb_lsmgr* qavb_lsmgr = NULL;

    EavbEntry
    EAVB_LSMGR_GET(hdr, qavb_lsmgr);
    if(!qavb_lsmgr){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx %p", hdr);
        return -1;
    }
    eavb_receive_pause_internal(qavb_lsmgr);

    EavbExit
    return 0;
}


int eavb_receive_unpause_internal(struct eavb_lsmgr *qavb_lsmgr)
{
    int paused = 0;
    int retry = 5;
    EavbEntry
    if (qavb_lsmgr->eavb_rx_state != EAVB_STATUS_RX_PAUSED)
        return -1;

    qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RUN;
    EavbExit
    return 0;
}



int eavb_receive_unpause(int fd __unused, qavb_handler* hdr)
{
    struct eavb_lsmgr* qavb_lsmgr = NULL;
    int rc = 0;
    EavbEntry
    EAVB_LSMGR_GET(hdr, qavb_lsmgr);
    if (!qavb_lsmgr) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx %p", hdr);
        return -1;
    }

    rc = eavb_receive_unpause_internal(qavb_lsmgr);
    EavbExit
    return rc;
}


int eavb_receive_ioctl(struct eavb_lsmgr* qavb_lsmgr, qavb_buf* buff)
{
    int len, ret = 0;
    int fd = qavb_lsmgr->fd;
    eavb_ioctl_buf_data_t qavb_buffer = { 0 };
    eavb_ioctl_receive_t req_receive = { 0 };
    int i = 0;
    int retry_cnt = 2;
    u_int32_t wakeup_period_us = qavb_lsmgr->wakeup_period_us;

    for (;;) {
        qavb_buffer.hdr.payload_size = qavb_lsmgr->payload_size;
        qavb_buffer.pbuf = (__u64)qavb_lsmgr->eavb_addr;
        req_receive.hdr = qavb_lsmgr->hdr;
        req_receive.data = qavb_buffer;
        ret = ioctl(fd, EAVB_IOCTL_RECEIVE, &req_receive, sizeof(req_receive));

        if (ret) {
            len = 0;
            break;
        }

        len = req_receive.received;
        qavb_lsmgr->buf_ele_count = req_receive.data.hdr.buf_ele_count;
        if (len) {
            if (!qavb_lsmgr->is_first_rx_pkt) {
                qavb_lsmgr->is_first_rx_pkt = true;
                if ((qavb_lsmgr->mapping_type == MPEG2TS) || (qavb_lsmgr->mapping_type == H264)) {
                    EAVB_BOOTKPI_LOG("recv 1st video data");
                }
                else {
                    EAVB_BOOTKPI_LOG("recv 1st pkt of unknow type %d", qavb_lsmgr->mapping_type);
                }
            }
            if (len > (int32_t)buff->hdr.payload_size) {
                len = (int32_t)buff->hdr.payload_size;
            }
            memcpy((void*)buff->pbuf, (void*)qavb_buffer.pbuf, len);
            eavb_rx_diag_dump_handle(qavb_lsmgr, buff->pbuf, len);
            break;
        }

        if(i >= retry_cnt){
            break;
        }
        msleep((++i) * (wakeup_period_us / 1000));
    }
    return len;
}


int eavb_receive_done_ioctl(int fd, qavb_handler* hdr, qavb_buf* buff)
{
    int ret = 0;
    struct eavb_lsmgr* qavb_lsmgr = NULL;
    eavb_ioctl_buf_data_t qavb_buffer = {0};
    eavb_ioctl_recv_done_t req_receive_done = {0};

    if (NULL == buff)
        return -1;
    if (NULL == hdr)
        return -1;

    EAVB_LSMGR_GET(hdr, qavb_lsmgr);
    if(!qavb_lsmgr){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx %p", hdr);
        return -1;
    }
    if(qavb_lsmgr->mapping_type == PCM){
        return 0;
    }

    qavb_buffer.hdr.payload_size = qavb_lsmgr->payload_size;
    qavb_buffer.pbuf = (__u64)qavb_lsmgr->eavb_addr;
    req_receive_done.hdr = qavb_lsmgr->hdr;
    req_receive_done.data = qavb_buffer;

    ret = ioctl(fd, EAVB_IOCTL_RECV_DONE, &req_receive_done, sizeof(req_receive_done));
    if (ret){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "receive done failure, hdr %p, ret %d", &req_receive_done.hdr, ret);
    }
    else{
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_DEBUG, "%s, hdr %p, ret %d\n", __func__, &req_receive_done.hdr, ret);
    }
    return ret;
}

/**
 * @brief
 *
 * eavb_receive
 *
 * This Function dequeue packets to qeavb
 *
 * @param [in] hdr: Pointer to stream context
 *             buff: Pointer to buff
 *
 *
 * @return
 *             len:  recv length
 *
 *
 */
int eavb_receive(int fd __unused, qavb_handler* hdr, qavb_buf* buff)
{
    int ret = 0;
    u_int32_t received = 0;
    struct eavb_lsmgr* qavb_lsmgr = NULL;
    struct timespec waittime;
    long nsec = 0;
    int retry = 3;
    eavb_rx_status eavb_rx_state;
    eavb_signal *sig = NULL;

    if (NULL == buff)
        return -1;
    if (NULL == hdr)
        return -1;

    EAVB_LSMGR_GET(hdr, qavb_lsmgr);
    if (!qavb_lsmgr) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx %p", hdr);
        return -1;
    }
    qavb_lsmgr->eavb_rx_drain_cnt++;

    if (qavb_lsmgr->mapping_type != PCM) {
        return eavb_receive_ioctl(qavb_lsmgr, buff);
    }

    eavb_rx_state = qavb_lsmgr->eavb_rx_state;

    if (eavb_rx_state == EAVB_STATUS_RX_PAUSED) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb rx is paused!");
        return received;
    }

    sig = &qavb_lsmgr->receive_thread.receive_sig;
    qavb_lsmgr->buff = buff;
    clock_gettime(CLOCK_MONOTONIC, &waittime);
    timespec_add_us(&waittime, 8000);

    EAVB_LOCK(&sig->eavb_signal_lock);
    ret = pthread_cond_timedwait(&sig->eavb_signal_cond, &sig->eavb_signal_lock, &waittime);
    if (ret == ETIMEDOUT) {
        qavb_lsmgr->eavb_rx_drain_receive_timeout++;
    }
    EAVB_UNLOCK(&sig->eavb_signal_lock);
    received = (u_int32_t)eavb_rx_process(qavb_lsmgr);
    if ((received) && (!qavb_lsmgr->is_first_rx_drain_pkt)) {
        qavb_lsmgr->is_first_rx_drain_pkt = true;
        if (qavb_lsmgr->mapping_type == PCM) {
            EAVB_BOOTKPI_LOG("rx drain 1st pcm packet");
        }
        else {
            EAVB_BOOTKPI_LOG("rx drain 1st packet of unknown type");
        }
    }

    qavb_lsmgr->eavb_rx_drain_total_len += received;

    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_DEBUG, "streamCtx %p rx drain %u, rx drain total %lu, rx drain cnt %u, rx drain timeout %u", \
        hdr, received, qavb_lsmgr->eavb_rx_drain_total_len, qavb_lsmgr->eavb_rx_drain_cnt, qavb_lsmgr->eavb_rx_drain_receive_timeout);
    if (eavb_rx_state == EAVB_STATUS_RX_PAUSING) {
        qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RX_PAUSED;
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb rx stopped, qavb_lsmgr %p", qavb_lsmgr);
    }

    return received;
}

void eavb_connect_stream(int fd __unused, qavb_handler* hdr)
{
    struct eavb_lsmgr* qavb_lsmgr = NULL;
    eavb_signal* sig = NULL;
    EavbEntry
    if (NULL == hdr)
        return;

    EAVB_LSMGR_GET(hdr, qavb_lsmgr);
    if (!qavb_lsmgr) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx %p", hdr);
        return;
    }
    sig = &qavb_lsmgr->receive_thread.stream_connect_sig;
    EAVB_SIGNAL_SET(sig);
    EavbExit
}


int eavb_get_stream_info(int fd __unused, qavb_handler* hdr, qavb_stream_info* info)
{
    struct eavb_lsmgr* qavb_lsmgr = NULL;
    int ret = 0;
    int retry = 1000;
    int flag = 0;
    if (NULL == hdr)
        return -1;
    if (NULL == info)
        return -1;
    EavbEntry
    EAVB_LSMGR_GET(hdr, qavb_lsmgr);
    if (!qavb_lsmgr) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "no streamCtx %p", hdr);
        return -1;
    }
    qavb_lsmgr->mapping_type = info->mapping_type;
    qavb_lsmgr->payload_size = info->max_buffer_size * info->pkts_per_wake;
    qavb_lsmgr->wakeup_period_us = info->wakeup_period_us;
    qavb_lsmgr->eavb_addr = mmap(NULL, qavb_lsmgr->payload_size, PROT_READ | PROT_WRITE, MAP_SHARED, qavb_lsmgr->fd, 0);
    qavb_lsmgr->max_stale_ns = EAVB_MAX_STALE_MS * 1000 * 1000;
    qavb_lsmgr->qavb_ring_buffer_size = info->ring_buffer_size;
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb_addr %p, payload size %u, stream type %d, wakeup_period_us %u, max_stale_ns %u qavb ring buf size %u bytes",
    qavb_lsmgr->eavb_addr, qavb_lsmgr->payload_size, qavb_lsmgr->mapping_type, qavb_lsmgr->wakeup_period_us, qavb_lsmgr->max_stale_ns, qavb_lsmgr->qavb_ring_buffer_size);

    if (qavb_lsmgr->mapping_type == PCM) {
        ret = eavb_rx_entry_attach(qavb_lsmgr);
        if (!ret) {
            /*create epoll event*/
            /*set eavb rx status */
            qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RUN;
        }
    }
    if ((qavb_lsmgr->mapping_type == MPEG2TS) || (qavb_lsmgr->mapping_type == H264)) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_NOTICE, "eavb diag dump enable %u, size %u", qavb_lsmgr->eavb_dump_enable, qavb_lsmgr->eavb_dump_size);
        if ((qavb_lsmgr->eavb_dump_enable) && (qavb_lsmgr->eavb_dump_size)) {
            ret = eavb_diag_dump_attach(qavb_lsmgr);
            if (ret) {
                EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "eavb diag dump attach fails, disable eavb dump");
                qavb_lsmgr->eavb_dump_enable = 0;
            }
        }
    }

    EavbExit
    return ret;
}




int eavb_rx_packets(struct eavb_lsmgr *qavb_lsmgr)
{
    int ret = 0;
    int fd = 0;
    u_int32_t len = 0;
    eavb_ioctl_buf_data_t qavb_buffer = {0};
    eavb_ioctl_receive_t req_receive = {0};
    eavb_ioctl_recv_done_t req_receive_done = {0};
    u_int64_t *raw_data = NULL;
    eavb_rx_entry* pentry = NULL;
    eavb_rx_status eavb_rx_state;
    eavb_signal *sig = &qavb_lsmgr->receive_thread.receive_sig;
    static int is_first_rx_pkt = 0;
    u_int32_t buf_ele_count = 0;
    int need_read = 0;
    struct timespec start = {0};
    struct timespec stop = {0};
    double sys_time_delta = 0.0;
    u_int64_t delta_time_ns;

    if (!qavb_lsmgr) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "qavb_lsmgr is NULL");
        return -1;
    }
    fd = qavb_lsmgr->fd;
    qavb_lsmgr->eavb_rx_total_process_cnt++;
    eavb_rx_state = qavb_lsmgr->eavb_rx_state;
    if (eavb_rx_state == EAVB_STATUS_RX_STOPPED) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "packets dropped for eavb rx state %u", qavb_lsmgr->eavb_rx_state);
        return -1;
    }
    do {
        if(!qavb_lsmgr->is_first_rx_read){
            qavb_lsmgr->is_first_rx_read = 1;
            EAVB_FE_RX_PRINTF(EAVB_VERBOSE_NOTICE, "eavb: start packets read...");
        }
        need_read = 0;
        qavb_buffer.hdr.payload_size = qavb_lsmgr->payload_size;
        qavb_buffer.pbuf = (__u64)qavb_lsmgr->eavb_addr;
        req_receive.hdr = qavb_lsmgr->hdr;
        req_receive.data = qavb_buffer;
        clock_gettime(CLOCK_MONOTONIC, &start);
        ret = ioctl(fd, EAVB_IOCTL_RECEIVE, &req_receive, sizeof(req_receive));
        clock_gettime(CLOCK_MONOTONIC, &stop);
        if (0 == ret) {
            len = req_receive.received;
            buf_ele_count = req_receive.data.hdr.buf_ele_count;
            qavb_lsmgr->buf_ele_count = buf_ele_count;
            if (len) {
                if ((eavb_rx_state == EAVB_STATUS_RX_PAUSING) || (eavb_rx_state == EAVB_STATUS_RX_PAUSED)) {
                    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "hdr %p: eavb rx paused!", &qavb_lsmgr->hdr);
                    break;
                }
                raw_data = (u_int64_t*)malloc(len);
                if (!raw_data) {
                    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "alloc memory failure, len %u", len);
                    break;
                }
                memset(raw_data, 0, len);
                memcpy(raw_data, qavb_lsmgr->eavb_addr, len);
                pentry = eavb_rx_entry_alloc(qavb_lsmgr);
                if (!pentry) {
                    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "alloc rx entry failure\n");
                    free(raw_data);
                    raw_data = NULL;
                    break;
                }
                pentry->elem.data = raw_data;
                pentry->elem.datalen = len;
#ifdef USE_GPTP
                pentry->elem.ptp_timestamp_ns = eavb_avtp_timestamp_ns();
#endif
                EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
                TAILQ_INSERT_TAIL(&qavb_lsmgr->eavb_rx_list, pentry, rx_elem);
                qavb_lsmgr->eavb_rx_pkts++;
                qavb_lsmgr->eavb_rx_total_len += len;
                EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);
                if ((qavb_lsmgr->eavb_dump_enable) && (qavb_lsmgr->eavb_dump_size)) {
                    eavb_stream_write(qavb_lsmgr, pentry->elem.data, pentry->elem.datalen);
                }
                EAVB_SIGNAL_SET(sig);

                /*KPI MARKER for the first rx packet*/
                if (!qavb_lsmgr->is_first_rx_pkt) {
                    qavb_lsmgr->is_first_rx_pkt = true;
                    if (qavb_lsmgr->mapping_type == PCM) {
                        EAVB_BOOTKPI_LOG("recv 1st pcm packet");
                    }
                    else {
                        EAVB_BOOTKPI_LOG("recv 1st pkt of unknown type");
                    }
                }
            }
            else {
                qavb_lsmgr->eavb_null_data_cnt++;
            }
        }else{
            sys_time_delta = (stop.tv_sec -start.tv_sec) * 1000 + (double)(stop.tv_nsec - start.tv_nsec) / (double) 1000000.0;
            EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "receive failure, hdr %p, ret %d, delta %f ms", &req_receive.hdr, ret, sys_time_delta);
        }
        if(buf_ele_count > qavb_lsmgr->payload_size){
            need_read = 1;
            delta_time_ns = diff_timespec(start, stop);
            sys_time_delta = (stop.tv_sec -start.tv_sec) * 1000 + (double)(stop.tv_nsec - start.tv_nsec) / (double) 1000000.0;
            if(delta_time_ns > EAVB_RECEIVE_500_MSEC){
                EAVB_FE_RX_PRINTF(EAVB_VERBOSE_WARNING, "eavb: more data need to read, received %u, buf_ele_count %u, delta %f ms", len, buf_ele_count, sys_time_delta);
            }
        }
    } while (need_read);

    req_receive_done.hdr = qavb_lsmgr->hdr;
    req_receive_done.data = qavb_buffer;
    ret = ioctl(fd, EAVB_IOCTL_RECV_DONE, &req_receive_done, sizeof(req_receive_done));
    if (ret) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "receive done failure, hdr %p, ret %d", &req_receive_done.hdr, ret);
    }
    else {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_DEBUG, "%s, hdr %p, ret %d\n", __func__, &req_receive_done.hdr, ret);
    }

    if (eavb_rx_state == EAVB_STATUS_RX_STOPPING) {
        qavb_lsmgr->eavb_rx_state = EAVB_STATUS_RX_STOPPED;
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb rx stopped, qavb_lsmgr %p", qavb_lsmgr);
    }
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_DEBUG, "line %d ret %d, pbuf 0x%llx, received: %d, buf_ele_count %u", __LINE__, ret, qavb_buffer.pbuf, req_receive.received, buf_ele_count);

    return len;
}

/**
 * @brief
 *
 * eavb_rx_thread
 *
 * This Function is receive thread
 *
 * @param [in] context: Pointer to eavb lsmgr context
 *
 * @return
 *
 *
 */
void *eavb_rx_thread(void *context)
{
    struct eavb_lsmgr *qavb_lsmgr = (struct eavb_lsmgr*)context;
    int i, ret, len = 0;
    struct epoll_event *events;
    int epfd = qavb_lsmgr->receive_thread.epfd;
    eavb_signal *sig = &qavb_lsmgr->receive_thread.close_sig;
    eavb_signal *stream_connect_sig = &qavb_lsmgr->receive_thread.stream_connect_sig;
    struct timespec waittime;
    int nfds = -1;
    u_int64_t evt;

    EavbEntry
    events = malloc(sizeof(struct epoll_event) * MAX_EVENTS_SIZE);
    if (!events) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "alloc event failure.");
        return NULL;
    }

    EAVB_LOCK(&stream_connect_sig->eavb_signal_lock);
    ret = pthread_cond_wait(&stream_connect_sig->eavb_signal_cond, &stream_connect_sig->eavb_signal_lock);
    if (ret != 0) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_WARNING, "wait for qavb stream connection failed: %s", strerror(ret));
    } else {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_NOTICE, "qavb stream connection ready");
    }
    EAVB_UNLOCK(&stream_connect_sig->eavb_signal_lock);

    qavb_lsmgr->receive_thread.thread_started = 1;
    for (;;) {
        nfds = epoll_wait(epfd, events, MAX_EVENTS_SIZE, 1000);
        for (i = 0; i < nfds; i++) {
            int fd = events[i].data.fd;
            if (events[i].events & EPOLLIN) {
                EAVB_FE_RX_PRINTF(EAVB_VERBOSE_DEBUG, "got event from fd %d", events[i].data.fd);
                ret = read(fd, &evt, sizeof(evt));
                if (ret < 0) {
                    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "fail to read fd %d", events[i].data.fd);
                    continue;
                }
                if (evt == EAVB_EVT_THREAD_CLOSE) {
                    close(events[i].data.fd);
                    if ((!qavb_lsmgr->payload_size) && (!qavb_lsmgr->eavb_addr)) {
                        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "close eavb rx thread");
                        goto exit;
                    }
                }
                else if ((evt == EAVB_EVT_TIMER) || (evt == EAVB_EVT_RX)){
                      close(fd);
                    if ((qavb_lsmgr->payload_size) && (qavb_lsmgr->eavb_addr)) {
                        if (qavb_lsmgr->eavb_rx_evt_fd_cnt){
                            qavb_lsmgr->eavb_rx_evt_fd_cnt--;
                        }
                        len = eavb_rx_packets(qavb_lsmgr);
                        sem_post(&qavb_lsmgr->receive_thread.dispatch_worker.done_sem);
                    }
                }
                else {
                    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "unknown event %lu on fd %d", evt, fd);
                    close(fd);
                }
            }

            else {
                EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "unexpected event: fd %d, events 0x%08x", events[i].data.fd, events[i].events);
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





int eavb_rx_entry_attach(struct eavb_lsmgr* qavb_lsmgr)
{
    int ret = 0;
    int epfd = -1;
    struct itimerspec its = {0};
    struct sched_param schedp;
    pthread_attr_t attr;
    int policy = SCHED_FIFO;
    int prio = 1;
    EavbEntry

    if(!qavb_lsmgr)
        return -1;

    signal_init(&qavb_lsmgr->receive_thread.stream_connect_sig);
    signal_init(&qavb_lsmgr->receive_thread.receive_sig);
    signal_init(&qavb_lsmgr->receive_thread.close_sig);

    epfd = epoll_create1(EPOLL_CLOEXEC);
    if(epfd == -1){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "epoll_create1 tfd got failure");
        return -1;
    }
    qavb_lsmgr->receive_thread.epfd = epfd;
    ret = eavb_rx_dispatch_create(qavb_lsmgr);
    if (ret){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "eavb rx dispatch create failure");
        return -1;
    }
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb rx entry epfd %d", epfd);

    /*create RT thread*/
    pthread_attr_init(&attr);
    memset(&schedp, 0, sizeof(schedp));
    ret =  pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    if(ret != 0){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "pthread_attr_setinheritsched error: %d", ret);
        goto error;
    }
    ret = pthread_attr_setschedpolicy(&attr, policy);
    if(ret){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "pthread_attr_setschedpolicy error: %d", ret);
    }
    schedp.sched_priority = prio;
    ret = pthread_attr_setschedparam(&attr, &schedp);
    if(ret){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "pthread_attr_setschedparam error: %d", ret);
    }
    ret = pthread_create(&qavb_lsmgr->receive_thread.thread_id, &attr, eavb_rx_thread, (void *)qavb_lsmgr);
    if(ret != 0){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "create eavb rx thread failure, ret %d", ret);
        goto error;
    }

    EavbExit
    return 0;
error:
    signal_deinit(&qavb_lsmgr->receive_thread.stream_connect_sig);
    signal_deinit(&qavb_lsmgr->receive_thread.receive_sig);
    signal_deinit(&qavb_lsmgr->receive_thread.close_sig);
    close(qavb_lsmgr->receive_thread.tfd);
    close(epfd);
    return -1;
}




void eavb_rx_entry_detach(struct eavb_lsmgr* qavb_lsmgr)
{
    int ret = 0;
    pthread_t thread_id;
    struct timespec waittime;
    long nsec = 0;
    int msec = 4;
    eavb_signal *sig = NULL;
    int epfd = 0;
    EavbEntry

    if(!qavb_lsmgr)
        return;
    sig = &qavb_lsmgr->receive_thread.close_sig;
    epfd = qavb_lsmgr->receive_thread.epfd;
    eavb_rx_dispatch_terminate(qavb_lsmgr);
    clock_gettime(CLOCK_MONOTONIC, &waittime);
    timespec_add_us(&waittime, 8000);
    eavb_event_send(epfd, EAVB_EVT_THREAD_CLOSE);
    EAVB_LOCK(&sig->eavb_signal_lock);
    ret = pthread_cond_timedwait(&sig->eavb_signal_cond, &sig->eavb_signal_lock, &waittime);
    if (ret == ETIMEDOUT) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_WARNING, "rx thread close timeout");
        msleep(8);
    }else{
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_NOTICE, "rx thread close");
    }
    EAVB_UNLOCK(&sig->eavb_signal_lock);
    qavb_lsmgr->receive_thread.thread_started = 0;
    thread_id = qavb_lsmgr->receive_thread.thread_id;
    if(thread_id != 0){
#ifdef ANDROID
        pthread_kill(thread_id, 0);
#else
        pthread_cancel(thread_id);
#endif
    }
    signal_deinit(&qavb_lsmgr->receive_thread.stream_connect_sig);
    signal_deinit(&qavb_lsmgr->receive_thread.receive_sig);
    signal_deinit(sig);
    close(epfd);
    EavbExit
}




eavb_rx_entry* eavb_rx_entry_alloc(struct eavb_lsmgr* qavb_lsmgr)
{
    eavb_rx_union * p_union = NULL;

    EAVB_LOCK(&qavb_lsmgr->rx_pool.rx_pool_lock);
    if(qavb_lsmgr->rx_pool.free_entry_list){
        p_union = qavb_lsmgr->rx_pool.free_entry_list;
        qavb_lsmgr->rx_pool.free_entry_list =
           qavb_lsmgr->rx_pool.free_entry_list->next;
    }
    EAVB_UNLOCK(&qavb_lsmgr->rx_pool.rx_pool_lock);

    if(p_union == NULL){
        p_union = (eavb_rx_union*)malloc(sizeof(*p_union));
    }

    if(p_union){
        memset(p_union, 0, sizeof(*p_union));
    }
    return (eavb_rx_entry *)p_union;
}




void eavb_rx_entry_free(struct eavb_lsmgr* qavb_lsmgr, eavb_rx_entry * rx_entry)
{
    eavb_rx_union * p_union = (eavb_rx_union *)rx_entry;
    EAVB_LOCK(&qavb_lsmgr->rx_pool.rx_pool_lock);
    p_union->next = qavb_lsmgr->rx_pool.free_entry_list;
    qavb_lsmgr->rx_pool.free_entry_list = p_union;
    EAVB_UNLOCK(&qavb_lsmgr->rx_pool.rx_pool_lock);
    return;
}


/**
 * @brief
 *
 * eavb_stream_mgr_init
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
void eavb_stream_mgr_init(int fd, char* cfgfilepath, qavb_handler* hdr)
{
    int epfd = -1;
    int ret = 0;
    u_int32_t i, j = 0;
    struct eavb_lsmgr *qavb_lsmgr = NULL;
    eavb_rx_union* p_union, *p_next = NULL;
    int found = 0;

    EavbEntry
#ifdef USE_GPTP
    eavb_gptp_init();
#endif
    EAVB_LOCK(&qavb_stream_mgr_mutex);
    for(j=0; j< EAVB_MAX_STREAM_COUNT; j++) {
        if(qavb_stream_mgr[j] == 0){
            found = 1;
            break;
        }
    }
    if(!found){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "error: max stream number is %d", EAVB_MAX_STREAM_COUNT);
        EAVB_UNLOCK(&qavb_stream_mgr_mutex);
        return;
    }
    qavb_lsmgr = malloc(sizeof(*qavb_lsmgr));
    if(!qavb_lsmgr){
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "alloc eavb_lsmgr failure.");
        EAVB_UNLOCK(&qavb_stream_mgr_mutex);
        return;
    }
    memset(qavb_lsmgr, 0, sizeof(struct eavb_lsmgr));
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "qavb_lsmgr %p added", qavb_lsmgr);
    qavb_stream_mgr[j] = qavb_lsmgr;
    EAVB_UNLOCK(&qavb_stream_mgr_mutex);

    qavb_lsmgr->hdr = *hdr;
    qavb_lsmgr->fd = fd;

    eavb_diag_read_config(qavb_lsmgr, cfgfilepath);

    eavb_rx_stat_monitor_attach(qavb_lsmgr);
    EAVB_LOCK_INIT(&qavb_lsmgr->eavb_rx_queue_lock);
    EAVB_LOCK_INIT(&qavb_lsmgr->rx_pool.rx_pool_lock);
    TAILQ_INIT(&qavb_lsmgr->eavb_rx_list);

    /*alloc rx pool*/
    for(i = 0; i < EAVB_RX_POOL_INIT_SIZE; i++){
        p_union = (eavb_rx_union *)malloc(sizeof(*p_union));
        if(!p_union){
            EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "fail to alloc %lu length.", sizeof(*p_union));
            break;
        }
        memset(p_union, 0, sizeof(*p_union));
        eavb_rx_entry_free(qavb_lsmgr, &p_union->rx_entry);
    }

    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "eavb diag init successfully, qavb_lsmgr %p, streamCtx 0x%08llx, monitor epfd %d", \
                 qavb_lsmgr, qavb_lsmgr->hdr.streamCtx, qavb_lsmgr->monitor_thread.epfd);

    EavbExit
    return;
}


/**
 * @brief
 *
 * eavb_stream_mgr_deinit
 *
 * This Function free eavb_rx_list, destroy eavb diagnose thread and close the dump file
 *
 * @param [in] hdr: Pointer to stream context
 *
 * @return
 *
 *
 */
void eavb_stream_mgr_deinit(qavb_handler* hdr)
{
    struct eavb_lsmgr *qavb_lsmgr = NULL;
    int i, found = 0;

    EavbEntry
    EAVB_LOCK(&qavb_stream_mgr_mutex);
    for (i = 0; i < EAVB_MAX_STREAM_COUNT; i++) {
        qavb_lsmgr = qavb_stream_mgr[i];
        if (qavb_lsmgr) {
            if (qavb_lsmgr->hdr.streamCtx == hdr->streamCtx) {
                found = 1;
                break;
            }
        }
    }
    if (!found) {
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_ERROR, "not fond, qavb_lsmgr %p, streamCtx 0x%08llx", qavb_lsmgr, hdr->streamCtx);
        EAVB_UNLOCK(&qavb_stream_mgr_mutex);
        return;
    }
    EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "qavb_lsmgr %p removed", qavb_stream_mgr[i]);
    qavb_stream_mgr[i] = 0;
    EAVB_UNLOCK(&qavb_stream_mgr_mutex);

    eavb_rx_stat_monitor_detach(qavb_lsmgr);

    if (qavb_lsmgr->eavb_addr) {
        munmap(qavb_lsmgr->eavb_addr, qavb_lsmgr->payload_size);
        EAVB_FE_RX_PRINTF(EAVB_VERBOSE_INFO, "mumap eavb_addr %p successfully", qavb_lsmgr->eavb_addr);
        qavb_lsmgr->eavb_addr = 0;
        qavb_lsmgr->payload_size = 0;
    }
    /*free eavb rx list*/
    eavb_rx_union* p_union_p = NULL, * p_next_p = NULL;
    EAVB_LOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    if (!TAILQ_EMPTY(&qavb_lsmgr->eavb_rx_list)) {
        eavb_rx_entry* p_entry = NULL, * tmp = NULL;
        TAILQ_FOREACH_WALK(p_entry, &qavb_lsmgr->eavb_rx_list, rx_elem, tmp) {
            TAILQ_REMOVE(&qavb_lsmgr->eavb_rx_list, p_entry, rx_elem);
            if ((p_entry->elem.data) && (p_entry->elem.datalen)) {
                free(p_entry->elem.data);
                p_entry->elem.data = NULL;
                p_entry->elem.datalen = 0;
                p_entry->elem.ptp_timestamp_ns = 0;
            }
            eavb_rx_entry_free(qavb_lsmgr, p_entry);
        }
    }
    EAVB_UNLOCK(&qavb_lsmgr->eavb_rx_queue_lock);
    EAVB_DESTROY(&qavb_lsmgr->eavb_rx_queue_lock);

    /*destroy eavb rx pool*/
    EAVB_LOCK(&qavb_lsmgr->rx_pool.rx_pool_lock);
    p_union_p = qavb_lsmgr->rx_pool.free_entry_list;
    while (p_union_p) {
        p_next_p = p_union_p->next;
        free(p_union_p);
        p_union_p = p_next_p;
    }
    qavb_lsmgr->rx_pool.free_entry_list = NULL;
    EAVB_UNLOCK(&qavb_lsmgr->rx_pool.rx_pool_lock);
    EAVB_DESTROY(&qavb_lsmgr->rx_pool.rx_pool_lock);

    if (qavb_lsmgr->mapping_type == PCM) {
        eavb_rx_entry_detach(qavb_lsmgr);
    }
    if ((qavb_lsmgr->mapping_type == MPEG2TS) || (qavb_lsmgr->mapping_type == H264)) {
        if ((qavb_lsmgr->eavb_dump_enable) && (qavb_lsmgr->eavb_dump_size)) {
            eavb_diag_dump_detach(qavb_lsmgr);
        }
    }

    /*close dump file*/
    if ((qavb_lsmgr->eavb_dump_enable) && (qavb_lsmgr->eavb_dump_size))
        fclose(qavb_lsmgr->file_info.fp);

    free(qavb_lsmgr);
    qavb_lsmgr = NULL;
#ifdef USE_GPTP
    eavb_gptp_deinit();
#endif
    EavbExit
    return;
}
