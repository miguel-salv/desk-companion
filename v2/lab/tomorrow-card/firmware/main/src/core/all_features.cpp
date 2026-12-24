#include "feature.h"
#include "tomorrow_card.h"

void install_features(Features &all) {
    all.add(std::make_unique<TomorrowCard>());
}
