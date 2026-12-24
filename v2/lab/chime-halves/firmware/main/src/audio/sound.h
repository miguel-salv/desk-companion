// Sounds and tunes, made from plain sine notes, and voice notes. Works out the
// samples only; the board or the simulator plays them. sound_fill() may be
// called from another thread than the rest.
#pragma once
#include <cstdint>
#include "../core/voice.h"

constexpr int SOUND_RATE = 22050;

enum class Sfx { Click, Change, Swipe, Hop, GameStart, Catch, SpeedUp, Miss, GameOver, HighScore, Hi, News, Giggle, Yawn, Huff, Cheer, Place, Line };
enum class Tune { None, Alarm, Game };

void sound_play(Sfx s);
struct Note { uint16_t hz, ms; uint8_t volume; };  // volume 1 to 7. hz 0 is a rest
void sound_notes(const Note *list, int count);     // a feature's own. The list must stay put
void sound_bells(const uint16_t *hz, int count, int loudness);  // soft and overlapping. Gives way to any other sound. See core/bells.h
void sound_bells_stop();
void sound_loop(Tune t);  // Tune::None stops it
Tune sound_tune();

void sound_voice(const Voice &v);  // after any sound effect that is still going
void sound_voice_stop();
int sound_voice_at();              // which sample it has got to, or -1 if none is playing
void sound_hush(bool yes);         // no sound at all, so the microphone doesn't hear it

// Fill n samples. Returns false if there is nothing to play.
bool sound_fill(int16_t *out, int n);
