#include "kirby.h"
#include <cmath>
#include "../audio/sound.h"

static uint32_t between(uint32_t low, uint32_t high) { return lv_rand(low, high); }
static bool passed(uint32_t now, uint32_t when) { return (int32_t)(now - when) >= 0; }

// How he carries himself in each mood. All pixels are on the screen.
struct Kirby::Manner {
    int rise, float_ms;     // how far he floats up, and how long one float takes
    int sink, lean;         // sits this much lower, and this far to one side
    int sway, sway_ms;      // side to side
    Pose rest;              // when doing nothing else
    int blink_ms;           // how long his eyes stay shut
    int act_from, act_to;   // seconds between the things he does by himself
};
const Kirby::Manner Kirby::manners[FEELINGS] = {
    /* Calm    */ {4, 1280, 0, 0, 0, 1, Pose::Idle, 140, 12, 22},
    /* Sunny   */ {5, 1000, 0, 0, 0, 1, Pose::Idle, 140, 5, 9},
    /* Windy   */ {3, 1700, 0, 0, 14, 2600, Pose::Idle, 260, 10, 16},
    /* Wet     */ {1, 1800, 4, 0, 0, 1, Pose::Idle, 300, 3, 6},
    /* Cold    */ {1, 1400, 3, 0, 0, 1, Pose::Idle, 200, 2, 4},
    /* Drowsy  */ {3, 2400, 2, 0, 0, 1, Pose::Idle, 700, 8, 14},
    /* Sleepy  */ {3, 4200, 4, 0, 0, 1, Pose::Blink, 0, 0, 0},
    /* Lonely  */ {1, 3600, 6, -44, 0, 1, Pose::Idle, 600, 7, 12},
    /* Happy   */ {6, 820, 0, 0, 5, 1640, Pose::Idle, 140, 3, 5},
    /* Excited */ {4, 600, 0, 0, 0, 1, Pose::Idle, 140, 1, 1},
    /* Puffed  */ {0, 1000, 0, 0, 0, 1, Pose::Inhale, 0, 0, 0},
};

void Kirby::create(lv_obj_t *parent, int x, int y, bool lively, std::function<void()> on_tap) {
    tapped_ = std::move(on_tap);
    y_ = y;
    home_ = x;
    lively_ = lively;
    img_ = picture(parent, shown_ = kirby_sprite(Pose::Idle), x, y);
    const uint32_t now = last_tick_ = lv_tick_get();
    float_start_ = feeling_since_ = now;
    next_blink_ = now + between(2000, 4200);
    next_act_ = now + between(12000, 22000);
    if (lively) {
        lv_obj_add_flag(img_, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(img_, [](lv_event_t *e) { ((Kirby *)lv_event_get_user_data(e))->tapped(); }, LV_EVENT_CLICKED, this);
    }
    timer_ = lv_timer_create([](lv_timer_t *t) { ((Kirby *)t->user_data)->tick(); }, 30, this);
}

void Kirby::destroy() {
    if (timer_) lv_timer_del(timer_);
    if (img_) lv_obj_del(img_);
    *this = Kirby();
}

void Kirby::tapped() {
    if (tapped_) tapped_();  // may change how he feels, a moment from now
    if (hopping_) return;    // still counts as a poke
    if (feeling_ == Feeling::Puffed) {
        shiver_until_ = lv_tick_get() + 400;  // no hop, just a huff
        sound_play(Sfx::Huff);
        return;
    }
    if (feeling_ == Feeling::Sleepy) {
        static const Frame stir[] = {{Pose::Idle, 1400}, {Pose::Inhale, 900}, {Pose::Idle, 500}};
        play(stir, 3);
        sound_play(Sfx::Yawn);
        return;
    }
    sound_play(feeling_ == Feeling::Happy || feeling_ == Feeling::Excited ? Sfx::Giggle : Sfx::Hop);
    hop();
}

void Kirby::feel(Feeling f) {
    if (f == feeling_) return;
    feeling_ = f;
    const uint32_t now = feeling_since_ = lv_tick_get();
    const Manner &m = manners[(int)f];
    if (!hopping_ && !travelling_) frames_ = nullptr;
    if (f == Feeling::Puffed) { shiver_until_ = now + 500; hopping_ = false; frames_ = nullptr; }
    next_act_ = now + (f == Feeling::Excited || f == Feeling::Happy ? 200 : between(m.act_from * 1000, m.act_to * 1000));
}

void Kirby::play(const Frame *frames, int count) {
    frames_ = frames;
    count_ = count;
    at_ = 0;
    frame_start_ = lv_tick_get();
}

void Kirby::wave() {
    static const Frame f[] = {{Pose::Wave, 120}, {Pose::Wave2, 120}, {Pose::Wave, 120},
                              {Pose::Wave2, 120}, {Pose::Wave, 120}, {Pose::Wave2, 120}};
    if (!hopping_) play(f, 6);
}

void Kirby::pose(Pose p, int ms) {
    one_ = {p, ms};
    if (!hopping_) play(&one_, 1);
}

void Kirby::hop() {
    static const Frame f[] = {{Pose::Squash, 75}, {Pose::Idle, 110}, {Pose::Squash, 130}, {Pose::Idle, 150}};
    play(f, 4);
    hopping_ = true;
    hop_start_ = lv_tick_get();
}

void Kirby::travel(int from, int to) {
    show(img_, true);
    from_ = from;
    to_ = home_ = to;
    travel_start_ = lv_tick_get();
    travelling_ = true;
    lean_ = 0;
    set_x(from);
}

void Kirby::act() {
    static const Frame inhale[] = {{Pose::Inhale, 900}};
    static const Frame yawn[]   = {{Pose::Blink, 500}, {Pose::Inhale, 1300}, {Pose::Blink, 700}};
    static const Frame huddle[] = {{Pose::Squash, 1100}, {Pose::Blink, 300}, {Pose::Squash, 700}};
    static const Frame sigh[]   = {{Pose::Blink, 500}, {Pose::Squash, 1000}, {Pose::Blink, 800}};
    static const Frame brace[]  = {{Pose::Blink, 1100}};
    static const Frame squint[] = {{Pose::Blink, 900}};
    switch (feeling_) {
        case Feeling::Calm:    if (between(0, 1)) wave(); else play(inhale, 1); break;
        case Feeling::Sunny:   if (between(0, 2)) hop(); else wave(); break;
        case Feeling::Windy:   play(brace, 1); break;
        case Feeling::Wet:     play(huddle, 3); break;
        case Feeling::Cold:    play(squint, 1); shiver_until_ = lv_tick_get() + 900; break;
        case Feeling::Drowsy:  play(yawn, 3); break;
        case Feeling::Lonely:  play(sigh, 3); break;
        case Feeling::Happy:   if (between(0, 1)) hop(); else wave(); break;
        case Feeling::Excited: if (between(0, 3)) hop(); else wave(); break;
        case Feeling::Sleepy: case Feeling::Puffed: break;
    }
}

void Kirby::tick() {
    const uint32_t now = lv_tick_get();
    const float dt = (float)LV_MIN(now - last_tick_, 100);
    last_tick_ = now;
    if (still_) { float_start_ += (uint32_t)dt; feeling_since_ += (uint32_t)dt; }
    const Manner &m = manners[(int)feeling_];
    const PoseSet own = lively_ ? own_poses(feeling_) : PoseSet{nullptr, 0, 1};  // the owner's drawings for this mood

    if (travelling_) {
        const int ms = LV_ABS(to_ - from_) * 8, gone = (int)(now - travel_start_);
        set_x(gone >= ms ? to_ : from_ + (to_ - from_) * gone / ms);
        if (gone >= ms) travelling_ = false;
        else if (!hopping_) hop();
    }
    if (!frames_ && !hopping_) {
        static const Frame twice[] = {{Pose::Blink, 140}, {Pose::Idle, 80}, {Pose::Blink, 140}};
        static const Frame shut[] = {{Pose::Blink, 140}, {Pose::Blink, 200}, {Pose::Blink, 260}, {Pose::Blink, 300},
                                     {Pose::Blink, 600}, {Pose::Blink, 700}};
        if (lively_ && m.act_to && passed(now, next_act_)) {
            act();
            next_act_ = now + between(m.act_from * 1000, m.act_to * 1000);
        } else if (m.blink_ms && !own.count && passed(now, next_blink_)) {
            const Frame *one = shut;
            for (const Frame &f : shut) if (f.ms == m.blink_ms) one = &f;
            if (m.blink_ms > 140 || between(0, 3)) play(one, 1); else play(twice, 3);
            next_blink_ = now + between(2000, 4200);
        }
    }
    while (frames_ && now - frame_start_ >= (uint32_t)frames_[at_].ms) {
        frame_start_ += frames_[at_].ms;
        if (++at_ == count_) frames_ = nullptr;
    }
    const Pose pose = frames_ ? frames_[at_].pose : lively_ ? m.rest : Pose::Idle;
    const lv_img_dsc_t *want = kirby_sprite(pose);
    // His own drawings stand in for everything but a wave.
    if (own.count && pose != Pose::Wave && pose != Pose::Wave2) want = &own.frames[(now - feeling_since_) / own.ms % own.count];
    if (want != shown_) lv_img_set_src(img_, shown_ = want);

    float up = 0;
    if (hopping_) {
        const float t = (float)(now - hop_start_), high = lively_ ? 24 : 12;
        if (t < 75) up = -4;
        else if (t < 185) up = high * sinf((t - 75) / 110 * 1.5708f);
        else if (t < 315) up = high * cosf((t - 185) / 130 * 1.5708f);
        else if (t < 465) up = 6 * sinf((t - 315) / 150 * 3.1416f);
        else { hopping_ = false; float_start_ = now; }
    } else if (lively_) {
        up = rise_ * (1 - cosf((now - float_start_) / (float)m.float_ms * 6.2832f));
    }
    if (lively_) {
        const float ease = LV_MIN(1.0f, dt / 500);
        rise_ += (m.rise - rise_) * ease;
        sink_ += (m.sink - sink_) * ease;
        lean_ += (m.lean - lean_) * ease;
        up -= sink_;
        if (!travelling_) {
            float x = home_ + lean_ + m.sway * sinf((now - feeling_since_) / (float)m.sway_ms * 6.2832f);
            if (!passed(now, shiver_until_)) x += now / 45 % 2 ? 2 : -2;
            set_x((int)lroundf(x));
        }
    }
    lv_obj_set_y(img_, y_ - (int)lroundf(up));
}
