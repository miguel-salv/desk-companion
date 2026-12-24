#pragma once
#include <memory>
#include "check.h"

// Two clocks and the relay between them. Midday, so nobody is asleep.
struct Pair {
    FakeRelay relay;
    FakePlatform pa, pb;
    std::unique_ptr<Brain> a, b;
    std::vector<std::string> read_a, read_b;  // notes, in the order they were shown
    int hi_b = 0;
    std::string last_toast_b;

    explicit Pair(int hour = 12) {
        for (FakePlatform *p : {&pa, &pb}) {
            p->texts = {{"wifi_ssid", "net"}, {"city", "Test Ville,US"}, {"timezone", "EST5EDT,M3.2.0,M11.1.0"},
                        {"weather_key", "abc"}, {"relay", "test"}};
            p->relay = &relay;
            p->real_utc += (hour - 8) * 3600;  // the fake world starts at 8 AM in New York
        }
        power(true, true);
        const std::string code = a->pair_new();
        CHECK(!code.empty() && b->pair_with(code));
    }
    void power(bool first, bool second) {  // a power cut: only saved things survive
        if (first) { a = std::make_unique<Brain>(pa, SCREEN_W, SCREEN_H, 160); a->begin(); }
        if (second) { b = std::make_unique<Brain>(pb, SCREEN_W, SCREEN_H, 160); b->begin(); last_toast_b.clear(); }
    }
    // Someone at each clock closes every note that appears.
    static void read(Brain &c, std::vector<std::string> &into) {
        if (const Message *m = c.pal.reading()) { into.push_back(m->body); c.close_note(); }
    }
    void run(int64_t ms, bool a_on = true, bool b_on = true, bool reading = true) {
        for (int64_t t = 0; t < ms; t += 250) {
            pa.ms += 250; pb.ms += 250;
            if (a_on) a->tick();
            if (b_on) b->tick();
            if (reading && a_on) read(*a, read_a);
            if (reading && b_on) read(*b, read_b);
            if (b_on && b->pal.toast() != last_toast_b) {
                last_toast_b = b->pal.toast();
                hi_b += last_toast_b.rfind("HI!", 0) == 0;
            }
        }
    }
    std::vector<std::string> numbers(int from, int to) {
        std::vector<std::string> v;
        for (int i = from; i <= to; i++) v.push_back("note " + std::to_string(i));
        return v;
    }
};
