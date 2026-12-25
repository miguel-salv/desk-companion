#include "../audio/sound.h"
#include "kirby.h"
#include "pages.h"
#include "star_lines_page.h"
#include "ui.h"

static lv_obj_t *menu, *title, *hint, *caption, *play, *field, *score, *miss, *hearts[StarCatch::LIVES], *stars[StarCatch::STARS];
static Digits big_score;
static Kirby kirby;
static uint32_t last_step = 0, missed_at = 0;
static constexpr int MISS_MS = 700;

static void create(Brain &b, lv_obj_t *page, lv_obj_t *upper) {
    star_lines_create(b, upper);
    menu = box(page, 0, 0, SCREEN_W, SCREEN_H);
    picture(menu, &cloud_small_sprite, MARGIN, 250);
    picture(menu, &cloud_small_sprite, 396, 250);
    bob(picture(menu, &star_sprite, 416, 196), 196);
    bob(picture(menu, &star_sprite, 32, 196), 196);
    room_name(menu, GAME_ROOM, "GAME");
    corner(label(menu, "STAR CATCHER", COLOR_CREAM, true), false, 0);
    nav(menu, "LINES", true);
    hint = label(menu, "DRAG KIRBY", COLOR_CREAM);
    to_right(hint, BOTTOM_Y);
    title = centred(label(menu, "", COLOR_CREAM, true), 50);  // whose score the big number is
    big_score.create(menu, SCREEN_W / 2, 80, "0");
    caption = centred(label(menu, "", COLOR_CREAM), 186);
    play = button(menu, "Play", 96, 212, 288, 66, Fill::Pink, [&b] {
        b.game.start();
        last_step = lv_tick_get();
        sound_play(Sfx::GameStart);
        sound_loop(Tune::Game);
    });

    field = box(page, 0, 0, SCREEN_W, SCREEN_H);
    picture(field, &cloud_small_sprite, 6, 276);
    picture(field, &cloud_mid_sprite, 84, 270);
    picture(field, &cloud_small_sprite, 214, 276);
    picture(field, &cloud_mid_sprite, 292, 271);
    picture(field, &cloud_small_sprite, 410, 276);
    kirby.create(field, 0, GAME_KIRBY_Y, false);
    for (auto &s : stars) s = picture(field, &star_sprite, 0, -50);
    score = label(field, "000", COLOR_GOLD, true);
    lv_obj_set_pos(score, MARGIN, 22);
    miss = label(field, "MISSED", COLOR_CREAM, true);
    show(miss, false);
    for (int i = 0; i < StarCatch::LIVES; i++) {  // a lost life stays as an outline
        hearts[i] = box(field, SCREEN_W - MARGIN - 20 - i * 28, 22, 20, 20);
        lv_obj_set_style_bg_color(hearts[i], COLOR_PINK, 0);
        lv_obj_set_style_border_color(hearts[i], COLOR_GOLD, 0);
        lv_obj_set_style_border_width(hearts[i], 2, 0);
    }
    tap_margin(button(field, "Quit", 176, MARGIN, 128, 40, Fill::Bronze, [&b] {
        b.game.quit();
        sound_loop(Tune::None);
    }), MARGIN);
}

static std::string points(int n) { return std::to_string(n > 999 ? 999 : n); }

// Says so where the star came down, for a moment.
static void show_miss(int x) {
    missed_at = lv_tick_get();
    const int w = 6 * 24;
    lv_obj_set_pos(miss, LV_CLAMP(MARGIN, x + StarCatch::STAR / 2 - w / 2, SCREEN_W - MARGIN - w), 236);
    show(miss, true);
}

static void react(Brain &b, StarCatch::Event e) {
    switch (e) {
        case StarCatch::Event::None: return;
        case StarCatch::Event::Caught:  sound_play(Sfx::Catch); kirby.hop(); break;
        case StarCatch::Event::SpeedUp: sound_play(Sfx::SpeedUp); kirby.hop(); break;
        case StarCatch::Event::Missed:  sound_play(Sfx::Miss); break;
        case StarCatch::Event::Over:
            sound_loop(Tune::None);
            sound_play(b.game.new_high ? Sfx::HighScore : Sfx::GameOver);
            if (b.game.new_high) b.mood.cheer(b.now());
            b.save_soon();
            break;
    }
}

static void update(Brain &b) {
    star_lines_update(b);
    StarCatch &g = b.game;
    const bool playing = g.state == StarCatch::State::Playing;
    if (playing) {
        // Hold still while the alarm or timer is ringing on top.
        if (b.ringing() != Ringing::No) last_step = lv_tick_get();
        for (int n = 0; lv_tick_elaps(last_step) >= StarCatch::STEP_MS && g.state == StarCatch::State::Playing; n++) {
            last_step += StarCatch::STEP_MS;
            if (n > 5) last_step = lv_tick_get();  // fell far behind: skip ahead
            int low = 0;  // the star about to land, if one does
            for (int i = 1; i < StarCatch::STARS; i++) if (g.stars[i].y > g.stars[low].y) low = i;
            const int x = g.stars[low].x;
            const StarCatch::Event e = g.step();
            if (e == StarCatch::Event::Missed) show_miss(x);
            react(b, e);
        }
        kirby.set_x(g.player_x);
        for (int i = 0; i < StarCatch::STARS; i++) lv_obj_set_pos(stars[i], g.stars[i].x, g.stars[i].y);
        set_text(score, points(g.score));
        static int lives = -1;
        if (lives != g.lives) {
            lives = g.lives;
            for (int i = 0; i < StarCatch::LIVES; i++) lv_obj_set_style_bg_opa(hearts[i], i < lives ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        }
    }
    if (!playing || lv_tick_elaps(missed_at) > MISS_MS) show(miss, false);
    show(field, g.state == StarCatch::State::Playing);
    show(menu, g.state != StarCatch::State::Playing);

    static int seen = -1, seen_high = -1;
    if (seen == (int)g.state && seen_high == g.high) return;
    seen = (int)g.state;
    seen_high = g.high;
    const bool over = g.state == StarCatch::State::Over;
    set_text(title, !over ? "HIGH SCORE" : g.new_high ? "NEW HIGH SCORE!" : "GAME OVER");
    set_color(title, over && g.new_high ? COLOR_GOLD : COLOR_CREAM);
    show(hint, !over);
    big_score.set(points(over ? g.last : g.high));
    set_text(caption, !over ? "LAST TIME " + std::to_string(g.last) : g.new_high ? "" : "HIGH SCORE " + std::to_string(g.high));
    set_text(lv_obj_get_child(play, 0), over ? "Play again" : "Play");
}

void game_page_drag(Brain &b, int x) { b.game.move_to(x); }

const Page game_page = {create, update};
