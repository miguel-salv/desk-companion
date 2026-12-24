#include "feature.h"
#include "odd_star.h"

void install_features(Features &all) {
    all.add(std::make_unique<OddStars>());
}
