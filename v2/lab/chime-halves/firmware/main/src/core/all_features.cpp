#include "chime_halves.h"
#include "feature.h"

void install_features(Features &all) {
    all.add(std::make_unique<ChimeHalves>());
}
