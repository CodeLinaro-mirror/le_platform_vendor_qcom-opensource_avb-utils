LOCAL_PATH:= $(call my-dir)

include $(CLEAR_VARS)

LOCAL_LDFLAGS += -Wl,--export-dynamic

LOCAL_CFLAGS := -DFT_USECASE -Wall -Wextra -Wno-implicit-function-declaration -Wno-unused-parameter

LDLIBS += -pthread

LOCAL_SRC_FILES:= libeavbfe/qavblib.c \
				libeavbfe/eavb_diag.c \
				libeavbfe/eavb_listener.c \
				libeavbfe/eavb_oss.c \
				libeavbfe/eavb_ptp.c 

LOCAL_C_INCLUDES:= \
        $(LOCAL_PATH) \
		$(LOCAL_PATH)/libeavbfe/inc
		

LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_C_INCLUDES)

LOCAL_MODULE_TAGS := optional

LOCAL_MODULE:= libeavbfe
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := both

include $(BUILD_SHARED_LIBRARY)
include $(LOCAL_PATH)/eavbfe_app/Android.mk
