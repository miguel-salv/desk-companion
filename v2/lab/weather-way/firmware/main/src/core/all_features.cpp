#include "feature.h"
#include "weather_way.h"

void install_features(Features &all) {
    all.add(std::make_unique<WeatherWay>());
}
