// Tests for Two Skies: the sun, the colours, the painting and the message
// between the clocks. The last few are for the feature layer itself.
#include <algorithm>
#include <cmath>
#include "core/dates.h"
#include "core/two_skies.h"
#include "pair.h"
#include "ui/art_sky.h"

static TwoSkies &sk(Brain &b) { return *(TwoSkies *)b.features.find("skies"); }
static int64_t at(int y, int mo, int d, int h, int mi) { return day_number(y, mo, d) * 86400LL + h * 3600 + mi * 60; }

static const char *NEW_YORK = R"("lat":40.7128,"lon":-74.006)", *LONDON = R"("lat":51.5085,"lon":-0.1257)", *JERSEY = R"("lat":40.22,"lon":-74.76)";

// Two clocks that know where they are. b is in London.
struct Skies : Pair {
    explicit Skies(int hour = 12, const char *there = LONDON) : Pair(hour) {
        pa.place = NEW_YORK;
        pb.place = there;
        a->weather.restart();
        b->weather.restart();
    }
};

// ---- The sun ----

// From the US Naval Observatory, aa.usno.navy.mil/api/rstt/oneday, read on
// 24 Dec 2026. Times are UTC, for solar noon on the day given. -1: no such thing.
static const struct { const char *name; float lat, lon; int month, day, rise, noon, set; } PUBLISHED[] = {
    {"New York", 40.7f, -74.0f, 3, 20, 1059, 1703, 2308},   {"New York", 40.7f, -74.0f, 6, 21, 925, 1658, 2431},
    {"New York", 40.7f, -74.0f, 9, 23, 1045, 1648, 2251},   {"New York", 40.7f, -74.0f, 12, 21, 1216, 1654, 2132},
    {"London", 51.5f, -0.1f, 3, 20, 603, 1208, 1813},       {"London", 51.5f, -0.1f, 6, 21, 343, 1202, 2021},
    {"London", 51.5f, -0.1f, 9, 23, 548, 1153, 1757},       {"London", 51.5f, -0.1f, 12, 21, 804, 1158, 1553},
    {"Quito", -0.2f, -78.5f, 3, 20, 1118, 1721, 2325},      {"Quito", -0.2f, -78.5f, 6, 21, 1113, 1716, 2319},
    {"Quito", -0.2f, -78.5f, 9, 23, 1103, 1706, 2310},      {"Quito", -0.2f, -78.5f, 12, 21, 1108, 1712, 2316},
    {"Tokyo", 35.7f, 139.7f, 3, 20, -1, 249, 853},          {"Tokyo", 35.7f, 139.7f, 12, 21, -1, 239, 731},
    {"Sydney", -33.9f, 151.2f, 6, 21, -1, 157, 654},        {"Sydney", -33.9f, 151.2f, 12, 21, -1, 153, 906},
    {"Ushuaia", -54.8f, -68.3f, 6, 21, 1259, 1635, 2011},   {"Ushuaia", -54.8f, -68.3f, 12, 21, 751, 1631, -1},
    {"Reykjavik", 64.1f, -21.9f, 3, 20, 728, 1335, 1943},   {"Reykjavik", 64.1f, -21.9f, 6, 21, 256, 1329, -1},
    {"Reykjavik", 64.1f, -21.9f, 12, 21, 1121, 1326, 1530}, {"Tromso", 69.6f, 19.0f, 3, 20, 444, 1051, 1701},
    {"Tromso", 69.6f, 19.0f, 9, 23, 428, 1036, 1643},
};

static int minutes_off(int64_t utc, int day, int month, int hhmm) {
    if (hhmm < 0) return 0;
    return (int)std::llabs((utc - at(2026, month, day, hhmm / 100, hhmm % 100)) / 60);
}

static void the_sun_matches_published_times() {
    int worst = 0, worst_rough = 0;
    for (auto &p : PUBLISHED) {
        const int64_t midday = at(2026, p.month, p.day, 12, 0) - (int64_t)(p.lon * 240);
        const SunDay d = sun_day(p.lat, p.lon, midday), rough = sun_day(roundf(p.lat), roundf(p.lon), midday);
        const int off = std::max({minutes_off(d.rise, p.day, p.month, p.rise), minutes_off(d.noon, p.day, p.month, p.noon), minutes_off(d.set, p.day, p.month, p.set)});
        const int off_rough = std::max(minutes_off(rough.rise, p.day, p.month, p.rise), minutes_off(rough.set, p.day, p.month, p.set));
        if (off > 2) printf("  %s %d/%d is %d minutes off\n", p.name, p.month, p.day, off);
        worst = std::max(worst, off);
        worst_rough = std::max(worst_rough, off_rough);
        CHECK(d.kind == SunDay::Kind::Normal);
        CHECK(std::fabs(sun_at(p.lat, p.lon, d.rise).height + 0.833f) < 0.05f && sun_at(p.lat, p.lon, d.rise).east < 0);
        CHECK(std::fabs(sun_at(p.lat, p.lon, d.noon).east) < 0.01f);
    }
    printf("  worst: %d min from the published time, %d min from a place in whole degrees\n", worst, worst_rough);
    CHECK(worst <= 2);
    CHECK(worst_rough <= 8);
}

static void the_sun_can_stay_up_or_down_for_days() {
    CHECK(sun_day(69.6f, 19, at(2026, 6, 21, 11, 0)).kind == SunDay::Kind::AlwaysUp);
    CHECK(sun_day(69.6f, 19, at(2026, 12, 21, 11, 0)).kind == SunDay::Kind::AlwaysDown);
    for (float lat : {90.0f, -90.0f, 89.0f, 66.5f, 0.0f})
        for (float lon : {-180.0f, 0.0f, 180.0f})
            for (int64_t t = at(2026, 1, 1, 0, 0); t < at(2027, 1, 1, 0, 0); t += 86400 * 3 + 3607) {
                const SunDay d = sun_day(lat, lon, t);
                CHECK(std::isfinite(sun_at(lat, lon, t).height) && d.daylight_s >= 0 && d.daylight_s <= 86400 && std::llabs(d.noon - t) <= 43300);
                if (lat == 0) CHECK(std::abs(d.daylight_s - 43620) < 120);  // always about 12 hours
            }
    // Heights at solar noon are plain arithmetic: 90 - latitude + the sun's tilt.
    CHECK(std::fabs(sun_at(51.5f, -0.1f, at(2026, 6, 21, 12, 2)).height - 61.94f) < 0.1f);
    CHECK(std::fabs(sun_at(51.5f, -0.1f, at(2026, 12, 21, 11, 58)).height - 15.06f) < 0.1f);
}

// ---- The colours and the picture ----

static const std::vector<uint16_t> &art() {  // the clock page's sky, as sky_unpack() makes it
    static std::vector<uint16_t> all;
    if (!all.empty()) return all;
    for (size_t i = 0; i < sizeof sky_packed / 2 && all.size() < 480 * 640;) {
        const uint16_t word = sky_packed[i++], n = word & 0x7FFF;
        for (int k = 0; k < n; k++) all.push_back(word & 0x8000 ? all[all.size() - 4] : sky_packed[i + (size_t)k]);
        if (!(word & 0x8000)) i += n;
    }
    all.resize(480 * 640);
    all.erase(all.begin(), all.begin() + 480 * 320);
    return all;
}

static std::vector<uint16_t> paint(const SkyScene &s) {
    static SkyPainter p;
    if (!p.ready()) p.begin(art().data());
    p.set(s);
    std::vector<uint16_t> out(480 * 320);
    for (int y = 0; y < 320; y++) p.row(y, &out[(size_t)y * 480]);
    return out;
}
static SkyScene one(float height, float east = 0, Sky w = Sky::Clear) {
    SkyScene s;
    s.known = true;
    s.left.height = height; s.left.east = east; s.left.weather = w;
    s.right = s.left;
    return s;
}
static float light(uint16_t c) {
    auto f = [](float v) { return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * f((float)(c >> 11) / 31) + 0.7152f * f((float)(c >> 5 & 63) / 63) + 0.0722f * f((float)(c & 31) / 31);
}
static float contrast(float a, float b) { return (std::max(a, b) + 0.05f) / (std::min(a, b) + 0.05f); }

static void a_clear_night_is_the_painted_sky() {
    const std::vector<uint16_t> before = art();
    int different = 0;
    const auto night = paint(one(-30));
    for (size_t i = 0; i < night.size(); i++) different += night[i] != before[i];
    CHECK(different == 0);
    for (float h = -20; h < 90; h += 5) paint(one(h));
    CHECK(art() == before);  // it only ever reads the art
}

// Gold is the time, cream the date and pink the hint. Checks every dot behind them.
static void the_time_is_readable_over_every_sky() {
    const float gold = light(0xFF2C), cream = light(0xFF7A), pink = light(0xFC79);
    float worst_time = 99, worst_words = 99, worst_low = 99;
    auto check = [&](const SkyScene &s) {
        const auto px = paint(s);
        // The digits and AM/PM, then the words in the top corners and along the bottom.
        for (int y = 38; y < 134; y++) for (int x = 92; x < 384; x++) worst_time = std::min(worst_time, contrast(gold, light(px[(size_t)(y * 480 + x)])));
        for (int y = 8; y < 28; y++) for (int x = 10; x < 470; x++) worst_words = std::min(worst_words, contrast(x < 300 ? cream : pink, light(px[(size_t)(y * 480 + x)])));
        for (int y = 296; y < 314; y++) for (int x = 10; x < 470; x++) worst_low = std::min(worst_low, contrast(cream, light(px[(size_t)(y * 480 + x)])));
    };
    // No stars here: they are v2's own, and were already behind the words.
    for (float h : {-4.9f, -2.0f, 0.0f, 3.0f, 6.0f, 9.0f, 12.0f, 16.0f, 30.0f, 60.0f, 88.0f})
        for (float east : {-1.0f, 0.0f, 1.0f})
            for (Sky w : {Sky::Clear, Sky::Rain, Sky::Cloud}) {
                check(one(h, east, w));
                SkyScene s = one(h, east, w);
                s.split = true;
                s.right = one(16 - h, -east, Sky::Clear).left;
                if (s.right.height >= -5) check(s);
            }
    printf("  worst contrast: time %.1f, top %.1f, bottom %.1f to 1\n", worst_time, worst_words, worst_low);
    CHECK(worst_time >= 4.5f && worst_words >= 4.5f && worst_low >= 4.5f);
}

static void each_half_is_its_own_sky() {
    SkyScene s = one(-30);
    s.split = true;
    s.right = one(40).left;
    const auto both = paint(s), night = paint(one(-30)), day = paint(one(40));
    bool left = true, right = true;
    for (int y = 0; y < 320; y++)
        for (int x = 0; x < 480; x++) {
            const size_t i = (size_t)(y * 480 + x);
            const bool moon = x < 80 && y > 30 && y < 100;          // it moves to the dark side
            const bool sun = (x > 390 || x < 90) && y > 28 && y < 240;  // and the sun to the other
            if (x < 160 && !moon && !sun) left = left && both[i] == night[i];
            if (x >= 320 && !sun) right = right && both[i] == day[i];
        }
    CHECK(left && right);
    // Where they meet, no step from one dot to the next is a visible edge.
    float jump = 0;
    for (int x = 121; x < 359; x++) {
        float a = 0, b = 0;
        for (int y = 4; y < 36; y++) { a += light(both[(size_t)(y * 480 + x)]); b += light(both[(size_t)(y * 480 + x - 1)]); }
        jump = std::max(jump, std::fabs(a - b) / 32);
    }
    CHECK(jump < 0.02f);
}

// How many rows a minute's sun changes, all day. Each is about a tenth of a millisecond to send.
static void a_day_of_sky_costs_little_to_send() {
    std::vector<uint16_t> was;
    SkyScene last;
    long rows = 0, most = 0, repaints = 0;
    for (int64_t t = at(2026, 6, 21, 4, 0); t < at(2026, 6, 22, 4, 0); t += 60) {
        const SunAt n = sun_at(41, -74, t);
        const SkyScene s = one(n.height, n.east);
        if (s == last) continue;
        const auto now = paint(s);
        long changed = 0;
        if (!was.empty()) for (int y = 0; y < 320; y++) changed += memcmp(&now[(size_t)y * 480], &was[(size_t)y * 480], 960) != 0;
        rows += changed;
        most = std::max(most, changed);
        repaints++;
        was = now;
        last = s;
    }
    printf("  %ld repaints in a day, sending %.1f full screens in all, %ld rows at most\n", repaints, (double)rows / 320, most);
    CHECK(rows / 320 < 800 && most <= 320);
}

// ---- Between the clocks ----

static void each_clock_learns_the_others_rough_place() {
    Skies w; w.run(30 * SEC);
    CHECK(sk(*w.a).there_known(*w.a) && sk(*w.b).there_known(*w.b) && !sk(*w.a).same_sky());
    CHECK(w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
    CHECK(!sk(*w.a).scene(*w.a, false).split && sk(*w.a).scene(*w.a, true).split);
    // London's real place is 51.5085, -0.1257. Only 52 and 0 are kept here.
    std::string kept = w.pa.files["f-skies-state"];
    CHECK(kept.find(" 1 52 0 ") != std::string::npos && kept.find("515") == std::string::npos);
    const SkySide s = sk(*w.a).side(*w.a, true, w.a->utc());
    CHECK(std::fabs(s.height - sun_at(51.5085f, -0.1257f, w.a->utc()).height) < 1);
}

static void nothing_is_guessed_before_the_place_is_known() {
    World w; w.p.weather_works = false; w.p.place = NEW_YORK; w.b.begin(); w.run(5 * MIN);
    CHECK(!sk(w.b).scene(w.b, true).known && sk(w.b).line(w.b).empty());
    w.p.weather_works = true; w.run(6 * MIN);
    CHECK(sk(w.b).scene(w.b, true).known && !sk(w.b).scene(w.b, true).split);
    CHECK(sk(w.b).line(w.b).rfind("SUNSET 8:3", 0) == 0);  // 1 July

    World none; none.b.begin(); none.run(5 * MIN);  // a reply without coordinates
    CHECK(none.b.weather.has_now() && !sk(none.b).scene(none.b, true).known);
    World silly; silly.p.place = R"("lat":123,"lon":999)"; silly.b.begin(); silly.run(5 * MIN);
    CHECK(!sk(silly.b).scene(silly.b, true).known);
    World unknown; unknown.p.place = NEW_YORK; unknown.p.time_server_works = false; unknown.b.begin(); unknown.run(5 * MIN);
    CHECK(!sk(unknown.b).scene(unknown.b, true).known && sk(unknown.b).line(unknown.b).empty());
    unknown.p.time_server_works = true; unknown.run(6 * MIN);
    CHECK(sk(unknown.b).scene(unknown.b, true).known);
}

static void a_new_city_forgets_the_old_place_and_tells_the_other_clock() {
    Skies w; w.run(30 * SEC);
    w.pa.weather_works = false;
    w.a->set_setting("city", "Tokyo,JP");
    w.run(30 * SEC);
    CHECK(!sk(*w.a).scene(*w.a, true).known);  // not New York's sky under a new name
    w.power(true, false); w.run(30 * SEC);
    CHECK(!sk(*w.a).scene(*w.a, true).known);
    w.pa.weather_works = true; w.pa.place = R"("lat":35.69,"lon":139.69)";
    w.run(6 * MIN);
    CHECK(sk(*w.a).here_known(*w.a));
    CHECK(std::fabs(sk(*w.b).side(*w.b, true, w.b->utc()).height - sun_at(36, 140, w.b->utc()).height) < 0.01f);
}

static void not_sharing_takes_the_place_and_the_city_away() {
    Skies w; w.run(30 * SEC);
    CHECK(w.b->pal.theirs().city == "Testville");
    sk(*w.a).share(w.pa, *w.a, false);
    w.run(5 * SEC);
    CHECK(w.b->pal.theirs().city.empty());  // at once, not with the next status
    w.run(12 * MIN);
    CHECK(sk(*w.b).theirs() == TwoSkies::Theirs::Private && !sk(*w.b).scene(*w.b, true).split);
    CHECK(w.pb.files["f-skies-state"].find(" 2 0 0 ") != std::string::npos);
    CHECK(w.b->pal.theirs().city.empty() && w.b->pal.theirs().has_weather);
    CHECK(sk(*w.a).scene(*w.a, true).split);  // and still sees the other one
    w.power(true, true); w.run(1 * MIN);
    CHECK(!sk(*w.a).sharing() && !w.a->pal.share_city && sk(*w.b).theirs() == TwoSkies::Theirs::Private);
    sk(*w.a).share(w.pa, *w.a, true); w.run(1 * MIN);
    CHECK(sk(*w.b).there_known(*w.b));
}

static void never_shared_means_never_sent() {
    Pair w; w.pa.place = NEW_YORK; w.pb.place = LONDON;
    sk(*w.a).share(w.pa, *w.a, false);
    w.a->weather.restart(); w.b->weather.restart();
    w.run(12 * MIN);
    CHECK(sk(*w.a).here_known(*w.a) && sk(*w.b).theirs() == TwoSkies::Theirs::Private);
    CHECK(w.pb.files["f-skies-state"].find("41") == std::string::npos && w.b->pal.theirs().city.empty());
}

static void in_one_city_it_is_one_sky() {
    Skies w(12, JERSEY); w.run(30 * SEC);
    const SkyScene s = sk(*w.a).scene(*w.a, true);
    CHECK(sk(*w.a).same_sky() && !s.split && s.together && s.left.home && s.right.home);
    CHECK(sk(*w.a).line(*w.a).rfind("SUNSET", 0) == 0 && sk(*w.a).their_time(*w.a).empty());
    // Either side of the date line is close too.
    Skies far(12, R"("lat":-17,"lon":179.8)");
    far.pa.place = R"("lat":-17,"lon":-179.9)"; far.a->weather.restart();
    far.run(30 * SEC);
    CHECK(sk(*far.a).same_sky() && sk(*far.b).same_sky());
}

static void their_sun_keeps_moving_while_they_are_off_for_a_week() {
    Skies w; w.run(1 * MIN);
    CHECK(sk(*w.a).line(*w.a) == "TESTVILLE");
    const int64_t gone = w.a->utc();
    w.run(3 * HOUR, true, false);
    CHECK(sk(*w.a).line(*w.a) == "HEARD 3 HR AGO");
    CHECK(sk(*w.a).scene(*w.a, true).right.weather == Sky::Clear);
    for (int day = 0; day < 7; day++) {
        w.run(1 * DAY, true, false);
        if (day == 3) { w.pa.chip = w.pa.utc(); w.power(true, false); w.run(10 * SEC, true, false); }
        CHECK(sk(*w.a).scene(*w.a, true).split);
        CHECK(std::fabs(sk(*w.a).side(*w.a, true, w.a->utc()).height - sun_at(52, 0, w.a->utc()).height) < 0.01f);
    }
    CHECK(sk(*w.a).line(*w.a) == "HEARD 7 DAYS AGO" && w.a->utc() - gone > 7 * 86400);
    CHECK(w.a->pal.link.outbox().size() <= 1);
    w.run(2 * MIN);
    CHECK(sk(*w.a).line(*w.a) == "TESTVILLE");
}

static void it_waits_while_the_other_is_off_and_leaves_room_for_notes() {
    Skies w; w.run(30 * SEC);
    for (int i = 0; i < 100; i++) { sk(*w.a).share(w.pa, *w.a, i % 2); w.run(7 * SEC, true, false); }
    CHECK(w.a->pal.link.outbox().size() == 1 && w.a->pal.delivery(w.pa.ms).empty());
    CHECK(w.a->send_note("still room") && w.a->pal.delivery(w.pa.ms) == "1 ON THE WAY");
    sk(*w.a).share(w.pa, *w.a, false);
    w.run(5 * MIN);
    CHECK(sk(*w.b).theirs() == TwoSkies::Theirs::Private && w.read_b.size() == 1);
}

static void it_survives_power_cuts_and_a_bad_relay() {
    Skies w; w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
    for (int i = 0; i < 40; i++) {  // both change at once, with the power going at every sort of moment
        sk(*w.a).share(w.pa, *w.a, i % 2); sk(*w.b).share(w.pb, *w.b, i % 3);
        w.run(250 + i * 731 % 6000);
        w.power(i % 3 != 0, i % 3 != 1);
    }
    w.relay.lose = false; w.run(15 * MIN);
    CHECK(sk(*w.a).sharing() && sk(*w.b).there_known(*w.b));
    CHECK(!sk(*w.b).sharing() && sk(*w.a).theirs() == TwoSkies::Theirs::Private);
}

static void a_lost_place_is_asked_for_again() {
    Skies w; w.run(30 * SEC);
    w.pa.files.erase("f-skies-state");
    w.power(true, false); w.run(1 * MIN);
    CHECK(sk(*w.a).there_known(*w.a));
    // Neither knows anything: they must not ask each other for ever.
    Pair empty; empty.run(30 * SEC);
    const size_t said = empty.relay.seen.size();
    empty.run(2 * MIN);
    CHECK(empty.relay.seen.size() - said < 40 && empty.a->pal.link.outbox().empty() && empty.b->pal.link.outbox().empty());
}

static void a_full_disk_only_forgets() {
    Skies w; w.pb.saves_left = 40; w.run(30 * SEC); w.pb.saves_left = 0;
    w.run(5 * MIN);
    CHECK(sk(*w.b).here_known(*w.b));
    w.pb.saves_left = -1; w.run(12 * MIN);
    CHECK(sk(*w.a).there_known(*w.a) && sk(*w.b).there_known(*w.b));
    w.power(false, true); w.run(30 * SEC);
    CHECK(sk(*w.b).there_known(*w.b));
}

static void odd_messages_are_ignored() {
    Skies w; w.run(30 * SEC);
    TwoSkies &s = sk(*w.a);
    for (const char *m : {"", "hello", "1", "1 0", "1 0 1 400 0 0", "1 0 1 10 -999 0", "0 0 1 1 1 0", "1 0 7 1 1 0", "nan nan nan nan nan nan", "99999999999999 1 1 1 1 1"})
        s.hear(w.pa, *w.a, m, w.a->utc());
    CHECK(s.theirs() == TwoSkies::Theirs::Place && std::fabs(s.side(*w.a, true, w.a->utc()).height - sun_at(52, 0, w.a->utc()).height) < 0.01f);
    s.hear(w.pa, *w.a, "2 0 1 36 140 540 and more from a newer version", w.a->utc());
    CHECK(std::fabs(s.side(*w.a, true, w.a->utc()).height - sun_at(36, 140, w.a->utc()).height) < 0.01f);
    // A late message brings the place, but not an old time zone.
    s.hear(w.pa, *w.a, "1 0 1 52 0 -300", w.a->utc() - 9 * 86400);
    CHECK(s.offset_min(*w.a, true, w.a->utc()) == 540);
    // Damaged saved state starts afresh.
    w.pa.files["f-skies-state"] = "1 1 1 99999 5 1 900 900 0 0"; w.power(true, false); w.run(1 * MIN);
    CHECK(sk(*w.a).here_known(*w.a) && sk(*w.a).there_known(*w.a));
}

static void pairing_afresh_forgets_their_place() {
    Skies w; w.run(30 * SEC);
    const std::string code = w.a->pair_new();
    CHECK(sk(*w.a).theirs() == TwoSkies::Theirs::Unknown && !sk(*w.a).scene(*w.a, true).split && sk(*w.a).here_known(*w.a));
    CHECK(w.b->pair_with(code));
    w.run(1 * MIN);
    CHECK(sk(*w.a).there_known(*w.a) && sk(*w.b).there_known(*w.b));
    CHECK(w.a->pair_with(w.b->pair_new()));  // and a third time, with sharing off
}

static void sunset_and_midnight_and_time_zones() {
    World w; w.p.place = NEW_YORK; w.starts_at(2026, 12, 21, 7, 0); w.b.begin(); w.run(1 * MIN);
    CHECK(sk(w.b).line(w.b) == "SUNRISE 7:16 AM" || sk(w.b).line(w.b) == "SUNRISE 7:17 AM");
    w.run(1 * HOUR); CHECK(sk(w.b).line(w.b).rfind("SUNSET 4:3", 0) == 0);
    w.run(9 * HOUR); CHECK(sk(w.b).line(w.b).rfind("SUNRISE 7:1", 0) == 0);  // tomorrow's
    w.run(8 * HOUR); CHECK(sk(w.b).line(w.b).rfind("SUNRISE 7:1", 0) == 0);  // after midnight, today's
    const SunDay before = sk(w.b).day(w.b, false);
    w.b.set_setting("timezone", "CST6CDT,M3.2.0,M11.1.0"); w.run(1 * MIN);
    CHECK(sk(w.b).line(w.b).rfind("SUNRISE 6:1", 0) == 0 && sk(w.b).scene(w.b, true).known);
    CHECK(std::llabs(sk(w.b).day(w.b, false).rise - before.rise) < 120);  // the sun didn't move
}

static void waking_at_night_never_shows_a_bright_sky() {
    World w; w.p.place = R"("lat":69.65,"lon":18.96)"; w.p.texts["timezone"] = "CET-1CEST,M3.5.0,M10.5.0/3";
    w.starts_at(2026, 6, 21, 20, 0); w.b.begin(); w.run(1 * MIN);
    CHECK(sk(w.b).scene(w.b, false).left.sun && sk(w.b).scene(w.b, false).left.height > 0);
    CHECK(sk(w.b).line(w.b) == "SUN UP ALL DAY");
    w.run(5 * HOUR);
    CHECK(w.b.display() == DisplayMode::Night && w.b.brightness() == 4);
    w.b.touched(); w.run(1 * SEC);
    const SkyScene s = sk(w.b).scene(w.b, false);
    CHECK(!s.left.sun && s.left.height <= -8);
}

static void news_at_night_keeps_the_screen_dark() {
    Skies w(23); w.run(5 * MIN);
    CHECK(w.a->display() == DisplayMode::Night);
    for (int i = 0; i < 10; i++) {
        sk(*w.b).share(w.pb, *w.b, i % 2);
        w.run(20 * SEC);
        CHECK(w.a->display() == DisplayMode::Night && w.a->brightness() == 4 && w.a->pal.toast().empty());
    }
}

static void the_alarm_and_timer_ring_whatever_the_sky_does() {
    World w; w.starts_at(2026, 7, 1, 6, 55); w.p.place = NEW_YORK; w.b.begin();
    w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    w.b.timer.minutes = 2; w.b.timer.seconds = 0; w.run(5 * SEC); w.b.timer.start(w.p.ms);
    w.p.saves_left = 3; w.p.place = R"("lat":"broken","lon":[])";
    bool timer = false, alarm = false;
    for (int i = 0; i < 7 * 60 && !alarm; i++) {
        w.b.weather.restart();
        sk(w.b).share(w.p, w.b, i % 2);
        sk(w.b).scene(w.b, i % 3);
        w.run(1 * SEC);
        if (w.b.ringing() == Ringing::Timer) { timer = true; w.b.dismiss(); }
        alarm = w.b.ringing() == Ringing::Alarm;
    }
    CHECK(timer && alarm);
}

// ---- The feature layer ----

static void unknown_messages_do_not_block_the_rest() {
    Pair w; w.run(5 * SEC);
    w.a->pal.link.send(w.pa, Kind::App, "nobody\nhello", 0);
    w.a->pal.link.send(w.pa, Kind::App, "no line break", 0);
    w.a->pal.link.send(w.pa, (Kind)99, "from the future", 0);
    w.a->send_note("after them");
    w.run(30 * SEC);
    CHECK(w.read_b.size() == 1 && w.b->pal.link.inbox().empty() && w.a->pal.link.outbox().empty());
}

static void a_crash_loop_switches_features_off_but_not_the_clock() {
    World w; w.starts_at(2026, 7, 1, 6, 58);
    w.b.begin(); w.b.alarm.hour = 7; w.b.alarm.minute = 0; w.b.alarm.on = true; w.b.alarm_changed();
    w.run(5 * SEC); CHECK(!w.b.features.off());
    for (int i = 0; i < 6; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); CHECK(!b.features.off()); }  // only unplugged
    w.p.after_crash = true;
    for (int i = 0; i < 3; i++) { Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin(); }  // dies at once, three times
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    CHECK(b.features.off());
    for (int i = 0; i < 400 && b.ringing() == Ringing::No; i++) { w.p.ms += 500; b.tick(); }
    CHECK(b.ringing() == Ringing::Alarm);
    b.features.try_again(w.p, b); CHECK(!b.features.off());
    for (int i = 0; i < 200; i++) { w.p.ms += 500; b.tick(); }
    CHECK(w.p.loadInt("feat_starts", -1) == 0);
}

static void the_timer_survives_a_restart() {
    World w; w.b.begin(); w.run(10 * SEC);
    w.b.timer.minutes = 5; w.b.timer.seconds = 0; w.b.timer.start(w.p.ms); w.run(60 * SEC);
    w.p.chip = w.p.utc();  // the pretend chip doesn't count by itself
    Brain b(w.p, SCREEN_W, SCREEN_H, 160); b.begin();
    auto run = [&](int64_t ms) { for (int64_t t = 0; t < ms; t += 500) { w.p.ms += 500; b.tick(); } };
    run(10 * SEC); CHECK(b.timer.running());
    run(3 * MIN + 45 * SEC); CHECK(b.ringing() == Ringing::No);
    run(10 * SEC); CHECK(b.ringing() == Ringing::Timer);
    b.dismiss(); run(2 * SEC);
    w.p.chip = w.p.utc();
    Brain c(w.p, SCREEN_W, SCREEN_H, 160); c.begin();
    for (int i = 0; i < 60; i++) { w.p.ms += 500; c.tick(); }
    CHECK(!c.timer.running() && c.ringing() == Ringing::No);
}

std::vector<Test> two_skies_tests() {
    return {T(the_sun_matches_published_times),
            T(the_sun_can_stay_up_or_down_for_days),
            T(a_clear_night_is_the_painted_sky),
            T(the_time_is_readable_over_every_sky),
            T(each_half_is_its_own_sky),
            T(a_day_of_sky_costs_little_to_send),
            T(each_clock_learns_the_others_rough_place),
            T(nothing_is_guessed_before_the_place_is_known),
            T(a_new_city_forgets_the_old_place_and_tells_the_other_clock),
            T(not_sharing_takes_the_place_and_the_city_away),
            T(never_shared_means_never_sent),
            T(in_one_city_it_is_one_sky),
            T(their_sun_keeps_moving_while_they_are_off_for_a_week),
            T(it_waits_while_the_other_is_off_and_leaves_room_for_notes),
            T(it_survives_power_cuts_and_a_bad_relay),
            T(a_lost_place_is_asked_for_again),
            T(a_full_disk_only_forgets),
            T(odd_messages_are_ignored),
            T(pairing_afresh_forgets_their_place),
            T(sunset_and_midnight_and_time_zones),
            T(waking_at_night_never_shows_a_bright_sky),
            T(news_at_night_keeps_the_screen_dark),
            T(the_alarm_and_timer_ring_whatever_the_sky_does),
            T(unknown_messages_do_not_block_the_rest),
            T(a_crash_loop_switches_features_off_but_not_the_clock),
            T(the_timer_survives_a_restart)};
}
