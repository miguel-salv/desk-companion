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
    void destroy();  // before deleting the page he is on
    void feel(Feeling f);
    void wave();
    void hop();
    void pose(Pose p, int ms);     // strike one of his poses for a moment
    void still(bool yes) { still_ = yes; }  // stop floating, to watch something
    void set_x(int x) { lv_obj_set_x(img_, x); }
    void travel(int from, int to);  // hops along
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
    lv_timer_t *timer_ = nullptr;
    int y_ = 0, home_ = 0;
    bool lively_ = false;
    Feeling feeling_ = Feeling::Calm;
    const Frame *frames_ = nullptr;
    int count_ = 0, at_ = 0;
    uint32_t frame_start_ = 0, float_start_ = 0, hop_start_ = 0, last_tick_ = 0;
    uint32_t next_blink_ = 0, next_act_ = 0, shiver_until_ = 0, feeling_since_ = 0;
    float rise_ = 4, sink_ = 0, lean_ = 0;  // ease towards the mood's own
    Frame one_ = {Pose::Idle, 0};
    bool hopping_ = false, travelling_ = false, still_ = false;
    int from_ = 0, to_ = 0;
    uint32_t travel_start_ = 0;
    std::function<void()> tapped_;
    const lv_img_dsc_t *shown_ = nullptr;
};
