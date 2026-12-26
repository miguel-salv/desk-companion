// The Waveshare ESP32-S3-Touch-LCD-3.5. Pins are from v2/docs/hardware.md.
// Compiles, but has not run on a real board yet.
#pragma once
#include <cstdint>
#include "../core/touch_filter.h"

bool board_begin();                          // screen, touch, chips
void board_draw_rows(uint16_t *frame, int first, int last);  // whole-width rows
TouchRead board_touch(int &x, int &y);          // x and y only change when it is Down
void board_brightness(int percent);
bool board_clock_read(int64_t &utc);
void board_clock_write(int64_t utc);
void board_amplifier(bool on);

// One register of a chip on the shared I2C bus.
bool board_write(uint8_t chip, uint8_t reg, uint8_t value);
bool board_read(uint8_t chip, uint8_t reg, uint8_t &value);
