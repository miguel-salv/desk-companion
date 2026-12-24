#include "feature.h"
#include "morning_voice.h"

void install_features(Features &all) {
    all.add(std::make_unique<MorningVoice>());
}
