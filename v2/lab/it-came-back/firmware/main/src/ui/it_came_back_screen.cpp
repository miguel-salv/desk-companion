// The box of kept messages, and one of them opened up.
#include <cstdlib>
#include "../audio/sound.h"
#include "../core/doodle.h"
#include "../core/it_came_back.h"
#include "it_came_back.h"
#include "kirby.h"
#include "letters.h"
#include "more.h"
#include "pages.h"
#include "voice_screen.h"

enum class View { Box, One, LetGo, Before };
static constexpr int ACROSS = 3, DOWN = 2, EACH = ACROSS * DOWN;
static constexpr int CARD_W = 148, CARD_H = 100, CARD_GAP = 6, TOP = 52;

static ItCameBack &back(Brain &b) { return *(ItCameBack *)b.features.find("back"); }

// ---- A doodle at any size, drawn into its own pixels ----

class SmallPaper {
public:
    void create(lv_obj_t *parent, int x, int y, int w, int h) {
        w_ = w; h_ = h;
        pixels_ = (lv_color_t *)malloc(sizeof(lv_color_t) * w * h);
        if (!pixels_) return;
        for (int i = 0; i < w * h; i++) pixels_[i] = COLOR_PANEL;
        canvas_ = lv_canvas_create(parent);
        lv_canvas_set_buffer(canvas_, pixels_, w, h, LV_IMG_CF_TRUE_COLOR);
        lv_obj_set_pos(canvas_, x, y);
    }
    void destroy() {  // after the page it is on has gone
        free(pixels_);
        pixels_ = nullptr;
        canvas_ = nullptr;
    }
    void line(Doodle::Point a, Doodle::Point b, int colour) {
        if (!pixels_) return;
        const int ax = a.x * w_ / Doodle::W, ay = a.y * h_ / Doodle::H, bx = b.x * w_ / Doodle::W, by = b.y * h_ / Doodle::H;
        const int r = LV_MAX(1, 3 * w_ / Doodle::W), steps = LV_MAX(LV_MAX(abs(bx - ax), abs(by - ay)), 1);
        const lv_color_t c = ink(colour);
        for (int i = 0; i <= steps; i++) dot(ax + (bx - ax) * i / steps, ay + (by - ay) * i / steps, r, c);
        lv_area_t at;
        lv_obj_get_coords(canvas_, &at);
        const lv_area_t part = {(lv_coord_t)(at.x1 + LV_MIN(ax, bx) - r), (lv_coord_t)(at.y1 + LV_MIN(ay, by) - r),
                                (lv_coord_t)(at.x1 + LV_MAX(ax, bx) + r), (lv_coord_t)(at.y1 + LV_MAX(ay, by) + r)};
        lv_obj_invalidate_area(canvas_, &part);
    }
    void draw(const Doodle &d) {
        for (const auto &s : d.strokes)
            for (size_t i = 0; i < s.points.size(); i++) line(s.points[i ? i - 1 : 0], s.points[i], s.colour);
    }

private:
    void dot(int cx, int cy, int r, lv_color_t c) {
        for (int y = LV_MAX(cy - r, 0); y <= LV_MIN(cy + r, h_ - 1); y++)
            for (int x = LV_MAX(cx - r, 0); x <= LV_MIN(cx + r, w_ - 1); x++)
                if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + 1) pixels_[y * w_ + x] = c;
    }
    int w_ = 0, h_ = 0;
    lv_color_t *pixels_ = nullptr;
    lv_obj_t *canvas_ = nullptr;
};

// ---- What is on screen ----

static struct {
    lv_obj_t *page = nullptr, *all = nullptr, *play = nullptr;
    View view = View::Box;
    int at = 0;               // which page of the box
    uint64_t id = 0;          // which one is open
    bool rebuild = false, from_star = false, for_room = false;
    bool sure = false, both = false;  // answered, so do it on the next loop
    unsigned version = 0;
    SmallPaper paper[EACH];
    Doodle doodle;
    size_t stroke = 0, point = 0;
    VoicePlayer voice;
    Kirby kirby;
    bool has_kirby = false, talking = false, hello = false;
} s;
static struct { bool down = false, moved = false; int x = 0, y = 0; } drag;

static void go(View v) { s.view = v; s.rebuild = true; }
static void open_one(uint64_t id) { s.id = id; go(View::One); }

static const Note opened_notes[] = {{659, 130, 3}, {0, 40, 0}, {988, 130, 3}, {0, 40, 0}, {831, 300, 3}};

static std::string plain(std::string t) {
    for (char &c : t) if (c < 32 || c > 126) c = '?';  // all the letters we have
    return t;
}

static lv_obj_t *words(const char *text, lv_color_t colour, int y, bool large = false) {
    lv_obj_t *l = label(s.all, text, colour, large);
    lv_obj_set_width(l, SCREEN_W - 2 * MARGIN);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(l, 8, 0);
    lv_obj_set_pos(l, MARGIN, y);
    return l;
}

// A button with a line under its name to say what it does.
static void choice(const char *name, const char *meaning, int y, Fill fill, std::function<void()> tapped) {
    lv_obj_t *b = button(s.all, name, 24, y, SCREEN_W - 48, 62, fill, std::move(tapped));
    lv_obj_align(lv_obj_get_child(b, 0), LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_align(label(b, meaning, COLOR_GOLD), LV_ALIGN_BOTTOM_MID, 0, -7);
}

// ---- The box ----

static void card(Brain &b, const ItCameBack::Item &i, int n) {
    const uint64_t id = i.id;
    lv_obj_t *c = button(s.all, "", 12 + n % ACROSS * (CARD_W + CARD_GAP), TOP + n / ACROSS * (CARD_H + CARD_GAP), CARD_W, CARD_H,
                         Fill::Pink, [id] { open_one(id); }, false);
    lv_obj_set_style_bg_color(c, COLOR_PANEL, 0);
    const std::string body = i.kind == Kind::Voice ? "" : back(b).body(b.platform(), i);  // voices are big: no need to read them yet
    Doodle d;
    if (i.kind == Kind::Doodle && d.decode(body)) {
        s.paper[n].create(c, 6, 2, 132, 73);
        s.paper[n].draw(d);
    } else if (i.kind == Kind::Voice) {
        static const int heights[] = {10, 22, 34, 18, 40, 28, 14, 30, 44, 24, 12, 26, 16, 8};
        for (int k = 0; k < 14; k++) {
            const int h = heights[(k + id % 14) % 14];
            lv_obj_t *bar = box(c, 18 + k * 8, 38 - h / 2, 4, h);
            lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(bar, COLOR_PINK, 0);
        }
    } else {
        lv_obj_t *t = label(c, plain(body.empty() ? "?" : body).c_str(), COLOR_CREAM);
        lv_obj_set_size(t, CARD_W - 20, 64);
        lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_line_space(t, 5, 0);
        lv_obj_set_pos(t, 8, 8);
    }
    const std::string foot = ItCameBack::short_date(i);
    lv_obj_set_pos(label(c, foot.c_str(), COLOR_GOLD), 8, 77);
}

static void build_box(Brain &b) {
    ItCameBack &f = back(b);
    const std::vector<uint64_t> all = f.box();
    const int pages = LV_MAX(1, ((int)all.size() + EACH - 1) / EACH);
    s.at = LV_CLAMP(0, s.at, pages - 1);
    corner_title(s.all, s.for_room ? "LET ONE GO TO MAKE ROOM" : "THE BOX");
    if (!s.for_room && !all.empty())
        button(s.all, f.paused() ? "Stars: off" : "Stars: on", 236, 6, 152, 36, f.paused() ? Fill::Bronze : Fill::Pink,
               [&b] { back(b).pause(b.platform(), !back(b).paused()); s.rebuild = true; }, false);
    if (all.empty()) {
        words("NOTHING IN HERE YET", COLOR_GOLD, 78, true);
        words("WHEN A MESSAGE MAKES YOU\nSMILE, TAP KEEP.\n\nWEEKS LATER, ONE OF THEM\nFLOATS DOWN BY THE TIME.", COLOR_CREAM, 124);
        return;
    }
    for (int n = 0; n < EACH && s.at * EACH + n < (int)all.size(); n++) card(b, *f.find(all[s.at * EACH + n]), n);
    if (pages > 1) {
        button(s.all, "<", 340, 266, 60, 46, Fill::Bronze, [pages] { s.at = (s.at + pages - 1) % pages; s.rebuild = true; });
        button(s.all, ">", 408, 266, 60, 46, Fill::Bronze, [pages] { s.at = (s.at + 1) % pages; s.rebuild = true; });
    }
    const char *foot = s.for_room ? "YOUR MESSAGE WAITS" : f.paused() ? "NOTHING COMES BACK" : f.almost_full() ? "NEARLY FULL" : f.none_yet() ? "WAIT A FEW WEEKS" : "";
    lv_obj_set_pos(label(s.all, foot, COLOR_CREAM), MARGIN, 281);
}

// ---- One of them ----

static void build_one(Brain &b) {
    ItCameBack &f = back(b);
    const ItCameBack::Item *i = f.find(s.id);
    if (!i) return go(View::Box);
    lv_obj_set_pos(label(s.all, ItCameBack::when(*i, b.utc()).c_str(), COLOR_GOLD), MARGIN, 8);
    std::string who = i->mine ? "FROM YOU" : "FROM THEM";
    const std::string year = ItCameBack::year(*i, b.utc());
    if (!year.empty()) who = year + ", " + who;
    lv_obj_set_pos(label(s.all, who.c_str(), COLOR_PINK), MARGIN, 30);

    const std::string body = f.body(b.platform(), *i);
    Voice v;
    s.doodle.clear();
    s.stroke = s.point = 0;
    s.talking = i->kind == Kind::Voice && voice_unpack(body, v);
    if (s.talking) {
        s.voice.create(s.all, 64);
        s.voice.load(v);
        s.play = button(s.all, "Play", 152, 206, 304, 46, Fill::Pink, [] { s.voice.toggle(); }, false);
        if (s.from_star && !b.quiet()) s.voice.toggle();
    } else if (i->kind == Kind::Doodle && s.doodle.decode(body)) {
        s.paper[0].create(s.all, 60, 54, 360, 201);
    } else {
        picture(s.all, &cloud_mid_sprite, 14, 196);
        s.kirby.create(s.all, 8, 84, false);
        s.has_kirby = true;
        lv_obj_t *sheet = box(s.all, 150, 60, SCREEN_W - 150 - MARGIN, 190);
        lv_obj_set_style_bg_color(sheet, COLOR_PANEL, 0);
        lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(sheet, COLOR_GOLD, 0);
        lv_obj_set_style_border_width(sheet, 2, 0);
        lv_obj_t *t = label(sheet, i->kind != Kind::Note || body.empty() ? "THIS ONE CAN'T BE SHOWN" : plain(body).c_str(), COLOR_CREAM, body.size() <= 44);
        lv_obj_set_width(t, SCREEN_W - 150 - MARGIN - 28);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(t, 10, 0);
        lv_obj_center(t);
    }
    button(s.all, "The box", MARGIN, 266, 136, 46, Fill::Bronze, [] { s.from_star = false; go(View::Box); }, false);
    if (b.pal.link.pairing().ready())
        button(s.all, "Reply", 156, 266, 144, 46, Fill::Pink, [] { s.voice.stop(); letters_write_note(); }, false);
    button(s.all, "Let it go", 308, 266, 160, 46, Fill::Bronze, [] { go(View::LetGo); }, false);
}

static void let_go(Brain &b, bool both) {
    back(b).let_go(b.platform(), s.id, both);
    s.from_star = false;
    if (s.for_room) return more_close();
    go(View::Box);
}

static void build_let_go(Brain &b) {
    corner_title(s.all, "LET IT GO FOR GOOD?");
    const bool two = b.pal.link.pairing().ready();
    choice("Only here", "THEIR BOX STAYS AS IT IS", 56, Fill::Pink, [] { s.sure = true; s.both = false; });
    if (two)
        choice("On both clocks", "NEVER COMES BACK ON EITHER", 126, Fill::Pink, [] { s.sure = s.both = true; });
    button(s.all, "Keep it", 24, two ? 200 : 130, SCREEN_W - 48, 50, Fill::Gold, [] { go(View::One); });
    words("NOBODY IS TOLD.\nTHEIR BOX STILL HAS IT.", COLOR_CREAM, 264);
}

// ---- Things kept before the clocks were paired again ----

static void build_before(Brain &b) {
    corner_title(s.all, "KEPT BEFORE PAIRING");
    words("YOU PAIRED AGAIN. ARE THESE\nFROM THE SAME PERSON?", COLOR_CREAM, 50);
    choice("Same person", "BOTH CLOCKS GET THEM BACK", 102, Fill::Pink, [&b] { back(b).same_person(b.platform()); go(View::Box); });
    choice(s.sure ? "Delete them all?" : "Someone new", s.sure ? "TAP AGAIN TO DELETE THEM" : "DELETE THEM HERE", 172, s.sure ? Fill::Red : Fill::Bronze, [&b] {
        if (!s.sure) { s.sure = true; s.rebuild = true; return; }
        s.sure = false;
        back(b).someone_new(b.platform());
        go(View::Box);
    });
    button(s.all, "Decide later", 24, 244, SCREEN_W - 48, 46, Fill::Gold, [] { s.sure = false; go(View::Box); }, false);
    lv_obj_align(label(s.all, "NOTHING IS SENT UNTIL THEN", COLOR_CREAM), LV_ALIGN_TOP_MID, 0, 298);
}

// ---- Putting it together ----

static void clear_page() {
    s.voice.stop();
    if (s.has_kirby) s.kirby.destroy();
    s.has_kirby = s.talking = false;
    s.play = nullptr;
    lv_obj_clean(s.all);
    s.voice = VoicePlayer();
    for (SmallPaper &p : s.paper) p.destroy();
}

static void build(Brain &b) {
    clear_page();
    s.rebuild = false;
    s.version = back(b).version();
    switch (s.view) {
        case View::Box:    build_box(b); break;
        case View::One:    build_one(b); break;
        case View::LetGo:  build_let_go(b); break;
        case View::Before: build_before(b); break;
    }
    if (s.hello && s.has_kirby) s.kirby.wave();
    s.hello = false;
}

static void create(Brain &b, lv_obj_t *page) {
    s.page = page;
    s.all = box(page, 0, 0, SCREEN_W, SCREEN_H);
    s.at = 0;
    s.id = 0;
    s.from_star = s.for_room = s.sure = s.both = s.hello = false;
    s.view = back(b).from_before() ? View::Before : View::Box;
    drag = {};
    build(b);
}

static void close(Brain &b) {
    clear_page();
    if (s.for_room) b.pal.read_next();  // back to the message that is waiting for a place
    s.doodle.clear();
    s.all = s.page = nullptr;
}

static void update(Brain &b) {
    ItCameBack &f = back(b);
    if (s.view == View::LetGo && s.sure) {
        s.sure = false;
        return let_go(b, s.both);
    }
    // Something arrived from the other clock, or was let go there.
    if (s.version != f.version() && !drag.down) {
        s.version = f.version();
        if (s.view == View::Box || (s.view == View::One && !f.find(s.id))) s.rebuild = true;
    }
    if (s.rebuild) build(b);
    if (b.ringing() != Ringing::No || letters_open()) s.voice.stop();
    if (s.talking) {
        s.voice.update();
        set_text(lv_obj_get_child(s.play, 0), s.voice.playing() ? "Stop" : "Play");
    }
    // Nothing else should speak or pop up over these. The rest can be interrupted.
    b.feature_busy(s.for_room || s.view == View::LetGo || s.view == View::Before || (s.talking && s.voice.playing()));

    // Drawn line by line again, the way it was made.
    static uint32_t last = 0;
    if (s.view != View::One || lv_tick_elaps(last) < 16) return;
    last = lv_tick_get();
    for (int n = 0; n < 4 && s.stroke < s.doodle.strokes.size(); n++) {
        const auto &k = s.doodle.strokes[s.stroke];
        s.paper[0].line(k.points[s.point ? s.point - 1 : 0], k.points[s.point], k.colour);
        if (++s.point == k.points.size()) { s.point = 0; s.stroke++; }
    }
}

// A flick turns the page, or goes to the next one along.
static void pointer(Brain &b, bool down, int x, int y) {
    if (down) {
        if (!drag.down) drag = {true, false, x, y};
        if (drag.moved || LV_MAX(abs(x - drag.x), abs(y - drag.y)) < 24) return;
        drag.moved = true;  // so it isn't also a tap on whatever it started on
        for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) lv_indev_wait_release(i);
        return;
    }
    if (!drag.down) return;
    drag.down = false;
    const int dx = x - drag.x;
    if (!drag.moved || abs(dx) < 40 || abs(dx) < abs(y - drag.y)) return;
    const int by = dx < 0 ? 1 : -1;
    const std::vector<uint64_t> all = back(b).box();
    if (s.view == View::Box && (int)all.size() > EACH) {
        const int pages = ((int)all.size() + EACH - 1) / EACH;
        s.at = (s.at + by + pages) % pages;
    } else if (s.view == View::One && !s.from_star && all.size() > 1) {
        for (size_t n = 0; n < all.size(); n++) {
            if (all[n] != s.id) continue;
            const size_t to = (n + all.size() + (size_t)by) % all.size();
            s.at = (int)to / EACH;
            s.id = all[to];
            break;
        }
    } else return;
    s.rebuild = true;
    sound_play(Sfx::Swipe);
}

void back_open_star(Brain &b) {
    const ItCameBack::Item *i = back(b).star(b);
    if (!i || b.ringing() != Ringing::No) return;
    const uint64_t id = i->id;
    if (!more_show("back")) return;
    s.from_star = s.hello = true;
    open_one(id);
    back(b).opened(b.platform());
    if (i->kind != Kind::Voice) sound_notes(opened_notes, 5);
    build(b);
}

void back_open_for_room(Brain &b) {
    b.pal.put_down();
    if (!more_show("back")) return;
    s.for_room = true;
    go(View::Box);
}

extern const FeatureScreen back_screen = {"back", "It came back", create, update, close, pointer};
