/*
* Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
* SPDX-License-Identifier: BSD-3-Clause-Clear
*/
#ifndef __EAVB_INTERNAL_H__
#define __EAVB_INTERNAL_H__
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
#include <sys/mman.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <fcntl.h>
#include "eavb_listener.h"
#include "eavb_ptp.h"
#include "eavb_log.h"
#include "eavb_diag.h"
#include "eavb_oss.h"

#ifndef __unused
#define __unused  __attribute__((__unused__))
#endif


#endif
