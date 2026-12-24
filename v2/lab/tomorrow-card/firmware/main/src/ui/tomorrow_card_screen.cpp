#include "tomorrow_card_screen.h"
#include "../audio/sound.h"
#include "../core/dates.h"
#include "../core/tomorrow_card.h"
#include "pages.h"

using Did = TomorrowCard::Did;

static Brain *brain;
static bool silent = false;  // no clicks at night. This gets used beside a bed
static TomorrowWords words;
static lv_obj_t *small_card, *small_day, *small_time, *alarm_line_label, *alarm_key;

static TomorrowCard &card() { return *(TomorrowCard *)brain->features.find("card"); }
static void open_card() { more_show("card"); }

static lv_obj_t *key(lv_obj_t *parent, const char *text, int x, int y, int w, int h, Fill fill, std::function<void()> tapped) {
    lv_obj_t *b = button(parent, text, x, y, w, h, fill, std::move(tapped), false, &silent);
    lv_obj_t *l = lv_obj_get_child(b, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(l, 4, 0);
    return b;
}

static lv_obj_t *centred(lv_obj_t *parent, int y, lv_color_t color, bool large = false) {
    lv_obj_t *l = label(parent, "", color, large);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

// ---- On the clock page and the alarm page ----

const TomorrowWords &tomorrow_words() { return words; }

void tomorrow_on_clock_page(lv_obj_t *page) {
    small_card = key(page, "", 8, 196, 144, 66, Fill::Gold, open_card);
    lv_obj_set_style_bg_color(small_card, COLOR_CREAM, 0);
    small_day = label(small_card, "", COLOR_INK);
    small_time = label(small_card, "", COLOR_INK);
    lv_obj_align(small_day, LV_ALIGN_TOP_MID, 0, 11);
    lv_obj_align(small_time, LV_ALIGN_TOP_MID, 0, 35);
    show(small_card, false);
}

void tomorrow_on_alarm_page(lv_obj_t *page) {
    alarm_line_label = centred(page, 233, COLOR_CREAM);
    alarm_key = key(page, "Tomorrow", 248, 254, 176, 52, Fill::Gold, open_card);
}

bool tomorrow_card_out(bool room) {
    const bool out = room && !brain->features.off() && card_out(*brain);
    show(small_card, out);
    return out;
}

void tomorrow_update(Brain &b) {
    static uint32_t last = 0;
    if (brain && lv_tick_elaps(last) < 250) return;
    brain = &b;
    last = lv_tick_get();
    silent = b.quiet();
    words = {alarm_corner(b), alarm_line(b), alarm_night(b)};
    set_text(alarm_line_label, words.line);
    show(alarm_key, !b.features.off());
    if (const int64_t utc = b.utc()) {
        const int day = b.alarm.coming(utc);
        set_text(small_day, card_day(day, utc));
        set_text(small_time, card_time(b.alarm.at(day)));
    }
}

// ---- The card itself ----

enum class View { Card, Pick, Week, Share };

static constexpr int COL = 146, GAP = 8, ROW_1 = 190, ROW_2 = 254;
static constexpr int col(int i) { return MARGIN + i * (COL + GAP); }

static lv_obj_t *stage;
static View view, next_view;
static bool rebuild = false, redraw = false;
static int day = 0;          // the morning the card is about, as last shown
static int weekday = -1;     // which one is being picked, or -1 for just the one morning
static int picked = 0;       // in minutes
static std::string said;     // an answer to the last tap, for a few seconds
static uint32_t said_at = 0;

static Digits digits;
static lv_obj_t *title, *big, *ampm, *line_1, *line_2, *foot;
static lv_obj_t *icon, *temps, *usual_key, *other_key, *off_key, *own_key, *every_key, *cells[7], *share_key;

static void go(View v) { next_view = v; rebuild = true; }
static void say(const std::string &s) { said = s; said_at = lv_tick_get(); redraw = true; }

static void answer(Did did, const std::string &ok = "") {
    say(did == Did::Ok ? ok : did == Did::NoTime ? "THE TIME ISN'T KNOWN YET" : did == Did::NewDay ? "THAT MORNING HAS PASSED"
        : did == Did::Gone ? "THAT TIME HAS GONE" : "COULDN'T SAVE. NOTHING CHANGED");
}
static void choose(int at) { answer(card().choose(brain->platform(), *brain, day, at)); }

static void show_time(int at) {
    show(digits.obj(), at >= 0);
    show(ampm, at >= 0);
    show(big, at < 0);
    if (at < 0) return;
    char s[8];
    const int h = at / 60;
    snprintf(s, sizeof s, "%02d:%02d", h % 12 ? h % 12 : 12, at % 60);
    digits.set(s);
    set_text(ampm, h >= 12 ? "P\nM" : "A\nM");
    lv_obj_set_x(ampm, SCREEN_W / 2 - 17 + digits.width() / 2 + 10);
}

static void time_area(int y) {
    digits = Digits();
    digits.create(stage, SCREEN_W / 2 - 17, y, "00:00");
    ampm = label(stage, " \n ", COLOR_GOLD, true);
    lv_obj_set_style_text_line_space(ampm, 4, 0);
    lv_obj_set_y(ampm, y + DIGITS_H - 52);
    big = label(stage, "No alarm", COLOR_GOLD, true);
    lv_obj_align(big, LV_ALIGN_TOP_MID, 0, y + 36);
}

static std::string full_title(int d, int64_t utc) { return card_day(d, utc) + ", " + weekday_name(weekday_of(d)); }

// "8 HR 20 MIN FROM NOW": the quickest way to notice AM where PM was meant.
static std::string from_now(int d, int at, int64_t utc) {
    const int64_t m = (Alarm::when(d, at) - utc + 59) / 60;
    if (m <= 0) return "THAT TIME HAS GONE";
    return (m >= 60 ? std::to_string(m / 60) + " HR " : "") + std::to_string(m % 60) + " MIN FROM NOW";
}

static void build_card() {
    corner(title = label(stage, "", COLOR_CREAM), false, 0);
    icon = picture(stage, weather_sprite(Sky::Clear, true), 16, 50);
    temps = label(stage, "", COLOR_CREAM);
    lv_obj_set_pos(temps, 10, 122);
    time_area(40);
    line_1 = centred(stage, 144, COLOR_CREAM);
    line_2 = centred(stage, 166, COLOR_CREAM);
    usual_key = key(stage, "", col(0), ROW_1, COL, 56, Fill::Bronze, [] { choose(Alarm::USUAL); });
    other_key = key(stage, "", col(1), ROW_1, COL, 56, Fill::Bronze, [] { choose(card().other(*brain, day)); });
    off_key = key(stage, "Day off\nNo alarm", col(2), ROW_1, COL, 56, Fill::Bronze, [] { choose(Alarm::NONE); });
    own_key = key(stage, "Own time", col(0), ROW_2, COL, 44, Fill::Bronze, [] {
        const int at = brain->alarm.at(day);
        picked = at == Alarm::NONE ? card().other(*brain, day) : at;
        weekday = -1;
        go(View::Pick);
    });
    key(stage, "Week", col(1), ROW_2, COL, 44, Fill::Bronze, [] { go(View::Week); });
    every_key = key(stage, "", col(2), ROW_2, COL, 44, Fill::Pink, [] {
        const int w = weekday_of(day);
        answer(card().every(brain->platform(), *brain, w, brain->alarm.at(day)), "FROM NOW ON");
    });
    foot = centred(stage, 302, COLOR_PINK);
}

static void show_weather(int64_t utc) {
    const int today = Alarm::today(utc);
    const Sky *sky = nullptr;
    std::string t;
    const std::vector<ForecastDay> days = brain->weather.days_after(today, 2);
    static Sky seen;
    for (const ForecastDay &f : days) if (f.day == day) { seen = f.sky; sky = &seen; t = std::to_string(f.hi_f) + "/" + std::to_string(f.lo_f); }
    if (!sky && day == today && brain->weather.has_now() && !brain->weather.stale(brain->now())) {
        seen = brain->weather.current().sky;
        sky = &seen;
        t = std::to_string(brain->weather.current().temp_f) + " F";
    }
    show(icon, sky);
    if (sky && lv_img_get_src(icon) != weather_sprite(*sky, true)) lv_img_set_src(icon, weather_sprite(*sky, true));
    set_text(temps, t);
}

static void show_card(int64_t utc) {
    const Alarm &a = brain->alarm;
    const bool known = utc != 0;
    for (lv_obj_t *o : {usual_key, other_key, own_key}) show(o, known);
    if (!known) {
        day = 0;
        set_text(title, "TOMORROW");
        show_time(a.on ? a.own_time() : Alarm::NONE);
        set_text(line_1, said.empty() ? "THE TIME ISN'T KNOWN YET" : said);
        set_text(line_2, a.on ? "YOUR USUAL ALARM STAYS ON" : "YOUR ALARM IS OFF");
        show(icon, false);
        show(off_key, false);
        show(every_key, false);
        set_text(temps, "");
        set_text(foot, "");
        return;
    }
    day = a.coming(utc);
    const int w = weekday_of(day), usual = a.usual(w), at = a.at(day), other = card().other(*brain, day);
    const bool changed = at != usual;
    set_text(title, full_title(day, utc));
    show_time(at);
    show_weather(utc);

    std::string one, two = at >= 0 ? from_now(day, at, utc) : "";
    if (changed) {
        one = "JUST ONCE";
        for (int next = day + 1; next <= day + 7; next++) {  // then the usual again
            const int t = a.usual(weekday_of(next));
            if (t < 0) continue;
            one += ". THEN " + std::string(weekday_name(weekday_of(next)), 3) + " " + card_time(t);
            break;
        }
    } else if (!a.on) {
        one = "YOUR ALARM IS OFF";
        two = "PICK A TIME FOR JUST ONCE";
    } else {
        one = a.week[w] == Alarm::USUAL ? "YOUR USUAL TIME" : std::string("AS EVERY ") + weekday_name(w);
        if (at < 0) one = std::string("NO ALARM ON ") + weekday_name(w) + "S";
    }
    set_text(line_1, said.empty() ? one : said);
    set_text(line_2, two);

    auto tile = [&](lv_obj_t *o, const std::string &name, int t) {
        const bool gone = t >= 0 && Alarm::when(day, t) <= utc;
        button_set(o, (name + "\n" + (gone ? "GONE" : card_time(t))).c_str(), at == t ? Fill::Pink : Fill::Bronze);
    };
    static std::string drawn;
    const std::string now = std::to_string(usual) + " " + std::to_string(other) + " " + std::to_string(at) + " " + std::to_string(utc / 60);
    if (now != drawn || redraw) {
        drawn = now;
        tile(usual_key, "USUAL", usual);
        tile(other_key, usual < 0 ? "RING AT" : other > usual ? "LATER" : "EARLIER", other);
        button_set(off_key, "DAY OFF\nNO ALARM", at < 0 && usual >= 0 ? Fill::Pink : Fill::Bronze);
        button_set(every_key, ("EVERY\n" + std::string(weekday_name(w))).c_str(), Fill::Gold);
    }
    show(off_key, usual >= 0);  // otherwise the usual already is a day off
    show(every_key, changed && a.on);
    const std::string theirs = card().theirs(*brain);
    set_text(foot, theirs.empty() && card().sharing() ? "THEY CAN SEE THIS TIME" : theirs);
}

// ---- A time of your own, for one morning or for a weekday ----

static void step(lv_event_t *e) {
    const int by = (int)(intptr_t)lv_event_get_user_data(e);
    picked = (picked + by + 24 * 60) % (24 * 60);
    if (!silent) sound_play(Sfx::Change);
    said.clear();
    redraw = true;
}

static void build_pick() {
    corner(title = label(stage, "", COLOR_CREAM), false, 0);
    time_area(46);
    line_1 = centred(stage, 158, COLOR_CREAM);
    static const struct { const char *name; int by; } steps[] = {{"-1 HR", -60}, {"-5", -5}, {"+5", 5}, {"+1 HR", 60}};
    const int w = 108;
    for (int i = 0; i < 4; i++) {
        static const bool always = true;  // the steps have their own sound
        lv_obj_t *b = button(stage, steps[i].name, MARGIN + i * (w + GAP), ROW_1, w, 56, Fill::Bronze, [] {}, false, &always);
        for (lv_event_code_t code : {LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED, LV_EVENT_LONG_PRESSED_REPEAT})
            lv_obj_add_event_cb(b, step, code, (void *)(intptr_t)steps[i].by);
    }
    // Keep sits where a second, accidental tap on what opened this can't reach it.
    key(stage, "Cancel", MARGIN, ROW_2, w, 44, Fill::Bronze, [] { go(weekday < 0 ? View::Card : View::Week); });
    auto keep = [](int at) {
        const Did did = weekday < 0 ? card().choose(brain->platform(), *brain, day, at) : card().every(brain->platform(), *brain, weekday, at);
        answer(did);
        if (did == Did::Ok || did == Did::NewDay) go(weekday < 0 ? View::Card : View::Week);
    };
    key(stage, "Keep", MARGIN + w + GAP, ROW_2, w, 44, Fill::Pink, [keep] { keep(picked); });
    if (weekday >= 0) {
        key(stage, "Off", MARGIN + 2 * (w + GAP), ROW_2, w, 44, Fill::Bronze, [keep] { keep(Alarm::NONE); });
        key(stage, "Usual", MARGIN + 3 * (w + GAP), ROW_2, w, 44, Fill::Bronze, [keep] { keep(Alarm::USUAL); });
    }
}

static void show_pick(int64_t utc) {
    set_text(title, weekday >= 0 ? std::string("EVERY ") + weekday_name(weekday) : day && utc ? full_title(day, utc) : "TOMORROW");
    show_time(picked);
    const std::string hint = weekday >= 0 ? "USUAL IS " + card_time(brain->alarm.own_time()) : day && utc ? from_now(day, picked, utc) : "THE TIME ISN'T KNOWN YET";
    set_text(line_1, said.empty() ? hint : said);
}

// ---- The usual week ----

static void build_week() {
    corner(label(stage, "YOUR USUAL WEEK", COLOR_CREAM), false, 0);
    for (int i = 0; i < 7; i++) {
        const int w = (i + 1) % 7;  // Monday first
        cells[w] = key(stage, "", col(i % 3), 50 + i / 3 * 62, COL, 54, Fill::Bronze, [w] {
            const int at = brain->alarm.week[w];
            weekday = w;
            picked = at < 0 ? brain->alarm.own_time() : at;
            go(View::Pick);
        });
    }
    if (brain->pal.link.pairing().ready())
        share_key = key(stage, "", col(1), 50 + 2 * 62, 2 * COL + GAP, 54, Fill::Bronze, [] { go(View::Share); });
    else share_key = nullptr;
    line_1 = centred(stage, 238, COLOR_CREAM);
    key(stage, "Done", col(1), 262, COL, 44, Fill::Pink, [] { go(View::Card); });
}

static void show_week() {
    const Alarm &a = brain->alarm;
    static std::string drawn;
    const std::string now = a.pack_week() + " " + std::to_string(a.own_time());
    if (now != drawn || redraw) {
        drawn = now;
        for (int w = 0; w < 7; w++) {
            const int at = a.week[w] == Alarm::USUAL ? a.own_time() : a.week[w];
            button_set(cells[w], (std::string(weekday_name(w), 3) + "\n" + card_time(at)).c_str(), a.week[w] == Alarm::USUAL ? Fill::Bronze : Fill::Gold);
        }
        if (share_key) button_set(share_key, card().sharing() ? "THEY SEE WHEN\nYOU'LL BE UP" : "TELL THEM WHEN\nYOU'LL BE UP?", card().sharing() ? Fill::Pink : Fill::Bronze);
    }
    set_text(line_1, !said.empty() ? said : a.on ? "TAP A DAY TO CHANGE IT" : "OFF UNTIL YOU ARM YOUR ALARM");
}

// ---- Sharing ----

static void build_share() {
    corner(label(stage, "WHEN YOU'LL BE UP", COLOR_CREAM), false, 0);
    lv_obj_t *l = label(stage,
        "THEIR CARD CAN SAY WHEN YOUR\nNEXT ALARM IS, SO THEY KNOW\nWHEN TO SAY GOOD MORNING.\n\n"
        "ONLY THE TIME, AFTER 8 PM.\nNEVER IF IT RANG, OR IF YOU\nGOT UP.", COLOR_CREAM);
    lv_obj_set_style_text_line_space(l, 6, 0);
    lv_obj_set_pos(l, MARGIN, 50);
    share_key = key(stage, "", col(0), ROW_2, 2 * COL + GAP, 48, Fill::Bronze, [] {
        const bool yes = !card().sharing();
        say(card().share(brain->platform(), yes) ? "" : "COULDN'T SAVE. STILL OFF");
    });
    key(stage, "Done", col(2), ROW_2, COL, 48, Fill::Bronze, [] { go(View::Week); });
    line_1 = centred(stage, 214, COLOR_GOLD);
}

static void show_share() {
    const bool on = card().sharing();
    if (redraw) button_set(share_key, on ? "STOP TELLING THEM" : "TELL THEM", on ? Fill::Bronze : Fill::Pink);
    set_text(line_1, !said.empty() ? said : on ? "ON. STOP WHENEVER YOU LIKE." : "OFF. THEY SEE NOTHING.");
}

// ---- Putting it together ----

static void build() {
    lv_obj_clean(stage);
    view = next_view;
    rebuild = false;
    redraw = true;
    if (view == View::Card) build_card();
    if (view == View::Pick) build_pick();
    if (view == View::Week) build_week();
    if (view == View::Share) build_share();
}

static void refresh() {
    if (!said.empty() && lv_tick_elaps(said_at) > 3500) said.clear();
    const int64_t utc = brain->utc();
    if (view == View::Card) show_card(utc);
    if (view == View::Pick) show_pick(utc);
    if (view == View::Week) show_week();
    if (view == View::Share) show_share();
    redraw = false;
}

static void create(Brain &b, lv_obj_t *page) {
    brain = &b;
    silent = b.quiet();
    stage = box(page, 0, 0, SCREEN_W, SCREEN_H);
    said.clear();
    next_view = View::Card;
    build();
}

static void update(Brain &) {
    static uint32_t last = 0;
    if (rebuild) build();
    if (!redraw && lv_tick_elaps(last) < 250) return;
    last = lv_tick_get();
    refresh();
}

static void close(Brain &) { stage = nullptr; }

const FeatureScreen tomorrow_card_screen = {"card", "Tomorrow", create, update, close};
