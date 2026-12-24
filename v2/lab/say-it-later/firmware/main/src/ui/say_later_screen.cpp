#include "say_later_screen.h"
#include <cstdlib>
#include "../audio/sound.h"
#include "../core/say_later.h"
#include "kirby.h"
#include "pages.h"
#include "voice_screen.h"

using Item = SayLater::Item;
using Way = SayLater::Way;
using Post = SayLater::Post;
static constexpr int DAY = SayLater::DAY_MIN;
static SayLater &later(Brain &b) { return *(SayLater *)b.features.find("later"); }

#define COLOR_DIM lv_color_make(94, 70, 120)
#define COLOR_ROW lv_color_make(26, 18, 52)

// ---- Pictures drawn in code: a parcel, and a bubble with a voice in it ----

static const char *const PARCEL[] = {"..GGG...GGG..", "..G..G.G..G..", "...GGGGGGG...", "DDDDDGGGDDDDD", "DCPPPGGGPPPPD", "DDDDDGGGDDDDD",
                                     ".DPPPGGGPPPD.", ".DCPPGGGPPPD.", ".DPPPGGGPPPD.", ".DPPPGGGPPPD.", ".DPPPGGGPPPD.", ".DDDDDDDDDDD."};
static const char *const BUBBLE[] = {".CCCCCCCCCCC.", "CIIIIIIIIIIIC", "CIIIIIGIIIIIC", "CIIIGIGIGIIIC", "CIGIGIGIGIGIC", "CIIIGIGIGIIIC",
                                     "CIIIIIGIIIIIC", "CIIIIIIIIIIIC", ".CCCCCCCCCCC.", "...CCC.......", "...CC........", "...C........."};
static constexpr int ART_W = 13, ART_H = 12;

static lv_obj_t *art(lv_obj_t *parent, bool parcel, int x, int y, int dot) {
    lv_obj_t *o = box(parent, x, y, ART_W * dot, ART_H * dot);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
        lv_obj_t *me = lv_event_get_target(e);
        const char *const *rows = (const char *const *)lv_event_get_user_data(e);
        lv_area_t a;
        lv_obj_get_coords(me, &a);
        const int d = lv_area_get_width(&a) / ART_W;
        lv_draw_rect_dsc_t paint;
        lv_draw_rect_dsc_init(&paint);
        for (int y = 0; y < ART_H; y++)
            for (int x = 0, end; x < ART_W; x = end) {
                const char c = rows[y][x];
                for (end = x + 1; end < ART_W && rows[y][end] == c; end++) {}
                if (c == '.') continue;
                paint.bg_color = c == 'G' ? COLOR_GOLD : c == 'P' ? lv_color_make(196, 92, 146) : c == 'D' ? lv_color_make(92, 34, 72) : c == 'C' ? COLOR_CREAM : COLOR_INK;
                const lv_area_t r = {(lv_coord_t)(a.x1 + x * d), (lv_coord_t)(a.y1 + y * d), (lv_coord_t)(a.x1 + end * d - 1), (lv_coord_t)(a.y1 + y * d + d - 1)};
                lv_draw_rect(lv_event_get_draw_ctx(e), &paint, &r);
            }
    }, LV_EVENT_DRAW_MAIN, (void *)(parcel ? PARCEL : BUBBLE));
    return o;
}

// ---- What is going on ----

enum class View { Home, Listening, Words, When, Saving, Card };
static Brain *brain;
static lv_obj_t *page_;             // emptied and filled again for each view
static View view, next_view;
static bool turning = false;        // do it in update(), not inside a button that would be deleted

// What has just been recorded or picked. It is kept until saved or deleted,
// even if the screen closes, so a phone call doesn't lose it.
static struct { bool any = false; std::string packed, words; int ms = 0; } draft;
static bool editing = false;        // changing one that is already kept
static Item edited;
static bool for_them = false;
static int32_t when = 0;

static std::string message;
static uint32_t message_at = 0;
static void tell(const std::string &text) { message = text; message_at = lv_tick_get(); }

static void turn_to(View v) { next_view = v; turning = true; }

static void play(const std::string &packed, bool softly = false) {
    Voice v;
    if (!voice_unpack(packed, v)) return tell("THE SOUND WAS LOST");
    if (softly) for (int16_t &s : v) s /= 2;
    sound_voice(v);
}
static bool playing() { return sound_voice_at() >= 0; }

static std::string what_text(const Item &i) {
    return i.ms ? "VOICE, " + std::to_string((i.ms + 500) / 1000) + " S" : i.words;
}

// ---- The list ----

static constexpr int ROWS = 3, ROW_H = 54, ROW_GAP = 6, ROWS_Y = 50;
static struct {
    lv_obj_t *aloud, *status, *hello, *kirby;
    struct { lv_obj_t *box, *bubble, *parcel, *time, *day, *what; } row[ROWS];
    std::vector<Item> all;
    int first = 0, drag_from = 0;
    uint32_t poked = 0, poked_at = 0;
} home;

// The second line of a row.
static std::string row_text(const Item &i, bool due, int32_t their_now) {
    const bool shut = i.way == Way::Theirs && !i.opened;
    if (due) return shut ? "TAP TO OPEN" : "TAP TO HEAR";
    if (i.way == Way::Mine || i.opened) return what_text(i);
    if (shut) return home.poked == i.id && lv_tick_elaps(home.poked_at) < 2000 ? "NO PEEKING!" : i.whole() ? "SHUT UNTIL THEN" : "STILL ARRIVING";
    if (i.post == Post::NoRoom) return "NO ROOM THERE. TRY AGAIN";
    if (i.post == Post::TakingBack) return "TAKING IT BACK";
    return (i.post == Post::There ? "THERE: " : i.when <= their_now ? "LATE: " : "GOING: ") + what_text(i);
}

static void listen_start();
static void edit(const Item &i) {
    editing = true;
    edited = i;
    for_them = i.way == Way::Sent;
    when = i.when;
    turn_to(View::When);
}

static void row_tapped(int n) {
    SayLater &l = later(*brain);
    if (home.first + n >= (int)home.all.size()) return;
    const Item i = home.all[home.first + n];
    if (l.due(*brain, i)) return turn_to(View::Card);
    if (i.way == Way::Theirs && !i.opened) {
        home.poked = i.id;
        home.poked_at = lv_tick_get();
        static const Note squeak[] = {{988, 40, 4}, {1318, 50, 3}, {1046, 40, 3}};
        sound_notes(squeak, 3);
        return;
    }
    if (i.way == Way::Sent && i.post == Post::TakingBack) return tell("WAITING FOR THEIR CLOCK");
    edit(i);
}

static void create_home() {
    SayLater &l = later(*brain);
    corner_title(page_, "SAY IT LATER");
    home.aloud = button(page_, l.aloud() ? "Aloud" : "Silent", 276, 6, 108, 36, Fill::Bronze, [] {
        SayLater &s = later(*brain);
        s.set_aloud(brain->platform(), !s.aloud());
        button_set(home.aloud, s.aloud() ? "Aloud" : "Silent", Fill::Bronze);
        tell(s.aloud() ? "IT WILL CHIME AND SPEAK" : "IT WILL ONLY LIGHT UP");
    }, false);

    home.kirby = picture(page_, kirby_sprite(Pose::Idle), 24, 78);
    home.hello = label(page_, "SAY SOMETHING NOW,\nTHEN PICK THE TIME\nYOU'LL HEAR IT.\n\nOR SEND A PARCEL,\nTO BE OPENED THEN.", COLOR_CREAM);
    lv_obj_set_style_text_line_space(home.hello, 6, 0);
    lv_obj_set_pos(home.hello, 178, 76);

    for (int i = 0; i < ROWS; i++) {
        auto &r = home.row[i];
        r.box = button(page_, "", MARGIN, ROWS_Y + i * (ROW_H + ROW_GAP), SCREEN_W - 2 * MARGIN, ROW_H, Fill::Pink, [i] { row_tapped(i); });
        lv_obj_set_style_bg_color(r.box, COLOR_ROW, 0);
        lv_obj_set_style_border_color(r.box, COLOR_DIM, 0);
        r.bubble = art(r.box, false, 10, 7, 3);
        r.parcel = art(r.box, true, 10, 7, 3);
        r.time = label(r.box, "", COLOR_GOLD, true);
        lv_obj_set_pos(r.time, 62, 2);
        r.day = label(r.box, "", COLOR_CREAM);
        lv_obj_align(r.day, LV_ALIGN_TOP_RIGHT, -10, 6);
        r.what = label(r.box, "", COLOR_CREAM);
        lv_label_set_long_mode(r.what, LV_LABEL_LONG_DOT);
        lv_obj_set_size(r.what, 384, 18);
        lv_obj_set_pos(r.what, 62, 30);
    }

    lv_obj_t *talk = button(page_, "Hold to talk", MARGIN, 236, 316, 52, Fill::Pink, [] { tell("KEEP HOLDING WHILE YOU TALK"); });
    lv_obj_add_event_cb(talk, [](lv_event_t *) { listen_start(); }, LV_EVENT_LONG_PRESSED, nullptr);
    button(page_, "Words", 336, 236, 132, 52, Fill::Pink, [] {
        if (later(*brain).full()) return tell("12 IS THE MOST. DELETE ONE");
        turn_to(View::Words);
    });
    home.status = label(page_, "", COLOR_CREAM);
    lv_obj_align(home.status, LV_ALIGN_TOP_MID, 0, 297);
}

static void update_home(bool now_please) {
    static uint32_t last = 0;
    static int first = 0;
    if (!now_please && first == home.first && lv_tick_elaps(last) < 100) return;
    last = lv_tick_get();
    SayLater &l = later(*brain);
    home.all = l.in_order(*brain);
    const int n = (int)home.all.size();
    first = home.first = LV_CLAMP(0, home.first, LV_MAX(0, n - ROWS));
    show(home.kirby, n == 0);
    show(home.hello, n == 0);
    const int32_t now = SayLater::wall(*brain), there = l.their_wall(*brain);
    for (int k = 0; k < ROWS; k++) {
        auto &r = home.row[k];
        const bool used = home.first + k < n;
        show(r.box, used);
        if (!used) continue;
        const Item &i = home.all[home.first + k];
        const bool due = l.due(*brain, i);
        show(r.parcel, i.way != Way::Mine);
        show(r.bubble, i.way == Way::Mine);
        set_text(r.time, SayLater::time_text(i.when));
        set_text(r.day, SayLater::day_text(i.when, i.way == Way::Sent ? there : now));
        set_text(r.what, row_text(i, due, there));
        const lv_color_t edge = due ? COLOR_GOLD : COLOR_DIM, ink = i.way == Way::Mine && !due ? COLOR_CREAM : COLOR_PINK;
        if (lv_obj_get_style_text_color(r.what, 0).full != ink.full) lv_obj_set_style_text_color(r.what, ink, 0);
        if (lv_obj_get_style_border_color(r.box, 0).full != edge.full) lv_obj_set_style_border_color(r.box, edge, 0);
    }
    std::string line = lv_tick_elaps(message_at) < 3500 ? message : "";
    if (line.empty()) line = l.notice;
    if (line.empty() && now < 0) line = "THE TIME ISN'T KNOWN YET";
    if (line.empty() && n > ROWS) line = std::to_string(home.first + 1) + " TO " + std::to_string(home.first + ROWS) + " OF " + std::to_string(n) + ". DRAG FOR MORE";
    set_text(home.status, line);
}

// ---- Recording ----

static VoicePanel panel;
static struct { lv_obj_t *left; bool on = false; } mic;

static void listen_start() {
    for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) lv_indev_wait_release(i);
    if (SayLater::wall(*brain) < 0) return tell("THE TIME ISN'T KNOWN YET");
    if (later(*brain).full()) return tell("12 IS THE MOST. DELETE ONE");
    sound_voice_stop();
    sound_hush(true);
    recorder().start();
    if (!brain->listen()) {
        recorder().stop();
        sound_hush(false);
        return tell("THE MICROPHONE ISN'T WORKING");
    }
    mic.on = true;
    brain->feature_busy(true);
    turn_to(View::Listening);
}

static void listen_stop(bool keep) {
    if (!mic.on) return;
    mic.on = false;
    brain->stop_listening();
    const int ms = recorder().ms();
    const Voice v = recorder().stop();
    sound_hush(false);
    if (!keep) return;
    turn_to(View::Home);
    if (ms < VOICE_MIN_MS) return tell("KEEP HOLDING WHILE YOU TALK");
    if (v.empty()) return tell("NOTHING WAS HEARD");
    draft = {true, voice_pack(v), "", ms};
    turn_to(View::When);
}

static void create_listening() {
    lv_obj_t *dot = box(page_, MARGIN, 14, 16, 16);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_make(255, 70, 90), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    pulse(dot);
    lv_obj_set_pos(label(page_, "LISTENING", COLOR_CREAM), 38, 14);
    mic.left = label(page_, "", COLOR_GOLD, true);
    lv_obj_align(mic.left, LV_ALIGN_TOP_MID, 0, 10);
    panel.create(page_, 76);
    panel.clear();
    lv_obj_align(label(page_, "LET GO WHEN YOU HAVE SAID IT", COLOR_CREAM), LV_ALIGN_TOP_MID, 0, 250);
}

static void update_listening() {
    const int ms = recorder().ms();
    const int level = recorder().level();  // asked once: asking sets it back to 0, and LV_MIN would ask twice
    panel.add(ms * VoicePanel::BARS / VOICE_MAX_MS, LV_MIN(level * 2, 32767));
    set_text(mic.left, std::to_string(LV_MAX(0, (VOICE_MAX_MS - ms + 999) / 1000)));
    if (ms >= VOICE_MAX_MS || brain->ringing() != Ringing::No) listen_stop(true);
}

// ---- Short phrases ----

static const char *const TO_ME[] = {"TAKE THE\nBINS OUT", "TIME TO GO", "TAKE YOUR\nPILLS", "CALL HOME", "WATER THE\nPLANTS", "CHECK THE\nOVEN", "HANG UP\nTHE WASHING", "TIME FOR BED"};
static const char *const TO_THEM[] = {"GOOD LUCK!", "YOU CAN\nDO THIS", "GOOD MORNING", "HAPPY\nBIRTHDAY!", "THINKING\nOF YOU", "LOOK AT\nTHE SKY", "DINNER SOON?", "SLEEP WELL"};
static std::string one_line(std::string s) {
    for (char &c : s) if (c == '\n') c = ' ';
    return s;
}
static lv_obj_t *phrase[8], *phrase_swap;

static void show_phrases() {
    for (int i = 0; i < 8; i++) set_text(lv_obj_get_child(phrase[i], 0), for_them ? TO_THEM[i] : TO_ME[i]);
    button_set(phrase_swap, for_them ? "For me" : "For them", Fill::Bronze);
}
static void create_words() {
    corner_title(page_, "PICK SOME WORDS");
    for (int i = 0; i < 8; i++)
        phrase[i] = button(page_, "", MARGIN + i % 2 * 232, 50 + i / 2 * 54, 224, 48, Fill::Pink, [i] {
            draft = {true, "", one_line(for_them ? TO_THEM[i] : TO_ME[i]), 0};
            turn_to(View::When);
        }, false);
    for (lv_obj_t *o : phrase) {
        lv_obj_t *text = lv_obj_get_child(o, 0);
        lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(text, LV_ALIGN_CENTER, 0, 2);
    }
    phrase_swap = button(page_, "", MARGIN, 268, 224, 44, Fill::Bronze, [] { for_them = !for_them; show_phrases(); }, false);
    button(page_, "Never mind", 244, 268, 224, 44, Fill::Bronze, [] { turn_to(View::Home); }, false);
    show_phrases();
}

// ---- Picking the time ----

static constexpr int LINE_X = 12, LINE_W = 456, LINE_Y = 220, LINE_H = 42, HANDLE_W = 26, SNAP = 15;
static struct {
    Digits digits;
    lv_obj_t *ampm, *hint, *me, *them, *play, *line, *handle, *days[7];
    int32_t week = 0;     // the first day shown, a whole number of weeks from today
    int today = -1, shown_day = -1, shown_week = -1, limit_x = -1;
    bool dragging = false;
} pick;

static int32_t now_there() { return for_them ? later(*brain).their_wall(*brain) : SayLater::wall(*brain); }
static int32_t soonest() { return now_there() / 5 * 5 + 5; }
static void set_when(int32_t to) {
    const int32_t last = (now_there() / DAY + SayLater::DAYS_AHEAD) * DAY + DAY - 5;
    const int32_t was = when;
    when = LV_CLAMP(soonest(), to, last);
    if (when != was) sound_play(Sfx::Change);
}
static int line_x(int minute) { return LINE_X + minute * LINE_W / DAY; }

static void line_draw(lv_event_t *e) {
    // The day from midnight to midnight, as the sky goes.
    static const struct { int hour; uint8_t r, g, b; } sky[] = {{0, 16, 12, 44}, {5, 52, 28, 84}, {7, 122, 62, 116}, {9, 92, 90, 158},
                                                                 {16, 122, 84, 146}, {18, 150, 66, 108}, {20, 58, 30, 88}, {21, 16, 12, 44}, {24, 0, 0, 0}};
    lv_area_t a;
    lv_obj_get_coords(pick.line, &a);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    auto fill = [&](int x1, int y1, int x2, int y2) {
        const lv_area_t r = {(lv_coord_t)(a.x1 + x1), (lv_coord_t)(a.y1 + y1), (lv_coord_t)(a.x1 + x2 - 1), (lv_coord_t)(a.y1 + y2 - 1)};
        if (x2 > x1) lv_draw_rect(ctx, &d, &r);
    };
    for (int i = 0; sky[i].hour < 24; i++) {
        d.bg_color = lv_color_make(sky[i].r, sky[i].g, sky[i].b);
        fill(sky[i].hour * LINE_W / 24, 0, sky[i + 1].hour * LINE_W / 24, LINE_H);
    }
    d.bg_color = COLOR_CREAM;
    for (int h = 1; h < 24; h++) fill(h * LINE_W / 24, 0, h * LINE_W / 24 + 2, h % 6 ? 5 : 11);
    if (when / DAY == pick.today) {  // already gone
        d.bg_color = COLOR_INK;
        d.bg_opa = LV_OPA_80;
        fill(0, 0, pick.limit_x, LINE_H);
        d.bg_opa = LV_OPA_COVER;
    }
    lv_draw_rect_dsc_t edge;
    lv_draw_rect_dsc_init(&edge);
    edge.bg_opa = LV_OPA_TRANSP;
    edge.border_color = COLOR_GOLD;
    edge.border_width = 2;
    lv_draw_rect(ctx, &edge, &a);
}

static void choose_who(bool them) {
    if (them && !brain->pal.link.pairing().ready()) return tell("PAIR THE TWO CLOCKS FIRST");
    if (them == for_them) return;
    const int32_t minute = when % DAY, day = when / DAY - now_there() / DAY;
    for_them = them;
    when = (now_there() / DAY + day) * DAY + minute;  // the same words on their wall
    set_when(when);
    pick.week = 0;
}

static void create_when() {
    if (!editing) {
        when = soonest() + 55;
        when = when / SNAP * SNAP;
        if (for_them && !brain->pal.link.pairing().ready()) { for_them = false; when = soonest() + 55; }
        pick.me = button(page_, "For me", MARGIN, 4, 112, 44, Fill::Pink, [] { choose_who(false); }, false);
        pick.them = button(page_, "For them", 132, 4, 148, 44, Fill::Bronze, [] { choose_who(true); }, false);
    } else {
        pick.me = pick.them = nullptr;
        when = LV_MAX(when, soonest());
        const std::string what = what_text(edited);
        corner_title(page_, (what.size() > 23 ? what.substr(0, 21) + ".." : what).c_str());
    }
    pick.week = (when / DAY - now_there() / DAY) / 7 * 7;
    pick.today = pick.shown_day = pick.shown_week = pick.limit_x = -1;
    pick.dragging = false;

    const int cx = SCREEN_W / 2 - 14;
    pick.digits = Digits();
    pick.digits.create(page_, cx, 52, "00:00");
    pick.ampm = label(page_, " \n ", COLOR_GOLD, true);
    lv_obj_set_style_text_line_space(pick.ampm, 4, 0);
    lv_obj_set_pos(pick.ampm, cx + pick.digits.width() / 2 + 8, 52 + DIGITS_H - 52);
    button(page_, "-5", MARGIN, 72, 60, 56, Fill::Bronze, [] { set_when(when - 5); });
    button(page_, "+5", 408, 72, 60, 56, Fill::Bronze, [] { set_when(when + 5); });
    pick.hint = label(page_, "", COLOR_CREAM);
    lv_obj_align(pick.hint, LV_ALIGN_TOP_MID, 0, 151);

    button(page_, "<", MARGIN, 171, 44, 46, Fill::Bronze, [] { pick.week = LV_MAX(0, pick.week - 7); });
    button(page_, ">", 424, 171, 44, 46, Fill::Bronze, [] { pick.week = LV_MIN(SayLater::DAYS_AHEAD - 6, pick.week + 7); });
    for (int i = 0; i < 7; i++) {
        pick.days[i] = button(page_, "", 60 + i * 52, 171, 48, 46, Fill::Bronze, [i] { set_when((now_there() / DAY + pick.week + i) * DAY + when % DAY); }, false);
        lv_obj_t *name = lv_obj_get_child(pick.days[i], 0);
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(name, LV_ALIGN_CENTER, 0, 3);
    }

    pick.line = box(page_, LINE_X, LINE_Y, LINE_W, LINE_H);
    lv_obj_add_event_cb(pick.line, line_draw, LV_EVENT_DRAW_MAIN, nullptr);
    static const char *const names[] = {"6 AM", "NOON", "6 PM"};
    for (int i = 0; i < 3; i++) lv_obj_align(label(pick.line, names[i], COLOR_CREAM), LV_ALIGN_TOP_LEFT, (i + 1) * LINE_W / 4 - 22, 19);
    pick.handle = box(page_, 0, LINE_Y - 3, HANDLE_W, LINE_H + 6);
    lv_obj_set_style_bg_color(pick.handle, COLOR_PINK, 0);
    lv_obj_set_style_bg_opa(pick.handle, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(pick.handle, COLOR_CREAM, 0);
    lv_obj_set_style_border_width(pick.handle, 3, 0);

    const bool sent = editing && for_them, sound = editing ? edited.parts > 0 : !draft.packed.empty();
    button(page_, sent ? "Take back" : "Delete", MARGIN, 270, sent ? 156 : 136, 46, Fill::Bronze, [] {
        sound_voice_stop();
        if (editing) later(*brain).drop(brain->platform(), *brain, edited);
        else draft = {};
        editing = false;
        turn_to(View::Home);
    }, false);
    pick.play = sound ? button(page_, "Play", sent ? 176 : 156, 270, 96, 46, Fill::Bronze, [] {
        if (playing()) return sound_voice_stop();
        play(editing ? later(*brain).voice(brain->platform(), edited) : draft.packed);
    }, false) : nullptr;
    const int x = (sound ? 260 : 156) + (sent ? 20 : 0);
    button(page_, sent ? "Move it" : "Keep it", x, 270, 468 - x, 46, Fill::Pink, [] {
        SayLater &l = later(*brain);
        sound_voice_stop();
        if (editing) {
            if (!l.move(brain->platform(), *brain, edited, when)) return tell(l.problem());
            editing = false;
            return turn_to(View::Home);
        }
        l.notice.clear();
        l.keep(*brain, draft.packed, draft.ms, draft.words, when, for_them);
        if (!l.saving()) return tell(l.problem());
        turn_to(View::Saving);
    });
}

static void update_when() {
    const int32_t now = now_there();
    if (now < 0) { tell("THE TIME ISN'T KNOWN YET"); return turn_to(View::Home); }
    if (when <= now) when = soonest();  // it went by while choosing
    // The digits and the line are far apart, so each step redraws two thirds of
    // the screen. 12 steps a second still follow a finger.
    static uint32_t last = 0;
    if (pick.dragging && lv_tick_elaps(last) < 80) return;
    last = lv_tick_get();
    char s[8];
    const int minute = when % DAY, h = minute / 60;
    snprintf(s, sizeof s, "%02d:%02d", h % 12 ? h % 12 : 12, minute % 60);
    pick.digits.set(s);
    set_text(pick.ampm, h >= 12 ? "P\nM" : "A\nM");
    set_text(pick.hint, lv_tick_elaps(message_at) < 3000 && !message.empty() ? message : later(*brain).hint(*brain, when, for_them));
    lv_obj_set_x(pick.handle, LV_CLAMP(LINE_X, line_x(minute) - HANDLE_W / 2, LINE_X + LINE_W - HANDLE_W));
    if (pick.me) {
        static int shown = -1;
        if (shown != for_them || pick.today < 0) {
            shown = for_them;
            button_set(pick.me, "For me", for_them ? Fill::Bronze : Fill::Pink);
            button_set(pick.them, "For them", for_them ? Fill::Pink : Fill::Bronze);
        }
    }
    if (pick.play) set_text(lv_obj_get_child(pick.play, 0), playing() ? "Stop" : "Play");

    const int today = now / DAY, limit = (now % DAY) * LINE_W / DAY;
    if (today != pick.today || when / DAY != pick.shown_day || limit != pick.limit_x || pick.week != pick.shown_week) {
        const bool line = today != pick.today || limit != pick.limit_x || (when / DAY == today) != (pick.shown_day == today);
        pick.today = today;
        pick.limit_x = limit;
        pick.shown_day = when / DAY;
        pick.shown_week = pick.week;
        if (line) lv_obj_invalidate(pick.line);
        for (int i = 0; i < 7; i++) {
            const int32_t day = today + pick.week + i;
            const std::string name = SayLater::day_text(day * DAY, -1);  // "FRI DEC 25"
            button_set(pick.days[i], (name.substr(0, 2) + "\n" + name.substr(name.rfind(' ') + 1)).c_str(), day == when / DAY ? Fill::Pink : Fill::Bronze);
        }
    }
}

// ---- Its time has come ----

static struct {
    Item item;
    bool any = false, speak = false, was_playing = false;
    VoicePlayer player;
    Kirby kirby;
    bool has_kirby = false, has_player = false;
    lv_obj_t *play, *parcel;
    uint32_t since = 0;
} card;

static void card_done() {  // straight on to the next, if there is one
    const std::vector<Item> all = later(*brain).to_hear(*brain);
    card.any = !all.empty();
    if (card.any) card.item = all.front();
    card.speak = card.any && card.item.own();
    turn_to(card.any ? View::Card : View::Home);
}

static void leave_card() {
    if (card.has_player) card.player.stop();
    if (card.has_kirby) card.kirby.destroy();
    card.has_player = card.has_kirby = false;
}

// Broken by hand: LVGL counts the space at the end of a line when centring it.
static std::string in_lines(const std::string &words, size_t width) {
    std::string out;
    size_t used = 0;
    for (size_t at = 0; at < words.size();) {
        const size_t end = LV_MIN(words.find(' ', at), words.size());
        if (used && used + 1 + end - at > width) { out += '\n'; used = 0; }
        else if (used) { out += ' '; used++; }
        out += words.substr(at, end - at);
        used += end - at;
        at = end + 1;
    }
    return out;
}

static void create_card() {
    SayLater &l = later(*brain);
    const Item *latest = card.any ? l.find(card.item.id, card.item.way) : nullptr;
    if (!latest || !l.due(*brain, *latest)) {
        const std::vector<Item> all = l.to_hear(*brain);
        if (all.empty()) return turn_to(View::Home);
        card.item = all.front();
        card.speak = card.item.own();  // someone tapped it, so they want to hear it
    } else {
        card.item = *latest;
    }
    card.any = true;
    card.since = lv_tick_get();
    const Item &i = card.item;
    const int32_t now = SayLater::wall(*brain);
    const size_t more = l.to_hear(*brain).size() - 1;
    std::string day = SayLater::day_text(i.when, now);
    if (day == "TODAY") day.clear();
    if (more) day += (day.empty() ? "" : ". ") + std::string("AND ") + std::to_string(more) + " MORE";
    const std::string at = "FOR " + SayLater::time_text(i.when);
    lv_obj_align(label(page_, at.c_str(), COLOR_GOLD, true), LV_ALIGN_TOP_MID, 0, 46);
    lv_obj_align(label(page_, day.c_str(), COLOR_PINK), LV_ALIGN_TOP_MID, 0, 74);

    if (i.way == Way::Theirs && !i.opened) {
        corner_title(page_, "SOMETHING FOR YOU");
        picture(page_, &cloud_big_sprite, 122, 228);
        for (int x : {92, 362}) bob(picture(page_, &star_sprite, x, 150), 150);
        card.parcel = art(page_, true, 175, 104, 10);
        bob(card.parcel, 104);
        lv_obj_align(label(page_, "TAP TO OPEN IT", COLOR_CREAM), LV_ALIGN_TOP_MID, 0, 291);
        lv_obj_t *touch = box(page_, 100, 90, 280, 230);
        lv_obj_add_flag(touch, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(touch, [](lv_event_t *) {
            sound_play(Sfx::Cheer);
            later(*brain).open(brain->platform(), card.item);
            card.speak = true;
            turn_to(View::Card);
        }, LV_EVENT_CLICKED, nullptr);
        return;
    }
    corner_title(page_, i.way == Way::Theirs ? "FROM THEM" : "FROM YOU");

    Voice v;
    const bool talks = i.ms > 0, sound = talks && voice_unpack(l.voice(brain->platform(), i), v);
    card.play = nullptr;
    if (sound) {
        // Half as loud at night, when it was asked to speak at all.
        if (brain->quiet()) for (int16_t &s : v) s /= 2;
        card.player.create(page_, 102);
        card.player.load(v);
        card.has_player = true;
        if (card.speak) card.player.toggle();
    } else {
        card.kirby.create(page_, 24, 102, false);
        card.has_kirby = true;
        card.kirby.wave();
        lv_obj_t *words = label(page_, in_lines(talks ? "THE SOUND WAS LOST" : i.words, 12).c_str(), COLOR_CREAM, true);
        lv_obj_set_width(words, 290);
        lv_obj_set_style_text_line_space(words, 10, 0);
        lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(words, LV_ALIGN_TOP_LEFT, 170, i.words.size() > 24 ? 112 : i.words.size() > 12 ? 128 : 150);
    }
    card.speak = false;

    int x = MARGIN;
    auto add = [&](const char *text, int w, Fill fill, std::function<void()> tapped, bool large = false) {
        lv_obj_t *o = button(page_, text, x, 252, w, 56, fill, std::move(tapped), large);
        lv_obj_set_style_text_align(lv_obj_get_child(o, 0), LV_TEXT_ALIGN_CENTER, 0);
        x += w + 8;
        return o;
    };
    add("Got it", (sound ? 160 : 252) + (i.way == Way::Mine ? 0 : 104), Fill::Pink, [] { leave_card(); later(*brain).got_it(brain->platform(), card.item); card_done(); }, true);
    if (sound) card.play = add("Play", 84, Fill::Bronze, [] { card.player.toggle(); });
    add("Later", 92, Fill::Bronze, [] {
        leave_card();
        edit(card.item);
        when = SayLater::wall(*brain) / SNAP * SNAP + 60;
    });
    if (i.way == Way::Mine) add("Next\nweek", 96, Fill::Bronze, [] { leave_card(); later(*brain).next_week(brain->platform(), *brain, card.item); card_done(); });
}

static void update_card() {
    if (!card.has_player) return;
    if (brain->ringing() != Ringing::No) card.player.stop();
    card.player.update();
    if (card.play) set_text(lv_obj_get_child(card.play, 0), card.player.playing() ? "Stop" : "Play");
}

// ---- The screen as a whole ----

static void leave_view() {
    if (view == View::Card) leave_card();
    if (view == View::When) sound_voice_stop();
}

static void fill_page() {
    turning = false;
    view = next_view;
    lv_obj_clean(page_);
    switch (view) {
        case View::Home: create_home(); break;
        case View::Listening: create_listening(); break;
        case View::Words: create_words(); break;
        case View::When: create_when(); break;
        case View::Saving: lv_obj_align(label(page_, "KEEPING IT SAFE", COLOR_CREAM), LV_ALIGN_CENTER, 0, 0); break;
        case View::Card: create_card(); break;
    }
}

static bool to_card = false;   // the next opening is for something whose time has come
static uint32_t awake_at = 0;
static bool swapping = false;  // closed by the clock, not by a person

static void create(Brain &b, lv_obj_t *page) {
    brain = &b;
    page_ = box(page, 0, 0, SCREEN_W, SCREEN_H);
    awake_at = lv_tick_get();
    editing = false;
    home.first = 0;
    message.clear();
    if (!to_card) card.any = false;
    const bool asked = to_card;
    to_card = false;
    next_view = asked ? View::Card : draft.any && SayLater::wall(b) >= 0 ? View::When : View::Home;
    if (!draft.any) for_them = false;
    fill_page();
}

static void update(Brain &b) {
    // Left alone: don't keep covering the clock. What is waiting shows there.
    if (b.display() == DisplayMode::Awake) awake_at = lv_tick_get();
    else if (!mic.on && lv_tick_elaps(awake_at) > 300) return more_close();
    SayLater &l = later(b);
    if (view == View::Saving && !turning && !l.saving()) {
        if (l.problem().empty()) { draft = {}; for_them = false; turn_to(View::Home); }
        else { tell(l.problem()); turn_to(View::When); }
    }
    const bool fresh = turning;
    if (turning) { leave_view(); fill_page(); }
    b.feature_busy(view != View::Home && (view != View::Card || card.player.playing()));
    switch (view) {
        case View::Home: update_home(fresh || home.all.empty()); break;
        case View::Listening: update_listening(); break;
        case View::When: update_when(); break;
        case View::Card: update_card(); break;
        default: break;
    }
}

static void close(Brain &b) {
    listen_stop(false);
    leave_view();
    // They saw it and went back, so it needn't call again.
    if (!swapping && view == View::Card && card.any && b.display() == DisplayMode::Awake && b.ringing() == Ringing::No) later(b).not_now(b.platform(), card.item);
    card.any = false;
    editing = false;
    turning = false;
    view = View::Home;
    later(b).notice.clear();
}

static void pointer(Brain &b, bool down, int x, int y) {
    static bool was_down = false, moved = false;
    static int sx, sy;
    if (!down) {
        was_down = false;
        pick.dragging = false;
        if (view == View::Listening || mic.on) listen_stop(true);
        return;
    }
    if (!was_down) {
        was_down = true;
        moved = false;
        sx = x; sy = y;
        home.drag_from = home.first;
        // A little above and below the line counts too.
        pick.dragging = view == View::When && y >= LINE_Y - 2 && y <= LINE_Y + LINE_H + 4;
    }
    if (pick.dragging && view == View::When) {
        const int minute = LV_CLAMP(0, (x - LINE_X) * DAY / LINE_W, DAY - SNAP);
        set_when(when / DAY * DAY + (minute + SNAP / 2) / SNAP * SNAP);
        return;
    }
    if (view == View::Home && sy >= ROWS_Y && sy < 232) {
        const int to = LV_CLAMP(0, home.drag_from + (sy - y + (sy > y ? 27 : -27)) / (ROW_H + ROW_GAP), LV_MAX(0, (int)later(b).items().size() - ROWS));
        if (to != home.first) { home.first = to; sound_play(Sfx::Change); }
    }
    // A drag is not a tap on whatever it started on.
    if (!moved && LV_MAX(abs(x - sx), abs(y - sy)) >= 24) {
        moved = true;
        for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) lv_indev_wait_release(i);
    }
}

const FeatureScreen say_later_screen = {"later", "Say it later", create, update, close, pointer};

// ---- On the clock page ----

static struct { lv_obj_t *box, *bubble, *parcel, *time; bool glowing = false; } shelf;
static constexpr int SHELF_X = 366, SHELF_Y = 200;

void say_later_shelf_create(Brain &b, lv_obj_t *page) {
    shelf.box = box(page, SHELF_X, SHELF_Y, 112, 62);
    lv_obj_add_flag(shelf.box, LV_OBJ_FLAG_CLICKABLE);
    shelf.bubble = art(shelf.box, false, 36, 24, 3);
    shelf.parcel = art(shelf.box, true, 36, 24, 3);
    shelf.time = label(shelf.box, "", COLOR_GOLD);
    lv_obj_align(shelf.time, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_event_cb(shelf.box, [](lv_event_t *e) {
        Brain &b = *(Brain *)lv_event_get_user_data(e);
        sound_play(Sfx::Click);
        to_card = !later(b).to_hear(b).empty();
        if (!more_show("later")) to_card = false;
    }, LV_EVENT_CLICKED, &b);
    show(shelf.box, false);
}

static void say_later_call(Brain &b, SayLater &l) {
    // Not over someone else's sound or finger, nor while they are busy elsewhere.
    const uint32_t still = lv_disp_get_inactive_time(nullptr);
    const bool elsewhere = b.pal.reading() || (more_open() && strcmp(more_open_tag(), "later"));
    const bool on_card = more_open() && !strcmp(more_open_tag(), "later") && view == View::Card;
    l.hold(playing() || still < 1500 || ((elsewhere || on_card) && still < 20000));

    static unsigned heard = 0;
    const SayLater::Call &c = l.call();
    if (c.count == heard || b.display() != DisplayMode::Awake) return;  // it lights up a moment later
    heard = c.count;
    if (b.ringing() != Ringing::No) return;  // the alarm got there first, so it will call again
    const Item *i = l.find(c.id, c.way);
    if (!i) return;
    if (c.chime) {
        static const Note mine[] = {{659, 120, 5}, {880, 120, 5}, {1175, 260, 5}, {0, 180, 0}};
        static const Note parcel[] = {{784, 90, 5}, {1046, 90, 5}, {0, 60, 0}, {1318, 90, 5}, {1568, 240, 5}, {0, 180, 0}};
        static const Note night[] = {{659, 160, 2}, {880, 300, 2}, {0, 180, 0}};
        b.quiet() ? sound_notes(night, 3) : i->own() ? sound_notes(mine, 4) : sound_notes(parcel, 6);
    }
    swapping = true;
    more_close();
    swapping = false;
    card.item = *i;
    card.any = true;
    card.speak = c.speak;
    to_card = true;
    if (!more_show("later")) to_card = false;
}

void say_later_shelf_update(Brain &b) {
    SayLater *l = (SayLater *)b.features.find("later");
    if (!l || b.features.off()) return show(shelf.box, false);

    say_later_call(b, *l);
    static uint32_t last = 0;
    if (lv_tick_elaps(last) < 200) return;
    last = lv_tick_get();
    const int32_t now = SayLater::wall(b);
    const std::vector<Item> waiting = l->to_hear(b);
    const Item *next = waiting.empty() ? nullptr : &waiting.front();
    std::vector<Item> all;
    if (!next && now >= 0 && !l->items().empty()) {
        all = l->in_order(b);
        for (const Item &i : all) if (i.way != Way::Sent && i.when - now < DAY) { next = &i; break; }
    }
    show(shelf.box, next != nullptr);
    if (next) {
        const bool parcel = next->way == Way::Theirs && !next->opened;
        show(shelf.parcel, parcel);
        show(shelf.bubble, !parcel);
        set_text(shelf.time, waiting.empty() ? SayLater::time_text(next->when) : parcel ? "OPEN ME" : "TAP ME");
        lv_obj_set_y(shelf.box, b.pal.unread() ? SHELF_Y - 16 : SHELF_Y);  // the red NEW button goes below
        if (shelf.glowing != !waiting.empty()) {
            shelf.glowing = !waiting.empty();
            lv_anim_del(shelf.time, nullptr);
            lv_obj_set_style_opa(shelf.time, LV_OPA_COVER, 0);
            if (shelf.glowing) pulse(shelf.time);
        }
    }
}
