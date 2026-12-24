#include "next_time_glance.h"
#include "../audio/sound.h"
#include "../core/next_time.h"
#include "more.h"

static lv_obj_t *spot, *what, *when, *banner, *banner_text;

// Our own sounds. None of them loops, and only a call's reminder can come at
// night, when this clock's owner has switched it on.
static const Note ask_notes[]  = {{587, 90, 4}, {740, 90, 4}, {0, 40, 0}, {880, 200, 4}};
static const Note good_notes[] = {{587, 80, 5}, {740, 80, 5}, {880, 80, 5}, {0, 40, 0}, {1109, 90, 5}, {1175, 240, 5}};
static const Note soft_notes[] = {{698, 140, 3}, {587, 220, 3}};
static const Note soon_notes[] = {{880, 130, 5}, {1175, 130, 5}, {0, 160, 0}, {880, 130, 5}, {1175, 130, 5}, {0, 160, 0}, {1397, 320, 5}};

static NextTime *feature(Brain &b) { return b.features.off() ? nullptr : (NextTime *)b.features.find("next"); }

void next_glance_create(Brain &, lv_obj_t *page) {
    spot = box(page, 312, 156, 162, 56);
    lv_obj_add_flag(spot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(spot, 8);
    lv_obj_add_event_cb(spot, [](lv_event_t *) { sound_play(Sfx::Click); more_show("next"); }, LV_EVENT_CLICKED, nullptr);
    what = label(spot, "", COLOR_CREAM);
    when = label(spot, "", COLOR_GOLD);
    lv_obj_align(what, LV_ALIGN_TOP_RIGHT, -6, 6);
    lv_obj_align(when, LV_ALIGN_TOP_RIGHT, -6, 30);
    show(spot, false);

    banner = box(lv_layer_top(), 0, 0, SCREEN_W, 40);
    lv_obj_add_flag(banner, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(banner, [](lv_event_t *) { more_show("next"); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_set_style_bg_color(banner, lv_color_make(111, 62, 87), 0);
    lv_obj_set_style_bg_opa(banner, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(banner, COLOR_GOLD, 0);
    lv_obj_set_style_border_width(banner, 2, 0);
    banner_text = label(banner, "", COLOR_CREAM);
    lv_obj_center(banner_text);
    show(banner, false);
}

void next_glance_update(Brain &b) {
    NextTime *n = feature(b);
    show(banner, n && !n->toast().empty());
    if (!n) { show(spot, false); return; }
    if (!n->toast().empty()) set_text(banner_text, n->toast());
    switch (n->take_chime()) {
        case NextTime::Chime::Ask:  sound_notes(ask_notes, 4); break;
        case NextTime::Chime::Good: sound_notes(good_notes, 6); break;
        case NextTime::Chime::Soft: sound_notes(soft_notes, 2); break;
        case NextTime::Chime::Soon: sound_notes(soon_notes, 7); break;
        case NextTime::Chime::None: break;
    }
    static uint32_t last = 0;
    static unsigned seen = 0;
    if (seen == n->version() && lv_tick_elaps(last) < 1000) return;
    last = lv_tick_get();
    seen = n->version();
    const NextTime::Glance g = n->glance(b.utc());
    show(spot, !g.what.empty());
    if (g.what.empty()) return;
    set_text(what, g.what);
    set_text(when, g.when);
    static int asked = -1;
    if (asked != g.ask) lv_obj_set_style_text_color(what, (asked = g.ask) ? COLOR_PINK : COLOR_CREAM, 0);
}
