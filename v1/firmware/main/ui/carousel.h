#ifndef CAROUSEL_H
#define CAROUSEL_H

#include <lvgl.h>
#include "services/audio_service.h"
#include "kirby_actor.h"

#define GESTURE_NONE          0x00
#define GESTURE_SLIDE_UP      0x01
#define GESTURE_SLIDE_DOWN    0x02
#define GESTURE_SLIDE_LEFT    0x03
#define GESTURE_SLIDE_RIGHT   0x04
#define GESTURE_DOUBLE_CLICK  0x0B
#define GESTURE_LONG_PRESS    0x0C

static lv_obj_t *s_carousel_screens[4];
static int        s_carousel_count = 0;
static int        s_carousel_idx   = 0;

static void carousel_init(lv_obj_t **screens, int count) {
    s_carousel_count = count;
    for (int i = 0; i < count && i < 4; i++) {
        s_carousel_screens[i] = screens[i];
    }
}

static int carousel_current(void) {
    return s_carousel_idx;
}

static void carousel_goto_clock(bool animated) {
    s_carousel_idx = 0;
    if (animated) {
        lv_scr_load_anim(s_carousel_screens[0], LV_SCR_LOAD_ANIM_FADE_ON, 180, 0, false);
    } else {
        lv_disp_load_scr(s_carousel_screens[0]);
    }
}

static void _carousel_hello_if_clock(int prev, int idx) {
    if (idx == 0 && prev != 0)
        kirby_actor_hello();
}

static void _carousel_goto(int idx, lv_scr_load_anim_t anim) {
    int prev = s_carousel_idx;
    lv_obj_t *old_scr = s_carousel_screens[prev];
    s_carousel_idx = idx;
    lv_obj_t *new_scr = s_carousel_screens[s_carousel_idx];
    lv_scr_load_anim(new_scr, anim, 160, 0, false);
    // MOVE animates both screens. Matching paths keep their panorama edges
    // locked together for the full transition.
    lv_anim_t *a_new = lv_anim_get(new_scr, (lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_t *a_old = lv_anim_get(old_scr, (lv_anim_exec_xcb_t)lv_obj_set_x);
    if (a_new) lv_anim_set_path_cb(a_new, lv_anim_path_ease_out);
    if (a_old) lv_anim_set_path_cb(a_old, lv_anim_path_ease_out);
    _carousel_hello_if_clock(prev, idx);
}

static void carousel_goto_index(int idx) {
    if (idx < 0 || idx >= s_carousel_count) return;
    if (idx == s_carousel_idx) return;
    int prev = s_carousel_idx;
    s_carousel_idx = idx;
    lv_scr_load_anim(s_carousel_screens[idx], LV_SCR_LOAD_ANIM_FADE_ON, 180, 0, false);
    _carousel_hello_if_clock(prev, idx);
}

static void carousel_pull_clock(void) {
    if (s_carousel_idx == 0) return;
    s_carousel_idx = 0;
    lv_scr_load_anim(s_carousel_screens[0], LV_SCR_LOAD_ANIM_FADE_ON, 180, 0, false);
}

static void carousel_jump(int idx) {
    if (idx < 0 || idx >= s_carousel_count) return;
    s_carousel_idx = idx;
    lv_disp_load_scr(s_carousel_screens[idx]);
}

static void carousel_handle_gesture(uint8_t gesture) {
    if (gesture == GESTURE_SLIDE_LEFT) {
        int next = (s_carousel_idx + 1) % s_carousel_count;
        _carousel_goto(next, LV_SCR_LOAD_ANIM_MOVE_LEFT);
        audio_play_ui_swipe();
    } else if (gesture == GESTURE_SLIDE_RIGHT) {
        int prev = (s_carousel_idx - 1 + s_carousel_count) % s_carousel_count;
        _carousel_goto(prev, LV_SCR_LOAD_ANIM_MOVE_RIGHT);
        audio_play_ui_swipe();
    }
}
#endif
