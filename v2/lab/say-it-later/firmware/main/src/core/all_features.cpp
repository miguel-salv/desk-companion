#include "feature.h"
#include "say_later.h"

void install_features(Features &all) {
    all.add(std::make_unique<SayLater>());
}
