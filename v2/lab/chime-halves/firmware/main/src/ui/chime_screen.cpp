#include "chime_screen.h"
#include <array>
#include "../audio/sound.h"
#include "../core/bells.h"
#include "../core/chime_halves.h"
#include "kirby.h"
#include "pages.h"
#include "voice_screen.h"

using Tune4 = std::array<int, ChimeHalves::NOTES>;
static constexpr int NOTES = ChimeHalves::NOTES, HALF = ChimeHalves::HALF, HEIGHTS = ChimeHalves::HEIGHTS;
static constexpr int WHOLE_MS = Bells::AT_MS[NOTES - 1] + Bells::RING_MS;

static ChimeHalves *find(Brain &b) { return b.features.off() ? nullptr : (ChimeHalves *)b.features.find("chime"); }

// ---- Playing it ----

static bool playing = false;
static uint32_t play_at = 0;

static void play(Brain &b, const ChimeHalves &c) {
    uint16_t hz[NOTES];
    const Tune4 t = c.tune(b);
    for (int i = 0; i < NOTES; i++) hz[i] = (uint16_t)ChimeHalves::hz(t[i]);
    sound_bells(hz, NOTES, c.loudness());
    playing = true;
    play_at = lv_tick_get();
}
static void play_one(const ChimeHalves &c, int height) {
    const uint16_t hz = (uint16_t)ChimeHalves::hz(height);
    sound_bells(&hz, 1, c.loudness());
    playing = false;
}

// ---- Shapes: a gold star for ours, a pink planet for theirs, as in Star Lines ----

static void square(lv_draw_ctx_t *ctx, int cx, int cy, int w, int h, lv_draw_rect_dsc_t &d) {
    const lv_area_t r = {(lv_coord_t)(cx - w / 2), (lv_coord_t)(cy - h / 2), (lv_coord_t)(cx - w / 2 + w - 1), (lv_coord_t)(cy - h / 2 + h - 1)};
    lv_draw_rect(ctx, &d, &r);
}
static void planet(lv_draw_ctx_t *ctx, int cx, int cy, int size, int border) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = COLOR_PINK;
    d.border_color = COLOR_CREAM;
    d.border_width = (lv_coord_t)border;
    square(ctx, cx, cy, size, size, d);
}
static void small_star(lv_draw_ctx_t *ctx, int cx, int cy, int size) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = COLOR_GOLD;
    square(ctx, cx, cy, size / 3, size, d);
    square(ctx, cx, cy, size, size / 3, d);
    square(ctx, cx, cy, size * 2 / 3, size * 2 / 3, d);
}

// ---- Four small stars on the clock page, while it rings and for a moment after ----

static constexpr int SMALL_X = 340, SMALL_Y = 142, SMALL_W = 128, SMALL_H = 64, STAY_MS = 9000;
static struct {
    lv_obj_t *box;
    int shown = 0;               // how many have sounded
    bool on = false, blink = false;
    uint32_t since = 0;
    Tune4 tune{};
    bool mine[NOTES] = {}, fresh[NOTES] = {};
} small;

static void draw_small(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(small.box, &a);
    auto at = [&](int i) { return lv_point_t{(lv_coord_t)(a.x1 + 16 + i * 32), (lv_coord_t)(a.y2 - 10 - small.tune[i] * 6)}; };
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = COLOR_CREAM;
    line.width = 2;
    line.opa = LV_OPA_50;
    for (int i = 0; i + 1 < small.shown; i++) {
        const lv_point_t from = at(i), to = at(i + 1);
        lv_draw_line(ctx, &line, &from, &to);
    }
    for (int i = 0; i < small.shown; i++) {
        const int more = small.fresh[i] && small.blink ? 6 : 0;  // a note that has changed twinkles
        small.mine[i] ? small_star(ctx, at(i).x, at(i).y, 15) : planet(ctx, at(i).x, at(i).y, 14 + more, 2);
    }
}

void chime_on_clock(lv_obj_t *page) {
    small.box = box(page, SMALL_X, SMALL_Y, SMALL_W, SMALL_H);
    lv_obj_add_flag(small.box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(small.box, draw_small, LV_EVENT_DRAW_MAIN, nullptr);
    // The way to change or silence it, just when someone wants to.
    lv_obj_add_event_cb(small.box, [](lv_event_t *) { more_show("chime"); }, LV_EVENT_CLICKED, nullptr);
    show(small.box, false);
}

static void show_small(Brain &b, const ChimeHalves &c) {
    small.on = true;
    small.since = lv_tick_get();
    small.shown = 0;
    small.tune = c.tune(b);
    for (int i = 0; i < NOTES; i++) {
        small.mine[i] = c.whose(b, i) == ChimeHalves::Whose::Mine;
        small.fresh[i] = c.fresh(b, i);
    }
    show(small.box, true);
}

static void update_small() {
    if (!small.on) return;
    const int ms = (int)lv_tick_elaps(small.since);
    if (ms >= STAY_MS) {
        small.on = false;
        show(small.box, false);
        return;
    }
    int n = 0;
    while (n < NOTES && ms >= Bells::AT_MS[n]) n++;
    const bool blink = ms / 400 % 2, any = small.fresh[0] || small.fresh[1] || small.fresh[2] || small.fresh[3];
    if (n == small.shown && (!any || blink == small.blink)) return;
    small.shown = n;
    small.blink = blink;
    lv_obj_invalidate(small.box);
}

static bool finger_down() {
    for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i))
        if (i->driver->disp == lv_obj_get_disp(small.box) && i->proc.state == LV_INDEV_STATE_PRESSED) return true;
    return false;
}

// ---- The page ----

static constexpr int COL = 76, ROW = 24, SKY_X = MARGIN, SKY_Y = 46, SKY_W = COL * NOTES, SKY_H = ROW * HEIGHTS;
static constexpr int BUTTONS_Y = 268, BUTTON_H = 44, TILE_W = 60, TILE_H = 50, HOURS = ChimeHalves::LAST_HOUR - ChimeHalves::FIRST_HOUR + 1;
static constexpr int THEN_PLAY_MS = 600;  // after a star is let go, hear it with the others

static struct {
    lv_obj_t *title, *stars, *sky, *names[2], *next, *on, *hours, *tiles[HOURS], *loud[3];
    int state, tiles_shown, loud_shown;
    // What the sky was last drawn with
    Tune4 tune;
    int whose, lit;
    bool blink, twinkle[NOTES], any_twinkle;
    int held;                    // the column under the finger, or -1
    bool down, ask_hours, ask_stars;
    uint32_t let_go, hint_until;
    bool will_play;
    const char *hint;
} page;
static bool page_open = false;
static Kirby kirby;
static Brain *brain;

static int column_x(int i) { return i * COL + COL / 2; }
static int height_y(int h) { return (HEIGHTS - 1 - h) * ROW + ROW / 2; }

static void draw_sky(lv_event_t *e) {
    ChimeHalves *c = find(*brain);
    if (!c) return;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(page.sky, &a);
    auto mine = [&](int i) { return page.whose >> i & 1; };

    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = COLOR_CREAM;
    for (int i = 0; i < NOTES; i++) {
        dot.bg_opa = mine(i) ? LV_OPA_70 : LV_OPA_20;  // the bright ones are where a star can go
        for (int h = 0; h < HEIGHTS; h++) square(ctx, a.x1 + column_x(i), a.y1 + height_y(h), 4, 4, dot);
    }
    for (int i = 0; i + 1 < NOTES; i++) {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        const bool within = mine(i) == mine(i + 1);
        d.color = !within ? COLOR_CREAM : mine(i) ? COLOR_GOLD : COLOR_PINK;
        d.width = within ? 4 : 2;
        d.opa = within ? LV_OPA_COVER : LV_OPA_50;
        const lv_point_t from = {(lv_coord_t)(a.x1 + column_x(i)), (lv_coord_t)(a.y1 + height_y(page.tune[i]))};
        const lv_point_t to = {(lv_coord_t)(a.x1 + column_x(i + 1)), (lv_coord_t)(a.y1 + height_y(page.tune[i + 1]))};
        lv_draw_line(ctx, &d, &from, &to);
    }
    for (int i = 0; i < NOTES; i++) {
        const int x = a.x1 + column_x(i), y = a.y1 + height_y(page.tune[i]);
        if (page.lit == i || page.held == i) {
            lv_draw_rect_dsc_t d;
            lv_draw_rect_dsc_init(&d);
            d.bg_opa = LV_OPA_TRANSP;
            d.border_color = COLOR_CREAM;
            d.border_width = 2;
            square(ctx, x, y, 44, 44, d);
        }
        if (mine(i)) {
            lv_draw_img_dsc_t d;
            lv_draw_img_dsc_init(&d);
            const int w = star_sprite.header.w, h = star_sprite.header.h;
            const lv_area_t r = {(lv_coord_t)(x - w / 2), (lv_coord_t)(y - h / 2), (lv_coord_t)(x - w / 2 + w - 1), (lv_coord_t)(y - h / 2 + h - 1)};
            lv_draw_img(ctx, &d, &r, &star_sprite);
        } else {
            planet(ctx, x, y, page.twinkle[i] && page.blink ? 34 : 28, 3);
        }
    }
}

// Redraws only the rows between the two heights, and the lines on either side.
static void redraw(int note, int was, int is) {
    lv_area_t a, r;
    lv_obj_get_coords(page.sky, &a);
    int low = LV_MIN(was, is), high = LV_MAX(was, is);
    if (was != is)
        for (int i : {note - 1, note + 1})
            if (i >= 0 && i < NOTES) { low = LV_MIN(low, page.tune[i]); high = LV_MAX(high, page.tune[i]); }
    r.x1 = (lv_coord_t)LV_MAX(a.x1, a.x1 + (note - 1) * COL);
    r.x2 = (lv_coord_t)LV_MIN(a.x2, a.x1 + (note + 2) * COL);
    r.y1 = (lv_coord_t)LV_MAX(a.y1, a.y1 + height_y(high) - 24);
    r.y2 = (lv_coord_t)LV_MIN(a.y2, a.y1 + height_y(low) + 24);
    lv_obj_invalidate_area(page.sky, &r);
}

static void hint(const char *text) {
    page.hint = text;
    page.hint_until = lv_tick_get() + 2500;
}



static void touched(Brain &b, bool down, int x, int y) {
    ChimeHalves *c = find(b);
    if (!c) return;
    const bool first = down && !page.down;
    page.down = down;
    if (!down) {
        if (page.held < 0) return;
        redraw(page.held, page.tune[page.held], page.tune[page.held]);
        page.held = -1;
        page.let_go = lv_tick_get();
        page.will_play = true;
        return;
    }
    if (page.hours) return;
    const Tune4 tune = c->tune(b);
    if (first) {
        page.will_play = false;
        if (x < SKY_X || x >= SKY_X + SKY_W || y < SKY_Y || y >= SKY_Y + SKY_H) return;
        const int i = (x - SKY_X) / COL;
        if (c->whose(b, i) != ChimeHalves::Whose::Mine) {
            hint(c->whose(b, i) == ChimeHalves::Whose::Kirby ? "KIRBY PICKED THOSE" : "THOSE ARE THEIRS");
            play_one(*c, tune[i]);
            return;
        }
        page.held = i;
        redraw(i, tune[i], tune[i]);
    }
    if (page.held < 0) return;
    const int height = LV_CLAMP(0, HEIGHTS - 1 - (LV_MAX(y, SKY_Y) - SKY_Y) / ROW, HEIGHTS - 1);
    if (height == tune[page.held] && !first) return;
    c->move(b.platform(), b, page.held, height);
    play_one(*c, height);
}

static void create_stars(Brain &b, lv_obj_t *parent) {
    page.stars = box(parent, 0, 0, SCREEN_W, SCREEN_H);
    page.sky = box(page.stars, SKY_X, SKY_Y, SKY_W, SKY_H);
    lv_obj_set_style_bg_color(page.sky, COLOR_INK, 0);
    lv_obj_set_style_bg_opa(page.sky, LV_OPA_50, 0);
    lv_obj_add_event_cb(page.sky, draw_sky, LV_EVENT_DRAW_MAIN, nullptr);
    for (int half = 0; half < 2; half++) {
        page.names[half] = label(page.stars, "", COLOR_CREAM);
        lv_obj_align(page.names[half], LV_ALIGN_TOP_MID, SKY_X + COL + half * 2 * COL - SCREEN_W / 2, SKY_Y + SKY_H + 6);
    }
    kirby.create(page.stars, 338, 46, true, [&b] { b.pet(); });
    page.next = label(page.stars, "", COLOR_CREAM);
    lv_obj_set_style_text_align(page.next, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(page.next, 6, 0);
    lv_obj_align(page.next, LV_ALIGN_TOP_MID, 402 - SCREEN_W / 2, 190);
    button(page.stars, "Hear it", MARGIN, BUTTONS_Y, 144, BUTTON_H, Fill::Pink, [&b] { if (ChimeHalves *c = find(b)) play(b, *c); }, false);
    button(page.stars, "Hours", 162, BUTTONS_Y, 116, BUTTON_H, Fill::Bronze, [] { page.ask_hours = true; }, false);
    page.on = button(page.stars, "", 284, BUTTONS_Y, 184, BUTTON_H, Fill::Pink, [&b] {
        using On = ChimeHalves::On;
        ChimeHalves *c = find(b);
        if (!c) return;
        c->set_on(b.platform(), c->on() == On::Yes ? On::NotToday : c->on() == On::NotToday ? On::No : On::Yes);
        if (c->on() != On::Yes) sound_bells_stop();
    }, false);
}

// Pink with bright letters, or brown with dim ones.
static void light(lv_obj_t *b, bool on) {
    lv_obj_t *l = lv_obj_get_child(b, 0);
    button_set(b, lv_label_get_text(l), on ? Fill::Pink : Fill::Bronze);
    lv_obj_set_style_text_opa(l, on ? LV_OPA_COVER : LV_OPA_70, 0);
}

static void show_hours(Brain &b, bool yes) {
    show(page.stars, !yes);
    if (!yes) {
        if (page.hours) lv_obj_del(page.hours);
        page.hours = nullptr;
        return;
    }
    page.hours = box(lv_obj_get_parent(page.stars), 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_move_to_index(page.hours, lv_obj_get_index(page.stars));  // below the Back button
    page.tiles_shown = page.loud_shown = -1;
    for (int i = 0; i < HOURS; i++) {
        const int h = ChimeHalves::FIRST_HOUR + i;
        const std::string text = std::to_string(h % 12 ? h % 12 : 12) + (h < 12 ? "\nAM" : "\nPM");
        page.tiles[i] = button(page.hours, text.c_str(), MARGIN + i % 7 * (TILE_W + 6), 48 + i / 7 * (TILE_H + 6), TILE_W, TILE_H, Fill::Bronze, [&b, i] {
            if (ChimeHalves *c = find(b)) c->set_hours(b.platform(), c->hours() ^ 1u << i);
        }, false);
        lv_obj_t *l = lv_obj_get_child(page.tiles[i], 0);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(l, 4, 0);
    }
    const auto choose = [&b](uint32_t hours) { if (ChimeHalves *c = find(b)) c->set_hours(b.platform(), hours); };
    button(page.hours, "Every hour", MARGIN, 162, 225, BUTTON_H, Fill::Bronze, [choose] { choose(ChimeHalves::ALL_HOURS); }, false);
    button(page.hours, "Noon and 6", MARGIN + 231, 162, 225, BUTTON_H, Fill::Bronze, [choose] { choose(ChimeHalves::NOON_AND_SIX); }, false);
    static const char *const names[3] = {"Soft", "Medium", "Loud"};
    for (int i = 0; i < 3; i++)
        page.loud[i] = button(page.hours, names[i], MARGIN + i * 154, 212, 148, BUTTON_H, Fill::Bronze, [&b, i] {
            ChimeHalves *c = find(b);
            if (!c) return;
            c->set_loudness(b.platform(), i);
            play(b, *c);
        }, false);
    button(page.hours, "Done", MARGIN, BUTTONS_Y, 456, BUTTON_H, Fill::Pink, [] { page.ask_stars = true; }, false);
}

static void create(Brain &b, lv_obj_t *parent) {
    brain = &b;
    page = {};
    page.held = page.lit = page.state = -1;
    page.hint = "";
    page.title = label(parent, "", COLOR_CREAM);
    corner(page.title, false, 0);
    create_stars(b, parent);
    page_open = true;
}

static void update_sky(Brain &b, ChimeHalves &c) {
    const Tune4 tune = c.tune(b);
    int whose = 0;
    for (int i = 0; i < NOTES; i++) whose |= (c.whose(b, i) == ChimeHalves::Whose::Mine) << i;
    if (whose != page.whose) {
        page.whose = whose;
        page.tune = tune;
        lv_obj_invalidate(page.sky);
    }
    for (int i = 0; i < NOTES; i++) {
        if (tune[i] == page.tune[i]) continue;
        const int was = page.tune[i];
        page.tune[i] = tune[i];
        redraw(i, was, tune[i]);
    }
    int lit = -1;
    if (playing) {
        const int ms = (int)lv_tick_elaps(play_at);
        for (int i = 0; i < NOTES; i++) if (ms >= Bells::AT_MS[i] && ms < Bells::AT_MS[i] + 330) lit = i;
    }
    if (lit != page.lit) {
        const int was = page.lit;
        page.lit = lit;
        for (int i : {was, lit}) if (i >= 0) redraw(i, tune[i], tune[i]);
    }
    const bool blink = lv_tick_get() / 400 % 2;
    if (blink != page.blink) {
        page.blink = blink;
        for (int i = 0; i < NOTES; i++) if (page.twinkle[i]) redraw(i, tune[i], tune[i]);
    }
}

static void update(Brain &b) {
    ChimeHalves *c = find(b);
    if (!c) return;
    if (page.ask_hours) { page.ask_hours = false; show_hours(b, true); }
    if (page.ask_stars) { page.ask_stars = false; show_hours(b, false); }

    // They moved a star, before this page was opened or just now.
    bool moved = false;
    for (int i = 0; i < NOTES; i++) if (c->fresh(b, i)) page.twinkle[i] = page.any_twinkle = moved = true;
    if (moved && page.held < 0) {
        c->heard(b.platform());
        if (!b.quiet()) { page.will_play = true; page.let_go = lv_tick_get(); }
    }
    if (page.will_play && !page.down && lv_tick_elaps(page.let_go) >= THEN_PLAY_MS) {
        page.will_play = false;
        play(b, *c);
        kirby.hop();
    }

    const bool hinting = page.hint_until && (int32_t)(lv_tick_get() - page.hint_until) < 0;
    set_text(page.title, page.hours ? "WHEN IT CHIMES" : hinting ? page.hint : !c->saved() ? "COULD NOT SAVE IT" : page.any_twinkle ? "THEY MOVED A STAR" : c->chosen() ? "CHIME" : "MOVE YOUR STARS");

    if (page.hours) {
        const int hours = (int)c->hours();
        for (int i = 0; i < HOURS; i++)
            if (page.tiles_shown < 0 || (hours ^ page.tiles_shown) >> i & 1)
                light(page.tiles[i], hours >> i & 1);
        page.tiles_shown = hours;
        if (page.loud_shown != c->loudness()) {
            page.loud_shown = c->loudness();
            for (int i = 0; i < 3; i++) light(page.loud[i], i == page.loud_shown);
        }
        return;
    }
    update_sky(b, *c);
    const int ours = c->first_of_mine(b) / HALF;
    const bool kirbys = c->whose(b, (1 - ours) * HALF) == ChimeHalves::Whose::Kirby;
    set_text(page.names[ours], c->waiting(b) ? "SENDING" : "YOURS");
    set_text(page.names[1 - ours], kirbys ? "KIRBY'S" : "THEIRS");
    set_text(page.next, c->next(b));
    const int state = (int)c->on();
    if (state != page.state) {
        page.state = state;
        static const char *const names[] = {"Chime on", "Off today", "Off"};
        button_set(page.on, names[state], state ? Fill::Bronze : Fill::Pink);
    }
    kirby.feel(b.mood.now());
}

static void close(Brain &) {
    kirby.destroy();
    page_open = false;
    page.hours = nullptr;
    sound_bells_stop();
}

const FeatureScreen chime_screen = {"chime", "Chime", create, update, close, touched};

// ---- Every loop, whatever is on the screen ----

void chime_update(Brain &b) {
    ChimeHalves *c = find(b);
    if (!c) return;
    c->hold(voice_screen_open() || sound_voice_at() >= 0 || (page_open && page.down));
    static unsigned rung = 0;
    static bool on_the_hour = false;  // ringing by itself, not because someone asked
    if (rung != c->rung()) {
        rung = c->rung();
        on_the_hour = true;
        play(b, *c);
        show_small(b, *c);
        c->heard(b.platform());
    }
    if (playing && lv_tick_elaps(play_at) >= (uint32_t)WHOLE_MS) playing = false;
    if (!playing) on_the_hour = false;
    if (on_the_hour && finger_down()) {  // any touch hushes it
        sound_bells_stop();
        playing = on_the_hour = false;
    }
    update_small();
}
