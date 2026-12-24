// The board's settings, with more memory for the control panel.
#include "../firmware/main/lv_conf.h"
#undef LV_MEM_SIZE
#define LV_MEM_SIZE (256U * 1024U)
#undef LV_FONT_UNSCII_8
#define LV_FONT_UNSCII_8 1  // the panel's lettering
