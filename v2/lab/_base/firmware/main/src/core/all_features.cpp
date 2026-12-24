#include "example.h"
#include "feature.h"

void install_features(Features &all) {
    all.add(std::make_unique<Example>());
}
