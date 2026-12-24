#include "feature.h"
#include "next_time.h"

void install_features(Features &all) {
    all.add(std::make_unique<NextTime>());
}
