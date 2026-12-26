// Tests for the two clocks talking to each other.
#include "pair.h"
#include "core/doodle.h"

static void cipher_matches_the_published_example() {
    // RFC 8439, section 2.8.2
    Key key;
    for (int i = 0; i < 32; i++) key[i] = (uint8_t)(0x80 + i);
    const Nonce nonce = {7, 0, 0, 0, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47};
    const char ad[] = "\x50\x51\x52\x53\xc0\xc1\xc2\xc3\xc4\xc5\xc6\xc7";
    const std::string text = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
    const std::string sealed = cipher_seal(key, nonce, text, std::string(ad, 12));
    CHECK(sealed.substr(0, 4) == "\xd3\x1a\x8d\x34");
    CHECK(sealed.substr(sealed.size() - 16, 4) == "\x1a\xe1\x0b\x59");
    std::string back;
    CHECK(cipher_open(key, nonce, sealed, std::string(ad, 12), back) && back == text);
}

static void pairing_codes_catch_typos() {
    FakePlatform p;
    const std::string code = Pairing::make_code(p);
    CHECK(code.size() == 34 && code != Pairing::make_code(p));
    Pairing a, b, c;
    CHECK(a.set(code, true) && b.set(code, false));
    CHECK(a.my_box() == b.their_box() && a.their_box() == b.my_box() && a.my_box() != a.their_box());
    std::string sloppy;
    for (char ch : code) if (ch != '-') sloppy += (char)tolower(ch);
    CHECK(c.set(sloppy, false) && c.my_box() == b.my_box());
    int caught = 0;
    for (size_t i = 0; i < code.size(); i++) {
        if (code[i] == '-') continue;
        std::string typo = code;
        typo[i] = typo[i] == '7' ? '8' : '7';
        caught += !Pairing().set(typo, false);
    }
    CHECK(caught >= 27);
    CHECK(!c.set("", false) && !c.set("HELLO", false));
}

static void sealed_messages_cannot_be_read_changed_or_swapped() {
    FakePlatform p;
    const std::string code = Pairing::make_code(p);
    Pairing a, b, stranger;
    a.set(code, true); b.set(code, false); stranger.set(Pairing::make_code(p), false);
    const std::string sealed = a.seal(p, "m1", "secret");
    std::string text;
    CHECK(b.open("m1", sealed, text) && text == "secret");
    CHECK(a.seal(p, "m1", "secret") != sealed);     // looks different every time
    CHECK(!b.open("m2", sealed, text));             // can't pass as another message
    CHECK(!a.open("m1", sealed, text));             // can't be bounced back to its sender
    CHECK(!stranger.open("m1", sealed, text));
    for (size_t i = 0; i < sealed.size() - 1; i++) {
        std::string bad = sealed;
        bad[i] = bad[i] == 'A' ? 'B' : 'A';
        CHECK(!b.open("m1", bad, text));
    }
}

static void a_note_arrives_and_is_confirmed() {
    Pair w; w.run(15 * SEC);
    w.a->send_note("hello there");
    CHECK(w.a->pal.link.outbox().size() == 1);
    w.run(5 * SEC);
    CHECK(w.read_b == std::vector<std::string>{"hello there"});
    CHECK(w.a->pal.link.outbox().empty() && w.a->pal.delivery(w.pa.ms) == "DELIVERED");
    CHECK(w.pa.files.size() == 2 && w.pb.files.size() == 2);  // nothing left but the counters
}

static void the_relay_never_sees_the_words() {
    Pair w; w.run(5 * SEC); w.a->send_note("MEET AT NOON"); w.run(15 * SEC);
    CHECK(w.read_b.size() == 1);
    for (const std::string &line : w.relay.seen) {
        CHECK(line.find("NOON") == std::string::npos && line.find("Test Ville") == std::string::npos);
        CHECK(line.find(w.a->pal.link.pairing().code().substr(0, 9)) == std::string::npos);
    }
}

static void messages_wait_while_the_other_clock_is_off() {
    Pair w; w.run(5 * SEC);
    for (const std::string &n : w.numbers(1, 6)) w.a->send_note(n);
    w.run(1 * HOUR, true, false);
    CHECK(w.a->pal.link.outbox().size() == 6);
    w.power(false, true);
    w.run(3 * MIN);
    CHECK(w.read_b == w.numbers(1, 6));
}

static void they_arrive_even_if_the_two_are_never_on_together() {
    Pair w; w.run(5 * SEC);
    w.a->send_note("note 1"); w.run(5 * SEC, true, false);
    w.run(2 * MIN, false, true);  // the sender is off now
    CHECK(w.read_b == w.numbers(1, 1));
    w.power(true, false); w.run(1 * MIN);
    CHECK(w.a->pal.link.outbox().empty() && w.read_b.size() == 1);
}

static void messages_survive_a_power_cut_before_sending() {
    Pair w; w.pa.wifi_exists = false; w.run(1 * MIN);
    w.a->send_note("note 1"); w.a->send_note("note 2");
    w.power(true, false);
    CHECK(w.a->pal.link.outbox().size() == 2);
    w.pa.wifi_exists = true; w.run(3 * MIN);
    CHECK(w.read_b == w.numbers(1, 2));
}

static void unread_messages_survive_a_power_cut() {
    Pair w; w.run(5 * SEC); w.a->send_note("note 1");
    w.run(20 * SEC, true, true, false);
    CHECK(w.b->pal.reading() && w.a->pal.link.outbox().empty());  // delivered, on screen, not closed
    w.power(false, true); w.run(1 * MIN);
    CHECK(w.read_b == w.numbers(1, 1));
    w.power(false, true); w.run(1 * MIN);
    CHECK(w.read_b.size() == 1);  // closed, so it doesn't come back
}

static void messages_survive_a_relay_restart() {
    for (bool forget : {false, true}) {
        Pair w; w.run(5 * SEC);
        w.a->send_note("note 1"); w.run(2 * SEC, true, false);
        w.relay.up = false; w.relay.restart(forget); w.run(10 * MIN);
        w.a->send_note("note 2");
        w.relay.up = true; w.run(3 * MIN);
        CHECK(w.read_b == w.numbers(1, 2) && w.a->pal.link.outbox().empty());
    }
}

static void repeats_and_shuffling_change_nothing() {
    Pair w; w.relay.repeat = w.relay.shuffle = true; w.run(5 * SEC);
    for (const std::string &n : w.numbers(1, 15)) w.a->send_note(n);
    w.run(10 * MIN);
    CHECK(w.read_b == w.numbers(1, 15) && w.a->pal.link.outbox().empty());
}

// Set SEEDS=200 to try many more kinds of bad luck.
static void everything_going_wrong_at_once() {
    for (uint32_t seed = 1; seed <= (uint32_t)(getenv("SEEDS") ? atoi(getenv("SEEDS")) : 10); seed++) {
        Pair w;
        w.relay.seed = seed;
        w.relay.lose = w.relay.repeat = w.relay.shuffle = true;
        for (int i = 1; i <= 24; i++) {
            CHECK(w.a->send_note("note " + std::to_string(i)));
            CHECK(w.b->send_note("note " + std::to_string(i)));
            w.run(90 * SEC);
            switch (w.relay.dice(5)) {
                case 0: w.relay.restart(w.relay.dice(2)); break;
                case 1: w.power(true, false); break;
                case 2: w.power(false, true); break;
                default: break;
            }
        }
        w.relay.lose = false;
        w.run(30 * MIN);
        CHECK(w.read_a == w.numbers(1, 24) && w.read_b == w.numbers(1, 24));
        CHECK(w.a->pal.link.outbox().empty() && w.b->pal.link.outbox().empty());
    }
}

static void too_many_at_once_wait_their_turn() {
    Pair w; w.run(5 * SEC); w.pa.wifi_exists = false; w.run(5 * SEC);
    for (int i = 1; i <= 20; i++) CHECK(w.a->send_note("note " + std::to_string(i)));
    CHECK(!w.a->send_note("one more") && w.a->pal.delivery(w.pa.ms) == "TOO MANY WAITING");
    w.pa.wifi_exists = true;
    w.run(5 * MIN, true, true, false);  // nobody is reading, so the other clock fills up
    CHECK(w.b->pal.unread() == 20 && w.a->pal.link.outbox().empty());
    for (int i = 21; i <= 25; i++) CHECK(w.a->send_note("note " + std::to_string(i)));
    w.run(5 * MIN, true, true, false);
    CHECK(w.b->pal.unread() == 20 && w.a->pal.link.outbox().size() == 5);  // the sender still shows them waiting
    w.run(15 * MIN);
    CHECK(w.read_b == w.numbers(1, 25) && w.a->pal.link.outbox().empty());
}

static void a_full_disk_is_never_silent() {
    Pair w; w.run(5 * SEC);
    w.pa.storage_works = false;
    CHECK(!w.a->send_note("note 1") && w.a->pal.delivery(w.pa.ms) == "COULD NOT SAVE IT");
    w.pa.storage_works = true;
    w.pb.storage_works = false;
    CHECK(w.a->send_note("note 1"));
    w.run(1 * MIN);
    CHECK(w.read_b.empty() && w.a->pal.link.outbox().size() == 1);  // not confirmed, because not saved
    w.pb.storage_works = true; w.run(11 * MIN);
    CHECK(w.read_b == w.numbers(1, 1));
    // A saved message that goes missing is owned up to, and the rest still arrive.
    w.pa.wifi_exists = false; w.run(1 * SEC);
    w.a->send_note("note 2"); w.a->send_note("note 3");
    w.pa.files.erase("out2");
    w.power(true, false); w.pa.wifi_exists = true; w.run(3 * MIN);
    CHECK((w.read_b == std::vector<std::string>{"note 1", "", "note 3"}));
}

static void strangers_are_ignored() {
    Pair w; w.run(5 * SEC);
    const std::string box = w.a->pal.link.pairing().their_box();
    w.relay.boxes[box]["m1"] = {++w.relay.ids, "bm90IGEgcmVhbCBtZXNzYWdlIGF0IGFsbCBidXQgbG9uZw"};
    w.relay.boxes[box]["r"] = {++w.relay.ids, "junk"};
    w.relay.boxes[box]["zz"] = {++w.relay.ids, ""};
    w.run(1 * MIN); CHECK(w.read_b.empty());
    w.a->send_note("note 1"); w.run(1 * MIN); CHECK(w.read_b == w.numbers(1, 1));
}

static void hi_shows_once_and_does_not_pile_up() {
    Pair w; w.run(15 * SEC);
    w.a->say_hi(); w.run(3 * SEC);
    CHECK(w.b->pal.toast() == "HI!" && w.b->display() == DisplayMode::Awake);
    w.run(1 * MIN); CHECK(w.hi_b == 1 && w.b->pal.toast().empty());
    w.pb.wifi_exists = false; w.run(1 * MIN);
    for (int i = 0; i < 30; i++) w.a->say_hi();
    CHECK(w.a->pal.link.outbox().size() == 1);
    w.run(20 * MIN); w.pb.wifi_exists = true; w.run(3 * MIN);
    CHECK(w.hi_b == 2);
}

static void nights_are_quiet_and_mornings_catch_up() {
    Pair w(20); w.run(55 * MIN);
    CHECK(!w.b->quiet());
    w.run(10 * MIN);  // now past 9 PM
    CHECK(w.b->quiet());
    const unsigned chimes = w.b->pal.chimes();
    w.a->say_hi(); w.a->send_note("sleep well");
    w.run(9 * HOUR);
    CHECK(w.a->pal.link.outbox().empty());  // it arrived...
    CHECK(w.b->pal.unread() == 1 && w.b->pal.chimes() == chimes && w.b->display() == DisplayMode::Night);  // ...silently
    w.run(90 * MIN);  // past 7 AM
    CHECK(w.hi_b == 1 && w.read_b == std::vector<std::string>{"sleep well"} && w.b->pal.chimes() == chimes + 2);
}

static void unread_notes_can_be_opened_at_night() {
    Pair w(23); w.run(10 * SEC); w.a->send_note("note 1"); w.run(30 * SEC);
    CHECK(w.read_b.empty() && w.b->pal.unread() == 1);
    w.b->touched(); w.b->pal.read_next(); w.run(1 * SEC);
    CHECK(w.read_b == w.numbers(1, 1));
}

static void nothing_opens_over_the_alarm_a_game_or_a_draft() {
    Pair w; w.run(15 * SEC);
    w.b->pal.composing = true; w.a->send_note("note 1"); w.run(1 * MIN); CHECK(w.read_b.empty());
    w.b->pal.composing = false;
    w.b->timer.start(w.b->now()); w.run(10 * SEC);
    CHECK(w.b->ringing() == Ringing::Timer);
    w.a->send_note("note 2"); w.a->say_hi(); w.run(1 * MIN);
    CHECK(w.hi_b == 0 && w.read_b.size() == 1);  // note 1 opened before the timer went off
    w.b->dismiss(); w.run(1 * MIN);
    CHECK(w.hi_b == 1 && w.read_b == w.numbers(1, 2));
}

static void news_waits_until_a_note_is_closed() {
    Pair w; w.run(15 * SEC); w.a->send_note("note 1"); w.run(5 * SEC, true, true, false);
    CHECK(w.b->pal.reading());
    for (int i = 0; i < 3; i++) { w.a->say_hi(); w.run(15 * SEC, true, true, false); }
    CHECK(w.hi_b == 0 && w.b->pal.link.inbox().size() == 4);
    w.b->close_note(); w.run(1 * SEC);
    CHECK(w.b->pal.toast() == "HI! X3");
    w.run(1 * MIN); CHECK(w.hi_b == 1 && w.b->pal.link.inbox().empty());
}

static void kirby_visits_and_comes_home() {
    Pair w; w.run(15 * SEC);
    CHECK(w.a->send_kirby() && w.a->pal.kirby_away() && !w.a->send_kirby());
    w.run(5 * SEC); CHECK(w.b->pal.visitor() && w.b->pal.toast() == "KIRBY IS HERE");
    w.run(9 * MIN); CHECK(w.b->pal.visitor() && w.a->pal.kirby_away());
    w.run(2 * MIN); CHECK(!w.b->pal.visitor() && !w.a->pal.kirby_away());
    w.a->send_kirby(); w.run(1 * MIN); w.b->send_visitor_home(); w.run(10 * SEC);
    CHECK(!w.b->pal.visitor() && !w.a->pal.kirby_away());
}

static void kirby_is_never_lost_or_in_two_places() {
    Pair w; w.run(15 * SEC); w.pb.wifi_exists = false; w.run(1 * SEC);
    w.a->send_kirby(); w.run(31 * MIN);
    CHECK(!w.a->pal.kirby_away());  // nobody answered, so he came back
    w.run(2 * HOUR); w.pb.wifi_exists = true; w.run(65 * SEC);
    CHECK(!w.b->pal.visitor());
    w.run(1 * MIN); CHECK(w.b->pal.unread() == 0 && w.a->pal.link.outbox().empty());
    w.a->send_kirby(); w.power(true, false); CHECK(!w.a->pal.kirby_away());
}

static void their_time_and_weather_are_shared() {
    Pair w; w.pa.texts["timezone"] = "MST7"; w.power(true, false); w.run(1 * MIN);
    const TheirStatus &s = w.b->pal.theirs();
    CHECK(s.utc_offset_min == -7 * 60 && s.has_weather && s.temp_f == 72 && s.city == "Test Ville" && s.sky == Sky::Clear);
    CHECK(w.b->pal.presence(w.b->utc()) == "HERE NOW");
    w.pa.temp = 90; w.run(21 * MIN); CHECK(w.b->pal.theirs().temp_f == 90);
    w.pa.wifi_exists = false; w.run(3 * HOUR);
    CHECK(w.b->pal.presence(w.b->utc()) == "SEEN 3 HR AGO");
    CHECK(w.a->pal.presence(w.a->utc()) == "NO LINK");
}

static void a_clock_on_its_own_still_works() {
    Pair w; w.relay.up = false; w.b->pal.link.unpair(w.pb);
    w.b->alarm.hour = 12; w.b->alarm.minute = 30; w.b->alarm.on = true; w.run(5 * SEC); w.b->alarm_changed();
    w.run(31 * MIN);
    CHECK(w.b->ringing() == Ringing::Alarm && w.b->pal.presence(w.b->utc()) == "NOT PAIRED");
    CHECK(!w.b->send_note("x") && w.b->pal.delivery(w.pb.ms) == "NOT PAIRED");
}

static void pairing_again_starts_afresh() {
    Pair w; w.run(5 * SEC); w.a->send_note("note 1"); w.run(1 * MIN);
    CHECK(w.b->pair_with(w.a->pal.link.pairing().code()));  // the same code changes nothing
    w.a->send_note("note 2"); w.run(1 * MIN);
    w.b->pair_with(w.a->pair_new());
    w.a->send_note("note 3"); w.b->send_note("note 1"); w.run(1 * MIN);
    CHECK(w.read_b == w.numbers(1, 3) && w.read_a == w.numbers(1, 1));
    CHECK(w.b->pal.presence(w.b->utc()) == "HERE NOW");
}

static void doodles_survive_the_trip() {
    Doodle d;
    for (int s = 0; s < 6; s++) {
        d.start(s % Doodle::COLOURS, s * 90, 267);
        for (int i = 1; i < 400; i++) d.extend(s * 90 + i * 7 % 480, 267 - i * 5 % 268);
    }
    CHECK(d.full() && d.encode().size() <= Link::MAX_BODY);
    Pair w; w.run(5 * SEC); CHECK(w.a->send_doodle(d.encode())); w.run(1 * MIN);
    Doodle back;
    CHECK(w.read_b.size() == 1 && back.decode(w.read_b[0]) && back.encode() == d.encode());
    const std::string good = d.encode();
    for (size_t cut : {1, 2, 4, 100}) CHECK(!back.decode(good.substr(0, good.size() - cut)));
    CHECK(!back.decode("") && !back.decode(std::string(50, '\xff')) && back.encode() == good);
}

std::vector<Test> link_tests() {
    return {
        T(cipher_matches_the_published_example), T(pairing_codes_catch_typos),
        T(sealed_messages_cannot_be_read_changed_or_swapped), T(the_relay_never_sees_the_words),
        T(a_note_arrives_and_is_confirmed), T(messages_wait_while_the_other_clock_is_off),
        T(they_arrive_even_if_the_two_are_never_on_together), T(messages_survive_a_power_cut_before_sending),
        T(unread_messages_survive_a_power_cut), T(messages_survive_a_relay_restart),
        T(repeats_and_shuffling_change_nothing), T(everything_going_wrong_at_once),
        T(too_many_at_once_wait_their_turn), T(a_full_disk_is_never_silent), T(strangers_are_ignored),
        T(hi_shows_once_and_does_not_pile_up), T(nights_are_quiet_and_mornings_catch_up),
        T(unread_notes_can_be_opened_at_night), T(nothing_opens_over_the_alarm_a_game_or_a_draft),
        T(news_waits_until_a_note_is_closed), T(kirby_visits_and_comes_home), T(kirby_is_never_lost_or_in_two_places),
        T(their_time_and_weather_are_shared), T(a_clock_on_its_own_still_works),
        T(pairing_again_starts_afresh), T(doodles_survive_the_trip),
    };
}
