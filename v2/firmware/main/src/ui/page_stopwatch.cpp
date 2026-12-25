#include "pages.h"

static Digits watch;
static lv_obj_t *start, *timer_button;
static Wheel minute_wheel, second_wheel;
static int64_t warn_until = 0;

static void create(Brain &b, lv_obj_t *page, lv_obj_t *upper) {
    picture(page, &cloud_small_sprite, 20, 252);
    picture(page, &cloud_mid_sprite, 196, 246);
    picture(page, &cloud_small_sprite, 388, 254);
    room_name(page, 2, "STOPWATCH");
    nav(page, "TIMER", true);
    watch.create(page, SCREEN_W / 2, 52, "00:00.00", 4);
    start = button(page, "Start", 44, 164, 188, 68, Fill::Pink, [&b] { b.stopwatch.toggle(b.now()); });
    button(page, "Reset", 44 + 188 + BUTTON_GAP, 164, 188, 68, Fill::Bronze, [&b] { b.stopwatch.reset(); });

    nav(upper, "WATCH", false);
    corner(label(upper, "TIMER", COLOR_CREAM, true), false, 0);
    const int x = MARGIN, minute_x = x + Wheel::W + WHEEL_GAP;
    auto changed = [&b] { b.save_soon(); };
    minute_wheel.create(upper, "MIN", x, WHEELS_Y, &b.timer.minutes, 0, 99, changed);
    second_wheel.create(upper, "SEC", minute_x, WHEELS_Y, &b.timer.seconds, 0, 59, changed);
    picture(upper, digit_sprite(':'), x + Wheel::W + (WHEEL_GAP - 21) / 2, WHEELS_Y + Wheel::DIGITS_Y);
    timer_button = button(upper, "Start", SIDE_X, WHEELS_Y + Wheel::DIGITS_Y - 1, SIDE_W, DIGITS_H, Fill::Pink, [&b] {
        if (b.timer.running()) b.timer.cancel();
        else if (!b.timer.start(b.now())) warn_until = b.now() + 1500;
    });
}

static void update(Brain &b) {
    const int64_t ms = b.stopwatch.elapsed(b.now());
    char s[12];
    snprintf(s, sizeof s, "%02d:%02d.%02d", (int)(ms / 60000 % 100), (int)(ms / 1000 % 60), (int)(ms / 10 % 100));
    watch.set(s);

    static int seen = -1;
    const int state = b.stopwatch.running() ? 2 : ms > 0 ? 1 : 0;
    if (seen != state) {
        seen = state;
        button_set(start, state == 2 ? "Stop" : state ? "Resume" : "Start", state == 2 ? Fill::Gold : Fill::Pink);
    }

    // The same numbers count down in place, so nothing jumps when it starts.
    const bool running = b.timer.running();
    const int left = (int)((b.timer.left(b.now()) + 999) / 1000);  // round up, so it ends on 00:00
    for (Wheel *w : {&minute_wheel, &second_wheel}) w->buttons(!running);
    minute_wheel.show_as(running ? left / 60 : b.timer.minutes);
    second_wheel.show_as(running ? left % 60 : b.timer.seconds);
    static int seen_timer = -1;
    const int timer_state = running ? 1 : b.now() < warn_until ? 2 : 0;
    if (seen_timer != timer_state) {
        seen_timer = timer_state;
        button_set(timer_button, timer_state == 1 ? "Stop" : timer_state == 2 ? "Set a\ntime" : "Start",
                   timer_state == 1 ? Fill::Gold : timer_state ? Fill::Bronze : Fill::Pink);
    }
}

const Page stopwatch_page = {create, update};
