// Tests for voice notes: the sound itself, and getting it across whole.
#include <cmath>
#include <cstdlib>
#include "core/voice.h"
#include "pair.h"

// Something shaped like speech: a buzz with changing pitch, in bursts.
static Voice speech(int ms, int seed = 1) {
    Voice v((size_t)VOICE_RATE * ms / 1000);
    double phase = 0;
    for (size_t i = 0; i < v.size(); i++) {
        const double t = i / (double)VOICE_RATE;
        phase += 2 * M_PI * (140 + 40 * sin(t * 5 + seed)) / VOICE_RATE;
        double s = 0;
        for (int h = 1; h < 14; h++) s += sin(phase * h) / h * (h == 4 || h == 9 ? 2 : 1);
        v[i] = (int16_t)(6500 * s * fabs(sin(t * 7 + seed)));
    }
    return v;
}
// How much louder the sound is than the error, in decibels.
static double clean(const Voice &a, const Voice &b) {
    double sound = 0, error = 1e-9;
    for (size_t i = 0; i < a.size(); i++) { sound += (double)a[i] * a[i]; error += (double)(a[i] - b[i]) * (a[i] - b[i]); }
    return 10 * log10(sound / error);
}
static std::string packed(int ms, int seed = 1) { return voice_pack(speech(ms, seed)); }

static void packing_keeps_the_sound() {
    const Voice v = speech(VOICE_MAX_MS);
    const std::string s = voice_pack(v);
    Voice back;
    CHECK(s.size() < 56000 && voice_unpack(s, back) && back.size() >= v.size() && back.size() <= v.size() + 1);
    CHECK(clean(v, back) > 20);
    const Voice loud(3001, 32767);  // the loudest there is, and an odd length
    CHECK(voice_unpack(voice_pack(loud), back) && back[3000] > 32000);
    CHECK(voice_pack(speech(20000)).size() == s.size());  // never too long to send
}

static void nonsense_is_not_played() {
    Voice v;
    CHECK(!voice_unpack("", v) && !voice_unpack("\1", v) && !voice_unpack("hello", v) && !voice_unpack(std::string(60000, '\1'), v));
}

static Voice record(const std::vector<int16_t> &mic) {
    Recorder r;
    r.start();
    for (size_t i = 0; i < mic.size(); i += 256) r.feed(&mic[i], (int)std::min<size_t>(256, mic.size() - i));
    return r.stop();
}
static std::vector<int16_t> tone(double hz, double size, int offset, int ms) {
    std::vector<int16_t> v((size_t)VOICE_RATE * 2 * ms / 1000);
    for (size_t i = 0; i < v.size(); i++) v[i] = (int16_t)(offset + size * sin(2 * M_PI * hz * i / (VOICE_RATE * 2)));
    return v;
}
static double strength(const Voice &v) {
    double s = 0;
    for (size_t i = v.size() / 2; i < v.size(); i++) s += (double)v[i] * v[i];
    return sqrt(s / (v.size() / 2.0));
}

static void recordings_are_cleaned_up() {
    CHECK(record(tone(300, 0, 900, 1000)).size() < 11025 / 2 || strength(record(tone(300, 0, 900, 1000))) < 200);  // an offset is not a sound
    CHECK(record(std::vector<int16_t>(22050, 0)).empty());
    const Voice quiet = record(tone(400, 2000, 900, 1000)), loud = record(tone(400, 30000, 0, 1000));
    CHECK(voice_ms(quiet) == 1000 && voice_peak(quiet, 4000, 9000) > 9000 && voice_peak(loud, 0, 11025) <= 26100);
    CHECK(voice_ms(record(tone(400, 5000, 0, 13000))) == VOICE_MAX_MS);
    // What it can't store is taken out, not turned into a whistle. Measured beside a voice-range tone.
    auto both = tone(400, 8000, 0, 1000), hiss = tone(400, 8000, 0, 1000);
    const auto high = tone(9500, 8000, 0, 1000);
    for (size_t i = 0; i < hiss.size(); i++) hiss[i] = (int16_t)(hiss[i] + high[i]);
    CHECK(clean(record(both), record(hiss)) > 12);
}

static std::string open_voice(Pair &w) { const std::string s = w.b->pal.voice(); w.b->close_note(); return s; }

static void a_voice_note_arrives_whole() {
    Pair w; w.run(5 * SEC);
    const std::string s = packed(VOICE_MAX_MS);
    CHECK(w.a->send_voice(s) && w.a->pal.link.outbox().size() == 7 && w.a->pal.delivery(w.pa.ms) == "1 ON THE WAY");
    w.run(10 * SEC, true, true, false);
    CHECK(w.b->pal.unread() == 1 && w.a->pal.link.outbox().empty() && w.b->pal.reading() && w.b->pal.reading()->kind == Kind::Voice);
    CHECK(open_voice(w) == s && w.b->pal.unread() == 0 && w.b->pal.link.inbox().empty() && w.pb.files.size() == 2);
    CHECK(!w.a->send_voice(""));
}

static void it_keeps_its_place_among_notes() {
    Pair w; w.run(5 * SEC);
    w.a->send_note("before"); w.a->send_voice(packed(4000)); w.a->send_note("after");
    w.run(30 * SEC, true, true, false);
    CHECK(w.b->pal.unread() == 3 && w.b->pal.reading()->body == "before"); w.b->close_note();
    w.b->pal.read_next(); CHECK(open_voice(w) == packed(4000));
    w.b->pal.read_next(); CHECK(w.b->pal.reading()->body == "after");
}

static void half_a_voice_note_is_not_shown() {
    Pair w; w.run(5 * SEC); w.relay.up = true;
    w.a->send_voice(packed(VOICE_MAX_MS));
    for (int i = 0; i < 400 && w.b->pal.link.inbox().size() < 3; i++) w.run(250, true, true, false);
    CHECK(w.b->pal.link.inbox().size() >= 1 && w.b->pal.link.inbox().size() < 7);
    const size_t had = w.b->pal.link.inbox().size();
    w.run(1 * MIN, false, true, false);  // clock a goes off part way through
    CHECK(w.b->pal.link.inbox().size() >= had && (w.b->pal.link.inbox().size() == 7) == (w.b->pal.unread() == 1));
    w.power(false, true); w.run(2 * MIN, true, true, false);
    CHECK(w.b->pal.unread() == 1 && w.b->pal.reading() && open_voice(w) == packed(VOICE_MAX_MS));
}

static void voice_survives_a_bad_connection() {
    const char *seeds = getenv("SEEDS");
    for (int seed = 1; seed <= (seeds ? atoi(seeds) : 6); seed++) {
        Pair w; w.relay.seed = (uint32_t)seed * 977; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
        std::vector<std::string> sent, got;
        for (int i = 0; i < 4; i++) {
            sent.push_back(packed(2000 + 2500 * i, seed + i));
            CHECK(w.a->send_voice(sent.back()));
            if (w.relay.dice(2)) w.power(true, false);
            w.run((5 + w.relay.dice(60)) * SEC, true, true, false);
            if (w.relay.dice(2)) w.power(false, true);
            if (w.relay.dice(3) == 0) w.relay.restart();
        }
        for (int i = 0; i < 200 && got.size() < 4; i++) {
            w.run(5 * SEC, true, true, false);
            if (w.b->pal.reading()) got.push_back(open_voice(w));
        }
        CHECK(got == sent);
    }
}

static void too_many_are_refused_whole() {
    Pair w; w.run(5 * SEC); w.pb.wifi_exists = false; w.pa.wifi_exists = false; w.run(1 * SEC);
    int n = 0;
    while (w.a->send_voice(packed(VOICE_MAX_MS, n)) && n < 50) n++;
    CHECK(n == 8 && w.a->pal.link.outbox().size() == 56 && w.a->pal.delivery(w.pa.ms) == "TOO MANY WAITING");
    CHECK(w.a->send_note("still room"));
    w.pa.wifi_exists = w.pb.wifi_exists = true;
    std::vector<std::string> got;
    for (int i = 0; i < 100 && w.read_b.empty(); i++) {
        w.run(5 * SEC, true, true, false);
        if (const Message *m = w.b->pal.reading()) {
            if (m->kind == Kind::Voice) got.push_back(open_voice(w));
            else w.read_b.push_back(m->body);
        }
    }
    CHECK(got.size() == 8 && got[7] == packed(VOICE_MAX_MS, 7) && w.read_b == std::vector<std::string>{"still room"});
}

static void a_lost_part_is_owned_up_to() {
    Pair w; w.run(5 * SEC); w.pa.wifi_exists = false; w.run(1 * SEC);
    w.a->send_voice(packed(VOICE_MAX_MS)); w.a->send_note("next");
    for (auto &f : w.pa.files) if (f.first == "out4") f.second.clear();  // clock a's storage went bad
    w.power(true, false); w.pa.wifi_exists = true; w.run(3 * MIN, true, true, false);
    CHECK(w.b->pal.reading() && w.b->pal.reading()->kind == Kind::Lost); w.b->close_note();
    w.run(1 * MIN, true, true, false);
    CHECK(w.b->pal.reading() && w.b->pal.reading()->body == "next"); w.b->close_note();
    CHECK(w.b->pal.link.inbox().empty() && w.b->pal.unread() == 0);
}

static void a_full_disk_saves_none_of_it() {
    Pair w; w.run(5 * SEC);
    w.pa.saves_left = 3; CHECK(!w.a->send_voice(packed(VOICE_MAX_MS)));
    CHECK(w.a->pal.link.outbox().empty() && w.a->pal.delivery(w.pa.ms) == "COULD NOT SAVE IT");
    w.pa.saves_left = -1; w.run(10 * SEC, true, true, false); CHECK(w.b->pal.link.inbox().empty());
    CHECK(w.a->send_voice(packed(3000))); w.run(15 * SEC, true, true, false); CHECK(open_voice(w) == packed(3000));
}

static void nights_are_quiet_for_voices_too() {
    Pair w(22); w.run(15 * SEC); w.a->send_voice(packed(5000)); w.run(5 * MIN, true, true, false);
    CHECK(w.b->pal.unread() == 1 && !w.b->pal.reading() && w.b->pal.chimes() == 0 && w.b->display() == DisplayMode::Night);
}

std::vector<Test> voice_tests() {
    return {T(packing_keeps_the_sound), T(nonsense_is_not_played), T(recordings_are_cleaned_up),
            T(a_voice_note_arrives_whole), T(it_keeps_its_place_among_notes), T(half_a_voice_note_is_not_shown),
            T(voice_survives_a_bad_connection), T(too_many_are_refused_whole), T(a_lost_part_is_owned_up_to),
            T(a_full_disk_saves_none_of_it), T(nights_are_quiet_for_voices_too)};
}
