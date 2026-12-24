#include "../core/example.h"
#include "more.h"

static lv_obj_t *count;
static Example &example(Brain &b) { return *(Example *)b.features.find("ex"); }

static void create(Brain &b, lv_obj_t *page) {
    corner_title(page, "EXAMPLE");
    count = label(page, "", COLOR_GOLD, true);
    lv_obj_align(count, LV_ALIGN_TOP_MID, 0, 110);
    button(page, "Add one", 140, 190, 200, 52, Fill::Pink, [&b] { example(b).add_one(b.platform()); });
}
static void update(Brain &b) { set_text(count, "YOU " + std::to_string(example(b).mine()) + "  THEM " + std::to_string(example(b).theirs())); }
static void close(Brain &) {}

static const FeatureScreen example_screen = {"ex", "Example", create, update, close};

void install_screens() {
    more_add(&example_screen);
}
