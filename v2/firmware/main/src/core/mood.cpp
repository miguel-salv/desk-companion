#include "mood.h"
#include <algorithm>

const char *feeling_name(Feeling f) {
    static const char *const names[FEELINGS] = {"calm", "sunny", "windy", "wet", "cold", "drowsy",
                                                "sleepy", "lonely", "happy", "excited", "puffed"};
    return names[(int)f];
}

void Mood::touched(int64_t now) {
    if (ignored_ >= LONELY_MS) excited_until_ = now + EXCITED_MS;
    ignored_ = 0;
}

void Mood::cheer(int64_t now) {
    ignored_ = 0;
    happy_until_ = now + HAPPY_MS;
}

void Mood::petted(int64_t now) {
    if (poked_at_ < 0 || now - poked_at_ > POKES_MS) {
        poked_at_ = now;
        pokes_ = 0;
    }
    if (now < puffed_until_) return;  // leave him be and he gets over it
    if (++pokes_ >= POKES) {
        puffed_until_ = now + PUFFED_MS;
        happy_until_ = excited_until_ = poked_at_ = -1;
    } else {
        cheer(now);
    }
}

Feeling Mood::choose(int64_t now, int hour, const Sky *sky) const {
    if (now < puffed_until_) return Feeling::Puffed;
    if (DisplayPolicy::night(hour)) return Feeling::Sleepy;
    if (now < excited_until_) return Feeling::Excited;
    if (now < happy_until_) return Feeling::Happy;
    if (ignored_ >= LONELY_MS) return Feeling::Lonely;
    if (hour == DisplayPolicy::NIGHT_END || hour == DisplayPolicy::NIGHT_START - 1) return Feeling::Drowsy;
    if (!sky) return Feeling::Calm;
    switch (*sky) {
        case Sky::Clear: return Feeling::Sunny;
        case Sky::Rain:  return Feeling::Wet;
        case Sky::Wind:  return Feeling::Windy;
        case Sky::Snow:  return Feeling::Cold;
        case Sky::Cloud: break;
    }
    return Feeling::Calm;
}

void Mood::tick(int64_t now, int hour, const Sky *sky) {
    // Nights don't count: nobody is ignoring him, they're asleep.
    if (last_ >= 0 && !DisplayPolicy::night(hour)) ignored_ = std::min(ignored_ + now - last_, LONELY_MS);
    last_ = now;
    feeling_ = choose(now, hour, sky);
}
