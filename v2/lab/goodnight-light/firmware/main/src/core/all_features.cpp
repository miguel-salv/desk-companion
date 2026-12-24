#include "feature.h"
#include "goodnight_light.h"

void install_features(Features &all) {
    all.add(std::make_unique<GoodnightLight>());
}
