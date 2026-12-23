#ifndef UI_HELPERS_H
#define UI_HELPERS_H

/*
 * THESIS: Time owns a 320×240 Dream Land panorama; Kirby inhabits it instead of decorating widget chrome.
 * OWN-WORLD: Ink-indigo sky, grape hills, a cream hero cloud with two side cloudlets, gold stars, pink Kirby.
 * STORY: Glance HH:MM at arm’s length; swipe rooms; Kirby stays in the world.
 * FIRST VIEWPORT: Centered gold 12:00; Kirby floats on the hero cloud, framed by two distant cloudlets.
 * FORM: Night Popstar / Dream Land Panorama / seed 19a1f471.
 * FINISH: unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, and DESIGN.md
 */

#include <lvgl.h>
#include "src/kirby_font.h"
#include "phos_floor.h"
#include "phos_sky.h"
#include "kirby_sprite.h"

#define KIRBY_BG_DEEP     lv_color_make(9,   7,  30)
#define KIRBY_BG_DEEP2    lv_color_make(9,   7,  30)
#define KIRBY_PANEL       lv_color_make(18, 16,  28)
#define KIRBY_PANEL_EDGE  lv_color_make(255, 229, 102)
#define KIRBY_TEXT        lv_color_make(255, 229, 102)
#define KIRBY_TEXT_SOFT   lv_color_make(255, 236, 214)
#define KIRBY_TEXT_DIM    lv_color_make(196, 160, 150)
#define KIRBY_SKY_GLOW    lv_color_make(255, 236, 214)
#define KIRBY_ACCENT_WARM lv_color_make(255, 229, 102)
#define KIRBY_ARC_TRACK   lv_color_make(18, 16,  28)
#define KIRBY_TEXT_ON_PASTEL  lv_color_make(255, 229, 102)
#define KIRBY_DESC_ON_PASTEL  lv_color_make(255, 236, 214)
#define KIRBY_UI_GRAD_PURPLE  lv_color_make(7, 6, 12)
#define KIRBY_UI_GRAD_BLUE    lv_color_make(7, 6, 12)
#define KIRBY_HORIZ_GRAD_TOP  lv_color_make(7, 6, 12)
#define KIRBY_HORIZ_GRAD_BOT  lv_color_make(7, 6, 12)
#define KIRBY_ALERT_TOP   lv_color_make(48,  8,  24)
#define KIRBY_ALERT_BOT   lv_color_make(12,  4,  10)
#define WTH_GRAD_CLEAR_TOP  lv_color_make(7, 6, 12)
#define WTH_GRAD_CLEAR_BOT  lv_color_make(7, 6, 12)
#define WTH_GRAD_RAIN_TOP   lv_color_make(7, 6, 12)
#define WTH_GRAD_RAIN_BOT   lv_color_make(7, 6, 12)
#define WTH_GRAD_WIND_TOP   lv_color_make(7, 6, 12)
#define WTH_GRAD_WIND_BOT   lv_color_make(7, 6, 12)
#define WTH_GRAD_SNOW_TOP   lv_color_make(7, 6, 12)
#define WTH_GRAD_SNOW_BOT   lv_color_make(7, 6, 12)
#define WTH_GRAD_UNK_TOP    lv_color_make(7, 6, 12)
#define WTH_GRAD_UNK_BOT    lv_color_make(7, 6, 12)

#define PHOS_GOLD   lv_color_make(255, 229, 102)
#define PHOS_PINK   lv_color_make(255, 142, 200)
#define PHOS_CREAM  lv_color_make(255, 236, 214)
#define PHOS_FEET   lv_color_make(220,  48,  80)
#define PHOS_TILE_A lv_color_make(118,  54, 116)
#define PHOS_TILE_B lv_color_make(10,    6,  22)
#define PHOS_TILE_LINE lv_color_make(214, 104, 158)
#define PHOS_SCAN   lv_color_make(0, 0, 0)

#define BTN_PINK   PHOS_PINK
#define BTN_PINK2  lv_color_make(220,  70, 120)
#define BTN_SKY    PHOS_CREAM
#define BTN_SKY2   lv_color_make(180, 140, 130)
#define BTN_GREEN  PHOS_PINK
#define BTN_ORANGE PHOS_GOLD
#define BTN_RED    PHOS_FEET
#define BTN_BLUE   PHOS_GOLD
#define BTN_GRAY   lv_color_make(92,  58,  32)
#define BTN_DARK   lv_color_make(18, 16,  28)

/* Bright button fills get darkened by this amount (out of 255) so cream
 * labels keep readable contrast. */
#define UI_BRIGHT_FILL_DARKEN   144
/* Pressed buttons darken by this amount relative to their resting fill. */
#define UI_PRESSED_DARKEN        72

static lv_obj_t *ui_world_sky_create(lv_obj_t *screen, int room_index) {
    if (room_index < 0) room_index = 0;
    if (room_index > 3) room_index = 3;
    lv_obj_t *sky = lv_img_create(screen);
    lv_img_set_src(sky, &phos_sky);
    lv_obj_set_pos(sky, (lv_coord_t)(-320 * room_index), -240);
    lv_obj_clear_flag(sky, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return sky;
}

static void _ui_star_bob_y(void *obj, int32_t v) {
    lv_obj_set_y((lv_obj_t *)obj, (lv_coord_t)v);
}

static void _ui_set_opa(void *obj, int32_t v) {
    lv_obj_set_style_opa((lv_obj_t *)obj, (lv_opa_t)v, 0);
}

static void ui_sprite_bob(lv_obj_t *obj, lv_coord_t y) {
    if (!obj) return;
    lv_anim_del(obj, _ui_star_bob_y);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_exec_cb(&a, _ui_star_bob_y);
    lv_anim_set_values(&a, y, y - 3);
    lv_anim_set_time(&a, 700);
    lv_anim_set_playback_time(&a, 700);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void ui_label_pulse(lv_obj_t *lbl) {
    if (!lbl) return;
    lv_anim_del(lbl, _ui_set_opa);
    lv_anim_t pulse;
    lv_anim_init(&pulse);
    lv_anim_set_var(&pulse, lbl);
    lv_anim_set_exec_cb(&pulse, _ui_set_opa);
    lv_anim_set_values(&pulse, LV_OPA_70, LV_OPA_COVER);
    lv_anim_set_time(&pulse, 520);
    lv_anim_set_playback_time(&pulse, 520);
    lv_anim_set_repeat_count(&pulse, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&pulse);
}

static void ui_label_pulse_stop(lv_obj_t *lbl) {
    if (!lbl) return;
    lv_anim_del(lbl, _ui_set_opa);
    lv_obj_set_style_opa(lbl, LV_OPA_COVER, 0);
}

static void ui_sprite_bob_stop(lv_obj_t *obj) {
    if (!obj) return;
    lv_anim_del(obj, _ui_star_bob_y);
}

#define UI_PAGE_MS 160

static void _ui_page_y(void *obj, int32_t v) {
    lv_obj_set_y((lv_obj_t *)obj, (lv_coord_t)v);
}

static void _ui_page_from_done(lv_anim_t *a) {
    lv_obj_t *obj = (lv_obj_t *)a->var;
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_y(obj, 0);
}

static bool ui_page_busy(lv_obj_t *a, lv_obj_t *b) {
    return lv_anim_get(a, _ui_page_y) || lv_anim_get(b, _ui_page_y);
}

static void ui_world_sky_jump(lv_obj_t *sky, bool upper) {
    if (!sky) return;
    lv_anim_del(sky, _ui_page_y);
    lv_obj_set_y(sky, upper ? 0 : -240);
}

static void ui_page_jump(lv_obj_t *hide, lv_obj_t *show,
                         lv_obj_t *sky, bool upper) {
    if (hide) {
        lv_anim_del(hide, _ui_page_y);
        lv_obj_add_flag(hide, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(hide, 0);
    }
    if (show) {
        lv_anim_del(show, _ui_page_y);
        lv_obj_clear_flag(show, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(show, 0);
    }
    ui_world_sky_jump(sky, upper);
}

/* Content and its one screen-root sky move as a synchronized vertical world. */
static void ui_page_slide(lv_obj_t *from, lv_obj_t *to, int dir,
                          lv_obj_t *sky, bool upper) {
    if (!from || !to || from == to) return;
    lv_anim_del(from, _ui_page_y);
    lv_anim_del(to, _ui_page_y);
    if (sky) lv_anim_del(sky, _ui_page_y);

    lv_coord_t out = (dir > 0) ? (lv_coord_t)-240 : (lv_coord_t)240;
    lv_coord_t inn = (dir > 0) ? (lv_coord_t)240 : (lv_coord_t)-240;

    lv_obj_set_y(to, inn);
    lv_obj_clear_flag(to, LV_OBJ_FLAG_HIDDEN);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, from);
    lv_anim_set_exec_cb(&a, _ui_page_y);
    lv_anim_set_values(&a, 0, out);
    lv_anim_set_time(&a, UI_PAGE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_ready_cb(&a, _ui_page_from_done);
    lv_anim_start(&a);

    lv_anim_init(&a);
    lv_anim_set_var(&a, to);
    lv_anim_set_exec_cb(&a, _ui_page_y);
    lv_anim_set_values(&a, inn, 0);
    lv_anim_set_time(&a, UI_PAGE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);

    if (sky) {
        lv_anim_init(&a);
        lv_anim_set_var(&a, sky);
        lv_anim_set_exec_cb(&a, _ui_page_y);
        lv_anim_set_values(&a, upper ? -240 : 0, upper ? 0 : -240);
        lv_anim_set_time(&a, UI_PAGE_MS);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
}

static void ui_stage_star(lv_obj_t *parent, lv_coord_t x, lv_coord_t y) {
    lv_obj_t *star = lv_img_create(parent);
    lv_img_set_src(star, &warp_star_spr);
    lv_obj_set_pos(star, x, y);
    lv_obj_clear_flag(star, LV_OBJ_FLAG_CLICKABLE);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, star);
    lv_anim_set_exec_cb(&a, _ui_star_bob_y);
    lv_anim_set_values(&a, y, y - 3);
    lv_anim_set_time(&a, 700);
    lv_anim_set_playback_time(&a, 700);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

typedef enum {
    UI_CLOUD_ROOM_CLOCK = 0,
    UI_CLOUD_ROOM_WEATHER,
    UI_CLOUD_ROOM_STOPWATCH,
    UI_CLOUD_ROOM_GAME,
} ui_cloud_room_t;

static lv_obj_t *ui_cloud_place(lv_obj_t *parent, const lv_img_dsc_t *src,
                                lv_coord_t x, lv_coord_t y) {
    lv_obj_t *cloud = lv_img_create(parent);
    lv_img_set_src(cloud, src);
    lv_obj_set_pos(cloud, x, y);
    lv_obj_clear_flag(cloud, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return cloud;
}

static void ui_cloud_room(lv_obj_t *parent, ui_cloud_room_t room) {
    switch (room) {
        case UI_CLOUD_ROOM_CLOCK:
            ui_cloud_place(parent, &phos_cloud_small, 18, 197);
            ui_cloud_place(parent, &phos_cloud_small, 258, 193);
            ui_cloud_place(parent, &phos_cloud_hero, 84, 184);
            break;
        case UI_CLOUD_ROOM_WEATHER:
            ui_cloud_place(parent, &phos_cloud_medium, 12, 199);
            ui_cloud_place(parent, &phos_cloud_small, 122, 184);
            ui_cloud_place(parent, &phos_cloud_medium, 226, 200);
            break;
        case UI_CLOUD_ROOM_STOPWATCH:
            ui_cloud_place(parent, &phos_cloud_small, 14, 198);
            ui_cloud_place(parent, &phos_cloud_medium, 104, 190);
            ui_cloud_place(parent, &phos_cloud_small, 258, 201);
            break;
        case UI_CLOUD_ROOM_GAME:
            ui_cloud_place(parent, &phos_cloud_small, 8, 210);
            ui_cloud_place(parent, &phos_cloud_medium, 120, 203);
            ui_cloud_place(parent, &phos_cloud_small, 264, 210);
            break;
    }
}

/* Playfield only: staggered small/medium stones under Kirby's feet (y=196). */
static void ui_cloud_play_deck(lv_obj_t *parent) {
    ui_cloud_place(parent, &phos_cloud_small, 16, 190);
    ui_cloud_place(parent, &phos_cloud_medium, 76, 184);
    ui_cloud_place(parent, &phos_cloud_small, 168, 188);
    ui_cloud_place(parent, &phos_cloud_medium, 228, 185);
}

/* Bare room indicator: pips and app name float directly over the lower hill. */
static void ui_room_pips(lv_obj_t *parent, int active) {
    static const char *const word[] = { "CLOCK", "WEATHER", "STOPWATCH", "GAME" };
    const lv_coord_t pip = 6;
    const lv_coord_t gap = 6;
    const int n = 4;
    const lv_coord_t x0 = 12;
    const lv_coord_t y = 229;
    if (active < 0) active = 0;
    if (active > 3) active = 3;

    for (int i = 0; i < n; i++) {
        lv_obj_t *p = lv_obj_create(parent);
        lv_obj_set_size(p, pip, pip);
        lv_obj_set_pos(p, x0 + (lv_coord_t)i * (pip + gap), y);
        lv_obj_set_style_radius(p, 0, 0);
        lv_obj_set_style_border_color(p, PHOS_GOLD, 0);
        lv_obj_set_style_border_width(p, 1, 0);
        lv_obj_set_style_shadow_width(p, 0, 0);
        lv_obj_set_style_pad_all(p, 0, 0);
        lv_obj_set_style_bg_grad_dir(p, LV_GRAD_DIR_NONE, 0);
        if (i == active) {
            lv_obj_set_style_bg_color(p, PHOS_GOLD, 0);
            lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        } else {
            lv_obj_set_style_bg_opa(p, LV_OPA_TRANSP, 0);
        }
        lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_t *w = lv_label_create(parent);
    lv_label_set_text(w, word[active]);
    lv_obj_set_style_text_font(w, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(w, PHOS_CREAM, 0);
    lv_obj_set_style_text_letter_space(w, 1, 0);
    lv_obj_set_pos(w, x0 + (lv_coord_t)n * (pip + gap) + 4, 227);
}

static void ui_setting_face(lv_obj_t *parent) {
    lv_obj_set_style_bg_opa(parent, LV_OPA_TRANSP, 0);
}

/* One RGBA floating cloud starts at y=189 beneath Kirby; navigation is detached. */
#define UI_STAGE_BTN_Y     140
#define UI_STAGE_BTN_H     32
#define UI_SHEET_BTN_Y     192

static lv_obj_t *ui_hint(lv_obj_t *parent, const char *text, lv_color_t color,
                         lv_coord_t bottom_off) {
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_obj_set_style_text_letter_space(l, 1, 0);
    lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, bottom_off);
    return l;
}

static void ui_btn_recolor(lv_obj_t *btn, lv_color_t bg) {
    uint8_t brightness = lv_color_brightness(bg);
    lv_color_t fill = brightness > 140
        ? lv_color_mix(lv_color_black(), bg, UI_BRIGHT_FILL_DARKEN) : bg;
    lv_color_t pressed = lv_color_mix(lv_color_black(), fill, UI_PRESSED_DARKEN);
    lv_obj_set_style_bg_color(btn, fill, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(btn, lv_color_mix(lv_color_black(), fill, 48), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(btn, pressed, LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_color(btn, lv_color_mix(lv_color_black(), pressed, 32), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, PHOS_CREAM, LV_STATE_PRESSED);
}

static lv_obj_t *ui_btn(lv_obj_t  *parent,
                         const char *text,
                         lv_coord_t  x,  lv_coord_t y,
                         lv_coord_t  w,  lv_coord_t h,
                         lv_color_t  bg) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    ui_btn_recolor(b, bg);
    lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_outline_width(b, 0, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(b, 0, 0);
    lv_obj_set_style_border_color(b, PHOS_GOLD, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);

    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, KIRBY_FONT_MEDIUM, 0);
    lv_obj_set_style_text_color(l, PHOS_CREAM, 0);
    lv_obj_center(l);
    return b;
}

static void ui_btn_relabel(lv_obj_t *btn, const char *text) {
    lv_label_set_text(lv_obj_get_child(btn, 0), text);
}
#endif
