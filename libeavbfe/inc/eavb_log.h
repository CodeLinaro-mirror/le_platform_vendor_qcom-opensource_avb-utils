/*
Copyright (c) 2021-2023 Qualcomm Innovation Center, Inc. All rights reserved.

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

#ifndef __EAVB_LOG_H__
#define __EAVB_LOG_H__
#include <syslog.h>

#define EAVB_VERBOSE_OFF                                 (100)
#define EAVB_VERBOSE_ERROR                               (1  )
#define EAVB_VERBOSE_WARNING                             (2  )
#define EAVB_VERBOSE_NOTICE                              (3  )
#define EAVB_VERBOSE_INFO                                (4  )
#define EAVB_VERBOSE_DEBUG                               (5  )

#define EAVB_DEBUG_DEFAULT                               EAVB_VERBOSE_INFO


#define log_dbg(loglevel, module, msg, ...)                                          \
    do{                                                                              \
        if(loglevel <= EAVB_DEBUG_DEFAULT){                                          \
            if (loglevel < EAVB_DEBUG_DEFAULT){                                      \
                printOL(""module": "msg"\n", ##__VA_ARGS__);                         \
            }                                                                        \
            syslog(LOG_INFO, ""module": "msg"\n", ##__VA_ARGS__);                    \
        }                                                                            \
    }while(0)


#define log_error(loglevel, module, msg, ...)                                        \
    do{                                                                              \
        if(loglevel <= EAVB_DEBUG_DEFAULT){                                          \
            if (loglevel < EAVB_DEBUG_DEFAULT){                                      \
                printOL(""module": "msg"\n", ##__VA_ARGS__);                         \
            }                                                                        \
            if(errno > 0){                                                           \
                syslog(LOG_ERR, ""module": [ERROR](%s:%d) "msg" [%s:%d]\n",          \
                    __FUNCTION__, __LINE__, ##__VA_ARGS__, strerror(errno), errno);  \
            }else{                                                                   \
                syslog(LOG_ERR, ""module": [ERROR](%s:%d) "msg"\n",                  \
                    __FUNCTION__, __LINE__, ##__VA_ARGS__);                          \
            }                                                                        \
        }                                                                            \
    }while(0)


#define EAVB_FE_PRINTF(loglevel, module, msg, ...)                                   \
    do{                                                                              \
        if(loglevel <= EAVB_VERBOSE_ERROR ){                                         \
            printOL(""module": "msg"\n", ##__VA_ARGS__);                             \
            log_error(loglevel, module, msg, ##__VA_ARGS__);                         \
        }else{                                                                       \
            log_dbg(loglevel, module, msg, ##__VA_ARGS__);                           \
        }                                                                            \
    } while(0)


#define EAVB_FE_LIB_PRINTF(loglevel, msg, ...)                                       \
        EAVB_FE_PRINTF(loglevel, "EAVB FE", msg, ##__VA_ARGS__)

#define EAVB_FE_DIAG_PRINTF(loglevel, msg, ...)                                      \
        EAVB_FE_PRINTF(loglevel, "EAVB DIAG", msg, ##__VA_ARGS__)

#define EAVB_FE_RX_PRINTF(loglevel, msg, ...)                                        \
        EAVB_FE_PRINTF(loglevel, "EAVB RX", msg, ##__VA_ARGS__)

#define EAVB_FE_PTP_PRINTF(loglevel, msg, ...)                                       \
        EAVB_FE_PRINTF(loglevel, "EAVB PTP", msg, ##__VA_ARGS__)

#define EavbEntry                                                                    \
        log_dbg(EAVB_VERBOSE_NOTICE, "EAVB", "==> %s", __FUNCTION__);

#define EavbExit                                                                     \
        log_dbg(EAVB_VERBOSE_NOTICE, "EAVB", "<== %s", __FUNCTION__);
#endif
