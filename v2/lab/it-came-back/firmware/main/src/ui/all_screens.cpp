#include "more.h"

extern const FeatureScreen back_screen;  // it_came_back_screen.cpp

void install_screens() {
    more_add(&back_screen);
}
