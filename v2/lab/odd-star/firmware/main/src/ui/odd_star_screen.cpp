// The odd star's page in More: the stars that were kept. Also writing the words
// for one that is being hidden, which opens from a held patch of sky.
#include "../audio/sound.h"
#include "odd_star_draw.h"
#include "odd_star_view.h"
#include "pages.h"

static Brain *brain;
static struct { bool on = false; int page = 0, x = 0, y = 0; } place;  // set just before opening to write

// ---- Writing ----

static const char *const LETTER_KEYS[] = {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                                          "A", "S", "D", "F", "G", "H", "J", "K", "L", "'", "\n",
                                          "Z", "X", "C", "V", "B", "N", "M", ",", ".", "?", "\n",
                                          "123", "SPACE", "!", "DEL", ""};
static const char *const NUMBER_KEYS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                          "-", "/", ":", ";", "(", ")", "$", "&", "@", "\"", "\n",
                                          "+", "=", "*", "#", "%", "<", ">", ",", ".", "?", "\n",
                                          "ABC", "SPACE", "!", "DEL", ""};
static const char *const FOR_THEM[] = {"LOOK UP", "GOOD LUCK", "\n", "MISSING YOU", "SLEEP WELL", "\n",
                                       "PROUD OF YOU", "CALL ME LATER", "\n", "YOU FOUND ME", "THIS IS YOURS", ""};
static const char *const FOR_ME[] = {"LOOK UP", "WELL DONE", "\n", "TAKE A BREAK", "GO OUTSIDE", "\n",
                                     "CALL HOME", "STILL HERE", "\n", "YOU FOUND ME", "HAVE A SNACK", ""};

static struct {
    lv_obj_t *text, *about, *keys, *quick, *name, *preview;
    std::string draft;       // kept until it is hidden
    bool phrases = true;
    int trick = 0;
    uint32_t began = 0, last = 0;
    OddLook look;
    bool hide = false;
} pen;

static bool paired() { return brain->pal.link.pairing().ready(); }

static void changed() {
    const bool empty = pen.draft.empty();
    lv_obj_set_style_text_font(pen.text, empty || pen.draft.size() > 34 ? &phos_font_16 : &phos_font_24, 0);
    lv_obj_set_style_text_opa(pen.text, empty ? LV_OPA_60 : LV_OPA_COVER, 0);
    set_text(pen.text, empty ? "A FEW WORDS, OR JUST A STAR" : pen.draft + "_");
    set_text(pen.about, paired() ? "IT WILL TURN UP IN THEIR SKY" : "IT WILL TURN UP ANOTHER DAY");
}

static void use_keys(const char *const *map, bool phrases) {
    pen.phrases = phrases;
    lv_btnmatrix_set_map(pen.keys, (const char **)map);
    lv_btnmatrix_set_btn_ctrl_all(pen.keys, LV_BTNMATRIX_CTRL_NO_REPEAT);
    if (!phrases) {  // the last row: 123, space, !, delete
        lv_btnmatrix_set_btn_width(pen.keys, 30, 2);
        lv_btnmatrix_set_btn_width(pen.keys, 31, 5);
        lv_btnmatrix_set_btn_width(pen.keys, 33, 2);
        lv_btnmatrix_clear_btn_ctrl(pen.keys, 33, LV_BTNMATRIX_CTRL_NO_REPEAT);
    }
    button_set(pen.quick, phrases ? "Keys" : "Quick", Fill::Bronze);
}
static void use_phrases() { use_keys(paired() ? FOR_THEM : FOR_ME, true); }

static void key_pressed(lv_event_t *) {
    const uint16_t id = lv_btnmatrix_get_selected_btn(pen.keys);
    if (id == LV_BTNMATRIX_BTN_NONE) return;
    const std::string key = lv_btnmatrix_get_btn_text(pen.keys, id);
    sound_play(Sfx::Change);
    if (key == "123") return use_keys(NUMBER_KEYS, false);
    if (key == "ABC") return use_keys(LETTER_KEYS, false);
    if (key == "DEL") {
        if (!pen.draft.empty()) pen.draft.pop_back();
    } else if (pen.phrases) {
        pen.draft = key;
    } else if (pen.draft.size() < OddStars::WORDS) {
        pen.draft += key == "SPACE" ? " " : key;
    }
    changed();
}

static void draw_preview(lv_event_t *e) {
    lv_area_t a;
    lv_obj_get_coords(pen.preview, &a);
    odd_paint(lv_event_get_draw_ctx(e), a.x1 + 21, a.y1 + 15, pen.look);
}

static void next_trick() {
    pen.trick = (pen.trick + 1) % ODD_TRICKS;
    set_text(pen.name, odd_trick_name(pen.trick));
    pen.began = lv_tick_get();
}

static void create_pen(lv_obj_t *page) {
    pen.hide = false;
    pen.quick = button(page, "Quick", 12, 6, 92, 36, Fill::Bronze, [] { pen.phrases ? use_keys(LETTER_KEYS, false) : use_phrases(); }, false);
    // How it will behave. Tap for another way.
    lv_obj_t *t = button(page, "", 112, 6, 172, 36, Fill::Bronze, next_trick, false);
    lv_obj_set_style_bg_color(t, COLOR_INK, 0);
    pen.name = lv_obj_get_child(t, 0);
    lv_obj_align(pen.name, LV_ALIGN_LEFT_MID, 50, 0);
    pen.preview = box(t, 0, 0, 48, 32);
    lv_obj_add_event_cb(pen.preview, draw_preview, LV_EVENT_DRAW_MAIN, nullptr);
    pen.look = OddLook();
    pen.trick = (int)lv_rand(0, ODD_TRICKS - 1);
    next_trick();
    lv_obj_t *hide = button(page, "Hide", 292, 6, 96, 36, Fill::Pink, [] { pen.hide = true; }, false);
    for (lv_obj_t *o : {pen.quick, t, hide}) lv_obj_set_ext_click_area(o, 4);  // as tall as Back, but easier to hit

    pen.text = label(page, "", COLOR_CREAM, true);
    lv_obj_set_width(pen.text, SCREEN_W - 2 * MARGIN);
    lv_obj_set_style_text_line_space(pen.text, 4, 0);
    lv_obj_set_pos(pen.text, MARGIN, 58);
    pen.about = label(page, "", COLOR_PINK);
    lv_obj_set_pos(pen.about, MARGIN, 120);

    pen.keys = lv_btnmatrix_create(page);
    lv_obj_remove_style_all(pen.keys);
    lv_obj_set_pos(pen.keys, 4, 144);
    lv_obj_set_size(pen.keys, SCREEN_W - 8, SCREEN_H - 148);
    lv_obj_set_style_pad_gap(pen.keys, 4, 0);
    lv_obj_set_style_bg_opa(pen.keys, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(pen.keys, lv_color_make(40, 30, 70), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(pen.keys, lv_color_make(111, 62, 87), (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(pen.keys, COLOR_CREAM, LV_PART_ITEMS);
    lv_obj_set_style_text_font(pen.keys, &phos_font_16, LV_PART_ITEMS);
    lv_obj_add_event_cb(pen.keys, key_pressed, LV_EVENT_VALUE_CHANGED, nullptr);
    pen.phrases || pen.draft.empty() ? use_phrases() : use_keys(LETTER_KEYS, false);
    changed();
}

static void update_pen(Brain &b) {
    if (pen.hide) {
        pen.hide = false;
        const bool theirs = paired();
        const OddStars::Hid r = odd_stars(b).hide(b.platform(), b, place.page, place.x, place.y, pen.trick, pen.draft);
        if (r != OddStars::Hid::Ok) {  // the words stay
            set_text(pen.about, r == OddStars::Hid::Enough ? "ENOUGH FOR TODAY" : "THAT COULDN'T BE SAVED");
            return;
        }
        pen.draft.clear();
        static const Note away[] = {{1760, 60, 3}, {1318, 60, 3}, {988, 160, 2}};
        if (!b.quiet()) sound_notes(away, 3);
        const auto at = place;
        more_close();  // the page it was held on is still behind this one
        odd_star_hidden(at.page, at.x, at.y, theirs);
        return;
    }
    if (lv_tick_elaps(pen.last) < 100) return;
    pen.last = lv_tick_get();
    const int ms = (int)lv_tick_elaps(pen.began);
    if (ms > odd_trick_ms(pen.trick) + 700) pen.began = lv_tick_get();
    const OddLook l = odd_trick(pen.trick, ms, 2);
    if (l == pen.look) return;
    pen.look = l;
    lv_obj_invalidate(pen.preview);
}

// ---- The shelf ----

static constexpr int CELL = 44, COLUMNS = 10, ROWS = 4, SHELF_X = 20, SHELF_Y = 46;
static_assert(COLUMNS * ROWS >= (int)OddStars::MAX_KEPT, "a place for every star");
static struct { lv_obj_t *sky, *title, *words; int picked = -1; bool hint = false; } shelf;

static lv_point_t spot(int i) {  // a little out of line, like a real sky, and always the same
    const int h = i * 73 + i * i * 31;
    return {(lv_coord_t)(i % COLUMNS * CELL + CELL / 2 + h % 15 - 7), (lv_coord_t)(i / COLUMNS * CELL + CELL / 2 + h / 7 % 15 - 7)};
}

static void draw_shelf(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(shelf.sky, &a);
    const auto &kept = odd_stars(*brain).kept();
    for (int i = 0; i < COLUMNS * ROWS; i++) {
        const lv_point_t p = spot(i);
        const int x = a.x1 + p.x, y = a.y1 + p.y;
        if (i >= (int)kept.size()) { odd_dot(ctx, x, y, lv_color_make(126, 94, 154)); continue; }
        OddLook l;
        l.size = i == shelf.picked ? 4 : 3;
        static const uint8_t colours[] = {0, 1, 2, 3};
        l.colour = colours[kept[i].from];
        odd_paint(ctx, x, y, l);
        if (i != shelf.picked) continue;
        for (int sx : {-1, 1}) for (int sy : {-1, 1}) odd_dot(ctx, x + sx * 12, y + sy * 12, COLOR_CREAM);
    }
}

static void read_out() {
    const auto &kept = odd_stars(*brain).kept();
    std::string title, words;
    if (shelf.hint || kept.empty()) {
        title = kept.empty() && !shelf.hint ? "ONE STAR A DAY IS ODD" : "";
        words = shelf.hint ? odd_stars(*brain).hint(*brain) + "\n" : "TAP IT IF YOU SEE IT.\n";
        words += paired() ? "HOLD AN EMPTY PATCH OF SKY\nTO HIDE ONE FOR THEM." : "HOLD AN EMPTY PATCH OF SKY\nTO HIDE ONE FOR LATER.";
    } else {
        const OddKept &k = kept[LV_CLAMP(0, shelf.picked, (int)kept.size() - 1)];
        const std::string day = odd_day(*brain, k.utc);
        title = k.from == OddStar::Them ? "FROM THEM" : k.from == OddStar::Mine ? "FROM YOU" : k.from == OddStar::Answer ? "FOUND BY THEM" : "ODD STAR";
        if (!day.empty()) title += "  " + day;
        words = k.words.empty() ? "NO WORDS. JUST A STAR." : k.words;
    }
    set_text(shelf.title, title);
    set_text(shelf.words, words);
}

static void tapped_shelf(lv_event_t *) {
    lv_point_t p;
    lv_indev_get_point(lv_indev_get_act(), &p);
    lv_area_t a;
    lv_obj_get_coords(shelf.sky, &a);
    const int at = (p.y - a.y1) / CELL * COLUMNS + (p.x - a.x1) / CELL;
    if (at < 0 || at >= (int)odd_stars(*brain).kept().size()) return;
    sound_play(Sfx::Change);
    shelf.picked = at;
    shelf.hint = false;
    lv_obj_invalidate(shelf.sky);
    read_out();
}

static void create_shelf(lv_obj_t *page) {
    corner_title(page, "KEPT STARS");
    lv_obj_t *hint = button(page, "Hint", 300, 6, 88, 36, Fill::Bronze, [] {
        shelf.hint = true;
        shelf.picked = -1;
        lv_obj_invalidate(shelf.sky);
        read_out();
    }, false);
    lv_obj_set_ext_click_area(hint, 4);
    shelf.sky = box(page, SHELF_X, SHELF_Y, COLUMNS * CELL, ROWS * CELL);
    lv_obj_add_flag(shelf.sky, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(shelf.sky, draw_shelf, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(shelf.sky, tapped_shelf, LV_EVENT_CLICKED, nullptr);
    shelf.title = label(page, "", COLOR_GOLD);
    lv_obj_set_pos(shelf.title, MARGIN, 226);
    shelf.words = label(page, "", COLOR_CREAM);
    lv_obj_set_pos(shelf.words, MARGIN, 246);
    lv_obj_set_width(shelf.words, SCREEN_W - 2 * MARGIN);
    lv_obj_set_style_text_line_space(shelf.words, 2, 0);
    shelf.picked = (int)odd_stars(*brain).kept().size() - 1;
    shelf.hint = false;
    read_out();
}

// ---- Both ----

static bool writing = false;

void odd_star_compose(int page, int x, int y) {
    place = {true, page, x, y};
    more_show(odd_star_screen.tag);
    place.on = false;
}

static void create(Brain &b, lv_obj_t *page) {
    brain = &b;
    writing = place.on;
    b.feature_busy(writing);  // nothing pops up over the words
    writing ? create_pen(page) : create_shelf(page);
}
static void update(Brain &b) { if (writing) update_pen(b); }
static void close(Brain &) {}

const FeatureScreen odd_star_screen = {"odd", "Odd star", create, update, close};
