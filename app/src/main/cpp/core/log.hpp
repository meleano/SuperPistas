#pragma once

#include <android/log.h>
#include <time.h>

#define SP_LOG_TAG "SuperPistas"
#define SP_LOGI(...) __android_log_print(ANDROID_LOG_INFO, SP_LOG_TAG, __VA_ARGS__)
#define SP_LOGW(...) __android_log_print(ANDROID_LOG_WARN, SP_LOG_TAG, __VA_ARGS__)
#define SP_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, SP_LOG_TAG, __VA_ARGS__)

namespace sp {

inline double nowSeconds() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
}

} // namespace sp
