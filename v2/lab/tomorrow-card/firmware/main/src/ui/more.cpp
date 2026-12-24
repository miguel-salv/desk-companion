#include "more.h"
#include <vector>
#include "pages.h"

static std::vector<const FeatureScreen *> screens;
static Brain *brain;
static lv_obj_t *room, *holder, *sorry, *retry;
static std::vector<lv_obj_t *> tiles, notes;
static const FeatureScreen *current = nullptr;
static bool leaving = false;

void corner_title(lv_obj_t *page, const char *text) { corner(label(page, text, COLOR_CREAM), false, 0); }

void more_add(const FeatureScreen *s) { screens.push_back(s); }
bool more_open() { return current != nullptr; }
const char *more_open_tag() { return current ? current->tag : ""; }
bool more_stays() { return current && current->stays; }

bool more_show(const std::string &tag) {
    if (brain->features.off()) return false;
    for (const FeatureScreen *s : screens) {
        if (tag != s->tag) continue;
        if (current == s) return true;
        more_close();
        current = s;
        leaving = false;
        lv_obj_clean(holder);
        picture(holder, sky_sprite(1), 0, -SCREEN_H);
        s->create(*brain, holder);
        button(holder, "Back", 396, 6, 76, 36, Fill::Bronze, [] { leaving = true; }, false);
        show(holder, true);
        s->update(*brain);
        return true;
    }
    return false;
}

void more_close() {
    if (!current) return;
    current->close(*brain);
    current = nullptr;
    lv_obj_clean(holder);
    show(holder, false);
    brain->feature_busy(false);
}

bool more_pointer(bool down, int x, int y) {
    if (!current || !current->pointer) return false;
    current->pointer(*brain, down, x, y);
    return true;
}

void more_create(Brain &b, lv_obj_t *page) {
    brain = &b;
    if (screens.empty()) install_screens();
    room = page;
    room_name(page, MORE_ROOM, "MORE");
    const int n = (int)screens.size(), columns = n > 6 ? 3 : 2, gap = 12;
    const int rows = (n + columns - 1) / columns, w = (SCREEN_W - 2 * MARGIN - gap * (columns - 1)) / columns;
    const int h = rows ? LV_MIN(76, (280 - gap * (rows - 1)) / rows) : 0;
    for (int i = 0; i < n; i++) {
        const std::string tag = screens[i]->tag;
        lv_obj_t *t = button(page, screens[i]->title, MARGIN + i % columns * (w + gap), 12 + i / columns * (h + gap), w, h, Fill::Pink, [tag] { more_show(tag); }, false);
        lv_obj_t *note = label(t, "", COLOR_GOLD);
        lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -6);
        tiles.push_back(t);
        notes.push_back(note);
    }
    sorry = label(page, "THESE ARE SWITCHED OFF, BECAUSE\nTHE CLOCK KEPT RESTARTING.\nTHE TIME AND ALARM ARE FINE.", COLOR_CREAM);
    lv_obj_set_style_text_line_space(sorry, 8, 0);
    lv_obj_align(sorry, LV_ALIGN_TOP_MID, 0, 70);
    retry = button(page, "Try again", 140, 180, 200, 52, Fill::Pink, [&b] { b.features.try_again(b.platform(), b); });
    holder = box(lv_scr_act(), 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_add_flag(holder, LV_OBJ_FLAG_CLICKABLE);
    show(holder, false);
}

void more_update(Brain &b) {
    if (leaving) { leaving = false; more_close(); }
    const bool off = b.features.off();
    show(sorry, off);
    show(retry, off);
    for (size_t i = 0; i < tiles.size(); i++) {
        show(tiles[i], !off);
        Feature *f = b.features.find(screens[i]->tag);
        const std::string news = f && !off ? f->news(b) : "";
        set_text(notes[i], news);
        lv_obj_align(lv_obj_get_child(tiles[i], 0), LV_ALIGN_CENTER, 0, news.empty() ? 0 : -8);
    }
    if (current) current->update(b);
}
