// What someone wakes up to when a voice note was left for their morning, and
// the page in More for leaving one and hearing the kept ones again.
#pragma once
#include "more.h"

extern const FeatureScreen morning_voice_page;

// Opens by itself when there is something to play. It lies under the ringing
// screen, the night clock and the voice recorder, so it can never cover them.
void morning_voice_update(Brain &);
bool morning_voice_open();
