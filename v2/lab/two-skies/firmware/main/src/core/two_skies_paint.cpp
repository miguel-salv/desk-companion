#include "two_skies_paint.h"
#include <algorithm>
#include <cmath>
#include <cstring>

// ---- Colours ----

struct Look { float height; SkyColors dawn, dusk; };

// The first one is v2's own night sky, from tools/gen_art.py. Even noon is a
// deep blue behind the time, so gold and cream still stand out.
static const SkyColors NIGHT = {{{9, 7, 30}, {24, 15, 58}, {74, 30, 104}, {174, 68, 140}}, {{94, 43, 116}, {54, 27, 82}, {28, 16, 50}}};
static const SkyColors DAY = {{{22, 52, 132}, {40, 84, 164}, {92, 140, 206}, {168, 202, 230}}, {{88, 124, 166}, {56, 96, 122}, {32, 64, 74}}};
static const Look looks[] = {
    {-16, NIGHT, NIGHT},
    {-8, {{{14, 12, 48}, {44, 30, 92}, {118, 54, 126}, {226, 116, 132}}, {{92, 48, 118}, {56, 32, 86}, {30, 20, 54}}},
         {{{16, 9, 44}, {52, 21, 82}, {140, 40, 112}, {234, 92, 112}}, {{100, 42, 108}, {60, 28, 78}, {32, 17, 48}}}},
    {0, {{{28, 28, 86}, {76, 56, 136}, {196, 108, 142}, {255, 186, 142}}, {{106, 68, 130}, {68, 46, 98}, {36, 28, 64}}},
        {{{34, 22, 80}, {88, 42, 126}, {204, 82, 124}, {255, 150, 104}}, {{114, 58, 112}, {72, 38, 86}, {38, 24, 58}}}},
    {6, {{{26, 42, 112}, {60, 78, 156}, {146, 134, 188}, {246, 204, 178}}, {{98, 98, 150}, {62, 72, 112}, {34, 46, 70}}},
        {{{28, 40, 110}, {66, 72, 152}, {156, 126, 180}, {250, 192, 158}}, {{102, 92, 142}, {66, 68, 106}, {34, 44, 66}}}},
    {16, DAY, DAY},
};

static Rgb mix(const Rgb &a, const Rgb &b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
static SkyColors mix_all(const SkyColors &a, const SkyColors &b, float t) {
    SkyColors c;
    for (int i = 0; i < 4; i++) c.at[i] = mix(a.at[i], b.at[i], t);
    for (int i = 0; i < 3; i++) c.hill[i] = mix(a.hill[i], b.hill[i], t);
    return c;
}
static uint16_t rgb565(const Rgb &c) { return (uint16_t)(((int)c.r & 0xF8) << 8 | ((int)c.g & 0xFC) << 3 | (int)c.b >> 3); }
static Rgb from565(uint16_t v) { return {(float)(v >> 8 & 0xF8), (float)(v >> 3 & 0xFC), (float)(v << 3 & 0xF8)}; }

static float greyness(Sky w) {
    switch (w) {
        case Sky::Clear: return 0;
        case Sky::Wind:  return 0.2f;
        case Sky::Cloud: return 0.5f;
        case Sky::Snow:  return 0.55f;
        case Sky::Rain:  return 0.65f;
    }
    return 0;
}

SkyColors sky_colors(const SkySide &s) {
    constexpr int last = (int)(sizeof looks / sizeof *looks) - 1;
    // Smooth at noon and at midnight too, for places where the sun doesn't set.
    const float evening = 0.5f + 0.5f * std::clamp(s.east * 2, -1.0f, 1.0f);
    int i = 0;
    while (i < last - 1 && s.height > looks[i + 1].height) i++;
    const float t = std::clamp((s.height - looks[i].height) / (looks[i + 1].height - looks[i].height), 0.0f, 1.0f);
    SkyColors c = mix_all(mix_all(looks[i].dawn, looks[i].dusk, evening), mix_all(looks[i + 1].dawn, looks[i + 1].dusk, evening), t);
    if (const float grey = greyness(s.weather); grey > 0) {
        auto dull = [&](Rgb &x) {
            const float l = (x.r * 0.30f + x.g * 0.59f + x.b * 0.11f) * 0.9f;
            x = mix(x, {l, l, l * 1.15f}, grey);
        };
        for (Rgb &x : c.at) dull(x);
        for (Rgb &x : c.hill) dull(x);
    }
    return c;
}

static const float STOPS[4] = {0, 125, 210, 320};
Rgb sky_color_at(const SkyColors &c, float y) {
    int i = 0;
    while (i < 2 && y > STOPS[i + 1]) i++;
    return mix(c.at[i], c.at[i + 1], (y - STOPS[i]) / (STOPS[i + 1] - STOPS[i]));
}

// Mixes neighbouring screen colours in a fine pattern, exactly as gen_art.py does.
static uint16_t dither(const Rgb &c, int x, int y) {
    static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const float limit = (bayer[y & 3][x & 3] + 0.5f) / 16;
    auto one = [&](float v, int step) {
        const int low = (int)v / step * step;
        return std::min(255, (v - low) / step > limit ? low + step : low);
    };
    return (uint16_t)((one(c.r, 8) & 0xF8) << 8 | (one(c.g, 4) & 0xFC) << 3 | one(c.b, 8) >> 3);
}

// ---- What to paint ----

bool SkySide::operator==(const SkySide &o) const {
    auto near = [](float a, float b, float gap) { return std::fabs(a - b) < gap; };
    return near(height, o.height, 0.2f) && near(east, o.east, 0.02f) && weather == o.weather && sun == o.sun &&
           falling == o.falling && home == o.home && lamp == o.lamp;
}
bool SkyScene::operator==(const SkyScene &o) const {
    return known == o.known && split == o.split && together == o.together && left == o.left && right == o.right;
}

void SkyPainter::begin(const uint16_t *art) {
    art_ = art;
    specks_.clear();
    // Every dot of scenery is 2 x 2. Finds the colour of one, or -1 if it is sky.
    auto dot = [&](int x, int y) {
        const uint16_t *p = art + y * 2 * W + x * 2;
        return p[0] == p[1] && p[0] == p[W] && p[0] == p[W + 1] ? p[0] : -1;
    };
    const int hill[3] = {rgb565(NIGHT.hill[0]), rgb565(NIGHT.hill[1]), rgb565(NIGHT.hill[2])};
    for (int x = 0; x < W / 2; x++) {
        int y = H / 2;
        for (int i = 2; i >= 0; i--) {
            while (y > 0 && dot(x, y - 1) == hill[i]) y--;
            top_[i][x] = (uint8_t)y;
        }
    }
    const int bright[4] = {rgb565({255, 229, 102}), rgb565({255, 236, 214}), rgb565({126, 94, 154}), rgb565({190, 148, 202})};
    for (int y = 0; y < H / 2; y++)
        for (int x = 0; x < W / 2; x++) {
            if (y >= top_[0][x]) continue;
            const int c = dot(x, y);
            if (std::find(bright, bright + 4, c) == bright + 4) continue;
            const bool moon = std::abs(x - 218) <= 11 && std::abs(y - 32) <= 11;
            specks_.push_back({(uint8_t)x, (uint8_t)y, moon, (uint16_t)c});
        }
    falls_.clear();
    uint32_t seed = 5;
    auto dice = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (uint32_t)n); };
    for (int i = 0; i < 26; i++) falls_.push_back({(int16_t)(304 + i % 13 * 13 + dice(5) * 2), (int16_t)(140 + i / 13 * 52 + dice(20) * 2)});
}

void SkyPainter::set(const SkyScene &s) {
    scene_ = s;
    left_ = sky_colors(s.left);
    right_ = s.split ? sky_colors(s.right) : left_;
}

static constexpr int SEAM = 240, SOFT = 80;  // the middle, and how far each way they mix
float SkyPainter::share(int x) const {
    if (!scene_.split) return 0;
    const float t = std::clamp((x - (SEAM - SOFT)) / (2.0f * SOFT), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// It touches the hill at sunrise, and is as high as the moon when 60 degrees up.
static constexpr int SUN_R = 20, SUN_TOP = 64;
int SkyPainter::sun_y(float height, bool right) const {
    const int low = top_[0][sun_x(right) / 2] * 2 + SUN_R;
    const float up = std::clamp((height + 0.833f) / 61, 0.0f, 1.0f);
    return (int)(low - (low - SUN_TOP) * powf(up, 0.6f)) / 2 * 2;
}

static void blend(uint16_t &p, const Rgb &c, float a, int x, int y) { p = dither(mix(from565(p), c, a), x, y); }

void SkyPainter::draw_sun(int y, uint16_t *out, const SkySide &s, bool right) const {
    if (!s.sun || s.height < -0.833f) return;
    const int cx = sun_x(right), cy = sun_y(s.height, right), glow = SUN_R + 14;
    const float dy = (float)(y / 2 * 2 + 1 - cy);
    if (std::fabs(dy) > glow) return;
    const float veil = s.weather == Sky::Clear || s.weather == Sky::Wind ? 1 : s.weather == Sky::Cloud ? 0.55f : 0.25f;
    const float high = std::clamp(s.height / 14, 0.0f, 1.0f);
    const Rgb face = mix({255, 176, 120}, {255, 244, 196}, high), rim = mix({255, 132, 104}, {255, 229, 102}, high);
    for (int x = cx - glow; x < cx + glow; x++) {
        if (y / 2 >= top_[0][x / 2]) continue;  // behind the hills
        const float dx = (float)(x / 2 * 2 + 1 - cx), d = sqrtf(dx * dx + dy * dy);
        if (d > glow) continue;
        if (d > SUN_R) blend(out[x], rim, (d < SUN_R + 7 ? 0.24f : 0.10f) * veil, x, y);
        else blend(out[x], d > SUN_R - 3 ? rim : face, veil, x, y);
    }
}

void SkyPainter::draw_home(int y, uint16_t *out, const SkySide &s, const SkyColors &c, int x, bool theirs) const {
    constexpr int WIDE = 26, WALL = 14, ROOF = 12;
    const int floor = top_[1][x / 2] * 2 + 4, up = floor - 1 - (y / 2 * 2 + 1);  // rows above the ground
    if (up < 0 || up >= WALL + ROOF) return;
    const float day = std::clamp((s.height + 8) / 16, 0.0f, 1.0f);
    const uint16_t wall = rgb565(mix(c.hill[2], {226, 200, 206}, 0.24f + 0.46f * day));
    const uint16_t roof = rgb565(mix(c.hill[2], theirs ? Rgb{206, 84, 128} : Rgb{176, 118, 66}, 0.4f + 0.45f * day));
    const uint16_t pane = s.lamp ? rgb565({255, 229, 102}) : rgb565(mix(c.hill[2], c.hill[1], 0.5f));
    const int half = up < WALL ? WIDE / 2 - 2 : WIDE / 2 - (up - WALL) / 2 * 2;
    for (int at = x - half; at < x + half; at++) {
        const float in = std::fabs(at + 0.5f - x);
        const bool window = up >= 4 && up < 10 && in > 2 && in < 6;
        out[at] = window ? pane : up < WALL ? wall : roof;
    }
}

void SkyPainter::row(int y, uint16_t *out) const {
    const Rgb l = sky_color_at(left_, (float)y), r = sky_color_at(right_, (float)y);
    uint16_t pattern[2][4];
    for (int x = 0; x < 4; x++) { pattern[0][x] = dither(l, x, y); pattern[1][x] = dither(r, x, y); }
    uint16_t flat[2][3];
    for (int i = 0; i < 3; i++) { flat[0][i] = rgb565(left_.hill[i]); flat[1][i] = rgb565(right_.hill[i]); }
    const int from = scene_.split ? SEAM - SOFT : W, to = scene_.split ? SEAM + SOFT : W;
    for (int x = 0; x < W; x++) {
        const int h = x / 2, layer = y / 2 >= top_[2][h] ? 2 : y / 2 >= top_[1][h] ? 1 : y / 2 >= top_[0][h] ? 0 : -1;
        if (x < from || x >= to) {
            const int side = x >= to;
            out[x] = layer < 0 ? pattern[side][x & 3] : flat[side][layer];
        } else {
            const float t = share(x);
            out[x] = dither(layer < 0 ? mix(l, r, t) : mix(left_.hill[layer], right_.hill[layer], t), x, y);
        }
    }

    // Stars and the moon fade in as each side gets dark.
    auto star = [](const SkySide &s) { return std::clamp((-5 - s.height) / 10, 0.0f, 1.0f) * (1 - greyness(s.weather)); };
    auto moon = [](const SkySide &s) { return std::clamp((-3 - s.height) / 8, 0.0f, 1.0f) * (1 - greyness(s.weather) * 0.8f); };
    const SkySide &them = scene_.split ? scene_.right : scene_.left;
    const float stars[2] = {star(scene_.left), star(them)}, moons[2] = {moon(scene_.left), moon(them)};
    auto speck = [&](int x, uint16_t color, float a) {
        for (int i = x; i < x + 2; i++) {
            if (a >= 1) out[i] = color;
            else if (a > 0) blend(out[i], from565(color), a, i, y);
        }
    };
    for (auto s = std::lower_bound(specks_.begin(), specks_.end(), y / 2, [](const Speck &a, int v) { return a.y < v; });
         s != specks_.end() && s->y == y / 2; ++s) {
        const int x = s->x * 2;
        if (s->moon) {
            speck(x, s->color, moons[1]);
            if (scene_.split) speck(x - sun_x(true) + sun_x(false), s->color, moons[0]);
        } else {
            const float t = share(x);
            speck(x, s->color, stars[0] + (stars[1] - stars[0]) * t);
        }
    }

    draw_sun(y, out, scene_.left, false);
    if (scene_.split) draw_sun(y, out, scene_.right, true);
    if (scene_.split && scene_.right.falling) {
        const bool snow = scene_.right.weather == Sky::Snow;
        for (const Fall &f : falls_) {
            if (y < f.y || y >= f.y + (snow ? 4 : 10)) continue;
            for (int x = f.x; x < f.x + (snow ? 4 : 2); x++) blend(out[x], snow ? Rgb{255, 236, 214} : Rgb{140, 170, 232}, 0.8f, x, y);
        }
    }
    if (scene_.left.home) draw_home(y, out, scene_.left, left_, 104, false);
    if (scene_.right.home) draw_home(y, out, scene_.together ? scene_.left : scene_.right, right_, scene_.together ? 76 : 374, true);
}
