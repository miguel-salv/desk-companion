#ifndef APP_WEATHER_H
#define APP_WEATHER_H

#include <Arduino.h>
#include <lvgl.h>
#include "src/kirby_font.h"
#include "ui/ui_helpers.h"
#include "ui/phos_clock.h"
#include "services/time_service.h"
#include "services/audio_service.h"
#include "services/weather_service.h"

#define WTH_POLL_MS      1000u
#define WTH_VIEW_TODAY    0
#define WTH_VIEW_FORECAST 1

static lv_obj_t *s_wth_screen;
static lv_obj_t *s_wth_sky;
static lv_obj_t *s_wth_card;
static lv_obj_t *s_wth_today_cont;
static lv_obj_t *s_wth_fc_cont;

static lv_obj_t *s_wth_city_lbl;
static phos_strip_t s_wth_temp;
static lv_obj_t *s_wth_temp_f;
static lv_obj_t *s_wth_tag_lbl;
static lv_obj_t *s_wth_icon;
static lv_obj_t *s_wth_hint_lbl;
static lv_obj_t *s_wth_status_lbl;
static lv_obj_t *s_wth_minus_lbl;
static lv_obj_t *s_wth_fc_empty;

static lv_obj_t *s_wth_fc_day[WTH_FORECAST_DAYS];
static lv_obj_t *s_wth_fc_icon[WTH_FORECAST_DAYS];
static lv_obj_t *s_wth_fc_cond[WTH_FORECAST_DAYS];
static lv_obj_t *s_wth_fc_hi[WTH_FORECAST_DAYS];
static lv_obj_t *s_wth_fc_lo[WTH_FORECAST_DAYS];
static lv_obj_t *s_wth_fc_sep[WTH_FORECAST_DAYS];

static int       s_wth_view          = WTH_VIEW_TODAY;
static bool      s_wth_waiting       = false;
static bool      s_wth_fc_waiting    = false;
static uint32_t  s_wth_next_retry_ms = 0;

static void weather_handle_refresh(void) { }

static const char *_wth_friendly_tag(WeatherCondition c) {
    switch (c) {
        case WEATHER_CLEAR:   return "SUNNY";
        case WEATHER_RAIN:    return "RAINY";
        case WEATHER_WIND:    return "BREEZY";
        case WEATHER_SNOW:    return "SNOWY";
        default:              return "CLOUDY";
    }
}

static const lv_img_dsc_t *_wth_icon_src(WeatherCondition c) {
    switch (c) {
        case WEATHER_CLEAR: return &wx_sun_spr;
        case WEATHER_RAIN:  return &wx_rain_spr;
        case WEATHER_WIND:  return &wx_wind_spr;
        case WEATHER_SNOW:  return &wx_snow_spr;
        default:            return &wx_cloud_spr;
    }
}

static const lv_img_dsc_t *_wth_icon_src32(WeatherCondition c) {
    switch (c) {
        case WEATHER_CLEAR: return &wx_sun_spr32;
        case WEATHER_RAIN:  return &wx_rain_spr32;
        case WEATHER_WIND:  return &wx_wind_spr32;
        case WEATHER_SNOW:  return &wx_snow_spr32;
        default:            return &wx_cloud_spr32;
    }
}

static void _wth_set_card_mood(WeatherCondition c) {
    (void)c;
    lv_obj_set_style_bg_opa(s_wth_card, LV_OPA_TRANSP, 0);
}

static void _wth_hero_visible(bool on) {
    for (int i = 0; i < s_wth_temp.n; i++) {
        if (on) lv_obj_clear_flag(s_wth_temp.img[i], LV_OBJ_FLAG_HIDDEN);
        else    lv_obj_add_flag(s_wth_temp.img[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (s_wth_temp_f) {
        if (on) lv_obj_clear_flag(s_wth_temp_f, LV_OBJ_FLAG_HIDDEN);
        else    lv_obj_add_flag(s_wth_temp_f, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_wth_icon) {
        if (on) lv_obj_clear_flag(s_wth_icon, LV_OBJ_FLAG_HIDDEN);
        else    lv_obj_add_flag(s_wth_icon, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_wth_tag_lbl) {
        if (on) lv_obj_clear_flag(s_wth_tag_lbl, LV_OBJ_FLAG_HIDDEN);
        else    lv_obj_add_flag(s_wth_tag_lbl, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_wth_minus_lbl && !on)
        lv_obj_add_flag(s_wth_minus_lbl, LV_OBJ_FLAG_HIDDEN);
}

static void _wth_set_status(const char *msg) {
    if (!s_wth_status_lbl) return;
    if (!msg || !msg[0]) {
        lv_label_set_text(s_wth_status_lbl, "");
        lv_obj_add_flag(s_wth_status_lbl, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_label_set_text(s_wth_status_lbl, msg);
    lv_obj_set_style_text_color(s_wth_status_lbl, PHOS_CREAM, 0);
    lv_obj_clear_flag(s_wth_status_lbl, LV_OBJ_FLAG_HIDDEN);
}

static void _wth_show_fail(const char *msg) {
    _wth_hero_visible(false);
    _wth_set_status(msg);
}

static void _wth_show_view(int v) {
    if (v == s_wth_view) return;
    if (ui_page_busy(s_wth_today_cont, s_wth_fc_cont)) return;
    lv_obj_t *from = (s_wth_view == WTH_VIEW_TODAY) ? s_wth_today_cont : s_wth_fc_cont;
    lv_obj_t *to   = (v == WTH_VIEW_TODAY) ? s_wth_today_cont : s_wth_fc_cont;
    /* Forecast sits above today — swipe up matches alarm and timer. */
    int dir = (v == WTH_VIEW_FORECAST) ? -1 : 1;
    s_wth_view = v;
    if (v == WTH_VIEW_TODAY)
        ui_sprite_bob(s_wth_icon, 124);
    else
        ui_sprite_bob_stop(s_wth_icon);
    if (getenv("KIRBY_SIM_SHOT"))
        ui_page_jump(from, to, s_wth_sky, v == WTH_VIEW_FORECAST);
    else
        ui_page_slide(from, to, dir, s_wth_sky, v == WTH_VIEW_FORECAST);
}

static void _wth_layout_caption(const char *tag) {
    if (!s_wth_icon || !s_wth_tag_lbl || !tag) return;
    lv_coord_t tw = (lv_coord_t)strlen(tag) * 16;
    lv_coord_t x = (320 - (32 + 8 + tw)) / 2;
    lv_obj_set_x(s_wth_icon, x);
    lv_label_set_text(s_wth_tag_lbl, tag);
    lv_obj_set_width(s_wth_tag_lbl, tw);
    lv_obj_set_pos(s_wth_tag_lbl, x + 32 + 8, 132);
}

static void _wth_render(void) {
    const WeatherData *d = weather_get();
    if (!d->valid) return;

    _wth_hero_visible(true);
    _wth_set_status("");
    _wth_set_card_mood(d->condition);

    lv_label_set_text(s_wth_city_lbl,
                      d->city[0] ? d->city : "Outside");
    lv_obj_set_style_text_color(s_wth_city_lbl, PHOS_CREAM, 0);

    int temp_rounded = (d->temp_f >= 0.0f) ? (int)(d->temp_f + 0.5f)
                                           : (int)(d->temp_f - 0.5f);
    char tbuf[4];
    int mag = temp_rounded < 0 ? -temp_rounded : temp_rounded;
    if (mag > 99) mag = 99;
    snprintf(tbuf, sizeof(tbuf), "%02d", mag);
    phos_strip_set(&s_wth_temp, tbuf);
    if (s_wth_minus_lbl) {
        if (temp_rounded < 0)
            lv_obj_clear_flag(s_wth_minus_lbl, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_wth_minus_lbl, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_wth_icon)
        lv_img_set_src(s_wth_icon, _wth_icon_src32(d->condition));
    _wth_layout_caption(_wth_friendly_tag(d->condition));

}

static void _wth_forecast_render(void) {
    const ForecastDay *fc = forecast_get();
    int any = 0;
    for (int i = 0; i < WTH_FORECAST_DAYS; i++) {
        if (!fc[i].valid) continue;
        any++;
        lv_label_set_text(s_wth_fc_day[i],  fc[i].day);
        lv_img_set_src(s_wth_fc_icon[i], _wth_icon_src(fc[i].condition));
        lv_label_set_text(s_wth_fc_cond[i], _wth_friendly_tag(fc[i].condition));
        char hbuf[8], lbuf[8];
        snprintf(hbuf, sizeof(hbuf), "%d", fc[i].hi_f);
        snprintf(lbuf, sizeof(lbuf), "%d", fc[i].lo_f);
        lv_label_set_text(s_wth_fc_hi[i], hbuf);
        lv_label_set_text(s_wth_fc_lo[i], lbuf);
    }
    for (int i = 0; i < WTH_FORECAST_DAYS; i++) {
        if (any) {
            lv_obj_clear_flag(s_wth_fc_day[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(s_wth_fc_icon[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(s_wth_fc_cond[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(s_wth_fc_hi[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(s_wth_fc_lo[i], LV_OBJ_FLAG_HIDDEN);
            if (s_wth_fc_sep[i])
                lv_obj_clear_flag(s_wth_fc_sep[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_wth_fc_day[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_icon[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_cond[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_hi[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_lo[i], LV_OBJ_FLAG_HIDDEN);
            if (s_wth_fc_sep[i])
                lv_obj_add_flag(s_wth_fc_sep[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (s_wth_fc_empty) {
        if (any)
            lv_obj_add_flag(s_wth_fc_empty, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_clear_flag(s_wth_fc_empty, LV_OBJ_FLAG_HIDDEN);
    }
}

static void app_weather_handle_swipe(uint8_t gesture) {
    if (ui_page_busy(s_wth_today_cont, s_wth_fc_cont)) return;
    if (gesture == GESTURE_SLIDE_UP && s_wth_view == WTH_VIEW_TODAY) {
        _wth_show_view(WTH_VIEW_FORECAST);
        audio_play_ui_swipe();
    } else if (gesture == GESTURE_SLIDE_DOWN && s_wth_view == WTH_VIEW_FORECAST) {
        _wth_show_view(WTH_VIEW_TODAY);
        audio_play_ui_swipe();
    }
}

static bool app_weather_is_lower_view(void) {
    return s_wth_view == WTH_VIEW_TODAY
        && !ui_page_busy(s_wth_today_cont, s_wth_fc_cont);
}

static void _wth_try_fetch(void) {
    if (s_weather_fetching) return;
    if (!time_wifi_connected()) return;
    Serial.println("[app_weather] Trigger current-weather fetch");
    s_wth_waiting = true;
    weather_fetch();
}

static void _wth_poll_cb(lv_timer_t *t) {
    if (s_wth_waiting && !s_weather_fetching) {
        s_wth_waiting = false;
        _wth_render();
        if (weather_get()->valid) {
            Serial.println("[app_weather] Current weather valid");
            s_wth_next_retry_ms = 0;
            if (!s_forecast_valid && !s_forecast_fetching) {
                Serial.println("[app_weather] Trigger forecast fetch");
                s_wth_fc_waiting = true;
                forecast_fetch();
            }
        } else {
            Serial.println("[app_weather] Current weather invalid; scheduling retry");
            _wth_show_fail("UNAVAILABLE");
            s_wth_next_retry_ms = millis() + 15000;
        }
        return;
    }

    if (s_wth_fc_waiting && !s_forecast_fetching) {
        s_wth_fc_waiting = false;
        if (forecast_valid()) {
            Serial.println("[app_weather] Forecast valid; rendering");
            _wth_forecast_render();
        } else {
            Serial.println("[app_weather] Forecast invalid after fetch");
            if (s_wth_fc_empty)
                lv_obj_clear_flag(s_wth_fc_empty, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    if (weather_get()->valid) return;

    if (!time_wifi_connected()) {
        _wth_show_fail("NO NETWORK");
        return;
    }

    if (millis() < s_wth_next_retry_ms) return;

    _wth_try_fetch();
}

static void _wth_make_bg(lv_obj_t *parent) {
    ui_cloud_room(parent, UI_CLOUD_ROOM_WEATHER);
}

static lv_obj_t *_wth_make_cont(lv_obj_t *parent) {
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_size(c, 320, 240);
    lv_obj_set_pos(c, 0, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(c, 0, 0);
    lv_obj_set_style_pad_all(c, 0, 0);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    return c;
}

static lv_obj_t *_wth_make_sep(lv_obj_t *parent, lv_coord_t y) {
    lv_obj_t *s = lv_obj_create(parent);
    lv_obj_set_size(s, 284, 1);
    lv_obj_align(s, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(s, PHOS_GOLD, 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_40, 0);
    lv_obj_set_style_border_width(s, 0, 0);
    lv_obj_set_style_pad_all(s, 0, 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return s;
}

static lv_obj_t *app_weather_create(void) {
    s_wth_next_retry_ms = 0;

    s_wth_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_wth_screen, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_bg_grad_dir(s_wth_screen, LV_GRAD_DIR_NONE, 0);
    lv_obj_clear_flag(s_wth_screen, LV_OBJ_FLAG_SCROLLABLE);
    s_wth_sky = ui_world_sky_create(s_wth_screen, 1);

    s_wth_today_cont = _wth_make_cont(s_wth_screen);
    _wth_make_bg(s_wth_today_cont);
    ui_stage_star(s_wth_today_cont, 96, 168);
    ui_room_pips(s_wth_today_cont, 1);

    s_wth_card = lv_obj_create(s_wth_today_cont);
    lv_obj_set_size(s_wth_card, 252, 120);
    lv_obj_align(s_wth_card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_opa(s_wth_card, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(s_wth_card, 0, 0);
    lv_obj_set_style_border_width(s_wth_card, 0, 0);
    lv_obj_set_style_pad_all(s_wth_card, 0, 0);
    lv_obj_clear_flag(s_wth_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    s_wth_city_lbl = lv_label_create(s_wth_today_cont);
    lv_obj_set_style_text_font(s_wth_city_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_wth_city_lbl, PHOS_CREAM, 0);
    lv_obj_set_style_text_letter_space(s_wth_city_lbl, 1, 0);
    lv_label_set_text(s_wth_city_lbl, "...");
    lv_obj_set_width(s_wth_city_lbl, 196);
    lv_label_set_long_mode(s_wth_city_lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(s_wth_city_lbl, 8, 8);

    {
        const char *init = "00";
        lv_coord_t gap = PHOS_STRIP_GAP;
        lv_coord_t sw = phos_strip_width(init, gap);
        lv_coord_t total = sw + 8 + 16;
        lv_coord_t x = (320 - total) / 2;
        phos_strip_create(&s_wth_temp, s_wth_today_cont, x, 56, init, gap);
        s_wth_minus_lbl = lv_label_create(s_wth_today_cont);
        lv_label_set_text(s_wth_minus_lbl, "-");
        lv_obj_set_style_text_font(s_wth_minus_lbl, KIRBY_FONT_LARGE, 0);
        lv_obj_set_style_text_color(s_wth_minus_lbl, PHOS_GOLD, 0);
        lv_obj_set_pos(s_wth_minus_lbl, x - 12, 78);
        lv_obj_add_flag(s_wth_minus_lbl, LV_OBJ_FLAG_HIDDEN);
        s_wth_temp_f = lv_label_create(s_wth_today_cont);
        lv_label_set_text(s_wth_temp_f, "F");
        lv_obj_set_style_text_font(s_wth_temp_f, KIRBY_FONT_MEDIUM, 0);
        lv_obj_set_style_text_color(s_wth_temp_f, PHOS_GOLD, 0);
        lv_obj_set_pos(s_wth_temp_f, x + sw + 4, 60);
    }

    s_wth_icon = lv_img_create(s_wth_today_cont);
    lv_img_set_src(s_wth_icon, &wx_cloud_spr32);
    lv_obj_set_y(s_wth_icon, 124);
    lv_obj_clear_flag(s_wth_icon, LV_OBJ_FLAG_CLICKABLE);

    s_wth_tag_lbl = lv_label_create(s_wth_today_cont);
    lv_obj_set_style_text_font(s_wth_tag_lbl, KIRBY_FONT_MEDIUM, 0);
    lv_obj_set_style_text_color(s_wth_tag_lbl, PHOS_CREAM, 0);
    lv_obj_set_style_text_align(s_wth_tag_lbl, LV_TEXT_ALIGN_LEFT, 0);
    _wth_layout_caption("CLOUDY");
    ui_sprite_bob(s_wth_icon, 124);

    s_wth_hint_lbl = lv_label_create(s_wth_today_cont);
    lv_label_set_text(s_wth_hint_lbl, "^ FORECAST");
    lv_obj_set_style_text_font(s_wth_hint_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_wth_hint_lbl, PHOS_PINK, 0);
    lv_obj_set_style_text_letter_space(s_wth_hint_lbl, 1, 0);
    lv_obj_align(s_wth_hint_lbl, LV_ALIGN_TOP_RIGHT, -8, 8);

    s_wth_status_lbl = lv_label_create(s_wth_today_cont);
    lv_obj_set_style_text_font(s_wth_status_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_wth_status_lbl, PHOS_CREAM, 0);
    lv_obj_set_style_text_letter_space(s_wth_status_lbl, 1, 0);
    lv_label_set_text(s_wth_status_lbl, "LOADING");
    lv_obj_set_pos(s_wth_status_lbl, 8, 20);
    _wth_hero_visible(false);

    s_wth_fc_cont = _wth_make_cont(s_wth_screen);
    ui_setting_face(s_wth_fc_cont);
    lv_obj_add_flag(s_wth_fc_cont, LV_OBJ_FLAG_HIDDEN);

    static const lv_coord_t ROW_Y[WTH_FORECAST_DAYS] = { 32, 80, 128, 176 };

    for (int i = 0; i < WTH_FORECAST_DAYS; i++) {
        lv_coord_t y = ROW_Y[i];

        s_wth_fc_day[i] = lv_label_create(s_wth_fc_cont);
        lv_label_set_text(s_wth_fc_day[i], "---");
        lv_obj_set_style_text_font(s_wth_fc_day[i], KIRBY_FONT_SMALL, 0);
        lv_obj_set_style_text_color(s_wth_fc_day[i], PHOS_CREAM, 0);
        lv_obj_set_pos(s_wth_fc_day[i], 16, y + 8);

        s_wth_fc_icon[i] = lv_img_create(s_wth_fc_cont);
        lv_img_set_src(s_wth_fc_icon[i], &wx_cloud_spr);
        lv_obj_set_pos(s_wth_fc_icon[i], 64, y + 6);
        lv_obj_clear_flag(s_wth_fc_icon[i], LV_OBJ_FLAG_CLICKABLE);

        s_wth_fc_cond[i] = lv_label_create(s_wth_fc_cont);
        lv_label_set_text(s_wth_fc_cond[i], "---");
        lv_obj_set_style_text_font(s_wth_fc_cond[i], KIRBY_FONT_SMALL, 0);
        lv_obj_set_style_text_color(s_wth_fc_cond[i], PHOS_CREAM, 0);
        lv_obj_set_width(s_wth_fc_cond[i], 110);
        lv_obj_set_style_text_align(s_wth_fc_cond[i], LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_pos(s_wth_fc_cond[i], 88, y + 8);

        s_wth_fc_hi[i] = lv_label_create(s_wth_fc_cont);
        lv_label_set_text(s_wth_fc_hi[i], "--");
        lv_obj_set_style_text_font(s_wth_fc_hi[i], KIRBY_FONT_MEDIUM, 0);
        lv_obj_set_style_text_color(s_wth_fc_hi[i], PHOS_GOLD, 0);
        lv_obj_set_width(s_wth_fc_hi[i], 48);
        lv_obj_set_style_text_align(s_wth_fc_hi[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(s_wth_fc_hi[i], 248, y + 2);

        s_wth_fc_lo[i] = lv_label_create(s_wth_fc_cont);
        lv_label_set_text(s_wth_fc_lo[i], "--");
        lv_obj_set_style_text_font(s_wth_fc_lo[i], KIRBY_FONT_SMALL, 0);
        lv_obj_set_style_text_color(s_wth_fc_lo[i], PHOS_CREAM, 0);
        lv_obj_set_width(s_wth_fc_lo[i], 48);
        lv_obj_set_style_text_align(s_wth_fc_lo[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(s_wth_fc_lo[i], 248, y + 18);

        if (i < WTH_FORECAST_DAYS - 1)
            s_wth_fc_sep[i] = _wth_make_sep(s_wth_fc_cont, y + 28);
        else
            s_wth_fc_sep[i] = NULL;
    }

    s_wth_fc_empty = lv_label_create(s_wth_fc_cont);
    lv_label_set_text(s_wth_fc_empty, "NO DATA");
    lv_obj_set_style_text_font(s_wth_fc_empty, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_wth_fc_empty, PHOS_CREAM, 0);
    lv_obj_set_style_text_letter_space(s_wth_fc_empty, 1, 0);
    lv_obj_align(s_wth_fc_empty, LV_ALIGN_TOP_MID, 0, 112);
    lv_obj_add_flag(s_wth_fc_empty, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *fc_hint = ui_hint(s_wth_fc_cont, "v TODAY", PHOS_PINK, 0);
    lv_obj_align(fc_hint, LV_ALIGN_TOP_RIGHT, -8, 8);

    lv_timer_create(_wth_poll_cb, WTH_POLL_MS, NULL);
    _wth_try_fetch();
    _wth_poll_cb(NULL);
    _wth_poll_cb(NULL);

    if (getenv("KIRBY_SIM_WX_FAIL"))
        _wth_show_fail("UNAVAILABLE");
    if (getenv("KIRBY_SIM_FC_EMPTY") && s_wth_fc_empty) {
        for (int i = 0; i < WTH_FORECAST_DAYS; i++) {
            lv_obj_add_flag(s_wth_fc_day[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_icon[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_cond[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_hi[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_wth_fc_lo[i], LV_OBJ_FLAG_HIDDEN);
            if (s_wth_fc_sep[i])
                lv_obj_add_flag(s_wth_fc_sep[i], LV_OBJ_FLAG_HIDDEN);
        }
        lv_obj_clear_flag(s_wth_fc_empty, LV_OBJ_FLAG_HIDDEN);
    }

    return s_wth_screen;
}
#endif
