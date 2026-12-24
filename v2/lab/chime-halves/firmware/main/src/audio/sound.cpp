#include "sound.h"
#include <cmath>
#include <mutex>
#include "../core/bells.h"

static_assert(SOUND_RATE == 2 * VOICE_RATE, "voices are played by doubling their rate");
static std::mutex lock;  // the board fills from its own task
using Hold = std::lock_guard<std::mutex>;

struct Notes { const Note *list; int count; };
template <int N> static constexpr Notes notes(const Note (&n)[N]) { return {n, N}; }

static const Note click[]    = {{784, 16, 6}, {988, 20, 5}};
static const Note change[]   = {{659, 14, 5}, {880, 18, 4}};
static const Note swipe[]    = {{1175, 10, 5}, {988, 12, 4}, {784, 16, 3}};
static const Note hop[]      = {{784, 40, 6}, {1046, 40, 5}, {1318, 50, 5}};
static const Note start[]    = {{523, 60, 6}, {659, 60, 6}, {784, 60, 5}, {1046, 90, 5}};
static const Note caught[]   = {{988, 40, 6}, {1318, 50, 5}};
static const Note faster[]   = {{784, 35, 6}, {988, 35, 6}, {1175, 40, 5}, {1568, 55, 5}};
static const Note miss[]     = {{330, 80, 5}};
static const Note over[]     = {{523, 120, 5}, {392, 120, 5}, {330, 200, 5}};
static const Note high[]     = {{523, 70, 6}, {659, 70, 6}, {784, 70, 5}, {1046, 80, 5}, {1318, 120, 5}};
static const Note hi[]       = {{880, 90, 6}, {0, 30, 0}, {1175, 90, 6}, {1480, 140, 5}};
static const Note news[]     = {{659, 110, 5}, {988, 110, 5}, {831, 220, 5}};
static const Note giggle[]   = {{1046, 45, 5}, {1318, 45, 5}, {1175, 45, 5}, {1568, 70, 5}};
static const Note yawn[]     = {{587, 160, 2}, {659, 200, 2}, {523, 220, 2}, {392, 320, 1}};
static const Note huff[]     = {{294, 60, 5}, {0, 30, 0}, {247, 130, 5}};
static const Note cheer[]    = {{659, 60, 6}, {784, 60, 6}, {988, 60, 6}, {0, 30, 0}, {988, 60, 6}, {1318, 160, 6}};
static const Note place[]    = {{880, 35, 5}, {1175, 55, 4}};
static const Note line[]     = {{784, 55, 6}, {988, 55, 6}, {1318, 120, 5}};

// Written for v2. v1's alarm tune is not used.
static const Note alarm_tune[] = {
    {392, 220, 5}, {523, 220, 5}, {659, 220, 5}, {784, 440, 6}, {0, 110, 0},
    {440, 220, 5}, {587, 220, 5}, {698, 220, 5}, {880, 440, 6}, {0, 110, 0},
    {784, 220, 6}, {698, 220, 5}, {587, 220, 5}, {494, 440, 5}, {587, 220, 5}, {523, 660, 6}, {0, 700, 0},
};
static const Note game_tune[] = {
    {523, 160, 3}, {784, 160, 3}, {659, 200, 3}, {0, 80, 0}, {784, 160, 3}, {1046, 200, 3},
    {784, 160, 3}, {0, 80, 0}, {659, 160, 3}, {784, 160, 3}, {523, 240, 3}, {0, 120, 0},
};

static Notes sfx = {nullptr, 0}, tune = {nullptr, 0};
static int sfx_at = 0, tune_at = 0;
static Tune tune_name = Tune::None;
static Note note = {0, 0, 0};
static int note_len = 0, note_pos = 0;
static bool note_is_tune = false;
static float phase = 0;
static Voice voice;
static size_t voice_at = 0;  // in played samples, two for each one stored
static bool hushed = false;
static Bells bells;

void sound_play(Sfx s) {
    static const Notes all[] = {notes(click), notes(change), notes(swipe), notes(hop), notes(start),
                                notes(caught), notes(faster), notes(miss), notes(over), notes(high), notes(hi), notes(news),
                                notes(giggle), notes(yawn), notes(huff), notes(cheer), notes(place), notes(line)};
    Hold hold(lock);
    if (hushed) return;
    sfx = all[(int)s];
    sfx_at = 0;
    note_pos = note_len;  // cut in on whatever is playing
}

void sound_notes(const Note *list, int count) {
    Hold hold(lock);
    if (hushed) return;
    sfx = {list, count};
    sfx_at = 0;
    note_pos = note_len;
}

void sound_bells(const uint16_t *hz, int count, int loudness) {
    Hold hold(lock);
    if (!hushed) bells.play(hz, count, loudness);
}
void sound_bells_stop() { Hold hold(lock); bells.stop(); }

void sound_loop(Tune t) {
    Hold hold(lock);
    if (t == tune_name) return;
    tune_name = t;
    tune = t == Tune::Alarm ? notes(alarm_tune) : t == Tune::Game ? notes(game_tune) : Notes{nullptr, 0};
    tune_at = 0;
    if (note_is_tune) note_pos = note_len;
}

Tune sound_tune() { Hold hold(lock); return tune_name; }

void sound_voice(const Voice &v) {
    Hold hold(lock);
    voice = v;
    voice_at = 0;
}
void sound_voice_stop() { sound_voice({}); }
int sound_voice_at() {
    Hold hold(lock);
    return voice_at < voice.size() * 2 ? (int)(voice_at / 2) : -1;
}

void sound_hush(bool yes) {
    Hold hold(lock);
    hushed = yes;
    if (!yes) return;
    sfx = {nullptr, 0};
    sfx_at = 0;
    note_pos = note_len;
    voice_at = voice.size() * 2;
}

static bool next_note() {
    if (sfx_at < sfx.count) {
        note = sfx.list[sfx_at++];
        note_is_tune = false;
    } else if (tune.count) {
        note = tune.list[tune_at];
        tune_at = (tune_at + 1) % tune.count;
        note_is_tune = true;
    } else {
        return false;
    }
    note_len = note.ms * SOUND_RATE / 1000;
    note_pos = 0;
    phase = 0;
    return true;
}

bool sound_fill(int16_t *out, int n) {
    Hold hold(lock);
    bool any = false;
    for (int i = 0; i < n; i++) {
        out[i] = 0;
        if (hushed) continue;
        const bool effect = (note_pos < note_len && !note_is_tune) || sfx_at < sfx.count;
        if (!effect && voice_at < voice.size() * 2) {
            const size_t at = voice_at++ / 2;
            const int here = voice[at], next = at + 1 < voice.size() ? voice[at + 1] : 0;
            out[i] = (int16_t)(voice_at % 2 ? here : (here + next) / 2);
            any = true;
            continue;
        }
        if (note_pos >= note_len && !next_note()) continue;
        any = true;
        // Short fades at each end, so notes don't pop.
        const float fade = fminf(1, fminf(note_pos / 90.0f, (note_len - note_pos) / 110.0f));
        if (note.hz) {
            out[i] = (int16_t)(sinf(phase) * fade * note.volume * 2048);
            phase += 6.2831853f * note.hz / SOUND_RATE;
            if (phase > 6.2831853f) phase -= 6.2831853f;
        }
        note_pos++;
    }
    return bells.mix(out, n, any || hushed) || any;
}
