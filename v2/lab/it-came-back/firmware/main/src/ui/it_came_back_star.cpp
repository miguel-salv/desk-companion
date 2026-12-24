// The paper star on the clock page, and the Keep button when reading.
#include <cmath>
#include <cstdlib>
#include "../core/it_came_back.h"
#include "it_came_back.h"
#include "pages.h"

static ItCameBack *back(Brain &b) { return b.features.off() ? nullptr : (ItCameBack *)b.features.find("back"); }

// ---- A star folded from a strip of paper ----

static constexpr int DOT = 3, ART_W = 17, ART_H = 16;
static const char *const ART[ART_H] = {
    "........o........",
    ".......oco.......",
    ".......oco.......",
    "......occgo......",
    "......occgo......",
    "oooooooccgooooooo",
    "occcccpccgpcccggo",
    ".oocccpppppccgoo.",
    "...occpppppcgo...",
    "....occpppcgo....",
    "....occcpccgo....",
    "...occccccccgo...",
    "...occggoggcgo...",
    "..occgoo.oogcgo..",
    "..ogoo.....oogo..",
    "..oo.........oo..",
};
static constexpr int STAR_W = ART_W * DOT, STAR_H = ART_H * DOT, PAD = 12;
static constexpr int REST_X = 390, REST_Y = 176, FROM_Y = 96;
static constexpr uint32_t FALL_MS = 2600;

static struct {
    lv_obj_t *box = nullptr;
    lv_img_dsc_t art = {};
    uint64_t landed = 0;  // which one has already floated down
    uint32_t since = 0, moved = 0;
    bool falling = false;
} star;

static bool draw_art() {
    constexpr int EACH = LV_IMG_PX_SIZE_ALPHA_BYTE;
    uint8_t *px = (uint8_t *)malloc(STAR_W * STAR_H * EACH);
    if (!px) return false;
    for (int y = 0; y < STAR_H; y++)
        for (int x = 0; x < STAR_W; x++) {
            const char c = ART[y / DOT][x / DOT];
            const lv_color_t colour = c == 'c' ? COLOR_CREAM : c == 'g' ? COLOR_GOLD : c == 'p' ? COLOR_PINK : lv_color_make(111, 62, 87);
            uint8_t *at = px + (y * STAR_W + x) * EACH;
            memcpy(at, &colour, sizeof colour);
            at[EACH - 1] = c == '.' ? LV_OPA_TRANSP : LV_OPA_COVER;
        }
    star.art.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
    star.art.header.w = STAR_W;
    star.art.header.h = STAR_H;
    star.art.data_size = STAR_W * STAR_H * EACH;
    star.art.data = px;
    return true;
}

void back_star_create(Brain &b, lv_obj_t *page) {
    if (!star.art.data && !draw_art()) return;
    star.box = box(page, REST_X - PAD, REST_Y - PAD, STAR_W + 2 * PAD, STAR_H + 2 * PAD);  // easy to hit
    lv_obj_add_flag(star.box, LV_OBJ_FLAG_CLICKABLE);
    picture(star.box, &star.art, PAD, PAD);
    lv_obj_add_event_cb(star.box, [](lv_event_t *e) { back_open_star(*(Brain *)lv_event_get_user_data(e)); }, LV_EVENT_CLICKED, &b);
    show(star.box, false);
}

void back_star_update(Brain &b) {
    if (!star.box) return;
    ItCameBack *f = back(b);
    const ItCameBack::Item *i = f ? f->star(b) : nullptr;
    if (!i) {
        show(star.box, false);
        star.falling = false;
        star.landed = 0;
        return;
    }
    if (star.landed != i->id) {
        // It waits for someone to be there, and then floats down.
        if (!ui_showing(0, false) || b.pal.reading()) return;
        star.landed = i->id;
        star.falling = true;
        star.since = lv_tick_get();
        lv_anim_del(star.box, nullptr);
        lv_obj_set_pos(star.box, REST_X - PAD, FROM_Y - PAD);
        show(star.box, true);
    }
    show(star.box, true);
    if (!star.falling || lv_tick_elaps(star.moved) < 50) return;
    star.moved = lv_tick_get();
    const uint32_t ms = lv_tick_elaps(star.since);
    const float t = LV_MIN(ms, FALL_MS) / (float)FALL_MS;
    const float sway = sinf(t * 9.4f) * 22 * (1 - t);
    lv_obj_set_pos(star.box, REST_X - PAD + (int)sway, FROM_Y - PAD + (int)((REST_Y - FROM_Y) * t));
    if (t < 1) return;
    star.falling = false;
    bob(star.box, REST_Y - PAD);
    clock_page_hello();
}

// ---- Keep ----

static struct {
    lv_obj_t *button = nullptr, *strip = nullptr, *words = nullptr;
    uint32_t message = 0, said_at = 0;
    uint64_t id = 0;
    bool full = false;
} keeper;

static void say(const char *text) {
    set_text(keeper.words, text);
    show(keeper.strip, true);
    keeper.said_at = lv_tick_get();
}

static void keep_tapped(Brain &b) {
    ItCameBack *f = back(b);
    if (!f || !keeper.id) return;
    if (keeper.full) return back_open_for_room(b);
    if (f->has(keeper.id)) {
        f->take_out(b.platform(), b);
        return say("TAKEN OUT OF THE BOX AGAIN");
    }
    switch (f->keep(b.platform(), b)) {
        case ItCameBack::Result::Kept:     return say("KEPT IN THE BOX YOU SHARE");
        case ItCameBack::Result::NotSaved: return say("COULDN'T SAVE IT. TRY AGAIN");
        case ItCameBack::Result::Nothing:  return say("THIS ONE CAN'T BE KEPT");
        case ItCameBack::Result::Full: break;
    }
    keeper.full = true;
    say(b.pal.reading()->kind == Kind::Voice ? "NO ROOM FOR MORE VOICE NOTES" : "THE BOX IS FULL");
}

void back_keep_create(Brain &b, lv_obj_t *reader) {
    keeper.button = button(reader, "Keep", 192, 6, 80, 40, Fill::Gold, [&b] { keep_tapped(b); }, false);
    keeper.strip = box(reader, 0, 52, SCREEN_W, 30);
    lv_obj_set_style_bg_opa(keeper.strip, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(keeper.strip, lv_color_make(111, 100, 44), 0);
    keeper.words = label(keeper.strip, "", COLOR_CREAM);
    lv_obj_center(keeper.words);
    show(keeper.strip, false);
}

void back_keep_update(Brain &b) {
    const Message *m = b.pal.reading();
    if (!m) { keeper.message = 0; return; }
    if (keeper.message != m->number) {
        keeper.message = m->number;
        keeper.id = back(b) ? ItCameBack::reading_id(b) : 0;
        keeper.full = false;
        show(keeper.strip, false);
    }
    show(keeper.button, keeper.id != 0);
    if (!lv_obj_has_flag(keeper.strip, LV_OBJ_FLAG_HIDDEN) && lv_tick_elaps(keeper.said_at) > 3000 && !keeper.full) show(keeper.strip, false);
    ItCameBack *f = back(b);
    const int look = !f || !keeper.id ? 0 : keeper.full ? 2 : f->has(keeper.id);
    static int shown = 0;
    if (look == shown) return;
    shown = look;
    button_set(keeper.button, look == 2 ? "Room" : look ? "Kept" : "Keep", look == 1 ? Fill::Pink : Fill::Gold);
}
