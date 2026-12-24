#include "../core/dates.h"
#include "pages.h"

static constexpr int DAYS = 4;
static lv_obj_t *city, *status, *unit, *icon, *word, *no_weather, *no_forecast;
static Digits temperature;
static struct Row { lv_obj_t *box, *day, *icon, *word, *hi, *lo; } rows[DAYS];

const char *sky_name(Sky s) {
    static const char *const names[] = {"SUNNY", "RAINY", "BREEZY", "SNOWY", "CLOUDY"};
    return names[(int)s];
}

static void create(Brain &, lv_obj_t *page, lv_obj_t *upper) {
    picture(page, &cloud_mid_sprite, 18, 262);
    picture(page, &cloud_small_sprite, 190, 252);
    picture(page, &cloud_mid_sprite, 338, 264);
    bob(picture(page, &star_sprite, 92, 214), 214);
    room_name(page, 1, "WEATHER");

    city = label(page, "", COLOR_CREAM);
    lv_obj_set_width(city, 270);
    lv_label_set_long_mode(city, LV_LABEL_LONG_DOT);
    lv_obj_set_height(city, 16);
    status = label(page, "", COLOR_CREAM);
    corner(city, false, 0);
    corner(status, false, 1);
    corner(label(page, "^ FORECAST", COLOR_PINK), true, 0);

    temperature.create(page, SCREEN_W / 2 - 14, 64, "00");
    unit = label(page, "F", COLOR_GOLD, true);
    icon = picture(page, weather_sprite(Sky::Cloud, true), 0, 172);
    word = label(page, "", COLOR_CREAM, true);

    no_weather = label(page, "", COLOR_CREAM, true);
    lv_obj_align(no_weather, LV_ALIGN_CENTER, 0, -20);

    corner(label(upper, "v TODAY", COLOR_PINK), true, 0);
    for (int i = 0; i < DAYS; i++) {
        Row &r = rows[i];
        r.box = box(upper, 24, 44 + i * 66, SCREEN_W - 48, 62);
        r.day = label(r.box, "", COLOR_CREAM, true);
        r.icon = picture(r.box, weather_sprite(Sky::Cloud, false), 100, 12);
        r.word = label(r.box, "", COLOR_CREAM);
        r.hi = label(r.box, "", COLOR_GOLD, true);
        r.lo = label(r.box, "", COLOR_CREAM);
        lv_obj_align(r.day, LV_ALIGN_LEFT_MID, 0, -3);
        lv_obj_align(r.word, LV_ALIGN_LEFT_MID, 148, -3);
        lv_obj_align(r.hi, LV_ALIGN_RIGHT_MID, -72, -3);
        lv_obj_align(r.lo, LV_ALIGN_RIGHT_MID, 0, -3);
        if (i < DAYS - 1) {
            lv_obj_t *line = box(r.box, 0, 60, SCREEN_W - 48, 1);
            lv_obj_set_style_bg_color(line, COLOR_GOLD, 0);
            lv_obj_set_style_bg_opa(line, LV_OPA_40, 0);
        }
    }
    no_forecast = label(upper, "NO FORECAST YET", COLOR_CREAM);
    lv_obj_align(no_forecast, LV_ALIGN_CENTER, 0, 0);
}

static void update(Brain &b) {
    // Old weather keeps showing, with its age in the corner.
    const bool have = b.weather.has_now();
    set_text(status, have ? b.weather_status() : "");
    set_text(no_weather, have ? "" : b.weather_status());

    static unsigned seen = ~0u;
    static int seen_day = -1;
    struct tm t;
    const int today = b.local_time(t) ? day_number(t) : 0;
    if (seen == b.weather.version() && seen_day == today) return;
    seen = b.weather.version();
    seen_day = today;

    const bool known = b.weather.has_now();
    for (lv_obj_t *o : {temperature.obj(), unit, icon, word}) show(o, known);
    set_text(city, known ? b.weather.current().city : "WEATHER");
    if (known) {
        const WeatherNow &w = b.weather.current();
        temperature.set(std::to_string(w.temp_f));
        lv_obj_set_pos(unit, SCREEN_W / 2 - 14 + temperature.width() / 2 + 8, 68);
        lv_img_set_src(icon, weather_sprite(w.sky, true));
        set_text(word, sky_name(w.sky));
        const int x = (SCREEN_W - 64 - 12 - (int)strlen(sky_name(w.sky)) * 24) / 2;
        lv_obj_set_x(icon, x);
        lv_obj_set_pos(word, x + 76, 192);
    }

    static const char *const week[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    const auto days = b.weather.days_after(today, DAYS);
    show(no_forecast, days.empty());
    for (int i = 0; i < DAYS; i++) {
        Row &r = rows[i];
        show(r.box, i < (int)days.size());
        if (i >= (int)days.size()) continue;
        set_text(r.day, week[weekday_of(days[i].day)]);
        lv_img_set_src(r.icon, weather_sprite(days[i].sky, false));
        set_text(r.word, sky_name(days[i].sky));
        set_text(r.hi, std::to_string(days[i].hi_f));
        set_text(r.lo, std::to_string(days[i].lo_f));
    }
}

const Page weather_page = {create, update};
