// Tomorrow Card on the screen: the small card that stands on the clock page in
// the evening, a line on the alarm page, and the card itself.
#pragma once
#include "more.h"

extern const FeatureScreen tomorrow_card_screen;

// What will ring and when, worked out four times a second.
struct TomorrowWords { std::string corner, line, night; };
const TomorrowWords &tomorrow_words();

void tomorrow_on_clock_page(lv_obj_t *page);
void tomorrow_on_alarm_page(lv_obj_t *page);
void tomorrow_update(Brain &);         // every loop, before the pages
bool tomorrow_card_out(bool room);     // shows the small card if it's time. room: nobody is standing there
