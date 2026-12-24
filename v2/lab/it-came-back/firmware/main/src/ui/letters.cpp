#include "letters.h"
#include <cstdlib>
#include "../audio/sound.h"
#include "../core/doodle.h"
#include "it_came_back.h"
#include "pages.h"
#include "voice_screen.h"

static constexpr int BAR = SCREEN_H - Doodle::H;  // above the drawing
static_assert(Doodle::W == SCREEN_W, "doodles fill the width of the screen");

static Brain *brain;

// ---- Paper that lines are drawn on ----

lv_color_t ink(int i) {
    const lv_color_t all[Doodle::COLOURS] = {COLOR_CREAM, COLOR_PINK, COLOR_GOLD, lv_color_make(110, 200, 255),
                                             lv_color_make(130, 230, 140)};
    return all[i];
}

class Paper {
public:
    void create(lv_obj_t *parent) {
        pixels_ = (lv_color_t *)malloc(sizeof(lv_color_t) * Doodle::W * Doodle::H);
        if (!pixels_) return;
        canvas_ = lv_canvas_create(parent);
        lv_canvas_set_buffer(canvas_, pixels_, Doodle::W, Doodle::H, LV_IMG_CF_TRUE_COLOR);
        lv_obj_set_pos(canvas_, 0, BAR);
        clear();
    }
    void clear() {
        if (!canvas_) return;
        for (int i = 0; i < Doodle::W * Doodle::H; i++) pixels_[i] = COLOR_PANEL;
        lv_obj_invalidate(canvas_);
    }
    void line(Doodle::Point a, Doodle::Point b, int colour) {
        if (!canvas_) return;
        const lv_color_t c = ink(colour);
        const int steps = LV_MAX(LV_MAX(abs(b.x - a.x), abs(b.y - a.y)), 1);
        for (int i = 0; i <= steps; i++) dot(a.x + (b.x - a.x) * i / steps, a.y + (b.y - a.y) * i / steps, c);
        // Redraw only the part that changed.
        lv_area_t at;
        lv_obj_get_coords(canvas_, &at);
        lv_area_t part = {(lv_coord_t)(at.x1 + LV_MIN(a.x, b.x) - R), (lv_coord_t)(at.y1 + LV_MIN(a.y, b.y) - R),
                          (lv_coord_t)(at.x1 + LV_MAX(a.x, b.x) + R), (lv_coord_t)(at.y1 + LV_MAX(a.y, b.y) + R)};
        lv_obj_invalidate_area(canvas_, &part);
    }
    void draw(const Doodle &d) {
        clear();
        for (const auto &s : d.strokes)
            for (size_t i = 0; i < s.points.size(); i++) line(s.points[i ? i - 1 : 0], s.points[i], s.colour);
    }
    lv_obj_t *obj() const { return canvas_; }

private:
    static constexpr int R = 3;
    void dot(int cx, int cy, lv_color_t c) {
        for (int y = LV_MAX(cy - R, 0); y <= LV_MIN(cy + R, Doodle::H - 1); y++)
            for (int x = LV_MAX(cx - R, 0); x <= LV_MIN(cx + R, Doodle::W - 1); x++)
                if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= R * R + 1) pixels_[y * Doodle::W + x] = c;
    }
    lv_color_t *pixels_ = nullptr;
    lv_obj_t *canvas_ = nullptr;
};

// ---- Writing a note ----

static const char *const LETTER_KEYS[] = {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                                          "A", "S", "D", "F", "G", "H", "J", "K", "L", "'", "\n",
                                          "Z", "X", "C", "V", "B", "N", "M", ",", ".", "?", "\n",
                                          "123", "SPACE", "!", "DEL", ""};
static const char *const NUMBER_KEYS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                          "-", "/", ":", ";", "(", ")", "$", "&", "@", "\"", "\n",
                                          "+", "=", "*", "#", "%", "<", ">", ",", ".", "?", "\n",
                                          "ABC", "SPACE", "!", "DEL", ""};
static const char *const PHRASES[] = {"GOOD MORNING", "GOOD NIGHT", "\n", "MISS YOU", "LOVE YOU", "\n",
                                      "ON MY WAY", "CALL ME", "\n", "HOW ARE YOU?", "HA HA", ""};

static struct { lv_obj_t *box, *text, *count, *keys, *quick; bool phrases = false; std::string draft; } note;

static void note_changed() {
    // Large letters until the note gets long.
    lv_obj_set_style_text_font(note.text, note.draft.size() > 34 ? &phos_font_16 : &phos_font_24, 0);
    set_text(note.text, note.draft + "_");
    set_text(note.count, std::to_string(Friend::NOTE_MAX - note.draft.size()));
}

static void use_keys(const char *const *map, bool phrases) {
    note.phrases = phrases;
    lv_btnmatrix_set_map(note.keys, (const char **)map);
    lv_btnmatrix_set_btn_ctrl_all(note.keys, LV_BTNMATRIX_CTRL_NO_REPEAT);
    if (!phrases) {  // the last row: 123, space, !, delete
        lv_btnmatrix_set_btn_width(note.keys, 30, 2);
        lv_btnmatrix_set_btn_width(note.keys, 31, 5);
        lv_btnmatrix_set_btn_width(note.keys, 33, 2);
        lv_btnmatrix_clear_btn_ctrl(note.keys, 33, LV_BTNMATRIX_CTRL_NO_REPEAT);
    }
    button_set(note.quick, phrases ? "Keys" : "Quick", Fill::Bronze);
}

static void key_pressed(lv_event_t *) {
    const uint16_t id = lv_btnmatrix_get_selected_btn(note.keys);
    if (id == LV_BTNMATRIX_BTN_NONE) return;
    const std::string key = lv_btnmatrix_get_btn_text(note.keys, id);
    sound_play(Sfx::Change);
    if (key == "123") return use_keys(NUMBER_KEYS, false);
    if (key == "ABC") return use_keys(LETTER_KEYS, false);
    if (key == "DEL") {
        if (!note.draft.empty()) note.draft.pop_back();
    } else if (note.phrases) {
        note.draft = key;
        use_keys(LETTER_KEYS, false);
    } else if (note.draft.size() < Friend::NOTE_MAX) {
        note.draft += key == "SPACE" ? " " : key;
    }
    note_changed();
}

static void close_editors();

static void create_note() {
    note.box = cover();
    lv_obj_set_style_bg_color(note.box, COLOR_INK, 0);
    button(note.box, "Back", MARGIN, 6, 92, 40, Fill::Bronze, close_editors, false);
    note.quick = button(note.box, "Quick", 112, 6, 100, 40, Fill::Bronze,
                        [] { use_keys(note.phrases ? LETTER_KEYS : PHRASES, !note.phrases); }, false);
    note.count = label(note.box, "", COLOR_PINK);
    lv_obj_align(note.count, LV_ALIGN_TOP_RIGHT, -136, 18);
    button(note.box, "Send", 356, 6, 112, 40, Fill::Pink, [] {
        while (!note.draft.empty() && note.draft.back() == ' ') note.draft.pop_back();
        if (note.draft.empty() || !brain->send_note(note.draft)) return;
        note.draft.clear();
        close_editors();
        ui_go(FRIEND_ROOM);
    }, false);
    note.text = label(note.box, "", COLOR_CREAM, true);
    lv_obj_set_style_text_line_space(note.text, 5, 0);
    lv_obj_set_width(note.text, SCREEN_W - 2 * MARGIN);
    lv_obj_set_pos(note.text, MARGIN, 58);

    note.keys = lv_btnmatrix_create(note.box);
    lv_obj_remove_style_all(note.keys);
    lv_obj_set_pos(note.keys, 4, 144);
    lv_obj_set_size(note.keys, SCREEN_W - 8, SCREEN_H - 148);
    lv_obj_set_style_pad_gap(note.keys, 4, 0);
    lv_obj_set_style_bg_opa(note.keys, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(note.keys, lv_color_make(40, 30, 70), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(note.keys, lv_color_make(111, 62, 87), (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(note.keys, COLOR_CREAM, LV_PART_ITEMS);
    lv_obj_set_style_text_font(note.keys, &phos_font_16, LV_PART_ITEMS);
    lv_obj_add_event_cb(note.keys, key_pressed, LV_EVENT_VALUE_CHANGED, nullptr);
    use_keys(LETTER_KEYS, false);
    note_changed();
}

// ---- Drawing a doodle ----

static struct { lv_obj_t *box, *swatch[Doodle::COLOURS]; Paper paper; Doodle doodle; int colour = 0; bool drawing = false; } sketch;

static void pick(int colour) {
    sketch.colour = colour;
    for (int i = 0; i < Doodle::COLOURS; i++)
        lv_obj_set_style_border_width(sketch.swatch[i], i == colour ? 4 : 0, 0);
}

static void create_sketch() {
    sketch.box = cover();
    lv_obj_set_style_bg_color(sketch.box, COLOR_INK, 0);
    button(sketch.box, "Back", MARGIN, 6, 84, 40, Fill::Bronze, close_editors, false);
    for (int i = 0; i < Doodle::COLOURS; i++) {
        lv_obj_t *s = box(sketch.box, 104 + i * 36, 10, 32, 32);
        lv_obj_add_flag(s, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(s, ink(i), 0);
        lv_obj_set_style_border_color(s, lv_color_make(190, 40, 68), 0);
        lv_obj_add_event_cb(s, [](lv_event_t *e) { pick((int)(intptr_t)lv_event_get_user_data(e)); }, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
        sketch.swatch[i] = s;
    }
    button(sketch.box, "Undo", 288, 6, 84, 40, Fill::Bronze, [] {
        sketch.doodle.undo();
        sketch.paper.draw(sketch.doodle);
    }, false);
    button(sketch.box, "Send", 380, 6, 88, 40, Fill::Pink, [] {
        if (sketch.doodle.empty() || !brain->send_doodle(sketch.doodle.encode())) return;
        sketch.doodle.clear();
        sketch.paper.clear();
        close_editors();
        ui_go(FRIEND_ROOM);
    }, false);
    sketch.paper.create(sketch.box);
    pick(0);
}

void letters_pointer(bool down, int x, int y) {
    if (!lv_obj_has_flag(sketch.box, LV_OBJ_FLAG_HIDDEN) && down) {
        y -= BAR;
        Doodle &d = sketch.doodle;
        static bool began_on_paper = false;
        if (!sketch.drawing) {
            sketch.drawing = true;
            began_on_paper = y >= 0 && !d.full();
            if (began_on_paper) {
                d.start(sketch.colour, x, y);
                sketch.paper.line(d.strokes.back().points[0], d.strokes.back().points[0], sketch.colour);
            }
        } else if (began_on_paper && d.extend(x, y)) {
            const auto &p = d.strokes.back().points;
            sketch.paper.line(p[p.size() - 2], p.back(), d.strokes.back().colour);
        }
    }
    if (down) return;
    sketch.drawing = false;
    voice_screen_released();
}

// ---- Reading ----

static struct {
    lv_obj_t *box, *title, *text, *close;
    lv_obj_t *play;
    Paper paper;
    Doodle doodle;
    VoicePlayer voice;
    uint32_t shown = 0;
    size_t stroke = 0, point = 0;  // how far the drawing has got
} reader;

static void close_reader() {
    reader.voice.stop();
    brain->close_note();
    brain->pal.read_next();  // straight on to the next, if there is one
}

static void create_reader() {
    reader.box = cover();
    lv_obj_set_style_bg_color(reader.box, COLOR_INK, 0);
    reader.title = label(reader.box, "", COLOR_GOLD);
    lv_obj_set_pos(reader.title, MARGIN, 18);
    button(reader.box, "Reply", 278, 6, 92, 40, Fill::Bronze, [] { reader.voice.stop(); brain->close_note(); letters_write_note(); }, false);
    reader.close = button(reader.box, "Close", 376, 6, 92, 40, Fill::Pink, close_reader, false);
    reader.text = label(reader.box, "", COLOR_CREAM, true);
    lv_obj_set_width(reader.text, SCREEN_W - 60);
    lv_obj_set_style_text_align(reader.text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(reader.text, 12, 0);
    lv_obj_align(reader.text, LV_ALIGN_CENTER, 0, 20);
    reader.paper.create(reader.box);
    reader.voice.create(reader.box, 84);
    reader.play = button(reader.box, "Play", 152, 254, 304, 48, Fill::Pink, [] { reader.voice.toggle(); }, false);
    back_keep_create(*brain, reader.box);
}

static void update_reader() {
    const Message *m = brain->pal.reading();
    back_keep_update(*brain);
    show(reader.box, m != nullptr);
    if (!m) {
        if (reader.shown) reader.voice.stop();
        reader.shown = 0;
        return;
    }
    if (reader.shown != m->number) {
        reader.shown = m->number;
        Voice v;
        const bool talking = m->kind == Kind::Voice && voice_unpack(brain->pal.voice(), v);
        const bool drawing = m->kind == Kind::Doodle && reader.doodle.decode(m->body);
        std::string text = m->kind == Kind::Note ? m->body : m->kind == Kind::Lost ? "A message was lost on the way" : m->kind == Kind::Voice ? "This voice note can't be played" : "This doodle can't be shown";
        for (char &c : text) if (c < 32 || c > 126) c = '?';  // all the letters we have
        set_text(reader.text, drawing || talking ? "" : text);
        reader.voice.stop();
        reader.voice.load(v);
        show(reader.voice.panel.obj(), talking);
        show(reader.play, talking);
        if (talking && !brain->quiet()) reader.voice.toggle();  // at night, it waits to be asked
        if (reader.paper.obj()) show(reader.paper.obj(), drawing);
        if (drawing) reader.paper.clear();
        else reader.doodle.clear();
        reader.stroke = reader.point = 0;
    }
    if (brain->ringing() != Ringing::No) reader.voice.stop();
    reader.voice.update();
    set_text(lv_obj_get_child(reader.play, 0), reader.voice.playing() ? "Stop" : "Play");
    // Draw it line by line, the way it was made.
    static uint32_t last = 0;
    if (reader.stroke < reader.doodle.strokes.size() && lv_tick_elaps(last) >= 16) {
        last = lv_tick_get();
        for (int i = 0; i < 4 && reader.stroke < reader.doodle.strokes.size(); i++) {
            const auto &s = reader.doodle.strokes[reader.stroke];
            reader.paper.line(s.points[reader.point ? reader.point - 1 : 0], s.points[reader.point], s.colour);
            if (++reader.point == s.points.size()) { reader.point = 0; reader.stroke++; }
        }
    }
    const int64_t utc = brain->utc();
    const std::string age = m->sent_utc && utc ? ago(utc - m->sent_utc) : "";
    set_text(reader.title, age.empty() ? "JUST NOW" : age);
    set_text(lv_obj_get_child(reader.close, 0), brain->pal.unread() > 1 ? "Next" : "Close");
}

// ---- All of them ----

static bool showing(lv_obj_t *o) { return !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }

static void close_editors() {  // drafts are kept until sent
    show(note.box, false);
    show(sketch.box, false);
}
void letters_write_note() { show(note.box, true); }
void letters_draw() { show(sketch.box, true); }
bool letters_open() { return showing(note.box) || showing(sketch.box) || showing(reader.box) || voice_screen_open(); }

void letters_create(Brain &b) {
    brain = &b;
    create_note();
    create_sketch();
    create_reader();
}

void letters_update(Brain &b) {
    if (b.display() != DisplayMode::Awake) close_editors();  // left alone
    voice_screen_update(b);
    b.pal.composing = showing(note.box) || showing(sketch.box) || voice_screen_open();
    if (!b.pal.composing) update_reader();
    else show(reader.box, false);
}
