#include "pages.h"

static Digits watch, countdown;
static lv_obj_t *start, *wheels, *counting, *timer_button;
static Wheel minute_wheel, second_wheel;
static int64_t warn_until = 0;

static std::string minutes_seconds(int64_t ms) {
    char s[8];
    const int total = (int)((ms + 999) / 1000);  // round up, so it ends on 00:00
    snprintf(s, sizeof s, "%02d:%02d", total / 60 % 100, total % 60);
    return s;
}

static void create(Brain &b, lv_obj_t *page, lv_obj_t *upper) {
    picture(page, &cloud_small_sprite, 20, 264);
    picture(page, &cloud_mid_sprite, 196, 258);
    picture(page, &cloud_small_sprite, 388, 268);
    room_name(page, 2, "STOPWATCH");
    corner(label(page, "^ TIMER", COLOR_PINK), true, 0);
    watch.create(page, SCREEN_W / 2, 64, "00:00.00", 4);
    start = button(page, "Start", 28, 188, 200, 52, Fill::Pink, [&b] { b.stopwatch.toggle(b.now()); });
    button(page, "Reset", 252, 188, 200, 52, Fill::Bronze, [&b] { b.stopwatch.reset(); });

    corner(label(upper, "v WATCH", COLOR_PINK), true, 0);
    wheels = box(upper, 0, 0, SCREEN_W, 240);
    const int gap = 32, x = (SCREEN_W - Wheel::W * 2 - gap) / 2, y = 36;
    auto changed = [&b] { b.save_soon(); };
    minute_wheel.create(wheels, "MIN", x, y, &b.timer.minutes, 0, 99, changed);
    second_wheel.create(wheels, "SEC", x + Wheel::W + gap, y, &b.timer.seconds, 0, 59, changed);
    pulse(picture(wheels, digit_sprite(':'), x + Wheel::W + (gap - 21) / 2, y + 48));
    counting = box(upper, 0, 0, SCREEN_W, 240);
    countdown.create(counting, SCREEN_W / 2, 84, "00:00");
    timer_button = button(upper, "Start", 72, 250, 336, 52, Fill::Pink, [&b] {
        if (b.timer.running()) b.timer.cancel();
        else if (!b.timer.start(b.now())) warn_until = b.now() + 900;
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

    const bool running = b.timer.running();
    show(wheels, !running);
    show(counting, running);
    if (running) countdown.set(minutes_seconds(b.timer.left(b.now())));
    static int seen_timer = -1;
    const int timer_state = running ? 1 : b.now() < warn_until ? 2 : 0;
    if (seen_timer != timer_state) {
        seen_timer = timer_state;
        button_set(timer_button, timer_state == 1 ? "Cancel" : timer_state == 2 ? "Set a time" : "Start",
                   timer_state ? Fill::Gold : Fill::Pink);
    }
}

const Page stopwatch_page = {create, update};
