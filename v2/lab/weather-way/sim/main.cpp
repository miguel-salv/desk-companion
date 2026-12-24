// Runs the clock in a window on the Mac. See README.md.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <lvgl.h>
#include <unistd.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <sstream>
#include <string>
#include <vector>
#include "audio/sound.h"
#include "core/brain.h"
#include "esp_timer.h"
#include "screen.h"
#include "sim_platform.h"
#include "ui/more.h"
#include "ui/ui.h"
#include "ui/widgets.h"

static constexpr int PANEL_H = 174, GAP = 8, LOOP_MS = 5;

static SimPlatform world;
static Brain *brain;
static bool scripted = false;
static int64_t script_ms = 0;

// In a script, time is counted in steps so that every run is identical.
int64_t esp_timer_get_time(void) {
    return scripted ? script_ms * 1000 : (int64_t)(SDL_GetPerformanceCounter() * 1e6 / SDL_GetPerformanceFrequency());
}

// ---- The two LVGL displays: the clock, and the control panel under it ----

struct Screen {
    int w, h;
    std::vector<lv_color_t> pixels;
    lv_disp_draw_buf_t buffer;
    lv_disp_drv_t driver;
    lv_disp_t *disp = nullptr;
    SDL_Texture *texture = nullptr;
    bool dirty = true;
    long redraws = 0, rows_sent = 0, bands = 0;  // how hard the board would have to work

    void open(int width, int height) {
        w = width; h = height;
        pixels.resize(w * h);
        lv_disp_draw_buf_init(&buffer, pixels.data(), pixels.data(), w * h);
        lv_disp_drv_init(&driver);
        driver.hor_res = w;
        driver.ver_res = h;
        driver.draw_buf = &buffer;
        driver.direct_mode = 1;
        driver.user_data = this;
        driver.flush_cb = [](lv_disp_drv_t *d, const lv_area_t *, lv_color_t *) {
            Screen &s = *(Screen *)d->user_data;
            s.dirty = true;
            if (lv_disp_flush_is_last(d)) {
                s.redraws++;
                ui_drawn_rows([](void *to, int first, int last) {
                    ((Screen *)to)->rows_sent += last - first + 1;
                    ((Screen *)to)->bands++;
                }, &s);
            }
            lv_disp_flush_ready(d);
        };
        disp = lv_disp_drv_register(&driver);
    }
};
static Screen clock_screen, panel_screen;

// How bright a dimmed screen looks to the eye, from 0 to 1.
static float glow() { return powf(brain->brightness() / 80.0f, 1 / 2.2f); }

static void screenshot(Screen &s, const char *path, float g) {
    lv_refr_now(s.disp);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", s.w, s.h);
    for (lv_color_t c : s.pixels) {
        const uint32_t v = lv_color_to32(c);
        for (int shift : {16, 8, 0}) fputc((int)((v >> shift & 255) * g), f);
    }
    fclose(f);
}

// ---- Control panel ----

static lv_obj_t *panel_status;
static struct { bool down = false; int x = 0, y = 0; } panel_mouse;
static std::vector<std::pair<lv_obj_t *, std::function<std::string()>>> panel_labels;
static char **program;
static std::string saved_path, script_left, which_clock, voice_path, relay_at;
static bool realtime = false;

static void leave_alone() { world.ms += DisplayPolicy::IDLE_MS; }

static void restart() {
    // A real power cut: start the program again. Only saved values survive.
    std::vector<std::string> args = {program[0], "--world", std::to_string(world.utc())};
    if (!world.wifi_on) args.push_back("--no-wifi");
    if (!world.time_server_on) args.push_back("--no-time");
    if (!world.weather_on) args.push_back("--no-weather");
    if (world.chip_battery) args.push_back(world.chip_set ? "--chip-set" : "--chip");
    if (world.wifi_returns_at >= 0) args.push_back("--late-wifi");
    if (!world.relay_on) args.push_back("--no-relay");
    if (world.real_phone) args.push_back("--phone");
    args.insert(args.end(), {"--page-port", std::to_string(world.page_port)});
    if (!which_clock.empty()) args.insert(args.end(), {"--clock", which_clock});
    if (realtime) args.push_back("--realtime");
    if (!relay_at.empty()) args.insert(args.end(), {"--relay", relay_at});
    if (!voice_path.empty()) args.insert(args.end(), {"--voice", voice_path});
    if (scripted) args.insert(args.end(), {"--script", script_left});
    if (!saved_path.empty()) args.insert(args.end(), {"--saved", saved_path});
    std::vector<char *> raw;
    for (auto &a : args) raw.push_back(a.data());
    raw.push_back(nullptr);
    fflush(stdout);
    SDL_Quit();
    execv(program[0], raw.data());
    perror("restart");
    exit(1);
}

static void skip_hour() { world.ms += 3600 * 1000; }
static void toggle_speed() { world.speed = world.speed == 1 ? 60 : world.speed == 60 ? 600 : 1; }
static void toggle_wifi() { world.wifi_on = !world.wifi_on; world.wifi_returns_at = -1; }
static void late_wifi() { world.wifi_on = false; world.wifi_returns_at = 0; restart(); }

// Tries the moods one by one, then goes back to how he really feels.
static void next_mood() { brain->mood.force(brain->mood.forced() + 1 < FEELINGS ? brain->mood.forced() + 1 : -1); }

static bool set_mood(const std::string &name) {
    for (int i = 0; i < FEELINGS; i++) if (name == feeling_name((Feeling)i)) { brain->mood.force(i); return true; }
    brain->mood.force(-1);
    return name == "auto";
}

static void open_page() {
    if (brain->setup.is_open()) SDL_OpenURL(("http://" + world.setupAddress() + "/").c_str());
    else brain->open_setup();
}

static void create_panel() {
    lv_obj_t *s = lv_disp_get_scr_act(panel_screen.disp);
    lv_obj_set_style_bg_color(s, lv_color_make(30, 30, 36), 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    int n = 0;
    auto add = [&](std::function<std::string()> text, std::function<void()> tapped, int columns = 1) {
        const int one = (SCREEN_W - 6 * 8) / 5, w = one * columns + 8 * (columns - 1);
        lv_obj_t *b = lv_btn_create(s);
        lv_obj_set_size(b, w, 38);
        lv_obj_set_pos(b, 8 + (n % 5) * (one + 8), 8 + (n / 5) * 46);
        lv_obj_set_style_radius(b, 4, 0);
        lv_obj_set_style_bg_color(b, lv_color_make(62, 62, 74), 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_t *l = lv_label_create(b);
        lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(l, 3, 0);
        lv_obj_center(l);
        panel_labels.push_back({l, text});
        lv_obj_add_event_cb(b, [](lv_event_t *e) { (*(std::function<void()> *)lv_event_get_user_data(e))(); },
                            LV_EVENT_CLICKED, new std::function<void()>(tapped));
        n += columns;
    };
    auto state = [](const char *name, const bool &on, const char *yes, const char *no) {
        return [=, &on] { return std::string(name) + "\n" + (on ? yes : no); };
    };
    add(state("W Wi-Fi", world.wifi_on, "on", "OFF"), toggle_wifi);
    add(state("T Time", world.time_server_on, "working", "DOWN"), [] { world.time_server_on = !world.time_server_on; });
    add(state("X Weather", world.weather_on, "working", "DOWN"), [] { world.weather_on = !world.weather_on; });
    add(state("K Relay", world.relay_on, "reachable", "CUT OFF"), [] { world.relay_on = !world.relay_on; });
    add([] { return "F Speed\nx" + std::to_string(world.speed); }, toggle_speed);
    add(state("B Chip", world.chip_battery, "battery", "no batt."), [] { world.chip_battery = !world.chip_battery; });
    add([] { return std::string("N Leave\nit 90 s"); }, leave_alone);
    add([] { return std::string("R Power\ncut"); }, restart);
    add([] { return std::string("L Late\nWi-Fi"); }, late_wifi);
    add([] { return std::string("H Skip an\nhour"); }, skip_hour);

    add([] {
        return brain->setup.is_open() ? "P Open the setup page\n" + world.setupAddress() : std::string("P Phone: set this clock\nup from a phone");
    }, open_page, 3);
    add([] {
        return std::string(brain->mood.forced() < 0 ? "M Mood\n" : "M Mood, held at\n") + feeling_name(brain->mood.now());
    }, next_mood, 2);

    panel_status = lv_label_create(s);
    lv_obj_set_style_text_font(panel_status, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(panel_status, lv_color_make(180, 180, 195), 0);
    lv_obj_set_pos(panel_status, 8, 152);

    static lv_indev_drv_t mouse;
    lv_indev_drv_init(&mouse);
    mouse.type = LV_INDEV_TYPE_POINTER;
    mouse.disp = panel_screen.disp;
    mouse.read_cb = [](lv_indev_drv_t *, lv_indev_data_t *d) {
        d->point.x = (lv_coord_t)panel_mouse.x;
        d->point.y = (lv_coord_t)panel_mouse.y;
        d->state = panel_mouse.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    };
    lv_indev_drv_register(&mouse);
}

static void update_panel() {
    for (auto &[l, text] : panel_labels) set_text(l, text());
    char real[16], s[120];
    const time_t t = (time_t)world.utc();
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(real, sizeof real, "%a %H:%M:%S", &tm);
    static const char *const from[] = {"no time", "chip time", "web time"};
    const char *mode = brain->display() == DisplayMode::Night ? "night" : brain->display() == DisplayMode::Resting ? "resting" : "awake";
    const int64_t age = brain->weather.age_ms(world.ms);
    snprintf(s, sizeof s, "Real %s  %s, %s  weather %s", real, from[(int)brain->clock.source()], mode,
             age < 0 ? "none" : (std::to_string(age / 60000) + " min").c_str());
    set_text(panel_status, s);
}

// ---- One turn of the main loop ----

static SDL_AudioDeviceID speaker = 0, microphone = 0;

// The Mac's microphone is only open while the button is held. With --voice, a
// recording is "spoken" into it instead.
static std::vector<int16_t> spoken;
static size_t spoken_at = 0;
static bool speaking = false;

static bool mic(bool on) {
    speaking = on && !spoken.empty();
    spoken_at = 0;
    if (microphone) SDL_CloseAudioDevice(microphone);
    microphone = 0;
    if (!on || speaking) return true;
    if (scripted) return false;
    SDL_AudioSpec want = {}, got;
    want.freq = SOUND_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    microphone = SDL_OpenAudioDevice(nullptr, 1, &want, &got, 0);
    if (!microphone) { fprintf(stderr, "Microphone: %s\n", SDL_GetError()); return false; }
    SDL_PauseAudioDevice(microphone, 0);
    return true;
}

// A 22,050 Hz, 16-bit, one-channel WAV.
static bool load_wav(const char *path, std::vector<int16_t> &out) {
    SDL_AudioSpec spec;
    Uint8 *data = nullptr;
    Uint32 size = 0;
    if (!SDL_LoadWAV(path, &spec, &data, &size)) return false;
    const bool ok = spec.freq == SOUND_RATE && spec.channels == 1 && spec.format == AUDIO_S16LSB;
    if (ok) out.assign((int16_t *)data, (int16_t *)data + size / 2);
    SDL_FreeWAV(data);
    return ok;
}

static std::vector<int16_t> played;  // in scripts, everything that came out of the speaker
static bool keep_played = false;

static void run_audio(int real_ms) {
    static int left = 0;  // thousandths of a sample
    left += real_ms * SOUND_RATE;
    const int n = left / 1000;
    left %= 1000;
    int16_t samples[2400];
    if (speaking) {
        for (int i = 0; i < n; i++, spoken_at++) samples[i] = spoken_at < spoken.size() ? spoken[spoken_at] : 0;
        recorder().feed(samples, n);
    }
    if (microphone)
        while (const Uint32 got = SDL_DequeueAudio(microphone, samples, sizeof samples)) recorder().feed(samples, (int)(got / 2));
    if (speaker) {
        while (SDL_GetQueuedAudioSize(speaker) < SOUND_RATE / 14 * sizeof(int16_t) && sound_fill(samples, 256))
            SDL_QueueAudio(speaker, samples, 256 * sizeof(int16_t));
    } else {
        sound_fill(samples, n);
        if (keep_played) played.insert(played.end(), samples, samples + n);
    }
}

static void step(int real_ms) {
    script_ms += real_ms;
    if (realtime) {  // keep to the real clock, however long the drawing takes
        static const Uint64 began = SDL_GetTicks64();
        const int64_t early = script_ms - (int64_t)(SDL_GetTicks64() - began);
        if (early > 0) SDL_Delay((Uint32)early);
    }
    world.advance(real_ms);
    brain->tick();
    ui_update();
    lv_timer_handler();
    run_audio(real_ms);
}

// ---- Scripts: "go 1; swipe up; shot a.ppm". Used for checking screens ----

static void wait(int ms) { for (int i = 0; i < ms; i += LOOP_MS) step(LOOP_MS); }

static int run_script(const std::string &script) {
    std::istringstream lines(script);
    for (std::string line; std::getline(lines, line, ';');) {
        std::istringstream in(line);
        std::string cmd, word;
        script_left = lines.eof() ? "" : script.substr((size_t)lines.tellg());
        if (!(in >> cmd)) continue;
        int a = 0, b = 0, c = 0, d = 0;
        if (cmd == "wait") { in >> a; wait(a); }
        else if (cmd == "pass") { in >> a; const int was = world.speed; world.speed = 100; wait(a * 10); world.speed = was; }  // seconds
        else if (cmd == "go") { in >> a; ui_go(a); wait(100); }
        else if (cmd == "tap") { in >> a >> b; ui_pointer(true, a, b); wait(80); ui_pointer(false, 0, 0); wait(80); }
        else if (cmd == "hold") { in >> a >> b >> c; ui_pointer(true, a, b); wait(c); ui_pointer(false, 0, 0); wait(80); }
        else if (cmd == "down") { in >> a >> b; ui_pointer(true, a, b); wait(5); }
        else if (cmd == "up") { ui_pointer(false, 0, 0); wait(80); }
        else if (cmd == "drag") {
            in >> a >> b >> c >> d;
            for (int i = 0; i <= 10; i++) { ui_pointer(true, a + (c - a) * i / 10, b + (d - b) * i / 10); wait(15); }
            ui_pointer(false, 0, 0);
            wait(300);
        }
        else if (cmd == "open") { in >> word; brain->touched(); if (!more_show(word)) { fprintf(stderr, "no feature %s\n", word.c_str()); return 2; } wait(100); }
        else if (cmd == "shut") { more_close(); wait(50); }
        else if (cmd == "feat") {  // feat TAG anything: runs that feature's debug() and prints the answer
            in >> word;
            std::string rest;
            std::getline(in >> std::ws, rest);
            Feature *f = brain->features.find(word);
            if (!f) { fprintf(stderr, "no feature %s\n", word.c_str()); return 2; }
            printf("%s: %s\n", word.c_str(), f->debug(world, *brain, rest).c_str());
            fflush(stdout);
            wait(20);
        }
        else if (cmd == "tilt") in >> world.gx >> world.gy >> world.gz;
        else if (cmd == "knock") { world.knock_reads = 6; wait(200); }
        else if (cmd == "lux") in >> world.light;
        else if (cmd == "power") restart();  // a power cut. The rest of the script carries on after it
        else if (cmd == "hour") {  // skip ahead to this local hour
            in >> a;
            struct tm t;
            for (int i = 0; i < 24 * 60 && (!brain->local_time(t) || t.tm_hour != a); i++) { world.ms += 60000; wait(5); }
        }
        else if (cmd == "touch") brain->touched();
        else if (cmd == "hi") brain->say_hi();
        else if (cmd == "note") { std::getline(in >> std::ws, word); brain->send_note(word); }
        else if (cmd == "mood") { in >> word; if (!set_mood(word)) return 2; }
        else if (cmd == "pet") brain->pet();
        else if (cmd == "solo") { in >> a; brain->play_solo(a); }
        else if (cmd == "match") { in >> a; brain->play_match(a); }
        else if (cmd == "nudge") brain->nudge();
        else if (cmd == "games") {
            const Match &m = brain->pal.match;
            printf("%s mood=%s match='%s' me=%d %d-%d won=%d lost=%d solo='%s'\n", line.c_str(), feeling_name(brain->mood.now()),
                   m.board.moves().c_str(), m.me(), m.my_score(), m.their_score(), m.won, m.lost, brain->solo.board.moves().c_str());
        }
        else if (cmd == "record") keep_played = true;
        else if (cmd == "heard") {  // what came out of the speaker, as raw samples
            in >> word;
            FILE *f = fopen(word.c_str(), "wb");
            if (!f) { perror(word.c_str()); return 2; }
            fwrite(played.data(), 2, played.size(), f);
            fclose(f);
        }
        else if (cmd == "visit") brain->send_kirby();
        else if (cmd == "close") brain->close_note();
        else if (cmd == "setup") {
            brain->open_setup();
            wait(50);
            printf("page http://%s/\n", world.setupAddress().c_str());
            fflush(stdout);
        }
        else if (cmd == "erase") brain->erase_everything();
        else if (cmd == "relay") { in >> word; world.relay_on = word == "on"; }
        else if (cmd == "pals") {
            const Friend &f = brain->pal;
            const Message *m = f.reading();
            printf("%s presence='%s' delivery='%s' unread=%d outbox=%zu toast='%s' reading='%s' away=%d visitor=%d\n",
                   line.c_str(), f.presence(brain->utc()).c_str(), f.delivery(brain->now()).c_str(), f.unread(),
                   f.link.outbox().size(), f.toast().c_str(), m && m->kind == Kind::Note ? m->body.c_str() : m && m->kind == Kind::Voice ? "(voice)" : m ? "(doodle)" : "",
                   f.kirby_away(), f.visitor());
        }
        else if (cmd == "wifi") { in >> word; world.wifi_on = word == "on"; }
        else if (cmd == "time") { in >> word; world.time_server_on = word == "on"; }
        else if (cmd == "weather") { in >> word; world.weather_on = word == "on"; }
        else if (cmd == "sky") { in >> word; world.outside = word; }        // sky Rain: what it is like now
        else if (cmd == "forecast") { std::getline(in >> std::ws, world.plan); world.plan_from = world.utc() / 10800; }  // see SimPlatform::plan
        else if (cmd == "idle") { leave_alone(); wait(50); }
        else if (cmd == "alarm") { in >> a >> b; brain->alarm.hour = a; brain->alarm.minute = b; brain->alarm.on = true; brain->alarm_changed(); }
        else if (cmd == "set") { in >> word; std::getline(in >> std::ws, line); if (!brain->set_setting(word, line)) return 2; }
        else if (cmd == "shot") { in >> word; screenshot(clock_screen, word.c_str(), glow()); }
        else if (cmd == "cost") {  // how much of the screen is redrawn while nothing happens
            clock_screen.redraws = clock_screen.rows_sent = clock_screen.bands = 0;
            wait(2000);
            printf("%s %ld redraws a second in %ld bands, sending %ld%% of the screen each second\n", line.c_str(), clock_screen.redraws / 2, clock_screen.bands / 2,
                   clock_screen.rows_sent * 50 / SCREEN_H);
        }
        else if (cmd == "panel") { in >> word; update_panel(); screenshot(panel_screen, word.c_str(), 1); }
        else if (cmd == "press") {  // a point on the panel
            in >> a >> b;
            panel_mouse = {true, a, b}; wait(80);
            panel_mouse.down = false; wait(80);
        }
        else if (cmd == "say") {
            struct tm t;
            const bool ok = brain->local_time(t);
            lv_mem_monitor_t m;
            lv_mem_monitor(&m);
            printf("%s time=%s%02d:%02d status='%s' weather='%s' temp=%d display=%d ring=%d screen_memory=%uK\n",
                   line.c_str(), ok ? "" : "?", ok ? t.tm_hour : 0, ok ? t.tm_min : 0, brain->clock_status().c_str(),
                   brain->weather_status().c_str(), brain->weather.current().temp_f, (int)brain->display(),
                   (int)brain->ringing(), (unsigned)((m.total_size - m.free_size) / 1024));
        }
        else { fprintf(stderr, "unknown command: %s\n", cmd.c_str()); return 2; }
    }
    return 0;
}

// ---- Window ----

static void run_window() {
    SDL_Rect usable;
    SDL_GetDisplayUsableBounds(0, &usable);
    const int total_h = SCREEN_H + GAP + PANEL_H;
    float zoom = 2;
    const int side_by_side = which_clock.empty() ? 1 : 2;
    while (zoom > 1 && (total_h * zoom > usable.h - 40 || SCREEN_W * zoom * side_by_side > usable.w)) zoom -= 0.25f;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    // Two clocks sit side by side, a on the left.
    const int middle = usable.x + usable.w / 2, width = (int)(SCREEN_W * zoom);
    const int x = which_clock == "a" ? LV_MAX(middle - width - 6, 0) : which_clock == "b" ? middle + 6 : (int)SDL_WINDOWPOS_CENTERED;
    const std::string title = "Desk Companion simulator" + (which_clock.empty() ? "" : ": clock " + which_clock);
    SDL_Window *window = SDL_CreateWindow(title.c_str(), x, SDL_WINDOWPOS_CENTERED,
                                          (int)(SCREEN_W * zoom), (int)(total_h * zoom), SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!renderer) { fprintf(stderr, "No window: %s\n", SDL_GetError()); exit(1); }
    SDL_RenderSetLogicalSize(renderer, SCREEN_W, total_h);
    for (Screen *s : {&clock_screen, &panel_screen})
        s->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, s->w, s->h);

    SDL_AudioSpec want = {}, got;
    want.freq = SOUND_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    speaker = SDL_OpenAudioDevice(nullptr, 0, &want, &got, 0);
    if (speaker) SDL_PauseAudioDevice(speaker, 0);

    Screen *held = nullptr;  // where the mouse button went down
    auto mouse = [&](bool down, int x, int y) {
        if (held == &clock_screen) ui_pointer(down, x, y);
        else if (held) { panel_mouse.x = x; panel_mouse.y = y - SCREEN_H - GAP; panel_mouse.down = down; }
    };
    for (Uint64 last = SDL_GetTicks64();;) {
        for (SDL_Event e; SDL_PollEvent(&e);) {
            if (e.type == SDL_QUIT) return;
            if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                held = e.button.y < SCREEN_H ? &clock_screen : &panel_screen;
                mouse(true, e.button.x, e.button.y);
            } else if (e.type == SDL_MOUSEMOTION && held) mouse(true, e.motion.x, e.motion.y);
            else if (e.type == SDL_MOUSEBUTTONUP && held) { mouse(false, e.button.x, e.button.y); held = nullptr; }
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                const SDL_Keycode k = e.key.keysym.sym;
                const bool night = brain->display() == DisplayMode::Night;
                const bool clock_key = (k >= SDLK_1 && k <= SDLK_6) || k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN;
                if (clock_key) brain->touched();
                if (clock_key && night) continue;  // like a touch, it only wakes the screen
                if (k >= SDLK_1 && k <= SDLK_6 && brain->ringing() == Ringing::No) ui_go(k - SDLK_1);
                switch (k) {
                    case SDLK_ESCAPE: case SDLK_q: return;
                    case SDLK_RIGHT: ui_swipe(Swipe::Left); break;
                    case SDLK_LEFT:  ui_swipe(Swipe::Right); break;
                    case SDLK_UP:    ui_swipe(Swipe::Up); break;
                    case SDLK_DOWN:  ui_swipe(Swipe::Down); break;
                    case SDLK_w: toggle_wifi(); break;
                    case SDLK_t: world.time_server_on = !world.time_server_on; break;
                    case SDLK_x: world.weather_on = !world.weather_on; break;
                    case SDLK_b: world.chip_battery = !world.chip_battery; break;
                    case SDLK_k: world.relay_on = !world.relay_on; break;
                    case SDLK_h: skip_hour(); break;
                    case SDLK_f: toggle_speed(); break;
                    case SDLK_n: leave_alone(); break;
                    case SDLK_r: restart(); break;
                    case SDLK_l: late_wifi(); break;
                    case SDLK_p: open_page(); break;
                    case SDLK_m: next_mood(); break;
                    default: break;
                }
            }
        }
        const Uint64 now = SDL_GetTicks64();
        step((int)LV_MIN(now - last, 100));
        last = now;
        update_panel();

        static float shown_glow = -1;
        const float g = glow();
        if (clock_screen.dirty || panel_screen.dirty || g != shown_glow) {
            shown_glow = g;
            const Uint8 level = (Uint8)(255 * g);
            SDL_SetTextureColorMod(clock_screen.texture, level, level, level);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            int y = 0;
            for (Screen *s : {&clock_screen, &panel_screen}) {
                if (s->dirty) SDL_UpdateTexture(s->texture, nullptr, s->pixels.data(), s->w * 2);
                s->dirty = false;
                SDL_Rect to = {0, y, s->w, s->h};
                SDL_RenderCopy(renderer, s->texture, nullptr, &to);
                y += s->h + GAP;
            }
            SDL_RenderPresent(renderer);
        }
        SDL_Delay(LOOP_MS);
    }
}

int main(int argc, char **argv) {
    program = argv;
    world.world_utc = time(nullptr);
    std::string script, pair_code, mood;
    bool as_new = false;
    world.restart = restart;
    world.mic = mic;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "--script" && i + 1 < argc) { script = argv[++i]; scripted = true; }
        else if (a == "--world" && i + 1 < argc) world.world_utc = strtoll(argv[++i], nullptr, 10);
        else if (a == "--saved" && i + 1 < argc) saved_path = argv[++i];
        else if (a == "--clock" && i + 1 < argc) which_clock = argv[++i];
        else if (a == "--pair" && i + 1 < argc) pair_code = argv[++i];
        else if (a == "--make-code") { puts(Pairing::make_code(world).c_str()); return 0; }
        else if (a == "--mood" && i + 1 < argc) mood = argv[++i];
        else if (a == "--voice" && i + 1 < argc) {
            if (!load_wav(argv[++i], spoken)) { fprintf(stderr, "%s is not a 22,050 Hz, 16-bit, one-channel WAV.\n", argv[i]); return 2; }
            voice_path = argv[i];
        }
        else if (a == "--realtime") realtime = true;
        else if (a == "--relay" && i + 1 < argc) relay_at = argv[++i];
        else if (a == "--new") as_new = true;
        else if (a == "--phone") world.real_phone = true;
        else if (a == "--page-port" && i + 1 < argc) world.page_port = atoi(argv[++i]);
        else if (a == "--no-relay") world.relay_on = false;
        else if (a == "--no-wifi") world.wifi_on = false;
        else if (a == "--late-wifi") { world.wifi_on = false; world.wifi_returns_at = 30000; }
        else if (a == "--no-time") world.time_server_on = false;
        else if (a == "--no-weather") world.weather_on = false;
        else if (a == "--chip") world.chip_battery = true;
        else if (a == "--chip-set") world.chip_battery = world.chip_set = true;
        else { fprintf(stderr, "Unknown option %s. See sim/README.md.\n", a.c_str()); return 2; }
    }
    SDL_SetMainReady();
    if (!scripted) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
        if (saved_path.empty()) {
            char *base = SDL_GetBasePath();
            saved_path = std::string(base ? base : "./") + (as_new ? "saved-new.txt" : which_clock.empty() ? "saved.txt" : "saved-" + which_clock + ".txt");
            SDL_free(base);
        }
    }
    if (!saved_path.empty()) world.open_store(saved_path);
    if (as_new) {
        world.restart = nullptr;
        world.eraseAll();
        world.restart = restart;
    }
    if (which_clock == "a") world.page_port = 7780;
    if (which_clock == "b") world.page_port = 7781;
    // First run: fill in what the setup page would ask for, unless it is meant to be new.
    const bool stay_new = world.loadInt("sim_new", 0);
    if (!stay_new && world.loadText("wifi_ssid", "").empty()) {
        Settings s;
        s.load(world);
        s.set("wifi", "Simulated Wi-Fi");
        s.set("password", "password");
        s.set("city", "Chicago,IL,US");
        s.set("key", "simulated");
        const std::string here = mac_timezone(), new_york = "EST5EDT,M3.2.0,M11.1.0", london = "GMT0BST,M3.5.0/1,M10.5.0";
        if (!s.set("timezone", scripted ? new_york : here)) s.set("timezone", "UTC0");
        if (which_clock == "b") {  // somewhere else, so the two are easy to tell apart
            s.set("timezone", here == new_york || scripted ? london : new_york);
            s.set("city", here == new_york || scripted ? "London,GB" : "New York,NY,US");
        }
        s.save(world);
    }
    if (!relay_at.empty()) world.saveText("relay", relay_at);
    if (!stay_new && world.loadText("relay", "").empty()) world.saveText("relay", "127.0.0.1:7707");
    if (world.loadText("wifi_ssid", "") == "Simulated Wi-Fi" && world.loadText("wifi_pass", "").empty())
        world.saveText("wifi_pass", "password");  // saved before step 3

    lv_init();
    clock_screen.open(SCREEN_W, SCREEN_H);
    lv_disp_set_default(clock_screen.disp);
    Brain b(world, SCREEN_W, SCREEN_H, GAME_KIRBY_Y);
    brain = &b;
    b.begin();
    // The code from pair.sh is only for clocks that aren't linked. Setup may have linked them since.
    if (!pair_code.empty() && !stay_new && !b.pal.link.pairing().ready() && !(which_clock == "b" ? b.pair_with(pair_code) : b.pair(pair_code, true))) {
        fprintf(stderr, "That pairing code is not right.\n");
        return 2;
    }
    if (!mood.empty() && !set_mood(mood)) { fprintf(stderr, "No mood called %s.\n", mood.c_str()); return 2; }
    ui_create(b);
    panel_screen.open(SCREEN_W, PANEL_H);
    lv_disp_set_default(clock_screen.disp);
    create_panel();
    if (scripted) return run_script(script);
    run_window();
    SDL_Quit();
    return 0;
}
