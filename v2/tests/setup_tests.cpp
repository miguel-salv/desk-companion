// Setting the clock up from a phone.
#include "check.h"

// A clock being set up, and a phone that asks it things.
struct Phone : World {
    explicit Phone(bool configured = false) : World(configured) { b.begin(); run(1 * SEC); }
    WebReply ask(const std::string &method, const std::string &path, const std::string &body = "",
                 bool ours = true, const std::string &host = "192.168.4.1") {
        p.reply = {};
        p.requests.push_back({method, path, host, body, ours});
        run(500);
        return p.reply;
    }
    std::string state() { return ask("GET", "/api/state").body; }
    std::string save(const std::string &body) { return ask("POST", "/api/save", body).body; }
    bool state_has(const char *part) { return state().find(part) != std::string::npos; }
};
static bool ok(const std::string &reply) { return reply == "{\"ok\":true}"; }
static bool about(const std::string &reply, const char *field) {
    return reply.find("\"ok\":false") != std::string::npos && reply.find("\"field\":\"" + std::string(field) + "\"") != std::string::npos;
}

static const char *const ALL = R"({"wifi":"home","password":"longenough","city":"Oslo,NO","zone":"Europe/Oslo",)"
                               R"("timezone":"CET-1CEST,M3.5.0,M10.5.0/3","key":"k123","relay":"192.168.1.5:7707"})";

static void a_new_clock_offers_setup_until_it_is_done() {
    Phone w;
    CHECK(w.b.setup.is_open() && w.p.setup_open && w.b.setup.ready());
    CHECK(w.b.setup.password().size() >= 8 && w.b.setup.network().size() <= 32);
    w.run(3 * HOUR); CHECK(w.b.setup.is_open());
    CHECK(w.b.display() != DisplayMode::Awake);  // but the screen may dim
    CHECK(w.p.wifi_attempts == 0);

    Phone done(true);
    CHECK(!done.b.setup.is_open() && !done.p.setup_open);
}

static void setup_from_nothing_to_running() {
    Phone w; w.p.right_name = "home"; w.p.right_password = "longenough";
    CHECK(w.state_has(R"("networks":[{"name":"home","bars":4,"locked":true},{"name":"cafe","bars":2,"locked":false}])"));
    CHECK(ok(w.save(ALL)));
    w.run(5 * SEC);
    CHECK(w.b.setup.join(w.b) == Setup::Join::Joined && w.b.clock.known() && w.b.weather.has_now());
    CHECK(w.state_has("\"join\":\"joined\"") && w.state_has("\"weather\":\"\""));
    CHECK(ok(w.ask("POST", "/api/close").body));
    w.run(2 * SEC);
    CHECK(!w.b.setup.is_open() && !w.p.setup_open && w.b.wifi.online());

    World again(false); again.p.texts = w.p.texts; again.b.begin(); again.run(5 * SEC);  // after a power cut
    CHECK(!again.b.setup.is_open() && again.b.settings().city == "Oslo,NO" && again.b.settings().zone == "Europe/Oslo");
}

static void wrong_wifi_is_explained_and_can_be_corrected() {
    Phone w; w.p.right_name = "home"; w.p.right_password = "longenough";
    CHECK(ok(w.save(R"({"wifi":"home","password":"notthisone"})")));
    CHECK(w.state_has("\"join\":\"joining\""));
    w.run(10 * SEC);
    CHECK(w.b.setup.join(w.b) == Setup::Join::WrongPassword);
    const int tries = w.p.wifi_attempts;
    for (int i = 0; i < 20; i++) w.state(), w.run(10 * SEC);
    CHECK(w.p.wifi_attempts == tries);  // trying on its own would throw the phone off
    CHECK(ok(w.save(R"({"wifi":"hoem","password":"longenough"})")));
    w.run(10 * SEC); CHECK(w.b.setup.join(w.b) == Setup::Join::NotFound);
    CHECK(ok(w.save(R"({"wifi":"home","password":"longenough"})")));
    w.run(10 * SEC); CHECK(w.b.setup.join(w.b) == Setup::Join::Joined);

    w.p.wifi_exists = false; w.run(1 * SEC); w.p.wifi_exists = true;  // a blip while the page is still open
    w.run(5 * SEC); CHECK(w.b.wifi.online());
}

static void secrets_never_go_back_to_the_phone() {
    Phone w; w.save(ALL); w.run(5 * SEC);
    const std::string s = w.state();
    CHECK(s.find("longenough") == std::string::npos && s.find("k123") == std::string::npos);
    CHECK(s.find("\"has_password\":true") != std::string::npos && s.find("\"has_key\":true") != std::string::npos);
}

static void boxes_left_alone_keep_what_was_saved() {
    Phone w; w.save(ALL); w.run(5 * SEC);
    CHECK(ok(w.save(R"({"wifi":"home","city":"Bergen,NO"})")));
    CHECK(w.b.settings().password == "longenough" && w.b.settings().weather_key == "k123" && w.b.settings().city == "Bergen,NO");
    CHECK(ok(w.save(R"({"wifi":"cafe"})")));
    CHECK(w.b.settings().password.empty());  // one network's password is no use on another
}

static void one_mistake_changes_nothing() {
    Phone w; w.save(ALL); w.run(5 * SEC);
    CHECK(about(w.save(R"({"city":"Rome,IT","password":"short"})"), "password"));
    CHECK(about(w.save(R"({"city":"Rome,IT","timezone":"nonsense"})"), "zone"));
    CHECK(about(w.save(R"({"city":"Rome,IT","relay":"example.com:1"})"), "relay"));
    CHECK(about(w.save(R"({"city":"Rome,IT","pair":"ABCD-EFGH"})"), "pair"));
    CHECK(about(w.save("{\"city\":\"Rome\\nIT\"}"), ""));
    CHECK(about(w.save("{oops"), "") && about(w.save("[]"), ""));
    CHECK(w.b.settings().city == "Oslo,NO" && w.b.settings().password == "longenough" && !w.b.pal.link.pairing().ready());
    CHECK(relay_looks_valid("") && relay_looks_valid("10.0.0.2:7707") && !relay_looks_valid("10.0.0.2") &&
          !relay_looks_valid("10.0.0.256:7707") && !relay_looks_valid("10.0.0.2:7707x") && !relay_looks_valid("10.0.0.2:0"));
}

static void two_clocks_pair_from_their_pages() {
    Phone a, b;
    CHECK(ok(a.ask("POST", "/api/new-code").body));
    const std::string code = a.b.pal.link.pairing().code();
    CHECK(code.size() > 28 && a.state_has(code.c_str()));
    CHECK(about(a.save("{\"pair\":\"" + code + "\"}"), "pair"));  // its own code
    CHECK(a.b.pal.link.pairing().first());
    CHECK(ok(b.save("{\"pair\":\" " + code + " \"}")));
    CHECK(b.b.pal.link.pairing().my_box() == a.b.pal.link.pairing().their_box());
    CHECK(!b.state_has("\"code\"") && b.state_has("\"paired\":true"));
    CHECK(b.p.wifi_attempts == 0 && b.b.setup.join(b.b) == Setup::Join::NotTried);  // can be paired before it has Wi-Fi
}

static void phones_are_led_to_the_page() {
    Phone w;
    const WebReply r = w.ask("GET", "/hotspot-detect.html", "", false, "captive.apple.com");
    CHECK(r.status == 302 && r.location == "http://192.168.4.1/");
    const WebReply page = w.ask("GET", "/", "", false);
    CHECK(page.status == 200 && page.file_size > 1000 && page.file[0] == 0x1f && page.file[1] == 0x8b);
    CHECK(w.ask("GET", "/favicon.ico", "", false).status == 404);
}

static void other_web_pages_cannot_change_anything() {
    Phone w;
    CHECK(w.ask("POST", "/api/save", ALL, false).status == 404);
    CHECK(w.ask("POST", "/api/save", ALL, true, "evil.example").status == 302);
    CHECK(w.ask("GET", "/api/state", "", false).status == 404);
    CHECK(w.b.settings().ssid.empty());
}

static void setup_reopened_and_forgotten_closes_itself() {
    Phone w(true); w.run(10 * SEC);
    w.b.open_setup(); w.run(1 * SEC);
    CHECK(w.b.setup.is_open() && w.b.wifi.online());  // stays connected meanwhile
    for (int i = 0; i < 60; i++) w.state(), w.run(10 * SEC);
    CHECK(w.b.setup.is_open() && w.b.display() == DisplayMode::Awake);  // somebody is using it
    w.run(6 * MIN); CHECK(!w.b.setup.is_open());

    w.p.wifi_exists = false; w.run(1 * MIN);  // moved house
    w.b.open_setup();
    const int tries = w.p.wifi_attempts;
    w.run(4 * MIN); CHECK(w.p.wifi_attempts == tries);
    w.p.wifi_exists = true;
    w.run(2 * MIN); CHECK(!w.b.setup.is_open() && w.b.wifi.online());
}

static void setup_can_be_put_off() {
    Phone w;
    w.b.close_setup(); w.run(1 * HOUR);
    CHECK(!w.b.setup.is_open() && w.b.clock_status() == "WI-FI NOT SET");
}

static void alarms_still_ring_during_setup() {
    Phone w(true); w.run(10 * SEC);
    w.b.timer.minutes = 0; w.b.timer.seconds = 5; w.b.timer.start(w.b.now());
    w.b.open_setup(); w.run(10 * SEC);
    CHECK(w.b.ringing() == Ringing::Timer && w.b.setup.is_open());
}

static void setup_that_cannot_start_says_so() {
    World w(false); w.p.setup_works = false; w.b.begin(); w.run(1 * SEC);
    CHECK(w.b.setup.failed() && !w.b.setup.ready());
}

static void erasing_leaves_a_new_clock() {
    Phone w; w.save(ALL); w.ask("POST", "/api/new-code"); w.b.alarm.hour = 5; w.b.alarm_changed(); w.run(5 * SEC);
    CHECK(!w.p.files.empty() || !w.p.texts.empty());
    w.b.erase_everything(); CHECK(w.p.erased);
    World next(false); next.p.texts = w.p.texts; next.p.files = w.p.files; next.p.ints = w.p.ints;
    next.b.begin(); next.run(1 * SEC);
    CHECK(next.b.setup.is_open() && !next.b.pal.link.pairing().ready() && next.b.alarm.hour == 7);
}

std::vector<Test> setup_tests() {
    return {
        T(a_new_clock_offers_setup_until_it_is_done), T(setup_from_nothing_to_running),
        T(wrong_wifi_is_explained_and_can_be_corrected), T(secrets_never_go_back_to_the_phone),
        T(boxes_left_alone_keep_what_was_saved), T(one_mistake_changes_nothing),
        T(two_clocks_pair_from_their_pages), T(phones_are_led_to_the_page),
        T(other_web_pages_cannot_change_anything), T(setup_reopened_and_forgotten_closes_itself),
        T(setup_can_be_put_off), T(alarms_still_ring_during_setup),
        T(setup_that_cannot_start_says_so), T(erasing_leaves_a_new_clock),
    };
}
