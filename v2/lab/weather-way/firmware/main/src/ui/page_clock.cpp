#include "../audio/sound.h"
#include "kirby.h"
#include "pages.h"
#include "weather_way.h"

static lv_obj_t *date, *armed, *ampm, *status, *toggle, *ampm_tile;
static Digits digits;
static lv_obj_t *badge, *visitor_cloud, *left_scene[2], *right_star, *snore;
static Kirby kirby, visitor;
static constexpr int HOME_X = (SCREEN_W - KIRBY_SIZE) / 2, VISITOR_X = 24, KIRBY_Y = 138;
static Wheel hour_wheel, minute_wheel;
static int hour12;
static bool pm;

ClockText clock_text(Brain &b) {
    static const char *const days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const char *const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                         "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    struct tm t;
    if (!b.local_time(t)) return {"--:--", " \n ", ""};
    char time[8], day[16];
    snprintf(time, sizeof time, "%02d:%02d", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
    snprintf(day, sizeof day, "%s %s %d", days[t.tm_wday], months[t.tm_mon], t.tm_mday);
    return {time, t.tm_hour >= 12 ? "P\nM" : "A\nM", day};
}

std::string alarm_text(const Alarm &a) {
    char s[16];
    snprintf(s, sizeof s, "%d:%02d %s", a.hour % 12 ? a.hour % 12 : 12, a.minute, a.hour >= 12 ? "PM" : "AM");
    return s;
}

void clock_page_hello() { kirby.wave(); }

// ---- Rain and snow, falling behind the clouds ----

// One object draws every drop. As objects of their own, LVGL redraws five extra
// rows above and below each, twice, which cost more than the drops themselves.
static constexpr int DROPS = 11, FALL_TOP = 136, FALL_BOTTOM = 262;
// They fall in pairs, level with each other but apart, so fewer rows change.
static constexpr int PAIRS = (DROPS + 1) / 2;
static struct { int x, y; } drops[DROPS];
static lv_obj_t *rain;
static bool snowing = false;

static void draw_drops(lv_event_t *e) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = snowing ? COLOR_CREAM : lv_color_make(140, 170, 232);
    lv_area_t page;
    lv_obj_get_coords(rain, &page);
    for (const auto &o : drops) {
        const lv_coord_t x = (lv_coord_t)(page.x1 + o.x), y = (lv_coord_t)(page.y1 + o.y - FALL_TOP);
        const lv_area_t at = {x, y, (lv_coord_t)(x + (snowing ? 3 : 1)), (lv_coord_t)(y + (snowing ? 3 : 9))};
        lv_draw_rect(lv_event_get_draw_ctx(e), &d, &at);
    }
}

static void create_drops(lv_obj_t *page) {
    rain = box(page, 0, FALL_TOP, SCREEN_W, FALL_BOTTOM - FALL_TOP + 16);
    lv_obj_add_event_cb(rain, draw_drops, LV_EVENT_DRAW_MAIN, nullptr);
    show(rain, false);
}

static void update_drops(Brain &b) {
    const Feeling f = b.mood.now();
    const bool snow = f == Feeling::Cold || (b.mood.forced() < 0 && b.weather.current().sky == Sky::Snow);
    const bool fresh = b.weather.has_now() && !b.weather.stale(b.now());
    const bool on = f == Feeling::Cold || f == Feeling::Wet ||
                    (b.mood.forced() < 0 && fresh && (snow || b.weather.current().sky == Sky::Rain));
    static uint32_t last = 0;
    static int kind = -1;
    if (kind != (on ? 1 + snow : 0)) {
        kind = on ? 1 + snow : 0;
        snowing = snow;
        for (int i = 0; i < DROPS; i++)
            drops[i] = {(int)lv_rand(8, weather_way_rain_edge()), i < PAIRS ? (int)lv_rand(FALL_TOP, FALL_BOTTOM) : drops[i - PAIRS].y};
        show(rain, on);
        lv_obj_invalidate(rain);
    }
    if (!on || lv_tick_elaps(last) < 50) return;
    last = lv_tick_get();
    const bool seen = lv_obj_is_visible(rain);
    lv_area_t page;
    lv_obj_get_coords(rain, &page);
    auto redraw = [&](int x, int from, int to) {
        const lv_area_t at = {(lv_coord_t)(page.x1 + x), (lv_coord_t)(page.y1 + from - FALL_TOP),
                              (lv_coord_t)(page.x1 + x + (snow ? 3 : 1)), (lv_coord_t)(page.y1 + to - FALL_TOP + (snow ? 3 : 9))};
        if (seen) _lv_inv_area(lv_obj_get_disp(rain), &at);  // exactly this. lv_obj_invalidate_area adds the five rows
    };
    for (int i = 0; i < DROPS; i++) {
        const int pair = i % PAIRS, was = drops[i].y;
        drops[i].y += snow ? 2 + pair % 2 : 12 + pair % 3 * 2;
        if (drops[i].y <= FALL_BOTTOM) { redraw(drops[i].x, was, drops[i].y); continue; }
        redraw(drops[i].x, was, was);
        drops[i] = {(int)lv_rand(8, weather_way_rain_edge()), FALL_TOP};
        redraw(drops[i].x, FALL_TOP, FALL_TOP);
    }
}

static void create_alarm(Brain &b, lv_obj_t *page) {
    corner(label(page, "v CLOCK", COLOR_PINK), true, 0);
    hour12 = b.alarm.hour % 12 ? b.alarm.hour % 12 : 12;
    pm = b.alarm.hour >= 12;

    auto changed = [&b] {
        b.alarm.hour = hour12 % 12 + (pm ? 12 : 0);
        lv_label_set_text(lv_obj_get_child(ampm_tile, 0), pm ? "PM" : "AM");
        b.alarm_changed();
    };
    const int x = 56, y = 36, gap = 40, minute_x = x + Wheel::W + gap;
    hour_wheel.create(page, "HOUR", x, y, &hour12, 1, 12, changed);
    minute_wheel.create(page, "MIN", minute_x, y, &b.alarm.minute, 0, 59, changed);
    pulse(picture(page, digit_sprite(':'), x + Wheel::W + (gap - 21) / 2, y + 48));
    ampm_tile = button(page, "AM", minute_x + Wheel::W + 20, y + 56, 76, 80, Fill::Bronze,
                       [changed] { pm = !pm; changed(); });
    lv_label_set_text(lv_obj_get_child(ampm_tile, 0), pm ? "PM" : "AM");
    toggle = button(page, "Off", 72, 250, 336, 52, Fill::Bronze, [&b] {
        b.alarm.on = !b.alarm.on;
        b.alarm_changed();
    });
}

static void create(Brain &b, lv_obj_t *page, lv_obj_t *upper) {
    create_drops(page);
    weather_way_create(b, page);
    left_scene[0] = picture(page, &cloud_small_sprite, 24, 262);
    visitor_cloud = picture(page, &cloud_mid_sprite, VISITOR_X + 6, 256);
    show(visitor_cloud, false);
    picture(page, &cloud_small_sprite, 386, 256);
    picture(page, &cloud_big_sprite, 122, 244);

    const int cx = SCREEN_W / 2 - 17;  // leaves room for AM/PM
    digits.create(page, cx, 38, "--:--");
    ampm = label(page, " \n ", COLOR_GOLD, true);
    lv_obj_set_style_text_line_space(ampm, 4, 0);
    lv_obj_set_pos(ampm, cx + digits.width() / 2 + 10, 38 + DIGITS_H - 52);

    left_scene[1] = picture(page, &star_sprite, 118, 212);
    bob(left_scene[1], 212);
    bob(right_star = picture(page, &star_sprite, 330, 212), 212);
    kirby.create(page, HOME_X, KIRBY_Y, true, [&b] { b.pet(); if (b.pal.link.pairing().ready()) b.say_hi(); });
    visitor.create(page, VISITOR_X, KIRBY_Y, true);
    visitor.feel(Feeling::Happy);
    snore = label(page, "Z Z", COLOR_CREAM);
    lv_obj_set_pos(snore, HOME_X + KIRBY_SIZE + 4, KIRBY_Y + 8);
    pulse(snore);
    visitor.visible(false);
    room_name(page, 0, "CLOCK");

    date = label(page, "", COLOR_CREAM);
    armed = label(page, "", COLOR_GOLD);
    status = label(page, "", COLOR_CREAM);
    corner(date, false, 0);
    lv_obj_align(armed, LV_ALIGN_TOP_MID, 24, 10);
    lv_obj_align(status, LV_ALIGN_TOP_RIGHT, -MARGIN, 297);
    corner(label(page, "^ ALARM", COLOR_PINK), true, 0);

    badge = new_badge(b, page);
    weather_way_card(b, page);
    create_alarm(b, upper);
}

static void update(Brain &b) {
    const ClockText t = clock_text(b);
    digits.set(t.time);
    set_text(ampm, t.ampm);
    set_text(date, t.date);
    set_text(armed, b.alarm.on ? alarm_text(b.alarm) : "");
    std::string line = b.clock_status();
    if (line.empty()) line = b.pal.delivery(b.now());
    const Match &m = b.pal.match;
    if (line.empty() && m.started() && !m.board.over() && m.my_turn()) line = "YOUR TURN";
    set_text(status, line);
    update_badge(b, badge);

    const Feeling feeling = b.mood.now();
    static Feeling felt = Feeling::Calm;
    if (feeling == Feeling::Excited && felt != feeling && b.display() == DisplayMode::Awake && b.ringing() == Ringing::No)
        sound_play(Sfx::Cheer);  // someone is back at last
    felt = feeling;
    kirby.feel(feeling);
    update_drops(b);
    show(right_star, weather_way_update(b));  // it shines when nothing is on its way

    // Kirby leaves to the right and arrives from the left, as if the other
    // clock were just next door.
    static bool away = false, visited = false;
    if (away != b.pal.kirby_away()) {
        away = !away;
        away ? kirby.travel(HOME_X, SCREEN_W) : kirby.travel(SCREEN_W, HOME_X);
    }
    if (visited != b.pal.visitor()) {
        visited = !visited;
        visited ? visitor.travel(-KIRBY_SIZE, VISITOR_X) : visitor.travel(VISITOR_X, -KIRBY_SIZE);
        show(visitor_cloud, visited);
        for (lv_obj_t *o : left_scene) show(o, !visited);
    }
    if (away && !kirby.travelling()) kirby.visible(false);
    show(snore, feeling == Feeling::Sleepy && !away);
    if (!visited && !visitor.travelling()) visitor.visible(false);

    static int shown = -1;
    if (shown != b.alarm.on) {
        shown = b.alarm.on;
        button_set(toggle, b.alarm.on ? "Armed" : "Off", b.alarm.on ? Fill::Pink : Fill::Bronze);
    }
}

const Page clock_page = {create, update};
