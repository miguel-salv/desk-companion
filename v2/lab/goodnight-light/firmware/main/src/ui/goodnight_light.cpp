#include "goodnight_light.h"
#include <cstdlib>
#include "../core/goodnight_light.h"
#include "more.h"
#include "pages.h"

static GoodnightLight *find(Brain &b) { return b.features.off() ? nullptr : (GoodnightLight *)b.features.find("gnight"); }

// ---- The lantern, drawn here. One letter is 2 x 2 pixels ----

static constexpr int ART_W = 11, ART_H = 14, LANTERN_W = ART_W * 2, LANTERN_H = ART_H * 2;
static const char *const art[ART_H] = {
    "....bbb....",
    "...b...b...",
    "...b...b...",
    "..bbbbbbb..",
    ".bbbbbbbbb.",
    "..baaaaab..",
    "..bagggab..",
    "..bgcccgb..",
    "..bgcccgb..",
    "..bgcccgb..",
    "..bagggab..",
    "..baaaaab..",
    ".bbbbbbbbb.",
    "...bbbbb...",
};
static uint8_t pixels[2][LANTERN_W * LANTERN_H * LV_IMG_PX_SIZE_ALPHA_BYTE];
static lv_img_dsc_t lantern[2];  // dark, lit

static void draw_lanterns() {
    if (lantern[0].data) return;
    for (int lit = 0; lit < 2; lit++) {
        uint8_t *out = pixels[lit];
        for (int y = 0; y < LANTERN_H; y++) {
            for (int x = 0; x < LANTERN_W; x++, out += LV_IMG_PX_SIZE_ALPHA_BYTE) {
                const char k = art[y / 2][x / 2];
                const lv_color_t c = k == 'b' ? (lit ? lv_color_make(176, 112, 62) : lv_color_make(150, 104, 84))
                                   : !lit ? (k == 'c' ? lv_color_make(74, 58, 96) : lv_color_make(44, 34, 68))
                                   : k == 'a' ? lv_color_make(255, 168, 72) : k == 'g' ? COLOR_GOLD : COLOR_CREAM;
                memcpy(out, &c, sizeof c);
                out[LV_IMG_PX_SIZE_ALPHA_BYTE - 1] = k == '.' ? 0 : 255;
            }
        }
        lantern[lit].header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
        lantern[lit].header.w = LANTERN_W;
        lantern[lit].header.h = LANTERN_H;
        lantern[lit].data_size = sizeof pixels[lit];
        lantern[lit].data = pixels[lit];
    }
}

// ---- Where everything is ----

static constexpr int CORD_X = 435, CORD_Y = 84, REST_Y = 114, LONGEST = 96, FAR_ENOUGH = 44;
static constexpr int HANG_X = CORD_X + 1 - LANTERN_W / 2;
static constexpr int GRAB_X = 396, GRAB_Y = 84, GRAB_BOTTOM = 172;
static constexpr int THEIRS_X = 22, THEIRS_Y = 50, OURS_X = 54, OURS_Y = 62;  // left of the time, on both clocks
static constexpr int HOLD_Y = 36;  // where a light waits, in case it is taken back

struct Lights { lv_obj_t *theirs, *ours; };
static struct { lv_obj_t *cord, *knob, *lantern, *hint; Lights lights; } day;
static struct { lv_obj_t *goodnight, *undo; Lights lights; } night;

static struct { bool watching = false, held = false, let_go = false; int start_x = 0, start_y = 0; uint32_t since = 0, let_go_at = 0; } pull;
static int hanging = REST_Y;
static uint32_t hint_until = 0;

static Lights create_lights(lv_obj_t *parent) {
    Lights l = {picture(parent, &lantern[1], THEIRS_X, THEIRS_Y), picture(parent, &lantern[1], OURS_X, OURS_Y)};
    show(l.theirs, false);
    show(l.ours, false);
    return l;
}

void goodnight_on_clock(lv_obj_t *page) {
    draw_lanterns();
    day.cord = box(page, CORD_X, CORD_Y, 2, REST_Y - CORD_Y + 2);
    lv_obj_set_style_bg_color(day.cord, lv_color_make(176, 150, 190), 0);
    lv_obj_set_style_bg_opa(day.cord, LV_OPA_COVER, 0);
    day.knob = box(page, CORD_X - 3, REST_Y, 8, 8);  // what is left to pull once the lantern has gone
    lv_obj_set_style_bg_color(day.knob, lv_color_make(150, 104, 84), 0);
    lv_obj_set_style_bg_opa(day.knob, LV_OPA_COVER, 0);
    day.lantern = picture(page, &lantern[0], HANG_X, REST_Y);
    day.hint = label(page, "", COLOR_CREAM);
    lv_obj_align(day.hint, LV_ALIGN_TOP_RIGHT, -MARGIN, 178);
    for (lv_obj_t *o : {day.cord, day.knob, day.lantern, day.hint}) show(o, false);
    day.lights = create_lights(page);
}

void goodnight_on_night(lv_obj_t *night_clock) {
    night.lights = create_lights(night_clock);
    night.goodnight = label(night_clock, "GOODNIGHT", COLOR_GOLD);
    night.undo = label(night_clock, "TOUCH TO TAKE IT BACK", COLOR_CREAM);
    lv_obj_align(night.goodnight, LV_ALIGN_TOP_MID, 0, 254);
    lv_obj_align(night.undo, LV_ALIGN_TOP_MID, 0, 278);
    show(night.goodnight, false);
    show(night.undo, false);
}

// ---- Pulling ----

static void hint(const char *text) {
    set_text(day.hint, text);
    hint_until = lv_tick_get() + 3000;
    show(day.hint, true);
}

static void hang(int y) {
    if (y == hanging) return;
    hanging = y;
    lv_obj_set_height(day.cord, y - CORD_Y + 2);
    lv_obj_set_y(day.lantern, y);
    lv_obj_set_y(day.knob, y);
    const lv_img_dsc_t *src = &lantern[y - REST_Y >= FAR_ENOUGH];
    if (lv_img_get_src(day.lantern) != src) lv_img_set_src(day.lantern, src);
}

static void spring_back(int from) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, day.lantern);
    lv_anim_set_exec_cb(&a, [](void *, int32_t y) { hang(y); });
    lv_anim_set_values(&a, from, REST_Y);
    lv_anim_set_time(&a, 260);
    lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
    lv_anim_start(&a);
}

bool goodnight_pointer(Brain &b, bool on_clock, bool down, int x, int y) {
    GoodnightLight *g = find(b);
    static bool was_down = false;
    const bool first = down && !was_down;
    was_down = down;
    if (first && pull.let_go) {
        pull.let_go = false;  // the panel lost the finger for a moment
    } else if (first) {
        pull = {};
        pull.watching = on_clock && g && g->bedtime(b) && x >= GRAB_X && y >= GRAB_Y && y < GRAB_BOTTOM;
        pull.start_x = x;
        pull.start_y = y;
        pull.since = lv_tick_get();
    }
    if (!pull.watching) return false;
    const int dx = x - pull.start_x, dy = y - pull.start_y;
    if (!on_clock || !g) {  // something came up over it, such as the alarm
        if (pull.held) spring_back(hanging);
        pull = {};
        return false;
    }
    if (down) {
        if (!pull.held && (dy < -8 || abs(dx) > 12) && abs(dx) >= dy) pull.watching = false;  // a swipe that began here
        else if (!pull.held && dy >= 6) {
            pull.held = true;
            lv_anim_del(day.lantern, nullptr);
            show(day.hint, false);
        }
        if (pull.held) hang(REST_Y + LV_CLAMP(0, dy, LONGEST));
        return pull.held;
    }
    if (pull.held) {
        pull.let_go = true;
        pull.let_go_at = lv_tick_get();
        return true;
    }
    if (lv_tick_elaps(pull.since) < 800 && abs(dx) < 10 && abs(dy) < 10) {
        hint("PULL DOWN");
        spring_back(REST_Y + 10);
    }
    pull = {};
    return false;
}

// A moment after letting go, in case the finger is still there after all. One
// missed reading would otherwise give the light, and the next take it back.
static void finish_pull(Brain &b, GoodnightLight *g) {
    if (!pull.let_go || lv_tick_elaps(pull.let_go_at) < 120) return;
    pull = {};
    if (hanging - REST_Y < FAR_ENOUGH || !g || !g->pull(b)) spring_back(hanging);
}

// ---- Lights ----

static void set_x(void *o, int32_t v) { lv_obj_set_x((lv_obj_t *)o, (lv_coord_t)v); }
static void set_y(void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, (lv_coord_t)(v & ~1)); }  // in steps of 2, for half the redrawing
static void set_opa(void *o, int32_t v) { lv_obj_set_style_img_opa((lv_obj_t *)o, (lv_opa_t)(v & ~15), 0); }

static void move(lv_obj_t *o, lv_anim_exec_xcb_t set, int from, int to, int ms, int after = 0) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, set);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_time(&a, ms);
    lv_anim_set_delay(&a, after);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void still(lv_obj_t *o, int x, int y) {
    lv_anim_del(o, nullptr);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_img_opa(o, LV_OPA_COVER, 0);
}

// Comes up slowly out of the dark, then doesn't move until morning.
static void appear(lv_obj_t *o, int x, int y) {
    still(o, x, y);
    lv_obj_set_style_img_opa(o, LV_OPA_TRANSP, 0);
    show(o, true);
    move(o, set_opa, 0, 255, 2400);
}

// Our own light, on the night clock just after the pull. It waits a few
// seconds in case it is taken back. Then it leaves for the other clock, or
// goes to hang beside theirs.
enum class Trip { None, Waiting, Leaving, Joining };

static void update_night(GoodnightLight *g, bool showing) {
    static Trip trip = Trip::None;
    static bool theirs = false, ours = false;
    const Lights &l = night.lights;
    const bool lit = g && g->lit(), both = g && g->both();

    if (!showing || !g) {  // nobody sees it move, so just be right for next time
        if (trip != Trip::None) still(l.ours, OURS_X, OURS_Y);
        trip = Trip::None;
    } else if (g->undoing() && trip != Trip::Waiting) {
        trip = Trip::Waiting;
        still(l.ours, HANG_X, HOLD_Y);
        show(l.ours, true);
        move(l.ours, set_y, LV_MAX(hanging, HOLD_Y), HOLD_Y, 1200);
    } else if (!g->undoing() && trip == Trip::Waiting) {
        trip = both ? Trip::Joining : Trip::Leaving;
        still(l.ours, HANG_X, HOLD_Y);
        if (both) {
            move(l.ours, set_x, HANG_X, OURS_X, 2600);
            move(l.ours, set_y, HOLD_Y, OURS_Y, 1000, 1800);  // over the date, then down beside theirs
        } else {
            move(l.ours, set_y, HOLD_Y, -LANTERN_H, 2600);
        }
    } else if (trip > Trip::Waiting && !lv_anim_get(l.ours, nullptr)) {
        ours = trip == Trip::Joining;
        trip = Trip::None;
        show(l.ours, ours);
        still(l.ours, OURS_X, OURS_Y);
    }
    const bool asking = trip == Trip::Waiting;
    show(night.goodnight, asking);
    show(night.undo, asking);

    if (theirs != lit) {
        theirs = lit;
        if (lit && showing) appear(l.theirs, THEIRS_X, THEIRS_Y);
        else { still(l.theirs, THEIRS_X, THEIRS_Y); show(l.theirs, lit); }
    }
    if (trip != Trip::None) return;
    if (ours != both) {
        ours = both;
        if (both && showing) appear(l.ours, OURS_X, OURS_Y);
        else { still(l.ours, OURS_X, OURS_Y); show(l.ours, both); }
    }
    show(l.ours, both);
}

static void update_day_light(lv_obj_t *o, bool &was, bool is, int x, int y, bool showing, bool morning) {
    if (was == is) {
        if (!is && !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) && !lv_anim_get(o, nullptr)) show(o, false);
        return;
    }
    was = is;
    if (is) {
        if (showing) appear(o, x, y);
        else { still(o, x, y); show(o, true); }
    } else if (showing && morning) {
        still(o, x, y);
        move(o, set_y, y, -LANTERN_H, 4000);  // the first touch of the morning lets it go
    } else {
        lv_anim_del(o, nullptr);
        show(o, false);
    }
}

void goodnight_update(Brain &b) {
    GoodnightLight *g = find(b);
    finish_pull(b, g);
    const bool dark = b.display() == DisplayMode::Night;
    update_night(g, dark && b.ringing() == Ringing::No);

    static bool theirs = false, ours = false;
    const bool showing = ui_showing(0, false), morning = b.hour() >= DisplayPolicy::NIGHT_END && b.hour() < DisplayPolicy::EVENING;
    update_day_light(day.lights.theirs, theirs, g && g->lit(), THEIRS_X, THEIRS_Y, showing, morning);
    update_day_light(day.lights.ours, ours, g && g->both(), OURS_X, OURS_Y, showing, morning);

    const bool out = g && g->bedtime(b), gone = g && g->given();
    show(day.cord, out);
    show(day.lantern, out && !gone);
    show(day.knob, out && gone);
    if (dark && hanging != REST_Y) {  // put it back while nobody is looking
        lv_anim_del(day.lantern, nullptr);
        hang(REST_Y);
    }
    static unsigned undone = 0;
    if (g && undone != g->undone()) {
        undone = g->undone();
        hint("TAKEN BACK");
    }
    if (!out || (int32_t)(lv_tick_get() - hint_until) >= 0) show(day.hint, false);
}

// ---- In the More room: what it is, and taking it back later ----

static struct { lv_obj_t *text, *theirs, *button, *picture; int showing; bool act; } page;

static void create(Brain &, lv_obj_t *parent) {
    corner_title(parent, "GOODNIGHT");
    page = {};
    page.showing = -1;
    page.picture = picture(parent, &lantern[0], SCREEN_W / 2 - LANTERN_W / 2, 58);
    lv_img_set_antialias(page.picture, false);
    lv_img_set_zoom(page.picture, 2 * LV_IMG_ZOOM_NONE);
    page.text = label(parent, "", COLOR_CREAM);
    lv_obj_set_style_text_align(page.text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(page.text, 8, 0);
    lv_obj_align(page.text, LV_ALIGN_TOP_MID, 0, 112);
    page.theirs = label(parent, "THEIR LIGHT IS IN YOUR SKY.", COLOR_GOLD);
    lv_obj_align(page.theirs, LV_ALIGN_TOP_MID, 0, 278);
    page.button = button(parent, "", 72, 206, 336, 52, Fill::Pink, [] { page.act = true; });
}

static void update(Brain &b) {
    GoodnightLight *g = find(b);
    if (!g) return;
    const bool given = g->given();
    if (page.act) {
        page.act = false;
        if (given) g->take_back(b.platform());
        else g->pull(b);
        return;
    }
    const bool paired = b.pal.link.pairing().ready();
    const int now = given ? (g->waiting(b) ? 0 : 1) : !g->bedtime(b) ? 2 : paired ? 3 : 4;
    show(page.theirs, g->lit());
    if (now == page.showing) return;
    page.showing = now;
    static const char *const words[] = {  // 28 letters fit across
        "YOUR LIGHT IS ON ITS WAY.\nIT GOES OUT IN THE MORNING.",
        "YOUR LIGHT IS IN THEIR SKY.\nIT GOES OUT IN THE MORNING.",
        "AFTER 8 PM A LANTERN HANGS\nUNDER THE MOON. PULL IT DOWN\nAT BEDTIME. THIS CLOCK DIMS,\nAND A LIGHT HANGS IN THEIR\nSKY UNTIL MORNING.",
        "PULL THE LANTERN DOWN, OR\nTAP HERE. THIS CLOCK DIMS,\nAND A LIGHT GOES TO THEIRS.",
        "PULL THE LANTERN DOWN, OR\nTAP HERE, TO DIM THIS CLOCK.",
    };
    set_text(page.text, words[now]);
    lv_img_set_src(page.picture, &lantern[given]);
    show(page.button, now != 2);
    button_set(page.button, given ? "Take it back" : "Goodnight", given ? Fill::Bronze : Fill::Pink);
}

static void close(Brain &) {}

const FeatureScreen goodnight_screen = {"gnight", "Goodnight", create, update, close};
