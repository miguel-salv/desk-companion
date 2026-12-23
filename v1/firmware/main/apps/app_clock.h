#ifndef APP_CLOCK_H
#define APP_CLOCK_H

#include <lvgl.h>
#include <Arduino.h>
#include <Preferences.h>
#include "src/kirby_font.h"
#include "ui/ui_helpers.h"
#include "ui/kirby_actor.h"
#include "ui/phos_clock.h"
#include "ui/phos_stepper.h"
#include "services/time_service.h"
#include "services/audio_service.h"

#define CA_VIEW_CLOCK  0
#define CA_VIEW_ALARM  1
#define CA_DEFAULT_HOUR  7
#define CA_DEFAULT_MIN   0

static lv_obj_t *s_ca_screen;
static lv_obj_t *s_ca_sky;

static lv_obj_t *s_ca_clock_cont;
static lv_obj_t *s_ca_alarm_cont;
static lv_obj_t *s_ca_alert_cont;

static lv_obj_t *s_ca_date_lbl;
static lv_obj_t *s_ca_armed_lbl;
static lv_obj_t *s_ca_ampm_lbl;
static lv_obj_t *s_ca_ampm_set_lbl;
static lv_obj_t *s_ca_alm_toggle_btn;
static phos_strip_t s_ca_alert_time;
static lv_obj_t *s_ca_alert_ampm;
static lv_obj_t *s_ca_alert_title;
static phos_stepper_t s_ca_hour_step;
static phos_stepper_t s_ca_min_step;

static int  s_ca_view           = CA_VIEW_CLOCK;
static int  s_ca_alm_hour       = CA_DEFAULT_HOUR;
static int  s_ca_hour12         = 7;
static bool s_ca_alm_pm         = false;
static int  s_ca_alm_min        = CA_DEFAULT_MIN;
static bool s_ca_alm_active     = false;
static bool s_ca_alm_firing     = false;
static int  s_ca_alm_last_fired = -1;

static Preferences s_ca_prefs;
static bool        s_ca_prefs_ok;

static const char *const CA_DAY_NAMES[] = {
    "SUN","MON","TUE","WED","THU","FRI","SAT"
};
static const char *const CA_MON_NAMES[] = {
    "JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"
};

static void _ca_hour12_from_24(void) {
    int h = s_ca_alm_hour;
    if (h < 0) h = 0;
    if (h > 23) h = 23;
    s_ca_alm_pm = (h >= 12);
    h = h % 12;
    if (h == 0) h = 12;
    s_ca_hour12 = h;
}

static void _ca_hour24_from_12(void) {
    int h = s_ca_hour12 % 12;
    s_ca_alm_hour = h + (s_ca_alm_pm ? 12 : 0);
}

static void _ca_refresh_ampm_set(void) {
    if (s_ca_ampm_set_lbl)
        lv_label_set_text(s_ca_ampm_set_lbl, s_ca_alm_pm ? "PM" : "AM");
}

static void _ca_refresh_alarm_lbl(void) {
    if (!s_ca_armed_lbl) return;
    if (!s_ca_alm_active) {
        lv_label_set_text(s_ca_armed_lbl, "");
        return;
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d %s", s_ca_hour12, s_ca_alm_min,
             s_ca_alm_pm ? "PM" : "AM");
    lv_label_set_text(s_ca_armed_lbl, buf);
}

static void _ca_prefs_save(void) {
    if (!s_ca_prefs_ok) return;
    s_ca_prefs.putUChar("h", (uint8_t)s_ca_alm_hour);
    s_ca_prefs.putUChar("m", (uint8_t)s_ca_alm_min);
    s_ca_prefs.putBool("on", s_ca_alm_active);
}

static void _ca_prefs_init(void) {
    s_ca_prefs_ok = s_ca_prefs.begin("kirby_alm", false);
    if (!s_ca_prefs_ok || !s_ca_prefs.isKey("h")) return;
    int h = (int)s_ca_prefs.getUChar("h", (uint8_t)CA_DEFAULT_HOUR);
    int m = (int)s_ca_prefs.getUChar("m", (uint8_t)CA_DEFAULT_MIN);
    if (h >= 0 && h <= 23) s_ca_alm_hour = h;
    if (m >= 0 && m <= 59) s_ca_alm_min = m;
    s_ca_alm_active       = s_ca_prefs.getBool("on", false);
}

static void _ca_sync_alarm_btn_visual(void) {
    if (!s_ca_alm_toggle_btn) return;
    if (s_ca_alm_active) {
        ui_btn_relabel(s_ca_alm_toggle_btn, "Armed");
        ui_btn_recolor(s_ca_alm_toggle_btn, BTN_GREEN);
    } else {
        ui_btn_relabel(s_ca_alm_toggle_btn, "Off");
        ui_btn_recolor(s_ca_alm_toggle_btn, BTN_GRAY);
    }
}

static void _ca_show_view(int v, bool slide) {
    lv_obj_t *clock = s_ca_clock_cont;
    lv_obj_t *alarm = s_ca_alarm_cont;
    if (v == s_ca_view) {
        if (!slide)
            ui_page_jump(v == CA_VIEW_CLOCK ? alarm : clock,
                         v == CA_VIEW_CLOCK ? clock : alarm,
                         s_ca_sky, v == CA_VIEW_ALARM);
        return;
    }
    lv_obj_t *from = (s_ca_view == CA_VIEW_CLOCK) ? clock : alarm;
    lv_obj_t *to   = (v == CA_VIEW_CLOCK) ? clock : alarm;
    /* Alarm sits above the clock — swipe up into the sky. */
    int dir = (v == CA_VIEW_ALARM) ? -1 : 1;
    s_ca_view = v;
    if (slide)
        ui_page_slide(from, to, dir, s_ca_sky, v == CA_VIEW_ALARM);
    else
        ui_page_jump(from, to, s_ca_sky, v == CA_VIEW_ALARM);
}

static void _ca_clock_timer_cb(lv_timer_t *t) {
    char tbuf[6];
    struct tm tm;
    if (time_get(&tm)) {
        int h = tm.tm_hour;
        int h12 = h % 12;
        if (h12 == 0) h12 = 12;
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", h12, tm.tm_min);
        phos_time_set(tbuf);
        if (s_ca_ampm_lbl)
            lv_label_set_text(s_ca_ampm_lbl, (h >= 12) ? "P\nM" : "A\nM");

        char dbuf[16];
        snprintf(dbuf, sizeof(dbuf), "%s %s %d",
                 CA_DAY_NAMES[tm.tm_wday],
                 CA_MON_NAMES[tm.tm_mon],
                 tm.tm_mday);
        lv_label_set_text(s_ca_date_lbl, dbuf);
    } else {
        phos_time_set("--:--");
        if (s_ca_ampm_lbl)
            lv_label_set_text(s_ca_ampm_lbl, "-\n-");
    }
}

static void _ca_stop_firing(void);

static void _ca_alarm_check_cb(lv_timer_t *t) {
    struct tm tm;
    if (!time_get(&tm)) return;

    int now_enc = tm.tm_hour * 60 + tm.tm_min;
    int alm_enc = s_ca_alm_hour * 60 + s_ca_alm_min;
    if (now_enc != alm_enc)
        s_ca_alm_last_fired = -1;
    if (!s_ca_alm_active || s_ca_alm_firing) return;

    if (now_enc == alm_enc && tm.tm_sec < 30 && s_ca_alm_last_fired != now_enc) {
        s_ca_alm_last_fired = now_enc;
        s_ca_alm_firing     = true;
        {
            char buf[6];
            snprintf(buf, sizeof(buf), "%02d:%02d", s_ca_hour12, s_ca_alm_min);
            phos_strip_set(&s_ca_alert_time, buf);
            if (s_ca_alert_ampm)
                lv_label_set_text(s_ca_alert_ampm, s_ca_alm_pm ? "P\nM" : "A\nM");
        }
        lv_obj_add_flag(s_ca_clock_cont, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_ca_alarm_cont, LV_OBJ_FLAG_HIDDEN);
        ui_world_sky_jump(s_ca_sky, true);
        lv_obj_clear_flag(s_ca_alert_cont, LV_OBJ_FLAG_HIDDEN);
        ui_label_pulse(s_ca_alert_title);
        carousel_pull_clock();
        audio_start_alarm_song();
    }
}

static void _ca_step_changed(void) {
    if (s_ca_alm_firing) return;
    _ca_hour24_from_12();
    _ca_refresh_alarm_lbl();
    _ca_prefs_save();
}

static void _ca_ampm_set_cb(lv_event_t *e) {
    if (s_ca_alm_firing) return;
    s_ca_alm_pm = !s_ca_alm_pm;
    _ca_hour24_from_12();
    _ca_refresh_ampm_set();
    _ca_refresh_alarm_lbl();
    _ca_prefs_save();
    audio_play_ui_click();
}

static void _ca_toggle_cb(lv_event_t *e) {
    if (s_ca_alm_firing) return;
    s_ca_alm_active = !s_ca_alm_active;
    _ca_sync_alarm_btn_visual();
    _ca_refresh_alarm_lbl();
    _ca_prefs_save();
    audio_play_ui_click();
}

static void _ca_stop_firing(void) {
    s_ca_alm_firing = false;
    ui_label_pulse_stop(s_ca_alert_title);
    lv_obj_add_flag(s_ca_alert_cont, LV_OBJ_FLAG_HIDDEN);
    ui_page_jump(s_ca_view == CA_VIEW_CLOCK ? s_ca_alarm_cont : s_ca_clock_cont,
                 s_ca_view == CA_VIEW_CLOCK ? s_ca_clock_cont : s_ca_alarm_cont,
                 s_ca_sky, s_ca_view == CA_VIEW_ALARM);
    audio_stop_alarm_song();
    _ca_sync_alarm_btn_visual();
    _ca_refresh_alarm_lbl();
}

static void _ca_dismiss_cb(lv_event_t *e) {
    audio_play_ui_click();
    _ca_stop_firing();
}

static void app_clockalarm_handle_swipe(uint8_t gesture) {
    if (s_ca_alm_firing) return;
    if (ui_page_busy(s_ca_clock_cont, s_ca_alarm_cont)) return;
    bool slide = getenv("KIRBY_SIM_SHOT") == NULL;
    if (gesture == GESTURE_SLIDE_UP   && s_ca_view == CA_VIEW_CLOCK) {
        _ca_show_view(CA_VIEW_ALARM, slide);
        audio_play_ui_swipe();
    } else if (gesture == GESTURE_SLIDE_DOWN && s_ca_view == CA_VIEW_ALARM) {
        _ca_show_view(CA_VIEW_CLOCK, slide);
        audio_play_ui_swipe();
    }
}

static void app_clockalarm_show_clock_view(void) {
    _ca_show_view(CA_VIEW_CLOCK, false);
}

static bool app_clockalarm_is_lower_view(void) {
    return s_ca_view == CA_VIEW_CLOCK
        && !s_ca_alm_firing
        && !ui_page_busy(s_ca_clock_cont, s_ca_alarm_cont);
}

static bool app_clockalarm_is_alarm_firing(void) {
    return s_ca_alm_firing;
}

static void app_clockalarm_dismiss_firing(void) {
    if (s_ca_alm_firing) _ca_stop_firing();
}

static lv_obj_t *app_clockalarm_create(void) {
    _ca_prefs_init();
    _ca_hour12_from_24();

    s_ca_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_ca_screen, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_bg_grad_dir(s_ca_screen, LV_GRAD_DIR_NONE, 0);
    lv_obj_clear_flag(s_ca_screen, LV_OBJ_FLAG_SCROLLABLE);
    s_ca_sky = ui_world_sky_create(s_ca_screen, 0);

    s_ca_clock_cont = lv_obj_create(s_ca_screen);
    lv_obj_set_size(s_ca_clock_cont, 320, 240);
    lv_obj_set_pos(s_ca_clock_cont, 0, 0);
    lv_obj_set_style_bg_opa(s_ca_clock_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ca_clock_cont, 0, 0);
    lv_obj_set_style_pad_all(s_ca_clock_cont, 0, 0);
    lv_obj_clear_flag(s_ca_clock_cont, LV_OBJ_FLAG_SCROLLABLE);

    ui_cloud_room(s_ca_clock_cont, UI_CLOUD_ROOM_CLOCK);
    {
        lv_coord_t sw = phos_strip_width("--:--", PHOS_STRIP_GAP);
        lv_coord_t amw = 16;
        lv_coord_t amh = 16 + 2 + 16;
        lv_coord_t x = (320 - (sw + 6 + amw)) / 2;
        phos_time_create_at(s_ca_clock_cont, x, 40);
        s_ca_ampm_lbl = lv_label_create(s_ca_clock_cont);
        lv_obj_set_style_text_font(s_ca_ampm_lbl, KIRBY_FONT_MEDIUM, 0);
        lv_obj_set_style_text_color(s_ca_ampm_lbl, PHOS_GOLD, 0);
        lv_obj_set_style_text_line_space(s_ca_ampm_lbl, 2, 0);
        lv_label_set_text(s_ca_ampm_lbl, "A\nM");
        lv_obj_set_pos(s_ca_ampm_lbl, x + sw + 6, 40 + PHOS_DIGIT_H - amh);
    }
    kirby_actor_create(s_ca_clock_cont, 128, 132, true);
    ui_stage_star(s_ca_clock_cont, 96, 168);
    ui_stage_star(s_ca_clock_cont, 216, 168);
    ui_room_pips(s_ca_clock_cont, 0);

    s_ca_date_lbl = lv_label_create(s_ca_clock_cont);
    lv_obj_set_style_text_font(s_ca_date_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_ca_date_lbl, PHOS_CREAM, 0);
    lv_obj_set_style_text_letter_space(s_ca_date_lbl, 1, 0);
    lv_label_set_text(s_ca_date_lbl, "---");
    lv_obj_set_pos(s_ca_date_lbl, 8, 8);

    s_ca_armed_lbl = lv_label_create(s_ca_clock_cont);
    lv_obj_set_style_text_font(s_ca_armed_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_ca_armed_lbl, PHOS_GOLD, 0);
    lv_obj_set_style_text_letter_space(s_ca_armed_lbl, 1, 0);
    lv_label_set_text(s_ca_armed_lbl, "");
    lv_obj_set_pos(s_ca_armed_lbl, 8, 20);

    lv_obj_t *clk_hint = lv_label_create(s_ca_clock_cont);
    lv_label_set_text(clk_hint, "^ ALARM");
    lv_obj_set_style_text_font(clk_hint, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(clk_hint, PHOS_PINK, 0);
    lv_obj_set_style_text_letter_space(clk_hint, 1, 0);
    lv_obj_align(clk_hint, LV_ALIGN_TOP_RIGHT, -8, 8);

    s_ca_alarm_cont = lv_obj_create(s_ca_screen);
    lv_obj_set_size(s_ca_alarm_cont, 320, 240);
    lv_obj_set_pos(s_ca_alarm_cont, 0, 0);
    lv_obj_set_style_bg_opa(s_ca_alarm_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ca_alarm_cont, 0, 0);
    lv_obj_set_style_pad_all(s_ca_alarm_cont, 0, 0);
    lv_obj_clear_flag(s_ca_alarm_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_ca_alarm_cont, LV_OBJ_FLAG_HIDDEN);

    ui_setting_face(s_ca_alarm_cont);

    const lv_coord_t stw = PHOS_DIGIT_W * 2 + 8;
    const lv_coord_t stg = 24;
    const lv_coord_t amw = 44;
    const lv_coord_t amg = 10;
    const lv_coord_t stx = (320 - stw - stg - stw - amg - amw) / 2;
    const lv_coord_t amx = stx + stw + stg + stw + amg;
    const lv_coord_t bh = 24;
    const lv_coord_t pad = 16;
    const lv_coord_t sty = 26;

    lv_obj_t *hlab = lv_label_create(s_ca_alarm_cont);
    lv_obj_set_style_text_font(hlab, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(hlab, PHOS_CREAM, 0);
    lv_label_set_text(hlab, "HOUR");
    lv_obj_set_pos(hlab, stx + (stw - 32) / 2, 6);

    lv_obj_t *mlab = lv_label_create(s_ca_alarm_cont);
    lv_obj_set_style_text_font(mlab, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(mlab, PHOS_CREAM, 0);
    lv_label_set_text(mlab, "MIN");
    lv_obj_set_pos(mlab, stx + stw + stg + (stw - 24) / 2, 6);

    lv_obj_t *alab = lv_label_create(s_ca_alarm_cont);
    lv_obj_set_style_text_font(alab, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(alab, PHOS_CREAM, 0);
    lv_label_set_text(alab, "AMPM");
    lv_obj_set_pos(alab, amx + (amw - 32) / 2, sty + bh + pad - 16);

    phos_stepper_create(&s_ca_hour_step, s_ca_alarm_cont, stx, sty,
                        &s_ca_hour12, 1, 12, _ca_step_changed);
    phos_stepper_create(&s_ca_min_step, s_ca_alarm_cont, stx + stw + stg, sty,
                        &s_ca_alm_min, 0, 59, _ca_step_changed);

    lv_obj_t *alm_colon = lv_img_create(s_ca_alarm_cont);
    lv_img_set_src(alm_colon, &phos_colon);
    lv_obj_set_pos(alm_colon, stx + stw + (stg - PHOS_COLON_W) / 2, sty + bh + pad);
    lv_obj_clear_flag(alm_colon, LV_OBJ_FLAG_CLICKABLE);
    phos_colon_pulse(alm_colon);

    lv_obj_t *tile = lv_btn_create(s_ca_alarm_cont);
    lv_obj_set_pos(tile, amx, sty + bh + pad);
    lv_obj_set_size(tile, amw, PHOS_DIGIT_H);
    lv_obj_set_style_bg_color(tile, KIRBY_BG_DEEP, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(tile, KIRBY_PANEL, LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_dir(tile, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_radius(tile, 0, 0);
    lv_obj_set_style_border_color(tile, PHOS_GOLD, 0);
    lv_obj_set_style_border_width(tile, 1, 0);
    lv_obj_set_style_shadow_width(tile, 0, 0);
    lv_obj_set_style_pad_all(tile, 0, 0);
    lv_obj_add_event_cb(tile, _ca_ampm_set_cb, LV_EVENT_CLICKED, NULL);

    s_ca_ampm_set_lbl = lv_label_create(tile);
    lv_obj_set_style_text_font(s_ca_ampm_set_lbl, KIRBY_FONT_MEDIUM, 0);
    lv_obj_set_style_text_color(s_ca_ampm_set_lbl, PHOS_GOLD, 0);
    lv_label_set_text(s_ca_ampm_set_lbl, "AM");
    lv_obj_center(s_ca_ampm_set_lbl);

    s_ca_alm_toggle_btn = ui_btn(s_ca_alarm_cont, "Off", 48, UI_SHEET_BTN_Y, 224, UI_STAGE_BTN_H, BTN_GRAY);
    lv_obj_add_event_cb(s_ca_alm_toggle_btn, _ca_toggle_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *alm_hint = ui_hint(s_ca_alarm_cont, "v CLOCK", PHOS_PINK, 0);
    lv_obj_align(alm_hint, LV_ALIGN_TOP_RIGHT, -8, 8);

    s_ca_alert_cont = lv_obj_create(s_ca_screen);
    lv_obj_set_size(s_ca_alert_cont, 320, 240);
    lv_obj_set_pos(s_ca_alert_cont, 0, 0);
    lv_obj_set_style_bg_color(s_ca_alert_cont, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_bg_opa(s_ca_alert_cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_ca_alert_cont, 0, 0);
    lv_obj_set_style_pad_all(s_ca_alert_cont, 0, 0);
    lv_obj_clear_flag(s_ca_alert_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_ca_alert_cont, LV_OBJ_FLAG_HIDDEN);
    ui_setting_face(s_ca_alert_cont);

    s_ca_alert_title = lv_label_create(s_ca_alert_cont);
    lv_obj_set_style_text_font(s_ca_alert_title, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_ca_alert_title, PHOS_GOLD, 0);
    lv_obj_set_style_text_letter_space(s_ca_alert_title, 1, 0);
    lv_label_set_text(s_ca_alert_title, "ALARM");
    lv_obj_align(s_ca_alert_title, LV_ALIGN_TOP_MID, 0, 8);

    {
        lv_coord_t sw = phos_strip_width("00:00", PHOS_STRIP_GAP);
        lv_coord_t amw = 16;
        lv_coord_t amh = 16 + 2 + 16;
        lv_coord_t x = (320 - (sw + 6 + amw)) / 2;
        phos_strip_create(&s_ca_alert_time, s_ca_alert_cont, x, 48, "00:00",
                          PHOS_STRIP_GAP);
        if (s_ca_alert_time.n >= 3)
            phos_colon_pulse(s_ca_alert_time.img[2]);
        s_ca_alert_ampm = lv_label_create(s_ca_alert_cont);
        lv_obj_set_style_text_font(s_ca_alert_ampm, KIRBY_FONT_MEDIUM, 0);
        lv_obj_set_style_text_color(s_ca_alert_ampm, PHOS_GOLD, 0);
        lv_obj_set_style_text_line_space(s_ca_alert_ampm, 2, 0);
        lv_label_set_text(s_ca_alert_ampm, "A\nM");
        lv_obj_set_pos(s_ca_alert_ampm, x + sw + 6, 48 + PHOS_DIGIT_H - amh);
    }

    lv_obj_t *dismiss_btn = ui_btn(s_ca_alert_cont, "Dismiss", 70, UI_STAGE_BTN_Y, 180, 44, BTN_RED);
    lv_obj_add_event_cb(dismiss_btn, _ca_dismiss_cb, LV_EVENT_CLICKED, NULL);

    _ca_sync_alarm_btn_visual();
    _ca_refresh_ampm_set();
    _ca_refresh_alarm_lbl();
    if (getenv("KIRBY_SIM_ALARM_ON")) {
        s_ca_alm_active = true;
        _ca_sync_alarm_btn_visual();
        _ca_refresh_alarm_lbl();
    }
    if (getenv("KIRBY_SIM_FIRE")) {
        char buf[6];
        snprintf(buf, sizeof(buf), "%02d:%02d", s_ca_hour12, s_ca_alm_min);
        phos_strip_set(&s_ca_alert_time, buf);
        if (s_ca_alert_ampm)
            lv_label_set_text(s_ca_alert_ampm, s_ca_alm_pm ? "P\nM" : "A\nM");
        lv_obj_add_flag(s_ca_clock_cont, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_ca_alarm_cont, LV_OBJ_FLAG_HIDDEN);
        ui_world_sky_jump(s_ca_sky, true);
        lv_obj_clear_flag(s_ca_alert_cont, LV_OBJ_FLAG_HIDDEN);
        ui_label_pulse(s_ca_alert_title);
    }

    lv_timer_create(_ca_clock_timer_cb,  1000, NULL);
    lv_timer_create(_ca_alarm_check_cb, 1000, NULL);
    _ca_clock_timer_cb(NULL);

    return s_ca_screen;
}
#endif
