// The last few throws, drawn across the two skies.
#include <cmath>
#include "../audio/sound.h"
#include "more.h"
#include "slow_catch_view.h"

static constexpr int SKY_W_PX = 216, SKY_H_PX = 130, TOP = 62, LEFT = 16, RIGHT = 248;
static constexpr float SCALE = SKY_W_PX / 480.0f;

struct Dot { int16_t x, y; };
struct Way { std::vector<Dot> dots; int colour; };
static std::vector<Way> ways;  // oldest first
static lv_obj_t *skies, *where, *how, *runner;
static int seen_n = -2, seen_state = -1, tint = -1;
static uint32_t runner_at = 0;

static Dot on_sheet(const Flight &f, bool mine) {
    return {(int16_t)((mine ? LEFT : RIGHT) + f.x * SCALE), (int16_t)(TOP + f.y * SCALE)};
}
static bool on_sky(const Flight &f) { return f.x > 8 && f.x < 472 && f.y > 8; }

// Which side a throw came from: the other clock made the last one if the comet is here.
static bool from_here(const SlowCatch &f, const Throw &t) { return (((f.count() - t.n) % 2) != 0) == f.here(); }

static void work_out(const SlowCatch &f) {
    ways.clear();
    for (const Throw &t : f.throws()) {
        if (f.arriving() && t.n == f.count()) break;  // don't give it away
        Way w;
        w.colour = t.colour;
        const bool mine = from_here(f, t);
        for (int half = 0; half < 2; half++) {
            Flight go = half ? Flight::arriving(t) : Flight::thrown(t);
            const bool side = half ? !mine : mine;
            for (int i = 0; i < 600 && !go.over() && !(half == 0 && go.gone()); i++) {
                if (i % 5 == 0 && on_sky(go)) w.dots.push_back(on_sheet(go, side));
                go.step();
            }
        }
        ways.push_back(std::move(w));
    }
}

static void square(lv_draw_ctx_t *ctx, const lv_area_t &o, int x, int y, int size, lv_color_t c, lv_opa_t opa) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.bg_opa = opa;
    const lv_area_t a = {(lv_coord_t)(o.x1 + x - size / 2), (lv_coord_t)(o.y1 + y - size / 2),
                         (lv_coord_t)(o.x1 + x - size / 2 + size - 1), (lv_coord_t)(o.y1 + y - size / 2 + size - 1)};
    lv_draw_rect(ctx, &d, &a);
}

static void draw(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    const lv_area_t &o = lv_event_get_target(e)->coords;
    for (int x0 : {LEFT, RIGHT}) {
        static const uint8_t dust[][2] = {{20, 18}, {66, 40}, {104, 14}, {150, 30}, {190, 54}, {36, 74}, {128, 66}, {84, 92}};
        for (auto &s : dust) square(ctx, o, x0 + (x0 == LEFT ? s[0] : SKY_W_PX - s[0]), TOP + s[1], 2, COLOR_CREAM, LV_OPA_40);
        static const uint8_t cloud[][3] = {{88, 114, 10}, {97, 111, 14}, {108, 109, 18}, {119, 111, 14}, {128, 114, 10}};
        for (auto &c : cloud) square(ctx, o, x0 + c[0], TOP + c[1], c[2], lv_color_make(126, 92, 160), LV_OPA_COVER);
    }
    const int n = (int)ways.size();
    for (int i = 0; i < n; i++) {
        const int age = n - 1 - i;  // 0 is the last throw
        const Way &w = ways[i];
        for (size_t j = 0; j < w.dots.size(); j++)
            square(ctx, o, w.dots[j].x, w.dots[j].y, age == 0 ? 4 : 2, comet_colour(w.colour), (lv_opa_t)(age == 0 ? 220 : LV_MAX(100, 210 - age * 20)));
    }
}

static std::string whereabouts(Brain &b, const SlowCatch &f) {
    if (!f.linked()) return "KIRBY IS READY TO CATCH IT";
    if (!f.known()) return "ASKING WHERE THE COMET IS";
    if (f.arriving()) return b.quiet() ? "TAP IT TO LET IT IN" : "IT IS JUST OUTSIDE";
    if (f.here()) return "THE COMET IS YOURS";
    return f.on_its_way(b) ? "THE COMET IS ON ITS WAY" : "THE COMET IS WITH THEM";
}

static void frame(lv_obj_t *page, int x, const char *name) {
    lv_obj_t *o = box(page, x - 2, TOP - 2, SKY_W_PX + 4, SKY_H_PX + 4);
    lv_obj_set_style_bg_color(o, COLOR_INK, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_50, 0);
    lv_obj_set_style_border_width(o, 2, 0);
    lv_obj_set_style_border_color(o, COLOR_GOLD, 0);
    lv_obj_align(label(page, name, COLOR_CREAM), LV_ALIGN_TOP_MID, x + SKY_W_PX / 2 - SCREEN_W / 2, TOP + SKY_H_PX + 8);
}

static void create(Brain &b, lv_obj_t *page) {
    corner_title(page, "SLOW CATCH");
    frame(page, LEFT, "HERE");
    frame(page, RIGHT, b.pal.link.pairing().ready() ? "THERE" : "NOT PAIRED YET");
    skies = box(page, 0, 0, SCREEN_W, TOP + SKY_H_PX);
    lv_obj_add_event_cb(skies, draw, LV_EVENT_DRAW_MAIN, nullptr);
    runner = box(page, 0, 0, 10, 10);
    lv_obj_set_style_bg_opa(runner, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(runner, COLOR_CREAM, 0);
    lv_obj_set_style_border_width(runner, 2, 0);
    where = label(page, "", COLOR_GOLD);
    how = label(page, "", COLOR_CREAM);
    lv_obj_align(where, LV_ALIGN_TOP_MID, 0, 238);
    lv_obj_align(how, LV_ALIGN_TOP_MID, 0, 270);
    lv_obj_set_style_text_align(how, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(how, 4, 0);
    seen_n = -2;
    seen_state = tint = -1;
    runner_at = lv_tick_get();
}

static void update(Brain &b) {
    const SlowCatch &f = slow_catch(b);
    const int state = f.known() * 4 + f.here() * 2 + f.arriving();
    if (seen_n != f.count() || seen_state != state) {
        seen_n = f.count();
        seen_state = state;
        work_out(f);
        runner_at = lv_tick_get();
        lv_obj_invalidate(skies);
        set_text(how, f.here() && f.known() ? "HOLD IT, THEN FLICK IT AWAY.\nHOLD ON FOR ANOTHER COLOR"
                                            : "TAP ITS EMPTY PLACE TO PLAY\nWITH A SPARE STAR MEANWHILE");
    }
    set_text(where, whereabouts(b, f));
    // The comet, going the way of the last throw again and again, or resting where it is.
    const std::vector<Dot> *way = ways.empty() || f.arriving() ? nullptr : &ways.back().dots;
    const bool moving = way && !way->empty();
    show(runner, moving || (!f.arriving() && f.known()));
    if (moving) {
        const size_t i = LV_MIN(lv_tick_elaps(runner_at) / 50, way->size() - 1);
        lv_obj_set_pos(runner, (*way)[i].x - 5, (*way)[i].y - 5);
        if (lv_tick_elaps(runner_at) > way->size() * 50 + 2500) runner_at = lv_tick_get();
    } else {
        lv_obj_set_pos(runner, LEFT + (int)(Flight::HOOK_X * SCALE) + (f.here() ? 0 : RIGHT - LEFT) - 5, TOP + (int)(Flight::HOOK_Y * SCALE) - 5);
    }
    const int want = ways.empty() ? 0 : ways.back().colour;
    if (tint == want) return;
    tint = want;
    lv_obj_set_style_border_color(runner, comet_colour(tint), 0);
}

static void close(Brain &) { ways.clear(); ways.shrink_to_fit(); }

extern const FeatureScreen slow_catch_screen = {"catch", "Slow Catch", create, update, close};
