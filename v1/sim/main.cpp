#define SDL_MAIN_HANDLED

#include <SDL.h>
#include <lvgl.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#define OWM_API_KEY "sim"
#define OWM_CITY_QUERY "Royal%20Oak,MI,US"
#define WIFI_SSID "sim"
#define WIFI_PASSWORD "sim"
#define TIMEZONE_POSIX "EST5EDT,M3.2.0,M11.1.0"

#define MANUAL_CLOCK_YEAR   2026
#define MANUAL_CLOCK_MONTH  4
#define MANUAL_CLOCK_DAY    20
#define MANUAL_CLOCK_HOUR   12
#define MANUAL_CLOCK_MINUTE 0
#define MANUAL_CLOCK_SECOND 0

#define LCD_H_RES  320
#define LCD_V_RES  240
#define WIN_SCALE  2

#define SWIPE_MIN_DIST    18
#define SWIPE_DOMINANCE   10
#define SWIPE_TIME_MIN    45
#define SWIPE_TIME_MAX    520

#include "src/kirby_font.h"
#include "services/time_service.h"
#include "services/audio_service.h"

#include "ui/carousel.h"
#include "ui/ui_helpers.h"

#include "apps/app_clock.h"
#include "apps/app_weather.h"
#include "apps/app_stopwatch.h"
#include "apps/app_game.h"

static const uint32_t kScrW = LCD_H_RES;
static const uint32_t kScrH = LCD_V_RES;
static const uint32_t kBufSize = kScrW * kScrH;

static lv_disp_draw_buf_t s_draw_buf;
static lv_color_t         s_disp_buf[kBufSize];
static lv_disp_drv_t      s_disp_drv;

static SDL_Window   *s_window   = nullptr;
static SDL_Renderer *s_renderer = nullptr;
static SDL_Texture  *s_texture  = nullptr;
static SDL_Rect      s_dest     = {0, 0, 0, 0};
static int           s_scale    = 1;
static uint16_t     *s_upscaled = nullptr;

static uint16_t s_touch_x = 0;
static uint16_t s_touch_y = 0;
static bool     s_pointer_down = false;

static uint16_t s_touch_sx, s_touch_sy;
static uint16_t s_touch_lx, s_touch_ly;
static bool     s_touch_down = false;
static uint32_t s_touch_down_ms = 0;
static volatile uint8_t s_last_gesture = GESTURE_NONE;

static void write_lcd_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "[kirby-sim] shot failed: %s\n", path);
        return;
    }
    fprintf(f, "P6\n%u %u\n255\n", kScrW, kScrH);
    const uint16_t *src = (const uint16_t *)s_disp_buf;
    for (uint32_t i = 0; i < kBufSize; i++) {
        uint16_t c = src[i];
        uint8_t r = (uint8_t)(((c >> 11) & 0x1f) << 3);
        uint8_t g = (uint8_t)(((c >> 5) & 0x3f) << 2);
        uint8_t b = (uint8_t)((c & 0x1f) << 3);
        fputc(r, f);
        fputc(g, f);
        fputc(b, f);
    }
    fclose(f);
    printf("[kirby-sim] wrote %s\n", path);
}

static void blit_nearest(void) {
    const uint16_t *src = (const uint16_t *)s_disp_buf;
    const int dw = s_dest.w;
    const int scale = s_scale;
    for (uint32_t y = 0; y < kScrH; y++) {
        uint16_t *row = s_upscaled + (y * (uint32_t)scale) * (uint32_t)dw;
        for (uint32_t x = 0; x < kScrW; x++) {
            uint16_t c = src[y * kScrW + x];
            uint16_t *p = row + x * (uint32_t)scale;
            for (int sx = 0; sx < scale; sx++)
                p[sx] = c;
        }
        for (int sy = 1; sy < scale; sy++)
            memcpy(row + sy * dw, row, (size_t)dw * sizeof(uint16_t));
    }
}

static void my_disp_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    (void)area;
    (void)color_p;
    blit_nearest();
    SDL_UpdateTexture(s_texture, nullptr, s_upscaled, s_dest.w * (int)sizeof(uint16_t));
    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderCopy(s_renderer, s_texture, nullptr, &s_dest);
    SDL_RenderPresent(s_renderer);
    lv_disp_flush_ready(drv);
}

static void my_touchpad_read(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    (void)drv;
    data->point.x = (lv_coord_t)s_touch_x;
    data->point.y = (lv_coord_t)s_touch_y;
    data->state   = s_pointer_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void classify_swipe_on_release(void) {
    uint32_t now = millis();
    uint32_t dur = now - s_touch_down_ms;
    int16_t dx = (int16_t)s_touch_lx - (int16_t)s_touch_sx;
    int16_t dy = (int16_t)s_touch_ly - (int16_t)s_touch_sy;
    int adx = dx < 0 ? -dx : dx;
    int ady = dy < 0 ? -dy : dy;

    if (dur >= SWIPE_TIME_MIN && dur <= SWIPE_TIME_MAX
        && adx >= SWIPE_MIN_DIST && adx >= ady + SWIPE_DOMINANCE) {
        s_last_gesture = (dx < 0) ? GESTURE_SLIDE_LEFT : GESTURE_SLIDE_RIGHT;
    } else if (dur >= SWIPE_TIME_MIN && dur <= SWIPE_TIME_MAX
               && ady >= SWIPE_MIN_DIST && ady >= adx + SWIPE_DOMINANCE) {
        s_last_gesture = (dy < 0) ? GESTURE_SLIDE_UP : GESTURE_SLIDE_DOWN;
    }
}

static void pointer_down_at(int x, int y) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= (int)kScrW) x = (int)kScrW - 1;
    if (y >= (int)kScrH) y = (int)kScrH - 1;
    s_touch_x = (uint16_t)x;
    s_touch_y = (uint16_t)y;
    s_pointer_down = true;
    if (!s_touch_down) {
        s_touch_sx = s_touch_x;
        s_touch_sy = s_touch_y;
        s_touch_down_ms = millis();
        s_touch_down = true;
    }
    s_touch_lx = s_touch_x;
    s_touch_ly = s_touch_y;

    if (carousel_current() == 3 && app_game_is_running()) {
        app_game_touch_update((int)s_touch_x);
    }
}

static void pointer_up(void) {
    s_pointer_down = false;
    if (s_touch_down) {
        classify_swipe_on_release();
        s_touch_down = false;
    }
}

static void window_to_lcd(int wx, int wy, int *lx, int *ly) {
    float px = 0, py = 0;
    SDL_RenderWindowToLogical(s_renderer, wx, wy, &px, &py);
    *lx = (int)((px - (float)s_dest.x) * (float)kScrW / (float)s_dest.w);
    *ly = (int)((py - (float)s_dest.y) * (float)kScrH / (float)s_dest.h);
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

static void dispatch_gesture(uint8_t g) {
    if (g == GESTURE_NONE) return;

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
            if (!carousel_is_on_ground_row())
                break;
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

static void sim_tap(int x, int y) {
    pointer_down_at(x, y);
    for (int i = 0; i < 12; i++) {
        SDL_Delay(5);
        lv_timer_handler();
    }
    pointer_up();
    for (int i = 0; i < 12; i++) {
        SDL_Delay(5);
        lv_timer_handler();
    }
}

static void gesture_dispatch_cb(lv_timer_t *t) {
    (void)t;
    uint8_t g = s_last_gesture;
    if (g == GESTURE_NONE) return;
    s_last_gesture = GESTURE_NONE;
    dispatch_gesture(g);
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    /* Nearest-neighbor is applied on the CPU. GPU linear filtering on a 320×240
     * texture is what made the window look blurry on Retina. */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");

    s_window = SDL_CreateWindow(
        "Kirby GUI sim  320x240  —  arrows / 1-4  |  drag to swipe",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        (int)(kScrW * WIN_SCALE), (int)(kScrH * WIN_SCALE),
        SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_SHOWN);
    if (!s_window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return 1;
    }

    s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!s_renderer) {
        s_renderer = SDL_CreateRenderer(s_window, -1, 0);
    }
    if (!s_renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return 1;
    }

    int out_w = 0, out_h = 0;
    SDL_GetRendererOutputSize(s_renderer, &out_w, &out_h);
    s_scale = out_w / (int)kScrW;
    int scale_y = out_h / (int)kScrH;
    if (scale_y < s_scale) s_scale = scale_y;
    if (s_scale < 1) s_scale = 1;
    s_dest.w = (int)kScrW * s_scale;
    s_dest.h = (int)kScrH * s_scale;
    s_dest.x = (out_w - s_dest.w) / 2;
    s_dest.y = (out_h - s_dest.h) / 2;

    s_upscaled = (uint16_t *)malloc((size_t)s_dest.w * (size_t)s_dest.h * sizeof(uint16_t));
    if (!s_upscaled) {
        fprintf(stderr, "Failed to allocate %dx%d upscale buffer\n", s_dest.w, s_dest.h);
        return 1;
    }

    s_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_RGB565,
                                  SDL_TEXTUREACCESS_STREAMING, s_dest.w, s_dest.h);
    if (!s_texture) {
        fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetTextureScaleMode(s_texture, SDL_ScaleModeNearest);

    printf("[kirby-sim] drawable %dx%d, integer scale %dx\n", out_w, out_h, s_scale);

    lv_init();

    lv_disp_draw_buf_init(&s_draw_buf, s_disp_buf, s_disp_buf, kBufSize);
    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res     = (lv_coord_t)kScrW;
    s_disp_drv.ver_res     = (lv_coord_t)kScrH;
    s_disp_drv.flush_cb    = my_disp_flush;
    s_disp_drv.draw_buf    = &s_draw_buf;
    s_disp_drv.direct_mode = 1;
    lv_disp_drv_register(&s_disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    indev_drv.long_press_time = 350;
    indev_drv.long_press_repeat_time = 100;
    lv_indev_drv_register(&indev_drv);

    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_black(), 0);

    time_service_init();
    audio_service_init();

    lv_obj_t *scr_clockalarm = app_clockalarm_create();
    printf("[kirby-sim] clock ready\n");
    fflush(stdout);
    lv_obj_t *scr_weather    = app_weather_create();
    printf("[kirby-sim] weather ready\n");
    fflush(stdout);
    lv_obj_t *scr_stopwatch  = app_stopwatch_create();
    printf("[kirby-sim] stopwatch ready\n");
    fflush(stdout);
    lv_obj_t *scr_game       = app_game_create();
    printf("[kirby-sim] game ready\n");
    fflush(stdout);

    lv_obj_t *all_screens[] = {scr_clockalarm, scr_weather, scr_stopwatch, scr_game};
    carousel_init(all_screens, 4);
    lv_disp_load_scr(scr_clockalarm);

    const char *page_env = getenv("KIRBY_SIM_PAGE");
    if (page_env && page_env[0]) {
        int page = atoi(page_env);
        carousel_jump(page);
    }
    const char *swipe_env = getenv("KIRBY_SIM_SWIPE");
    if (swipe_env && swipe_env[0]) {
        char sequence[64];
        snprintf(sequence, sizeof(sequence), "%s", swipe_env);
        for (char *part = strtok(sequence, ","); part; part = strtok(NULL, ",")) {
            if (strcmp(part, "up") == 0)
                dispatch_gesture(GESTURE_SLIDE_UP);
            else if (strcmp(part, "down") == 0)
                dispatch_gesture(GESTURE_SLIDE_DOWN);
            else if (strcmp(part, "left") == 0)
                dispatch_gesture(GESTURE_SLIDE_LEFT);
            else if (strcmp(part, "right") == 0)
                dispatch_gesture(GESTURE_SLIDE_RIGHT);
        }
    }

    lv_timer_create(gesture_dispatch_cb, 40, NULL);

    printf("[kirby-sim] Ready — Left/Right change apps, Up/Down in-app, 1-4 jump, drag to swipe\n");
    fflush(stdout);
    lv_timer_handler();
    printf("[kirby-sim] first frame ok\n");
    fflush(stdout);

    const char *click_env = getenv("KIRBY_SIM_CLICK");
    if (click_env && click_env[0]) {
        int cx = 160, cy = 156;
        sscanf(click_env, "%d,%d", &cx, &cy);
        pointer_down_at(cx, cy);
        lv_timer_handler();
        pointer_up();
        for (int i = 0; i < 4; i++)
            lv_timer_handler();
    }

    const char *press_env = getenv("KIRBY_SIM_PRESS");
    if (press_env && press_env[0]) {
        int px = 60, py = 38;
        if (sscanf(press_env, "%d,%d", &px, &py) != 2) return 1;
        pointer_down_at(px, py);
        for (int i = 0; i < 40; i++) {
            SDL_Delay(5);
            lv_timer_handler();
        }
    }

    if (getenv("KIRBY_SIM_CHECK_CONTROLS")) {
        lv_obj_t *button = s_ca_hour_step.btn_up;
        lv_obj_t *image = lv_obj_get_child(button, 0);
        lv_event_send(button, LV_EVENT_PRESSED, nullptr);
        if (lv_obj_get_style_img_recolor_opa(image, 0) != LV_OPA_COVER) return 2;
        if (lv_color_to32(lv_obj_get_style_img_recolor(image, 0)) != lv_color_to32(KIRBY_BG_DEEP)) return 3;
        lv_event_send(button, LV_EVENT_RELEASED, nullptr);
        if (lv_obj_get_style_img_recolor_opa(image, 0) != LV_OPA_TRANSP) return 4;
        lv_event_send(button, LV_EVENT_PRESSED, nullptr);
        lv_event_send(button, LV_EVENT_PRESS_LOST, nullptr);
        if (lv_obj_get_style_img_recolor_opa(image, 0) != LV_OPA_TRANSP) return 5;
        lv_color_t fills[] = {BTN_PINK, BTN_ORANGE, BTN_GRAY, BTN_RED};
        for (lv_color_t fill : fills) {
            ui_btn_recolor(s_sw_start_btn, fill);
            if (lv_color_brightness(lv_obj_get_style_bg_color(s_sw_start_btn, 0)) > 140) return 6;
        }
        ui_btn_recolor(s_sw_start_btn, BTN_PINK);
        printf("[kirby-sim] control checks passed\n");
    }

    if (getenv("KIRBY_SIM_TEST_ALARM")) {
        dispatch_gesture(GESTURE_SLIDE_UP);
        for (int i = 0; i < 120 && ui_page_busy(s_ca_clock_cont, s_ca_alarm_cont); i++) {
            SDL_Delay(5);
            lv_timer_handler();
        }
        lv_timer_handler();
        if (s_ca_view != CA_VIEW_ALARM) return 7;

        printf("[kirby-sim] alarm view active, toggle hidden=%d cont_y=%d btn_y=%d\n",
               lv_obj_has_flag(s_ca_alm_toggle_btn, LV_OBJ_FLAG_HIDDEN),
               (int)lv_obj_get_y(s_ca_alarm_cont), (int)lv_obj_get_y(s_ca_alm_toggle_btn));

        lv_obj_t *tgl_lbl = lv_obj_get_child(s_ca_alm_toggle_btn, 0);
        sim_tap(160, 208);
        if (!s_ca_alm_active) return 8;
        if (strcmp(lv_label_get_text(tgl_lbl), "Armed") != 0) return 9;

        sim_tap(160, 208);
        if (s_ca_alm_active) return 10;
        if (strcmp(lv_label_get_text(tgl_lbl), "Off") != 0) return 11;
        printf("[kirby-sim] alarm toggle checks passed\n");
    }

    if (getenv("KIRBY_SIM_TEST_FIRE")) {
        struct tm nt;
        if (!time_get(&nt)) return 12;
        /* The sim runs on NTP. Switch to the manual clock and re-align it to
         * second 0 of the current minute so the fired-time window (sec < 30)
         * is hit deterministically. */
        bool saved_ntp = s_use_ntp;
        s_use_ntp = false;
        uint32_t now_ms = millis();
        uint32_t e  = (uint32_t)((now_ms - s_clock_origin_ms) / 1000);
        uint32_t e0 = e - (e % 60);
        s_clock_origin_ms = now_ms - e0 * 1000u;

        struct tm tt;
        if (!time_get(&tt)) return 12;
        s_ca_alm_hour = tt.tm_hour;
        s_ca_alm_min  = tt.tm_min;
        s_ca_alm_pm   = tt.tm_hour >= 12;
        int h12 = tt.tm_hour % 12; if (h12 == 0) h12 = 12;
        s_ca_hour12 = h12;
        s_ca_alm_active = true;
        _ca_refresh_alarm_lbl();

        bool fired = false;
        /* Drive the alarm-check callback directly so the fired state does not
         * depend on the 1 s LVGL timer landing during the pump loop. */
        for (int i = 0; i < 60 && !fired; i++) {
            _ca_alarm_check_cb(NULL);
            SDL_Delay(10);
            lv_timer_handler();
            fired = app_clockalarm_is_alarm_firing();
        }
        s_use_ntp = saved_ntp;
        if (!fired) return 13;

        sim_tap(160, 162);
        if (lv_obj_has_flag(s_ca_alert_cont, LV_OBJ_FLAG_HIDDEN) == false) return 14;
        if (app_clockalarm_is_alarm_firing()) return 15;
        printf("[kirby-sim] alarm fire/dismiss checks passed\n");
    }

    const char *shot = getenv("KIRBY_SIM_SHOT");
    if (shot && shot[0]) {
        lv_refr_now(nullptr);
        write_lcd_ppm(shot);
    }

    bool running = (getenv("KIRBY_SIM_SHOT_EXIT") == nullptr);
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (ev.button.button == SDL_BUTTON_LEFT) {
                        int lx, ly;
                        window_to_lcd(ev.button.x, ev.button.y, &lx, &ly);
                        pointer_down_at(lx, ly);
                    }
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (ev.button.button == SDL_BUTTON_LEFT)
                        pointer_up();
                    break;
                case SDL_MOUSEMOTION:
                    if (s_pointer_down) {
                        int lx, ly;
                        window_to_lcd(ev.motion.x, ev.motion.y, &lx, &ly);
                        pointer_down_at(lx, ly);
                    }
                    break;
                case SDL_KEYDOWN:
                    if (ev.key.repeat) break;
                    switch (ev.key.keysym.sym) {
                        case SDLK_ESCAPE:
                        case SDLK_q:
                            running = false;
                            break;
                        case SDLK_RIGHT:
                            dispatch_gesture(GESTURE_SLIDE_LEFT);
                            break;
                        case SDLK_LEFT:
                            dispatch_gesture(GESTURE_SLIDE_RIGHT);
                            break;
                        case SDLK_UP:
                            dispatch_gesture(GESTURE_SLIDE_UP);
                            break;
                        case SDLK_DOWN:
                            dispatch_gesture(GESTURE_SLIDE_DOWN);
                            break;
                        case SDLK_1:
                            carousel_goto_index(0);
                            break;
                        case SDLK_2:
                            carousel_goto_index(1);
                            break;
                        case SDLK_3:
                            carousel_goto_index(2);
                            break;
                        case SDLK_4:
                            carousel_goto_index(3);
                            break;
                        default:
                            break;
                    }
                    break;
                default:
                    break;
            }
        }

        lv_timer_handler();
        audio_service_update();
        SDL_Delay(5);
    }

    audio_service_shutdown();
    SDL_DestroyTexture(s_texture);
    SDL_DestroyRenderer(s_renderer);
    SDL_DestroyWindow(s_window);
    free(s_upscaled);
    SDL_Quit();
    return 0;
}
