// Tests for Morning Voice. The screen is stood in for by Sleeper, which does
// what ui/morning_voice_screen.cpp does: plays what is ready, and stops for a ring.
#include <cmath>
#include "core/morning_voice.h"
#include "pair.h"

static MorningVoice &mv(Brain &b) { return *(MorningVoice *)b.features.find("mvoice"); }

// Each seed sounds, and packs, differently.
static std::string packed(int ms, int seed) {
    Voice v((size_t)VOICE_RATE * (size_t)ms / 1000);
    for (size_t i = 0; i < v.size(); i++) v[i] = (int16_t)(9000 * sin(i * (0.05 + seed * 0.011)) * sin(i * 0.0007));
    return voice_pack(v);
}
static Voice sound(int ms, int seed) { Voice v; voice_unpack(packed(ms, seed), v); return v; }

struct Sleeper {
    Pair w;
    std::vector<Voice> heard;  // on clock b, to the end
    int64_t left = -1;         // of the one playing
    Voice playing;
    int early = 0;             // times something played while it was ringing
    explicit Sleeper(int hour = 20) : w(hour) { w.run(5 * SEC); }
    Brain &b() { return *w.b; }
    void alarm(int h, int m = 0, bool on = true) { b().alarm.hour = h; b().alarm.minute = m; b().alarm.on = on; b().alarm_changed(); }
    void run(int64_t ms) {
        for (int64_t t = 0; t < ms; t += 250) {
            w.run(250, true, true, false);
            MorningVoice *m = morning_voice(b());
            if (!m) continue;
            const bool ringing = b().ringing() != Ringing::No;
            if (left >= 0) {
                if (ringing || !m->on_screen) { stop(0); continue; }
                left -= 250;
                if (left < 0) { heard.push_back(playing); m->heard(w.pb, b()); m->on_screen = false; }
            } else if (m->ready()) {
                early += ringing;
                m->take(playing);
                left = voice_ms(playing);
            }
        }
    }
    void stop(int64_t later) { left = -1; if (MorningVoice *m = morning_voice(b())) { m->put_off(b(), later); m->on_screen = false; } }
    void until(int hour, int minute = 0) {  // the next time the clock says this
        struct tm t;
        const auto there = [&] { return b().local_time(t) && t.tm_hour == hour && t.tm_min == minute; };
        while (there()) run(5 * SEC);
        for (int i = 0; i < 2 * 24 * 60 * 12; i++) {
            if (there()) return;
            const int far = b().local_time(t) ? ((hour * 60 + minute - t.tm_hour * 60 - t.tm_min) + 1440) % 1440 : 9;
            if (far < 3 || left >= 0) { run(5 * SEC); continue; }
            w.pa.ms += 4750; w.pb.ms += 4750;  // nothing much happens in between
            run(250);
        }
        CHECK(!"never got there");
    }
    void days(int n) { for (int i = 0; i < n * 24 * 60; i++) { w.pa.ms += 59 * SEC; w.pb.ms += 59 * SEC; run(1 * SEC); } }
    void restart() { left = -1; w.power(false, true); }
    std::string hhmm() { struct tm t; char c[8]; if (!b().local_time(t)) return ""; snprintf(c, sizeof c, "%02d:%02d", t.tm_hour, t.tm_min); return c; }
    int waiting() { return mv(b()).waiting(b()); }
    size_t recordings() { size_t n = 0; for (auto &f : w.pb.files) n += f.first.rfind("f-mvoice-v", 0) == 0; return n; }
};

static std::string leave(Sleeper &s, int ms, int seed) { return mv(*s.w.a).send(s.w.pa, *s.w.a, packed(ms, seed)); }

static void it_plays_after_the_alarm_and_not_before() {
    Sleeper s; s.alarm(7);
    CHECK(leave(s, 10000, 1).empty());
    CHECK(s.w.a->pal.link.outbox().size() == 7 && s.w.a->pal.delivery(s.w.pa.ms) == "1 ON THE WAY");
    s.run(20 * SEC);
    CHECK(s.w.a->pal.link.outbox().empty() && s.w.b->pal.link.inbox().empty() && s.waiting() == 1);
    CHECK(s.b().pal.unread() == 0 && s.b().pal.chimes() == 0 && !s.b().pal.reading());  // nobody is told
    s.b().touched(); s.run(1 * MIN);  // a touch in the evening doesn't play it
    CHECK(s.heard.empty());
    s.until(6, 59); s.b().touched(); s.run(30 * SEC); CHECK(s.heard.empty() && s.left < 0);
    s.until(7, 0); s.run(2 * MIN);
    CHECK(s.b().ringing() == Ringing::Alarm && s.heard.empty() && s.left < 0 && s.early == 0);
    s.b().dismiss(); s.run(5 * SEC);
    CHECK(s.b().ringing() == Ringing::No && s.left >= 0);
    s.run(10 * SEC);
    CHECK(s.heard.size() == 1 && s.heard[0] == sound(10000, 1) && s.waiting() == 0);
    s.b().touched(); s.run(1 * HOUR); s.b().touched(); s.run(1 * MIN);
    CHECK(s.heard.size() == 1);
}

static void a_morning_without_one_is_a_normal_morning() {
    Sleeper s; s.alarm(7); s.until(7, 1);
    CHECK(s.b().ringing() == Ringing::Alarm); s.b().dismiss(); s.run(1 * MIN);
    CHECK(s.b().ringing() == Ringing::No && !mv(s.b()).ready() && s.heard.empty());
    CHECK(leave(s, 3000, 1).empty()); s.run(1 * MIN); s.b().touched(); s.run(1 * MIN);
    CHECK(s.heard.empty() && s.waiting() == 1);  // they are up already: it's for tomorrow
    s.until(7, 1); s.b().dismiss(); s.run(10 * SEC); CHECK(s.heard.size() == 1);
}

static void without_an_alarm_it_waits_for_the_first_touch_after_seven() {
    Sleeper s; leave(s, 3000, 1);
    s.until(3); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.empty());  // awake at 3 AM
    s.until(6, 50); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.empty());
    s.until(9, 30); CHECK(s.heard.empty() && !mv(s.b()).ready());          // nobody has come by
    s.b().touched(); s.run(1 * SEC); CHECK(s.left < 0);                    // not under a finger
    s.run(6 * SEC); CHECK(s.heard.size() == 1);
}

static void a_later_alarm_or_one_that_was_ignored() {
    Sleeper s; s.alarm(9); leave(s, 3000, 1); leave(s, 3000, 2);
    s.until(8); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.empty());  // up early. Their alarm is still to come
    s.until(9, 1); s.b().dismiss(); s.run(10 * SEC); CHECK(s.heard.size() == 1);
    s.until(9, 1); s.run(31 * MIN);                                        // the next day it gives up by itself
    CHECK(s.b().ringing() == Ringing::No && s.heard.size() == 1 && !mv(s.b()).ready());
    s.b().touched(); s.run(10 * SEC); CHECK(s.heard.size() == 2);
    // Switched off just before it would have rung, as people do.
    leave(s, 3000, 3); s.until(8, 55); s.alarm(9, 0, false); s.b().touched(); s.run(10 * SEC);
    CHECK(s.heard.size() == 3);
    // An alarm late in the evening isn't for getting up.
    s.alarm(22); leave(s, 3000, 4); s.until(22, 1); s.b().dismiss(); s.run(20 * SEC); CHECK(s.heard.size() == 3);
    s.until(8); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.size() == 4);
}

// Someone is at the clock at the moment it arrives.
static void one_that_arrives_under_a_finger_waits_for_the_morning() {
    for (int i = 0; i < 40; i++) {
        Sleeper s(15); leave(s, 9000, 1); s.run(i * 250); s.b().touched(); s.run(30 * SEC);
        CHECK(s.heard.empty() && s.waiting() == 1);
    }
}

static void several_play_one_a_morning_in_order() {
    Sleeper s; s.alarm(7);
    for (int i = 1; i <= 5; i++) CHECK(leave(s, 2000 + i * 500, i).empty());
    CHECK(mv(*s.w.a).ahead(*s.w.a) == 5 && leave(s, 2000, 9) == "5 MORNINGS ARE FULL ALREADY");
    s.run(1 * MIN); CHECK(s.waiting() == 5 && s.b().pal.link.inbox().empty());
    for (int day = 1; day <= 5; day++) {
        s.until(7, 1); s.b().dismiss(); s.run(20 * SEC);
        CHECK(s.heard.size() == (size_t)day && s.heard.back() == sound(2000 + day * 500, day));
        s.until(12); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.size() == (size_t)day);
        if (day == 1) CHECK(leave(s, 2000, 6).empty() && !leave(s, 2000, 7).empty());  // a morning has passed
    }
    s.until(7, 1); s.b().dismiss(); s.run(20 * SEC); CHECK(s.heard.size() == 6);
    CHECK(mv(*s.w.a).ahead(*s.w.a) == 0);
}

static void a_sleepy_tap_or_an_interruption_does_not_lose_it() {
    Sleeper s; s.alarm(7); leave(s, 8000, 1);
    s.until(7, 1); s.b().dismiss(); s.b().touched(); s.run(500); s.b().touched(); s.run(3 * SEC);
    CHECK(s.left >= 0); s.stop(MorningVoice::LATER_MS);                      // LATER
    s.run(1 * MIN); s.b().touched(); s.run(1 * MIN); CHECK(s.heard.empty() && s.waiting() == 1);
    s.run(10 * MIN); s.b().touched(); s.run(4 * SEC); CHECK(s.left >= 0);
    s.b().timer.minutes = 0; s.b().timer.seconds = 1; s.b().timer.start(s.w.pb.ms); s.run(2 * SEC);
    CHECK(s.b().ringing() == Ringing::Timer && s.left < 0 && s.heard.empty());  // a timer cuts in
    s.b().dismiss(); s.run(5 * SEC); CHECK(s.left >= 0);
    s.restart(); s.run(1 * MIN); CHECK(s.heard.empty() && s.waiting() == 1);    // and then the power goes
    s.b().touched(); s.run(15 * SEC); CHECK(s.heard.size() == 1 && s.heard[0] == sound(8000, 1));
    s.restart(); s.run(1 * MIN); s.b().touched(); s.run(20 * SEC); CHECK(s.heard.size() == 1);
    // Never finished all day: it is there the next morning.
    leave(s, 8000, 2); s.until(7, 1); s.b().dismiss(); s.run(2 * SEC); s.stop(MorningVoice::LATER_MS);
    s.until(7, 1); s.b().dismiss(); s.run(15 * SEC); CHECK(s.heard.size() == 2);
}

// The alarm, with a recording in every sort of trouble. It must ring at the
// same moment, be turned off in one go, and leave a working clock.
static void the_alarm_never_depends_on_the_recording() {
    for (int trouble = 0; trouble < 8; trouble++) {
        Sleeper s; s.alarm(7); s.run(3 * SEC);  // which saves it
        if (trouble) leave(s, 10000, 1);
        if (trouble == 3) { for (int i = 0; i < 200 && s.b().pal.link.inbox().size() < 3; i++) s.w.run(250, true, true, false); s.w.pa.wifi_exists = false; }  // half arrived
        else s.run(1 * MIN);
        auto &files = s.w.pb.files;
        if (trouble == 2) for (auto &f : files) if (f.first.rfind("f-mvoice-v", 0) == 0 && f.first.back() == '3') f.second = std::string(7998, '\x5a');
        if (trouble == 4) for (auto i = files.begin(); i != files.end();) i = i->first.rfind("f-mvoice-v", 0) == 0 ? files.erase(i) : std::next(i);
        if (trouble == 5) files["f-mvoice-box"] = "1 0 0 0 0 7 0\n1 7 w -5 99999999 3\n2 999 w\n garbage";
        if (trouble == 6) s.w.pb.storage_works = false;
        if (trouble == 7) for (auto &f : files) if (f.first.rfind("f-mvoice-v", 0) == 0 && f.first.back() == '0') f.second.clear();
        if (trouble != 6) { s.w.pb.chip = s.w.pb.utc(); s.restart(); }
        s.until(6, 59); s.b().light_up(); CHECK(s.b().ringing() == Ringing::No);
        while (s.b().ringing() == Ringing::No && s.hhmm() != "07:02") s.run(250);
        CHECK(s.hhmm() == "07:00" && s.b().ringing() == Ringing::Alarm && s.b().display() == DisplayMode::Awake);
        s.run(1 * MIN); CHECK(s.b().ringing() == Ringing::Alarm && s.early == 0 && s.left < 0);
        s.b().dismiss(); CHECK(s.b().ringing() == Ringing::No);
        s.run(20 * SEC); CHECK(s.b().ringing() == Ringing::No);
        CHECK(s.heard.size() == (trouble == 1 || trouble == 6));
        const bool damaged = trouble == 2 || trouble == 4 || trouble == 5 || trouble == 7;
        CHECK(mv(s.b()).take_damaged(s.w.pb) == damaged);
        if (trouble == 3) {  // the rest comes later, for tomorrow
            s.w.pa.wifi_exists = true; s.run(3 * MIN); CHECK(s.waiting() == 1 && s.heard.empty());
        }
        s.w.pb.storage_works = true;
        s.until(7, 1); CHECK(s.b().ringing() == Ringing::Alarm); s.b().dismiss(); s.run(20 * SEC);
        CHECK(s.heard.size() == (trouble == 1 || trouble == 3 || trouble == 6));
    }
}

static void a_damaged_one_gives_way_to_the_next() {
    Sleeper s; s.alarm(7); leave(s, 6000, 1); leave(s, 4000, 2); s.run(1 * MIN);
    for (auto &f : s.w.pb.files) if (f.first.rfind("f-mvoice-v1-", 0) == 0) f.second[100] ^= 1;
    s.until(7, 1); s.b().dismiss(); s.run(20 * SEC);
    CHECK(s.heard.size() == 1 && s.heard[0] == sound(4000, 2) && s.waiting() == 0);
}

// The power goes after every single save and removal on the way in.
static void a_power_cut_at_any_point_neither_loses_nor_repeats_it() {
    for (int cut = 0; cut < 60; cut++) {
        Sleeper s; s.alarm(7); leave(s, 9000, 1); leave(s, 2500, 2);
        for (int i = 0; i < cut; i++) s.run(250);
        s.w.pb.saves_left = cut % 3;  // and the last few saves before it didn't happen
        s.run(500); s.w.pb.saves_left = -1;
        s.w.pb.chip = s.w.pb.utc(); s.restart(); s.run(12 * MIN);
        CHECK(s.waiting() == 2 && s.b().pal.link.inbox().empty() && s.b().pal.unread() == 0);
        s.until(7, 1); s.b().dismiss(); s.run(1 * SEC + cut * 250);  // and again while it plays
        const size_t first = s.heard.size();
        s.w.pb.chip = s.w.pb.utc(); s.restart(); s.run(5 * SEC); s.b().touched(); s.run(20 * SEC);
        CHECK(s.heard.size() == 1 && s.heard[0] == sound(9000, 1) && first <= 1);
        s.until(7, 1); s.b().dismiss(); s.run(20 * SEC); CHECK(s.heard.size() == 2 && s.heard[1] == sound(2500, 2));
        s.run(1 * MIN); CHECK(s.recordings() == 2);  // only the latest is left, in two parts
        if (failures) { printf("  at cut %d\n", cut); return; }
    }
}

static void a_bad_connection_and_both_at_once() {
    for (uint32_t seed = 1; seed <= 4; seed++) {
        Sleeper s; s.alarm(7); s.w.relay.seed = seed * 977; s.w.relay.lose = s.w.relay.repeat = s.w.relay.shuffle = true;
        leave(s, 9000, 1); CHECK(mv(s.b()).send(s.w.pb, s.b(), packed(7000, 5)).empty()); s.w.a->send_note("night"); leave(s, 3000, 2);
        s.w.power(true, false); s.run(20 * MIN);
        s.w.relay.lose = false; s.run(15 * MIN);
        CHECK(s.waiting() == 2 && mv(*s.w.a).waiting(*s.w.a) == 1 && s.b().pal.link.inbox().size() == 1);  // the note is still a note
        s.until(7, 1); s.b().dismiss(); s.run(15 * SEC); CHECK(s.heard.size() == 1 && s.heard[0] == sound(9000, 1));
    }
}

static void offline_for_a_week_then_one_a_morning() {
    Sleeper s; s.alarm(7); s.w.pb.wifi_exists = false; s.run(1 * MIN);
    int sent = 0;
    for (int day = 0; day < 7; day++) { sent += leave(s, 10000, day).empty(); s.days(1); s.b().dismiss(); }
    CHECK(sent == 7 && s.heard.empty() && s.w.a->pal.delivery(s.w.pa.ms) == "7 ON THE WAY");
    CHECK(s.w.a->send_note("still room"));
    s.w.pb.wifi_exists = true; s.run(10 * MIN);
    CHECK(s.waiting() == 7 && s.w.a->pal.link.outbox().empty() && s.b().pal.link.inbox().size() == 1);
    for (int day = 0; day < 7; day++) { s.until(7, 1); s.b().dismiss(); s.run(20 * SEC); CHECK(s.heard.size() == (size_t)day + 1); }
}

static void a_full_box_never_blocks_the_notes() {
    Sleeper s; s.alarm(7, 0, false);  // clock b is on, with nobody there
    int sent = 0;
    for (int day = 0; day < 30; day++) { sent += leave(s, 10000, day % 9).empty(); s.days(1); }
    CHECK(sent == 30);
    s.w.a->send_note("hello"); s.run(10 * MIN);
    CHECK(s.recordings() == 7 * MorningVoice::BOX_MAX && s.b().pal.link.inbox().size() < Link::MAX_PIECES + 7);
    // Someone comes home. Those that didn't fit open as ordinary voice notes, and then comes the note.
    s.until(10); bool got = false; int ordinary = 0;
    for (int i = 0; i < 60 && !got; i++) {
        s.run(20 * SEC);
        if (const Message *m = s.b().pal.reading()) { got = m->kind == Kind::Note; ordinary += m->kind == Kind::Voice; s.b().close_note(); }
    }
    CHECK(got && ordinary >= 1 && s.heard.size() <= 1);
}

static void a_full_disk_plays_it_from_the_inbox() {
    Sleeper s; s.alarm(7); leave(s, 10000, 1);
    for (int i = 0; i < 200 && s.b().pal.link.inbox().size() < 7; i++) s.w.run(250, true, true, false);
    s.w.pb.saves_left = 0; s.run(30 * MIN);
    CHECK(s.waiting() == 1 && s.b().pal.unread() == 0);
    s.until(7, 1); CHECK(s.b().ringing() == Ringing::Alarm && s.heard.empty()); s.b().dismiss(); s.run(20 * SEC);
    CHECK(s.heard.size() == 1 && s.waiting() == 0 && s.b().pal.link.inbox().empty() && !mv(s.b()).keep(s.w.pb));
    s.w.pa.saves_left = 0; CHECK(leave(s, 3000, 1) == "COULD NOT SAVE IT");
}

static void keeping_and_the_shelf() {
    Sleeper s; s.alarm(7);
    for (int day = 1; day <= 10; day++) {
        leave(s, 2000, day); s.until(7, 1); s.b().dismiss(); s.run(10 * SEC);
        CHECK(mv(s.b()).keep(s.w.pb) == (day <= MorningVoice::KEPT_MAX));
    }
    CHECK(mv(s.b()).shelf().size() == 9); s.restart(); s.run(1 * MIN);
    const auto shelf = mv(s.b()).shelf();
    CHECK(shelf.size() == 9 && shelf[0].state == MorningNote::Heard && shelf[1].state == MorningNote::Kept);
    Voice v; CHECK(mv(s.b()).load(s.w.pb, shelf.back().number, v) && v == sound(2000, 1));
    mv(s.b()).remove(s.w.pb, shelf.back().number); s.run(1 * MIN);
    CHECK(mv(s.b()).shelf().size() == 8 && !mv(s.b()).load(s.w.pb, shelf.back().number, v) && s.recordings() == 8 * 2);
    CHECK(mv(s.b()).keep(s.w.pb, shelf[0].number));  // there is room now
}

// The same without an alarm, where nothing rings in between to clear the last one away.
static void kept_ones_are_safe_from_the_next_morning() {
    Sleeper s;
    for (int day = 1; day <= 4; day++) {
        leave(s, 2000, day); s.until(9); s.b().touched(); s.run(10 * SEC);
        CHECK(s.heard.size() == (size_t)day && s.heard.back() == sound(2000, day) && mv(s.b()).keep(s.w.pb));
        CHECK(!mv(s.b()).take_damaged(s.w.pb) && mv(s.b()).shelf().size() == (size_t)day);
    }
    Voice v; for (int i = 0; i < 4; i++) CHECK(mv(s.b()).load(s.w.pb, mv(s.b()).shelf()[(size_t)i].number, v) && v == sound(2000, 4 - i));
}

// What clock b says to the relay must not depend on when, or whether, it was played.
static void the_sender_cannot_tell() {
    std::vector<std::string> said[2];
    for (int up : {0, 1}) {
        Sleeper s; s.alarm(7); leave(s, 5000, 1); s.run(5 * MIN);
        CHECK(s.w.a->pal.delivery(s.w.pa.ms).empty() && s.w.a->pal.link.outbox().empty());  // DELIVERED, hours before
        s.w.relay.seen.clear();
        const std::string box = "SEND " + s.w.a->pal.link.pairing().my_box();
        s.until(7, 1); if (up) s.b().dismiss();
        s.run(20 * MIN); CHECK(s.heard.size() == (size_t)up);
        for (auto &line : s.w.relay.seen) if (line.rfind(box, 0) == 0) said[up].push_back(line.substr(box.size(), 2));
    }
    CHECK(said[0] == said[1]);
}

static void unknown_time_midnight_and_time_zones() {
    Sleeper s; leave(s, 2000, 1); s.run(1 * MIN);
    s.w.pb.chip = 0; s.w.pb.time_server_works = false; s.restart(); s.run(10 * SEC);
    s.b().touched(); s.run(1 * HOUR); CHECK(s.b().hour() < 0 && s.heard.empty() && s.waiting() == 1);
    leave(s, 2000, 2); s.run(1 * MIN); CHECK(s.waiting() == 2);            // arrives while the time isn't known
    s.w.pb.time_server_works = true; s.until(8); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.size() == 1);
    s.b().set_setting("timezone", "JST-9"); s.run(1 * MIN);                // flies to Tokyo, where it is evening
    s.b().touched(); s.run(10 * SEC); CHECK(s.heard.size() == 1);
    s.until(8); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.size() == 2);
    // The sender doesn't know the time either.
    s.w.pa.chip = 0; s.w.pa.time_server_works = false; s.w.power(true, false); s.w.run(1 * SEC);
    int n = 0; while (leave(s, 1000, n).empty() && n < 20) n++;
    CHECK(n >= 3 && n <= MorningVoice::AHEAD_MAX);
}

static void a_clock_that_was_ahead_is_not_stuck() {
    Sleeper s; const int64_t right = s.w.pb.real_utc;
    s.w.pa.real_utc += 400 * 86400; s.w.pb.real_utc += 400 * 86400; s.w.pa.chip = s.w.pb.chip = 0; s.w.power(true, true); s.run(1 * MIN);
    leave(s, 2000, 1); s.run(1 * MIN);
    s.until(8); s.b().touched(); s.run(10 * SEC); leave(s, 2000, 2); s.run(1 * MIN); CHECK(s.heard.size() == 1);
    s.w.pa.real_utc = s.w.pb.real_utc = right; s.w.pa.chip = s.w.pb.chip = 0; s.w.power(true, true); s.run(2 * MIN);
    s.until(8); s.b().touched(); s.run(10 * SEC); CHECK(s.heard.size() == 2);
    s.days(1); CHECK(leave(s, 2000, 3).empty());
}

static void pairing_afresh_leaves_nothing_behind() {
    Sleeper s; s.alarm(7); leave(s, 10000, 1); leave(s, 3000, 2); s.until(7, 1); s.b().dismiss(); s.run(15 * SEC);
    CHECK(s.waiting() == 1 && s.recordings() > 0);
    const std::string code = s.w.a->pair_new(); CHECK(s.w.b->pair_with(code)); s.run(10 * SEC);
    CHECK(s.recordings() == 0 && s.waiting() == 0 && mv(s.b()).shelf().empty() && mv(*s.w.a).ahead(*s.w.a) == 0);
    CHECK(leave(s, 3000, 3).empty()); s.until(7, 1); s.b().dismiss(); s.run(10 * SEC);
    CHECK(s.heard.size() == 2 && s.heard[1] == sound(3000, 3));
}

static void ones_from_other_versions_do_no_harm() {
    Sleeper s; s.alarm(7);
    std::vector<std::string> many, odd = {std::string("\0\x81", 2) + "\7a format from the future"}, empty = {std::string("\0\x81", 2)};
    for (int i = 0; i < 12; i++) many.push_back(std::string{(char)i, (char)(12 | 128)} + std::string(500, 'x'));
    for (auto &bodies : {many, odd, empty}) CHECK(s.w.a->pal.link.send_all(s.w.pa, Kind::Voice, bodies, 0) == Sent::Ok);
    leave(s, 2000, 1); s.run(1 * MIN);
    s.until(7, 1); CHECK(s.b().ringing() == Ringing::Alarm); s.b().dismiss(); s.run(10 * SEC);
    CHECK(s.heard.size() == 1 && s.heard[0] == sound(2000, 1) && s.waiting() == 0 && mv(s.b()).take_damaged(s.w.pb));
    CHECK(s.b().pal.link.inbox().size() == 1);  // the empty one, which opens as "can't be played", as now
}

static void with_features_off_they_are_ordinary_voice_notes() {
    Sleeper s(12); s.w.pb.after_crash = true; s.w.pb.ints["feat_starts"] = 3; s.restart(); CHECK(s.b().features.off());
    leave(s, 3000, 1); s.run(1 * MIN);
    CHECK(s.b().pal.reading() && s.b().pal.reading()->kind == Kind::Voice && s.b().pal.voice() == packed(3000, 1));
}

static void ordinary_notes_wait_until_it_has_played() {
    Sleeper s; s.alarm(8); leave(s, 6000, 1); s.run(1 * MIN); s.until(8, 0); s.run(2 * SEC);
    s.w.a->say_hi(); s.w.a->send_note("good morning"); s.run(20 * SEC);
    s.b().dismiss(); s.run(3 * SEC); CHECK(s.left >= 0 && s.b().pal.toast().rfind("HI", 0) != 0 && !s.b().pal.reading());
    s.run(40 * SEC); CHECK(s.heard.size() == 1 && s.b().pal.reading() && s.b().pal.reading()->body == "good morning");
}

static void a_note_already_open_makes_way_and_comes_back() {
    Sleeper s; s.alarm(8, 30); leave(s, 6000, 1); s.w.a->send_note("night"); s.until(8, 31);
    CHECK(s.b().ringing() == Ringing::Alarm && s.b().pal.reading());
    s.b().dismiss(); s.run(3 * SEC); CHECK(s.left >= 0 && !s.b().pal.reading() && s.b().pal.unread() == 1);
    s.run(40 * SEC); CHECK(s.heard.size() == 1 && s.b().pal.reading());
}

static void the_alarm_rings_while_it_is_playing() {
    Sleeper s; leave(s, 10000, 1); s.until(8); s.b().touched(); s.run(5 * SEC); CHECK(s.left >= 0);
    struct tm t; s.b().local_time(t); s.alarm(t.tm_hour, t.tm_min + 1);
    for (int i = 0; i < 70 && s.left >= 0 && s.b().ringing() == Ringing::No; i++) { s.w.run(1 * SEC, true, true, false); }  // it stays open all the while
    CHECK(s.b().ringing() == Ringing::Alarm && mv(s.b()).on_screen);
    s.run(1 * SEC); CHECK(s.left < 0 && s.heard.empty() && s.b().ringing() == Ringing::Alarm);
    s.b().dismiss(); s.run(15 * SEC); CHECK(s.heard.size() == 1);
}

static void the_words_for_when() {
    timezone_apply("EST5EDT,M3.2.0,M11.1.0");
    const int64_t noon = 1782921600;  // Wednesday 1 July 2026, 12:00 in New York
    CHECK(left_when(noon - 13 * 3600, noon) == "LAST NIGHT" && left_when(noon - 11 * 3600, noon) == "LAST NIGHT");
    CHECK(left_when(noon - 5 * 3600, noon) == "THIS MORNING" && left_when(noon - 24 * 3600, noon) == "YESTERDAY");
    CHECK(left_when(noon - 72 * 3600, noon) == "ON SUNDAY" && left_when(noon - 240 * 3600, noon) == "ON JUN 21");
    CHECK(left_when(0, noon).empty() && left_when(noon, 0).empty() && left_when(noon + 90000, noon).empty());
}

std::vector<Test> morning_voice_tests() {
    return {T(it_plays_after_the_alarm_and_not_before), T(a_morning_without_one_is_a_normal_morning),
            T(without_an_alarm_it_waits_for_the_first_touch_after_seven), T(a_later_alarm_or_one_that_was_ignored),
            T(one_that_arrives_under_a_finger_waits_for_the_morning), T(several_play_one_a_morning_in_order), T(a_sleepy_tap_or_an_interruption_does_not_lose_it),
            T(the_alarm_never_depends_on_the_recording), T(a_damaged_one_gives_way_to_the_next),
            T(a_power_cut_at_any_point_neither_loses_nor_repeats_it), T(a_bad_connection_and_both_at_once),
            T(offline_for_a_week_then_one_a_morning), T(a_full_box_never_blocks_the_notes),
            T(a_full_disk_plays_it_from_the_inbox), T(keeping_and_the_shelf), T(kept_ones_are_safe_from_the_next_morning), T(the_sender_cannot_tell),
            T(unknown_time_midnight_and_time_zones), T(a_clock_that_was_ahead_is_not_stuck),
            T(pairing_afresh_leaves_nothing_behind), T(ones_from_other_versions_do_no_harm), T(with_features_off_they_are_ordinary_voice_notes),
            T(ordinary_notes_wait_until_it_has_played), T(a_note_already_open_makes_way_and_comes_back), T(the_alarm_rings_while_it_is_playing), T(the_words_for_when)};
}
