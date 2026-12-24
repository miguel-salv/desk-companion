#include "ui.h"
#include <cstdlib>
#include "../audio/sound.h"
#include "letters.h"
#include "more.h"
#include "odd_star_view.h"
#include "pages.h"
#include "setup_screen.h"
#include "voice_screen.h"

// All the rooms sit side by side in one big "world", with the sky behind them.
// Moving between pages just slides the world. The upper row is y = 0.
static constexpr int WORLD_W = ROOMS * SCREEN_W;
static constexpr int SLIDE_MS = 180;
static const Page *const pages[ROOMS] = {&clock_page, &weather_page, &stopwatch_page, &game_page, &friend_page, &more_page};

static Brain *brain;
static lv_obj_t *world, *spare_sky, *lower[ROOMS], *upper[ROOMS];
static lv_indev_t *finger;
static int room = 0;
static bool up = false;

static struct { lv_obj_t *box, *ampm, *date, *alarm; Digits digits; } night;
static struct { lv_obj_t *box, *title; Digits digits; lv_obj_t *ampm; } ring;

static struct {
    bool down = false, ignore = false, was_letter = false;
    int x = 0, y = 0, start_x = 0, start_y = 0;
    uint32_t since = 0;
} touch;

// ---- Shared by the pages ----

void corner(lv_obj_t *l, bool right, int line) {
    lv_obj_align(l, right ? LV_ALIGN_TOP_RIGHT : LV_ALIGN_TOP_LEFT, right ? -MARGIN : MARGIN, 10 + line * 22);
}

void room_name(lv_obj_t *page, int active, const char *name) {
    for (int i = 0; i < ROOMS; i++) {
        lv_obj_t *dot = box(page, 16 + i * 16, 299, 10, 10);
        lv_obj_set_style_border_color(dot, COLOR_GOLD, 0);
        lv_obj_set_style_border_width(dot, 2, 0);
        lv_obj_set_style_bg_color(dot, COLOR_GOLD, 0);
        lv_obj_set_style_bg_opa(dot, i == active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    }
    lv_obj_set_pos(label(page, name, COLOR_CREAM), 22 + ROOMS * 16, 297);
}

// ---- Moving around ----

static int world_y() { return up ? 0 : -SCREEN_H; }

static void settle() {
    lv_anim_del(world, nullptr);
    lv_obj_set_x(lower[room], room * SCREEN_W);
    lv_obj_set_pos(world, -room * SCREEN_W, world_y());
}

static void slide(lv_anim_exec_xcb_t set, int from, int to) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, world);
    lv_anim_set_exec_cb(&a, set);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_time(&a, SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_ready_cb(&a, [](lv_anim_t *) { settle(); });
    lv_anim_start(&a);
}

bool ui_showing(int r, bool upper) {
    return room == r && up == upper && brain->ringing() == Ringing::No && brain->display() == DisplayMode::Awake && !letters_open() && !setup_screen_open() && !more_open();
}

static bool sliding() { return lv_anim_get(world, nullptr) != nullptr; }

// The page in plain view, with the upper row from ROOMS on. -1 if something covers it or it is moving.
static int open_page() {
    if (sliding() || brain->ringing() != Ringing::No || brain->display() == DisplayMode::Night || letters_open() || setup_screen_open() || more_open()) return -1;
    if (room == GAME_ROOM && !up && brain->game.state == StarCatch::State::Playing) return -1;
    return room + (up ? ROOMS : 0);
}

void ui_go(int to) {
    if (to < 0 || to >= ROOMS) return;
    more_close();
    const bool arrived = to == 0 && room != 0;
    if (room == GAME_ROOM && to != GAME_ROOM && brain->game.state == StarCatch::State::Playing) {
        brain->game.quit();
        sound_loop(Tune::None);
    }
    room = to;
    up = false;
    settle();
    if (arrived) clock_page_hello();
}

void ui_swipe(Swipe s) {
    if (sliding() || brain->ringing() != Ringing::No || brain->display() == DisplayMode::Night || letters_open() || setup_screen_open() || more_open() || odd_star_card()) return;
    if (room == GAME_ROOM && brain->game.state == StarCatch::State::Playing) return;
    if (s == Swipe::Up || s == Swipe::Down) {
        const bool want = s == Swipe::Up;
        if (want == up) return;
        const int from = world_y();
        up = want;
        slide([](void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, (lv_coord_t)v); }, from, world_y());
    } else {
        if (up) return;  // come back down first
        const int dir = s == Swipe::Left ? 1 : -1;
        const int from = -room * SCREEN_W, landing = room + dir;
        room = (landing + ROOMS) % ROOMS;
        // Going past the last room: borrow the next one, and a second sky.
        lv_obj_set_x(lower[room], landing * SCREEN_W);
        if (landing != room) {
            lv_img_set_src(spare_sky, sky_sprite(room));
            lv_obj_set_x(spare_sky, landing * SCREEN_W);
        }
        slide([](void *o, int32_t v) { lv_obj_set_x((lv_obj_t *)o, (lv_coord_t)v); }, from, -landing * SCREEN_W);
        if (room == 0) clock_page_hello();
    }
    sound_play(Sfx::Swipe);
}

// ---- Touch ----

void ui_pointer(bool down, int x, int y) {
    if (down) {
        x = LV_CLAMP(0, x, SCREEN_W - 1);
        y = LV_CLAMP(0, y, SCREEN_H - 1);
        if (!touch.down) {
            touch.start_x = x;
            touch.start_y = y;
            touch.since = lv_tick_get();
            // The first touch at night only wakes the screen.
            touch.ignore = brain->display() == DisplayMode::Night;
        }
        touch.x = x;
        touch.y = y;
        touch.down = true;
        brain->touched();
        if (letters_open()) {
            if (!touch.ignore && brain->ringing() == Ringing::No) letters_pointer(true, x, y);
            touch.was_letter = true;
            return;
        }
        if (!touch.ignore && brain->ringing() == Ringing::No && more_pointer(true, x, y)) return;
        if (!touch.ignore) odd_star_touch(*brain, true, x, y);
        if (!touch.ignore && room == GAME_ROOM && !up) game_page_drag(*brain, x);
        // A drag is not a tap on whatever it started on.
        const bool playing = brain->game.state == StarCatch::State::Playing;
        if (!playing && LV_MAX(abs(x - touch.start_x), abs(y - touch.start_y)) >= 24) lv_indev_wait_release(finger);
        return;
    }
    if (!touch.down) return;
    touch.down = false;
    letters_pointer(false, 0, 0);
    more_pointer(false, touch.x, touch.y);
    const bool odd = odd_star_touch(*brain, false, 0, 0);
    const bool letter = touch.was_letter;
    touch.was_letter = false;
    if (letter || odd || touch.ignore || lv_tick_elaps(touch.since) > 800) return;
    const int dx = touch.x - touch.start_x, dy = touch.y - touch.start_y;
    if (abs(dx) >= 28 && abs(dx) >= abs(dy) + 14) ui_swipe(dx < 0 ? Swipe::Left : Swipe::Right);
    else if (abs(dy) >= 28 && abs(dy) >= abs(dx) + 14) ui_swipe(dy < 0 ? Swipe::Up : Swipe::Down);
}

static void read_finger(lv_indev_drv_t *, lv_indev_data_t *data) {
    data->point.x = (lv_coord_t)touch.x;
    data->point.y = (lv_coord_t)touch.y;
    data->state = touch.down && !touch.ignore ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// ---- Covers: the night clock, and the alarm or timer ringing ----

lv_obj_t *cover() {
    lv_obj_t *c = box(lv_layer_top(), 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);  // so touches don't reach the page below
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    show(c, false);
    return c;
}

static lv_obj_t *stacked_ampm(lv_obj_t *parent, const Digits &d, int cx, int y) {
    lv_obj_t *l = label(parent, " \n ", COLOR_GOLD, true);
    lv_obj_set_style_text_line_space(l, 4, 0);
    lv_obj_set_pos(l, cx + d.width() / 2 + 10, y + DIGITS_H - 52);
    return l;
}

static lv_obj_t *banner, *banner_text;

static void create_banner() {
    banner = box(lv_layer_top(), 0, 0, SCREEN_W, 36);
    lv_obj_set_style_bg_color(banner, lv_color_make(111, 62, 87), 0);
    lv_obj_set_style_bg_opa(banner, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(banner, COLOR_GOLD, 0);
    lv_obj_set_style_border_width(banner, 2, 0);
    banner_text = label(banner, "", COLOR_CREAM);
    lv_obj_center(banner_text);
    show(banner, false);
}

// News from the other clock: a banner, a sound, and Kirby waves for a hi.
static void update_banner() {
    const std::string &text = brain->pal.toast();
    show(banner, !text.empty());
    if (!text.empty()) set_text(banner_text, text);
    static unsigned seen = 0;
    if (seen == brain->pal.chimes()) return;
    seen = brain->pal.chimes();
    const bool hi = text.rfind("HI", 0) == 0;
    sound_play(hi ? Sfx::Hi : Sfx::News);
    if (hi) clock_page_hello();
}

static void create_covers() {
    const int cx = SCREEN_W / 2 - 17;
    night.box = cover();
    lv_obj_set_style_bg_color(night.box, lv_color_black(), 0);
    night.digits.create(night.box, cx, 104, "--:--");
    night.ampm = stacked_ampm(night.box, night.digits, cx, 104);
    night.date = label(night.box, "", COLOR_CREAM);
    night.alarm = label(night.box, "", COLOR_GOLD);
    lv_obj_align(night.date, LV_ALIGN_TOP_MID, 0, 72);
    lv_obj_align(night.alarm, LV_ALIGN_TOP_MID, 0, 220);

    ring.box = cover();
    lv_obj_set_style_bg_color(ring.box, COLOR_INK, 0);
    picture(ring.box, sky_sprite(0), 0, 0);
    ring.title = label(ring.box, "", COLOR_GOLD, true);
    pulse(ring.title);
    ring.digits.create(ring.box, cx, 78, "00:00");
    ring.ampm = stacked_ampm(ring.box, ring.digits, cx, 78);
    button(ring.box, "Dismiss", 100, 214, 280, 64, Fill::Red, [] { brain->dismiss(); });
}

static void update_covers() {
    static DisplayMode seen_mode = DisplayMode::Awake;
    const DisplayMode mode = brain->display();
    if (mode != seen_mode) {
        // Go home when left alone, unless something is being timed.
        const bool timing = brain->stopwatch.running() || brain->timer.running();
        if (mode == DisplayMode::Night || (mode == DisplayMode::Resting && !timing && !more_stays())) ui_go(0);
        seen_mode = mode;
        show(night.box, mode == DisplayMode::Night);
    }
    if (mode == DisplayMode::Night) {
        const ClockText t = clock_text(*brain);
        night.digits.set(t.time);
        set_text(night.ampm, t.ampm);
        set_text(night.date, t.date);
        set_text(night.alarm, brain->alarm.on ? "ALARM " + alarm_text(brain->alarm) : "");
    }

    static Ringing seen_ring = Ringing::No;
    const Ringing now = brain->ringing();
    show(world, mode != DisplayMode::Night && now == Ringing::No && !letters_open() && !setup_screen_open() && !more_open());  // don't draw what can't be seen
    if (now == seen_ring) return;
    seen_ring = now;
    show(ring.box, now != Ringing::No);
    const bool playing = brain->game.state == StarCatch::State::Playing;
    sound_loop(now != Ringing::No ? Tune::Alarm : playing ? Tune::Game : Tune::None);
    if (now == Ringing::No) return;
    char s[8];
    const bool alarm = now == Ringing::Alarm;
    const int h = brain->alarm.hour;
    if (alarm) snprintf(s, sizeof s, "%02d:%02d", h % 12 ? h % 12 : 12, brain->alarm.minute);
    else snprintf(s, sizeof s, "%02d:%02d", brain->timer.minutes, brain->timer.seconds);
    ring.digits.set(s);
    ring.digits.centre(SCREEN_W / 2 - (alarm ? 17 : 0));  // leaves room for AM/PM
    set_text(ring.title, alarm ? "ALARM" : "TIME UP");
    set_text(ring.ampm, !alarm ? " \n " : h >= 12 ? "P\nM" : "A\nM");
    lv_obj_align(ring.title, LV_ALIGN_TOP_MID, 0, 28);
}

// ---- Setup and loop ----

void ui_drawn_rows(int &first, int &last) {
    const lv_disp_t *d = _lv_refr_get_disp_refreshing();
    first = SCREEN_H;
    last = -1;
    for (int i = 0; i < d->inv_p; i++) {
        if (d->inv_area_joined[i]) continue;
        first = LV_MIN(first, d->inv_areas[i].y1);
        last = LV_MAX(last, d->inv_areas[i].y2);
    }
}

void ui_create(Brain &b) {
    brain = &b;
    if (!sprites_init()) LV_LOG_ERROR("not enough memory for the pictures");

    static lv_indev_drv_t driver;
    lv_indev_drv_init(&driver);
    driver.type = LV_INDEV_TYPE_POINTER;
    driver.read_cb = read_finger;
    driver.long_press_time = 350;
    driver.long_press_repeat_time = 100;
    finger = lv_indev_drv_register(&driver);

    lv_obj_t *screen = lv_scr_act();
    lv_obj_set_style_bg_color(screen, COLOR_INK, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    world = box(screen, 0, -SCREEN_H, WORLD_W, SCREEN_H * 2);
    lv_obj_add_flag(world, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    for (int i = 0; i < ROOMS; i++) picture(world, sky_sprite(i), i * SCREEN_W, 0);
    spare_sky = picture(world, sky_sprite(0), WORLD_W, 0);
    odd_star_create(b, world);  // before the pages, so it is behind everything on them
    for (int i = 0; i < ROOMS; i++) {
        upper[i] = box(world, i * SCREEN_W, 0, SCREEN_W, SCREEN_H);
        lower[i] = box(world, i * SCREEN_W, SCREEN_H, SCREEN_W, SCREEN_H);
        pages[i]->create(b, lower[i], upper[i]);
    }
    letters_create(b);
    voice_screen_create(b);
    setup_screen_create(b);
    create_banner();
    create_covers();
    ui_update();
}

void ui_update() {
    for (const Page *p : pages) p->update(*brain);
    if (odd_star_update(*brain, open_page(), (up ? upper : lower)[room])) touch.ignore = true;  // it has done its work. Lift it first
    letters_update(*brain);
    setup_screen_update(*brain);
    update_banner();
    update_covers();
}
