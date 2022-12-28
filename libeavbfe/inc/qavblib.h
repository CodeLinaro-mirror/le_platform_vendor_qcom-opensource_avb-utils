/* Copyright (c) 2012-2017,2021 The Linux Foundation. All rights reserved.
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
 
 * Changes from Qualcomm Innovation Center are provided under the following license:

 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __QAVB_LIB_H__
#define __QAVB_LIB_H__

#include "eavb_shared.h"
#include "eavb_log.h"


/**
 * @brief Parses the input configuration file and creates talker/listener thread
 *        and initializes the streamCtx pointer for QAVB stream
 *
 * @param cfgfilepath : location of config file
 * @param streamCtx : [out] Pointer to qavb stream context
 *
 * @return 0: Success, streamCtx will be initialized with valid pointer
 *         -1: Error - file not found, streamCtx will be initialized to NULL
 *         -2: Error - insufficient data in config file, streamCtx will be
 *                     initialized to NULL
 **/
int qavb_create_stream_remote(int fd, char* cfgfilepath, qavb_handler* hdr);

/**
 * @brief Tears down talker/listener thread and releases context and resources
 *        allocated for QAVB stream.
 *
 * @param streamCtx : pointer to the avb stream object that was returned
 *                    by qavb_create_stream_remote().
 *
 * @return 0: Success - streamCtx pointer is no longer valid.
 *         non-zero: Failure
 **/
int qavb_destroy_stream(int fd, qavb_handler* hdr);

/**
 * @brief Retrieves stream configuration information.
 *
 * @param streamCtx : pointer to the avb stream object that was returned
 *                    by qavb_create_stream_remote().
 * @param info: Pointer to a qavb_stream_info struct.
 *
 * @return 0: Success - information copied into the given qavb_stream_info struct
 *         non-zero: Failure
 **/
int qavb_get_stream_info(int fd, qavb_handler* hdr, qavb_stream_info* info);

/**
 * @brief Starts qAVB stream
 *
 * @param streamCtx : pointer to the avb stream object that was returned
 *                    by qavb_create_stream_remote().
 *
 * @return 0: Success
 *         non-zero: Failure
 **/
int qavb_connect_stream(int fd, qavb_handler* hdr);

/**
 * @brief Stops qAVB stream
 *
 * @param streamCtx : pointer to the avb stream object that was returned
 *                    by qavb_create_stream_remote().
 *
 * @return 0: Success
 *         non-zero: Failure
 **/
int qavb_disconnect_stream(int fd, qavb_handler* hdr);

/**
 * @brief Enqueues data for qAVB stream.
 * Non-blocking: will send as much as it can up to size before returning
 *
 * @param streamCtx : pointer to the avb stream object that was returned
 *                    by qavb_create_stream_remote().
 * @param buff : pointer to data buffer to send
 * @param size : size of data to send
 *
 * @return  >= 0 : Number of bytes sent
 *          < 0  : Failure
 *
 **/
int qavb_transmit(int fd, qavb_handler* hdr, qavb_buf* buff);

/**
 * @brief Reads data for qAVB stream.
 * Non-blocking: will read as much data as available up to size before returning
 *
 * @param streamCtx : pointer to the avb stream object that was returned
 *                    by qavb_create_stream_remote().
 * @param buff : pointer to data buffer to write to
 * @param size : size of data to read
 *
 * @return  >= 0 : Number of bytes read (should be multiple of data type)
 *          < 0  : Failure
 *
 **/
int qavb_receive(int fd, qavb_handler* hdr, qavb_buf* buff);

int qavb_receive_done(int fd, qavb_handler* hdr, qavb_buf* buff);

int qavb_receive_pause(int fd, qavb_handler* hdr);

int qavb_receive_unpause(int fd, qavb_handler* hdr);

#endif /*__QAVB_LIB_H__*/
