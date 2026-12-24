#include <ctime>
#include "letters.h"
#include "pages.h"
#include "setup_screen.h"
#include "voice_screen.h"
#include "../core/weather_way.h"

static lv_obj_t *presence, *delivery, *ampm, *about, *ahead, *visit, *badge;
static Digits digits;

lv_obj_t *new_badge(Brain &b, lv_obj_t *page) {
    lv_obj_t *o = button(page, "1 NEW", 356, 250, 112, 38, Fill::Red, [&b] { b.pal.read_next(); }, false);
    show(o, false);
    return o;
}
void update_badge(Brain &b, lv_obj_t *o) {
    const int n = b.pal.unread();
    show(o, n > 0);
    if (n) set_text(lv_obj_get_child(o, 0), std::to_string(n) + " NEW");
}

static void create(Brain &b, lv_obj_t *page, lv_obj_t *above) {
    settings_page_create(b, above);
    picture(page, &cloud_small_sprite, 386, 262);
    room_name(page, FRIEND_ROOM, "FRIEND");
    presence = label(page, "", COLOR_CREAM);
    delivery = label(page, "", COLOR_PINK);
    corner(presence, false, 0);
    lv_obj_align(delivery, LV_ALIGN_TOP_RIGHT, -MARGIN, 297);
    corner(label(page, "^ SETTINGS", COLOR_PINK), true, 0);

    const int cx = SCREEN_W / 2 - 17;
    digits.create(page, cx, 40, "--:--");
    ampm = label(page, " \n ", COLOR_GOLD, true);
    lv_obj_set_style_text_line_space(ampm, 4, 0);
    lv_obj_set_pos(ampm, cx + digits.width() / 2 + 10, 40 + DIGITS_H - 52);
    about = label(page, "", COLOR_CREAM);
    lv_obj_align(about, LV_ALIGN_TOP_MID, 0, 146);
    ahead = label(page, "", COLOR_PINK);
    lv_obj_align(ahead, LV_ALIGN_TOP_MID, 0, 167);

    const int w = 108, gap = 8, y = 188;
    int x = MARGIN;
    auto add = [&](const char *text, std::function<void()> tapped) {
        lv_obj_t *o = button(page, text, x, y, w, 48, Fill::Pink, std::move(tapped), false);
        x += w + gap;
        return o;
    };
    add("Hi", [&b] { b.say_hi(); });
    add("Note", [] { letters_write_note(); });
    add("Doodle", [] { letters_draw(); });
    visit = add("Visit", [&b] { if (b.send_kirby()) ui_go(0); });
    voice_button_create(page, MARGIN, 244, 336, 46);
    badge = new_badge(b, page);
}

static std::string upper(std::string s) {
    for (char &c : s) c = (char)toupper((unsigned char)c);
    return s;
}

static void update(Brain &b) {
    const int64_t utc = b.utc();
    set_text(presence, b.pal.presence(utc));
    set_text(delivery, b.pal.delivery(b.now()));
    update_badge(b, badge);
    settings_page_update(b);

    const TheirStatus &s = b.pal.theirs();
    set_text(ahead, WeatherWay::theirs(b));
    if (s.at_utc && utc) {
        static const char *const week[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        const time_t there = (time_t)(utc + s.utc_offset_min * 60);
        struct tm t;
        gmtime_r(&there, &t);
        char time[8];
        snprintf(time, sizeof time, "%02d:%02d", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
        digits.set(time);
        set_text(ampm, t.tm_hour >= 12 ? "P\nM" : "A\nM");
        std::string line = week[t.tm_wday];
        if (s.has_weather) line += "  " + upper(s.city.substr(0, 12)) + "  " + std::to_string(s.temp_f) + "F " + sky_name(s.sky);
        set_text(about, line);
    } else {
        digits.set("--:--");
        set_text(ampm, " \n ");
        set_text(about, b.pal.link.pairing().ready() ? "WAITING TO HEAR FROM THEM" : "PAIR THE TWO CLOCKS FIRST");
    }

    static int seen = -1;
    if (seen != b.pal.kirby_away()) {
        seen = b.pal.kirby_away();
        button_set(visit, seen ? "Away" : "Visit", seen ? Fill::Gold : Fill::Pink);
    }
}

const Page friend_page = {create, update};
