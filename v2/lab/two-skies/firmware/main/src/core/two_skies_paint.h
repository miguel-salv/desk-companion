// Repaints the clock page's sky by the sun's height. It never changes the
// picture it starts from: it finds the hills, stars and moon in it once, then
// writes new rows somewhere else. On a clear night the result is the same picture.
#pragma once
#include <cstdint>
#include <vector>
#include "weather.h"

struct SkySide {
    float height = -90, east = 0;  // see SunAt
    Sky weather = Sky::Clear;
    bool sun = true;    // may be drawn if it is up
    bool falling = false;  // paint a little rain or snow, if that is the weather
    bool home = false, lamp = false;  // a small house, and light in its window
    bool operator==(const SkySide &o) const;  // too alike to be worth repainting
};

struct SkyScene {
    bool known = false;  // false: leave the painted sky alone
    bool split = false;  // left is this clock's sky and right is theirs. Otherwise left fills it all
    bool together = false;  // the two houses stand side by side
    SkySide left, right;
    bool operator==(const SkyScene &o) const;
};

struct Rgb { float r, g, b; };
struct SkyColors { Rgb at[4], hill[3]; };  // sky from the top down, and hills from far to near
SkyColors sky_colors(const SkySide &);
Rgb sky_color_at(const SkyColors &, float y);

class SkyPainter {
public:
    static constexpr int W = 480, H = 320;
    void begin(const uint16_t *art);  // W x H, and must stay where it is
    bool ready() const { return art_ != nullptr; }
    void set(const SkyScene &);
    void row(int y, uint16_t *out) const;
    static int sun_x(bool right) { return right ? 436 : 48; }  // clear of the time
    int sun_y(float height, bool right) const;

private:
    struct Speck { uint8_t x, y; bool moon; uint16_t color; };  // in the art's own 2 x 2 dots
    struct Fall { int16_t x, y; };
    void draw_sun(int y, uint16_t *out, const SkySide &, bool right) const;
    void draw_home(int y, uint16_t *out, const SkySide &, const SkyColors &, int x, bool theirs) const;
    float share(int x) const;  // how much of this column is the right-hand sky

    const uint16_t *art_ = nullptr;
    uint8_t top_[3][W / 2] = {};  // where each hill starts, far to near
    std::vector<Speck> specks_;   // stars and moon, from the top down
    std::vector<Fall> falls_;
    SkyScene scene_;
    SkyColors left_, right_;
};
