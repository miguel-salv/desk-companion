/**
 * Simulator overlay: reuse the firmware LVGL 8.4 config, with a larger heap.
 * Do not use this file on the ESP32 build.
 */
#include "../firmware/main/ui/lv_conf.h"

#undef LV_MEM_SIZE
#define LV_MEM_SIZE (256U * 1024U)
