#ifndef ESP_TIMER_H
#define ESP_TIMER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Microseconds since simulator start (stands in for esp_timer_get_time). */
int64_t esp_timer_get_time(void);

#ifdef __cplusplus
}
#endif

#endif
