#include "two_skies_sky.h"
#include <cstdlib>
#include "../core/two_skies.h"
#include "more.h"

static TwoSkies *skies(Brain &b) { return (TwoSkies *)b.features.find("skies"); }

// ---- Behind the clock page ----

// The new sky is painted into its own picture, a band at a time from the top
// down, and only rows that came out different are sent to the screen. So a
// minute's change costs next to nothing, and a big change is a quick sweep.
// Thin bands make the sweep smooth. The slow changes can't be seen, so they
// use thick ones: rows are sent from the first changed to the last, Kirby's
// included, and fewer bands means less sent twice.
static constexpr int THIN = 16, THIN_MS = 24, THICK = 80, THICK_MS = 120;
static bool sweeping = false;
static lv_obj_t *picture_now;
static uint16_t *pixels;
static lv_img_dsc_t canvas;
static SkyPainter painter;
static SkyScene shown;
static int next_row = SCREEN_H;
static std::string their_time, line;

void two_skies_on_clock(lv_obj_t *page) {
    picture_now = lv_img_create(page);
    lv_obj_set_pos(picture_now, 0, 0);
    show(picture_now, false);
}

static bool begin() {
    if (pixels) return true;
    static uint32_t tried = 0;
    if (tried && lv_tick_elaps(tried) < 60000) return false;
    tried = lv_tick_get() | 1;
    const size_t size = SCREEN_W * SCREEN_H * 2;
    pixels = (uint16_t *)malloc(size);  // 300 KB, in PSRAM on the board
    if (!pixels) return false;          // then the painted sky stays
    const uint16_t *art = (const uint16_t *)sky_sprite(0)->data + SCREEN_W * SCREEN_H;  // the lower page
    memcpy(pixels, art, size);
    painter.begin(art);
    canvas.header.cf = LV_IMG_CF_TRUE_COLOR;
    canvas.header.w = SCREEN_W;
    canvas.header.h = SCREEN_H;
    canvas.data_size = (uint32_t)size;
    canvas.data = (const uint8_t *)pixels;
    lv_img_set_src(picture_now, &canvas);
    return true;
}

static void paint_band() {
    int first = -1, last = -1;
    for (int i = 0; i < (sweeping ? THIN : THICK) && next_row < SCREEN_H; i++, next_row++) {
        uint16_t row[SCREEN_W], *old = pixels + next_row * SCREEN_W;
        painter.row(next_row, row);
        if (!memcmp(row, old, sizeof row)) continue;
        memcpy(old, row, sizeof row);
        if (first < 0) first = next_row;
        last = next_row;
    }
    if (first < 0) return;
    lv_area_t a;
    lv_obj_get_coords(picture_now, &a);
    a.y2 = (lv_coord_t)(a.y1 + last);
    a.y1 = (lv_coord_t)(a.y1 + first);
    lv_obj_invalidate_area(picture_now, &a);
}

void two_skies_update(Brain &b) {
    static uint32_t looked = 0, painted = 0;
    static bool rested = false;
    const bool resting = b.display() == DisplayMode::Resting && b.ringing() == Ringing::No;
    if (!looked || resting != rested || lv_tick_elaps(looked) >= 1000) {
        looked = lv_tick_get() | 1;
        rested = resting;
        TwoSkies *f = skies(b);
        const SkyScene want = f ? f->scene(b, resting) : SkyScene();
        their_time = want.split ? f->their_time(b) : "";
        line = resting && want.known ? f->line(b) : "";
        if (!want.known || !begin()) {
            show(picture_now, false);
            shown = SkyScene();
        } else if (next_row >= SCREEN_H || want.split != shown.split) {  // else finish this one first
            if (!(want == shown)) {
                sweeping = !shown.known || want.split != shown.split;
                painter.set(shown = want);
                next_row = 0;
            }
            show(picture_now, true);
        }
    }
    if (next_row < SCREEN_H && lv_tick_elaps(painted) >= (sweeping ? THIN_MS : THICK_MS)) {
        painted = lv_tick_get();
        paint_band();
    }
}

bool two_skies_split() { return shown.split; }
const std::string &two_skies_their_time() { return their_time; }
const std::string &two_skies_line() { return line; }

// ---- The page in More: when it is light here and there ----

// Each band is one day, from midnight to midnight here, in the colours of the
// sky at that moment. The same place in both bands is the same instant.
static constexpr int BAND_X = 12, BAND_W = 456, BAND_H = 40, STEP = 4, BAND_Y[2] = {68, 144};
static lv_obj_t *names[2], *bands[2], *now_line[2], *facts, *sharing, *note;
static uint16_t *colors[2];
static lv_img_dsc_t strip[2];
static uint32_t drawn;

static void create(Brain &b, lv_obj_t *page) {
    corner_title(page, "TWO SKIES");
    for (int i = 0; i < 2; i++) {
        names[i] = label(page, "", i ? COLOR_PINK : COLOR_CREAM);
        lv_obj_set_style_text_line_space(names[i], 8, 0);
        lv_obj_set_pos(names[i], BAND_X, BAND_Y[i] - 22);
        colors[i] = (uint16_t *)calloc(BAND_W * BAND_H, 2);
        strip[i].header.cf = LV_IMG_CF_TRUE_COLOR;
        strip[i].header.w = BAND_W;
        strip[i].header.h = BAND_H;
        strip[i].data_size = BAND_W * BAND_H * 2;
        strip[i].data = (const uint8_t *)colors[i];
        bands[i] = colors[i] ? picture(page, &strip[i], BAND_X, BAND_Y[i]) : box(page, 0, 0, 1, 1);
        show(bands[i], false);
        now_line[i] = box(page, 0, BAND_Y[i] - 2, 2, BAND_H + 4);
        lv_obj_set_style_bg_color(now_line[i], COLOR_GOLD, 0);
        lv_obj_set_style_bg_opa(now_line[i], LV_OPA_COVER, 0);
    }
    facts = label(page, "", COLOR_CREAM);
    lv_obj_set_style_text_line_space(facts, 6, 0);
    lv_obj_set_pos(facts, BAND_X, 194);
    sharing = button(page, "", 72, 242, 336, 46, Fill::Pink, [&b] {
        if (TwoSkies *f = skies(b)) f->share(b.platform(), b, !f->sharing());
        drawn = 0;
    });
    note = label(page, "", COLOR_CREAM);
    lv_obj_align(note, LV_ALIGN_TOP_MID, 0, 296);
    drawn = 0;
}

static std::string hours(int seconds) {
    const int m = (seconds + 30) / 60;
    return std::to_string(m / 60) + " HR " + std::to_string(m % 60) + " MIN";
}

static std::string up_text(Brain &b, const TwoSkies &f, bool there) {
    const SunDay d = f.day(b, there);
    if (d.kind == SunDay::Kind::AlwaysUp) return "SUN UP ALL DAY";
    if (d.kind == SunDay::Kind::AlwaysDown) return "NO SUN TODAY";
    // Their place is only known roughly, so their times are to the nearest 5 minutes.
    return f.time_text(b, there, d.rise, there ? 5 : 1) + " TO " + f.time_text(b, there, d.set, there ? 5 : 1);
}

static void draw_strip(Brain &b, const TwoSkies &f, int which, int64_t midnight) {
    if (!colors[which]) return;
    for (int x = 0; x < BAND_W; x += STEP) {
        SkySide s = f.side(b, which == 1, midnight + (int64_t)(x + STEP / 2) * 86400 / BAND_W);
        const SkyColors c = sky_colors(s);
        for (int y = 0; y < BAND_H; y++) {
            const Rgb v = sky_color_at(c, 90.0f + 150.0f * (float)(y / 8) / 4);
            const lv_color_t p = lv_color_make((uint8_t)v.r, (uint8_t)v.g, (uint8_t)v.b);
            for (int i = 0; i < STEP; i++) colors[which][y * BAND_W + x + i] = p.full;
        }
    }
    lv_obj_invalidate(bands[which]);
}

static void update(Brain &b) {
    if (drawn && lv_tick_elaps(drawn) < 30000) return;
    drawn = lv_tick_get() | 1;
    TwoSkies *f = skies(b);
    if (!f) return;
    const bool here = f->here_known(b), there = f->there_known(b), same = there && f->same_sky();
    for (lv_obj_t *o : {bands[0], now_line[0]}) show(o, here);
    for (lv_obj_t *o : {bands[1], now_line[1]}) show(o, there && !same);
    if (here) {
        const int64_t utc = b.utc(), offset = f->offset_min(b, false, utc) * 60;
        const int64_t today = ((utc + offset) % 86400 + 86400) % 86400;
        for (lv_obj_t *o : now_line) lv_obj_set_x(o, BAND_X + (int)(today * BAND_W / 86400) - 1);
        draw_strip(b, *f, 0, utc - today);
        if (there && !same) draw_strip(b, *f, 1, utc - today);
        set_text(names[0], (same ? "BOTH  " : "YOU  ") + up_text(b, *f, false));
        const SunDay now = f->day(b, false), before = f->day(b, false, 1);
        const int more = (now.daylight_s + 30) / 60 - (before.daylight_s + 30) / 60;
        set_text(facts, hours(now.daylight_s) + " OF DAYLIGHT,\n" +
                            (more ? std::to_string(abs(more)) + " MIN " + (more > 0 ? "MORE" : "LESS") + " THAN YESTERDAY" : "THE SAME AS YESTERDAY"));
    } else {
        const std::string why = !b.utc() ? "SETTING TIME" : b.weather_status();
        set_text(names[0], "THE WEATHER SAYS WHERE\nTHIS CLOCK IS. NOT YET:\n" + (why.empty() ? "NO PLACE GIVEN" : why));
        set_text(facts, "");
    }
    const bool paired = b.pal.link.pairing().ready();
    set_text(names[1], !here ? "" : there ? (same ? "THE SAME SKY OVER YOU BOTH" : "THEM  " + up_text(b, *f, true))
                     : !paired ? "PAIR THE TWO CLOCKS\nTO SEE THEIR SKY TOO"
                     : f->theirs() == TwoSkies::Theirs::Private ? "THEIR SKY ISN'T SHARED" : "WAITING FOR THEIR SKY");
    button_set(sharing, f->sharing() ? "Sharing: On" : "Sharing: Off", f->sharing() ? Fill::Pink : Fill::Bronze);
    set_text(note, f->sharing() ? "ONLY YOUR ROUGH AREA IS SENT" : "THEY CAN'T SEE YOUR SKY");
}

static void close(Brain &) {
    for (int i = 0; i < 2; i++) {
        lv_obj_del(bands[i]);  // before its picture goes
        free(colors[i]);
        colors[i] = nullptr;
    }
}

const FeatureScreen two_skies_screen = {"skies", "Two Skies", create, update, close};
