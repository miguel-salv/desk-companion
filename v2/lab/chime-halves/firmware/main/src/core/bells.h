// The sound of the chime: soft bells that ring on over one another. Works out
// the samples only. sound.cpp mixes them in, and holds its lock around these.
#pragma once
#include <cstdint>

class Bells {
public:
    static constexpr int NOTES = 4, RATE = 22050;
    static constexpr int AT_MS[NOTES] = {0, 360, 800, 1160};  // a breath between the two halves
    static constexpr int RING_MS = 1500;                      // how long each note lasts

    // One to four notes. Whatever was ringing is let go. loudness is 0 to 2.
    void play(const uint16_t *hz, int count, int loudness);
    void stop() { waiting_ = 0; let_go(); }
    bool ringing() const;

    // Adds to n samples. others: something else is sounding, so give way. A
    // chime that can't start within a moment is dropped, not played late.
    // Returns false if it added nothing.
    bool mix(int16_t *out, int n, bool others);

private:
    static constexpr int PARTIALS = 3, VOICES = 10;
    static constexpr int PATIENCE = RATE * 3 / 10;
    // Each partial is a point going round a circle that slowly shrinks: a sine
    // that fades by itself, for a few multiplications a sample.
    struct Voice {
        float x[PARTIALS], y[PARTIALS], c[PARTIALS], s[PARTIALS];
        int delay = 0, left = 0;
        float hold = 1, drop = 0;  // hold falls by drop each sample once it is let go
    };
    void strike(float hz, float level, int delay);
    void let_go();

    Voice voices_[VOICES];
    uint16_t hz_[NOTES] = {};
    int waiting_ = 0, waited_ = 0, loudness_ = 0;
};
