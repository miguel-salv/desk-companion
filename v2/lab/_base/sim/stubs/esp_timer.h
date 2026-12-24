// Stands in for the ESP32's timer, which lv_conf.h uses to time animations.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C"
#endif
int64_t esp_timer_get_time(void);
