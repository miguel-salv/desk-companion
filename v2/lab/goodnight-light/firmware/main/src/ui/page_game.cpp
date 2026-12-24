#include "../audio/sound.h"
#include "kirby.h"
#include "pages.h"
#include "star_lines_page.h"
#include "ui.h"

static lv_obj_t *menu, *title, *hint, *caption, *play, *field, *score, *hearts[StarCatch::LIVES], *stars[StarCatch::STARS];
static Digits big_score;
static Kirby kirby;
static uint32_t last_step = 0;

static void create(Brain &b, lv_obj_t *page, lv_obj_t *upper) {
    star_lines_create(b, upper);
    menu = box(page, 0, 0, SCREEN_W, SCREEN_H);
    picture(menu, &cloud_small_sprite, 14, 266);
    picture(menu, &cloud_mid_sprite, 184, 260);
    picture(menu, &cloud_small_sprite, 396, 268);
    bob(picture(menu, &star_sprite, 408, 206), 206);
    room_name(menu, GAME_ROOM, "GAME");
    title = label(menu, "STAR CATCHER", COLOR_CREAM);
    corner(label(menu, "^ STAR LINES", COLOR_PINK), true, 0);
    hint = label(menu, "DRAG KIRBY", COLOR_CREAM);
    corner(title, false, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_RIGHT, -MARGIN, 297);
    big_score.create(menu, SCREEN_W / 2, 50, "000");
    caption = label(menu, "", COLOR_CREAM);
    lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, 160);
    play = button(menu, "Play", 108, 190, 264, 52, Fill::Pink, [&b] {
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
    lv_obj_set_pos(score, MARGIN, 10);
    for (int i = 0; i < StarCatch::LIVES; i++) {
        hearts[i] = box(field, SCREEN_W - MARGIN - 14 - i * 20, 12, 14, 14);
        lv_obj_set_style_bg_color(hearts[i], COLOR_PINK, 0);
        lv_obj_set_style_bg_opa(hearts[i], LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(hearts[i], COLOR_GOLD, 0);
        lv_obj_set_style_border_width(hearts[i], 2, 0);
    }
    button(field, "Quit", 180, 6, 120, 40, Fill::Bronze, [&b] {
        b.game.quit();
        sound_loop(Tune::None);
    });
}

static std::string three(int n) {
    char s[8];
    snprintf(s, sizeof s, "%03d", n > 999 ? 999 : n);
    return s;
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
            react(b, g.step());
        }
        kirby.set_x(g.player_x);
        for (int i = 0; i < StarCatch::STARS; i++) lv_obj_set_pos(stars[i], g.stars[i].x, g.stars[i].y);
        set_text(score, three(g.score));
        for (int i = 0; i < StarCatch::LIVES; i++) show(hearts[i], i < g.lives);
    }
    show(field, g.state == StarCatch::State::Playing);
    show(menu, g.state != StarCatch::State::Playing);

    static int seen = -1, seen_high = -1;
    if (seen == (int)g.state && seen_high == g.high) return;
    seen = (int)g.state;
    seen_high = g.high;
    const bool over = g.state == StarCatch::State::Over;
    set_text(title, over ? (g.new_high ? "NEW HIGH SCORE" : "GAME OVER") : "STAR CATCHER");
    lv_obj_set_style_text_color(title, over ? COLOR_GOLD : COLOR_CREAM, 0);
    show(hint, !over);
    big_score.set(three(over ? g.last : g.high));
    set_text(caption, over ? "HIGH " + std::to_string(g.high) : "LAST " + std::to_string(g.last));
    set_text(lv_obj_get_child(play, 0), over ? "Again" : "Play");
}

void game_page_drag(Brain &b, int x) { b.game.move_to(x); }

const Page game_page = {create, update};
