/**** Settings ****/
// Wi-Fi login and weather key. Copy secrets.example.h to secrets.h first.
#include "secrets.h"
#define OWM_CITY_QUERY "Royal%20Oak,MI,US"
#define TIMEZONE_POSIX "EST5EDT,M3.2.0,M11.1.0"
#define IDLE_TIMEOUT_SEC 90
/******************/    

#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <WiFi.h>
#include "bsp_cst816.h"

#include "src/kirby_font.h"
#include "services/time_service.h"
#include "services/audio_service.h"

#include "ui/carousel.h"
#include "ui/ui_helpers.h"

#include "apps/app_clock.h"
#include "apps/app_weather.h"
#include "apps/app_stopwatch.h"
#include "apps/app_game.h"

// Fallback if WiFi/NTP fails: manual local time at power-on
#define MANUAL_CLOCK_YEAR   2026
#define MANUAL_CLOCK_MONTH  4    // 1–12
#define MANUAL_CLOCK_DAY    20
#define MANUAL_CLOCK_HOUR   12   // 24h local
#define MANUAL_CLOCK_MINUTE 0
#define MANUAL_CLOCK_SECOND 0

#define PIN_LCD_SCLK   39
#define PIN_LCD_MOSI   38
#define PIN_LCD_MISO   40
#define PIN_LCD_DC     42
#define PIN_LCD_RST    -1
#define PIN_LCD_CS     45
#define PIN_LCD_BL      1
#define PIN_TP_SDA     48
#define PIN_TP_SCL     47

#define LCD_H_RES      240
#define LCD_V_RES      320

#define LEDC_FREQ      5000
#define LEDC_BITS      10

#define BACKLIGHT_ACTIVE_PCT 80
#define BACKLIGHT_IDLE_PCT   0
#define LOOP_DELAY_IDLE_MS   100
#define CPU_FREQ_IDLE_MHZ    80

Arduino_DataBus *bus = new Arduino_ESP32SPI(
    PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_SCLK, PIN_LCD_MOSI, PIN_LCD_MISO);

Arduino_GFX *gfx = new Arduino_ST7789(
    bus, PIN_LCD_RST, 1 /* rotation: landscape 320×240 */, true /* IPS */,
    LCD_H_RES, LCD_V_RES);

static uint32_t     s_scr_w, s_scr_h, s_buf_size;
static lv_disp_draw_buf_t s_draw_buf;
static lv_color_t  *s_disp_buf;
static lv_disp_drv_t s_disp_drv;

// Swipe classification uses a dominance margin so slight diagonal drift does
// not flip horizontal vs vertical.
#define SWIPE_MIN_DIST    18
#define SWIPE_DOMINANCE   10
#define SWIPE_TIME_MIN    45
#define SWIPE_TIME_MAX    520
#define DOUBLE_TAP_MS     400

static volatile uint8_t s_last_gesture  = GESTURE_NONE;
static uint16_t         s_touch_sx, s_touch_sy;
static uint16_t         s_touch_lx, s_touch_ly;
static bool             s_touch_down    = false;
static uint32_t         s_touch_down_ms = 0;
static uint32_t         s_last_tap_ms   = 0;
static uint32_t         s_last_interaction_ms = 0;
static bool             s_idle_mode = false;
static bool             s_direct_mode = false;
static volatile bool    s_disp_needs_blit = false;
static bool             s_wifi_was_connected = false;
static uint32_t         s_cpu_mhz_active = 240;

static void set_backlight_percent(uint8_t percent) {
    if (percent > 100) percent = 100;
    uint32_t max_duty = (1u << LEDC_BITS) - 1u;
    uint32_t duty = (max_duty * percent) / 100u;
    ledcWrite(PIN_LCD_BL, duty);
}

static void exit_idle_mode(void) {
    if (!s_idle_mode) return;
    s_idle_mode = false;
    setCpuFrequencyMhz(s_cpu_mhz_active);
    if (s_wifi_was_connected || WIFI_SSID[0] != '\0') {
        WiFi.mode(WIFI_STA);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    gfx->displayOn();
    set_backlight_percent(BACKLIGHT_ACTIVE_PCT);
}

static void note_user_interaction(void) {
    s_last_interaction_ms = millis();
    exit_idle_mode();
}

static void enter_idle_mode(void) {
    if (s_idle_mode) return;
    s_idle_mode = true;
    set_backlight_percent(BACKLIGHT_IDLE_PCT);
    gfx->displayOff();
    s_wifi_was_connected = (WiFi.status() == WL_CONNECTED);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    s_cpu_mhz_active = getCpuFrequencyMhz();
    if (s_cpu_mhz_active == 0) s_cpu_mhz_active = 240;
    setCpuFrequencyMhz(CPU_FREQ_IDLE_MHZ);
    carousel_goto_clock(false);
    app_clockalarm_show_clock_view();
}

// In direct_mode the full-frame blit happens in loop(); flush just sets a flag.
// In partial-buffer fallback mode the flush callback does the actual blit.
void my_disp_flush(lv_disp_drv_t *drv, const lv_area_t *area,
                   lv_color_t *color_p) {
    if (s_idle_mode) {
        /* Panel is blanked — drop SPI traffic. */
    } else if (s_direct_mode) {
        s_disp_needs_blit = true;
    } else {
        uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
        uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);
#if (LV_COLOR_16_SWAP != 0)
        gfx->draw16bitBeRGBBitmap(area->x1, area->y1, (uint16_t *)color_p, w, h);
#else
        gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)color_p, w, h);
#endif
    }
    lv_disp_flush_ready(drv);
}

void my_touchpad_read(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    uint16_t tx, ty;
    bsp_touch_read();
    bool pressed = bsp_touch_get_coordinates(&tx, &ty);

    if (pressed) {
        note_user_interaction();
        if (!s_touch_down) {
            s_touch_sx    = tx;
            s_touch_sy    = ty;
            s_touch_down_ms = millis();
            s_touch_down  = true;
        }
        s_touch_lx = tx;
        s_touch_ly = ty;
        data->point.x = (lv_coord_t)tx;
        data->point.y = (lv_coord_t)ty;
        data->state   = LV_INDEV_STATE_PRESSED;

        if (carousel_current() == 3 && app_game_is_running()) {
            app_game_touch_update((int)tx);
        }
    } else {
        if (s_touch_down) {
            uint32_t now  = millis();
            uint32_t dur  = now - s_touch_down_ms;
            int16_t  dx   = (int16_t)s_touch_lx - (int16_t)s_touch_sx;
            int16_t  dy   = (int16_t)s_touch_ly - (int16_t)s_touch_sy;
            int      adx  = dx < 0 ? -dx : dx;
            int      ady  = dy < 0 ? -dy : dy;

            if (dur >= SWIPE_TIME_MIN && dur <= SWIPE_TIME_MAX
                && adx >= SWIPE_MIN_DIST && adx >= ady + SWIPE_DOMINANCE) {
                s_last_gesture = (dx < 0) ? GESTURE_SLIDE_LEFT
                                           : GESTURE_SLIDE_RIGHT;
            } else if (dur >= SWIPE_TIME_MIN && dur <= SWIPE_TIME_MAX
                       && ady >= SWIPE_MIN_DIST && ady >= adx + SWIPE_DOMINANCE) {
                s_last_gesture = (dy < 0) ? GESTURE_SLIDE_UP
                                           : GESTURE_SLIDE_DOWN;
            } else if (dur < 320 && adx < 18 && ady < 18) {
                uint32_t dt = now - s_last_tap_ms;
                if (dt < DOUBLE_TAP_MS && dt > 50) {
                    s_last_gesture = GESTURE_DOUBLE_CLICK;
                    s_last_tap_ms  = 0;
                } else {
                    s_last_tap_ms  = now;
                    audio_play_ui_tap();
                }
            }
            // Long-press is LVGL LV_EVENT_LONG_PRESSED; no manual detection here.
            s_touch_down = false;
        }
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static bool carousel_is_on_ground_row(void) {
    switch (carousel_current()) {
        case 0: return app_clockalarm_is_lower_view();
        case 1: return app_weather_is_lower_view();
        case 2: return app_stopwatch_is_lower_view();
        case 3: return true;
        default: return false;
    }
}

static void gesture_dispatch_cb(lv_timer_t *t) {
    uint8_t g = s_last_gesture;
    if (g == GESTURE_NONE) return;
    s_last_gesture = GESTURE_NONE;

    // While an alarm/timer is ringing, any swipe dismisses it instead of
    // changing screens (which would hide the only dismiss UI).
    if (g == GESTURE_SLIDE_LEFT || g == GESTURE_SLIDE_RIGHT ||
        g == GESTURE_SLIDE_UP   || g == GESTURE_SLIDE_DOWN) {
        if (app_clockalarm_is_alarm_firing())
            return;
        if (app_stopwatch_is_timer_firing())
            return;
    }

    switch (g) {
        case GESTURE_SLIDE_LEFT:
        case GESTURE_SLIDE_RIGHT:
            // The world is a two-row map: upper sheets must descend before
            // moving horizontally between lower cloud rooms.
            if (!carousel_is_on_ground_row())
                break;
            // On the game screen, ignore L/R swipes so releasing after dragging
            // Kirby does not change carousel page.
            if (carousel_current() == 3 && app_game_is_running())
                break;
            carousel_handle_gesture(g);
            break;
        case GESTURE_SLIDE_UP:
        case GESTURE_SLIDE_DOWN:
            if (carousel_current() == 0)
                app_clockalarm_handle_swipe(g);
            else if (carousel_current() == 1)
                app_weather_handle_swipe(g);
            else if (carousel_current() == 2)
                app_stopwatch_handle_swipe(g);
            break;
        default:
            break;
    }
}

void setup() {
    Serial.begin(115200);
    Serial.println("[kirby] Booting...");

    if (strlen(WIFI_SSID) > 0) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        Serial.print("[wifi] Connecting");
        uint32_t wstart = millis();
        uint32_t last_retry_ms = wstart;
        while (WiFi.status() != WL_CONNECTED && millis() - wstart < 20000) {
            delay(400);
            Serial.print(".");
            // Only retry on hard failure states — WL_DISCONNECTED is a normal
            // in-progress state while associating and must not trigger a retry.
            wl_status_t st = WiFi.status();
            if ((st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL)
                && millis() - last_retry_ms >= 3000) {
                Serial.print("(retry)");
                WiFi.disconnect(false);
                delay(200);
                WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
                last_retry_ms = millis();
            }
        }
        Serial.println();
        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("[wifi] Connected, IP %s\n", WiFi.localIP().toString().c_str());
        } else {
            Serial.println("[wifi] Failed — manual clock, offline until retry");
        }
    } else {
        Serial.println("[wifi] WIFI_SSID empty");
    }

    if (!gfx->begin()) {
        Serial.println("[kirby] Display init failed");
    }
    gfx->fillScreen(0x0000);

    ledcAttach(PIN_LCD_BL, LEDC_FREQ, LEDC_BITS);
    set_backlight_percent(BACKLIGHT_ACTIVE_PCT);
    s_last_interaction_ms = millis();

    Wire.begin(PIN_TP_SDA, PIN_TP_SCL);
    bsp_touch_init(&Wire, gfx->getRotation(), gfx->width(), gfx->height());
    audio_service_init();

    lv_init();

    s_scr_w    = gfx->width();
    s_scr_h    = gfx->height();
    s_buf_size = s_scr_w * s_scr_h;

    // Try internal SRAM, then PSRAM, then generic malloc (all for the full frame).
    s_disp_buf = (lv_color_t *)heap_caps_malloc(
                     s_buf_size * sizeof(lv_color_t),
                     MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!s_disp_buf)
        s_disp_buf = (lv_color_t *)heap_caps_malloc(
                         s_buf_size * sizeof(lv_color_t),
                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_disp_buf)
        s_disp_buf = (lv_color_t *)malloc(s_buf_size * sizeof(lv_color_t));

    if (s_disp_buf) {
        s_direct_mode = true;
        Serial.printf("[kirby] Framebuffer @ %p (%u KB), direct_mode on\n",
                      s_disp_buf, (unsigned)(s_buf_size * sizeof(lv_color_t) / 1024));
    } else {
        // Partial-buffer fallback: direct_mode MUST be disabled to avoid
        // LVGL writing beyond the allocation and corrupting the heap.
        Serial.println("[kirby] Full-frame alloc failed — partial buffer, direct_mode off");
        s_buf_size = s_scr_w * 10;
        s_disp_buf = (lv_color_t *)malloc(s_buf_size * sizeof(lv_color_t));
        if (!s_disp_buf) { while (1) { Serial.println("OOM"); delay(1000); } }
    }

    // Pass buf1==buf2 so that LVGL's internal buf_act swap (which occurs after
    // every flush in some code paths) never lands on a NULL second buffer.
    lv_disp_draw_buf_init(&s_draw_buf, s_disp_buf, s_disp_buf, s_buf_size);

    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res     = (lv_coord_t)s_scr_w;
    s_disp_drv.ver_res     = (lv_coord_t)s_scr_h;
    s_disp_drv.flush_cb    = my_disp_flush;
    s_disp_drv.draw_buf    = &s_draw_buf;
    s_disp_drv.direct_mode = s_direct_mode;
    lv_disp_drv_register(&s_disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    /* Faster stepper long-press auto-repeat: first repeat after 350 ms,
     * then every 100 ms instead of LVGL's slow 400 ms default. */
    indev_drv.long_press_time = 350;
    indev_drv.long_press_repeat_time = 100;
    lv_indev_drv_register(&indev_drv);

    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_black(), 0);

    lv_obj_t *scr_clockalarm = app_clockalarm_create();
    lv_obj_t *scr_weather    = app_weather_create();
    lv_obj_t *scr_stopwatch  = app_stopwatch_create();
    lv_obj_t *scr_game       = app_game_create();

    lv_obj_t *all_screens[] = {scr_clockalarm, scr_weather, scr_stopwatch, scr_game};
    carousel_init(all_screens, 4);

    lv_disp_load_scr(scr_clockalarm);

    lv_timer_create(gesture_dispatch_cb, 40, NULL);

    time_service_init();

    Serial.println("[kirby] Ready – swipe to navigate");
}

void loop() {
    if (app_clockalarm_is_alarm_firing() || app_stopwatch_is_timer_firing()) {
        note_user_interaction();
    } else if (!s_idle_mode && (millis() - s_last_interaction_ms >= (uint32_t)IDLE_TIMEOUT_SEC * 1000u)) {
        enter_idle_mode();
    }

    lv_timer_handler();
    audio_service_update();

    // Skip SPI while the panel is blanked; otherwise only blit when LVGL
    // actually rendered something new.
    if (s_idle_mode) {
        s_disp_needs_blit = false;
    } else if (s_direct_mode && s_disp_needs_blit) {
        s_disp_needs_blit = false;
#if (LV_COLOR_16_SWAP != 0)
        gfx->draw16bitBeRGBBitmap(0, 0, (uint16_t *)s_disp_buf, s_scr_w, s_scr_h);
#else
        gfx->draw16bitRGBBitmap(0, 0, (uint16_t *)s_disp_buf, s_scr_w, s_scr_h);
#endif
    }

    if (s_idle_mode)
        vTaskDelay(pdMS_TO_TICKS(LOOP_DELAY_IDLE_MS));
    else
        taskYIELD();
}
