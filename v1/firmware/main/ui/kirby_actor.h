#ifndef KIRBY_ACTOR_H
#define KIRBY_ACTOR_H

#include <stdint.h>
#include <Arduino.h>
#include <lvgl.h>
#include "ui_helpers.h"
#include "kirby_sprite.h"
#include "services/audio_service.h"

static uint32_t s_kirby_rng = 0xA5A5u;

typedef struct {
    lv_obj_t *img;
    lv_coord_t rest_y;
    uint8_t busy;
    uint8_t hop_phase;
    uint8_t wave_left;
    uint8_t wave_flip;
    uint8_t hello;
} _kirby_clock_t;

static _kirby_clock_t s_kirby_clock;

static uint32_t _kirby_rnd(void) {
    s_kirby_rng = s_kirby_rng * 1664525u + 1013904223u;
    return s_kirby_rng;
}

static void _kirby_bob_y(void *obj, int32_t v) {
    lv_obj_set_y((lv_obj_t *)obj, (lv_coord_t)v);
}

static void _kirby_hop_y(void *obj, int32_t v) {
    lv_obj_set_y((lv_obj_t *)obj, (lv_coord_t)v);
}

static void _kirby_start_bob(lv_obj_t *img, lv_coord_t rest_y) {
    lv_anim_del(img, _kirby_bob_y);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, img);
    lv_anim_set_exec_cb(&a, _kirby_bob_y);
    lv_anim_set_values(&a, rest_y, rest_y - 6);
    lv_anim_set_time(&a, 640);
    lv_anim_set_playback_time(&a, 640);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void _kirby_hop_anim(lv_obj_t *img, int32_t y0, int32_t y1, uint32_t ms,
                            uint32_t playback_ms, lv_anim_path_cb_t path,
                            lv_anim_ready_cb_t ready);

static void _kirby_hop_done(lv_anim_t *a) {
    lv_obj_t *img = (lv_obj_t *)a->var;
    lv_img_set_src(img, &kirby_spr_idle);
    _kirby_start_bob(img, s_kirby_clock.rest_y);
    s_kirby_clock.busy = 0;
    s_kirby_clock.hop_phase = 0;
}

static void _kirby_hop_next(lv_anim_t *a) {
    lv_obj_t *img = (lv_obj_t *)a->var;
    lv_coord_t y = s_kirby_clock.rest_y;
    s_kirby_clock.hop_phase++;
    if (s_kirby_clock.hop_phase == 1) {
        lv_img_set_src(img, &kirby_spr_idle);
        _kirby_hop_anim(img, y + 3, y - 16, 110, 0, lv_anim_path_ease_out, _kirby_hop_next);
    } else if (s_kirby_clock.hop_phase == 2) {
        lv_img_set_src(img, &kirby_spr_squash);
        _kirby_hop_anim(img, y - 16, y, 130, 0, lv_anim_path_ease_in, _kirby_hop_next);
    } else {
        lv_img_set_src(img, &kirby_spr_idle);
        _kirby_hop_anim(img, y, y - 6, 70, 80, lv_anim_path_ease_out, _kirby_hop_done);
    }
}

static void _kirby_hop_anim(lv_obj_t *img, int32_t y0, int32_t y1, uint32_t ms,
                            uint32_t playback_ms, lv_anim_path_cb_t path,
                            lv_anim_ready_cb_t ready) {
    lv_anim_del(img, _kirby_hop_y);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, img);
    lv_anim_set_exec_cb(&a, _kirby_hop_y);
    lv_anim_set_values(&a, y0, y1);
    lv_anim_set_time(&a, ms);
    if (playback_ms)
        lv_anim_set_playback_time(&a, playback_ms);
    lv_anim_set_repeat_count(&a, 1);
    lv_anim_set_path_cb(&a, path);
    lv_anim_set_ready_cb(&a, ready);
    lv_anim_start(&a);
}

static void _kirby_unblink(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    if (img == s_kirby_clock.img && s_kirby_clock.busy)
        return;
    lv_img_set_src(img, &kirby_spr_idle);
}

static void _kirby_blink_close2(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    if (img == s_kirby_clock.img && s_kirby_clock.busy)
        return;
    lv_img_set_src(img, &kirby_spr_blink);
    lv_timer_t *u = lv_timer_create(_kirby_unblink, 140, img);
    lv_timer_set_repeat_count(u, 1);
}

static void _kirby_unblink_then_second(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    if (img == s_kirby_clock.img && s_kirby_clock.busy)
        return;
    lv_img_set_src(img, &kirby_spr_idle);
    lv_timer_t *u = lv_timer_create(_kirby_blink_close2, 80, img);
    lv_timer_set_repeat_count(u, 1);
}

static void _kirby_blink_cb(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    lv_img_set_src(img, &kirby_spr_blink);
    lv_timer_t *u = lv_timer_create(_kirby_unblink, 140, img);
    lv_timer_set_repeat_count(u, 1);
}

static uint32_t _kirby_blink_period(void) {
    return 2000u + (_kirby_rnd() % 2201u);
}

static void _kirby_idle_blink_cb(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    if (s_kirby_clock.busy) {
        lv_timer_set_period(t, _kirby_blink_period());
        return;
    }
    lv_img_set_src(img, &kirby_spr_blink);
    if ((_kirby_rnd() & 3u) == 0u) {
        lv_timer_t *u = lv_timer_create(_kirby_unblink_then_second, 140, img);
        lv_timer_set_repeat_count(u, 1);
    } else {
        lv_timer_t *u = lv_timer_create(_kirby_unblink, 140, img);
        lv_timer_set_repeat_count(u, 1);
    }
    lv_timer_set_period(t, _kirby_blink_period());
}

static void _kirby_pose_end(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    lv_img_set_src(img, &kirby_spr_idle);
    s_kirby_clock.busy = 0;
}

static void _kirby_wave_tick(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    s_kirby_clock.wave_flip ^= 1u;
    lv_img_set_src(img, s_kirby_clock.wave_flip ? &kirby_spr_wave2 : &kirby_spr_wave);
    if (--s_kirby_clock.wave_left == 0) {
        lv_img_set_src(img, &kirby_spr_idle);
        s_kirby_clock.busy = 0;
    }
}

static uint32_t _kirby_pose_period(void) {
    return 12000u + (_kirby_rnd() % 10001u);
}

static void _kirby_start_wave(lv_obj_t *img) {
    s_kirby_clock.busy = 1;
    s_kirby_clock.wave_flip = 0;
    s_kirby_clock.wave_left = 6;
    lv_img_set_src(img, &kirby_spr_wave);
    lv_timer_t *u = lv_timer_create(_kirby_wave_tick, 120, img);
    lv_timer_set_repeat_count(u, 6);
}

static void kirby_actor_hello(void) {
    if (!s_kirby_clock.img) return;
    if (s_kirby_clock.busy) {
        s_kirby_clock.hello = 1;
        return;
    }
    s_kirby_clock.hello = 0;
    _kirby_start_wave(s_kirby_clock.img);
}

static void _kirby_pose_cb(lv_timer_t *t) {
    lv_obj_t *img = (lv_obj_t *)t->user_data;
    if (s_kirby_clock.busy) {
        lv_timer_set_period(t, _kirby_pose_period());
        return;
    }
    if (s_kirby_clock.hello) {
        s_kirby_clock.hello = 0;
        _kirby_start_wave(img);
        lv_timer_set_period(t, _kirby_pose_period());
        return;
    }

    s_kirby_clock.busy = 1;
    if ((_kirby_rnd() & 1u) == 0u) {
        _kirby_start_wave(img);
    } else {
        lv_img_set_src(img, &kirby_spr_inhale);
        lv_timer_t *u = lv_timer_create(_kirby_pose_end, 900, img);
        lv_timer_set_repeat_count(u, 1);
    }
    lv_timer_set_period(t, _kirby_pose_period());
}

static void _kirby_tap_cb(lv_event_t *e) {
    if (s_kirby_clock.busy)
        return;
    lv_obj_t *img = lv_event_get_target(e);
    s_kirby_clock.busy = 1;
    s_kirby_clock.hop_phase = 0;
    lv_img_set_src(img, &kirby_spr_squash);
    lv_anim_del(img, _kirby_bob_y);
    lv_anim_del(img, _kirby_hop_y);
    audio_play_kirby_hop();
    _kirby_hop_anim(img, s_kirby_clock.rest_y, s_kirby_clock.rest_y + 3, 75, 0,
                    lv_anim_path_ease_in, _kirby_hop_next);
}

static lv_obj_t *kirby_actor_create(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, bool bob) {
    s_kirby_rng ^= millis() | 1u;

    lv_obj_t *img = lv_img_create(parent);
    lv_img_set_src(img, &kirby_spr_idle);
    lv_obj_set_pos(img, x, y);
    lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE);

    if (bob) {
        s_kirby_clock.img = img;
        s_kirby_clock.rest_y = y;
        s_kirby_clock.busy = 0;
        s_kirby_clock.hop_phase = 0;
        s_kirby_clock.wave_left = 0;
        s_kirby_clock.wave_flip = 0;
        s_kirby_clock.hello = 0;
        _kirby_start_bob(img, y);
        lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(img, _kirby_tap_cb, LV_EVENT_CLICKED, NULL);
        lv_timer_create(_kirby_idle_blink_cb, _kirby_blink_period(), img);
        lv_timer_create(_kirby_pose_cb, _kirby_pose_period(), img);
    } else {
        lv_timer_create(_kirby_blink_cb, 2600, img);
    }
    return img;
}
#endif
