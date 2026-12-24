#include "star_lines.h"
#include <vector>

struct Row { int spot[3]; };
static const std::vector<Row> &rows() {  // every three in a row on the board
    static const std::vector<Row> all = [] {
        std::vector<Row> r;
        const int step[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
        for (int y = 0; y < StarLines::ROWS; y++)
            for (int x = 0; x < StarLines::COLS; x++)
                for (auto &s : step) {
                    const int ex = x + 2 * s[0], ey = y + 2 * s[1];
                    if (ex < 0 || ex >= StarLines::COLS || ey >= StarLines::ROWS) continue;
                    const int at = y * StarLines::COLS + x, by = s[1] * StarLines::COLS + s[0];
                    r.push_back({{at, at + by, at + 2 * by}});
                }
        return r;
    }();
    return all;
}

bool StarLines::load(int golden, const std::string &moves) {
    StarLines next;
    if (golden < 0 || golden >= SPOTS) return false;
    next.start(golden);
    for (char c : moves) if (!next.play(c - 'A')) return false;
    *this = next;
    return true;
}

int StarLines::owner(int spot) const {
    const size_t at = moves_.find((char)('A' + spot));
    return at == std::string::npos ? -1 : (int)at % 2;
}

bool StarLines::play(int spot) {
    if (spot < 0 || spot >= SPOTS || over() || owner(spot) >= 0) return false;
    moves_ += (char)('A' + spot);
    return true;
}

int StarLines::lines(Line *out, int max) const {
    int who[SPOTS], n = 0;
    for (int i = 0; i < SPOTS; i++) who[i] = -1;
    for (size_t i = 0; i < moves_.size(); i++) who[moves_[i] - 'A'] = (int)i % 2;
    for (const Row &r : rows()) {
        const int p = who[r.spot[0]];
        if (p < 0 || who[r.spot[1]] != p || who[r.spot[2]] != p || n >= max) continue;
        const bool gold = r.spot[0] == golden_ || r.spot[1] == golden_ || r.spot[2] == golden_;
        out[n++] = {r.spot[0], r.spot[2], p, gold ? 2 : 1};
    }
    return n;
}

int StarLines::score(int player) const {
    Line all[64];
    int total = 0;
    for (int i = 0, n = lines(all, 64); i < n; i++) if (all[i].player == player) total += all[i].points;
    return total;
}

int StarLines::gain(int spot, int player) const {
    int total = 0;
    for (const Row &r : rows()) {
        bool here = false, mine = true, gold = false;
        for (int s : r.spot) {
            here |= s == spot;
            gold |= s == golden_;
            mine &= s == spot || owner(s) == player;
        }
        if (here && mine) total += gold ? 2 : 1;
    }
    return total;
}

int StarLines::kirby(uint32_t random) const {
    auto dice = [&random](uint32_t n) { random = random * 1664525u + 1013904223u; return (int)((random >> 10) % n); };
    const int me = turn();
    int best = -1, best_score = 0;
    for (int spot = 0; spot < SPOTS; spot++) {
        if (owner(spot) >= 0) continue;
        // What it wins, and what it stops the other player winning.
        int score = 20 * gain(spot, me) + 15 * gain(spot, 1 - me);
        // Otherwise go near his own stars, and like the golden spot.
        const int x = spot % COLS, y = spot / COLS;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                const int nx = x + dx, ny = y + dy;
                if (nx >= 0 && nx < COLS && ny >= 0 && ny < ROWS && owner(ny * COLS + nx) == me) score += 2;
            }
        if (spot == golden_) score += 6;
        score += dice(CARELESS);
        if (best < 0 || score > best_score) { best = spot; best_score = score; }
    }
    return best;
}
