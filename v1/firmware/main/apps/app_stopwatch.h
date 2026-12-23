#ifndef APP_STOPWATCH_H
#define APP_STOPWATCH_H

#include <lvgl.h>
#include <Arduino.h>
#include <Preferences.h>
#include "src/kirby_font.h"
#include "ui/ui_helpers.h"
#include "ui/phos_clock.h"
#include "ui/phos_stepper.h"
#include "services/audio_service.h"

#define SW_VIEW_STOPWATCH  0
#define SW_VIEW_TIMER      1

typedef enum { TIMER_IDLE = 0, TIMER_RUNNING, TIMER_FIRED } timer_state_t;

static lv_obj_t *s_sw_screen;
static lv_obj_t *s_sw_sky;

static lv_obj_t *s_sw_main_cont;
static phos_strip_t s_sw_time;
static lv_obj_t *s_sw_start_btn;
static lv_obj_t *s_sw_reset_btn;

static lv_obj_t *s_sw_timer_cont;
static phos_stepper_t s_sw_tmr_min_step;
static phos_stepper_t s_sw_tmr_sec_step;
static lv_obj_t *s_sw_tmr_rollers_cont;
static lv_obj_t *s_sw_tmr_count_cont;
static phos_strip_t s_sw_tmr_countdown;
static lv_obj_t *s_sw_tmr_start_btn;
static lv_obj_t *s_sw_tmr_alert_cont;
static phos_strip_t s_sw_tmr_alert_time;
static lv_obj_t *s_sw_tmr_wake_lbl;

static int          s_sw_view         = SW_VIEW_STOPWATCH;

static bool         s_sw_running      = false;
static uint32_t     s_sw_start_ms     = 0;
static uint32_t     s_sw_accum_ms     = 0;

static timer_state_t s_tmr_state      = TIMER_IDLE;
static int           s_tmr_set_min    = 0;
static int           s_tmr_set_sec    = 5;
static uint32_t      s_tmr_end_ms     = 0;

static Preferences s_sw_prefs;
static bool        s_sw_prefs_ok;

static void _sw_prefs_save_timer(void) {
    if (!s_sw_prefs_ok) return;
    s_sw_prefs.putUChar("mi", (uint8_t)s_tmr_set_min);
    s_sw_prefs.putUChar("se", (uint8_t)s_tmr_set_sec);
}

static void _sw_prefs_init(void) {
    s_sw_prefs_ok = s_sw_prefs.begin("kirby_tmr", false);
    if (!s_sw_prefs_ok || !s_sw_prefs.isKey("mi")) return;
    int mi = (int)s_sw_prefs.getUChar("mi", 0);
    int se = (int)s_sw_prefs.getUChar("se", 5);
    if (mi >= 0 && mi <= 99) s_tmr_set_min = mi;
    if (se >= 0 && se <= 59) s_tmr_set_sec = se;
}

static uint32_t _sw_elapsed_ms(void) {
    if (s_sw_running)
        return s_sw_accum_ms + (millis() - s_sw_start_ms);
    return s_sw_accum_ms;
}

static void _sw_format_cs(char *buf, size_t len, uint32_t ms) {
    uint32_t cs   = (ms / 10) % 100;
    uint32_t secs = (ms / 1000) % 60;
    uint32_t mins = (ms / 60000) % 100;
    snprintf(buf, len, "%02lu:%02lu.%02lu",
             (unsigned long)mins, (unsigned long)secs, (unsigned long)cs);
}

static void _sw_format_mmss(char *buf, size_t len, uint32_t ms) {
    uint32_t secs = (ms / 1000);
    uint32_t mins = secs / 60;
    secs = secs % 60;
    snprintf(buf, len, "%02lu:%02lu", (unsigned long)mins, (unsigned long)secs);
}

static void _sw_show_view(int v) {
    if (v == s_sw_view) return;
    if (ui_page_busy(s_sw_main_cont, s_sw_timer_cont)) return;
    lv_obj_t *from = (s_sw_view == SW_VIEW_STOPWATCH) ? s_sw_main_cont : s_sw_timer_cont;
    lv_obj_t *to   = (v == SW_VIEW_STOPWATCH) ? s_sw_main_cont : s_sw_timer_cont;
    /* Timer sits above the stopwatch — swipe up into the sky. */
    int dir = (v == SW_VIEW_TIMER) ? -1 : 1;
    s_sw_view = v;
    if (getenv("KIRBY_SIM_SHOT"))
        ui_page_jump(from, to, s_sw_sky, v == SW_VIEW_TIMER);
    else
        ui_page_slide(from, to, dir, s_sw_sky, v == SW_VIEW_TIMER);
}

static void _sw_update_start_btn(void) {
    if (s_sw_running) {
        ui_btn_relabel(s_sw_start_btn, "Stop");
        ui_btn_recolor(s_sw_start_btn, BTN_ORANGE);
    } else {
        ui_btn_relabel(s_sw_start_btn, s_sw_accum_ms > 0 ? "Resume" : "Start");
        ui_btn_recolor(s_sw_start_btn, BTN_GREEN);
    }
}

static void _tmr_show_rollers(bool show) {
    if (show) {
        lv_obj_clear_flag(s_sw_tmr_rollers_cont, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_sw_tmr_count_cont, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_sw_tmr_rollers_cont, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_sw_tmr_count_cont, LV_OBJ_FLAG_HIDDEN);
    }
}

static void _tmr_reset(void) {
    if (s_tmr_state == TIMER_FIRED) {
        audio_stop_alarm_song();
        ui_label_pulse_stop(s_sw_tmr_wake_lbl);
        lv_obj_add_flag(s_sw_tmr_alert_cont, LV_OBJ_FLAG_HIDDEN);
    }
    s_tmr_state = TIMER_IDLE;
    _tmr_show_rollers(true);
    ui_btn_relabel(s_sw_tmr_start_btn, "Start");
    ui_btn_recolor(s_sw_tmr_start_btn, BTN_GREEN);
    char buf[8];
    _sw_format_mmss(buf, sizeof(buf),
                    (uint32_t)(s_tmr_set_min * 60 + s_tmr_set_sec) * 1000u);
    phos_strip_set(&s_sw_tmr_countdown, buf);
}

static void _sw_tick_cb(lv_timer_t *t) {
    if (s_sw_running) {
        char buf[12];
        _sw_format_cs(buf, sizeof(buf), _sw_elapsed_ms());
        phos_strip_set(&s_sw_time, buf);
    }

    if (s_tmr_state == TIMER_RUNNING) {
        uint32_t now = millis();
        if (now >= s_tmr_end_ms) {
            s_tmr_state = TIMER_FIRED;
            phos_strip_set(&s_sw_tmr_countdown, "00:00");
            {
                char tbuf[8];
                snprintf(tbuf, sizeof(tbuf), "%02d:%02d", s_tmr_set_min, s_tmr_set_sec);
                phos_strip_set(&s_sw_tmr_alert_time, tbuf);
            }
            lv_obj_add_flag(s_sw_main_cont, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_sw_timer_cont, LV_OBJ_FLAG_HIDDEN);
            ui_world_sky_jump(s_sw_sky, true);
            lv_obj_clear_flag(s_sw_tmr_alert_cont, LV_OBJ_FLAG_HIDDEN);
            ui_label_pulse(s_sw_tmr_wake_lbl);
            carousel_goto_index(2);
            audio_start_alarm_song();
        } else {
            uint32_t remaining = s_tmr_end_ms - now;
            char buf[8];
            _sw_format_mmss(buf, sizeof(buf), remaining);
            phos_strip_set(&s_sw_tmr_countdown, buf);
        }
    }
}

static void _sw_start_cb(lv_event_t *e) {
    audio_play_ui_click();
    if (s_sw_running) {
        s_sw_accum_ms += millis() - s_sw_start_ms;
        s_sw_running   = false;
    } else {
        s_sw_start_ms = millis();
        s_sw_running  = true;
    }
    _sw_update_start_btn();
}

static void _sw_reset_cb(lv_event_t *e) {
    s_sw_running  = false;
    s_sw_accum_ms = 0;
    s_sw_start_ms = 0;
    phos_strip_set(&s_sw_time, "00:00.00");
    _sw_update_start_btn();
    audio_play_ui_click();
}

static void _tmr_step_changed(void) {
    if (s_tmr_state != TIMER_IDLE) return;
    _sw_prefs_save_timer();
}

static void _tmr_restore_start_lbl(lv_timer_t *t) {
    (void)t;
    if (s_tmr_state == TIMER_IDLE && s_sw_tmr_start_btn) {
        ui_btn_relabel(s_sw_tmr_start_btn, "Start");
        ui_btn_recolor(s_sw_tmr_start_btn, BTN_GREEN);
    }
}

static void _tmr_start_cb(lv_event_t *e) {
    if (s_tmr_state == TIMER_IDLE) {
        uint32_t total_ms = (uint32_t)(s_tmr_set_min * 60 + s_tmr_set_sec) * 1000u;
        if (total_ms == 0) {
            ui_btn_relabel(s_sw_tmr_start_btn, "SET TIME");
            ui_btn_recolor(s_sw_tmr_start_btn, BTN_ORANGE);
            lv_timer_t *flash = lv_timer_create(_tmr_restore_start_lbl, 900, NULL);
            lv_timer_set_repeat_count(flash, 1);
            audio_play_ui_click();
            return;
        }
        s_tmr_end_ms = millis() + total_ms;
        s_tmr_state  = TIMER_RUNNING;
        _tmr_show_rollers(false);
        ui_btn_relabel(s_sw_tmr_start_btn, "Cancel");
        ui_btn_recolor(s_sw_tmr_start_btn, BTN_ORANGE);
        audio_play_ui_click();
    } else {
        _tmr_reset();
        audio_play_ui_click();
    }
}

static void _tmr_dismiss_firing(void) {
    if (s_tmr_state != TIMER_FIRED) return;
    audio_stop_alarm_song();
    ui_label_pulse_stop(s_sw_tmr_wake_lbl);
    lv_obj_add_flag(s_sw_tmr_alert_cont, LV_OBJ_FLAG_HIDDEN);
    ui_page_jump(s_sw_view == SW_VIEW_STOPWATCH ? s_sw_timer_cont : s_sw_main_cont,
                 s_sw_view == SW_VIEW_STOPWATCH ? s_sw_main_cont : s_sw_timer_cont,
                 s_sw_sky, s_sw_view == SW_VIEW_TIMER);
    s_tmr_state = TIMER_IDLE;
    _tmr_show_rollers(true);
    ui_btn_relabel(s_sw_tmr_start_btn, "Start");
    ui_btn_recolor(s_sw_tmr_start_btn, BTN_GREEN);
    char buf[8];
    _sw_format_mmss(buf, sizeof(buf),
                    (uint32_t)(s_tmr_set_min * 60 + s_tmr_set_sec) * 1000u);
    phos_strip_set(&s_sw_tmr_countdown, buf);
}

static void _tmr_dismiss_cb(lv_event_t *e) {
    audio_play_ui_click();
    _tmr_dismiss_firing();
}

static void app_stopwatch_handle_swipe(uint8_t gesture) {
    if (s_tmr_state == TIMER_FIRED) return;
    if (ui_page_busy(s_sw_main_cont, s_sw_timer_cont)) return;
    if (gesture == GESTURE_SLIDE_UP && s_sw_view == SW_VIEW_STOPWATCH) {
        _sw_show_view(SW_VIEW_TIMER);
        audio_play_ui_swipe();
    } else if (gesture == GESTURE_SLIDE_DOWN && s_sw_view == SW_VIEW_TIMER) {
        _sw_show_view(SW_VIEW_STOPWATCH);
        audio_play_ui_swipe();
    }
}

static bool app_stopwatch_is_timer_firing(void) {
    return s_tmr_state == TIMER_FIRED;
}

static bool app_stopwatch_is_lower_view(void) {
    return s_sw_view == SW_VIEW_STOPWATCH
        && s_tmr_state != TIMER_FIRED
        && !ui_page_busy(s_sw_main_cont, s_sw_timer_cont);
}

static void app_stopwatch_dismiss_firing(void) {
    _tmr_dismiss_firing();
}

static void _sw_build_bg(lv_obj_t *parent) {
    ui_cloud_room(parent, UI_CLOUD_ROOM_STOPWATCH);
}

static lv_obj_t *app_stopwatch_create(void) {
    _sw_prefs_init();

    s_sw_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_sw_screen, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_bg_grad_dir(s_sw_screen, LV_GRAD_DIR_NONE, 0);
    lv_obj_clear_flag(s_sw_screen, LV_OBJ_FLAG_SCROLLABLE);
    s_sw_sky = ui_world_sky_create(s_sw_screen, 2);

    s_sw_main_cont = lv_obj_create(s_sw_screen);
    lv_obj_set_size(s_sw_main_cont, 320, 240);
    lv_obj_set_pos(s_sw_main_cont, 0, 0);
    lv_obj_set_style_bg_opa(s_sw_main_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_sw_main_cont, 0, 0);
    lv_obj_set_style_pad_all(s_sw_main_cont, 0, 0);
    lv_obj_clear_flag(s_sw_main_cont, LV_OBJ_FLAG_SCROLLABLE);

    _sw_build_bg(s_sw_main_cont);
    ui_room_pips(s_sw_main_cont, 2);

    phos_strip_create_centered(&s_sw_time, s_sw_main_cont, 48, "00:00.00", 2);
    if (s_sw_time.n >= 3)
        phos_colon_pulse(s_sw_time.img[2]);

    s_sw_start_btn = ui_btn(s_sw_main_cont, "Start", 16, UI_STAGE_BTN_Y, 136, UI_STAGE_BTN_H, BTN_GREEN);
    lv_obj_add_event_cb(s_sw_start_btn, _sw_start_cb, LV_EVENT_CLICKED, NULL);

    s_sw_reset_btn = ui_btn(s_sw_main_cont, "Reset", 168, UI_STAGE_BTN_Y, 136, UI_STAGE_BTN_H, BTN_GRAY);
    lv_obj_add_event_cb(s_sw_reset_btn, _sw_reset_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *hint = ui_hint(s_sw_main_cont, "^ TIMER", PHOS_PINK, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_RIGHT, -8, 8);

    s_sw_timer_cont = lv_obj_create(s_sw_screen);
    lv_obj_set_size(s_sw_timer_cont, 320, 240);
    lv_obj_set_pos(s_sw_timer_cont, 0, 0);
    lv_obj_set_style_bg_opa(s_sw_timer_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_sw_timer_cont, 0, 0);
    lv_obj_set_style_pad_all(s_sw_timer_cont, 0, 0);
    lv_obj_clear_flag(s_sw_timer_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_sw_timer_cont, LV_OBJ_FLAG_HIDDEN);

    ui_setting_face(s_sw_timer_cont);

    s_sw_tmr_rollers_cont = lv_obj_create(s_sw_timer_cont);
    lv_obj_set_size(s_sw_tmr_rollers_cont, 320, 176);
    lv_obj_set_pos(s_sw_tmr_rollers_cont, 0, 0);
    lv_obj_set_style_bg_opa(s_sw_tmr_rollers_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_sw_tmr_rollers_cont, 0, 0);
    lv_obj_set_style_pad_all(s_sw_tmr_rollers_cont, 0, 0);
    lv_obj_clear_flag(s_sw_tmr_rollers_cont, LV_OBJ_FLAG_SCROLLABLE);

    const lv_coord_t stw = PHOS_DIGIT_W * 2 + 8;
    const lv_coord_t stg = 40;
    const lv_coord_t stx = (320 - stw - stg - stw) / 2;

    lv_obj_t *min_lbl = lv_label_create(s_sw_tmr_rollers_cont);
    lv_label_set_text(min_lbl, "MIN");
    lv_obj_set_style_text_font(min_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(min_lbl, PHOS_CREAM, 0);
    lv_obj_set_pos(min_lbl, stx + (stw - 24) / 2, 6);

    lv_obj_t *sec_lbl = lv_label_create(s_sw_tmr_rollers_cont);
    lv_label_set_text(sec_lbl, "SEC");
    lv_obj_set_style_text_font(sec_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(sec_lbl, PHOS_CREAM, 0);
    lv_obj_set_pos(sec_lbl, stx + stw + stg + (stw - 24) / 2, 6);

    phos_stepper_create(&s_sw_tmr_min_step, s_sw_tmr_rollers_cont, stx, 26,
                        &s_tmr_set_min, 0, 99, _tmr_step_changed);
    phos_stepper_create(&s_sw_tmr_sec_step, s_sw_tmr_rollers_cont, stx + stw + stg, 26,
                        &s_tmr_set_sec, 0, 59, _tmr_step_changed);

    lv_obj_t *tmr_colon = lv_img_create(s_sw_tmr_rollers_cont);
    lv_img_set_src(tmr_colon, &phos_colon);
    lv_obj_set_pos(tmr_colon, stx + stw + (stg - PHOS_COLON_W) / 2, 26 + 24 + 16);
    lv_obj_clear_flag(tmr_colon, LV_OBJ_FLAG_CLICKABLE);
    phos_colon_pulse(tmr_colon);

    s_sw_tmr_count_cont = lv_obj_create(s_sw_timer_cont);
    lv_obj_set_size(s_sw_tmr_count_cont, 320, 192);
    lv_obj_set_pos(s_sw_tmr_count_cont, 0, 0);
    lv_obj_set_style_bg_opa(s_sw_tmr_count_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_sw_tmr_count_cont, 0, 0);
    lv_obj_set_style_pad_all(s_sw_tmr_count_cont, 0, 0);
    lv_obj_clear_flag(s_sw_tmr_count_cont, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s_sw_tmr_count_cont, LV_OBJ_FLAG_HIDDEN);

    phos_strip_create_centered(&s_sw_tmr_countdown, s_sw_tmr_count_cont, 64, "00:00",
                               PHOS_STRIP_GAP);
    if (s_sw_tmr_countdown.n >= 3)
        phos_colon_pulse(s_sw_tmr_countdown.img[2]);

    s_sw_tmr_start_btn = ui_btn(s_sw_timer_cont, "Start", 48, UI_SHEET_BTN_Y, 224, UI_STAGE_BTN_H, BTN_GREEN);
    lv_obj_add_event_cb(s_sw_tmr_start_btn, _tmr_start_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *tmr_hint = ui_hint(s_sw_timer_cont, "v WATCH", PHOS_PINK, 0);
    lv_obj_align(tmr_hint, LV_ALIGN_TOP_RIGHT, -8, 8);

    s_sw_tmr_alert_cont = lv_obj_create(s_sw_screen);
    lv_obj_set_size(s_sw_tmr_alert_cont, 320, 240);
    lv_obj_set_pos(s_sw_tmr_alert_cont, 0, 0);
    lv_obj_set_style_bg_color(s_sw_tmr_alert_cont, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_bg_opa(s_sw_tmr_alert_cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_sw_tmr_alert_cont, 0, 0);
    lv_obj_set_style_pad_all(s_sw_tmr_alert_cont, 0, 0);
    lv_obj_clear_flag(s_sw_tmr_alert_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_sw_tmr_alert_cont, LV_OBJ_FLAG_HIDDEN);
    ui_setting_face(s_sw_tmr_alert_cont);

    s_sw_tmr_wake_lbl = lv_label_create(s_sw_tmr_alert_cont);
    lv_obj_set_style_text_font(s_sw_tmr_wake_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_sw_tmr_wake_lbl, PHOS_GOLD, 0);
    lv_obj_set_style_text_letter_space(s_sw_tmr_wake_lbl, 1, 0);
    lv_label_set_text(s_sw_tmr_wake_lbl, "TIME UP");
    lv_obj_align(s_sw_tmr_wake_lbl, LV_ALIGN_TOP_MID, 0, 8);

    phos_strip_create_centered(&s_sw_tmr_alert_time, s_sw_tmr_alert_cont, 48,
                               "00:00", PHOS_STRIP_GAP);
    if (s_sw_tmr_alert_time.n >= 3)
        phos_colon_pulse(s_sw_tmr_alert_time.img[2]);

    lv_obj_t *tmr_dismiss_btn = ui_btn(s_sw_tmr_alert_cont, "Dismiss", 70, UI_STAGE_BTN_Y, 180, 44, BTN_RED);
    lv_obj_add_event_cb(tmr_dismiss_btn, _tmr_dismiss_cb, LV_EVENT_CLICKED, NULL);

    _tmr_reset();

    if (getenv("KIRBY_SIM_FIRE")) {
        char tbuf[8];
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", s_tmr_set_min, s_tmr_set_sec);
        phos_strip_set(&s_sw_tmr_alert_time, tbuf);
        lv_obj_add_flag(s_sw_main_cont, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_sw_timer_cont, LV_OBJ_FLAG_HIDDEN);
        ui_world_sky_jump(s_sw_sky, true);
        lv_obj_clear_flag(s_sw_tmr_alert_cont, LV_OBJ_FLAG_HIDDEN);
        ui_label_pulse(s_sw_tmr_wake_lbl);
    } else if (getenv("KIRBY_SIM_TIMER_RUN")) {
        uint32_t total_ms = (uint32_t)(s_tmr_set_min * 60 + s_tmr_set_sec) * 1000u;
        if (total_ms == 0) total_ms = 5000;
        s_tmr_end_ms = millis() + total_ms;
        s_tmr_state  = TIMER_RUNNING;
        _tmr_show_rollers(false);
        ui_btn_relabel(s_sw_tmr_start_btn, "Cancel");
        ui_btn_recolor(s_sw_tmr_start_btn, BTN_ORANGE);
    }

    lv_timer_create(_sw_tick_cb, 50, NULL);

    return s_sw_screen;
}
#endif
