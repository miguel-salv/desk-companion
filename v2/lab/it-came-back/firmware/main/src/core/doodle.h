// A drawing, kept as lines rather than pixels so it is small enough to send.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Doodle {
public:
    static constexpr int W = 480, H = 268, COLOURS = 5;
    static constexpr size_t MAX_POINTS = 1100;
    struct Point { int16_t x, y; };
    struct Stroke { uint8_t colour; std::vector<Point> points; };

    void start(int colour, int x, int y);
    bool extend(int x, int y);  // false if too close to the last point, or full
    void undo() { if (!strokes.empty()) strokes.pop_back(); }
    void clear() { strokes.clear(); }
    bool empty() const { return strokes.empty(); }
    size_t size() const;        // points used
    bool full() const { return size() >= MAX_POINTS; }

    std::string encode() const;
    bool decode(const std::string &data);  // false, changing nothing, if damaged

    std::vector<Stroke> strokes;
};
