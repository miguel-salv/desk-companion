#include "slow_catch_view.h"
#include <cmath>
#include <cstdlib>
#include "../audio/sound.h"
#include "more.h"
#include "pages.h"
#include "widgets.h"

SlowCatch &slow_catch(Brain &b) { return *(SlowCatch *)b.features.find("catch"); }

lv_color_t comet_colour(int i) {
    static const uint8_t c[COMET_COLOURS][3] = {{255, 214, 92}, {255, 142, 200}, {132, 230, 196}, {132, 180, 255}, {204, 160, 255}};
    return lv_color_make(c[i % COMET_COLOURS][0], c[i % COMET_COLOURS][1], c[i % COMET_COLOURS][2]);
}

// ---- The picture. One small image, painted again when it changes ----

static constexpr int ART_W = 40, ART_H = 38, CX = 13, CY = 24;  // in double-size pixels, and where the comet is in it
enum class Shape { Comet, Star, Nest };
struct Look {
    Shape shape = Shape::Nest;
    int colour = 0, tail = 0, form = 0, sky = 0;
    bool glint = false;
    bool operator==(const Look &o) const {
        return shape == o.shape && colour == o.colour && tail == o.tail && form == o.form && sky == o.sky && glint == o.glint;
    }
};
static lv_img_dsc_t art;
static uint8_t *pixels;

static void dot(int x, int y, lv_color_t c, lv_opa_t opa) {
    if (x < 0 || y < 0 || x >= ART_W || y >= ART_H) return;
    for (int i = 0; i < 4; i++) {
        uint8_t *p = pixels + ((y * 2 + i / 2) * ART_W * 2 + x * 2 + i % 2) * 3;
        p[0] = (uint8_t)(c.full & 255);
        p[1] = (uint8_t)(c.full >> 8);
        p[2] = opa;
    }
}

static void block(int x, int y, int w, int h, lv_color_t c, lv_opa_t opa = LV_OPA_COVER) {
    for (int i = 0; i < w * h; i++) dot(x + i % w, y + i / w, c, opa);
}

static void paint(const Look &k) {
    memset(pixels, 0, ART_W * ART_H * 12);
    if (k.shape == Shape::Nest) {  // where it will hang when it comes back
        for (int i = 0; i < 8; i++) {
            const float a = i * 0.7854f + 0.39f;
            dot(CX + (int)lroundf(8 * cosf(a)), CY + (int)lroundf(8 * sinf(a)), COLOR_CREAM, i % 2 ? LV_OPA_70 : LV_OPA_40);
        }
        return;
    }
    const lv_color_t c = comet_colour(k.colour), dark = lv_color_mix(c, lv_color_make(112, 40, 84), 130), pale = lv_color_mix(c, COLOR_CREAM, 90);
    // The tail streams up to the right, longer with every throw until it starts again.
    for (int i = k.tail - 1; i >= 0; i--) {
        const int x = CX + 5 + i * 2, y = CY - 7 - i * 8 / 5, size = LV_MAX(1, 4 - i / 2);
        block(x, y, size, size, i % 2 ? c : pale, (lv_opa_t)(250 - i * 16));
        if (i % 2) dot(x + size + 1, y + size + 1, c, LV_OPA_60);
    }
    for (int y = -10; y <= 10; y++) for (int x = -10; x <= 10; x++) {
        const float round = hypotf(x, y), across = (float)(abs(x) + abs(y)), widest = (float)LV_MAX(abs(x), abs(y));
        float d = k.form == 1 ? across * 0.78f : k.form == 2 ? LV_MAX(widest * 1.1f, across * 0.72f)
                : k.form == 3 ? round + 1.5f * fabsf(sinf(2 * atan2f(y, x))) : round;
        if (k.shape == Shape::Star) d = across * 0.62f + LV_MIN(abs(x), abs(y)) * 0.9f;
        if (d <= 3.2f) dot(CX + x, CY + y, x + y < -2 ? lv_color_white() : COLOR_CREAM, LV_OPA_COVER);
        else if (d <= 5.4f) dot(CX + x, CY + y, x + y > 3 ? c : pale, LV_OPA_COVER);
        else if (d <= 6.7f) dot(CX + x, CY + y, x + y > 2 ? dark : c, LV_OPA_COVER);
        else if (d <= 9.6f && (x + y) % 2 == 0 && k.shape != Shape::Star && !pixels[((CY + y) * 2 * ART_W * 2 + (CX + x) * 2) * 3 + 2]) dot(CX + x, CY + y, c, k.glint ? 110 : 64);
    }
    if (k.glint) for (int i : {-1, 1}) {
        for (int far : {8, 9, 11}) { dot(CX + i * far, CY, COLOR_CREAM, LV_OPA_COVER); dot(CX, CY + i * far, COLOR_CREAM, LV_OPA_COVER); }
    }
    // What came with it from the sky it was thrown through.
    const lv_color_t rain = lv_color_make(140, 170, 232);
    const int low = k.glint ? 1 : 0;
    switch ((Through)k.sky) {
        case Through::Nothing: break;
        case Through::Rain: block(CX - 6, CY + 8 + low, 1, 3, rain); block(CX, CY + 10 - low, 1, 3, rain); block(CX + 6, CY + 8 + low, 1, 3, rain); break;
        case Through::Snow: block(CX - 9, CY + 6 + low, 2, 2, COLOR_CREAM); block(CX - 1, CY + 11 - low, 2, 2, COLOR_CREAM); block(CX + 7, CY + 7 + low, 2, 2, COLOR_CREAM); break;
        case Through::Wind: block(CX - 12, CY - 7 + low, 6, 1, COLOR_CREAM, LV_OPA_80); block(CX - 13, CY + 8 - low, 8, 1, COLOR_CREAM, LV_OPA_80); break;
        case Through::Night:
            for (int s : {-1, 1}) {
                const int x = CX + (s < 0 ? -9 : 8), y = CY + (s < 0 ? -7 : 8);
                block(x - 1, y, 3, 1, COLOR_GOLD); block(x, y - 1, 1, 3, COLOR_GOLD);
            }
            break;
    }
}

// ---- What is going on ----

enum class Act {
    Rest,       // hanging, or waiting at the edge, or away
    Held,
    Leaving,    // off to the other clock, or to Kirby the long way round
    Entering,
    Falling,    // back to the hook
    ToKirby, WithKirby, FromKirby,
};

static constexpr int SPECKS = 10, FRAME_MS = 33, REACH = 36;
static constexpr int64_t AROUND_MS = 20 * 60 * 1000;  // touched this lately: someone is there to see it

static lv_obj_t *comet, *speck[SPECKS];
static Kirby *kirby;
static Look shown;
static Act act = Act::Rest;
static Grip grip;
static Flight flight;
static Throw thrown;               // the one in the air, or in his mouth
static float at_x, at_y;           // the middle of the comet
static int finger_x, finger_y, colour = 0;
static uint32_t last_frame = 0, kirby_until = 0, showing_since = 0;
static uint32_t speck_born[SPECKS];
static bool real = false;          // it is the comet going to the other clock
static bool star = false;          // a spare from Kirby, while the comet is away
static bool asked_in = false;      // someone tapped it at the edge
static bool was_showing = false, finger_down = false, path_laid = false, opened_mouth = false;
static int64_t touched_at = -AROUND_MS;
static int announced = 0, next_speck = 0, bounced = 0;
static lv_point_t path[SPECKS];    // left hanging after a throw, until it comes back
static int path_ms[SPECKS];
static std::string say;
static int64_t say_until = -1;

static void tell(Brain &b, const char *text, int ms = 5000) { say = text; say_until = b.now() + ms; }

static void sing(Brain &b, const Note *notes, int count) {
    if (!b.quiet()) sound_notes(notes, count);
}
template <int N> static void sing(Brain &b, const Note (&n)[N]) { sing(b, n, N); }
static const Note grab[]   = {{587, 40, 3}, {740, 50, 3}};
static const Note tint[]   = {{1109, 30, 2}};
static const Note away[]   = {{587, 45, 4}, {740, 45, 4}, {988, 60, 4}, {1319, 130, 2}};
static const Note coming[] = {{1319, 90, 3}, {988, 70, 4}, {740, 110, 3}};
static const Note bounce[] = {{370, 40, 5}, {494, 50, 3}};
static const Note settle[] = {{740, 60, 3}, {988, 130, 3}};
static const Note gulp[]   = {{494, 45, 5}, {330, 80, 5}};
static const Note pop[]    = {{440, 35, 5}, {880, 60, 4}};
static const Note knock[]  = {{988, 120, 3}, {0, 90, 0}, {1319, 200, 3}};

static void place(float x, float y) {
    at_x = x;
    at_y = y;
    lv_obj_set_pos(comet, (int)lroundf(x) - CX * 2 - 1, (int)lroundf(y) - CY * 2 - 1);
}

static void wear(const Look &k) {
    if (k == shown || !pixels) return;
    shown = k;
    paint(k);
    lv_obj_invalidate(comet);
}

static Look look(const SlowCatch &f, bool hanging) {
    Look k;
    const int n = f.count();
    k.shape = star ? Shape::Star : Shape::Comet;
    k.colour = star ? 0 : colour;
    if (star) return k;
    k.form = n / 12 % 4;                          // every dozen throws it is a new shape,
    if (hanging) k.tail = 3 + n % 12 / 2;         // and in between its tail grows
    if (f.count() && !f.throws().empty()) k.sky = f.throws().back().sky;
    return k;
}

static int last_colour(const SlowCatch &f) { return f.throws().empty() ? colour : f.throws().back().colour; }

// ---- Specks: what a flight leaves behind ----

static void speck_at(int i, int x, int y, int size, lv_color_t c, lv_opa_t opa) {
    lv_obj_set_size(speck[i], size, size);
    lv_obj_set_pos(speck[i], x - size / 2, y - size / 2);
    lv_obj_set_style_bg_color(speck[i], c, 0);
    lv_obj_set_style_bg_opa(speck[i], opa, 0);
    show(speck[i], true);
}

static void clear_specks() {
    for (lv_obj_t *s : speck) show(s, false);
    path_laid = false;
}

// Ten points evenly along the way it goes off the screen.
static void plan_path(const Throw &t) {
    float length = 0;
    for (int pass = 0; pass < 2; pass++) {
        Flight f = Flight::thrown(t);
        float gone = 0;
        int i = 0;
        while (!f.gone() && f.ms() < Flight::LONGEST_MS) {
            const float x = f.x, y = f.y;
            f.step();
            gone += hypotf(f.x - x, f.y - y);
            while (pass && i < SPECKS && gone >= length * (i + 1) / (SPECKS + 1)) {
                path[i] = {(lv_coord_t)f.x, (lv_coord_t)f.y};
                path_ms[i++] = f.ms();
            }
        }
        for (; pass && i < SPECKS; i++) { path[i] = {-20, -20}; path_ms[i] = Flight::LONGEST_MS; }
        length = gone;
    }
}

static void lay_path(int up_to_ms, int tint) {
    for (int i = 0; i < SPECKS; i++)
        if (path_ms[i] <= up_to_ms && lv_obj_has_flag(speck[i], LV_OBJ_FLAG_HIDDEN))
            speck_at(i, path[i].x, path[i].y, i % 3 == 1 ? 4 : 2, comet_colour(tint), (lv_opa_t)(130 + i % 2 * 60));
}

static float from_x, from_y;  // where the last speck was dropped
static void shed(int tint) {  // a short trail that fades, for every other flight
    const uint32_t now = lv_tick_get();
    if (hypotf(at_x - from_x, at_y - from_y) > 24) {
        speck_at(next_speck, (int)from_x, (int)from_y, 6, comet_colour(tint), LV_OPA_80);
        speck_born[next_speck] = now;
        next_speck = (next_speck + 1) % 7;
        from_x = at_x;
        from_y = at_y;
    }
}
static void fade_specks() {
    if (path_laid) return;
    for (int i = 0; i < SPECKS; i++) {
        if (lv_obj_has_flag(speck[i], LV_OBJ_FLAG_HIDDEN)) continue;
        const uint32_t age = lv_tick_elaps(speck_born[i]);
        const int size = age < 130 ? 6 : age < 260 ? 4 : 2;
        if (age > 420) show(speck[i], false);
        else if (lv_obj_get_width(speck[i]) != size) lv_obj_set_size(speck[i], size, size);
    }
}

// ---- Acts ----

static void rest() {
    act = Act::Rest;
    real = false;
    grip.drop();
    kirby->still(false);
}

static void start(Act a, const Flight &f) {
    act = a;
    flight = f;
    from_x = f.x;
    from_y = f.y;
    bounced = 0;
    opened_mouth = false;
    last_frame = lv_tick_get();
    kirby->still(true);  // he holds his breath and watches. It also halves what has to be redrawn
    if (!real) clear_specks();
}

static bool with_kirby(const SlowCatch &f) { return star || !f.linked(); }

static void let_go(Brain &b) {
    SlowCatch &f = slow_catch(b);
    Throw t;
    t.x = LV_CLAMP(0, (int)at_x, SCREEN_W);
    t.y = LV_CLAMP(0, (int)at_y, Flight::FLOOR);
    t.colour = colour;
    t.sky = (int)SlowCatch::through(b);
    const bool flung = grip.release(b.now(), t);
    if (flung && Flight::leaves(t)) {
        if (with_kirby(f)) {
            thrown = t;
            start(Act::Leaving, Flight::thrown(t));
            sing(b, away);
            return;
        }
        if (f.throw_it(b.platform(), t)) {
            thrown = f.throws().back();
            clear_specks();
            plan_path(thrown);
            path_laid = real = true;
            start(Act::Leaving, Flight::thrown(t));
            sing(b, away);
            return;
        }
        tell(b, "COULD NOT SAVE IT");
    }
    if (!star && f.linked()) colour = last_colour(f);  // it wasn't thrown, so it keeps the colour it had
    start(Act::Falling, Flight::home(at_x, at_y, flung ? (float)t.vx : 0, flung ? (float)t.vy : 0));
}

static void arrived(Brain &b) {
    SlowCatch &f = slow_catch(b);
    f.landed(b.platform());
    b.mood.cheer(b.now());
    kirby->hop();
    sing(b, settle);
    static const char *const from[THROUGHS] = {"IT IS YOURS", "FROM THE RAIN", "FROM THE SNOW", "FROM THE WIND", "FROM THE NIGHT"};
    const Throw &t = f.throws().back();
    const bool new_shape = t.n % 12 == 0;
    tell(b, new_shape ? "IT LOOKS NEW" : from[t.sky], 8000);
}

static void fly(Brain &b) {
    const uint32_t now = lv_tick_get(), gone = now - last_frame;
    if (gone < FRAME_MS) return;
    last_frame = now;
    for (int ms = LV_MIN((int)gone, 200); ms >= Flight::STEP_MS && !flight.over() && !(act == Act::Leaving && flight.gone()); ms -= Flight::STEP_MS) flight.step();
    last_frame -= gone < 200 ? gone % Flight::STEP_MS : 0;
    place(flight.x, flight.y);

    if (real) lay_path(flight.ms(), thrown.colour);
    else shed(star ? 0 : colour);
    if (bounced != flight.bounces()) { bounced = flight.bounces(); sing(b, bounce); }
    if (act == Act::Entering && flight.bumped() && !opened_mouth) { opened_mouth = true; kirby->hop(); sing(b, bounce); }

    const float from_mouth = hypotf(flight.x - Flight::MOUTH_X, flight.y - Flight::MOUTH_Y);
    if ((act == Act::Leaving && !real) || act == Act::ToKirby) {
        if (from_mouth < 130 && !opened_mouth) { opened_mouth = true; kirby->pose(Pose::Inhale, 900); }
        if (from_mouth < 40) {
            act = Act::WithKirby;
            show(comet, false);
            kirby->still(false);
            kirby->pose(Pose::Squash, 260);
            sing(b, gulp);
            // Usually he gives it back soon. Sometimes he keeps it for a bit.
            kirby_until = now + (lv_rand(0, 5) ? lv_rand(2500, 9000) : lv_rand(20000, 60000));
            return;
        }
    }
    if (act == Act::Leaving && flight.gone()) {
        if (!real) start(Act::ToKirby, Flight::to_kirby(thrown));
        else rest();
        return;
    }
    if (!flight.over()) return;
    const bool in = act == Act::Entering;
    rest();
    if (in) arrived(b);
}

static void kirby_throws(Brain &b) {
    if ((int32_t)(lv_tick_get() - kirby_until) < 0) return;
    kirby->pose(Pose::Inhale, 420);
    show(comet, true);
    place(Flight::MOUTH_X, Flight::MOUTH_Y);
    sing(b, pop);
    start(Act::FromKirby, Flight::home(Flight::MOUTH_X, Flight::MOUTH_Y, (float)lv_rand(130, 260), -(float)lv_rand(190, 300)));
}

// Where the front of it can be seen before it flies in.
static void edge_of(const Flight &f, float &x, float &y) {
    x = LV_CLAMP(6.0f, f.x, SCREEN_W - 6.0f);
    y = LV_CLAMP(6.0f, f.y, SCREEN_H - 80.0f);
}

static void hold(Brain &b) {
    const uint32_t now = lv_tick_get();
    const uint32_t gone = now - last_frame;
    if (gone < 15) return;
    last_frame = now;
    const float follow = 1 - expf(-(float)LV_MIN(gone, 100u) / 48);  // a little behind the finger, so it has weight
    const float x = at_x + (finger_x - at_x) * follow, y = at_y + (LV_MIN(finger_y, (int)Flight::FLOOR + 20) - at_y) * follow;
    if (fabsf(x - at_x) + fabsf(y - at_y) > 0.4f) place(x, y);
    if (star) return;
    static int begun = 0;
    const int turns = (int)(grip.held_ms(b.now()) / Grip::COLOUR_MS);
    if (turns == 0) begun = colour;
    const int want = (begun + turns) % COMET_COLOURS;
    if (want != colour) { colour = want; sing(b, tint); }
}

static void feel(Brain &b);
void slow_catch_update(Brain &b, bool showing) {
    SlowCatch &f = slow_catch(b);
    if (b.features.off() || !f.known()) {
        if (act != Act::Rest) rest();
        show(comet, false);
        for (lv_obj_t *s : speck) show(s, false);
        return;
    }
    const uint32_t now = lv_tick_get();
    if (showing && !was_showing) showing_since = now;
    was_showing = showing;

    // Anything on top of the page ends it at once. A throw is already saved, and
    // one that was coming in will come in again.
    if (!showing) {
        if (act != Act::Rest) {
            if (real) lay_path(Flight::LONGEST_MS, thrown.colour);
            else clear_specks();
            rest();
        }
        star = false;
    }
    if (f.here()) star = star && act != Act::Rest;

    if (act == Act::Rest && f.arriving()) {
        const Throw &t = f.throws().back();
        colour = t.colour;
        const bool page = b.ringing() == Ringing::No && ui_clock_page();
        if (announced != t.n) {
            announced = t.n;
            asked_in = false;
            if (!b.quiet() && page) {
                b.light_up();
                if (b.now() - touched_at > AROUND_MS) sing(b, knock);
            }
        }
        // By day it comes in as soon as someone is there. At night only if they ask.
        const bool around = !b.quiet() && b.now() - touched_at < AROUND_MS;
        if (showing && (asked_in || around) && !finger_down && now - showing_since > 500) {
            asked_in = false;
            clear_specks();
            start(Act::Entering, Flight::arriving(t));
            sing(b, coming);
        }
    }

    if (finger_down) feel(b);
    if (act == Act::Held) hold(b);
    else if (act == Act::WithKirby) kirby_throws(b);
    else if (act != Act::Rest) fly(b);
    fade_specks();

    const bool mine = f.here() || star;
    if (act == Act::Rest) {
        if (f.linked() && f.here() && !star) colour = last_colour(f);
        if (f.arriving()) {
            float x, y;
            edge_of(Flight::arriving(f.throws().back()), x, y);
            place(x, y);
        } else {
            static const int8_t drift[] = {0, -1, -2, -2, -1, 0, 1, 1};
            place(Flight::HOOK_X, (float)(Flight::HOOK_Y + (mine ? drift[now / 420 % 8] : 0)));
        }
        if (!path_laid && !f.here() && !f.throws().empty()) {  // after a restart
            clear_specks();
            plan_path(thrown = f.throws().back());
            path_laid = true;
            lay_path(Flight::LONGEST_MS, thrown.colour);
        }
        if (path_laid && f.here() && !f.arriving()) clear_specks();
    }
    show(comet, act != Act::WithKirby);
    const bool nest = act == Act::Rest && !mine;
    Look k = nest ? Look() : look(f, act == Act::Rest && !f.arriving());
    if (!nest && act == Act::Rest) k.glint = now / 900 % 3 == 0;
    if (act == Act::Held) k.glint = true;
    wear(k);
}

// ---- Touch ----

static void tapped(Brain &b) {
    SlowCatch &f = slow_catch(b);
    if (f.arriving()) { asked_in = true; return; }
    if (f.here() || star) { more_show("catch"); return; }
    if (b.pal.kirby_away()) { tell(b, f.on_its_way(b) ? "ON ITS WAY" : "WITH THEM"); return; }
    // Something to play with in the meantime.
    star = true;
    tell(b, "A SPARE STAR");
    kirby_until = lv_tick_get();
    act = Act::WithKirby;
}

// The hold is counted here as well as on each touch, since a finger that keeps
// still may not be reported again.
static void feel(Brain &b) {
    const Grip::State was = grip.state(), is = grip.move(finger_x, finger_y, b.now());
    if (is != Grip::State::Held || was == is) return;
    const SlowCatch &f = slow_catch(b);
    if (act != Act::Rest || f.arriving() || !(f.here() || star)) { grip.drop(); return; }
    act = Act::Held;
    last_frame = lv_tick_get();
    kirby->still(true);
    sing(b, grab);
}

bool slow_catch_touch(Brain &b, bool down, int x, int y, bool in_front) {
    if (b.features.off() || !slow_catch(b).known()) return false;
    const bool first = down && !finger_down;
    finger_down = down;
    if (down) touched_at = b.now();
    if (!in_front) {
        if (act == Act::Held) rest();  // the alarm, perhaps. Never throw it by accident
        grip.drop();
        return false;
    }
    if (down) {
        finger_x = x;
        finger_y = y;
        if (first && act == Act::Rest && LV_ABS(x - (int)at_x) <= REACH && LV_ABS(y - (int)at_y) <= REACH) grip.down(x, y, b.now());
        feel(b);
        return act == Act::Held;
    }
    if (act == Act::Held) { let_go(b); return true; }
    const bool tap = grip.state() == Grip::State::Maybe && act == Act::Rest;
    grip.drop();
    if (tap) tapped(b);
    return tap;
}

void slow_catch_line(Brain &b, std::string &line) {
    if (b.features.off()) return;
    const SlowCatch &f = slow_catch(b);
    if (b.now() < say_until) { line = say; return; }
    if (line.empty() && f.arriving() && act == Act::Rest) { line = b.quiet() ? "TAP THE COMET" : "A COMET IS HERE"; return; }
    static bool only_us = false, was_throw = false;  // a clock checking on the comet isn't a message anyone sent
    const bool waiting = !b.pal.link.outbox().empty();
    if (waiting) { only_us = f.only_ours_waiting(b); was_throw = f.on_its_way(b); }
    if (!only_us || !b.clock_status().empty()) return;
    line = !was_throw ? "" : waiting ? "ON ITS WAY" : line;
}

void slow_catch_create(Brain &, lv_obj_t *page, Kirby &k) {
    kirby = &k;
    pixels = (uint8_t *)malloc(ART_W * ART_H * 12);
    for (lv_obj_t *&s : speck) {
        s = box(page, 0, 0, 2, 2);
        show(s, false);
    }
    art.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
    art.header.w = ART_W * 2;
    art.header.h = ART_H * 2;
    art.data_size = ART_W * ART_H * 12;
    art.data = pixels;
    if (pixels) paint(shown);
    comet = pixels ? picture(page, &art, 0, 0) : box(page, 0, 0, 1, 1);
}
