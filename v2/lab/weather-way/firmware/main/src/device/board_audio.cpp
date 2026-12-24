#ifdef ARDUINO
#include "board_audio.h"
#include <Arduino.h>
#include <ESP_I2S.h>
#include <atomic>
#include "../audio/sound.h"
#include "../core/voice.h"
#include "board.h"

namespace {
constexpr int MCLK = 12, BCLK = 13, LRCK = 15, TO_SPEAKER = 16, FROM_MICROPHONE = 14;
constexpr uint8_t CHIP = 0x18;
constexpr int FRAMES = 240;  // one of the I2S driver's six buffers, about 11 ms
constexpr int STALE = 8;     // buffers of old sound to throw away when the microphone opens

I2SClass i2s;
std::atomic<bool> listening{false};
bool ready = false;

// The order and values are from Espressif's ES8311 driver, for 22,050 Hz with
// a master clock 256 times that, 16 bits, and an analogue microphone. They
// match Waveshare's own example for this board.
bool set_up_chip() {
    bool ok = board_write(CHIP, 0x00, 0x1F);  // reset
    delay(20);
    auto set = [&ok](uint8_t reg, uint8_t value) { ok = board_write(CHIP, reg, value) && ok; };
    auto change = [&](uint8_t reg, uint8_t keep, uint8_t value) {
        uint8_t was = 0;
        ok = board_read(CHIP, reg, was) && ok;
        set(reg, (was & keep) | value);
    };
    set(0x00, 0x00);
    set(0x00, 0x80);           // on
    set(0x01, 0x3F);           // all clocks on, from the MCLK pin
    change(0x06, 0xDF, 0);     // bit clock the right way up
    change(0x02, 0x07, 0);     // the clock dividers for 256 x 22,050 Hz
    set(0x03, 0x10);
    set(0x04, 0x10);
    set(0x05, 0x00);
    change(0x06, 0xE0, 0x03);
    change(0x07, 0xC0, 0x00);
    set(0x08, 0xFF);
    change(0x00, 0xBF, 0);     // the ESP32 leads, the chip follows
    set(0x09, 0x0C);           // 16 bits in
    set(0x0A, 0x0C);           // 16 bits out
    set(0x0D, 0x01);           // analogue parts on
    set(0x0E, 0x02);
    set(0x12, 0x00);
    set(0x13, 0x10);
    set(0x1C, 0x6A);           // take out any steady offset
    set(0x37, 0x08);
    set(0x17, 0xC8);           // microphone level
    set(0x14, 0x1A);           // analogue microphone
    set(0x32, 0xB2);           // speaker volume 70%, as Waveshare uses
    return ok;
}

// Runs on its own, so slow drawing or saving can't make the sound stutter.
void run(void *) {
    static int16_t mono[FRAMES], both[FRAMES * 2];
    bool amplifier = false, was_listening = false;
    int quiet = 0, stale = 0;
    for (;;) {
        const bool on = listening;
        if (on && !was_listening) stale = STALE;
        was_listening = on;
        if (on) {
            if (i2s.readBytes((char *)both, sizeof both) != sizeof both) {
                delay(5);
                continue;
            }
            for (int i = 0; i < FRAMES; i++) mono[i] = both[i * 2];  // the chip has one microphone
            if (stale) stale--;
            else recorder().feed(mono, FRAMES);
        }
        const bool any = sound_fill(mono, FRAMES);
        if (any && !amplifier) {
            board_amplifier(amplifier = true);
            delay(15);  // let it settle, or it clicks
        }
        quiet = any ? 0 : quiet + 1;
        if (amplifier && quiet > 30) board_amplifier(amplifier = false);  // a third of a second. Silence hisses
        if (amplifier) {
            for (int i = 0; i < FRAMES; i++) both[i * 2] = both[i * 2 + 1] = mono[i];
            i2s.write((uint8_t *)both, sizeof both);  // waits its turn, which keeps the time
        } else if (!on) {
            delay(10);
        }
    }
}
}  // namespace

bool board_audio_begin() {
    i2s.setPins(BCLK, LRCK, TO_SPEAKER, FROM_MICROPHONE, MCLK);
    // The clocks must be running before the chip is set up.
    if (!i2s.begin(I2S_MODE_STD, SOUND_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) return false;
    if (!set_up_chip()) return false;
    // Core 0, away from the drawing on core 1. Above ordinary work, below Wi-Fi.
    return ready = xTaskCreatePinnedToCore(run, "sound", 4096, nullptr, 5, nullptr, 0) == pdPASS;
}

bool board_microphone(bool on) {
    listening = on && ready;
    return ready;
}
#endif
