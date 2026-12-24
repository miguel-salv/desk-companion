// The shared look: colours, labels, buttons, digits and number wheels.
#pragma once
#include <lvgl.h>
#include <cstring>
#include <functional>
#include <string>
#include "../screen.h"
#include "sprites.h"

#define COLOR_INK   lv_color_make(9, 7, 30)
#define COLOR_PANEL lv_color_make(18, 16, 28)
#define COLOR_GOLD  lv_color_make(255, 229, 102)
#define COLOR_PINK  lv_color_make(255, 142, 200)
#define COLOR_CREAM lv_color_make(255, 236, 214)

enum class Fill { Pink, Gold, Red, Bronze };

constexpr int MARGIN = 12;      // text to the edge of the screen
constexpr int DIGITS_H = 96;

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h);  // invisible container
lv_obj_t *picture(lv_obj_t *parent, const lv_img_dsc_t *src, int x, int y);
lv_obj_t *label(lv_obj_t *parent, const char *text, lv_color_t color, bool large = false);
void set_text(lv_obj_t *label, const std::string &text);  // redraws only on change
// Align labels once, when creating them. LVGL keeps them aligned as the text
// changes, and aligning again redraws them even if nothing moved.
void show(lv_obj_t *obj, bool visible);
void bob(lv_obj_t *obj, int y);     // float gently, forever
void pulse(lv_obj_t *obj);          // fade in and out, forever

lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, Fill fill,
                 std::function<void()> tapped, bool large = true, const bool *silent = nullptr);  // silent: no click while true
void button_set(lv_obj_t *button, const char *text, Fill fill);

// Big gold numbers. Stays centred on cx as the text gets longer or shorter.
class Digits {
public:
    void create(lv_obj_t *parent, int cx, int y, const char *text, int gap = 6);
    void set(const std::string &text);
    void centre(int cx) { cx_ = cx; lv_obj_set_x(box_, cx_ - width_ / 2); }
    int width() const { return width_; }
    lv_obj_t *obj() const { return box_; }

private:
    static constexpr int MAX = 8;
    lv_obj_t *box_ = nullptr, *img_[MAX] = {};
    std::string text_;
    int cx_ = 0, y_ = 0, gap_ = 6, width_ = 0;
};

// Two digits with an up and a down button. Holding a button repeats.
class Wheel {
public:
    static constexpr int W = 116, H = 192, BUTTON_H = 40;
    void create(lv_obj_t *parent, const char *name, int x, int y, int *value, int low, int high,
                std::function<void()> changed);
    void refresh();

private:
    void nudge(int by);
    Digits digits_;
    int *value_ = nullptr, low_ = 0, high_ = 0;
    std::function<void()> changed_;
};
