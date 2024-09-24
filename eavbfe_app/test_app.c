/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <sched.h>
#include <math.h>
#include <pthread.h>
#include <sys/stat.h>
#include <signal.h>
#include <fcntl.h>

#include <sys/types.h>
#include <sys/ioctl.h>

#include <stdint.h>
#include <sys/mman.h>
#include <unistd.h>

#include <qavblib.h>
#include <eavb_shared.h>
#include <eavb_log.h>


#ifndef false
typedef enum { false = 0, true = 1 } bool;
#endif

#if /* Supported Compilers */ \
    defined(__ARMCC_VERSION) || \
    defined(__GNUC__)

/* If we're hosted, fall back to the system's stdint.h, which might have
 * dditional definitions.
 */

#include "stdint.h"

#else /* Unsupported Compilers */

/* The following definitions are the same accross platforms.  This first
 * group are the sanctioned types.
 */

typedef unsigned long long uint64_t;  /* Unsigned 64 bit value */
typedef unsigned long int  uint32_t;  /* Unsigned 32 bit value */
typedef unsigned short     uint16_t;  /* Unsigned 16 bit value */
typedef unsigned char      uint8_t;   /* Unsigned 8  bit value */

typedef signed long long   int64_t;   /* Signed 64 bit value */
typedef signed long int    int32_t;   /* Signed 32 bit value */
typedef signed short       int16_t;   /* Signed 16 bit value */
typedef signed char        int8_t;    /* Signed 8  bit value */

#endif /* Supported Compilers */

static int keepRunning = 1;
#define VIRTIO_EAVB_DEV         "/dev/virt-eavb"


static void sigint_handler(int signum)
{
    printf("\n\ngot SIGINT\n\n\n\n");
    printf("catch signal %d\n", signum);

    if (!keepRunning) {
        return;
    }

    if (signum == SIGINT) {
        keepRunning = 0;
        sleep(2);
    } else if (signum == SIGUSR1) {
        printf("Waking up streaming thread");
    } else {
        printf("Unexpected signal %d", signum);
    }
}

static void send_file(int fd, qavb_handler *hdr, qavb_stream_info *info,
                      char* filePath)
{
    FILE *fp = NULL;
    uint32_t data_size = info->max_payload;
    uint32_t pkts_per_wake = 10 * info->pkts_per_wake;
    uint8_t *buff = NULL;
    int err = 0;
    uint32_t bytesToRead = 0;
    uint32_t bytesRead = 0;
    int dataSent = 0;
    uint32_t total_data_sent = 0;
    uint64_t currentTime;
    uint64_t lastWakeupTime = 0;
    struct timespec ts;
    qavb_buf qavb_buffer;
    uint32_t wakeup_us = 10 * info->wakeup_period_us;
    printf("qavb application: pkt data size is %u, packets per wakeup %u \n",
           data_size, pkts_per_wake);
    bytesToRead =  data_size;
    fp = (filePath == NULL) ? NULL : fopen(filePath, "rb");

    if (fp == NULL) {
        printf("qavb application: could not open file to send\n");
        return;
    }

    printf("debug: %s(%d) max_buffer_size %u\n", __func__, __LINE__,
           info->max_buffer_size);
    uint32_t buf_len = data_size * pkts_per_wake ;
    buff = (uint8_t*)mmap(NULL, buf_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (buff == MAP_FAILED) {
        printf("debug: mmap failed %s(%d)\n", __func__, __LINE__);
        goto cleanup;
    }

    if (NULL == buff) {
        goto cleanup;
    }

    memset(&qavb_buffer, 0, sizeof(qavb_buffer));
    qavb_buffer.pbuf = (typeof(qavb_buffer.pbuf))buff;
    err = qavb_connect_stream(fd, hdr);

    if (err) {
        goto cleanup;
    }

    sleep(3);
    int counter = 1;

    while (keepRunning) {
        currentTime = 1000000000LL;

        if (clock_gettime( CLOCK_MONOTONIC, &ts) == -1 ) {
            printf("qavb_app: ERROR clock_gettime failure\n" );
            return;
        }

        currentTime = currentTime * (uint64_t)ts.tv_sec; // sec to nsec conversion
        currentTime = currentTime + (uint64_t)ts.tv_nsec; // add nsec

        if (lastWakeupTime == 0) {
            lastWakeupTime = currentTime - ((uint64_t)wakeup_us * 1000LL);
        }

        uint64_t passed_time_ns = currentTime - lastWakeupTime;

        if (passed_time_ns > ((uint64_t)wakeup_us * 1000LL) * 2) {
            passed_time_ns = ((uint64_t)wakeup_us * 1000LL) * 2;
            lastWakeupTime = currentTime - passed_time_ns;
        }

        int num_pkts = (int)ceil(((((double)passed_time_ns / ((double)wakeup_us *
                                    1000.0))) * (double)pkts_per_wake));
        bytesToRead = num_pkts * data_size;
        memset(&qavb_buffer.hdr, 0, sizeof(qavb_buffer.hdr));

        if (bytesToRead > buf_len) {
            bytesToRead = buf_len;
        }

        if (fp) {
            bytesRead = fread(buff, 1, bytesToRead, fp);

            //printf("debug: %s(%d) bytesRead =%d\n", __func__, __LINE__, bytesRead);
            if (bytesRead == 0) {
                // end of file reached mark to stop
                sleep(6);
                keepRunning = 0;
                break;
            } else if (bytesRead < bytesToRead) {
                qavb_buffer.hdr.flag_end_of_file = 1;
                qavb_buffer.hdr.flag_end_of_frame = 1;
            }
        } else {
            bytesRead = bytesToRead;
        }

        //printf("qavb application: sending %d data\n", bytesRead);
        qavb_buffer.hdr.payload_size = bytesRead;

        if (info->mapping_type == PCM) {
            if (++counter > 5) {
                //event = (event + 1) % 5;
                counter = 1;
            }

            qavb_buffer.hdr.event = counter;
            //printf("qavb application: PCM evt %d \n", qavb_buffer.hdr.event);
        } else if (info->mapping_type == H264 || info->mapping_type == MJPEG) {
            if (++counter > 5) {
                //event = (event + 1) % 5;
                counter = 1;
                qavb_buffer.hdr.flag_end_of_frame = 1;
                //printf("qavb application: Video Compressed end of frame pkt %d pkt size %d\n", qavb_buffer.hdr.flag_end_of_frame, qavb_buffer.hdr.payload_size);
            }
        }

        //send packet by eavb_devices.
        dataSent = qavb_transmit(fd, hdr, &qavb_buffer);

        if (dataSent < 0) {
            printf("qavb_app: qavb_transmit error %d\n", dataSent);
            break;
        }

        //printf("qavb application: sent %d data\n", dataSent);
        total_data_sent += dataSent;

        if (dataSent == 0) {
            printf("qavb application: Warning failed to send data\n");
        }

        lastWakeupTime = currentTime;
    }

    printf("qavb application: total sent %u data\n", total_data_sent);
    printf("qavb_app: listener app exiting... \n");
    // Done transmitting file
    sleep(1); // give some time for all packets to be sent
cleanup:

    if (fp) {
        fclose(fp);
    }

    return;
}

void receive_file(int fd, qavb_handler *hdr, qavb_stream_info *info,
                  char* filePath)
{
    FILE *fp = NULL;
    struct timespec ntime;
    uint32_t data_size = info->max_payload;
    uint32_t pkts_per_wake = info->pkts_per_wake;
    uint32_t wakeup_us = 3 * info->wakeup_period_us;
    uint8_t *buff = NULL;
    ntime.tv_sec = (wakeup_us / 1000000LL);
    ntime.tv_nsec = (wakeup_us % 1000000LL);
    int err = 0;
    int received = 0;
    uint32_t total_data_received = 0;
    qavb_buf qavb_buffer = {0};
    printf("qavb application: pkt data size is %u packets per wakeup %u \n",
           data_size, pkts_per_wake);

    if (filePath != NULL) {
        printf("qavb application: opening file '%s' for output ", filePath);
        fp = fopen(filePath, "wb");

        if (fp == NULL) {
            printf("ERROR qavb application: could not open file %s to send", filePath);
            return;
        }
    }

    buff = (uint8_t*)mmap(NULL, info->max_buffer_size * pkts_per_wake,
                          PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (NULL == buff) {
        goto cleanup;
    }

    qavb_buffer.pbuf = (typeof(qavb_buffer.pbuf))buff;
    err = qavb_connect_stream(fd, hdr);

    if (err) {
        goto cleanup;
    }

    while (keepRunning) {
        for (uint32_t i = 0; i < pkts_per_wake; i++) {
            qavb_buffer.hdr.payload_size = info->max_buffer_size * pkts_per_wake;
            received = qavb_receive(fd, hdr, &qavb_buffer);

            if (received < 0) {
                printf("qavb_app: qavb_receive error %d\n", received);
                break;
            }

            if (received > 0) {
                //printf("qavb_app: Received %d bytes\n", received);
                if (fp) {
                    fwrite((void *)qavb_buffer.pbuf, 1, received, fp);
                }

                if (qavb_buffer.hdr.flag_end_of_frame) {
                    printf("qavb_app: Received end of frame %u data\n",
                           qavb_buffer.hdr.payload_size);
                } else if (qavb_buffer.hdr.flag_end_of_frame == 0) {
                    //printf("qavb_app: NO end of frame \n");
                } else if (qavb_buffer.hdr.event != 0) {
                    //printf("qavb_app: Received audio event %d \n", qavb_buffer.hdr.event);
                }

                total_data_received += received;
                //printf("qavb application: total received %d data\n", total_data_received);
            } else {
                //printf("WARNING: qavb_app: Received %d bytes\n", received);
            }
        }
    }

    printf("qavb application: total received %u data\n", total_data_received);
    printf("qavb_app: listener app exiting... \n");
cleanup:

    if (fp) {
        fclose(fp);
    }

    return;
}

int main(int argc, char * argv[])
{
    int err;

    if ((argc != 3) && (argc != 2) && (argc != 4)) {
        printf("qavb application: usage:\n ");
        printf("    qavbp configfile [file R/W] \n");
        printf("  example: \n");
        printf("    qavbp talkerH264.ini movie.avi \n");
        exit(0);
    }

    // Setup signal handler. Catch SIGINT and shutdown cleanly
    struct sigaction sa;
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; // not SA_RESTART
    sigaction(SIGINT, &sa, NULL);
    char *configfile = argv[1];
    char *streamfile = (argc < 3) ? NULL : argv[2];
    qavb_stream_info streamInfo;
    qavb_handler qhdr;
    printf("qavb application: creating stream ...\n");
    int eavb_fd = open(VIRTIO_EAVB_DEV, O_RDWR);

    if (eavb_fd < 0) {
        printf("qavb application: Failed to open device %s \n", VIRTIO_EAVB_DEV);
        exit(0);
    }

    if (configfile == NULL) {
        printf("qavb application: -NOTICE- no output file specified, data will be discarded\n");
        exit(0);
    }

    err = qavb_create_stream_remote(eavb_fd, configfile, &qhdr);
    printf("qavb application: remote file\n");

    if (err != 0 || (qhdr.streamCtx == 0)) {
        printf("qavb application: Failed to create stream, error = %d\n", err);
        goto cleanup;
    }

    printf("qavb application: get stream info ... \n");
    err = qavb_get_stream_info(eavb_fd, &qhdr, &streamInfo);

    if (err != 0) {
        printf("qavb application: Failed to get stream info, error = %d\n", err);
        goto cleanup;
    }

    if (streamfile == NULL) {
        printf("qavb application: Input Stream file is NULL\n");
        goto cleanup;
    }

    if (streamInfo.role == AVB_ROLE_TALKER) {
        printf("qavb application: entering talker\n");
        printf("qavb application: input stream file:%s\n", streamfile);
        send_file(eavb_fd, &qhdr, &streamInfo, streamfile);
    } else { // Listener
        printf("qavb application: entering listener\n");
        printf("qavb application: output file:%s\n", streamfile);
        receive_file(eavb_fd, &qhdr, &streamInfo, streamfile);
    }

    printf("qavb application: closing stream ... \n");
cleanup:

    if (qhdr.streamCtx) {
        printf("qavb application: disconnecting stream... \n");
        qavb_disconnect_stream(eavb_fd, &qhdr);
        sleep(1);
        qavb_destroy_stream(eavb_fd, &qhdr);
        qhdr.streamCtx = 0;//NULL;
    }

    printf("qavb_app: Exited \n");
    return 0;
}
