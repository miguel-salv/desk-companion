#include "weather_way.h"
#include <cstdlib>
#include <vector>
#include "../core/weather_way.h"
#include "pages.h"

// ---- Where things go ----

static constexpr int NOW_X = 300, HOUR_W = 30;  // Kirby's right hand is now. Six hours reach the edge
static constexpr int64_t SHOWN_S = (SCREEN_W - NOW_X) / HOUR_W * 3600;
static constexpr int LANE_X = 180, LANE_Y = 138, LANE_W = SCREEN_W - LANE_X, LANE_H = 104;
static constexpr int CLOUD_W = 124, CLOUD_H = 40, CLOUD_Y = 10;  // inside the lane, like all the y's below
static constexpr int FALL_Y = 52, TICK_Y = 69, HOUR_Y = 82;
static constexpr int GLIDE_MS = 2500;

static const lv_color_t RAIN_BLUE = lv_color_make(140, 170, 232);

struct Mark {
    int x;  // the middle, on the screen
    Coming kind;
    bool likely, hollow, high;
    int drops;
    lv_opa_t opa;
    bool operator==(const Mark &o) const {
        return x == o.x && kind == o.kind && likely == o.likely && hollow == o.hollow && high == o.high && drops == o.drops && opa == o.opa;
    }
};
struct HourMark {
    int x = 0, text_x = 0;
    std::string text;
    bool operator==(const HourMark &o) const { return x == o.x && text_x == o.text_x && text == o.text; }
};

static lv_obj_t *lane;
static std::vector<Mark> marks;
static std::vector<HourMark> hours;
static int shift = 0;  // clouds glide to a new place instead of jumping

static WeatherWay *way(Brain &b) { return (WeatherWay *)b.features.find("front"); }

static int x_of(const Ahead &a, int64_t utc) { return NOW_X + (int)((utc - a.now) * HOUR_W / 3600); }

// ---- The pictures: the clock's own cloud, tinted, or only its outline ----

static lv_img_dsc_t rain_cloud, storm_cloud, hollow_cloud;

static bool tinted(lv_img_dsc_t &to, lv_color_t tint, lv_opa_t how_much) {
    const lv_img_dsc_t &from = cloud_mid_sprite;
    uint8_t *data = (uint8_t *)malloc(from.data_size);
    if (!data) return false;
    memcpy(data, from.data, from.data_size);
    for (uint32_t i = 0; i < from.data_size; i += LV_IMG_PX_SIZE_ALPHA_BYTE) {
        lv_color_t c;
        memcpy(&c, data + i, sizeof c);
        c = lv_color_mix(tint, c, how_much);
        memcpy(data + i, &c, sizeof c);
    }
    to = from;
    to.data = data;
    return true;
}

static bool outline(lv_img_dsc_t &to) {
    const lv_img_dsc_t &from = cloud_mid_sprite;
    const int w = from.header.w, h = from.header.h, line = 2;
    uint8_t *data = (uint8_t *)calloc(1, from.data_size);
    if (!data) return false;
    auto solid = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < w && y < h && from.data[(y * w + x) * LV_IMG_PX_SIZE_ALPHA_BYTE + sizeof(lv_color_t)] > 200;
    };
    const lv_color_t c = COLOR_CREAM;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        if (!solid(x, y) || (solid(x - line, y) && solid(x + line, y) && solid(x, y - line) && solid(x, y + line))) continue;
        uint8_t *px = data + (y * w + x) * LV_IMG_PX_SIZE_ALPHA_BYTE;
        memcpy(px, &c, sizeof c);
        px[sizeof c] = LV_OPA_80;
    }
    to = from;
    to.data = data;
    return true;
}

// ---- Drawing ----

static void block(lv_draw_ctx_t *ctx, int x, int y, int w, int h, lv_color_t c, lv_opa_t opa) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.bg_opa = opa;
    const lv_area_t at = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
    lv_draw_rect(ctx, &d, &at);
}

static void text(lv_draw_ctx_t *ctx, int x, int y, const char *s, lv_color_t c, bool large) {
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = large ? &phos_font_24 : &phos_font_16;
    d.color = c;
    const lv_area_t at = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + 120), (lv_coord_t)(y + 30)};
    lv_draw_label(ctx, &d, &at, s, nullptr);
}

static void cloud(lv_draw_ctx_t *ctx, int x, int y, const lv_img_dsc_t &picture, lv_opa_t opa) {
    if (!picture.data) return;
    lv_draw_img_dsc_t d;
    lv_draw_img_dsc_init(&d);
    d.opa = opa;
    const lv_area_t at = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + CLOUD_W - 1), (lv_coord_t)(y + CLOUD_H - 1)};
    lv_draw_img(ctx, &d, &at, &picture);
}

static void draw_mark(lv_draw_ctx_t *ctx, const Mark &m, int x, int top) {
    const int y = top + CLOUD_Y - (m.high ? 6 : 0);
    if (m.hollow) {
        cloud(ctx, x - CLOUD_W / 2, y, hollow_cloud, m.opa);
        text(ctx, x - 12, y + 10, "?", COLOR_CREAM, true);
        return;
    }
    const lv_opa_t opa = (lv_opa_t)(m.opa * (m.likely ? 100 : 55) / 100);
    if (!falls(m.kind)) {
        if (m.kind == Coming::Wind) {  // streaks with a bent end
            const int at[3][3] = {{-40, 14, 64}, {-26, 28, 74}, {-46, 42, 52}};
            for (auto &s : at) {
                block(ctx, x + s[0], y + s[1], s[2], 4, COLOR_CREAM, LV_OPA_70);
                block(ctx, x + s[0] + s[2], y + s[1] - 8, 4, 12, COLOR_CREAM, LV_OPA_70);
                block(ctx, x + s[0] + s[2] - 8, y + s[1] - 8, 8, 4, COLOR_CREAM, LV_OPA_70);
            }
            return;
        }
        const lv_color_t c = m.kind == Coming::Fog ? lv_color_make(210, 200, 232) : m.kind == Coming::Smoke ? lv_color_make(150, 144, 150) : lv_color_make(206, 160, 104);
        for (int i = 0; i < 4; i++) block(ctx, x - 48 + i % 2 * 12 + i / 2 * 4, y + 8 + i * 11, 84 - i * 6 % 16, 6, c, LV_OPA_60);
        return;
    }
    cloud(ctx, x - CLOUD_W / 2, y, m.kind == Coming::Snow ? cloud_mid_sprite : m.kind == Coming::Storm ? storm_cloud : rain_cloud, opa);
    for (int i = 0; i < m.drops; i++) {
        const int dx = x - 36 + (m.drops > 1 ? i * 72 / (m.drops - 1) : 36), dy = top + FALL_Y + i % 2 * 8;
        const bool flake = m.kind == Coming::Snow || ((m.kind == Coming::Ice || m.kind == Coming::Sleet) && i % 2);
        if (m.kind == Coming::Storm && abs(dx - x) < 14) continue;  // the lightning goes here
        flake ? block(ctx, dx, dy + 3, 4, 4, COLOR_CREAM, opa) : block(ctx, dx, dy, 2, 10, RAIN_BLUE, opa);
    }
    if (m.kind == Coming::Storm) {
        static const int bolt[6][2] = {{8, 8}, {4, 8}, {0, 16}, {8, 8}, {4, 8}, {0, 8}};
        for (int i = 0; i < 6; i++) block(ctx, x - 8 + bolt[i][0], top + FALL_Y - 6 + i * 4, bolt[i][1], 4, COLOR_GOLD, opa);
    }
}

static void draw_lane(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t at;
    lv_obj_get_coords(lane, &at);
    const int left = at.x1 - LANE_X + shift;  // turns a place on the screen into one on the page
    for (const Mark &m : marks) draw_mark(ctx, m, left + m.x, at.y1);
    for (const HourMark &h : hours) {
        block(ctx, left + h.x - 1, at.y1 + TICK_Y, 2, 8, COLOR_GOLD, LV_OPA_COVER);
        text(ctx, left + h.text_x, at.y1 + HOUR_Y, h.text.c_str(), COLOR_CREAM, false);
    }
}

// ---- What to draw ----

static int drops_for(const ForecastStep &s) {
    if (!s.likely) return 3;
    const bool snow = s.kind == Coming::Snow;
    if (s.tenths_mm < 0) return 5;
    return s.tenths_mm < (snow ? 20 : 30) ? 3 : s.tenths_mm >= (snow ? 80 : 150) ? 9 : 5;
}

static int text_width(const std::string &s) { return (int)lv_txt_get_width(s.c_str(), s.size(), &phos_font_16, 0, 0); }

static void add_hour(std::vector<HourMark> &to, const Ahead &a, int64_t utc) {
    HourMark h;
    h.x = x_of(a, utc);
    h.text = hour_text(utc, true);
    const int w = text_width(h.text);
    if (h.x < NOW_X + 8 || h.x > SCREEN_W) return;  // Kirby is in the way
    h.x = LV_MIN(h.x, SCREEN_W - 2);
    h.text_x = LV_CLAMP(NOW_X + 6, h.x - w / 2, SCREEN_W - 4 - w);
    if (!to.empty() && h.text_x < to.back().text_x + text_width(to.back().text) + 14) return;
    to.push_back(h);
}

static bool plan(const Ahead &a, std::vector<Mark> &m, std::vector<HourMark> &h) {
    m.clear();
    h.clear();
    const auto unknown = [&](int x) { m.push_back({x, Coming::Dry, true, true, false, 0, LV_OPA_COVER}); };
    if (a.trust == Ahead::Trust::None) { unknown(398); return false; }
    const bool old = a.trust == Ahead::Trust::Old;
    for (const ForecastStep &s : a.steps) {
        if (s.from() >= a.now + SHOWN_S + 1800) break;
        if (s.kind == Coming::Dry) continue;
        const int64_t left = s.by - a.now;  // it thins out as it goes by
        m.push_back({x_of(a, s.by - ForecastStep::LONG / 2), s.kind, s.likely, old, s.by / ForecastStep::LONG % 2 == 0,
                     drops_for(s), (lv_opa_t)(left > 1800 ? LV_OPA_COVER : 55 + left * 200 / 1800)});
    }
    if (old) {
        if (m.empty()) unknown(398);
        return false;
    }
    if (a.known_until < a.now + SHOWN_S) unknown(LV_CLAMP(398, x_of(a, a.known_until) + 45, 440));
    if (a.falling != Coming::Dry) {
        if (a.stops_known) add_hour(h, a, a.stops);
    } else if (const Front f = a.next()) {
        add_hour(h, a, f.from);
        add_hour(h, a, f.by);
    }
    return a.clear(SHOWN_S) && m.empty();
}

static int edge = SCREEN_W - 8;
int weather_way_rain_edge() { return edge; }

static void glide_to(int32_t v) {
    if (v / 2 * 2 == shift) return;  // every other pixel is smooth enough, for half the drawing
    shift = (int)(v / 2 * 2);
    lv_obj_invalidate(lane);
}

static bool update_lane(Brain &b) {
    static uint32_t looked = 0;
    static unsigned version = 0;
    static bool star = false, first = true;
    WeatherWay *w = way(b);
    const bool arrived = version != w->version();
    if (!first && !arrived && lv_tick_elaps(looked) < 500) return star;
    looked = lv_tick_get();
    first = false;
    if (b.features.off()) {  // nothing is looking at the forecast, so promise nothing
        if (!marks.empty() || !hours.empty()) { marks.clear(); hours.clear(); lv_obj_invalidate(lane); }
        edge = SCREEN_W - 8;
        return star = false;
    }
    const Ahead &a = w->ahead();
    std::vector<Mark> m;
    std::vector<HourMark> h;
    star = plan(a, m, h);
    edge = a.trust == Ahead::Trust::Good && a.stops_known ? LV_CLAMP(NOW_X + 24, x_of(a, a.stops), SCREEN_W - 8) : SCREEN_W - 8;
    if (m == marks && h == hours) { version = w->version(); return star; }
    if (arrived) {
        version = w->version();
        // A new forecast. Come in from the edge, or slide over from where it was.
        const auto real = [](const std::vector<Mark> &v) { return !v.empty() && !v[0].hollow; };
        lv_anim_del(lane, nullptr);
        shift = 0;
        const int by = !real(m) ? 0 : real(marks) ? marks[0].x - m[0].x : SCREEN_W + CLOUD_W / 2 - m[0].x;
        if (abs(by) > 4 && b.display() == DisplayMode::Awake) {
            lv_anim_t g;
            lv_anim_init(&g);
            lv_anim_set_var(&g, lane);
            lv_anim_set_exec_cb(&g, [](void *, int32_t v) { glide_to(v); });
            lv_anim_set_values(&g, by, 0);
            lv_anim_set_time(&g, GLIDE_MS);
            lv_anim_set_path_cb(&g, lv_anim_path_ease_out);
            lv_anim_start(&g);
            shift = by;
        }
    }
    marks = m;
    hours = h;
    lv_obj_invalidate(lane);
    return star;
}

// ---- The words ----

static constexpr uint32_t CARD_MS = 12000;
static lv_obj_t *card, *head, *line, *more;
static uint32_t opened;

static void fill_card(Brain &b) {
    const AheadWords w = way(b)->words(b);
    if (w.head != lv_label_get_text(head)) lv_obj_set_style_text_font(head, w.head.size() > 18 ? &phos_font_16 : &phos_font_24, 0);
    set_text(head, w.head);
    set_text(line, w.line);
    set_text(more, w.more);
}

static void open_card(Brain &b) {
    if (b.features.off()) return;
    fill_card(b);
    opened = lv_tick_get();
    show(card, true);
}

void weather_way_create(Brain &b, lv_obj_t *page) {
    tinted(rain_cloud, lv_color_make(62, 78, 138), 150);
    tinted(storm_cloud, lv_color_make(44, 42, 84), 185);
    outline(hollow_cloud);
    lane = box(page, LANE_X, LANE_Y, LANE_W, LANE_H);
    lv_obj_add_flag(lane, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(lane, draw_lane, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(lane, [](lv_event_t *e) { open_card(*(Brain *)lv_event_get_user_data(e)); }, LV_EVENT_CLICKED, &b);
}

void weather_way_card(Brain &, lv_obj_t *page) {
    card = button(page, "", 6, 242, SCREEN_W - 12, 74, Fill::Bronze, [] { show(card, false); more_show("front"); });
    lv_obj_set_style_bg_color(card, COLOR_INK, 0);
    head = lv_obj_get_child(card, 0);
    lv_obj_align(head, LV_ALIGN_TOP_LEFT, 10, 5);
    line = label(card, "", COLOR_CREAM);
    more = label(card, "", COLOR_GOLD);
    lv_obj_set_pos(line, 10, 32);
    lv_obj_set_pos(more, 10, 51);
    lv_obj_align(picture(card, &chevron_up_sprite, 0, 0), LV_ALIGN_BOTTOM_RIGHT, -8, -8);
    show(card, false);
}

bool weather_way_update(Brain &b) {
    const bool star = update_lane(b);
    if (!lv_obj_has_flag(card, LV_OBJ_FLAG_HIDDEN)) {
        fill_card(b);
        if (lv_tick_elaps(opened) > CARD_MS || !ui_showing(0, false)) show(card, false);
    }
    return star;
}

// ---- The hours ahead, one by one ----

static constexpr int ROWS = 7;
static struct HourRow { lv_obj_t *when, *icon, *what, *pop, *temp; } rows[ROWS];
static lv_obj_t *note;

static void create(Brain &, lv_obj_t *page) {
    corner_title(page, "HOURS AHEAD");
    for (int i = 0; i < ROWS; i++) {
        const int y = 50 + i * 34;
        HourRow &r = rows[i];
        r.when = label(page, "", COLOR_CREAM);
        r.icon = picture(page, weather_sprite(Sky::Cloud, false), 148, y);
        r.what = label(page, "", COLOR_CREAM);
        r.pop = label(page, "", lv_color_make(170, 196, 255));
        r.temp = label(page, "", COLOR_GOLD);
        lv_obj_set_pos(r.when, MARGIN, y + 8);
        lv_obj_set_pos(r.what, 192, y + 8);
        lv_obj_align(r.pop, LV_ALIGN_TOP_RIGHT, -96, y + 8);
        lv_obj_align(r.temp, LV_ALIGN_TOP_RIGHT, -MARGIN, y + 8);
    }
    note = label(page, "", COLOR_PINK);
    lv_obj_set_pos(note, MARGIN, 296);
}

static const char *what(const ForecastStep &s) {
    if (s.kind != Coming::Dry) return coming_name(s.kind);
    return s.cloudy ? "CLOUDY" : "CLEAR";
}

static void update(Brain &b) {
    const Ahead &a = way(b)->ahead();
    const AheadWords w = way(b)->words(b);
    const bool any = !a.steps.empty();
    set_text(note, a.trust == Ahead::Trust::Good ? "ON THE CLOCK, KIRBY IS NOW" : any ? w.head + " " + w.line : "");
    for (int i = 0; i < ROWS; i++) {
        HourRow &r = rows[i];
        const bool on = i < (int)a.steps.size();
        const std::string none = any || i > 2 ? "" : i == 0 ? w.head : i == 1 ? w.line : w.more;
        for (lv_obj_t *o : {r.icon, r.what, r.pop, r.temp}) show(o, on);
        if (!on) { set_text(r.when, none); continue; }
        const ForecastStep &s = a.steps[i];
        set_text(r.when, i ? hour_text(s.from(), true) + "-" + hour_text(s.by, true) : "TO " + hour_text(s.by, true));
        const Sky sky = s.kind == Coming::Snow || s.kind == Coming::Sleet || s.kind == Coming::Ice ? Sky::Snow : falls(s.kind) ? Sky::Rain
                      : s.kind == Coming::Wind ? Sky::Wind : s.kind == Coming::Dry && !s.cloudy && s.day ? Sky::Clear : Sky::Cloud;
        const lv_img_dsc_t *icon = weather_sprite(sky, false);
        if (lv_img_get_src(r.icon) != icon) lv_img_set_src(r.icon, icon);
        show(r.icon, s.kind != Coming::Dry || s.cloudy || s.day);  // no sun at night
        set_text(r.what, what(s));
        set_text(r.pop, falls(s.kind) && s.pop >= 0 ? std::to_string(s.pop) + "%" : "");
        set_text(r.temp, std::to_string(s.temp_f) + "F");
    }
}
static void close(Brain &) {}

const FeatureScreen weather_way_screen = {"front", "Hours ahead", create, update, close};
