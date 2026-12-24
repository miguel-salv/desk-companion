// Next Time's own screen. A card for each date, with Kirby on a path to a big
// star, and three short steps for picking a date: what, which day, what time.
#include <vector>
#include "../audio/sound.h"
#include "../core/dates.h"
#include "../core/next_time.h"
#include "kirby.h"
#include "more.h"
#include "next_time_glance.h"
#include "pages.h"

using Mode = NextCard::Mode;
using Left = NextTime::Left;

enum class Step { Card, What, Day, Time, Options };

static constexpr lv_coord_t STAGE_H = SCREEN_H;
static constexpr int PATH_Y = 262, PATH_FROM = 60, PATH_TO = 372, STAR_X = 426, STAR_Y = 216;
static constexpr int KIRBY_FROM = 0, KIRBY_TO = 276, KIRBY_Y = 146;

static Brain *brain;
static lv_obj_t *page_, *stage, *back;
static Kirby kirby;
static bool has_kirby = false;
static Step step, next_step;
static bool rebuild = false, sure = false;
static std::string drawn;     // everything on the card, so it's only built again when something changed
static uint32_t looked = 0, waved = 0;

static std::vector<NextCard> cards;
static NextCard card;         // the one on the screen
static bool any = false;
static int arrived_from = 0;  // how far along Kirby was when last drawn, 0 to 1000

static struct {               // the date being picked
    bool shared = true;
    NextKind kind = NextKind::Call;
    NextPlan was;             // what it changes, if anything
    int day = 0, minute = 0, week = 0;  // day 0: none picked yet
} draft;

static NextTime &nt() { return *(NextTime *)brain->features.find("next"); }
static bool paired() { return brain->pal.link.pairing().ready(); }
static int today() { return nt().ours().day(brain->utc()); }

static void go(Step to) { next_step = to; rebuild = true; }

// ---- Small shared pieces ----

static lv_obj_t *text(const std::string &s, int x, int y, lv_color_t color, bool large = false) {
    lv_obj_t *l = label(stage, s.c_str(), color, large);
    lv_obj_set_pos(l, x, y);
    return l;
}
static lv_obj_t *centred(const std::string &s, int y, lv_color_t color, bool large = false) {
    lv_obj_t *l = label(stage, s.c_str(), color, large);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}
static lv_obj_t *key(const char *s, int x, int y, int w, int h, Fill fill, std::function<void()> tapped, bool large = false) {
    return button(stage, s, x, y, w, h, fill, std::move(tapped), large);
}
static void add_kirby(int x, int y) {
    kirby.create(stage, x, y, false);
    has_kirby = true;
}

static void fill_rect(lv_draw_ctx_t *ctx, int x, int y, int w, int h, lv_color_t color, lv_opa_t opa = LV_OPA_COVER) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = color;
    d.bg_opa = opa;
    const lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
    lv_draw_rect(ctx, &d, &a);
}
static void draw_star(lv_draw_ctx_t *ctx, int cx, int cy, int times) {
    lv_draw_img_dsc_t d;
    lv_draw_img_dsc_init(&d);
    const int w = star_sprite.header.w, h = star_sprite.header.h;
    d.zoom = (uint16_t)(LV_IMG_ZOOM_NONE * times);
    d.antialias = 0;
    d.pivot = {(lv_coord_t)(w / 2), (lv_coord_t)(h / 2)};
    const lv_area_t a = {(lv_coord_t)(cx - w / 2), (lv_coord_t)(cy - h / 2), (lv_coord_t)(cx - w / 2 + w - 1), (lv_coord_t)(cy - h / 2 + h - 1)};
    lv_draw_img(ctx, &d, &a, &star_sprite);
}

// ---- Choosing which date the draft is about ----

static void start_draft(bool shared, NextKind kind, const NextPlan &was) {
    draft.shared = shared && paired();
    draft.kind = kind;
    draft.was = was;
    draft.week = 0;
    const NextZone &z = nt().ours();
    const int now = today(), day = !was ? 0 : was.all_day ? (int)was.at : z.day(was.at);
    draft.day = day >= now ? day : next_is_timed(kind) ? now : 0;  // most calls are today, so that is ready picked
    draft.minute = was && !was.all_day && day >= now ? z.minute(was.at) : -1;  // -1: guess once the day is known
    const int sunday = now - weekday_of(now);
    if (draft.day) draft.week = LV_MAX(0, (draft.day - sunday) / 7 - 1);
    go(Step::Day);
}

static void finish(bool all_day) {
    const NextPlan p = {all_day, all_day ? draft.day : nt().ours().utc(draft.day, draft.minute), 0};
    if (!nt().set(brain->platform(), *brain, draft.shared, draft.kind, p)) return;  // it says why
    card = {};
    card.shared = draft.shared;
    card.kind = draft.kind;
    any = true;
    go(Step::Card);
}

// ---- The card ----

// Everything that could change on it, worked out before drawing any of it.
struct View {
    enum Form { Empty, Path, Side } form = Empty;
    std::string corner, status, digits, unit, big, foot[2];
    std::vector<std::pair<std::string, lv_color_t>> lines;
    int walked = 0, dots = 0, at = 0, of = 0;
    bool party = false, no_time = false, stacked = false;
    std::string all() const {
        std::string s = std::to_string(form) + corner + "|" + status + "|" + digits + "|" + unit + "|" + big + "|" + foot[0] + "|" + foot[1];
        for (auto &l : lines) s += "|" + l.first;
        return s + "|" + std::to_string(walked) + " " + std::to_string(at) + " " + std::to_string(of) + " " + std::to_string(party) + std::to_string(no_time);
    }
};
static View view;

static std::string date_of(const NextPlan &p) { return next_day_name(p.all_day ? (int)p.at : nt().ours().day(p.at)); }

// Their time for it, "1:00 AM SAT", or "" if it's the same as ours or not known.
static std::string their_time(const NextPlan &p) {
    const NextZone &z = nt().theirs(), &us = nt().ours();
    if (p.all_day || !z.known() || z.offset(p.at) == us.offset(p.at)) return "";
    std::string s = next_clock_name(z.minute(p.at));
    if (z.day(p.at) != us.day(p.at)) s += " " + next_day_name(z.day(p.at)).substr(0, 3);
    return s;
}

static std::string in_days(const NextPlan &p, int64_t utc) {
    const int d = nt().days_to(p, utc);
    return d <= 0 ? "TODAY" : d == 1 ? "TOMORROW" : "IN " + std::to_string(d) + " DAYS";
}

static void look() {
    const int64_t utc = brain->utc();
    cards = nt().cards(utc);
    View v;
    v.no_time = !utc;
    v.of = (int)cards.size();
    size_t at = 0;
    for (size_t i = 0; any && i < cards.size(); i++) if (cards[i].kind == card.kind && cards[i].shared == card.shared) at = i;
    any = !cards.empty();
    if (!any) { view = v; return; }
    card = cards[at];
    v.at = (int)at + 1;
    const NextPlan &p = card.plan;
    const std::string name = next_name(card.kind), theirs = card.shared ? their_time(p) : "";
    v.corner = name + "  " + date_of(p);
    if (card.mode == Mode::Ahead || card.mode == Mode::Now) {
        v.form = View::Path;
        v.party = card.mode == Mode::Now;
        v.walked = nt().walked(p, utc);
        const int total = (p.all_day ? (int)p.at : nt().ours().day(p.at)) - nt().ours().day(p.made);
        v.dots = total >= 2 ? LV_MIN(total, 26) : 12;
        if (card.shared && card.on_way) v.status = "NOT SENT YET";
        else if (!card.shared) v.status = "JUST YOU";
        else if (card.kind == NextKind::Call && !p.all_day && !card.chime && card.mode == Mode::Ahead && utc && nt().days_to(p, utc) <= 1) v.status = "NO CHIME";
        if (!utc) v.big = "SETTING TIME";
        else {
            const Left l = nt().left(p, utc);
            if (l.form == Left::Days) { v.digits = std::to_string(l.value); v.unit = l.value == 1 ? "DAY" : "DAYS"; }
            else if (l.form == Left::Minutes) { v.digits = std::to_string(l.value); v.unit = "MIN"; }
            else if (l.form == Left::Clock) {
                char s[8];
                snprintf(s, sizeof s, "%02d:%02d", l.value / 60 % 12 ? l.value / 60 % 12 : 12, l.value % 60);
                v.digits = s;
                v.unit = l.value >= 720 ? "P\nM" : "A\nM";
                v.stacked = true;
            } else v.big = l.form == Left::Today ? "TODAY!" : "IT'S TIME!";
        }
        if (!p.all_day) {
            const std::string ours = next_clock_name(nt().ours().minute(p.at));
            if (!theirs.empty()) { v.foot[0] = "YOU " + ours; v.foot[1] = "THEM " + theirs; }
            else v.foot[0] = card.shared && nt().theirs().known() ? ours + " FOR BOTH" : "AT " + ours;
        } else if (card.shared && utc && nt().theirs().known()) {
            // Around midnight one of you can be a day nearer than the other.
            const int them = nt().days_to(p, utc, nt().theirs());
            if (them != nt().days_to(p, utc) && them >= 0)
                v.foot[0] = them == 0 ? "TODAY FOR THEM" : "THEM: " + std::to_string(them) + (them == 1 ? " DAY" : " DAYS");
        }
    } else {
        v.form = View::Side;
        v.corner = "";
        auto add = [&](const std::string &s, lv_color_t c) { if (!s.empty()) v.lines.push_back({s, c}); };
        const std::string ours = p.all_day ? "" : next_clock_name(nt().ours().minute(p.at));
        v.big = name;
        switch (card.mode) {
            case Mode::Ask: case Mode::Asked:
                v.corner = card.mode == Mode::Ask ? "THEY'RE ASKING" : card.on_way ? "NOT SENT YET" : "WAITING FOR A YES";
                v.big += "?";
                add(date_of(p) + (ours.empty() ? "" : " " + ours), COLOR_CREAM);
                add(theirs.empty() ? "" : "THEM " + theirs, COLOR_CREAM);
                if (utc) add(in_days(p, utc), COLOR_GOLD);
                if (card.instead_of) {
                    const NextPlan &o = card.instead_of;
                    const bool same_day = date_of(o) == date_of(p);
                    add("INSTEAD OF " + (same_day && !o.all_day ? next_clock_name(nt().ours().minute(o.at)) : date_of(o).substr(4)), COLOR_PINK);
                } else if (card.clash) add("YOU BOTH ASKED", COLOR_PINK);
                break;
            case Mode::Passed:
                v.corner = "NOBODY SAID YES YET";
                add(date_of(p) + (ours.empty() ? "" : " " + ours), COLOR_CREAM);
                add("THE TIME HAS PASSED", COLOR_CREAM);
                break;
            case Mode::Off:
                v.corner = card.declined ? "NOT THIS TIME" : "OFF FOR NOW";
                add(date_of(p) + (ours.empty() ? "" : " " + ours), COLOR_CREAM);
                add(card.declined ? "THAT DAY WON'T WORK" : "THEY CALLED IT OFF", COLOR_CREAM);
                break;
            default:
                v.corner = "THERE AND BACK";
                add(date_of(p), COLOR_CREAM);
                add(card.late ? "THE YES CAME LATE" : "HOPE IT WAS LOVELY", COLOR_CREAM);
                add("WHAT'S NEXT?", COLOR_GOLD);
        }
    }
    view = v;
}

static void draw_path(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target(e), &a);
    const int x = a.x1, y = a.y1, dots = view.dots ? view.dots : 14;
    for (int i = 0; i <= dots; i++) {
        const int part = i * 1000 / dots;
        const bool behind = view.form == View::Path && part <= view.walked;
        const int size = behind ? 8 : 6;
        fill_rect(ctx, x + PATH_FROM + (PATH_TO - PATH_FROM) * i / dots - size / 2, y + PATH_Y - size / 2, size, size,
                  behind ? COLOR_GOLD : COLOR_CREAM, behind ? LV_OPA_COVER : LV_OPA_50);
    }
    draw_star(ctx, x + STAR_X, y + STAR_Y, 3);
    if (!view.party) return;
    static const int16_t sky[][2] = {{42, 74}, {84, 60}, {128, 78}, {176, 58}, {232, 66}, {300, 60}, {352, 82}, {60, 118},
                                     {110, 140}, {168, 146}, {226, 156}, {282, 138}, {340, 126}, {30, 168}, {196, 196}, {436, 120}};
    for (auto &s : sky) draw_star(ctx, x + s[0], y + s[1], 1);
}

static void plus(int y, int h) {
    key("+", 416, y, 52, h, Fill::Pink, [] { go(Step::What); }, true);
}

static void build_card(bool arriving) {
    const View &v = view;
    if (!v.corner.empty()) corner(label(stage, v.corner.c_str(), COLOR_CREAM), false, 0);
    if (v.form != View::Side) {
        lv_obj_t *scene = box(stage, 0, 0, SCREEN_W, 272);
        lv_obj_add_event_cb(scene, draw_path, LV_EVENT_DRAW_MAIN, nullptr);
    }
    if (v.of > 1) {
        const std::string s = std::to_string(v.at) + "/" + std::to_string(v.of);
        key(s.c_str(), 400, 50, 72, 44, Fill::Bronze, [] {
            card = cards[view.at % cards.size()];
            arrived_from = -1;
            rebuild = true;
        });
    }
    if (v.form == View::Empty) {
        corner(label(stage, "NEXT TIME", COLOR_CREAM), false, 0);
        centred(v.no_time ? "SETTING THE TIME" : "THE STAR CAN WAIT", 68, COLOR_GOLD, true);
        centred(v.no_time ? "IT NEEDS THE DATE FIRST" : "PICK A DAY AND OFF HE GOES", 108, COLOR_CREAM);
        add_kirby(KIRBY_FROM, KIRBY_Y);
        if (!v.no_time) key("PICK A DAY", 130, 272, 220, 44, Fill::Pink, [] { go(Step::What); });
        return;
    }
    if (v.form == View::Path) {
        if (!v.status.empty()) corner(label(stage, v.status.c_str(), COLOR_PINK), false, 1);
        if (!v.digits.empty()) {
            const int unit = v.stacked ? 24 : (int)lv_txt_get_width(v.unit.c_str(), v.unit.size(), &phos_font_24, 0, 0);
            Digits d;
            d.create(stage, SCREEN_W / 2 - (unit + 10) / 2, 50, v.digits.c_str());
            lv_obj_t *u = text(v.unit, SCREEN_W / 2 - (unit + 10) / 2 + d.width() / 2 + 10, 50 + DIGITS_H - (v.stacked ? 52 : 26), COLOR_GOLD, true);
            lv_obj_set_style_text_line_space(u, 4, 0);
        } else centred(v.big, 92, COLOR_GOLD, true);
        const int to = KIRBY_FROM + (KIRBY_TO - KIRBY_FROM) * v.walked / 1000;
        add_kirby(to, KIRBY_Y);
        // He walks today's bit when you look in.
        if (arriving) {
            const int from = LV_MAX(KIRBY_FROM, arrived_from >= 0 && arrived_from < v.walked ? KIRBY_FROM + (KIRBY_TO - KIRBY_FROM) * arrived_from / 1000
                                                                                         : to - LV_MAX(18, (KIRBY_TO - KIRBY_FROM) / LV_MAX(v.dots, 1)));
            if (from < to) kirby.travel(from, to);
        }
        arrived_from = v.walked;
        text(v.foot[0], MARGIN, v.foot[1].empty() ? 286 : 276, COLOR_CREAM);
        text(v.foot[1], MARGIN, 298, COLOR_CREAM);
        key("CHANGE", 296, 272, 112, 44, Fill::Bronze, [] { go(Step::Options); });
        plus(272, 44);
        return;
    }

    add_kirby(14, 92);
    int y = 82;
    text(v.big, 160, y, COLOR_GOLD, true);
    y += 42;
    for (auto &l : v.lines) { text(l.first, 160, y, l.second); y += 28; }
    const NextCard c = card;  // what this person is looking at, even if it changes under their finger
    Platform &p = brain->platform();
    const int by = 262, bh = 50;
    switch (c.mode) {
        case Mode::Ask:
            key("YES", 12, by, 124, bh, Fill::Pink, [c, &p] { nt().yes(p, *brain, c); arrived_from = 0; }, true);
            key(c.plan.all_day ? "OTHER DAY" : "OTHER TIME", 144, by, 180, bh, Fill::Bronze, [c] { start_draft(true, c.kind, c.plan); });
            key(c.instead_of ? "KEEP IT" : "NOT NOW", 332, by, 136, bh, Fill::Bronze, [c, &p] { nt().no(p, *brain, c); });
            break;
        case Mode::Asked:
            key(c.plan.all_day ? "OTHER DAY" : "OTHER TIME", 12, by, 184, bh, Fill::Bronze, [c] { start_draft(true, c.kind, c.plan); });
            key("TAKE IT BACK", 204, by, 204, bh, Fill::Bronze, [c, &p] { nt().no(p, *brain, c); });
            plus(by, bh);
            break;
        case Mode::Over: {
            const NextPlan same = nt().again(c, brain->utc());
            key(!same ? "PICK ANOTHER DAY" : same.all_day ? "SAME DAY NEXT YEAR" : "SAME TIME NEXT WEEK", 12, by, 324, bh, Fill::Pink, [c, same, &p] {
                if (!same || (c.shared && !paired())) start_draft(c.shared, c.kind, {});
                else nt().set(p, *brain, c.shared, c.kind, same);
            });
            key("DONE", 344, by, 124, bh, Fill::Bronze, [c, &p] { nt().put_away(p, c); });
            break;
        }
        default:
            key(c.plan.all_day ? "ANOTHER DAY" : "ANOTHER TIME", 12, by, 324, bh, Fill::Pink, [c] { start_draft(true, c.kind, c.plan); });
            key("DONE", 344, by, 124, bh, Fill::Bronze, [c, &p] { c.mode == Mode::Off ? (void)nt().put_away(p, c) : (void)nt().no(p, *brain, c); });
    }
}

// ---- What ----

static void build_what() {
    corner(label(stage, "WHAT'S COMING UP?", COLOR_CREAM), false, 0);
    if (!paired()) draft.shared = false;
    if (paired()) {
        key("BOTH OF US", 12, 50, 222, 44, draft.shared ? Fill::Pink : Fill::Bronze, [] { draft.shared = true; rebuild = true; });
        key("JUST ME", 246, 50, 222, 44, draft.shared ? Fill::Bronze : Fill::Pink, [] { draft.shared = false; rebuild = true; });
    } else centred("JUST FOR YOU, UNTIL YOU PAIR", 62, COLOR_PINK);
    for (int i = 0; i < NEXT_KINDS; i++) {
        const NextKind k = (NextKind)i;
        NextPlan was;
        for (const NextCard &c : cards)
            if (c.kind == k && c.shared == draft.shared && c.mode != Mode::Over && c.mode != Mode::Passed && c.mode != Mode::Off) was = c.plan;
        lv_obj_t *b = key(next_name(k), 12 + i % 2 * 234, 110 + i / 2 * 68, 222, 60, Fill::Bronze, [k, was] { start_draft(draft.shared, k, was); });
        if (!was) continue;
        lv_obj_align(lv_obj_get_child(b, 0), LV_ALIGN_CENTER, 0, -11);
        lv_obj_align(label(b, date_of(was).c_str(), COLOR_GOLD), LV_ALIGN_CENTER, 0, 13);
    }
}

// ---- Which day: five weeks at a time, starting with this one ----

static constexpr int GRID_X = 12, GRID_Y = 66, CELL_W = 50, CELL_H = 48, WEEKS = 5, LAST_WEEK = 104;
static lv_obj_t *grid, *day_title, *day_note, *day_go;

static int first_shown() { const int t = today(); return t - weekday_of(t) + draft.week * 7; }

static void draw_days(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t g;
    lv_obj_get_coords(grid, &g);
    const int now = today(), first = first_shown();
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = &phos_font_16;
    for (int i = 0; i < 7 * WEEKS; i++) {
        const int day = first + i, x = g.x1 + i % 7 * CELL_W, y = g.y1 + i / 7 * CELL_H;
        const NextDate d = next_date(day);
        const bool picked = day == draft.day, past = day < now;
        // Months alternate, so it's plain where one ends.
        fill_rect(ctx, x + 1, y + 1, CELL_W - 2, CELL_H - 2, picked ? lv_color_make(111, 62, 87) : d.month % 2 ? COLOR_PANEL : lv_color_make(46, 32, 72), past ? LV_OPA_30 : LV_OPA_80);
        if (picked || day == now) {
            lv_draw_rect_dsc_t b;
            lv_draw_rect_dsc_init(&b);
            b.bg_opa = LV_OPA_TRANSP;
            b.border_width = 2;
            b.border_color = picked ? COLOR_GOLD : COLOR_CREAM;
            const lv_area_t a = {(lv_coord_t)(x + 1), (lv_coord_t)(y + 1), (lv_coord_t)(x + CELL_W - 2), (lv_coord_t)(y + CELL_H - 2)};
            lv_draw_rect(ctx, &b, &a);
        }
        for (const NextCard &c : cards) {  // days already spoken for
            if ((c.mode == Mode::Ahead || c.mode == Mode::Asked || c.mode == Mode::Ask) && (c.plan.all_day ? (int)c.plan.at : nt().ours().day(c.plan.at)) == day)
                fill_rect(ctx, x + CELL_W / 2 - 3, y + CELL_H - 11, 6, 6, COLOR_GOLD);
        }
        const std::string s = d.day == 1 ? next_day_name(day).substr(4, 3) : std::to_string(d.day);
        const int w = lv_txt_get_width(s.c_str(), s.size(), t.font, 0, 0);
        t.color = d.day == 1 && !past ? COLOR_GOLD : COLOR_CREAM;
        t.opa = past ? LV_OPA_40 : LV_OPA_COVER;
        const lv_area_t a = {(lv_coord_t)(x + (CELL_W - w) / 2 + 1), (lv_coord_t)(y + 15), (lv_coord_t)(x + CELL_W), (lv_coord_t)(y + 33)};
        lv_draw_label(ctx, &t, &a, s.c_str(), nullptr);
    }
}

static void say_day() {
    set_text(day_title, draft.day ? next_day_name(draft.day) : "WHICH DAY?");
    set_text(day_note, draft.day ? in_days({true, draft.day, 0}, brain->utc()) : "");
    lv_obj_align_to(day_note, day_title, LV_ALIGN_OUT_RIGHT_MID, 26, 0);
    lv_obj_invalidate(grid);
}

static void scroll_weeks(int by) {
    const int to = LV_CLAMP(0, draft.week + by, LAST_WEEK);
    if (to == draft.week) return;
    draft.week = to;
    sound_play(Sfx::Change);
    lv_obj_invalidate(grid);
}

static void week_key(int y, int by) {  // holding it repeats
    lv_obj_t *b = box(stage, 376, y, 92, 48);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, COLOR_INK, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, COLOR_GOLD, 0);
    lv_obj_set_style_bg_color(b, COLOR_PANEL, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, COLOR_CREAM, LV_STATE_PRESSED);
    lv_obj_center(picture(b, by < 0 ? &chevron_up_sprite : &chevron_down_sprite, 0, 0));
    for (auto code : {LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED, LV_EVENT_LONG_PRESSED_REPEAT})
        lv_obj_add_event_cb(b, [](lv_event_t *e) { scroll_weeks((int)(intptr_t)lv_event_get_user_data(e)); }, code, (void *)(intptr_t)by);
}

static const char *done_word() { return draft.shared ? "ASK" : "SAVE"; }

static void to_time() {
    if (!draft.day) return;
    if (draft.minute < 0) draft.minute = nt().suggest(draft.kind, draft.day, brain->utc());
    go(Step::Time);
}

static void build_day() {
    day_title = label(stage, "", COLOR_CREAM);
    day_note = label(stage, "", COLOR_GOLD);
    corner(day_title, false, 0);
    static const char *const letters[] = {"S", "M", "T", "W", "T", "F", "S"};
    for (int i = 0; i < 7; i++) text(letters[i], GRID_X + i * CELL_W + CELL_W / 2 - 6, 42, COLOR_PINK);
    grid = box(stage, GRID_X, GRID_Y, 7 * CELL_W, WEEKS * CELL_H);
    lv_obj_add_flag(grid, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(grid, draw_days, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(grid, [](lv_event_t *) {
        lv_point_t p;
        lv_indev_get_point(lv_indev_get_act(), &p);
        lv_area_t a;
        lv_obj_get_coords(grid, &a);
        const int col = (p.x - a.x1) / CELL_W, row = (p.y - a.y1) / CELL_H, day = first_shown() + row * 7 + col;
        if (p.x < a.x1 || p.y < a.y1 || col > 6 || row >= WEEKS || day < today()) return;
        const bool was_none = !draft.day;
        if (day != draft.day) draft.minute = draft.was && !draft.was.all_day ? draft.minute : -1;
        draft.day = day;
        sound_play(Sfx::Place);
        if (was_none) button_set(day_go, next_is_timed(draft.kind) ? "TIME" : done_word(), Fill::Pink);
        say_day();
    }, LV_EVENT_CLICKED, nullptr);
    week_key(66, -4);
    week_key(122, 4);
    const bool timed = next_is_timed(draft.kind);
    if (!timed) key("+TIME", 376, 198, 92, 48, Fill::Bronze, to_time);
    day_go = key(timed ? "TIME" : done_word(), 376, 254, 92, 52, draft.day ? Fill::Pink : Fill::Bronze, [timed] {
        if (!draft.day) return;
        if (timed) to_time(); else finish(true);
    });
    say_day();
}

// ---- What time: drag along the day, and see theirs under yours ----

static constexpr int BAR_X = 84, HALF = 8, BAR_W = 48 * HALF, BAR_Y = 190, BAR_H = 24;
static lv_obj_t *strip, *time_ampm, *time_them, *time_go;
static Digits time_digits;
static bool sliding = false;

static bool two_zones() { return draft.shared && nt().theirs().known(); }
static bool asleep(int minute) { return DisplayPolicy::night(minute / 60); }

static void draw_strip(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t s;
    lv_obj_get_coords(strip, &s);
    const NextZone &us = nt().ours(), &them = nt().theirs();
    const int rows = two_zones() ? 2 : 1, x0 = s.x1 + BAR_X, y0 = s.y1 + 22;
    const int64_t utc = brain->utc();
    for (int r = 0; r < rows; r++) {
        const int y = y0 + r * (BAR_H + 6);
        fill_rect(ctx, x0 - 2, y - 2, BAR_W + 4, BAR_H + 4, COLOR_GOLD);
        for (int i = 0; i < 48; i++) {
            const int64_t at = us.utc(draft.day, i * 30);
            const bool dark = asleep(r ? them.minute(at) : i * 30);
            lv_color_t c = dark ? lv_color_make(24, 20, 48) : lv_color_make(168, 92, 132);
            if (at <= utc) c = lv_color_darken(c, LV_OPA_60);
            fill_rect(ctx, x0 + i * HALF, y, HALF, BAR_H, c);
        }
    }
    const int x = x0 + draft.minute * BAR_W / (24 * 60), bottom = y0 + rows * (BAR_H + 6) - 2;
    fill_rect(ctx, x - 5, y0 - 6, 10, bottom - y0 + 8, COLOR_INK);
    fill_rect(ctx, x - 3, y0 - 4, 6, bottom - y0 + 4, COLOR_CREAM);
}

static void say_time() {
    const int64_t at = nt().ours().utc(draft.day, draft.minute);
    const int m = nt().ours().minute(at);  // a time skipped by summer time shows as what it becomes
    char s[8];
    snprintf(s, sizeof s, "%02d:%02d", m / 60 % 12 ? m / 60 % 12 : 12, m % 60);
    time_digits.set(s);
    set_text(time_ampm, m >= 720 ? "P\nM" : "A\nM");
    const bool gone = at <= brain->utc();
    static int shown = -1;
    if (lv_obj_get_user_data(time_go) == nullptr || shown != gone) {
        shown = gone;
        lv_obj_set_user_data(time_go, time_go);
        button_set(time_go, gone ? "ALREADY PAST" : draft.shared ? "ASK THEM" : "SAVE IT", gone ? Fill::Bronze : Fill::Pink);
    }
    if (two_zones()) {
        const NextZone &z = nt().theirs();
        const int there = z.minute(at);
        std::string line = "THEM " + next_clock_name(there);
        if (z.day(at) != draft.day) line += " " + next_day_name(z.day(at)).substr(0, 3);
        if (asleep(there)) line += ", AT NIGHT";
        set_text(time_them, line);
        lv_obj_set_style_text_color(time_them, asleep(there) ? COLOR_PINK : COLOR_CREAM, 0);
    } else set_text(time_them, draft.shared ? "THEIR TIME ISN'T KNOWN YET" : "");
    lv_obj_invalidate(strip);
}

static void move_time(int minute) {
    minute = LV_CLAMP(0, minute, 24 * 60 - 5);
    if (minute == draft.minute) return;
    draft.minute = minute;
    say_time();
}

static void build_time() {
    corner(label(stage, (std::string(next_name(draft.kind)) + "  " + next_day_name(draft.day)).c_str(), COLOR_CREAM), false, 0);
    const int cx = SCREEN_W / 2 - 17;
    time_digits = Digits();
    time_digits.create(stage, cx, 36, "00:00");
    time_ampm = text(" \n ", cx + time_digits.width() / 2 + 10, 36 + DIGITS_H - 52, COLOR_GOLD, true);
    lv_obj_set_style_text_line_space(time_ampm, 4, 0);
    time_them = centred("", 142, COLOR_CREAM);
    strip = box(stage, 0, BAR_Y - 22, SCREEN_W, 80);
    lv_obj_add_event_cb(strip, draw_strip, LV_EVENT_DRAW_MAIN, nullptr);
    if (two_zones()) {
        text("YOU", MARGIN, BAR_Y + 4, COLOR_CREAM);
        text("THEM", MARGIN, BAR_Y + 34, COLOR_CREAM);
    }
    static const char *const marks[] = {"6", "12", "6"};
    for (int i = 0; i < 3; i++) text(marks[i], BAR_X + (i + 1) * BAR_W / 4 - (i == 1 ? 14 : 6), BAR_Y - 22, COLOR_PINK);
    key("-5", 12, 262, 64, 50, Fill::Bronze, [] { move_time(draft.minute - 5); });
    key("+5", 84, 262, 64, 50, Fill::Bronze, [] { move_time(draft.minute + 5); });
    time_go = key("ASK THEM", 156, 262, 312, 50, Fill::Pink, [] { finish(false); }, true);
    say_time();
}

static void pointer(Brain &, bool down, int x, int y) {
    static bool held = false;
    static int from_x = 0, from_y = 0;
    if (!down) { held = sliding = false; return; }
    if (!held) {
        held = true;
        from_x = x;
        from_y = y;
        sliding = step == Step::Time && !rebuild && y >= 162 && y <= 254 && x >= BAR_X - 24;
    }
    if (sliding && step == Step::Time && !rebuild) {
        move_time((x - BAR_X + HALF / 2) / HALF * 30);  // half hours. The two keys do the rest
    } else if (LV_MAX(LV_ABS(x - from_x), LV_ABS(y - from_y)) >= 24) {
        // A drag is not a tap on whatever it started on, least of all YES.
        for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) lv_indev_wait_release(i);
    }
}

// ---- Changing one that is agreed ----

static void build_options() {
    corner(label(stage, view.corner.c_str(), COLOR_CREAM), false, 0);
    const NextCard c = card;
    Platform &p = brain->platform();
    const bool chime = c.kind == NextKind::Call && !c.plan.all_day && c.mode == Mode::Ahead;
    int y = chime ? 60 : 84;
    key("NEW DAY OR TIME", 40, y, 400, 56, Fill::Pink, [c] { start_draft(c.shared, c.kind, c.plan); });
    if (chime) key(c.chime ? "CHIME 5 MIN BEFORE: ON" : "CHIME 5 MIN BEFORE: OFF", 40, y += 72, 400, 56, c.chime ? Fill::Gold : Fill::Bronze, [c, &p] {
        nt().toggle_chime(p, c);
        look();
        rebuild = true;
    });
    key(sure ? "TAP AGAIN TO CALL IT OFF" : "CALL IT OFF", 40, y += 72, 400, 56, sure ? Fill::Red : Fill::Bronze, [c, &p] {
        if (!sure) { sure = true; rebuild = true; return; }
        nt().call_off(p, *brain, c);
        go(Step::Card);
    });
}

// ---- Putting it together ----

static void clear() {
    if (has_kirby) kirby.destroy();
    has_kirby = false;
    lv_obj_clean(stage);
    if (back) lv_obj_del(back);
    back = nullptr;
}

static void build(bool arriving) {
    clear();
    rebuild = false;
    if (step != next_step) { sure = false; sliding = false; }
    const bool from_elsewhere = step != next_step;
    step = next_step;
    if (step == Step::Card) {
        look();
        drawn = view.all();
        build_card(arriving || from_elsewhere || arrived_from < 0);
        waved = lv_tick_get();
        return;
    }
    if (step == Step::What) build_what();
    if (step == Step::Day) build_day();
    if (step == Step::Time) build_time();
    if (step == Step::Options) build_options();
    // Over the usual Back: here it goes back one step.
    back = button(page_, "Back", 396, 6, 76, 36, Fill::Bronze, [] {
        go(step == Step::Time ? Step::Day : step == Step::Day && !draft.was ? Step::What : Step::Card);
    }, false);
}

static void create(Brain &b, lv_obj_t *page) {
    brain = &b;
    page_ = page;
    back = nullptr;
    stage = box(page, 0, 0, SCREEN_W, STAGE_H);
    step = next_step = Step::Card;
    draft = {};
    any = false;  // so it opens on the most pressing one
    arrived_from = -1;
    nt().opened();
    build(true);
}

static void update(Brain &) {
    if (rebuild) { build(false); return; }
    if (lv_tick_elaps(looked) < 200) return;
    looked = lv_tick_get();
    if (step == Step::Options) {  // it was changed from the other side
        const std::string was = view.corner;
        look();
        if (view.corner != was || view.form != View::Path) go(Step::Card);
        return;
    }
    if (step == Step::Day || step == Step::Time) {
        if (!brain->utc()) go(Step::Card);
        else if (draft.day && draft.day < today()) { draft.day = 0; go(Step::Day); }  // midnight went by
        else if (step == Step::Time && lv_tick_elaps(waved) > 5000) { waved = lv_tick_get(); say_time(); }
        return;
    }
    if (step != Step::Card) return;
    look();
    if (view.all() != drawn) { build(false); return; }
    if (view.party && has_kirby && !kirby.travelling() && lv_tick_elaps(waved) > 6000) {
        waved = lv_tick_get();
        if (lv_rand(0, 1)) kirby.wave(); else kirby.hop();
    }
}

static void close(Brain &) {
    if (has_kirby) kirby.destroy();
    has_kirby = false;
    back = stage = nullptr;
}

const FeatureScreen next_time_screen = {"next", "Next time", create, update, close, pointer};
