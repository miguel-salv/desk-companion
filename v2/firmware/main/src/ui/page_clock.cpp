#include "../audio/sound.h"
#include "kirby.h"
#include "pages.h"

static lv_obj_t *date, *alarm_nav, *ampm, *status, *toggle, *ampm_tile;
static Digits digits;
static lv_obj_t *badge, *visitor_cloud, *left_scene[2], *snore;
static Kirby kirby, visitor;
static constexpr int HOME_X = (SCREEN_W - KIRBY_SIZE) / 2, VISITOR_X = 24, KIRBY_Y = 138, DIGITS_Y = 40;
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
    snprintf(time, sizeof time, "%d:%02d", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
    snprintf(day, sizeof day, "%s %s %d", days[t.tm_wday], months[t.tm_mon], t.tm_mday);
    return {time, t.tm_hour >= 12 ? "P\nM" : "A\nM", day};
}

std::string alarm_text(const Alarm &a) {
    char s[16];
    snprintf(s, sizeof s, "%d:%02d %s", a.hour % 12 ? a.hour % 12 : 12, a.minute, a.hour >= 12 ? "PM" : "AM");
    return s;
}

std::string timer_text(Brain &b) {
    if (!b.timer.running()) return "";
    const int left = (int)((b.timer.left(b.now()) + 999) / 1000);
    char s[16];
    snprintf(s, sizeof s, "TIMER %d:%02d", left / 60, left % 60);
    return s;
}

lv_obj_t *stacked_ampm(lv_obj_t *parent) {
    lv_obj_t *l = label(parent, " \n ", COLOR_GOLD, true);
    lv_obj_set_style_text_line_space(l, 4, 0);
    return l;
}

void place_time(Digits &d, lv_obj_t *ampm, const std::string &time, const std::string &half, int y) {
    const bool has_half = half != " \n ";
    d.set(time);
    d.centre(SCREEN_W / 2 - (has_half ? 17 : 0));
    set_text(ampm, half);
    lv_obj_set_pos(ampm, SCREEN_W / 2 - 17 + d.width() / 2 + 10, y + DIGITS_H - 52);
}

void clock_page_hello() { kirby.wave(); }

// ---- Rain and snow, falling behind the clouds ----

// One object draws every drop. As objects of their own, LVGL would redraw five
// extra rows above and below each, twice, which costs more than the drops do.
static constexpr int DROPS = 11, FALL_TOP = 136, FALL_BOTTOM = 262;
// They fall in pairs, level with each other but apart, so fewer rows change.
static constexpr int PAIRS = (DROPS + 1) / 2;
static struct { int x, y; } drops[DROPS];
static lv_obj_t *sky_falling;
static bool snowing = false;

static int drop_w() { return snowing ? 4 : 2; }
static int drop_h() { return snowing ? 4 : 10; }
static int drop_x() { return (int)lv_rand(8, SCREEN_W - 8); }

// Where a drop at x is on the screen, or all it touched on its way down.
static lv_area_t drop_area(int x, int from, int to) {
    lv_area_t a;
    lv_obj_get_coords(sky_falling, &a);
    a.x1 += x;
    a.y1 += from - FALL_TOP;
    a.x2 = a.x1 + drop_w() - 1;
    a.y2 = a.y1 + to - from + drop_h() - 1;
    return a;
}

static void create_drops(lv_obj_t *page) {
    sky_falling = box(page, 0, FALL_TOP, SCREEN_W, FALL_BOTTOM - FALL_TOP + 10);
    lv_obj_add_event_cb(sky_falling, [](lv_event_t *e) {
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.bg_color = snowing ? COLOR_CREAM : lv_color_make(140, 170, 232);
        for (const auto &o : drops) {
            const lv_area_t a = drop_area(o.x, o.y, o.y);
            lv_draw_rect(lv_event_get_draw_ctx(e), &d, &a);
        }
    }, LV_EVENT_DRAW_MAIN, nullptr);
    show(sky_falling, false);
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
            drops[i] = {drop_x(), i < PAIRS ? (int)lv_rand(FALL_TOP, FALL_BOTTOM) : drops[i - PAIRS].y};
        show(sky_falling, on);
        lv_obj_invalidate(sky_falling);
    }
    if (!on || lv_tick_elaps(last) < 50) return;
    last = lv_tick_get();
    const bool seen = lv_obj_is_visible(sky_falling);
    auto redraw = [&](int x, int from, int to) {
        const lv_area_t a = drop_area(x, from, to);
        if (seen) _lv_inv_area(lv_obj_get_disp(sky_falling), &a);  // exactly this. lv_obj_invalidate_area adds the five rows
    };
    for (int i = 0; i < DROPS; i++) {
        const int pair = i % PAIRS, was = drops[i].y;
        drops[i].y += snow ? 2 + pair % 2 : 12 + pair % 3 * 2;
        if (drops[i].y <= FALL_BOTTOM) { redraw(drops[i].x, was, drops[i].y); continue; }
        redraw(drops[i].x, was, was);
        drops[i] = {drop_x(), FALL_TOP};
        redraw(drops[i].x, FALL_TOP, FALL_TOP);
    }
}

static constexpr int SIDE_H = (Wheel::H - BUTTON_GAP) / 2;

static void create_alarm(Brain &b, lv_obj_t *page) {
    nav(page, "CLOCK", false);
    corner(label(page, "ALARM", COLOR_CREAM, true), false, 0);
    hour12 = b.alarm.hour % 12 ? b.alarm.hour % 12 : 12;
    pm = b.alarm.hour >= 12;

    auto changed = [&b] {
        b.alarm.hour = hour12 % 12 + (pm ? 12 : 0);
        lv_label_set_text(lv_obj_get_child(ampm_tile, 0), pm ? "PM" : "AM");
        b.alarm_changed();
    };
    const int x = MARGIN, y = WHEELS_Y, gap = WHEEL_GAP, minute_x = x + Wheel::W + gap;
    hour_wheel.create(page, "HOUR", x, y, &hour12, 1, 12, changed);
    minute_wheel.create(page, "MIN", minute_x, y, &b.alarm.minute, 0, 59, changed);
    picture(page, digit_sprite(':'), x + Wheel::W + (gap - 21) / 2, y + Wheel::DIGITS_Y);
    ampm_tile = button(page, "AM", SIDE_X, WHEELS_Y, SIDE_W, SIDE_H, Fill::Bronze, [changed] { pm = !pm; changed(); });
    lv_label_set_text(lv_obj_get_child(ampm_tile, 0), pm ? "PM" : "AM");
    toggle = button(page, "", SIDE_X, WHEELS_Y + SIDE_H + BUTTON_GAP, SIDE_W, SIDE_H, Fill::Bronze, [&b] {
        b.alarm.on = !b.alarm.on;
        b.alarm_switched();
    });
}

static void create(Brain &b, lv_obj_t *page, lv_obj_t *upper) {
    create_drops(page);
    left_scene[0] = picture(page, &cloud_small_sprite, 24, 252);
    visitor_cloud = picture(page, &cloud_mid_sprite, VISITOR_X + 6, 246);
    show(visitor_cloud, false);
    picture(page, &cloud_small_sprite, 386, 246);
    picture(page, &cloud_big_sprite, 122, 231);

    digits.create(page, SCREEN_W / 2, DIGITS_Y, "--:--");
    ampm = stacked_ampm(page);

    left_scene[1] = picture(page, &star_sprite, 118, 212);
    bob(left_scene[1], 212);
    bob(picture(page, &star_sprite, 330, 212), 212);
    kirby.create(page, HOME_X, KIRBY_Y, true, [&b] { b.pet(); if (b.pal.link.pairing().ready()) b.say_hi(); });
    visitor.create(page, VISITOR_X, KIRBY_Y, true);
    visitor.feel(Feeling::Happy);
    snore = label(page, "Z Z", COLOR_CREAM);
    lv_obj_set_pos(snore, HOME_X + KIRBY_SIZE + 4, KIRBY_Y + 8);
    pulse(snore);
    visitor.visible(false);
    room_name(page, 0, "CLOCK");

    date = label(page, "", COLOR_CREAM, true);
    status = label(page, "", COLOR_CREAM, true);
    corner(date, false, 0);
    to_right(status, 290);
    alarm_nav = nav(page, "ALARM", true);

    badge = new_badge(b, page);
    create_alarm(b, upper);
}

static void update(Brain &b) {
    const ClockText t = clock_text(b);
    place_time(digits, ampm, t.time, t.ampm, DIGITS_Y);
    nav_set(alarm_nav, b.alarm.on ? alarm_text(b.alarm) : "ALARM", b.alarm.on);
    // Without the time there is no date either, so that spot says why.
    const bool known = b.clock.known();
    set_text(date, known ? t.date : b.clock_status());
    std::string line = timer_text(b);
    set_color(status, line.empty() ? COLOR_CREAM : COLOR_GOLD);
    if (line.empty() && known) line = b.clock_status();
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
    show(left_scene[1], !visited && feeling != Feeling::Lonely);  // he sits where the star was
    show(snore, feeling == Feeling::Sleepy && !away);
    if (!visited && !visitor.travelling()) visitor.visible(false);

    static int shown = -1;
    if (shown != b.alarm.on) {
        shown = b.alarm.on;
        button_set(toggle, b.alarm.on ? "Alarm\non" : "Alarm\noff", b.alarm.on ? Fill::Pink : Fill::Bronze);
    }
}

const Page clock_page = {create, update};
