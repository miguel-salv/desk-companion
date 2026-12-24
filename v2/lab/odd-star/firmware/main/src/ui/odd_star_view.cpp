#include "odd_star_view.h"
#include <cstdlib>
#include <vector>
#include "../audio/sound.h"
#include "odd_star_draw.h"
#include "pages.h"

static_assert(ODD_ROOMS == ROOMS, "every room has two pages of sky");
static constexpr int HALF = 28;        // the star's box, with room for its tricks
static constexpr int RING = 48;        // the ring's box. Wider than a fingertip
static constexpr int TAP = 28;         // how far from the star a tap still counts
static constexpr int CLEAR = 9;        // empty sky needed around it
static constexpr int REACH = 36;       // a held finger may be this far from empty sky
static constexpr uint32_t RING_MS = 300, HOLD_MS = 950, BURST_MS = 480, FRAME_MS = 100;

static lv_obj_t *star, *ring;
static int page = -1;
static lv_obj_t *page_obj;
static uint32_t page_since = 0;

static struct {
    bool on = false;
    OddStar it;
    int x = 0, y = 0;        // where it hangs on this page
    uint32_t since = 0, next = 0, began = 0;
    int trick = -1;          // the one it is doing
    bool second = false;
    OddLook look;
    bool halo = false, wide = false;
    uint32_t burst = 0;      // when it was tapped, or 0
    int spread = 0;
} odd;

static struct { bool down = false, tapping = false, holding = false; int x = 0, y = 0, sx = 0, sy = 0; uint32_t since = 0; int lit = 0; unsigned key = 0; } finger;
static struct { bool on = false; uint32_t since = 0; int size = 0; } sinking;  // the one just hidden, going out
static struct { bool due = false, theirs = false; int page = 0, x = 0, y = 0; } hidden;  // say so when its page is back in view

// ---- Drawing ----

lv_color_t odd_colour(int i) {
    return i == 1 ? COLOR_PINK : i == 2 ? lv_color_make(110, 200, 255) : i == 3 ? COLOR_CREAM : COLOR_GOLD;
}

static void bar(lv_draw_ctx_t *ctx, int x, int y, int w, int h, lv_color_t c) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    const lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
    lv_draw_rect(ctx, &d, &a);
}
void odd_dot(lv_draw_ctx_t *ctx, int x, int y, lv_color_t c) { bar(ctx, x, y, 2, 2, c); }

// Drawn in 2-pixel dots, like the stars in the sky picture.
static void paint_one(lv_draw_ctx_t *ctx, int x, int y, int size, int colour, bool turned) {
    if (!size) return;
    const lv_color_t c = odd_colour(colour);
    if (turned) {
        for (int i = -size; i <= size; i++) { odd_dot(ctx, x + i * 2, y + i * 2, c); odd_dot(ctx, x + i * 2, y - i * 2, c); }
    } else {
        bar(ctx, x - size * 2, y, size * 4 + 2, 2, c);
        bar(ctx, x, y - size * 2, 2, size * 4 + 2, c);
        if (size > 2) bar(ctx, x - 2, y - 2, 6, 6, c);
    }
    odd_dot(ctx, x, y, COLOR_CREAM);
    if (size > 2) for (int i : {-2, 2}) { odd_dot(ctx, x + i, y, COLOR_CREAM); odd_dot(ctx, x, y + i, COLOR_CREAM); }
}
void odd_paint(lv_draw_ctx_t *ctx, int x, int y, const OddLook &l) {
    paint_one(ctx, x + l.x, y + l.y, l.size, l.colour, l.turned);
    paint_one(ctx, x + l.other_x, y + l.other_y, l.other, l.colour, l.turned);
}

static lv_point_t middle(lv_obj_t *o) {
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    return {(lv_coord_t)((a.x1 + a.x2 + 1) / 2), (lv_coord_t)((a.y1 + a.y2 + 1) / 2)};
}

static void draw_star(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    const lv_point_t c = middle(star);
    if (odd.burst) {
        static const int8_t way[8][2] = {{4, 0}, {3, 3}, {0, 4}, {-3, 3}, {-4, 0}, {-3, -3}, {0, -4}, {3, -3}};
        for (int i = 0; i < 8; i++)
            paint_one(ctx, c.x + way[i][0] * odd.spread / 2 * 2, c.y + way[i][1] * odd.spread / 2 * 2, 1, i % 2 ? 3 : odd.it.from == OddStar::Them ? 1 : 0, false);
        return;
    }
    odd_paint(ctx, c.x, c.y, odd.look);
    if (odd.halo && odd.look.size) for (int sx : {-1, 1}) for (int sy : {-1, 1}) {
        const int out = odd.wide ? 10 : 6;
        odd_dot(ctx, c.x + sx * out, c.y + sy * out, COLOR_CREAM);
    }
}

// Twelve dots around the finger light up one by one. Then the hidden star goes out in the middle.
static void draw_ring(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    const lv_point_t c = middle(ring);
    if (sinking.on) { paint_one(ctx, c.x, c.y, sinking.size, 0, false); return; }
    static const int8_t at[12][2] = {{0, -42}, {22, -36}, {36, -22}, {42, 0}, {36, 22}, {22, 36}, {0, 42}, {-22, 36}, {-36, 22}, {-42, 0}, {-36, -22}, {-22, -36}};
    for (int i = 0; i < 12; i++) {
        if (i < finger.lit) paint_one(ctx, c.x + at[i][0], c.y + at[i][1], 1, 0, false);
        else odd_dot(ctx, c.x + at[i][0], c.y + at[i][1], lv_color_make(126, 94, 154));
    }
}

// Only the rows it touches, before and after.
static void redraw_star(const OddLook &a, const OddLook &b, bool halo) {
    int top = HALF, bottom = -HALF;
    for (const OddLook *l : {&a, &b}) {
        const int own = l->size * 2 + 2, other = l->other * 2 + 2;
        top = LV_MIN(top, l->y - own);
        bottom = LV_MAX(bottom, l->y + own);
        if (l->other) { top = LV_MIN(top, l->other_y - other); bottom = LV_MAX(bottom, l->other_y + other); }
    }
    if (halo) { top = LV_MIN(top, -12); bottom = LV_MAX(bottom, 12); }
    const lv_point_t c = middle(star);
    lv_area_t part = {(lv_coord_t)(c.x - HALF), (lv_coord_t)(c.y + top), (lv_coord_t)(c.x + HALF - 1), (lv_coord_t)(c.y + bottom)};
    lv_obj_invalidate_area(star, &part);
}

static void put(lv_obj_t *o, int half, int x, int y) {
    lv_obj_set_pos(o, page % ROOMS * SCREEN_W + x - half, (page < ROOMS ? SCREEN_H : 0) + y - half);
}

// ---- What is in the way ----

static std::vector<lv_area_t> things;

static bool has_words(lv_obj_t *o) {
    for (const char *s = lv_label_get_text(o); *s; s++) if (*s != ' ' && *s != '\n') return true;
    return false;
}
static void collect(lv_obj_t *o) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    const bool words = lv_obj_check_type(o, &lv_label_class);
    const bool solid = words ? has_words(o) : lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE) || lv_obj_check_type(o, &lv_img_class);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    if (solid && lv_area_get_width(&a) >= 12 && lv_area_get_height(&a) >= 12) { things.push_back(a); return; }
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) collect(lv_obj_get_child(o, (int32_t)i));
}
static void look_around() {
    things.clear();
    lv_obj_update_layout(page_obj);
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(page_obj); i++) collect(lv_obj_get_child(page_obj, (int32_t)i));
}
static bool clear_at(int x, int y) {
    for (const lv_area_t &a : things)
        if (x + CLEAR > a.x1 && x - CLEAR < a.x2 && y + CLEAR > a.y1 && y - CLEAR < a.y2) return false;
    return true;
}
// The nearest empty sky on this page, after look_around(). Usually right where it is.
static bool find_place(int &x, int &y) {
    int best = -1, bx = x, by = y, nx = x, ny = y;
    if (!odd_nearest(page, nx, ny)) return false;
    if (clear_at(nx, ny)) { x = nx; y = ny; return true; }
    for (int i = 0; i < ODD_ZONE_COUNT; i++) {
        const OddZone &z = ODD_ZONES[i];
        if (z.page != page) continue;
        for (int py = z.y1; py <= z.y2; py += 8) for (int px = z.x1; px <= z.x2; px += 8) {
            const int far = (px - x) * (px - x) + (py - y) * (py - y);
            if ((best < 0 || far < best) && clear_at(px, py)) { best = far; bx = px; by = py; }
        }
    }
    x = bx;
    y = by;
    return best >= 0;
}

std::string odd_star_check() {
    if (page < 0) return "no page is open";
    look_around();
    int all = 0, blocked = 0;
    std::string where;
    for (int i = 0; i < ODD_ZONE_COUNT; i++) {
        const OddZone &z = ODD_ZONES[i];
        if (z.page != page) continue;
        for (int y = z.y1; y <= z.y2; y += 2) for (int x = z.x1; x <= z.x2; x += 2) {
            all++;
            if (clear_at(x, y)) continue;
            if (!blocked++) where = " first at " + std::to_string(x) + "," + std::to_string(y);
        }
    }
    return "page " + std::to_string(page) + ": " + std::to_string(blocked) + " of " + std::to_string(all) + " places blocked" + where;
}

// A finger here would press nothing else: no button, not Kirby, no banner.
static bool only_sky(int x, int y) {
    lv_point_t p = {(lv_coord_t)x, (lv_coord_t)y};
    if (lv_indev_search_obj(lv_layer_sys(), &p) || lv_indev_search_obj(lv_layer_top(), &p)) return false;
    lv_obj_t *o = lv_indev_search_obj(lv_scr_act(), &p);
    return !o || o == lv_scr_act();
}

// ---- The card, over the page it was found on ----

static struct {
    lv_obj_t *back = nullptr;
    int page = 0;
    uint32_t since = 0, until = 0;
    bool close = false, tell = false;
    OddStars::Found found;
    bool waiting = false;  // found, and still bursting
} card;

bool odd_star_card() { return card.back != nullptr || card.waiting; }

static void close_card() {
    if (card.back) lv_obj_del(card.back);
    card.back = nullptr;
    card.close = card.tell = false;
}

static const char *const WEEK[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
static const char *const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
std::string odd_day(Brain &b, int64_t utc) {
    struct tm now, then;
    const time_t t = (time_t)utc;
    if (utc <= 0 || !b.local_time(now) || !localtime_r(&t, &then)) return "";
    if (now.tm_year == then.tm_year && now.tm_yday == then.tm_yday) return "TODAY";
    const int64_t gone = b.utc() - utc;
    if (gone >= 0 && gone < 6 * 86400) return WEEK[then.tm_wday];
    return std::string(MONTHS[then.tm_mon]) + " " + std::to_string(then.tm_mday);
}

static constexpr int CARD_W = 456, INNER = 424;

// title, a smaller line, the words, and one button, two, or none (then it closes by itself).
static void open_card(const std::string &title, const std::string &line, const std::string &words, bool big, int buttons, uint32_t ms) {
    close_card();
    card.page = page;
    card.since = lv_tick_get();
    card.until = ms;
    card.back = box(lv_scr_act(), 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_add_flag(card.back, LV_OBJ_FLAG_CLICKABLE);  // so nothing under it is pressed
    lv_obj_add_event_cb(card.back, [](lv_event_t *) { if (lv_tick_elaps(card.since) > 400) card.close = true; }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *p = box(card.back, (SCREEN_W - CARD_W) / 2, 0, CARD_W, 100);
    lv_obj_set_style_bg_color(p, COLOR_INK, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(p, COLOR_GOLD, 0);
    lv_obj_set_style_border_width(p, 2, 0);
    int y = 16;
    const auto add = [&](const std::string &text, lv_color_t c, bool large, int gap) {
        if (text.empty()) return;
        lv_obj_t *l = label(p, text.c_str(), c, large);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(l, large ? 8 : 6, 0);
        lv_obj_set_width(l, INNER);
        lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
        lv_obj_update_layout(l);
        y += lv_obj_get_height(l) + gap;
    };
    add(title, COLOR_GOLD, false, line.empty() ? 14 : 6);
    add(line, COLOR_PINK, false, 14);
    add(words, COLOR_CREAM, big, 14);
    if (buttons == 1) button(p, "Keep", 148, y, 160, 48, Fill::Pink, [] { card.close = true; }, false);
    if (buttons == 2) {
        button(p, "Keep", 16, y, 204, 48, Fill::Pink, [] { card.close = true; }, false);
        button(p, "Tell them", 236, y, 204, 48, Fill::Bronze, [] { card.tell = true; }, false);
    }
    y += buttons ? 48 + 14 : 2;
    lv_obj_set_height(p, y);
    lv_obj_set_y(p, SCREEN_H - y - 6);  // low down, so the time and the big numbers can still be read
}

static void open_found(Brain &b) {
    const OddStar &s = card.found.star;
    const std::string day = odd_day(b, s.utc);
    const std::string when = day.empty() ? "" : day == "TODAY" ? " TODAY" : " ON " + day;
    std::string title, line;  // the clock's own needs neither
    if (s.from == OddStar::Them) title = when.empty() ? "THEY HID THIS FOR YOU" : "THEY HID THIS" + when;
    if (s.from == OddStar::Them && card.found.same_place) line = "YOU BOTH CHOSE THIS SPOT";
    if (s.from == OddStar::Mine) title = when.empty() ? "YOU HID THIS FOR LATER" : "YOU HID THIS" + when;
    if (s.from == OddStar::Answer) title = "THEY FOUND THIS ONE";
    const std::string words = !s.words.empty() ? s.words : "NO WORDS. JUST A STAR.";
    open_card(title, line, words, s.from != OddStar::Clock && words.size() <= 32, s.from == OddStar::Them ? 2 : 1, 0);
}

static void tick_card(Brain &b) {
    if (card.waiting && b.display() != DisplayMode::Awake) {  // left alone in that half second. It is on the shelf
        card.waiting = false;
        odd.burst = 0;
        show(star, odd.on = false);
    }
    if (card.waiting && page >= 0 && lv_tick_elaps(odd.burst) >= BURST_MS) {
        card.waiting = false;
        odd.burst = 0;
        show(star, odd.on = false);
        open_found(b);
    }
    if (!card.back) return;
    if (card.tell) {
        const bool ok = odd_stars(b).tell(b.platform(), card.found.star);
        if (ok) open_card("", "", "NOW IT SHINES IN THE SAME PLACE IN THEIR SKY.", false, 0, 5000);
        else { card.tell = false; open_card("", "", "THAT COULDN'T BE SAVED. NOTHING WAS SENT.", false, 0, 5000); }
        return;
    }
    const bool left = b.display() != DisplayMode::Awake || (page >= 0 && page != card.page) || more_open();
    if (card.close || left || (card.until && lv_tick_elaps(card.since) > card.until)) close_card();
}

// ---- Touch ----

static void let_go(Brain &b) {
    finger.tapping = finger.holding = false;
    odd_stars(b).finger(false);
    if (finger.lit) { finger.lit = 0; show(ring, false); }
}

bool odd_star_touch(Brain &b, bool down, int x, int y) {
    if (b.features.off()) return false;
    if (!down) {
        const bool tapped = finger.tapping && odd.on && !odd.burst && odd.it.key == finger.key;
        finger.down = false;
        let_go(b);
        if (!tapped) return false;
        card.found = odd_stars(b).find(b.platform(), b, finger.key);
        if (!card.found.ok) return true;
        card.waiting = true;
        odd.burst = LV_MAX(lv_tick_get(), 1u);
        odd.spread = 1;
        lv_obj_invalidate(star);
        static const Note chime[] = {{1318, 50, 3}, {1760, 60, 3}, {2093, 140, 3}};
        if (!b.quiet()) sound_notes(chime, 3);
        b.mood.cheer(b.now());
        if (page == 0) clock_page_hello();
        return true;
    }
    if (!finger.down) {
        finger.down = true;
        finger.x = x;
        finger.y = y;
        finger.since = lv_tick_get();
        if (page < 0 || odd_star_card() || !only_sky(x, y)) return false;
        if (odd.on && abs(x - odd.x) <= TAP && abs(y - odd.y) <= TAP) {
            finger.tapping = true;
            finger.key = odd.it.key;
            odd_stars(b).finger(true);
            return false;
        }
        look_around();
        finger.sx = x;
        finger.sy = y;
        finger.holding = find_place(finger.sx, finger.sy) && abs(finger.sx - x) <= REACH && abs(finger.sy - y) <= REACH;
        return false;
    }
    const int moved = LV_MAX(abs(x - finger.x), abs(y - finger.y));
    if (moved >= (finger.tapping ? 24 : 16)) let_go(b);  // a swipe
    return false;
}

static bool tick_hold(Brain &b) {
    if (!finger.holding) return false;
    if (page < 0 || odd_star_card()) { let_go(b); return false; }
    const uint32_t held = lv_tick_elaps(finger.since);
    if (held < RING_MS) return false;
    const int lit = LV_MIN(12, 1 + (int)((held - RING_MS) * 12 / (HOLD_MS - RING_MS)));
    if (lit != finger.lit) {
        if (!finger.lit) { sinking.on = false; put(ring, RING, finger.sx, finger.sy); show(ring, true); }
        finger.lit = lit;
        lv_obj_invalidate(ring);
    }
    if (held < HOLD_MS) return false;
    const int x = finger.sx, y = finger.sy;
    let_go(b);
    if (odd_stars(b).enough()) open_card("", "", "THAT'S ENOUGH FOR TODAY. THE SKY OPENS AGAIN TOMORROW.", false, 0, 5000);
    else odd_star_compose(page, x, y);
    return true;
}

void odd_star_hidden(int at, int x, int y, bool theirs) { hidden = {true, theirs, at, x, y}; }

static void tick_hidden() {
    if (!hidden.due || page < 0) return;
    hidden.due = false;
    if (hidden.page != page) return;
    put(ring, RING, hidden.x, hidden.y);
    sinking = {true, lv_tick_get(), 4};
    show(ring, true);
    lv_obj_invalidate(ring);
    if (!hidden.theirs) open_card("HIDDEN", "", "IT WILL TURN UP HERE AGAIN, SOME OTHER DAY.", false, 0, 6000);
    else open_card("HIDDEN", "", "IT WAITS IN THE SAME PLACE IN THEIR SKY. NO NEED TO WATCH.", false, 0, 8000);
}

static void tick_sinking() {
    if (!sinking.on) return;
    const int size = 4 - (int)(lv_tick_elaps(sinking.since) / 500);
    if (size == sinking.size) return;
    sinking.size = size;
    if (size > 0) { lv_obj_invalidate(ring); return; }
    sinking.on = false;
    show(ring, false);
}

// ---- The star ----

static void choose(Brain &b) {
    static uint32_t last = 0;
    if (odd.burst || (lv_tick_elaps(last) < 250 && lv_tick_elaps(page_since) > 20)) return;
    last = lv_tick_get();
    OddStar s;
    if (page < 0 || !odd_stars(b).on(b, page, s)) {
        if (odd.on) show(star, odd.on = false);
        return;
    }
    const bool same = odd.on && s.key == odd.it.key && s.page == odd.it.page && s.x == odd.it.x && s.y == odd.it.y;
    odd.it = s;
    if (same) return;
    look_around();
    odd.x = s.x;
    odd.y = s.y;
    odd.on = find_place(odd.x, odd.y);
    if (!odd.on) odd_stars(b).nowhere(s.key);
    else {
        put(star, HALF, odd.x, odd.y);
        odd.since = lv_tick_get();
        odd.next = odd.since + 1500;
        odd.trick = -1;
        odd.second = false;
        odd.look = OddLook();
        odd.look.size = 1;
    }
    show(star, odd.on);
}

static void perform(Brain &b) {
    static uint32_t last = 0;
    if (!odd.on || page < 0) return;
    const uint32_t now = lv_tick_get();
    if (odd.burst) {
        const int spread = 1 + (int)LV_MIN((now - odd.burst) / 80, 6u);
        if (spread != odd.spread) { odd.spread = spread; lv_obj_invalidate(star); }
        return;
    }
    if (now - last < FRAME_MS) return;
    last = now;
    const bool night = DisplayPolicy::night(b.hour()), glow = odd.it.glow();
    // Easier to see later in the day, or once it has hung there for two.
    const int size = glow || odd.it.days >= 2 || (odd.it.from == OddStar::Clock && b.hour() >= 14) ? 3 : 2;
    if (odd.trick < 0 && !night && (int32_t)(now - odd.next) >= 0) {
        odd.trick = odd.second && odd.it.also >= 0 ? odd.it.also : odd.it.trick;
        odd.second = !odd.second;
        odd.began = now;
    }
    OddLook l;
    l.size = (uint8_t)size;
    if (odd.trick >= 0) {
        const int ms = (int)(now - odd.began);
        l = odd_trick(odd.trick, ms, size);
        if (ms >= odd_trick_ms(odd.trick) || night) {
            odd.trick = -1;
            odd.next = now + (b.display() == DisplayMode::Resting ? 20000 : glow ? 5000 : 8000);
        }
    }
    if (now - odd.since < 300) l.size = 1;  // comes out, rather than popping up
    if (finger.down && !finger.tapping && odd.it.trick == 14) l.size = 0;  // shy
    const bool wide = glow && !night && now / 800 % 2;
    if (l == odd.look && wide == odd.wide && glow == odd.halo) return;
    const OddLook before = odd.look;
    odd.look = l;
    odd.wide = wide;
    odd.halo = glow;
    redraw_star(before, l, glow);
}

void odd_star_create(Brain &, lv_obj_t *world) {
    star = box(world, 0, 0, HALF * 2, HALF * 2);
    ring = box(world, 0, 0, RING * 2, RING * 2);
    lv_obj_add_event_cb(star, draw_star, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(ring, draw_ring, LV_EVENT_DRAW_MAIN, nullptr);
    show(star, false);
    show(ring, false);
}

bool odd_star_update(Brain &b, int now_page, lv_obj_t *holder) {
    if (b.features.off()) {  // it kept crashing. The pages are as they were
        show(star, odd.on = false);
        show(ring, false);
        card.waiting = false;
        close_card();
        return false;
    }
    if (page != now_page) {
        page = now_page;
        page_obj = holder;
        page_since = lv_tick_get();
        if (!odd.burst) show(star, odd.on = false);
        if (page >= 0 && sinking.on) { sinking.on = false; show(ring, false); }
        if (page < 0) let_go(b);
    }
    tick_card(b);
    const bool done = tick_hold(b);
    tick_hidden();
    tick_sinking();
    choose(b);
    perform(b);
    return done;
}
