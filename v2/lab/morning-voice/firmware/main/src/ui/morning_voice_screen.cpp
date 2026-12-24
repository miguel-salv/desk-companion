#include "morning_voice_screen.h"
#include <memory>
#include "../audio/sound.h"
#include "../core/morning_voice.h"
#include "letters.h"
#include "pages.h"
#include "setup_screen.h"
#include "voice_screen.h"

static lv_obj_t *block(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t c) {
    lv_obj_t *o = box(parent, x, y, w, h);
    lv_obj_set_style_bg_color(o, c, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

// ---- This morning's ----

static constexpr int BANDS = 7, BAND_H = 28, BAND_MS = 200;  // the dawn comes up a strip at a time
static constexpr int INTRO_MS = BANDS * BAND_MS + 300, WAVE_MS = 220;
static constexpr int PANEL_Y = 106, SUN = 72, SUN_LOW = 284, SUN_HIGH = 218;
// Three soft notes, so the voice doesn't come out of nowhere. Our own.
static const Note wake_notes[] = {{523, 170, 2}, {0, 40, 0}, {659, 170, 2}, {0, 40, 0}, {784, 340, 2}, {0, 200, 0}};

namespace {
struct Morning {
    enum Stage { Intro, Playing, Done } stage = Intro;
    lv_obj_t *box = nullptr, *time = nullptr, *wave = nullptr, *bands[BANDS] = {}, *sun = nullptr;
    lv_obj_t *close = nullptr, *controls = nullptr, *again = nullptr, *keep = nullptr, *clouds = nullptr;
    VoicePlayer player;
    uint32_t since = 0;
    int lit = 0;
    bool leaving = false;
    ~Morning() { if (box) lv_obj_del(box); }  // before the panel it draws with
};
}
static std::unique_ptr<Morning> morning;

bool morning_voice_open() { return morning != nullptr; }

static void open(Brain &b, MorningVoice &mv) {
    morning = std::make_unique<Morning>();
    Morning &m = *morning;
    Voice v;
    const MorningNote note = mv.take(v);
    m.since = lv_tick_get();
    m.box = box(lv_layer_top(), 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_move_background(m.box);
    lv_obj_add_flag(m.box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(m.box, COLOR_INK, 0);
    lv_obj_set_style_bg_opa(m.box, LV_OPA_COVER, 0);
    picture(m.box, sky_sprite(1), 0, -SCREEN_H);
    for (int i = 0; i < BANDS; i++) {  // 0 is the lowest and brightest
        m.bands[i] = block(m.box, 0, SCREEN_H - (i + 1) * BAND_H, SCREEN_W, BAND_H,
                           lv_color_mix(lv_color_make(255, 176, 150), lv_color_make(174, 68, 140), (uint8_t)(255 - i * 255 / (BANDS - 1))));
        lv_obj_set_style_bg_opa(m.bands[i], (lv_opa_t)(190 - i * 26), 0);
        show(m.bands[i], false);
    }
    m.sun = block(m.box, 330, SUN_LOW, SUN, SUN, COLOR_GOLD);
    lv_obj_set_style_radius(m.sun, LV_RADIUS_CIRCLE, 0);
    show(m.sun, false);
    m.clouds = box(m.box, 0, 240, SCREEN_W, 80);
    picture(m.clouds, &cloud_mid_sprite, 18, 0);
    picture(m.clouds, &cloud_big_sprite, 270, 22);

    m.time = label(m.box, "", COLOR_CREAM);
    corner(m.time, false, 0);
    lv_obj_align(label(m.box, "Good morning", COLOR_GOLD, true), LV_ALIGN_TOP_MID, 0, 54);
    const std::string when = left_when(note.sent_utc, b.utc());
    lv_obj_align(label(m.box, ("LEFT FOR YOU" + (when.empty() ? "" : " " + when)).c_str(), COLOR_CREAM), LV_ALIGN_TOP_MID, 0, 86);

    m.player.create(m.box, PANEL_Y);
    m.player.load(v);
    show(m.player.panel.obj(), false);
    m.wave = picture(m.box, kirby_sprite(Pose::Wave), 12, PANEL_Y + 4);

    m.close = button(m.box, "Later", 372, 6, 96, 44, Fill::Bronze, [] { morning->leaving = true; }, false);
    show(m.close, false);
    m.controls = box(m.box, 0, 256, SCREEN_W, 56);
    m.again = button(m.controls, "Again", MARGIN, 0, 100, 56, Fill::Bronze, [] { morning->player.toggle(); }, false);
    m.keep = button(m.controls, "Keep", 120, 0, 100, 56, Fill::Bronze, [&b] {
        MorningVoice *mv = morning_voice(b);
        button_set(morning->keep, mv && mv->keep(b.platform()) ? "Kept" : "Full", Fill::Gold);
    }, false);
    voice_button_create(m.controls, 228, 0, 240, 56, "Hold to answer");
    show(m.controls, false);
    sound_notes(wake_notes, 6);
}

static void close(Brain &b) {
    MorningVoice *mv = morning_voice(b);
    morning->player.stop();
    if (mv) {
        if (morning->stage != Morning::Done) mv->put_off(b, morning->leaving ? MorningVoice::LATER_MS : 0);
        mv->on_screen = false;
    }
    morning.reset();
}

void morning_voice_update(Brain &b) {
    MorningVoice *mv = morning_voice(b);
    if (!morning) {
        const bool free = b.ringing() == Ringing::No && b.display() == DisplayMode::Awake && !letters_open() && !setup_screen_open() &&
                          !more_open() && b.game.state != StarCatch::State::Playing;
        if (mv && free && mv->ready()) open(b, *mv);
        return;
    }
    Morning &m = *morning;
    // Anything that rings comes first. If this one wasn't finished, it comes back.
    if (!mv || !mv->on_screen || m.leaving || b.ringing() != Ringing::No || b.display() != DisplayMode::Awake) return close(b);

    const ClockText t = clock_text(b);
    set_text(m.time, (t.time[0] == '0' ? t.time.substr(1) : t.time) + (t.ampm[0] == 'P' ? " PM" : " AM"));

    const uint32_t gone = lv_tick_elaps(m.since);
    if (m.stage == Morning::Intro) {
        for (; m.lit < BANDS && gone >= (uint32_t)(m.lit + 1) * BAND_MS; m.lit++) show(m.bands[m.lit], true);
        const lv_img_dsc_t *pose = kirby_sprite(gone / WAVE_MS % 2 ? Pose::Wave2 : Pose::Wave);
        if (lv_img_get_src(m.wave) != pose) lv_img_set_src(m.wave, pose);
        if (gone < INTRO_MS) return;
        show(m.wave, false);
        show(m.player.panel.obj(), true);
        show(m.sun, true);
        show(m.close, true);
        m.player.toggle();
        m.stage = Morning::Playing;
        return;
    }
    if (voice_screen_open()) return m.player.stop();  // answering
    m.player.update();
    if (m.stage == Morning::Playing) {  // the sun comes up as they talk
        const int at = sound_voice_at();
        if (at >= 0) lv_obj_set_y(m.sun, SUN_LOW - (SUN_LOW - SUN_HIGH) * at / LV_MAX(1, m.player.ms() * VOICE_RATE / 1000));
        if (m.player.playing()) return;
        m.stage = Morning::Done;
        mv->heard(b.platform(), b);
        show(m.clouds, false);
        show(m.sun, false);
        show(m.controls, true);
        set_text(lv_obj_get_child(m.close, 0), "Close");
    }
    set_text(lv_obj_get_child(m.again, 0), m.player.playing() ? "Stop" : "Again");
}

// ---- The page in More ----

static struct {
    lv_obj_t *news, *note, *free, *row, *name, *play, *remove, *empty;
    std::vector<MorningNote> shelf;
    size_t at;
    uint32_t loaded;  // the one that is playing, or 0
    bool sure, damaged;
} page;

static void quiet() {
    if (page.loaded) sound_voice_stop();
    page.loaded = 0;
}

static void step(int by) {
    const int n = (int)page.shelf.size();
    if (!n) return;
    quiet();
    page.at = (size_t)(((int)page.at + by + n) % n);
    page.sure = false;
}

static void create(Brain &b, lv_obj_t *p) {
    corner_title(p, "MORNING VOICE");
    page.at = 0;
    page.loaded = 0;
    page.sure = false;
    MorningVoice *mv = morning_voice(b);
    page.damaged = mv && mv->take_damaged(b.platform());

    lv_obj_set_pos(label(p, "PLAYS AFTER THEIR NEXT ALARM", COLOR_CREAM), MARGIN, 52);
    voice_button_create(p, MARGIN, 76, SCREEN_W - 2 * MARGIN, 52);
    page.free = label(p, "", COLOR_CREAM);
    lv_obj_set_pos(page.free, MARGIN, 142);
    page.news = label(p, "", COLOR_PINK);
    lv_obj_align(page.news, LV_ALIGN_TOP_RIGHT, -MARGIN, 142);

    block(p, MARGIN, 172, SCREEN_W - 2 * MARGIN, 2, lv_color_make(94, 70, 120));
    page.note = label(p, "", COLOR_GOLD);
    lv_obj_set_pos(page.note, MARGIN, 186);
    page.empty = label(p, "KEEP ONE AND IT STAYS HERE", COLOR_CREAM);
    lv_obj_align(page.empty, LV_ALIGN_TOP_MID, 0, 246);

    page.row = box(p, 0, 212, SCREEN_W, 104);
    button(page.row, "<", MARGIN, 0, 52, 44, Fill::Bronze, [] { step(-1); }, false);
    button(page.row, ">", 416, 0, 52, 44, Fill::Bronze, [] { step(1); }, false);
    page.name = label(page.row, "", COLOR_CREAM);
    lv_obj_align(page.name, LV_ALIGN_TOP_MID, 0, 14);
    page.play = button(page.row, "Play", MARGIN, 52, 224, 48, Fill::Pink, [&b] {
        if (page.loaded) return quiet();
        MorningVoice *m = morning_voice(b);
        Voice v;
        if (!m || page.shelf.empty()) return;
        if (!m->load(b.platform(), page.shelf[page.at].number, v)) { page.damaged = true; return; }
        sound_voice(v);
        page.loaded = page.shelf[page.at].number;
    }, false);
    page.remove = button(page.row, "Delete", 244, 52, 224, 48, Fill::Bronze, [&b] {
        MorningVoice *m = morning_voice(b);
        if (!m || page.shelf.empty()) return;
        const MorningNote n = page.shelf[page.at];
        if (n.state == MorningNote::Heard && m->keep(b.platform(), n.number)) return;
        if (!page.sure) { page.sure = true; return; }
        quiet();
        m->remove(b.platform(), n.number);
        page.sure = false;
    }, false);
}

static void update(Brain &b) {
    MorningVoice *m = morning_voice(b);
    if (!m) return;
    if (page.loaded && (b.ringing() != Ringing::No || voice_screen_open())) quiet();
    if (page.loaded && sound_voice_at() < 0) page.loaded = 0;
    page.shelf = m->shelf();
    if (page.at >= page.shelf.size()) page.at = 0;

    const std::string news = b.pal.link.pairing().ready() ? b.pal.delivery(b.now()) : "NOT PAIRED";
    set_text(page.news, news);
    const int free = MorningVoice::AHEAD_MAX - m->ahead(b);
    set_text(page.free, news.size() > 13 ? "" : free ? std::to_string(free) + (free > 1 ? " MORNINGS FREE" : " MORNING FREE") : "NO MORNING FREE");
    const int n = m->waiting(b);
    set_text(page.note, page.damaged ? "ONE COULD NOT BE PLAYED" : n ? "SOMETHING FOR YOUR MORNING" : page.shelf.empty() ? "" : "YOURS TO HEAR AGAIN");
    show(page.row, !page.shelf.empty());
    show(page.empty, page.shelf.empty());
    if (page.shelf.empty()) return;
    const MorningNote &note = page.shelf[page.at];
    const bool kept = note.state == MorningNote::Kept;
    const std::string day = short_day(note.sent_utc);
    set_text(page.name, std::to_string(page.at + 1) + " OF " + std::to_string(page.shelf.size()) + "   " +
                            (!kept ? "THE LATEST" : day.empty() ? "KEPT" : "LEFT " + day));
    set_text(lv_obj_get_child(page.play, 0), page.loaded ? "Stop" : "Play");
    set_text(lv_obj_get_child(page.remove, 0), !kept && !m->shelf_full() ? "Keep" : page.sure ? "Sure?" : "Delete");
}

static void close_page(Brain &) { quiet(); }

const FeatureScreen morning_voice_page = {"mvoice", "Morning", create, update, close_page};
