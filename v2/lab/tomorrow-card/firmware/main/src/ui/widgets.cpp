#include "widgets.h"
#include "../audio/sound.h"

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}

lv_obj_t *picture(lv_obj_t *parent, const lv_img_dsc_t *src, int x, int y) {
    lv_obj_t *o = lv_img_create(parent);
    lv_img_set_src(o, src);
    lv_obj_set_pos(o, x, y);
    return o;
}

lv_obj_t *label(lv_obj_t *parent, const char *text, lv_color_t color, bool large) {
    lv_obj_t *o = lv_label_create(parent);
    lv_obj_set_style_text_font(o, large ? &phos_font_24 : &phos_font_16, 0);
    lv_obj_set_style_text_color(o, color, 0);
    lv_label_set_text(o, text);
    return o;
}

void set_text(lv_obj_t *l, const std::string &text) {
    if (text != lv_label_get_text(l)) lv_label_set_text(l, text.c_str());
}

void show(lv_obj_t *o, bool visible) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) != visible) return;
    if (visible) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void forever(lv_obj_t *o, lv_anim_exec_xcb_t set, int from, int to, int ms) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, set);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_time(&a, ms);
    lv_anim_set_playback_time(&a, ms);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

void bob(lv_obj_t *o, int y) {
    forever(o, [](void *v, int32_t to) { lv_obj_set_y((lv_obj_t *)v, (lv_coord_t)to); }, y, y - 4, 700);
}

void pulse(lv_obj_t *o) {
    forever(o, [](void *v, int32_t to) { lv_obj_set_style_opa((lv_obj_t *)v, (lv_opa_t)to, 0); },
            LV_OPA_80, LV_OPA_COVER, 520);
}

// Keeps a callback alive for as long as its button exists.
static void on_event(lv_obj_t *o, lv_event_code_t code, std::function<void()> fn) {
    auto *kept = new std::function<void()>(std::move(fn));
    lv_obj_add_event_cb(o, [](lv_event_t *e) { (*(std::function<void()> *)lv_event_get_user_data(e))(); }, code, kept);
    lv_obj_add_event_cb(o, [](lv_event_t *e) { delete (std::function<void()> *)lv_event_get_user_data(e); },
                        LV_EVENT_DELETE, kept);
}

static lv_obj_t *tile(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *b = box(parent, x, y, w, h);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, COLOR_INK, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, COLOR_GOLD, 0);
    return b;
}

static void paint(lv_obj_t *b, Fill fill) {
    lv_color_t c = fill == Fill::Pink   ? lv_color_make(111, 62, 87)
                   : fill == Fill::Gold ? lv_color_make(111, 100, 44)
                   : fill == Fill::Red  ? lv_color_make(190, 40, 68)
                                        : lv_color_make(92, 58, 32);
    lv_obj_set_style_bg_color(b, c, 0);
    lv_obj_set_style_bg_color(b, lv_color_darken(c, LV_OPA_40), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, COLOR_CREAM, LV_STATE_PRESSED);
}

lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, Fill fill,
                 std::function<void()> tapped, bool large, const bool *silent) {
    lv_obj_t *b = tile(parent, x, y, w, h);
    lv_obj_center(label(b, text, COLOR_CREAM, large));
    paint(b, fill);
    on_event(b, LV_EVENT_CLICKED, [tapped, silent] { if (!silent || !*silent) sound_play(Sfx::Click); tapped(); });
    return b;
}

void button_set(lv_obj_t *b, const char *text, Fill fill) {
    set_text(lv_obj_get_child(b, 0), text);
    paint(b, fill);
}

// ---- Digits ----

void Digits::create(lv_obj_t *parent, int cx, int y, const char *text, int gap) {
    cx_ = cx; y_ = y; gap_ = gap;
    box_ = box(parent, 0, y, 10, DIGITS_H);
    for (auto &i : img_) {
        i = lv_img_create(box_);
        show(i, false);
    }
    set(text);
}

void Digits::set(const std::string &text) {
    if (text == text_) return;
    int x = 0;
    for (int i = 0; i < MAX; i++) {
        const bool used = i < (int)text.size();
        show(img_[i], used);
        if (!used) continue;
        const lv_img_dsc_t *s = digit_sprite(text[i]);
        if (i >= (int)text_.size() || text[i] != text_[i]) lv_img_set_src(img_[i], s);
        lv_obj_set_x(img_[i], x);
        x += s->header.w + gap_;
    }
    text_ = text;
    width_ = x - gap_;
    lv_obj_set_width(box_, width_);
    lv_obj_set_x(box_, cx_ - width_ / 2);
}

// ---- Wheel ----

void Wheel::create(lv_obj_t *parent, const char *name, int x, int y, int *value, int low, int high,
                   std::function<void()> changed) {
    value_ = value; low_ = low; high_ = high;
    changed_ = std::move(changed);
    lv_obj_t *n = label(parent, name, COLOR_CREAM);
    lv_obj_set_pos(n, x + W / 2 - (int)lv_txt_get_width(name, strlen(name), &phos_font_16, 0, 0) / 2, y - 22);
    digits_.create(parent, x + W / 2, y + BUTTON_H + 8, "00", 8);
    for (int dir : {1, -1}) {
        lv_obj_t *b = tile(parent, x, dir > 0 ? y : y + H - BUTTON_H, W, BUTTON_H);
        lv_obj_set_style_bg_color(b, COLOR_PANEL, LV_STATE_PRESSED);
        lv_obj_set_style_border_color(b, COLOR_CREAM, LV_STATE_PRESSED);
        lv_obj_center(picture(b, dir > 0 ? &chevron_up_sprite : &chevron_down_sprite, 0, 0));
        for (auto code : {LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED, LV_EVENT_LONG_PRESSED_REPEAT})
            on_event(b, code, [this, dir] { nudge(dir); });
    }
    refresh();
}

void Wheel::refresh() {
    char s[4];
    snprintf(s, sizeof s, "%02d", *value_ % 100);
    digits_.set(s);
}

void Wheel::nudge(int by) {
    *value_ += by;
    if (*value_ > high_) *value_ = low_;
    if (*value_ < low_) *value_ = high_;
    refresh();
    sound_play(Sfx::Change);
    changed_();
}
