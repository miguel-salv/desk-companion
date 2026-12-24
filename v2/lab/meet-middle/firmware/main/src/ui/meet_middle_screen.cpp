#include "meet_middle_screen.h"
#include <cmath>
#include "../audio/sound.h"
#include "../core/meet_middle.h"
#include "kirby.h"
#include "letters.h"
#include "more.h"

static constexpr int CX = SCREEN_W / 2, NOTE_W = 64, NOTE_H = 44, NOTE_L = 92, NOTE_R = SCREEN_W - 92;
static constexpr int WORD_Y = 96, SKY_Y = 160, FRAME_MS = 50;  // the moment they open

enum class View { None, Table, Write, Opening, Sky, One, Rest };
static View view = View::None, want = View::None;
static Brain *brain;
static lv_obj_t *stage, *scene;
static Kirby kirby;
static bool has_kirby = false, solo = false, sending = false;
static unsigned drawn_version = 0;
static std::string flash;  // said once, on the table

static MeetMiddle &mm() { return *(MeetMiddle *)brain->features.find("middle"); }
static bool linked() { return brain->pal.link.pairing().ready(); }
static void go(View v) { want = v; }  // from a button: the page is rebuilt once its tap is over

// ---- Shapes, all drawn in code ----

struct Shape {
    enum Kind { Dots, Folded, Empty, Star, Big } kind;
    int x, y, x2, y2;   // Star: x2 is its size
    lv_color_t color;
    std::string text = "";
};
static std::vector<Shape> shapes;

static void fill(lv_draw_ctx_t *ctx, int x, int y, int w, int h, lv_color_t c, int border = 0) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = d.border_color = c;
    d.border_width = (lv_coord_t)border;
    if (border) d.bg_opa = LV_OPA_TRANSP;
    const lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
    lv_draw_rect(ctx, &d, &a);
}

static void dots(lv_draw_ctx_t *ctx, int x, int y, int x2, int y2, lv_color_t c, int gap = 9) {
    const float dx = (float)(x2 - x), dy = (float)(y2 - y), n = floorf(sqrtf(dx * dx + dy * dy) / (float)gap);
    for (int i = 1; i < (int)n; i++) fill(ctx, x + (int)(dx * (float)i / n) - 1, y + (int)(dy * (float)i / n) - 1, 3, 3, c);
}

static void sparkle(lv_draw_ctx_t *ctx, int x, int y, int size, lv_color_t c) {
    fill(ctx, x - size, y - 1, size * 2 + 1, 3, c);
    fill(ctx, x - 1, y - size, 3, size * 2 + 1, c);
    fill(ctx, x - size / 2, y - size / 2, size / 2 * 2 + 1, size / 2 * 2 + 1, c);
}

static const lv_font_t *big_font(size_t letters) { return letters <= 9 ? &phos_font_24 : &phos_font_16; }

// Pixel letters at twice their size.
static void big_text(lv_draw_ctx_t *ctx, const std::string &s, int cx, int cy, lv_color_t c) {
    const lv_font_t *f = big_font(s.size());
    const int one = lv_font_get_glyph_width(f, 'A', 'A') * 2, high = f->line_height * 2;
    int x = cx - one * (int)s.size() / 2;
    for (char l : s) {
        lv_font_glyph_dsc_t g;
        const uint8_t *bits = lv_font_get_glyph_dsc(f, &g, (uint32_t)l, 0) ? lv_font_get_glyph_bitmap(f, (uint32_t)l) : nullptr;
        const int top = cy - high / 2 + (f->line_height - g.box_h - g.ofs_y) * 2;
        if (bits) for (int r = 0; r < g.box_h; r++) for (int i = 0, from = -1; i <= g.box_w; i++) {
            const int at = r * g.box_w + i;
            const bool on = i < g.box_w && bits[at / 8] >> (7 - at % 8) & 1;
            if (on && from < 0) from = i;
            if (!on && from >= 0) { fill(ctx, x + (g.ofs_x + from) * 2, top + r * 2, (i - from) * 2, 2, c); from = -1; }
        }
        x += one;
    }
}

static void draw_scene(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    for (const Shape &s : shapes) switch (s.kind) {
        case Shape::Dots: dots(ctx, s.x, s.y, s.x2, s.y2, s.color); break;
        case Shape::Star: sparkle(ctx, s.x, s.y, s.x2, s.color); break;
        case Shape::Big: big_text(ctx, s.text, s.x, s.y, s.color); break;
        case Shape::Empty: {  // where a note will lie
            const int l = s.x - NOTE_W / 2, t = s.y - NOTE_H / 2, r = l + NOTE_W, b = t + NOTE_H;
            dots(ctx, l, t, r, t, s.color); dots(ctx, l, b, r, b, s.color);
            dots(ctx, l, t, l, b, s.color); dots(ctx, r, t, r, b, s.color);
            break;
        }
        case Shape::Folded: {
            const int l = s.x - NOTE_W / 2, t = s.y - NOTE_H / 2;
            fill(ctx, l, t, NOTE_W, NOTE_H, COLOR_CREAM);
            for (int i = 0; i < NOTE_W / 2; i += 2) {  // the flap
                fill(ctx, l + i, t + i * 3 / 4, 2, 3, lv_color_make(150, 110, 120));
                fill(ctx, l + NOTE_W - 2 - i, t + i * 3 / 4, 2, 3, lv_color_make(150, 110, 120));
            }
            fill(ctx, l, t, NOTE_W, NOTE_H, s.color, 3);
            sparkle(ctx, s.x, t + NOTE_H / 2 + 2, 6, s.color);
            break;
        }
    }
}

static void redraw(int top, int bottom) {
    const lv_area_t a = {0, (lv_coord_t)top, SCREEN_W - 1, (lv_coord_t)bottom};
    lv_obj_invalidate_area(scene, &a);
}

// Each round is a star on either side, and where they met is the bright one in
// the middle. Heights come from the words, so one clock shows the other's mirrored.
static void constellation(const Meeting &m, int cx, int cy, int w, int h, int stars = 99) {
    const int n = (int)m.me.size(), bright = h > 50 ? 11 : 7, small = h > 50 ? 5 : 3;
    for (int side = -1; side <= 1; side += 2) {
        const auto &words = side < 0 ? m.me : m.them;
        auto at = [&](int i, int &x, int &y) {
            x = cx + side * (w / 2) * (n - 1 - i) / LV_MAX(n - 1, 1);
            y = i == n - 1 ? cy : cy + (int)(word_hash(words[(size_t)i]) % (uint32_t)h) - h / 2;
        };
        const lv_color_t c = side < 0 ? COLOR_GOLD : COLOR_PINK;
        for (int i = n - 2; i >= 0 && n - 1 - i <= stars; i--) {
            int x, y, x2, y2;
            at(i, x, y);
            at(i + 1, x2, y2);
            shapes.push_back({Shape::Dots, x, y, x2, y2, c});
            shapes.push_back({Shape::Star, x, y, small, 0, c});
        }
    }
    shapes.push_back({Shape::Star, cx, cy, bright, 0, COLOR_CREAM});
}

// ---- Bits of page ----

static lv_obj_t *centred(const std::string &text, int y, lv_color_t c) {
    lv_obj_t *l = label(stage, text.c_str(), c);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(l, 6, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

// Two words with a thread between them. The gap closes as the rounds go by.
static void pair_of_words(const std::string &l, const std::string &r, int y, int gap, bool latest, bool faint = true) {
    const bool large = latest && LV_MAX(l.size(), r.size()) <= 8;
    const int one = large ? 24 : 16, left = LV_MAX(4, CX - gap / 2 - one * (int)l.size());
    const int right = LV_MIN(SCREEN_W - 4, CX + gap / 2 + one * (int)r.size()) - one * (int)r.size();
    lv_obj_t *a = label(stage, l.c_str(), COLOR_GOLD, large), *b = label(stage, r.c_str(), COLOR_PINK, large);
    lv_obj_set_pos(a, left, y);
    lv_obj_set_pos(b, right, y);
    if (!latest && faint) for (lv_obj_t *o : {a, b}) lv_obj_set_style_text_opa(o, LV_OPA_80, 0);
    shapes.push_back({Shape::Dots, left + one * (int)l.size(), y + one / 2, right, y + one / 2, COLOR_CREAM});
}

// Level with Back, but easier to hit than it looks.
static lv_obj_t *top_button(const char *text, int x, int w, Fill f, std::function<void()> tapped) {
    lv_obj_t *b = button(stage, text, x, 6, w, 36, f, std::move(tapped), false);
    lv_obj_set_ext_click_area(b, 4);
    return b;
}

static void add_kirby(int y) {
    kirby.create(stage, CX - KIRBY_SIZE / 2, y, false);
    has_kirby = true;
}

// ---- The table ----

static void build_table() {
    MeetMiddle &m = mm();
    const WordGame &g = m.game(solo);
    const bool playing = g.n && !g.over(), ready = m.unopened(solo) || m.new_meeting(), mine = playing && g.me.size() > m.shown(solo);
    const bool theirs = m.their_word_is_in(solo) || (playing && g.them.size() > m.shown(solo));
    const size_t rounds = m.shown(solo);
    corner_title(stage, "HALFWAY");
    if (linked()) top_button(solo ? "Us two" : "Kirby", 264, 120, Fill::Bronze, [] { solo = !solo; go(View::Table); });

    std::string say, more;
    if (ready) say = "BOTH WORDS ARE IN";
    else if (g.met) { say = "LAST TIME: " + (g.me.back().size() <= g.them.back().size() ? g.me.back() : g.them.back()); more = "THE NEXT ONE STARTS WITH\nANY WORD AT ALL."; }
    else if (g.resting) { say = "THAT ONE IS RESTING"; more = "NOBODY LOST. A NEW ONE STARTS\nWITH ANY WORD AT ALL."; }
    else if (g.waiting()) say = "NO RUSH. IT WILL KEEP.";
    else if (m.can_count(solo)) say = "NEARLY! IS IT ONE WORD?";
    else if (rounds >= WordGame::MAX_ROUNDS) say = "A LONG WAY! LET IT REST";
    else if (rounds && solo && !knows_word(g.me[rounds - 1])) say = g.me[rounds - 1] + " IS NEW TO KIRBY";
    else if (rounds) say = "WHAT LIES BETWEEN?";
    else say = "START WITH ANY WORD";
    if (!flash.empty()) { say = flash; flash.clear(); }
    centred(say, 54, COLOR_CREAM);
    if (!rounds && more.empty() && !ready) {
        more = solo ? "KIRBY WRITES HIS FIRST AND\nNEVER PEEKS. HE KNOWS " + std::to_string(known_words()) + "\nEVERYDAY WORDS, NO MORE."
                    : "YOU EACH HIDE A WORD. THEY\nOPEN TOGETHER. THEN LOOK FOR\nONE BETWEEN, UNTIL YOU MEET.";
    }
    if (!more.empty()) centred(more, 80, COLOR_PINK);
    else if (playing || ready) for (size_t back = 0; back < 3 && back < rounds && !g.over(); back++) {
        const size_t i = rounds - 1 - back;
        pair_of_words(g.me[i], g.them[i], back == 0 ? 116 : back == 1 ? 96 : 77, back == 0 ? 40 : back == 1 ? 90 : 150, back == 0);
    }

    add_kirby(142);
    shapes.push_back({mine || ready ? Shape::Folded : Shape::Empty, NOTE_L, 184, 0, 0, COLOR_GOLD});
    shapes.push_back({theirs || ready ? Shape::Folded : Shape::Empty, NOTE_R, 184, 0, 0, COLOR_PINK});
    sending = !solo && mine && m.on_its_way(*brain);
    const char *const under[] = {"YOU", solo ? "KIRBY" : "THEM", sending ? "ON ITS WAY" : ""};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *l = label(stage, under[i], i == 0 ? COLOR_GOLD : i == 1 ? COLOR_PINK : COLOR_CREAM);
        lv_obj_align(l, LV_ALIGN_TOP_MID, (i == 1 ? NOTE_R : NOTE_L) - CX, i == 2 ? 236 : 214);
    }

    if (!m.seen_meetings().empty()) button(stage, "Sky", 12, 264, 96, 48, Fill::Bronze, [] { go(View::Sky); }, false);
    if (ready) pulse(button(stage, "Open them", 120, 264, 240, 48, Fill::Gold, [] { go(View::Opening); }, false));
    else if (m.can_write(solo)) button(stage, g.n && g.over() ? "New word" : "Hide a word", 120, 264, 240, 48, Fill::Pink, [] { go(View::Write); }, false);
    if (ready) return;
    if (m.can_count(solo)) button(stage, "It is!", 372, 264, 96, 48, Fill::Gold, [] {
        if (!mm().count_it(brain->platform(), *brain, solo)) flash = "COULDN'T SAVE. TRY AGAIN.";
        go(mm().new_meeting() ? View::Opening : View::Table);
    }, false);
    else if (m.can_rest(solo)) button(stage, "Rest", 372, 264, 96, 48, Fill::Bronze, [] { go(View::Rest); }, false);
}

static void build_rest() {
    corner_title(stage, "HALFWAY");
    centred("LET THIS ONE REST?", 84, COLOR_CREAM);
    centred(solo ? "NOBODY LOSES. IT JUST STOPS\nHERE, AND KIRBY WON'T MIND." : "NOBODY LOSES. IT JUST STOPS\nHERE, ON BOTH CLOCKS.", 124, COLOR_PINK);
    button(stage, "Keep going", 24, 216, 208, 56, Fill::Pink, [] { go(View::Table); }, false);
    button(stage, "Let it rest", 248, 216, 208, 56, Fill::Bronze, [] {
        if (!mm().rest(brain->platform(), *brain, solo) && mm().can_rest(solo)) flash = "COULDN'T SAVE. TRY AGAIN.";
        go(View::Table);
    }, false);
}

// ---- Hiding a word ----

static const char *const KEYS[] = {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n", "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
                                   "Z", "X", "C", "V", "B", "N", "M", "DEL", "\n", "SPACE", ""};
static struct { lv_obj_t *text, *line, *keys, *ideas; MeetMiddle::Turn turn; std::vector<std::string> words; const char *map[7]; bool picking; } pen;

static void draft_changed(const char *say) {
    set_text(pen.text, mm().draft + (mm().draft.size() < MeetMiddle::LONGEST ? "_" : ""));
    set_text(pen.line, say);
}

static void use_map(bool ideas) {
    pen.picking = ideas;
    if (ideas) {
        pen.words = mm().ideas(solo);
        int n = 0;
        for (size_t i = 0; i < pen.words.size(); i++) { if (i) pen.map[n++] = "\n"; pen.map[n++] = pen.words[i].c_str(); }
        pen.map[n] = "";
    }
    lv_btnmatrix_set_map(pen.keys, ideas ? pen.map : (const char **)KEYS);
    lv_btnmatrix_set_btn_ctrl_all(pen.keys, LV_BTNMATRIX_CTRL_NO_REPEAT);
    if (!ideas) {
        lv_btnmatrix_set_btn_width(pen.keys, 26, 2);
        lv_btnmatrix_clear_btn_ctrl(pen.keys, 26, LV_BTNMATRIX_CTRL_NO_REPEAT);
    }
    button_set(pen.ideas, ideas ? "Keys" : "Ideas", Fill::Bronze);
}

static void key_pressed(lv_event_t *) {
    const uint16_t id = lv_btnmatrix_get_selected_btn(pen.keys);
    if (id == LV_BTNMATRIX_BTN_NONE) return;
    const std::string key = lv_btnmatrix_get_btn_text(pen.keys, id);
    std::string &d = mm().draft;
    sound_play(Sfx::Change);
    if (pen.picking) { d = key; use_map(false); }
    else if (key == "DEL") { if (!d.empty()) d.pop_back(); }
    else if (d.size() < MeetMiddle::LONGEST && (key != "SPACE" || (!d.empty() && d.back() != ' '))) d += key == "SPACE" ? " " : key;
    draft_changed("ONCE HIDDEN, IT STAYS PUT.");
}

static void hide_word() {
    MeetMiddle &m = mm();
    switch (m.lock(brain->platform(), *brain, solo, pen.turn, m.draft)) {
        case MeetMiddle::Lock::Ok:
            sound_play(Sfx::Place);
            go(View::Table);
            break;
        case MeetMiddle::Lock::Empty: draft_changed("ANY WORD WILL DO."); break;
        case MeetMiddle::Lock::Used: draft_changed("THAT ONE IS ON THE TRAIL."); break;
        case MeetMiddle::Lock::NotSaved: draft_changed("COULDN'T SAVE. TRY AGAIN."); break;
        case MeetMiddle::Lock::Changed: flash = "SOMETHING CHANGED. LOOK!"; go(View::Table); break;
    }
}

static void build_write() {
    MeetMiddle &m = mm();
    const WordGame &g = m.game(solo);
    pen.turn = m.turn(solo);
    top_button("Cancel", 12, 112, Fill::Bronze, [] { go(View::Table); });
    pen.ideas = top_button("Ideas", 132, 96, Fill::Bronze, [] {
        use_map(!pen.picking);
        draft_changed(!pen.picking ? "ONCE HIDDEN, IT STAYS PUT." : solo ? "ONE MIGHT EVEN BE KIRBY'S." : "THEY CAN SEE THE SAME THREE.");
    });
    top_button("Hide it", 236, 152, Fill::Pink, hide_word);
    const size_t n = g.over() ? 0 : g.opened();
    if (n) {
        const std::string &a = g.me[n - 1], &b = g.them[n - 1];
        const int wide = 16 * (int)(a.size() + b.size()) + 48, x = CX - wide / 2;
        lv_obj_set_pos(label(stage, a.c_str(), COLOR_GOLD), x, 56);
        lv_obj_set_pos(label(stage, b.c_str(), COLOR_PINK), x + wide - 16 * (int)b.size(), 56);
        shapes.push_back({Shape::Dots, x + 16 * (int)a.size(), 64, x + wide - 16 * (int)b.size(), 64, COLOR_CREAM});
    } else centred("ANY WORD TO START WITH", 56, COLOR_PINK);
    pen.text = label(stage, "", COLOR_CREAM, true);
    lv_obj_align(pen.text, LV_ALIGN_TOP_MID, 0, 84);
    pen.line = centred("", 118, COLOR_GOLD);
    pen.keys = letter_keys(stage, key_pressed);
    use_map(false);
    draft_changed("ONCE HIDDEN, IT STAYS PUT.");
}

// ---- Opening them, and the moment they meet ----

// Two voices, one from below and one from above, that end on the same note.
static const Note closing_in[] = {{262, 112, 4}, {1047, 112, 3}, {294, 112, 4}, {880, 112, 3}, {349, 112, 5}, {784, 112, 4}, {392, 112, 5}, {587, 112, 5},
                                  {523, 420, 6}, {0, 60, 0}, {659, 110, 5}, {784, 110, 5}, {1047, 380, 5}};
static const Note not_yet[] = {{440, 90, 3}, {523, 140, 3}};
static constexpr int UNFOLD_MS = 700, LETTER_MS = 170, HOLD_MS = 700, SLIDE_MS = 900, BURST_MS = 800, STAR_MS = 220;

static struct {
    std::string a, b;
    Meeting m;
    bool met, agreed;
    lv_obj_t *left, *right, *title, *line;
    int x_a, x_b, letters, step;  // step: how much has been done
    uint32_t began, frame;
} act;

static void build_opening() {
    MeetMiddle &m = mm();
    const WordGame &g = m.game(solo);
    act = {};
    const Meeting *found = nullptr;
    if (m.unopened(solo) && !g.met) { act.a = g.me[g.opened() - 1]; act.b = g.them[g.opened() - 1]; }
    else if (m.unopened(solo)) { for (const Meeting &x : m.meetings()) if (x.n == g.n && x.kirby == solo) found = &x; }
    else found = m.new_meeting();
    if (found) { act.met = true; act.m = *found; act.a = found->me.back(); act.b = found->them.back(); act.agreed = same_word(act.a, act.b) == Same::No; }
    if (act.a.empty()) { go(View::Table); return; }
    act.title = centred("TOGETHER NOW", 48, COLOR_CREAM);
    const lv_font_t *f = big_font(LV_MAX(act.a.size(), act.b.size()));
    const int one = f == &phos_font_24 ? 24 : 16;
    act.left = label(stage, "", COLOR_GOLD, one == 24);
    act.right = label(stage, "", COLOR_PINK, one == 24);
    act.x_a = 120 - one * (int)act.a.size() / 2;
    act.x_b = 360 - one * (int)act.b.size() / 2;
    lv_obj_set_pos(act.left, act.x_a, WORD_Y - one / 2);
    lv_obj_set_pos(act.right, act.x_b, WORD_Y - one / 2);
    act.line = centred("", 126, COLOR_GOLD);
    add_kirby(186);
    shapes.push_back({Shape::Folded, 120, WORD_Y, 0, 0, COLOR_GOLD});
    shapes.push_back({Shape::Folded, 360, WORD_Y, 0, 0, COLOR_PINK});
    act.began = act.frame = lv_tick_get();
}

static void opening_done() {  // only now does it count as seen
    if (act.met) mm().celebrated(brain->platform(), act.m.n, act.m.kirby);
    const WordGame &g = mm().game(act.met ? act.m.kirby : solo);
    if (!act.met || g.n == act.m.n) mm().opened_it(brain->platform(), act.met ? act.m.kirby : solo);
}

static void update_opening() {
    if (lv_tick_elaps(act.frame) < FRAME_MS) return;
    act.frame = lv_tick_get();
    int t = (int)(act.frame - act.began) - UNFOLD_MS;
    if (t < 0) return;
    if (!act.step) {
        act.step = 1;
        shapes.clear();
        redraw(WORD_Y - 30, WORD_Y + 30);
    }
    const int longest = (int)LV_MAX(act.a.size(), act.b.size());
    if (act.letters < longest) {
        const int n = LV_MIN(longest, t / LETTER_MS + 1);
        if (n == act.letters) return;
        act.letters = n;
        set_text(act.left, act.a.substr(0, (size_t)n));
        set_text(act.right, act.b.substr(0, (size_t)n));
        sound_play(Sfx::Change);
        return;
    }
    t -= longest * LETTER_MS + HOLD_MS;
    if (t < 0) return;
    if (!act.met) {
        if (act.step == 1) { act.step = 2; sound_notes(not_yet, 2); set_text(act.title, "NOT YET. A STEP CLOSER?"); }
        if (t > 900) { opening_done(); go(View::Table); }
        return;
    }
    if (act.step == 1) { act.step = 2; sound_notes(closing_in, sizeof closing_in / sizeof *closing_in); set_text(act.title, " "); }
    if (t < SLIDE_MS) {
        const float f = (float)t / SLIDE_MS, in = f * f;
        lv_obj_set_x(act.left, act.x_a + (int)(120 * in));
        lv_obj_set_x(act.right, act.x_b - (int)(120 * in));
        return;
    }
    t -= SLIDE_MS;
    const std::string word = act.m.word();
    if (act.step == 2) {
        act.step = 3;
        opening_done();
        show(act.left, false);
        show(act.right, false);
        const Same how = same_word(act.a, act.b);
        set_text(act.title, how == Same::Exact ? "YOU BOTH WROTE" : how == Same::Plural ? "ONE OR MANY, IT COUNTS" : how == Same::Spelling ? "TWO SPELLINGS, ONE WORD"
                            : how == Same::Spaces ? "SPACES DON'T MATTER" : "NEAR ENOUGH, YOU SAID");
        kirby.hop();
    }
    if (t < BURST_MS) {
        const float f = 1 - (float)t / BURST_MS, out = 1 - f * f;
        shapes.clear();
        shapes.push_back({Shape::Big, CX, WORD_Y, 0, 0, COLOR_CREAM, word});
        for (int i = 0; i < 12; i++) {
            const float at = (float)i * 0.5236f + 0.26f;
            shapes.push_back({Shape::Star, CX + (int)(cosf(at) * (60 + 170 * out)), WORD_Y + 8 + (int)(sinf(at) * (14 + 40 * out)), 1 + (int)(6 * f), 0, i % 2 ? COLOR_GOLD : COLOR_PINK});
        }
        redraw(WORD_Y - 56, WORD_Y + 70);
        return;
    }
    t -= BURST_MS;
    const int stars = (int)act.m.me.size() - 1, seen = LV_MIN(stars, t / STAR_MS);  // then the way they came
    if (act.step < 4 + seen) {
        if (act.step == 3 && act.a != act.b) set_text(act.line, act.a + " = " + act.b);
        act.step = 4 + seen;
        shapes.clear();
        shapes.push_back({Shape::Big, CX, WORD_Y, 0, 0, COLOR_CREAM, word});
        constellation(act.m, CX, SKY_Y + 6, 400, 36, seen);
        redraw(WORD_Y - 56, SKY_Y + 36);
    }
    if (seen == stars && act.step < 100) {
        act.step = 100;
        kirby.wave();
        brain->feature_busy(false);
        button(stage, "Sky", 12, 264, 136, 48, Fill::Bronze, [] { go(View::Sky); }, false);
        button(stage, "Again", 332, 264, 136, 48, Fill::Pink, [] { go(View::Table); }, false);
    }
}

// ---- Meetings so far ----

static int page_no = 0;
static Meeting chosen;

static void build_sky() {
    const auto all = mm().seen_meetings();
    const int n = (int)all.size(), pages = LV_MAX(1, (n + 5) / 6);
    page_no = LV_CLAMP(0, page_no, pages - 1);
    corner_title(stage, "WHERE YOU MET");
    if (!n) centred("NOTHING HERE YET.\nTHE FIRST ONE WILL SHINE.", 130, COLOR_PINK);
    for (int i = 0; i < 6 && page_no * 6 + i < n; i++) {
        const Meeting &m = all[(size_t)(n - 1 - page_no * 6 - i)];  // newest first
        const int x = 12 + i % 2 * 234, y = 52 + i / 2 * 70;
        lv_obj_t *b = button(stage, m.word().c_str(), x, y, 222, 64, Fill::Bronze, [m] { chosen = m; go(View::One); }, false);
        lv_obj_set_style_bg_color(b, COLOR_INK, 0);
        lv_obj_set_style_border_color(b, m.kirby ? COLOR_PINK : COLOR_GOLD, 0);
        lv_obj_align(lv_obj_get_child(b, 0), LV_ALIGN_BOTTOM_MID, 0, -5);
        constellation(m, x + 111, y + 21, 180, 22);
    }
    lv_obj_move_foreground(scene);  // the stars go on top of the tiles. Taps still pass through
    button(stage, "Game", 12, 268, 112, 46, Fill::Pink, [] { go(View::Table); }, false);
    if (n >= (int)MeetMiddle::ALBUM) lv_obj_set_pos(label(stage, "THE LATEST", COLOR_CREAM), 140, 283);
    if (page_no > 0) button(stage, "<", 332, 268, 64, 46, Fill::Bronze, [] { page_no--; go(View::Sky); }, false);
    if (page_no < pages - 1) button(stage, ">", 404, 268, 64, 46, Fill::Bronze, [] { page_no++; go(View::Sky); }, false);
}

static void build_one() {
    static const char *const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    std::string when = "ONE DAY";  // it didn't know the date
    if (chosen.day) {
        const time_t at = (time_t)chosen.day * 86400;
        struct tm t;
        gmtime_r(&at, &t);
        when = std::string(months[t.tm_mon]) + " " + std::to_string(t.tm_mday);
    }
    corner_title(stage, (when + (chosen.kirby ? " KIRBY" : "")).c_str());
    top_button("Sky", 288, 96, Fill::Bronze, [] { go(View::Sky); });
    const int n = (int)chosen.me.size() - 1, rows = n + chosen.skipped;
    const bool room = rows > 0 && rows <= 5;  // for its stars as well
    const int high = room ? 126 : 196, pitch = rows ? LV_MIN(30, high / rows) : 0, top = (room ? 126 : 54) + (high - pitch * rows) / 2;
    if (room) constellation(chosen, CX, 84, 400, 56);
    for (int i = 0, row = 0; i < n; i++, row++) {
        if (chosen.skipped && i == 2) { centred("...", top + pitch * row, COLOR_CREAM); row++; }
        pair_of_words(chosen.me[(size_t)i], chosen.them[(size_t)i], top + pitch * row, 150 - 110 * i / LV_MAX(n - 1, 1), false, false);
    }
    if (!n) centred("BOTH OF YOU, FIRST TRY", 130, COLOR_PINK);
    shapes.push_back({Shape::Big, CX, 284, 0, 0, COLOR_CREAM, chosen.word()});
}

// ---- The screen ----

static void clear_stage() {
    if (has_kirby) kirby.destroy();
    has_kirby = false;
    shapes.clear();
    lv_obj_clean(stage);
    scene = box(stage, 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_add_event_cb(scene, draw_scene, LV_EVENT_DRAW_MAIN, nullptr);
}

static void create(Brain &b, lv_obj_t *page) {
    brain = &b;
    stage = box(page, 0, 0, SCREEN_W, SCREEN_H);
    if (!linked()) solo = true;
    else if (mm().unopened(false) || (!mm().game(false).over() && mm().their_word_is_in(false))) solo = false;
    page_no = 0;
    flash.clear();
    view = View::None;
    want = View::Table;
}

static void update(Brain &b) {
    MeetMiddle &m = mm();
    if (!linked()) solo = true;
    if (b.ringing() != Ringing::No) {  // it is covered. Start the moment again afterwards
        if (view == View::Opening && act.step < 3) act.began = lv_tick_get(), want = View::Opening;
        return;
    }
    if (want == View::None) {
        const bool news = drawn_version != m.version();
        if (view == View::Table && (news || sending != (sending && m.on_its_way(b)))) want = View::Table;
        if (view == View::Rest && news && !m.can_rest(solo)) want = View::Table;
        if (view == View::Write && news && !(m.turn(solo) == pen.turn)) { flash = "SOMETHING CHANGED. LOOK!"; want = View::Table; }
    }
    if (want != View::None) {
        view = want;
        want = View::None;
        drawn_version = m.version();
        clear_stage();
        switch (view) {
            case View::Write: build_write(); break;
            case View::Opening: build_opening(); break;
            case View::Sky: build_sky(); break;
            case View::One: build_one(); break;
            case View::Rest: build_rest(); break;
            default: build_table();
        }
        b.feature_busy(view == View::Write || view == View::Opening);
    }
    if (view == View::Opening && want == View::None) update_opening();
}

static void close(Brain &) {
    if (has_kirby) kirby.destroy();
    has_kirby = false;
    std::vector<Shape>().swap(shapes);
    view = want = View::None;
}

extern const FeatureScreen meet_middle_screen;
const FeatureScreen meet_middle_screen = {"middle", "Halfway", create, update, close};

// ---- On the clock page ----

static const Note word_came[] = {{392, 130, 4}, {784, 130, 3}, {523, 240, 4}};
static lv_obj_t *spot;

void halfway_glance_create(Brain &, lv_obj_t *page) {
    spot = box(page, 200, 272, 280, 48);
    lv_obj_add_flag(spot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(spot, [](lv_event_t *) { sound_play(Sfx::Click); more_show("middle"); }, LV_EVENT_CLICKED, nullptr);
    show(spot, false);
}

std::string halfway_glance(Brain &b) {
    MeetMiddle *m = b.features.off() ? nullptr : (MeetMiddle *)b.features.find("middle");
    static unsigned heard = 0;
    if (m && heard != m->arrivals()) {
        heard = m->arrivals();
        if (!b.quiet() && b.ringing() == Ringing::No && b.game.state != StarCatch::State::Playing && !b.pal.composing) sound_notes(word_came, 3);
    }
    const std::string news = m ? m->news(b) : "";
    show(spot, !news.empty());
    return news.empty() ? "" : news == "A WORD IS IN" ? news : "HALFWAY: " + news;
}
