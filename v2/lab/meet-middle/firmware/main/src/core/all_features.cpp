#include "feature.h"
#include "meet_middle.h"

void install_features(Features &all) {
    all.add(std::make_unique<MeetMiddle>());
}
