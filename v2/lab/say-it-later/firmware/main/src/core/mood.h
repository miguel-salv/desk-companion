// How Kirby feels, from the time of day, the weather, being touched and being
// ignored. This only decides. kirby.cpp acts it out.
#pragma once
#include <cstdint>
#include "display_mode.h"
#include "weather.h"

// The names are also the file names in v2/poses. Keep tools/gen_poses.py in step.
enum class Feeling : uint8_t { Calm, Sunny, Windy, Wet, Cold, Drowsy, Sleepy, Lonely, Happy, Excited, Puffed };
constexpr int FEELINGS = 11;
const char *feeling_name(Feeling f);  // "calm"

class Mood {
public:
    static constexpr int64_t LONELY_MS = 4 * 60 * 60 * 1000;  // of daytime without a touch
    static constexpr int64_t HAPPY_MS = 20000, EXCITED_MS = 8000, PUFFED_MS = 6000;
    static constexpr int POKES = 5;             // this many taps...
    static constexpr int64_t POKES_MS = 3000;   // ...this fast, and he puffs up

    // hour is -1 if the time isn't known. sky is null if there is no fresh weather.
    void tick(int64_t now, int hour, const Sky *sky);
    void touched(int64_t now);  // anywhere on the screen
    void petted(int64_t now);   // Kirby himself
    void cheer(int64_t now);    // something nice: a hi, a note, a game won

    Feeling now() const { return forced_ >= 0 ? (Feeling)forced_ : feeling_; }
    void force(int feeling) { forced_ = feeling; }  // for trying them out. -1 stops
    int forced() const { return forced_; }

private:
    Feeling choose(int64_t now, int hour, const Sky *sky) const;

    Feeling feeling_ = Feeling::Calm;
    int forced_ = -1, pokes_ = 0;
    int64_t last_ = -1, ignored_ = 0, poked_at_ = -1;
    int64_t happy_until_ = -1, excited_until_ = -1, puffed_until_ = -1;
};
