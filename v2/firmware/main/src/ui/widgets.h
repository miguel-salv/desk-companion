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

// What a button's colour means, everywhere:
// Pink does the main thing or is switched on, Gold stops something that is going,
// Bronze is everything else, and Red is only for erasing.
enum class Fill { Pink, Gold, Red, Bronze };

constexpr int MARGIN = 12;      // from what you see to every edge of the screen
constexpr int BUTTON_GAP = 16;  // between two buttons
constexpr int BOTTOM_Y = 294;   // small text on the bottom line
constexpr int DIGITS_H = 96;
constexpr int TAP = 60;         // 9 mm: the smallest thing to aim a finger at

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h);  // invisible container
lv_obj_t *picture(lv_obj_t *parent, const lv_img_dsc_t *src, int x, int y);
lv_obj_t *label(lv_obj_t *parent, const char *text, lv_color_t color, bool large = false);
void set_text(lv_obj_t *label, const std::string &text);  // redraws only on change
void set_color(lv_obj_t *label, lv_color_t color);         // so does this
// Align labels once, when creating them. LVGL keeps them aligned as the text
// changes, and aligning again redraws them even if nothing moved.
// Both allow for the gap after each letter, so it is the ink that lines up.
lv_obj_t *centred(lv_obj_t *label, int y);              // across the parent
lv_obj_t *to_right(lv_obj_t *label, int y, int in = 0);  // to the margin, or this far inside it
void show(lv_obj_t *obj, bool visible);
void bob(lv_obj_t *obj, int y);     // float gently, forever
void pulse(lv_obj_t *obj);          // fade in and out, forever

lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, Fill fill,
                 std::function<void()> tapped, bool large = true);
void button_set(lv_obj_t *button, const char *text, Fill fill);
void tap_margin(lv_obj_t *button, int around);  // can be tapped this far outside its edges

// The hint in the top right corner: swipe this way for that page. A tap works too.
lv_obj_t *nav(lv_obj_t *parent, const char *text, bool up);
void nav_set(lv_obj_t *nav, const std::string &text, bool lit);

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

// Two digits with an up and a down button, and a name below. Holding a button repeats.
class Wheel {
public:
    static constexpr int W = 116, BUTTON_H = TAP, DIGITS_Y = BUTTON_H + 8, H = 232;  // 10 between digits and buttons
    void create(lv_obj_t *parent, const char *name, int x, int y, int *value, int low, int high,
                std::function<void()> changed);
    void refresh();
    void show_as(int value) { set(value); }  // some other number, for now
    void buttons(bool visible);  // and the name

private:
    void set(int value);
    void nudge(int by);
    Digits digits_;
    lv_obj_t *up_ = nullptr, *down_ = nullptr, *name_ = nullptr;
    int *value_ = nullptr, low_ = 0, high_ = 0;
    std::function<void()> changed_;
};
