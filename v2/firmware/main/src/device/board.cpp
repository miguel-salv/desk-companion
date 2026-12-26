#ifdef ARDUINO
#include "board.h"
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include "../core/dates.h"
#include "../screen.h"

namespace {
constexpr int LCD_SCLK = 5, LCD_MOSI = 1, LCD_MISO = 2, LCD_DC = 3, BACKLIGHT = 6;
constexpr int I2C_SDA = 8, I2C_SCL = 7;
constexpr int32_t LCD_HZ = 80000000;  // the library would otherwise use 40 MHz

constexpr uint8_t EXPANDER = 0x20, TOUCH = 0x38, CLOCK_CHIP = 0x51, POWER = 0x34;
constexpr uint8_t EXP_OUTPUT = 0x01, EXP_DIRECTION = 0x03;  // 0 bits are outputs
constexpr uint8_t EXP_SCREEN_RESET = 1 << 1, EXP_AMPLIFIER = 1 << 7;

Arduino_ESP32SPI bus(LCD_DC, GFX_NOT_DEFINED, LCD_SCLK, LCD_MOSI, LCD_MISO);
Arduino_ST7796 screen(&bus, GFX_NOT_DEFINED, 1 /* landscape */, true /* IPS */);

bool write_reg(uint8_t chip, uint8_t reg, const uint8_t *data, size_t n) {
    Wire.beginTransmission(chip);
    Wire.write(reg);
    Wire.write(data, n);
    return Wire.endTransmission() == 0;
}
bool write_reg(uint8_t chip, uint8_t reg, uint8_t value) { return write_reg(chip, reg, &value, 1); }
bool read_reg(uint8_t chip, uint8_t reg, uint8_t *data, size_t n) {
    Wire.beginTransmission(chip);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(chip, n) != n) return false;
    for (size_t i = 0; i < n; i++) data[i] = Wire.read();
    return true;
}

uint8_t to_bcd(int v) { return v / 10 << 4 | v % 10; }
int from_bcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
}  // namespace

bool board_begin() {
    ledcAttach(BACKLIGHT, 5000, 10);
    ledcWrite(BACKLIGHT, 0);  // stay dark until there is something to show
    Wire.begin(I2C_SDA, I2C_SCL, 400000);

    // Keep the 3.3 V supply steady at low brightness, or the backlight flickers.
    uint8_t mode;
    if (read_reg(POWER, 0x81, &mode, 1)) write_reg(POWER, 0x81, mode | 1 << 2);

    // The screen's reset line is on the expander. Amplifier off for now.
    bool ok = write_reg(EXPANDER, EXP_OUTPUT, 0);
    ok = write_reg(EXPANDER, EXP_DIRECTION, (uint8_t)~(EXP_SCREEN_RESET | EXP_AMPLIFIER)) && ok;
    delay(10);
    ok = write_reg(EXPANDER, EXP_OUTPUT, EXP_SCREEN_RESET) && ok;
    delay(200);
    ok = screen.begin(LCD_HZ) && ok;
    screen.fillScreen(0);
    return ok;
}

void board_draw_rows(uint16_t *frame, int first, int last) {
    screen.draw16bitRGBBitmap(0, first, frame + first * SCREEN_W, SCREEN_W, last - first + 1);
}

// The touch chip reports portrait positions. Which way round is a guess until
// it is tried on the board: if touches land mirrored, change it here.
TouchRead board_touch(int &x, int &y) {
    uint8_t d[5];
    if (!read_reg(TOUCH, 0x02, d, 5) || (d[0] & 15) > 2) return TouchRead::Failed;  // it can only see two fingers
    if ((d[0] & 15) == 0) return TouchRead::Up;
    const int across = (d[1] & 15) << 8 | d[2], down = (d[3] & 15) << 8 | d[4];
    x = down;
    y = SCREEN_H - 1 - across;
    return TouchRead::Down;
}

void board_amplifier(bool on) { write_reg(EXPANDER, EXP_OUTPUT, EXP_SCREEN_RESET | (on ? EXP_AMPLIFIER : 0)); }
bool board_write(uint8_t chip, uint8_t reg, uint8_t value) { return write_reg(chip, reg, value); }
bool board_read(uint8_t chip, uint8_t reg, uint8_t &value) { return read_reg(chip, reg, &value, 1); }

void board_brightness(int percent) { ledcWrite(BACKLIGHT, 1023 * percent / 100); }

bool board_clock_read(int64_t &utc) {
    uint8_t d[7];
    if (!read_reg(CLOCK_CHIP, 0x04, d, 7) || d[0] & 0x80) return false;  // top bit: it stopped
    const int days = day_number(2000 + from_bcd(d[6]), from_bcd(d[5] & 0x1F), from_bcd(d[3] & 0x3F));
    utc = days * 86400LL + from_bcd(d[2] & 0x3F) * 3600 + from_bcd(d[1] & 0x7F) * 60 + from_bcd(d[0] & 0x7F);
    return true;
}

void board_clock_write(int64_t utc) {
    const time_t t = (time_t)utc;
    struct tm g;
    gmtime_r(&t, &g);
    const uint8_t d[7] = {to_bcd(g.tm_sec), to_bcd(g.tm_min), to_bcd(g.tm_hour), to_bcd(g.tm_mday),
                          (uint8_t)g.tm_wday, to_bcd(g.tm_mon + 1), to_bcd(g.tm_year % 100)};
    write_reg(CLOCK_CHIP, 0x04, d, 7);
}
#endif
