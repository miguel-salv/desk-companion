// Desk Companion v2. This file only starts things up and keeps them going.
// The clock itself is in src/core, the screens in src/ui, the board in src/device.
#include <lvgl.h>
#include "src/core/brain.h"
#include "src/device/board.h"
#include "src/device/board_audio.h"
#include "src/device/esp_platform.h"
#include "src/screen.h"
#include "src/ui/ui.h"

static EspPlatform platform;
static Brain brain(platform, SCREEN_W, SCREEN_H, GAME_KIRBY_Y);
static uint16_t *frame;
static lv_disp_draw_buf_t draw_buffer;
static lv_disp_drv_t display;

// LVGL draws into one full picture. Send only the rows that changed.
static void flush(lv_disp_drv_t *d, const lv_area_t *, lv_color_t *) {
    if (lv_disp_flush_is_last(d))
        ui_drawn_rows([](void *, int first, int last) { board_draw_rows(frame, first, last); }, nullptr);
    lv_disp_flush_ready(d);
}

// Settings typed over USB, as well as from a phone. Type "help" at 115200 baud.
static void console() {
    static std::string line;
    while (Serial.available()) {
        const char c = Serial.read();
        if (c != '\n' && c != '\r') {
            if (line.size() < 160) line += c;
            continue;
        }
        if (line.empty()) continue;
        const size_t a = line.find(' '), b = a == std::string::npos ? a : line.find(' ', a + 1);
        if (line == "show") {
            const Settings &s = brain.settings();
            Serial.printf("wifi: %s\ncity: %s\ntimezone: %s\npassword: %s\nkey: %s\n", s.ssid.c_str(), s.city.c_str(), s.timezone.c_str(),
                          s.password.empty() ? "not set" : "set",
                          s.weather_key.empty() ? "not set" : "set");
#if TWO_CLOCKS
            Serial.printf("relay: %s\npaired: %s\n", s.relay.c_str(), brain.pal.link.pairing().ready() ? "yes" : "no");
#endif
        } else if (line == "setup") {
            brain.open_setup();
        } else if (line == "erase everything") {
            brain.erase_everything();
#if TWO_CLOCKS
        } else if (line == "pair new") {
            Serial.printf("On the other clock, type:\npair %s\n", brain.pair_new().c_str());
        } else if (line.rfind("pair ", 0) == 0) {
            Serial.println(brain.pair_with(line.substr(5)) ? "paired" : "that code is not right");
#endif
        } else if (line.rfind("set ", 0) == 0 && b != std::string::npos &&
                   brain.set_setting(line.substr(a + 1, b - a - 1), line.substr(b + 1))) {
            Serial.println("saved");
        } else {
            Serial.println("show\nset wifi NAME\nset password PASSWORD\nset city CITY,STATE,COUNTRY\n"
                           "set timezone EST5EDT,M3.2.0,M11.1.0\nset key OPENWEATHERMAP_KEY\n"
                           "setup\nerase everything");
#if TWO_CLOCKS
            Serial.println("set relay ADDRESS:PORT\npair new\npair CODE");
#endif
        }
        line.clear();
    }
}

void setup() {
    Serial.begin(115200);
    if (!board_begin()) Serial.println("[board] the screen did not start properly");
    if (!board_audio_begin()) Serial.println("[board] the sound chip did not start");
    platform.begin();
    brain.begin();  // starts nothing slow: Wi-Fi is handled in loop()

    frame = (uint16_t *)heap_caps_malloc(SCREEN_W * SCREEN_H * 2, MALLOC_CAP_SPIRAM);
    if (!frame) {
        Serial.println("[screen] no PSRAM. Is it switched on in the build options?");
        while (true) delay(1000);
    }
    lv_init();
    lv_disp_draw_buf_init(&draw_buffer, frame, frame, SCREEN_W * SCREEN_H);
    lv_disp_drv_init(&display);
    display.hor_res = SCREEN_W;
    display.ver_res = SCREEN_H;
    display.draw_buf = &draw_buffer;
    display.flush_cb = flush;
    display.direct_mode = 1;
    lv_disp_drv_register(&display);
    ui_create(brain);
}

void loop() {
    static uint32_t last_touch = 0;
    if (millis() - last_touch >= 15) {
        last_touch = millis();
        static TouchFilter finger;
        static int x = 0, y = 0;  // kept, for when a reading fails
        const TouchRead read = board_touch(x, y);
        ui_pointer(finger.down(read, millis()), x, y);
    }
    console();
    brain.tick();
    ui_update();
    lv_timer_handler();

    static int shown = -1;
    if (shown != brain.brightness()) board_brightness(shown = brain.brightness());
    delay(2);
}
