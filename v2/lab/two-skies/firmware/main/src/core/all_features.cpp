#include "feature.h"
#include "two_skies.h"

void install_features(Features &all) {
    all.add(std::make_unique<TwoSkies>());
}
