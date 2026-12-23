#ifndef PHOS_STEPPER_H
#define PHOS_STEPPER_H

#include <lvgl.h>
#include "src/kirby_font.h"
#include "ui_helpers.h"
#include "phos_digits.h"
#include "services/audio_service.h"

typedef struct phos_stepper {
    lv_obj_t *box;
    lv_obj_t *d0;
    lv_obj_t *d1;
    lv_obj_t *btn_up;
    lv_obj_t *btn_down;
    int      *value;
    int       vmin;
    int       vmax;
    void    (*changed)(void);
} phos_stepper_t;

static void phos_stepper_refresh(phos_stepper_t *st) {
    if (!st || !st->value || !st->d0 || !st->d1) return;
    int v = *st->value;
    char a = (char)('0' + ((v / 10) % 10));
    char b = (char)('0' + (v % 10));
    lv_img_set_src(st->d0, phos_glyph(a));
    lv_img_set_src(st->d1, phos_glyph(b));
}

static void _phos_stepper_delta(phos_stepper_t *st, int d) {
    if (!st || !st->value) return;
    int span = st->vmax - st->vmin + 1;
    if (span <= 0) return;
    int v = *st->value + d;
    while (v > st->vmax) v -= span;
    while (v < st->vmin) v += span;
    *st->value = v;
    phos_stepper_refresh(st);
    audio_play_ui_change();
    if (st->changed) st->changed();
}

static void _phos_step_up(lv_event_t *e) {
    _phos_stepper_delta((phos_stepper_t *)lv_event_get_user_data(e), 1);
}

static void _phos_step_down(lv_event_t *e) {
    _phos_stepper_delta((phos_stepper_t *)lv_event_get_user_data(e), -1);
}

static void _phos_chevron_state(lv_event_t *e) {
    lv_obj_t *button = lv_event_get_target(e);
    lv_obj_t *image = lv_obj_get_child(button, 0);
    bool pressed = lv_event_get_code(e) == LV_EVENT_PRESSED;
    lv_obj_set_style_img_recolor(image, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_img_recolor_opa(image, pressed ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

static lv_obj_t *_phos_chevron_btn(lv_obj_t *parent, bool up,
                                   lv_coord_t x, lv_coord_t y,
                                   lv_coord_t w, lv_coord_t h,
                                   phos_stepper_t *st, lv_event_cb_t cb) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, KIRBY_BG_DEEP, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(b, PHOS_GOLD, LV_STATE_PRESSED);
    lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_radius(b, 0, 0);
    lv_obj_set_style_border_color(b, PHOS_GOLD, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);

    lv_obj_t *img = lv_img_create(b);
    lv_img_set_src(img, up ? &chev_up_spr : &chev_dn_spr);
    lv_obj_center(img);
    lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, _phos_chevron_state, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(b, _phos_chevron_state, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(b, _phos_chevron_state, LV_EVENT_PRESS_LOST, NULL);
    lv_obj_add_event_cb(b, cb, LV_EVENT_SHORT_CLICKED, st);
    lv_obj_add_event_cb(b, cb, LV_EVENT_LONG_PRESSED, st);
    lv_obj_add_event_cb(b, cb, LV_EVENT_LONG_PRESSED_REPEAT, st);
    return b;
}

static void phos_stepper_create(phos_stepper_t *st, lv_obj_t *parent,
                                lv_coord_t x, lv_coord_t y,
                                int *value, int vmin, int vmax,
                                void (*changed)(void)) {
    const lv_coord_t gap = 8;
    const lv_coord_t bw = PHOS_DIGIT_W * 2 + gap;
    const lv_coord_t bh = 24;
    const lv_coord_t pad = 16;

    st->value = value;
    st->vmin = vmin;
    st->vmax = vmax;
    st->changed = changed;

    st->box = lv_obj_create(parent);
    lv_obj_set_size(st->box, bw, bh + pad + PHOS_DIGIT_H + pad + bh);
    lv_obj_set_pos(st->box, x, y);
    lv_obj_set_style_bg_opa(st->box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(st->box, 0, 0);
    lv_obj_set_style_pad_all(st->box, 0, 0);
    lv_obj_clear_flag(st->box, LV_OBJ_FLAG_SCROLLABLE);

    st->btn_up = _phos_chevron_btn(st->box, true, 0, 0, bw, bh, st, _phos_step_up);

    st->d0 = lv_img_create(st->box);
    lv_obj_set_pos(st->d0, 0, bh + pad);
    lv_obj_clear_flag(st->d0, LV_OBJ_FLAG_CLICKABLE);

    st->d1 = lv_img_create(st->box);
    lv_obj_set_pos(st->d1, PHOS_DIGIT_W + gap, bh + pad);
    lv_obj_clear_flag(st->d1, LV_OBJ_FLAG_CLICKABLE);

    st->btn_down = _phos_chevron_btn(st->box, false, 0, bh + pad + PHOS_DIGIT_H + pad,
                                     bw, bh, st, _phos_step_down);
    phos_stepper_refresh(st);
}

#endif
