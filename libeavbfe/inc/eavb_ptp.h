/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/
#ifndef __EAVB_PTP_H__
#define __EAVB_PTP_H__

#define MAX_STR_PTP_TIMESTAMP_LEN      (32)

typedef enum {
    EAVB_PTP_INIT_STATE = 0,
    EAVB_PTP_INIT_SUCCESS,
    EAVB_PTP_INIT_FAIL,
}eavb_ptp_status;

u_int64_t eavb_avtp_timestamp_ns(void);
char* eavb_get_cur_ptp_time(void);
int eavb_gptp_init(void);
void eavb_gptp_deinit(void);

#endif
