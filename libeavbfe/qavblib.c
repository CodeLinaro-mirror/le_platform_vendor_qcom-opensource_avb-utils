/* Copyright (c) 2021 The Linux Foundation. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
    * Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.
    * Redistributions in binary form must reproduce the above
      copyright notice, this list of conditions and the following
      disclaimer in the documentation and/or other materials provided
      with the distribution.
    * Neither the name of The Linux Foundation nor the names of its
      contributors may be used to endorse or promote products derived
      from this software without specific prior written permission.

 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 * IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
 /*
    Changes from Qualcomm Innovation Center are provided under the following license:

Copyright (c) 2021, 2023 Qualcomm Innovation Center, Inc. All rights reserved.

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

#include  <stdlib.h>
#include  <string.h>
#include <stdio.h>
#include <time.h>
#include <sched.h>
#include <math.h>
#include <pthread.h>
#include <sys/stat.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include "qavblib.h"
#include "eavb_listener.h"


int qavb_create_stream_remote(int fd, char* cfgfilepath, qavb_handler* hdr)
{
    int ret = 0;
    eavb_ioctl_create_stream_with_path_t req;
    struct eavb_diag* qavb_diag = NULL;
    EavbEntry
    memset(&req, 0, sizeof(req));
    memcpy(req.path, cfgfilepath, strlen(cfgfilepath) + 1);

    ret = ioctl(fd, EAVB_IOCTL_CREATE_STREAM_WITH_PATH, &req, sizeof(req));
    *hdr = req.hdr;
    if (ret){
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "create stream failure, cfg %s, hdr 0x%08x, ret %d", cfgfilepath, req.hdr, ret);
    }
    else{
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "cfg %s, hdr 0x%08x, ret %d", cfgfilepath, req.hdr, ret);
    }

    if (!ret){
#ifdef FT_USECASE
        eavb_file_stream_init(fd, hdr);
#else
        eavb_stream_mgr_init(fd, cfgfilepath, hdr);
#endif
    }

    EavbExit
    return ret;
}


int qavb_destroy_stream(int fd, qavb_handler* hdr)
{
    int ret = 0;
    eavb_ioctl_destroy_stream_t req = {
        .hdr = *hdr,
    };
    EavbEntry
        ret = ioctl(fd, EAVB_IOCTL_DESTROY_STREAM, &req, sizeof(req));
    if (ret){
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "destroy stream failure, hdr 0x%08x, ret %d", req.hdr, ret);
    }
    else{
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "%s: hdr 0x%08x, ret %d", __func__, req.hdr, ret);
    }
#ifdef FT_USECASE
    eavb_file_stream_deinit();
#else
    eavb_stream_mgr_deinit(hdr);
#endif

    EavbExit
    return ret;
}


int qavb_get_stream_info(int fd, qavb_handler* hdr, qavb_stream_info* info)
{
    int ret = 0;
    eavb_ioctl_get_stream_info_t req = {
        .hdr = *hdr,
    };
    EavbEntry
    ret = ioctl(fd, EAVB_IOCTL_GET_STREAM_INFO, &req, sizeof(req));
    *info = req.info;
    if (ret){
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "get stream info failure, hdr 0x%08x, ret %d", req.hdr, ret);
    }
    else{
#ifdef FT_USECASE
        ret = eavb_get_file_stream_info(fd, hdr, info);
#else
        ret = eavb_get_stream_info(fd, hdr, info);
#endif
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "%s: hdr 0x%08x, ret %d", __func__, req.hdr, ret);
    }
    EavbExit
    return ret;
}


int qavb_connect_stream(int fd, qavb_handler* hdr)
{
    int ret = 0;
    eavb_ioctl_connect_stream_t req = {
        .hdr = *hdr,
    };
    EavbEntry
    ret = ioctl(fd, EAVB_IOCTL_CONNECT_STREAM, &req, sizeof(req));
    if (ret){
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "connct stream failure, hdr 0x%08x, ret %d", req.hdr, ret);
    }
#ifndef FT_USECASE
    else{
        eavb_connect_stream(fd, hdr);
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "%s, hdr 0x%08x, ret %d", __func__, req.hdr, ret);
    }
#endif
    EavbExit
    return ret;
}


int qavb_disconnect_stream(int fd, qavb_handler* hdr)
{
    int ret = 0;
    eavb_ioctl_disconnect_stream_t req = {
        .hdr = *hdr,
    };
    EavbEntry

    eavb_receive_stop(fd, hdr);

    ret = ioctl(fd, EAVB_IOCTL_DISCONNECT_STREAM, &req, sizeof(req));
    if (ret){
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "disconnct stream failure, hdr 0x%08x, ret %d", req.hdr, ret);
    }
    else{
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_INFO, "%s, hdr 0x%08x, ret %d", __func__, req.hdr, ret);
    }
    EavbExit
    return ret;
}


int qavb_transmit(int fd, qavb_handler* hdr, qavb_buf* buff)
{
    int ret = 0;
    eavb_ioctl_transmit_t req = {
        .hdr = *hdr,
        .data = *buff,
    };
    ret = ioctl(fd, EAVB_IOCTL_TRANSMIT, &req, sizeof(req));
    if (0 == ret) {
        ret = req.written;
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_DEBUG, "%s, hdr 0x%08x, send len %d", __func__, req.hdr, req.written);
    }
    else {
        EAVB_FE_LIB_PRINTF(EAVB_VERBOSE_ERROR, "qavb_transmit stream failure, hdr 0x%08x, ret %d", req.hdr, ret);
    }
    return ret;

}


int qavb_receive(int fd, qavb_handler* hdr, qavb_buf* buff)
{
    int ret = 0;

    if (NULL == buff)
        return -1;
    if (NULL == hdr)
        return -1;
#ifdef FT_USECASE
    ret = eavb_file_stream_receive(fd, hdr, buff);
#else
    ret = eavb_receive(fd, hdr, buff);
#endif
    return ret;
}


int qavb_receive_done(int fd, qavb_handler* hdr, qavb_buf* buff)
{
    int ret = 0;

    if (NULL == buff)
        return -1;
    if (NULL == hdr)
        return -1;

    ret = eavb_receive_done_ioctl(fd, hdr, buff);
    return ret;
}


int qavb_receive_pause(int fd, qavb_handler* hdr)
{
    int ret = 0;
    EavbEntry
    if (NULL == hdr)
        return -1;

    ret = eavb_receive_pause(fd, hdr);
    EavbExit
    return ret;
}


int qavb_receive_unpause(int fd, qavb_handler* hdr)
{
    int ret = 0;
    EavbEntry
    if (NULL == hdr)
        return -1;

    ret = eavb_receive_unpause(fd, hdr);
    EavbExit
    return ret;
}
