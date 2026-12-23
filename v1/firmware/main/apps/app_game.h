#ifndef APP_GAME_H
#define APP_GAME_H

#include <lvgl.h>
#include <Arduino.h>
#include <Preferences.h>
#include "src/kirby_font.h"
#include "ui/ui_helpers.h"
#include "ui/kirby_actor.h"
#include "ui/phos_clock.h"
#include "services/audio_service.h"
#include "ui/carousel.h"

#define GAME_STAR_COUNT      2
#define GAME_KIRBY_W         64
#define GAME_KIRBY_H         64
#define GAME_KIRBY_Y         132
#define GAME_KIRBY_MIN_X     8
#define GAME_KIRBY_MAX_X     (320 - GAME_KIRBY_W - 8)
#define GAME_KIRBY_STEP      55
#define GAME_STAR_SIZE       16
#define GAME_CATCH_DIST      42
#define GAME_LIVES_MAX       3
#define GAME_SPEED_BASE      3
#define GAME_SPEED_INC_EVERY 10

typedef enum { GAME_IDLE = 0, GAME_RUNNING, GAME_OVER } game_state_t;

static lv_obj_t *s_game_screen;
static lv_obj_t *s_game_sky;
static lv_obj_t *s_game_world;
static lv_obj_t *s_game_kirby;
static lv_obj_t *s_game_stars[GAME_STAR_COUNT];
static lv_obj_t *s_game_score_lbl;
static lv_obj_t *s_game_life_dot[3];
static lv_obj_t *s_game_overlay;
static lv_obj_t *s_game_overlay_lbl;
static lv_obj_t *s_game_overlay_caption;
static lv_obj_t *s_game_drag_lbl;
static phos_strip_t s_game_overlay_score;
static lv_obj_t *s_game_play_btn;
static lv_obj_t *s_game_quit_btn;

static Preferences    s_game_prefs;
static bool           s_game_prefs_ok;
static game_state_t   s_game_state     = GAME_IDLE;
static int            s_game_score      = 0;
static int            s_game_last_score = 0;
static int            s_game_high_score = 0;
static int            s_game_lives       = GAME_LIVES_MAX;
static int            s_game_speed       = GAME_SPEED_BASE;
static int            s_kirby_x          = (320 - GAME_KIRBY_W) / 2;
static int            s_star_x[GAME_STAR_COUNT];
static int            s_star_y[GAME_STAR_COUNT];
static bool           s_star_active[GAME_STAR_COUNT];

static int _game_rand_star_x(int idx) {
    static uint32_t seed = 12345;
    seed = seed * 1664525u + 1013904223u;
    int lane_w = (320 - 30) / GAME_STAR_COUNT;
    int base   = 15 + idx * lane_w;
    int offset = (int)(seed % (uint32_t)lane_w);
    return base + offset;
}

static void _game_spawn_star(int i) {
    s_star_x[i]      = _game_rand_star_x(i);
    s_star_y[i]      = -36 - (i * 30);
    s_star_active[i] = true;
    lv_obj_set_pos(s_game_stars[i], s_star_x[i], s_star_y[i]);
    lv_obj_clear_flag(s_game_stars[i], LV_OBJ_FLAG_HIDDEN);
}

static void _game_update_score_lbl(void) {
    char buf[4];
    int s = s_game_score;
    if (s < 0) s = 0;
    if (s > 999) s = 999;
    snprintf(buf, sizeof(buf), "%03d", s);
    lv_label_set_text(s_game_score_lbl, buf);
}

static void _game_score_flash_done(lv_timer_t *t) {
    (void)t;
    if (s_game_score_lbl)
        lv_obj_set_style_text_color(s_game_score_lbl, PHOS_GOLD, 0);
}

static void _game_score_flash(void) {
    if (!s_game_score_lbl) return;
    lv_obj_set_style_text_color(s_game_score_lbl, PHOS_CREAM, 0);
    lv_timer_t *u = lv_timer_create(_game_score_flash_done, 140, NULL);
    lv_timer_set_repeat_count(u, 1);
}

static void _game_refresh_life_dots(void) {
    int lost = GAME_LIVES_MAX - s_game_lives;
    for (int i = 0; i < GAME_LIVES_MAX; i++) {
        if (i >= lost)
            lv_obj_clear_flag(s_game_life_dot[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_game_life_dot[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void _game_hop_y(void *obj, int32_t v) {
    lv_obj_set_y((lv_obj_t *)obj, (lv_coord_t)v);
}

static void _game_kirby_hop(void) {
    if (!s_game_kirby) return;
    lv_anim_del(s_game_kirby, _game_hop_y);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_game_kirby);
    lv_anim_set_exec_cb(&a, _game_hop_y);
    lv_anim_set_values(&a, GAME_KIRBY_Y, GAME_KIRBY_Y - 8);
    lv_anim_set_time(&a, 90);
    lv_anim_set_playback_time(&a, 90);
    lv_anim_set_repeat_count(&a, 1);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void _game_prefs_init(void) {
    s_game_prefs_ok = s_game_prefs.begin("star_catch", false);
    if (!s_game_prefs_ok) return;
    s_game_high_score = (int)s_game_prefs.getUInt("hi", 0);
    s_game_last_score = (int)s_game_prefs.getUInt("last", 0);
}

static void _game_prefs_save_high(void) {
    if (!s_game_prefs_ok) return;
    s_game_prefs.putUInt("hi", (uint32_t)s_game_high_score);
}

static void _game_prefs_save_last(void) {
    if (!s_game_prefs_ok) return;
    s_game_prefs.putUInt("last", (uint32_t)s_game_last_score);
}

static void _game_refresh_overlay_scores(void) {
    char num[4];
    char cap[20];
    int shown;
    if (s_game_state == GAME_OVER) {
        shown = s_game_last_score;
        snprintf(cap, sizeof(cap), "HIGH %d", s_game_high_score);
    } else {
        shown = s_game_high_score;
        snprintf(cap, sizeof(cap), "LAST %d", s_game_last_score);
    }
    if (shown < 0) shown = 0;
    if (shown > 999) shown = 999;
    snprintf(num, sizeof(num), "%03d", shown);
    phos_strip_set(&s_game_overlay_score, num);
    lv_label_set_text(s_game_overlay_caption, cap);
    lv_obj_align(s_game_overlay_caption, LV_ALIGN_TOP_MID, 0, 120);
}

static void _game_show_overlay(const char *msg, const char *btn_label) {
    lv_label_set_text(s_game_overlay_lbl, msg);
    if (s_game_state == GAME_OVER) {
        lv_obj_set_style_text_font(s_game_overlay_lbl, KIRBY_FONT_LARGE, 0);
        lv_obj_set_style_text_color(s_game_overlay_lbl, PHOS_GOLD, 0);
        lv_obj_set_style_text_letter_space(s_game_overlay_lbl, 0, 0);
        lv_obj_align(s_game_overlay_lbl, LV_ALIGN_TOP_MID, 0, 16);
        ui_label_pulse(s_game_overlay_lbl);
        if (s_game_drag_lbl)
            lv_obj_add_flag(s_game_drag_lbl, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_set_style_text_font(s_game_overlay_lbl, KIRBY_FONT_SMALL, 0);
        lv_obj_set_style_text_color(s_game_overlay_lbl, PHOS_CREAM, 0);
        lv_obj_set_style_text_letter_space(s_game_overlay_lbl, 1, 0);
        lv_obj_align(s_game_overlay_lbl, LV_ALIGN_TOP_LEFT, 8, 8);
        ui_label_pulse_stop(s_game_overlay_lbl);
        if (s_game_drag_lbl)
            lv_obj_clear_flag(s_game_drag_lbl, LV_OBJ_FLAG_HIDDEN);
    }
    _game_refresh_overlay_scores();
    lv_obj_clear_flag(s_game_overlay_caption, LV_OBJ_FLAG_HIDDEN);
    ui_btn_relabel(s_game_play_btn, btn_label);
    lv_obj_add_flag(s_game_world, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_game_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_game_quit_btn, LV_OBJ_FLAG_HIDDEN);
}

static void _game_hide_overlay(void) {
    ui_label_pulse_stop(s_game_overlay_lbl);
    lv_obj_add_flag(s_game_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_game_world, LV_OBJ_FLAG_HIDDEN);
}

static void _game_start(void) {
    s_game_score  = 0;
    s_game_lives  = GAME_LIVES_MAX;
    s_game_speed  = GAME_SPEED_BASE;
    s_kirby_x     = (320 - GAME_KIRBY_W) / 2;
    lv_obj_set_pos(s_game_kirby, s_kirby_x, GAME_KIRBY_Y);
    if (s_game_score_lbl)
        lv_obj_set_style_text_color(s_game_score_lbl, PHOS_GOLD, 0);
    _game_update_score_lbl();
    _game_refresh_life_dots();
    for (int i = 0; i < GAME_STAR_COUNT; i++) {
        _game_spawn_star(i);
    }
    s_game_state = GAME_RUNNING;
    _game_hide_overlay();
    lv_obj_clear_flag(s_game_quit_btn, LV_OBJ_FLAG_HIDDEN);
    audio_play_game_start();
    audio_start_game_song();
}

static void _game_loop_cb(lv_timer_t *t) {
    if (s_game_state != GAME_RUNNING) return;

    int kirby_cx = s_kirby_x + GAME_KIRBY_W / 2;
    int kirby_cy = GAME_KIRBY_Y + GAME_KIRBY_H / 2;

    for (int i = 0; i < GAME_STAR_COUNT; i++) {
        if (!s_star_active[i]) continue;

        s_star_y[i] += s_game_speed;
        lv_obj_set_pos(s_game_stars[i], s_star_x[i], s_star_y[i]);

        int star_cx = s_star_x[i] + GAME_STAR_SIZE / 2;
        int star_cy = s_star_y[i] + GAME_STAR_SIZE / 2;

        int dx = kirby_cx - star_cx;
        int dy = kirby_cy - star_cy;
        bool caught = (dx * dx + dy * dy) < (GAME_CATCH_DIST * GAME_CATCH_DIST)
                      && s_star_y[i] > (GAME_KIRBY_Y - GAME_STAR_SIZE);

        if (caught) {
            s_game_score++;
            _game_update_score_lbl();
            _game_score_flash();
            if (s_game_score % GAME_SPEED_INC_EVERY == 0) {
                s_game_speed++;
                audio_play_game_speedup();
            } else {
                audio_play_game_catch();
            }
            _game_kirby_hop();
            _game_spawn_star(i);
        } else if (s_star_y[i] > 240) {
            s_game_lives--;
            _game_refresh_life_dots();
            audio_play_game_miss();

            if (s_game_lives <= 0) {
                s_game_state = GAME_OVER;
                for (int j = 0; j < GAME_STAR_COUNT; j++) {
                    lv_obj_add_flag(s_game_stars[j], LV_OBJ_FLAG_HIDDEN);
                }
                s_game_last_score = s_game_score;
                _game_prefs_save_last();
                bool new_high = s_game_score > s_game_high_score;
                if (new_high) {
                    s_game_high_score = s_game_score;
                    _game_prefs_save_high();
                }
                audio_stop_game_song();
                if (new_high)
                    audio_play_game_highscore();
                else
                    audio_play_game_over();
                _game_show_overlay("GAME OVER", "Play Again");
                return;
            } else {
                _game_spawn_star(i);
            }
        }
    }
}

static void _game_play_btn_cb(lv_event_t *e) {
    if (s_game_state == GAME_IDLE || s_game_state == GAME_OVER) {
        audio_play_ui_click();
        _game_start();
    }
}

static void _game_quit_btn_cb(lv_event_t *e) {
    s_game_state = GAME_IDLE;
    for (int i = 0; i < GAME_STAR_COUNT; i++) {
        lv_obj_add_flag(s_game_stars[i], LV_OBJ_FLAG_HIDDEN);
    }
    audio_stop_game_song();
    _game_show_overlay("STAR CATCHER", "Play");
    audio_play_ui_click();
}

static bool app_game_is_running(void) {
    return s_game_state == GAME_RUNNING;
}

static void app_game_touch_update(int touch_x) {
    if (s_game_state != GAME_RUNNING) return;
    int new_x = touch_x - GAME_KIRBY_W / 2;
    if (new_x < GAME_KIRBY_MIN_X) new_x = GAME_KIRBY_MIN_X;
    if (new_x > GAME_KIRBY_MAX_X) new_x = GAME_KIRBY_MAX_X;
    s_kirby_x = new_x;
    lv_obj_set_pos(s_game_kirby, s_kirby_x, GAME_KIRBY_Y);
}

static lv_obj_t *app_game_create(void) {
    _game_prefs_init();

    s_game_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_game_screen, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_bg_grad_dir(s_game_screen, LV_GRAD_DIR_NONE, 0);
    lv_obj_clear_flag(s_game_screen, LV_OBJ_FLAG_SCROLLABLE);
    s_game_sky = ui_world_sky_create(s_game_screen, 3);

    s_game_world = lv_obj_create(s_game_screen);
    lv_obj_set_size(s_game_world, 320, 240);
    lv_obj_set_pos(s_game_world, 0, 0);
    lv_obj_set_style_bg_opa(s_game_world, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_game_world, 0, 0);
    lv_obj_set_style_pad_all(s_game_world, 0, 0);
    lv_obj_clear_flag(s_game_world, LV_OBJ_FLAG_SCROLLABLE);

    ui_cloud_play_deck(s_game_world);

    s_game_score_lbl = lv_label_create(s_game_world);
    lv_obj_set_style_text_font(s_game_score_lbl, KIRBY_FONT_MEDIUM, 0);
    lv_obj_set_style_text_color(s_game_score_lbl, PHOS_GOLD, 0);
    lv_label_set_text(s_game_score_lbl, "000");
    lv_obj_set_style_text_letter_space(s_game_score_lbl, 1, 0);
    lv_obj_set_pos(s_game_score_lbl, 8, 8);

    const int gem_sz = 8;
    const int gem_gap = 4;
    const int gem_y = 8;
    const int right_x = 320 - 8 - gem_sz;
    for (int i = 0; i < 3; i++) {
        s_game_life_dot[i] = lv_obj_create(s_game_world);
        lv_obj_set_size(s_game_life_dot[i], gem_sz, gem_sz);
        lv_obj_set_pos(s_game_life_dot[i], right_x - i * (gem_sz + gem_gap), gem_y);
        lv_obj_set_style_radius(s_game_life_dot[i], 0, 0);
        lv_obj_set_style_bg_color(s_game_life_dot[i], PHOS_PINK, 0);
        lv_obj_set_style_bg_grad_dir(s_game_life_dot[i], LV_GRAD_DIR_NONE, 0);
        lv_obj_set_style_border_color(s_game_life_dot[i], PHOS_GOLD, 0);
        lv_obj_set_style_border_width(s_game_life_dot[i], 1, 0);
        lv_obj_set_style_pad_all(s_game_life_dot[i], 0, 0);
        lv_obj_clear_flag(s_game_life_dot[i], LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }
    _game_refresh_life_dots();

    s_game_kirby = kirby_actor_create(s_game_world, (lv_coord_t)s_kirby_x, GAME_KIRBY_Y, false);

    for (int i = 0; i < GAME_STAR_COUNT; i++) {
        s_game_stars[i] = lv_img_create(s_game_world);
        lv_img_set_src(s_game_stars[i], &warp_star_spr);
        lv_obj_set_pos(s_game_stars[i], 0, -30);
        lv_obj_add_flag(s_game_stars[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_game_stars[i], LV_OBJ_FLAG_CLICKABLE);
    }

    lv_obj_move_foreground(s_game_score_lbl);
    for (int i = 0; i < 3; i++)
        lv_obj_move_foreground(s_game_life_dot[i]);

    s_game_overlay = lv_obj_create(s_game_screen);
    lv_obj_set_size(s_game_overlay, 320, 240);
    lv_obj_set_pos(s_game_overlay, 0, 0);
    lv_obj_set_style_bg_color(s_game_overlay, KIRBY_BG_DEEP, 0);
    lv_obj_set_style_bg_grad_dir(s_game_overlay, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_bg_opa(s_game_overlay, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_game_overlay, 0, 0);
    lv_obj_set_style_radius(s_game_overlay, 0, 0);
    lv_obj_set_style_pad_all(s_game_overlay, 0, 0);
    lv_obj_clear_flag(s_game_overlay, LV_OBJ_FLAG_SCROLLABLE);

    ui_cloud_room(s_game_overlay, UI_CLOUD_ROOM_GAME);
    ui_stage_star(s_game_overlay, 280, 168);
    ui_room_pips(s_game_overlay, 3);

    s_game_overlay_lbl = lv_label_create(s_game_overlay);
    lv_label_set_text(s_game_overlay_lbl, "STAR CATCHER");
    lv_obj_set_style_text_font(s_game_overlay_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_game_overlay_lbl, PHOS_CREAM, 0);
    lv_obj_set_style_text_letter_space(s_game_overlay_lbl, 1, 0);
    lv_obj_align(s_game_overlay_lbl, LV_ALIGN_TOP_LEFT, 8, 8);

    phos_strip_create_centered(&s_game_overlay_score, s_game_overlay, 48, "000",
                               PHOS_STRIP_GAP);

    s_game_overlay_caption = lv_label_create(s_game_overlay);
    lv_label_set_text(s_game_overlay_caption, "LAST 0");
    lv_obj_set_style_text_font(s_game_overlay_caption, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_game_overlay_caption, PHOS_CREAM, 0);
    lv_obj_set_style_text_letter_space(s_game_overlay_caption, 1, 0);
    lv_obj_align(s_game_overlay_caption, LV_ALIGN_TOP_MID, 0, 120);

    s_game_drag_lbl = lv_label_create(s_game_overlay);
    lv_label_set_text(s_game_drag_lbl, "DRAG KIRBY");
    lv_obj_set_style_text_font(s_game_drag_lbl, KIRBY_FONT_SMALL, 0);
    lv_obj_set_style_text_color(s_game_drag_lbl, PHOS_PINK, 0);
    lv_obj_set_style_text_letter_space(s_game_drag_lbl, 1, 0);
    lv_obj_align(s_game_drag_lbl, LV_ALIGN_TOP_RIGHT, -8, 8);

    s_game_play_btn = ui_btn(s_game_overlay, "Play", 72, UI_STAGE_BTN_Y, 176, UI_STAGE_BTN_H, BTN_GREEN);
    lv_obj_add_event_cb(s_game_play_btn, _game_play_btn_cb, LV_EVENT_CLICKED, NULL);

    s_game_quit_btn = ui_btn(s_game_world, "Quit", 112, 8, 96, 24, BTN_GRAY);
    lv_obj_add_event_cb(s_game_quit_btn, _game_quit_btn_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(s_game_quit_btn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_game_quit_btn);

    lv_timer_create(_game_loop_cb, 33, NULL);

    _game_show_overlay("STAR CATCHER", "Play");
    if (getenv("KIRBY_SIM_START_GAME"))
        _game_start();
    else if (getenv("KIRBY_SIM_GAME_OVER")) {
        s_game_last_score = 12;
        if (s_game_high_score < 40) s_game_high_score = 40;
        s_game_state = GAME_OVER;
        _game_show_overlay("GAME OVER", "Play Again");
    }

    return s_game_screen;
}
#endif
