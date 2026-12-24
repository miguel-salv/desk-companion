#include "feature.h"
#include "it_came_back.h"

void install_features(Features &all) {
    all.add(std::make_unique<ItCameBack>());
}
