#include "../core/dates.h"
#include "pages.h"

static constexpr int DAYS = 4;
static lv_obj_t *city, *status, *unit, *icon, *word, *no_weather, *weather_help, *no_forecast, *forecast_help, *forecast_age, *high, *low;
static Digits temperature;
static struct Row { lv_obj_t *box, *day, *icon, *word, *hi, *lo; } rows[DAYS];

const char *sky_name(Sky s) {
    static const char *const names[] = {"SUNNY", "RAINY", "BREEZY", "SNOWY", "CLOUDY"};
    return names[(int)s];
}

static constexpr int CITY_W = 268, LOW_W = 92;

static lv_obj_t *help(lv_obj_t *parent, int y) {
    lv_obj_t *l = centred(label(parent, "", COLOR_CREAM), y);
    lv_obj_set_style_text_line_space(l, 8, 0);
    return l;
}

static void create(Brain &, lv_obj_t *page, lv_obj_t *upper) {
    picture(page, &cloud_mid_sprite, 12, 246);
    picture(page, &cloud_small_sprite, 204, 256);
    picture(page, &cloud_mid_sprite, 344, 246);
    bob(picture(page, &star_sprite, 60, 200), 200);
    room_name(page, 1, "WEATHER");

    city = label(page, "", COLOR_CREAM, true);
    lv_obj_set_width(city, CITY_W);
    lv_label_set_long_mode(city, LV_LABEL_LONG_DOT);
    status = label(page, "", COLOR_GOLD, true);
    lv_obj_set_pos(status, MARGIN, 44);
    nav(page, "FORECAST", true);

    temperature.create(page, SCREEN_W / 2 - 14, 74, "00");
    unit = label(page, "F", COLOR_GOLD, true);
    icon = picture(page, weather_sprite(Sky::Cloud, true), 0, 178);
    word = label(page, "", COLOR_CREAM, true);

    no_weather = centred(label(page, "", COLOR_CREAM, true), 116);
    weather_help = help(page, 156);

    nav(upper, "TODAY", false);
    corner(label(upper, "NEXT DAYS", COLOR_CREAM, true), false, 0);
    forecast_age = label(upper, "", COLOR_GOLD);
    lv_obj_set_pos(forecast_age, MARGIN, 46);
    high = label(upper, "HIGH", COLOR_GOLD);
    low = label(upper, "LOW", COLOR_CREAM);
    to_right(high, 46, LOW_W);
    to_right(low, 46);
    for (int i = 0; i < DAYS; i++) {
        Row &r = rows[i];
        r.box = box(upper, MARGIN, 66 + i * 61, SCREEN_W - 2 * MARGIN, 60);
        r.day = label(r.box, "", COLOR_CREAM, true);
        r.icon = picture(r.box, weather_sprite(Sky::Cloud, false), 86, 14);
        r.word = label(r.box, "", COLOR_CREAM, true);
        r.hi = label(r.box, "", COLOR_GOLD, true);
        r.lo = label(r.box, "", COLOR_CREAM, true);
        lv_obj_align(r.day, LV_ALIGN_LEFT_MID, 0, 2);
        lv_obj_align(r.word, LV_ALIGN_LEFT_MID, 132, 2);
        lv_obj_align(r.hi, LV_ALIGN_RIGHT_MID, 8 - LOW_W, 2);
        lv_obj_align(r.lo, LV_ALIGN_RIGHT_MID, 8, 2);
        if (i < DAYS - 1) {
            lv_obj_t *line = box(r.box, 0, 59, SCREEN_W - 2 * MARGIN, 1);
            lv_obj_set_style_bg_color(line, COLOR_GOLD, 0);
            lv_obj_set_style_bg_opa(line, LV_OPA_40, 0);
        }
    }
    no_forecast = centred(label(upper, "", COLOR_CREAM, true), 116);
    forecast_help = help(upper, 156);
}

static void update(Brain &b) {
    // Old weather keeps showing, with its age in the corner.
    const bool have = b.weather.has_now();
    set_text(status, have ? b.weather_status() : "");
    set_text(forecast_age, b.forecast_status());
    set_text(no_weather, have ? "" : b.weather_status());
    set_text(weather_help, b.weather_help());
    // Without today's weather, the reason is the same for both pages.
    set_text(no_forecast, have ? "NO FORECAST YET" : b.weather_status());
    set_text(forecast_help, have ? "TRYING AGAIN SOON." : b.weather_help());

    static unsigned seen = ~0u;
    static int seen_day = -1;
    struct tm t;
    const int today = b.local_time(t) ? day_number(t) : 0;
    if (seen == b.weather.version() && seen_day == today) return;
    seen = b.weather.version();
    seen_day = today;

    const bool known = b.weather.has_now();
    for (lv_obj_t *o : {temperature.obj(), unit, icon, word}) show(o, known);
    // Most names fit in large letters. Long ones get small letters before being cut.
    const std::string name = known ? b.weather.current().city : "WEATHER";
    const bool fits = (int)name.size() * 24 <= CITY_W;
    lv_obj_set_style_text_font(city, fits ? &phos_font_24 : &phos_font_16, 0);
    lv_obj_set_height(city, fits ? 24 : 16);
    lv_obj_set_pos(city, MARGIN, fits ? MARGIN : MARGIN + 4);
    set_text(city, name);
    if (known) {
        const WeatherNow &w = b.weather.current();
        temperature.set(std::to_string(w.temp_f));
        lv_obj_set_pos(unit, SCREEN_W / 2 - 14 + temperature.width() / 2 + 8, 78);
        lv_img_set_src(icon, weather_sprite(w.sky, true));
        set_text(word, sky_name(w.sky));
        const int x = (SCREEN_W - 64 - 12 - (int)strlen(sky_name(w.sky)) * 24) / 2;
        lv_obj_set_x(icon, x);
        lv_obj_set_pos(word, x + 76, 198);
    }

    static const char *const week[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    const auto days = b.weather.days_after(today, DAYS);
    for (lv_obj_t *o : {no_forecast, forecast_help}) show(o, days.empty());
    for (lv_obj_t *o : {high, low}) show(o, !days.empty());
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
