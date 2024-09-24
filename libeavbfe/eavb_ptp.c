/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include "eavb_internal.h"
#include <dlfcn.h>

#ifdef USE_GPTP

void *libgptp_handle = NULL;
bool (*gptpGetCurPtpTime)(uint64_t *) = NULL;
bool (*gptpInit)(void) = NULL;
bool (*gptpDeinit)(void) = NULL;
eavb_ptp_status gptpStatus = EAVB_PTP_INIT_STATE;
char ts_buf[MAX_STR_PTP_TIMESTAMP_LEN] = {0};


u_int64_t eavb_avtp_timestamp_ns(void)
{
    u_int64_t ts_ns = 0;

    if (gptpStatus != EAVB_PTP_INIT_SUCCESS){
        return 0;
    }

    if (*gptpGetCurPtpTime) {
        (*gptpGetCurPtpTime)(&ts_ns);
    }else{
        EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "invalid gptpGetCurPtpTime handler");
    }

    return ts_ns;
}




char* eavb_get_cur_ptp_time(void)
{
    u_int64_t ts_ns = 0;

    memset(ts_buf, 0, MAX_STR_PTP_TIMESTAMP_LEN);
    if (gptpStatus != EAVB_PTP_INIT_SUCCESS)
        goto exit;
    if (*gptpGetCurPtpTime) {
        if ((*gptpGetCurPtpTime)(&ts_ns))
            if (ts_ns) {
                snprintf(ts_buf, MAX_STR_PTP_TIMESTAMP_LEN, "%lu.%09lu", ts_ns / 1000000000, ts_ns % 1000000000);
            }
    }
exit:
    return ts_buf;
}




int eavb_gptp_init(void)
{
    bool ret = 0;
    char* error = NULL;
    EavbEntry
        if (gptpStatus != EAVB_PTP_INIT_STATE) {
            EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "invalid gptp status %u", gptpStatus);
            return 0;
        }

    libgptp_handle = dlopen("libgptp.so", RTLD_LAZY);
    if (!libgptp_handle) {
        EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "fail to load libgptp.so");
        return -1;
    }
    //reset errors
    dlerror();

    gptpInit = (bool(*)(void))dlsym(libgptp_handle, "gptpInit");
    error = dlerror();
    if (error != NULL) {
        EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "fail to load symbol: gptpInit");
        goto exit;
    }

    if (gptpInit == NULL) {
        EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "fail to init: gptpInit");
        goto exit;
    }

    if (*gptpInit == NULL) {
        goto exit;
    }

    gptpDeinit = (bool(*)(void))dlsym(libgptp_handle, "gptpDeinit");
    error = dlerror();
    if (error != NULL) {
        EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "fail to load symbol: gptpDeinit");
        goto exit;
    }

    gptpGetCurPtpTime = (bool(*)(uint64_t*))dlsym(libgptp_handle, "gptpGetCurPtpTime");
    error = dlerror();
    if (error != NULL) {
        EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "fail to load symbol: gptpGetCurPtpTime");
        goto exit;
    }

    ret = (*gptpInit)();
    if (ret == false) {
        EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "fail to init gptp");
        goto exit;
    }
    gptpStatus = EAVB_PTP_INIT_SUCCESS;
    EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_NOTICE, "gptp init successfully, ptp time %s", eavb_get_cur_ptp_time());
    EavbExit
        return 0;
exit:
    gptpStatus = EAVB_PTP_INIT_FAIL;
    EAVB_FE_PTP_PRINTF(EAVB_VERBOSE_ERROR, "closing libgptp...");
    dlclose(libgptp_handle);
    return -1;
}




void eavb_gptp_deinit(void)
{
    int ret = 0;
    EavbEntry
        if (gptpStatus != EAVB_PTP_INIT_SUCCESS)
            return;
    if (gptpDeinit) {
        ret = (*gptpDeinit)();
    }
    if (libgptp_handle) {
        dlclose(libgptp_handle);
    }
    gptpStatus = EAVB_PTP_INIT_STATE;
    EavbExit
}

#endif
