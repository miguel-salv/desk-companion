// Voice notes: holding the button to talk, listening back, and playing one
// that arrived. Kirby's mouth moves with the sound, using v1's sprites.
#pragma once
#include "../core/brain.h"
#include "../core/voice.h"
#include "widgets.h"

// Kirby beside a picture of the sound. Used for both recording and playing.
class VoicePanel {
public:
    static constexpr int BARS = 38;
    void create(lv_obj_t *parent, int y);
    void clear();
    void show_all(const Voice &v);        // the whole of it
    void add(int bar, int loudness);      // one bar at a time, while recording
    void update(int playing_bar, int loudness);  // -1: not playing
    lv_obj_t *obj() const { return box_; }

private:
    lv_obj_t *box_ = nullptr, *kirby_ = nullptr, *sound_ = nullptr;
    int bars_[BARS] = {}, at_ = -1;
    uint32_t mouth_ = 0;
    bool open_ = false;
};

// Plays a voice note and keeps its panel in step.
class VoicePlayer {
public:
    void create(lv_obj_t *parent, int y) { panel.create(parent, y); }
    void load(const Voice &v) { voice_ = v; panel.show_all(v); }
    void toggle();   // play from the start, or stop
    void stop() { if (playing_) sound_voice_quiet(); playing_ = false; }
    void update();
    bool playing() const { return playing_; }
    int ms() const { return voice_ms(voice_); }
    VoicePanel panel;

private:
    static void sound_voice_quiet();
    Voice voice_;
    bool playing_ = false;
};

void voice_screen_create(Brain &);
void voice_screen_update(Brain &);
void voice_screen_released();           // the finger came off
void voice_screen_close();
bool voice_screen_open();
void voice_button_create(lv_obj_t *page, int x, int y, int w, int h, const char *text = "Hold to talk");
