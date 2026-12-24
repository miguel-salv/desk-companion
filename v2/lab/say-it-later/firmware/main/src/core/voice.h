// Voice notes as data: recording them, and packing them small enough to send.
// Packed sound is IMA ADPCM, 4 bits a sample: 10 seconds is about 55 KB.
#pragma once
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

constexpr int VOICE_RATE = 11025;  // half of SOUND_RATE. Clearer than a phone call
constexpr int VOICE_MAX_MS = 10000, VOICE_MIN_MS = 600;
using Voice = std::vector<int16_t>;

inline int voice_ms(const Voice &v) { return (int)(v.size() * 1000 / VOICE_RATE); }
std::string voice_pack(const Voice &v);
bool voice_unpack(const std::string &data, Voice &out);  // false if it isn't a voice note
int voice_peak(const Voice &v, size_t from, size_t to);  // the loudest sample, 0 to 32767

// Collects sound while the button is held. feed() may be called from another
// thread than the rest.
class Recorder {
public:
    void start();
    void feed(const int16_t *samples, int n);  // at twice VOICE_RATE. Ignored unless started
    Voice stop();                              // evened out to a good loudness. Empty if nothing was heard
    int ms();
    int level();                               // loudness since last asked, 0 to 32767

private:
    std::mutex lock_;
    Voice sound_;
    bool on_ = false, odd_ = false;
    float before_ = 0, steady_ = 0, recent_[7] = {};
    int level_ = 0;
};
Recorder &recorder();  // the one microphone
