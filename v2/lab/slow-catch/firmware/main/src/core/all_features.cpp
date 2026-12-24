#include "feature.h"
#include "slow_catch.h"

void install_features(Features &all) {
    all.add(std::make_unique<SlowCatch>());
}
