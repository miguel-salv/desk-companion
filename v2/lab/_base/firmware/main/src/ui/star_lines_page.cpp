#include "star_lines_page.h"
#include "../audio/sound.h"
#include "kirby.h"
#include "pages.h"

static constexpr int CELL = 52, SKY_X = MARGIN, SKY_Y = 46;
static constexpr int SIDE_X = SKY_X + StarLines::COLS * CELL + 14;

static Brain *brain;
static Kirby kirby;
static lv_obj_t *status, *sky, *twice, *us, *them, *tally, *again, *other;
static bool versus = false;  // against the other clock
static bool waiting = false;

static Match &match() { return brain->pal.match; }
static int me() { return versus ? match().me() : brain->solo.me(); }

// What to draw: an empty sky if the next tap starts a new game.
static const StarLines &board() {
    static StarLines empty;
    if (!versus) return brain->solo.board;
    if (!match().fresh()) return match().board;
    if (empty.golden() != match().next_golden()) empty.start(match().next_golden());
    return empty;
}
static bool can_play() { return versus ? match().fresh() || (!match().board.over() && match().my_turn()) : brain->solo.my_turn(); }

static void centre_of(const lv_area_t &a, int spot, lv_point_t &out) {
    out.x = (lv_coord_t)(a.x1 + spot % StarLines::COLS * CELL + CELL / 2);
    out.y = (lv_coord_t)(a.y1 + spot / StarLines::COLS * CELL + CELL / 2);
}

static void square(lv_draw_ctx_t *ctx, lv_point_t c, int size, lv_draw_rect_dsc_t &d) {
    const lv_area_t r = {(lv_coord_t)(c.x - size / 2), (lv_coord_t)(c.y - size / 2),
                         (lv_coord_t)(c.x - size / 2 + size - 1), (lv_coord_t)(c.y - size / 2 + size - 1)};
    lv_draw_rect(ctx, &d, &r);
}

static void outline(lv_draw_ctx_t *ctx, lv_point_t c, lv_color_t color) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_TRANSP;
    d.border_color = color;
    d.border_width = 2;
    square(ctx, c, CELL - 6, d);
}

static void draw_sky(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(sky, &a);
    const StarLines &g = board();
    const int mine = me();
    lv_point_t c;

    centre_of(a, g.golden(), c);
    outline(ctx, c, COLOR_GOLD);
    if (g.last() >= 0) {
        centre_of(a, g.last(), c);
        outline(ctx, c, COLOR_CREAM);
    }

    StarLines::Line lines[64];
    for (int i = 0, n = g.lines(lines, 64); i < n; i++) {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = lines[i].player == mine ? COLOR_GOLD : COLOR_PINK;
        d.width = 4;
        lv_point_t from, to;
        centre_of(a, lines[i].from, from);
        centre_of(a, lines[i].to, to);
        lv_draw_line(ctx, &d, &from, &to);
    }

    for (int spot = 0; spot < StarLines::SPOTS; spot++) {
        centre_of(a, spot, c);
        const int who = g.owner(spot);
        if (who == mine) {
            lv_draw_img_dsc_t d;
            lv_draw_img_dsc_init(&d);
            const int w = star_sprite.header.w, h = star_sprite.header.h;
            const lv_area_t r = {(lv_coord_t)(c.x - w / 2), (lv_coord_t)(c.y - h / 2), (lv_coord_t)(c.x - w / 2 + w - 1), (lv_coord_t)(c.y - h / 2 + h - 1)};
            lv_draw_img(ctx, &d, &r, &star_sprite);
            continue;
        }
        if (who < 0 && spot == g.golden()) continue;  // says X2 instead
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.radius = LV_RADIUS_CIRCLE;
        if (who < 0) {
            d.bg_color = COLOR_CREAM;
            d.bg_opa = can_play() ? LV_OPA_70 : LV_OPA_30;
            square(ctx, c, 6, d);
        } else {  // a planet, so the two differ in shape as well as colour
            d.bg_color = COLOR_PINK;
            d.border_color = COLOR_CREAM;
            d.border_width = 3;
            square(ctx, c, 28, d);
        }
    }
}

static void tapped_sky(lv_event_t *) {
    lv_point_t p;
    lv_indev_get_point(lv_indev_get_act(), &p);
    lv_area_t a;
    lv_obj_get_coords(sky, &a);
    const int col = (p.x - a.x1) / CELL, row = (p.y - a.y1) / CELL;
    if (col < 0 || row < 0 || col >= StarLines::COLS || row >= StarLines::ROWS) return;
    const int spot = row * StarLines::COLS + col;
    versus ? brain->play_match(spot) : brain->play_solo(spot);
}

static void tapped_again() {
    if (!versus) brain->new_solo();
    else if (match().board.over()) match().clear();
    else brain->nudge();
}

void star_lines_create(Brain &b, lv_obj_t *page) {
    brain = &b;
    status = label(page, "", COLOR_CREAM);
    corner(status, false, 0);
    corner(label(page, "v STAR CATCHER", COLOR_PINK), true, 0);

    sky = box(page, SKY_X, SKY_Y, StarLines::COLS * CELL, StarLines::ROWS * CELL);
    lv_obj_set_style_bg_color(sky, COLOR_INK, 0);
    lv_obj_set_style_bg_opa(sky, LV_OPA_50, 0);
    lv_obj_add_flag(sky, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sky, draw_sky, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(sky, tapped_sky, LV_EVENT_CLICKED, nullptr);
    twice = label(sky, "X2", COLOR_GOLD);

    us = label(page, "", COLOR_GOLD);
    them = label(page, "", COLOR_PINK);
    lv_obj_set_pos(us, SIDE_X, 50);
    lv_obj_set_pos(them, SIDE_X, 74);
    kirby.create(page, SIDE_X, 116, true, [&b] { b.pet(); });
    tally = label(page, "", COLOR_CREAM);
    lv_obj_set_style_text_line_space(tally, 6, 0);
    lv_obj_set_pos(tally, SIDE_X, 270);

    again = button(page, "New game", SKY_X, 266, 152, 44, Fill::Pink, tapped_again, false);
    other = button(page, "Vs them", SKY_X + 160, 266, 152, 44, Fill::Bronze, [] { versus = !versus; }, false);
}

void star_lines_update(Brain &b) {
    const bool paired = b.pal.link.pairing().ready(), open = ui_showing(GAME_ROOM, true);
    Match &m = match();
    static unsigned seen_match = 0;
    static bool drawn = false, was_open = false;
    // Their move, or a game left unfinished before a power cut: have it ready.
    if (!drawn ? m.started() && !m.board.over() : !open && seen_match != m.version()) versus = true;
    if (!paired) versus = false;
    seen_match = m.version();
    b.pal.watching_match = open && versus;
    const bool just_opened = open && !was_open;
    was_open = open;
    if (drawn && !open) return;
    drawn = true;

    const StarLines &g = board();
    const bool over = g.over(), can = can_play();
    const int ours = g.score(me()), theirs = g.score(1 - me());

    // One sound for each move, whoever made it.
    static unsigned seen = 0;
    static int points = 0, seen_mode = -1;
    const unsigned version = versus ? m.version() * 2 + m.fresh() : b.solo.version();
    if (seen_mode != versus || seen != version || waiting != !can) {
        if (open && !just_opened && seen_mode == versus && seen != version && !g.moves().empty())
            sound_play(over ? (ours > theirs ? Sfx::HighScore : Sfx::GameOver) : ours + theirs > points ? Sfx::Line : Sfx::Place);
        seen_mode = versus;
        seen = version;
        waiting = !can;
        points = ours + theirs;
        show(twice, g.owner(g.golden()) < 0);
        lv_obj_set_pos(twice, g.golden() % StarLines::COLS * CELL + (CELL - 32) / 2, g.golden() / StarLines::COLS * CELL + (CELL - 16) / 2);
        lv_obj_invalidate(sky);
    }

    const std::string rival = versus ? "THEM" : "KIRBY";
    set_text(us, "YOU " + std::to_string(ours));
    set_text(them, rival + " " + std::to_string(theirs));
    set_text(status, over ? (ours > theirs ? "YOU WON" : ours < theirs ? (versus ? "THEY WON" : "KIRBY WON") : "A TIE")
                     : versus && m.fresh() ? "TAP TO START" : can ? "YOUR TURN" : versus ? "THEIR TURN" : "KIRBY'S TURN");
    set_text(tally, "WON " + std::to_string(versus ? m.won : b.solo.won) + "\nLOST " + std::to_string(versus ? m.lost : b.solo.lost));

    static int button_was = -1, other_was = -1;
    const int want = over ? 1 : versus ? (can ? 0 : m.can_nudge(b.now()) ? 2 : 3) : g.moves().size() > 1 ? 4 : 0;
    if (button_was != want) {
        button_was = want;
        show(again, want != 0);
        button_set(again, want == 1 ? "New game" : want == 4 ? "Restart" : want == 2 ? "Nudge" : "Waiting", want == 3 ? Fill::Bronze : Fill::Pink);
    }
    if (other_was != versus + paired * 2) {
        other_was = versus + paired * 2;
        show(other, paired);
        button_set(other, versus ? "Vs Kirby" : "Vs them", Fill::Bronze);
    }
    kirby.feel(!over ? b.mood.now() : (versus ? ours > theirs : theirs > ours) ? Feeling::Happy : ours == theirs ? Feeling::Calm : Feeling::Lonely);
}
