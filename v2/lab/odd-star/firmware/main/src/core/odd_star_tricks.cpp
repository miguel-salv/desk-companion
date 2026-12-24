// How odd stars misbehave. Each trick is a few seconds long, moves ten times a
// second at most, and starts and ends with the star at rest in its place.
#include "odd_star.h"
#include <algorithm>
#include <cmath>

struct Trick { const char *name; int frames; };
static const Trick tricks[ODD_TRICKS] = {
    {"THREES", 14}, {"SIDLE", 20}, {"DRIP", 32}, {"HICCUP", 28}, {"ORBIT", 32}, {"TWINS", 28}, {"TURNS", 24}, {"BLUSH", 24},
    {"BREATH", 30}, {"HEART", 26}, {"SWING", 36}, {"RISE", 26}, {"SQUARE", 28}, {"TICK", 40}, {"SHY", 30}, {"ECHO", 30},
};

static int sane(int trick) { return trick < 0 ? 0 : trick % ODD_TRICKS; }  // a newer clock may know more
int odd_trick_ms(int trick) { return tricks[sane(trick)].frames * 100; }
const char *odd_trick_name(int trick) { return tricks[sane(trick)].name; }

static int8_t even(float v) { return (int8_t)(2 * lroundf(v / 2)); }  // the sky is drawn in 2-pixel dots

OddLook odd_trick(int trick, int ms, int size) {
    trick = sane(trick);
    OddLook l;
    l.size = (uint8_t)size;
    const int n = tricks[trick].frames, f = ms / 100;
    if (ms < 0 || f >= n) return l;
    const uint8_t up = (uint8_t)std::min(size + 1, 4), down = (uint8_t)std::max(size - 1, 1);
    const float turn = 6.2832f;
    switch (trick) {
        case 0: if (f % 4 >= 2 && f < 12) l.size = 0; break;
        case 1:  // gone, back a step to the side, gone, back
            if (f < 2 || (f >= 16 && f < 18)) l.size = 0;
            else if (f < 16) l.x = 12;
            break;
        case 2: l.y = (int8_t)(f < 28 ? f / 4 * 2 : f == 28 ? -6 : f == 29 ? 2 : f == 30 ? -2 : 0); break;
        case 3: { static const int8_t hop[] = {-6, -8, -4, 0}; for (int at : {0, 7, 20}) if (f >= at && f < at + 4) l.y = hop[f - at]; break; }
        case 4: l.other = 1; l.other_x = even(12 * cosf(f * turn / 16)); l.other_y = even(12 * sinf(f * turn / 16)); break;
        case 5: { const int k = std::min({f, n - 1 - f, 10}) & ~1; l.x = (int8_t)-k; if (k) { l.other = l.size; l.other_x = (int8_t)k; } break; }
        case 6: l.turned = f / 3 % 2 == 0; break;
        case 7: l.colour = (uint8_t)((f / 4 + 1) % 4); if (f >= 20) l.colour = 0; break;
        case 8: { const int k = f < 15 ? f : n - f; l.size = k < 4 ? down : k < 8 ? (uint8_t)size : k < 12 ? up : (uint8_t)std::min(size + 2, 4); break; }
        case 9: { const int k = f % 13; if (k == 1 || k == 2 || k == 4) l.size = up; break; }
        case 10: { const float a = sinf(f * turn / 12); l.x = even(12 * a); l.y = even(-4 * a * a); break; }
        case 11:  // a falling star, going the wrong way
            if (f < 8) { l.y = (int8_t)(-2 * f); if (f > 1) { l.other = 1; l.other_y = (int8_t)(-2 * f + 12); } }
            else if (f < 20) l.size = 0;
            else l.size = f < 23 ? 1 : (uint8_t)size;
            break;
        case 12: {
            const int side = f / 7, k = std::min(f % 7 * 2, 10);
            l.x = (int8_t)(side == 0 ? k : side == 1 ? 10 : side == 2 ? 10 - k : 0);
            l.y = (int8_t)(side == 0 ? 0 : side == 1 ? k : side == 2 ? 10 : 10 - k);
            break;
        }
        case 13: l.other = 1; l.other_x = even(12 * sinf(f / 5 * turn / 8)); l.other_y = even(-12 * cosf(f / 5 * turn / 8)); break;
        case 14:  // peeps out. The screen also puts it out while a finger is down
            l.size = f < 14 ? 0 : f < 22 ? 1 : (uint8_t)size;
            if (f >= 14 && f < 26) l.x = (int8_t)(f < 18 ? 6 : f < 22 ? -6 : 0);
            break;
        case 15:  // sends off a dot to the right, and it comes back from the left
            l.other = 1;
            l.other_x = (int8_t)(f < 7 ? 4 + f * 2 : f < 20 ? 0 : -16 + (f - 20) * 2);
            if (f >= 7 && f < 20) l.other = 0;
            if (l.other_x >= -4 && l.other_x <= 2) l.other = 0;
            break;
    }
    return l;
}
