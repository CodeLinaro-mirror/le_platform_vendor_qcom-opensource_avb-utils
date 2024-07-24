LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_CFLAGS := -Wall -Wextra -Wno-implicit-function-declaration
LOCAL_SHARED_LIBRARIES := \
            liblog \
            libutils \
            libcutils \
            libhardware \
			libeavbfe

LOCAL_C_INCLUDES:= \
        $(LOCAL_PATH) \
		$(LOCAL_PATH)/../libeavbfe/inc
		

#LOCAL_EXPORT_C_INCLUDE_DIRS := $(LOCAL_C_INCLUDES)

LOCAL_SRC_FILES := test_app.c

LOCAL_MODULE := eavbfe_test

LOCAL_MODULE_PATH := $(TARGET_OUT_VENDOR)/bin

include $(BUILD_EXECUTABLE)
