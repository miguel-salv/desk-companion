#include "voice_screen.h"
#include "../audio/sound.h"
#include "../core/morning_voice.h"
#include "pages.h"

// Half a sun on the horizon.
static void sunrise_icon(lv_obj_t *parent, int x, int y) {
    auto piece = [](lv_obj_t *p, int px, int py, int w, int h) {
        lv_obj_t *o = box(p, px, py, w, h);
        lv_obj_set_style_bg_color(o, COLOR_GOLD, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        return o;
    };
    lv_obj_t *sky = box(parent, x, y, 22, 14);  // hides the lower half
    lv_obj_set_style_radius(piece(sky, 4, 7, 14, 14), LV_RADIUS_CIRCLE, 0);
    piece(sky, 10, 0, 2, 4);
    piece(sky, 0, 6, 3, 2);
    piece(sky, 19, 6, 3, 2);
    piece(parent, x, y + 16, 22, 2);
}

// ---- Kirby and the bars ----

static constexpr int PITCH = 8, WAVE_X = 152, WAVE_H = 128;

void VoicePanel::create(lv_obj_t *parent, int y) {
    box_ = box(parent, 0, y, SCREEN_W, WAVE_H + 8);
    kirby_ = picture(box_, kirby_sprite(Pose::Idle), 12, 4);
    sound_ = box(box_, WAVE_X, 0, BARS * PITCH, WAVE_H);
    lv_obj_add_event_cb(sound_, [](lv_event_t *e) {
        const VoicePanel &p = *(VoicePanel *)lv_event_get_user_data(e);
        lv_area_t a;
        lv_obj_get_coords(p.sound_, &a);
        for (int i = 0; i < BARS; i++) {
            lv_draw_rect_dsc_t d;
            lv_draw_rect_dsc_init(&d);
            d.bg_color = i <= p.at_ ? COLOR_GOLD : p.bars_[i] ? COLOR_PINK : lv_color_make(94, 70, 120);
            const int h = LV_MAX(4, p.bars_[i] * WAVE_H / 32768 / 4 * 4);
            const lv_area_t r = {(lv_coord_t)(a.x1 + i * PITCH), (lv_coord_t)(a.y1 + (WAVE_H - h) / 2),
                                 (lv_coord_t)(a.x1 + i * PITCH + 3), (lv_coord_t)(a.y1 + (WAVE_H - h) / 2 + h - 1)};
            lv_draw_rect(lv_event_get_draw_ctx(e), &d, &r);
        }
    }, LV_EVENT_DRAW_MAIN, this);
}

void VoicePanel::clear() {
    for (int &b : bars_) b = 0;
    at_ = -1;
    lv_obj_invalidate(sound_);
}

void VoicePanel::show_all(const Voice &v) {
    clear();
    for (int i = 0; i < BARS; i++) bars_[i] = LV_MAX(1, voice_peak(v, v.size() * i / BARS, v.size() * (i + 1) / BARS));
}

void VoicePanel::add(int bar, int loudness) {
    if (bar < 0 || bar >= BARS || loudness <= bars_[bar]) return;
    bars_[bar] = loudness;
    lv_obj_invalidate(sound_);
}

void VoicePanel::update(int playing_bar, int loudness) {
    if (playing_bar != at_) {
        at_ = playing_bar;
        lv_obj_invalidate(sound_);
    }
    if (lv_tick_elaps(mouth_) < 90) return;  // no faster than a mouth moves
    mouth_ = lv_tick_get();
    const bool open = playing_bar >= 0 && loudness > 5000;
    if (open == open_) return;
    open_ = open;
    lv_img_set_src(kirby_, kirby_sprite(open ? Pose::Inhale : Pose::Idle));
}

// ---- Playing ----

void VoicePlayer::sound_voice_quiet() { sound_voice_stop(); }

void VoicePlayer::toggle() {
    if (playing_) return stop();
    if (voice_.empty()) return;
    sound_voice(voice_);
    playing_ = true;
}

void VoicePlayer::update() {
    const int at = playing_ ? sound_voice_at() : -1;
    if (at < 0) playing_ = false;
    const size_t near = VOICE_RATE / 12;
    panel.update(at < 0 ? -1 : (int)((size_t)at * VoicePanel::BARS / voice_.size()), at < 0 ? 0 : voice_peak(voice_, (size_t)at, (size_t)at + near));
}

// ---- Recording ----

enum class Stage { Closed, Listening, Review, Message };
static Brain *brain;
static Stage stage = Stage::Closed;
static VoicePlayer player;
static std::string packed;
static uint32_t since = 0;
static lv_obj_t *cover_box, *title, *clock_text_, *dot, *buttons, *play;

static void say(const char *text) {
    stage = Stage::Message;
    since = lv_tick_get();
    set_text(title, text);
    set_text(clock_text_, "");
}

static void start() {
    show(cover_box, true);
    player.stop();
    player.panel.clear();
    if (!brain->pal.link.pairing().ready()) return say("PAIR THE TWO CLOCKS FIRST");
    sound_hush(true);
    recorder().start();
    if (!brain->listen()) {
        recorder().stop();
        sound_hush(false);
        return say("THE MICROPHONE ISN'T WORKING");
    }
    stage = Stage::Listening;
    set_text(title, "LISTENING");
}

static void finish() {
    if (stage != Stage::Listening) return;
    brain->stop_listening();
    const int ms = recorder().ms();
    const Voice v = recorder().stop();
    sound_hush(false);
    if (ms < VOICE_MIN_MS) return say("KEEP HOLDING WHILE YOU TALK");
    if (v.empty()) return say("NOTHING WAS HEARD");
    packed = voice_pack(v);
    player.load(v);
    stage = Stage::Review;
    char s[24];
    snprintf(s, sizeof s, "%d.%d SECONDS", ms / 1000, ms / 100 % 10);
    set_text(title, s);
    set_text(clock_text_, "");
}

void voice_screen_close() {
    if (stage == Stage::Listening) {
        brain->stop_listening();
        recorder().stop();
        sound_hush(false);
    }
    player.stop();
    stage = Stage::Closed;
    show(cover_box, false);
}

void voice_screen_released() { finish(); }
bool voice_screen_open() { return stage != Stage::Closed; }

void voice_button_create(lv_obj_t *page, int x, int y, int w, int h, const char *text) {
    // A tap isn't enough, but it should say so.
    lv_obj_t *b = button(page, text, x, y, w, h, Fill::Pink, [] {
        show(cover_box, true);
        player.panel.clear();
        say("KEEP HOLDING WHILE YOU TALK");
    }, false);
    // It waits for a real hold, so that starting a swipe here doesn't turn the microphone on.
    lv_obj_add_event_cb(b, [](lv_event_t *) {
        lv_indev_wait_release(lv_indev_get_act());
        start();
    }, LV_EVENT_LONG_PRESSED, nullptr);
}

void voice_screen_create(Brain &b) {
    brain = &b;
    cover_box = cover();
    lv_obj_set_style_bg_color(cover_box, COLOR_INK, 0);
    dot = box(cover_box, MARGIN, 18, 16, 16);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_make(255, 70, 90), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    pulse(dot);
    title = label(cover_box, "", COLOR_CREAM);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 18);
    clock_text_ = label(cover_box, "", COLOR_GOLD);
    lv_obj_align(clock_text_, LV_ALIGN_TOP_RIGHT, -MARGIN, 18);
    player.create(cover_box, 76);
    buttons = box(cover_box, 0, 252, SCREEN_W, 52);
    button(buttons, "Delete", MARGIN, 0, 108, 52, Fill::Bronze, voice_screen_close, false);
    play = button(buttons, "Play", 128, 0, 76, 52, Fill::Bronze, [] { player.toggle(); }, false);
    // Plays after their alarm instead of at once.
    lv_obj_t *later = button(buttons, "Morning", 304, 0, 164, 52, Fill::Gold, [] {
        player.stop();
        MorningVoice *m = morning_voice(*brain);
        const std::string no = m ? m->send(brain->platform(), *brain, packed) : "SWITCHED OFF. SEE MORE";
        if (no.empty()) return voice_screen_close();
        set_text(title, no);
    }, false);
    lv_obj_align(lv_obj_get_child(later, 0), LV_ALIGN_LEFT_MID, 44, 0);
    sunrise_icon(later, 12, 15);
    button(buttons, "Send", 212, 0, 84, 52, Fill::Pink, [] {
        player.stop();
        if (brain->send_voice(packed)) return voice_screen_close();
        set_text(title, brain->pal.delivery(brain->now()));  // why not. The recording is still here
    }, false);
}

void voice_screen_update(Brain &b) {
    if (stage == Stage::Closed) return;
    if (b.display() != DisplayMode::Awake) return voice_screen_close();  // left alone
    show(dot, stage == Stage::Listening);
    show(buttons, stage == Stage::Review);
    if (stage == Stage::Listening) {
        const int ms = recorder().ms();
        player.panel.add(ms * VoicePanel::BARS / VOICE_MAX_MS, LV_MIN(recorder().level() * 2, 32767));
        set_text(clock_text_, std::to_string(LV_MAX(0, (VOICE_MAX_MS - ms + 999) / 1000)));
        if (ms >= VOICE_MAX_MS || b.ringing() != Ringing::No) finish();
    } else if (stage == Stage::Review) {
        if (b.ringing() != Ringing::No) player.stop();
        player.update();
        set_text(lv_obj_get_child(play, 0), player.playing() ? "Stop" : "Play");
    } else if (stage == Stage::Message && lv_tick_elaps(since) > 1800) {
        voice_screen_close();
    }
}
