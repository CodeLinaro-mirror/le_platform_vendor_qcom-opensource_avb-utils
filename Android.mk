LOCAL_PATH:= $(call my-dir)

include $(CLEAR_VARS)

LOCAL_CFLAGS := -Wall -Wextra -Wno-unused-parameter
LOCAL_LDFLAGS += -Wl,--export-dynamic

LOCAL_SRC_FILES:= libeavbfe/qavblib.c

LOCAL_C_INCLUDES:= \
        $(LOCAL_PATH)

LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_C_INCLUDES)

LOCAL_MODULE_TAGS := optional

LOCAL_MODULE:= libeavbfe
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := both

include $(BUILD_SHARED_LIBRARY)

