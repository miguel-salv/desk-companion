#include "voice.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

static constexpr char FORMAT = 1;
static constexpr size_t MAX_SAMPLES = (size_t)VOICE_RATE * VOICE_MAX_MS / 1000;

// ---- IMA ADPCM: each sample is stored as a 4-bit step from the last ----

static const int16_t STEPS[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
    6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t NEXT[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

struct Stepper {
    int value = 0, index = 0;
    int16_t take(int code) {
        const int step = STEPS[index];
        int by = step >> 3;
        if (code & 4) by += step;
        if (code & 2) by += step >> 1;
        if (code & 1) by += step >> 2;
        value = std::clamp(value + (code & 8 ? -by : by), -32768, 32767);
        index = std::clamp(index + NEXT[code & 7], 0, 88);
        return (int16_t)value;
    }
    int code_for(int sample) const {
        int gap = sample - value, step = STEPS[index], code = 0;
        if (gap < 0) { code = 8; gap = -gap; }
        for (int bit = 4; bit; bit >>= 1, step >>= 1)
            if (gap >= step) { code |= bit; gap -= step; }
        return code;
    }
};

std::string voice_pack(const Voice &v) {
    const size_t n = std::min(v.size(), MAX_SAMPLES);
    std::string out(1 + (n + 1) / 2, '\0');
    out[0] = FORMAT;
    Stepper s;
    for (size_t i = 0; i < n; i++) {
        const int code = s.code_for(v[i]);
        s.take(code);
        out[1 + i / 2] = (char)((uint8_t)out[1 + i / 2] | code << (i % 2 * 4));
    }
    return out;
}

bool voice_unpack(const std::string &data, Voice &out) {
    if (data.size() < 2 || data[0] != FORMAT || data.size() > 1 + (MAX_SAMPLES + 1) / 2) return false;
    out.resize((data.size() - 1) * 2);
    Stepper s;
    for (size_t i = 0; i < out.size(); i++) out[i] = s.take((uint8_t)data[1 + i / 2] >> (i % 2 * 4) & 15);
    return true;
}

int voice_peak(const Voice &v, size_t from, size_t to) {
    int most = 0;
    for (size_t i = from; i < std::min(to, v.size()); i++) most = std::max(most, std::min(abs((int)v[i]), 32767));
    return most;
}

// ---- Recording ----

Recorder &recorder() {
    static Recorder r;
    return r;
}

void Recorder::start() {
    std::lock_guard<std::mutex> hold(lock_);
    sound_.clear();
    sound_.reserve(MAX_SAMPLES);  // so it never has to stop and make room
    on_ = true;
    odd_ = false;
    before_ = steady_ = 0;
    std::fill(std::begin(recent_), std::end(recent_), 0.0f);
    level_ = 0;
}

void Recorder::feed(const int16_t *samples, int n) {
    std::lock_guard<std::mutex> hold(lock_);
    if (!on_) return;
    for (int i = 0; i < n && sound_.size() < MAX_SAMPLES; i++) {
        // Take out hum and any steady offset, below about 70 Hz.
        steady_ = samples[i] - before_ + 0.98f * steady_;
        before_ = samples[i];
        // Halve the rate, smoothing first so hiss doesn't fold down into the voice.
        for (int k = 0; k < 6; k++) recent_[k] = recent_[k + 1];
        recent_[6] = steady_;
        odd_ = !odd_;
        if (odd_) continue;
        const float y = (16 * recent_[3] + 9 * (recent_[2] + recent_[4]) - (recent_[0] + recent_[6])) / 32;
        const int16_t s = (int16_t)std::clamp((int)lroundf(y), -32768, 32767);
        sound_.push_back(s);
        level_ = std::max(level_, std::min(abs((int)s), 32767));
    }
}

Voice Recorder::stop() {
    std::lock_guard<std::mutex> hold(lock_);
    on_ = false;
    Voice v;
    v.swap(sound_);
    const int peak = voice_peak(v, 0, v.size());
    if (peak < 60) return {};  // silence: no microphone, or not allowed to use it
    const float louder = std::min(8.0f, 26000.0f / peak);
    for (int16_t &s : v) s = (int16_t)lroundf(s * louder);
    return v;
}

int Recorder::ms() {
    std::lock_guard<std::mutex> hold(lock_);
    return voice_ms(sound_);
}

int Recorder::level() {
    std::lock_guard<std::mutex> hold(lock_);
    const int l = level_;
    level_ = 0;
    return l;
}
