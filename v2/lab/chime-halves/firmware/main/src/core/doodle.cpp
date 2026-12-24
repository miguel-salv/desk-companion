#include "doodle.h"
#include <algorithm>

size_t Doodle::size() const {
    size_t n = 0;
    for (const Stroke &s : strokes) n += s.points.size();
    return n;
}

static Doodle::Point inside(int x, int y) {
    return {(int16_t)std::clamp(x, 0, Doodle::W - 1), (int16_t)std::clamp(y, 0, Doodle::H - 1)};
}

void Doodle::start(int colour, int x, int y) {
    if (!full()) strokes.push_back({(uint8_t)std::clamp(colour, 0, COLOURS - 1), {inside(x, y)}});
}

bool Doodle::extend(int x, int y) {
    if (strokes.empty() || full()) return false;
    const Point last = strokes.back().points.back(), p = inside(x, y);
    if (abs(p.x - last.x) + abs(p.y - last.y) < 5) return false;
    strokes.back().points.push_back(p);
    return true;
}

// For each line: colour, number of points (2 bytes), then 3 bytes a point.
std::string Doodle::encode() const {
    std::string s;
    for (const Stroke &k : strokes) {
        s += (char)k.colour;
        s += (char)(k.points.size() & 255);
        s += (char)(k.points.size() >> 8);
        for (Point p : k.points) {
            s += (char)(p.x & 255);
            s += (char)(p.y & 255);
            s += (char)(p.x >> 8 | p.y >> 8 << 4);
        }
    }
    return s;
}

bool Doodle::decode(const std::string &data) {
    std::vector<Stroke> out;
    const uint8_t *d = (const uint8_t *)data.data();
    size_t at = 0, total = 0;
    while (at < data.size()) {
        if (at + 3 > data.size()) return false;
        Stroke k{d[at], {}};
        const size_t n = d[at + 1] | d[at + 2] << 8;
        at += 3;
        total += n;
        if (k.colour >= COLOURS || !n || total > MAX_POINTS || at + n * 3 > data.size()) return false;
        for (size_t i = 0; i < n; i++, at += 3) {
            const int x = d[at] | (d[at + 2] & 15) << 8, y = d[at + 1] | (d[at + 2] >> 4) << 8;
            if (x >= W || y >= H) return false;
            k.points.push_back({(int16_t)x, (int16_t)y});
        }
        out.push_back(std::move(k));
    }
    if (out.empty()) return false;
    strokes = std::move(out);
    return true;
}
