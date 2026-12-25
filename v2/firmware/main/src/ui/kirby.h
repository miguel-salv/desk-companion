// Kirby on the screen. Plays v1's six sprites, and the owner's own poses from
// v2/poses where there are any. How he feels sets how he moves.
#pragma once
#include <lvgl.h>
#include "../core/mood.h"
#include "widgets.h"

class Kirby {
public:
    // lively adds floating, waves, moods and tapping. Without it, just blinks.
    void create(lv_obj_t *parent, int x, int y, bool lively, std::function<void()> tapped = nullptr);
    void feel(Feeling f);
    void wave();
    void hop();
    void set_x(int x) { lv_obj_set_x(img_, x); }
    void travel(int from, int to);  // hops along
    void stay_put() { still_ = true; }  // there is something beside him: no leaning or swaying
    void visible(bool yes) { travelling_ = false; show(img_, yes); }
    bool travelling() const { return travelling_; }

private:
    struct Frame { Pose pose; int ms; };
    struct Manner;
    static const Manner manners[FEELINGS];
    void play(const Frame *frames, int count);
    void tapped();
    void act();     // whatever this mood does now and then
    void tick();

    lv_obj_t *img_ = nullptr;
    int y_ = 0, home_ = 0;
    bool lively_ = false, still_ = false;
    Feeling feeling_ = Feeling::Calm;
    const Frame *frames_ = nullptr;
    int count_ = 0, at_ = 0;
    uint32_t frame_start_ = 0, float_start_ = 0, hop_start_ = 0, last_tick_ = 0;
    uint32_t next_blink_ = 0, next_act_ = 0, shiver_until_ = 0, feeling_since_ = 0;
    float rise_ = 4, sink_ = 0, lean_ = 0;  // ease towards the mood's own
    bool hopping_ = false, travelling_ = false;
    int from_ = 0, to_ = 0;
    uint32_t travel_start_ = 0;
    std::function<void()> tapped_;
    const lv_img_dsc_t *shown_ = nullptr;
};
