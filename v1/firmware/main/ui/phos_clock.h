#ifndef PHOS_CLOCK_H
#define PHOS_CLOCK_H

#include <lvgl.h>
#include "ui_helpers.h"
#include "phos_digits.h"

#define PHOS_STRIP_MAX 8
#define PHOS_STRIP_GAP 4

typedef struct {
    lv_obj_t *img[PHOS_STRIP_MAX];
    uint8_t   n;
} phos_strip_t;

static lv_coord_t phos_char_w(char c) {
    if (c == ':') return PHOS_COLON_W;
    if (c == '.') return PHOS_DOT_W;
    return PHOS_DIGIT_W;
}

static lv_coord_t phos_strip_width(const char *s, lv_coord_t gap) {
    lv_coord_t w = 0;
    int n = 0;
    for (const char *p = s; *p; p++, n++) {
        if (n) w += gap;
        w += phos_char_w(*p);
    }
    return w;
}

static void phos_strip_set(phos_strip_t *st, const char *text) {
    if (!st || !text) return;
    for (int i = 0; i < st->n; i++) {
        char c = text[i];
        if (c == 0) break;
        if (c == ' ') {
            lv_obj_add_flag(st->img[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_clear_flag(st->img[i], LV_OBJ_FLAG_HIDDEN);
        lv_img_set_src(st->img[i], phos_glyph(c));
    }
}

static void phos_strip_create(phos_strip_t *st, lv_obj_t *parent,
                              lv_coord_t x, lv_coord_t y,
                              const char *init, lv_coord_t gap) {
    st->n = 0;
    lv_coord_t cx = x;
    for (const char *p = init; *p && st->n < PHOS_STRIP_MAX; p++) {
        int i = st->n;
        lv_obj_t *img = lv_img_create(parent);
        st->img[i] = img;
        st->n++;
        lv_img_set_src(img, phos_glyph(*p == ' ' ? '-' : *p));
        lv_obj_set_pos(img, cx, y);
        lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE);
        if (*p == ' ') lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN);
        cx += phos_char_w(*p) + gap;
    }
}

static void phos_strip_create_centered(phos_strip_t *st, lv_obj_t *parent,
                                       lv_coord_t y, const char *init,
                                       lv_coord_t gap) {
    lv_coord_t w = phos_strip_width(init, gap);
    phos_strip_create(st, parent, (320 - w) / 2, y, init, gap);
}

static phos_strip_t s_phos_clock;

static void _phos_set_opa(void *obj, int32_t v) {
    lv_obj_set_style_opa((lv_obj_t *)obj, (lv_opa_t)v, 0);
}

static void phos_colon_pulse(lv_obj_t *img) {
    if (!img) return;
    lv_anim_t pulse;
    lv_anim_init(&pulse);
    lv_anim_set_var(&pulse, img);
    lv_anim_set_exec_cb(&pulse, _phos_set_opa);
    lv_anim_set_values(&pulse, LV_OPA_70, LV_OPA_COVER);
    lv_anim_set_time(&pulse, 520);
    lv_anim_set_playback_time(&pulse, 520);
    lv_anim_set_repeat_count(&pulse, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&pulse);
}

static void phos_time_create_at(lv_obj_t *parent, lv_coord_t x, lv_coord_t y) {
    phos_strip_create(&s_phos_clock, parent, x, y, "--:--", PHOS_STRIP_GAP);
    if (s_phos_clock.n >= 3)
        phos_colon_pulse(s_phos_clock.img[2]);
}

static void phos_time_create(lv_obj_t *parent, lv_coord_t y) {
    lv_coord_t w = phos_strip_width("--:--", PHOS_STRIP_GAP);
    phos_time_create_at(parent, (320 - w) / 2, y);
}

static void phos_time_set(const char *hhmm) {
    phos_strip_set(&s_phos_clock, hhmm);
}

#endif
