#include "sprites.h"
#include <cstdlib>
#include <cstring>
#include "art_clouds.h"
#include "art_digits.h"
#include "art_poses.h"
#include "art_sky.h"
#include "kirby_sprite.h"

lv_img_dsc_t star_sprite, chevron_up_sprite, chevron_down_sprite;
lv_img_dsc_t cloud_big_sprite, cloud_mid_sprite, cloud_small_sprite;
static lv_img_dsc_t kirby[6], weather_big[5], sky[SKY_ROOMS];

// Each pixel becomes 2 x 2. On the board this lands in PSRAM.
static bool doubled(const lv_img_dsc_t &from, lv_img_dsc_t &to) {
    const int w = from.header.w, h = from.header.h, bytes = 3;  // colour and alpha
    uint8_t *data = (uint8_t *)malloc(w * h * 4 * bytes);
    if (!data) return false;
    uint8_t *out = data;
    for (int y = 0; y < h * 2; y++)
        for (int x = 0; x < w * 2; x++, out += bytes)
            memcpy(out, from.data + ((y / 2) * w + x / 2) * bytes, bytes);
    to = from;
    to.header.w = w * 2;
    to.header.h = h * 2;
    to.data_size = w * h * 4 * bytes;
    to.data = data;
    return true;
}

static lv_img_dsc_t own[OWN_POSES + 1];

static bool sky_unpack() {
    const size_t room = (size_t)SKY_W * SKY_H, pixels = room * SKY_ROOMS;
    uint16_t *data = (uint16_t *)malloc(pixels * 2);
    if (!data) return false;
    size_t at = 0;
    const size_t words = sizeof(sky_packed) / 2;
    for (size_t i = 0; i < words;) {
        const uint16_t word = sky_packed[i++];
        size_t n = word & 0x7FFF;
        if (at + n > pixels) break;
        if (word & 0x8000) {
            for (; n; n--, at++) data[at] = data[at - 4];
        } else {
            memcpy(data + at, sky_packed + i, n * 2);
            at += n;
            i += n;
        }
    }
    for (int i = 0; i < SKY_ROOMS; i++) {
        sky[i].header.cf = LV_IMG_CF_TRUE_COLOR;
        sky[i].header.w = SKY_W;
        sky[i].header.h = SKY_H;
        sky[i].data_size = room * 2;
        sky[i].data = (const uint8_t *)(data + i * room);
    }
    return at == pixels;
}

bool sprites_init() {
    static const lv_img_dsc_t *const poses[] = {&kirby_spr_idle, &kirby_spr_blink, &kirby_spr_wave,
                                                &kirby_spr_wave2, &kirby_spr_inhale, &kirby_spr_squash};
    static const lv_img_dsc_t *const icons[] = {&wx_sun_spr32, &wx_rain_spr32, &wx_wind_spr32,
                                                &wx_snow_spr32, &wx_cloud_spr32};
    bool ok = sky_unpack();
    for (int i = 0; i < 6; i++) ok = ok && doubled(*poses[i], kirby[i]);
    for (int i = 0; i < 5; i++) ok = ok && doubled(*icons[i], weather_big[i]);
    for (int i = 0; i < OWN_POSES; i++) {  // 64 pixels are doubled like Kirby. 128 are used as they are
        own[i] = own_art[i];
        if (own_art[i].header.w < KIRBY_SIZE) ok = ok && doubled(own_art[i], own[i]);
    }
    return ok && doubled(warp_star_spr, star_sprite) && doubled(chev_up_spr, chevron_up_sprite) &&
           doubled(chev_dn_spr, chevron_down_sprite) && doubled(cloud_big, cloud_big_sprite) &&
           doubled(cloud_mid, cloud_mid_sprite) && doubled(cloud_small, cloud_small_sprite);
}

const lv_img_dsc_t *sky_sprite(int room) { return &sky[room % SKY_ROOMS]; }
const lv_img_dsc_t *kirby_sprite(Pose p) { return &kirby[(int)p]; }

PoseSet own_poses(Feeling f) {
    const OwnSet &s = own_sets[(int)f];
    return {own + s.first, s.count, s.ms};
}

const lv_img_dsc_t *weather_sprite(Sky s, bool large) {
    static const lv_img_dsc_t *const small[] = {&wx_sun_spr32, &wx_rain_spr32, &wx_wind_spr32,
                                                &wx_snow_spr32, &wx_cloud_spr32};
    return large ? &weather_big[(int)s] : small[(int)s];
}

const lv_img_dsc_t *digit_sprite(char c) {
    static const lv_img_dsc_t *const digits[] = {&digit_0, &digit_1, &digit_2, &digit_3, &digit_4,
                                                 &digit_5, &digit_6, &digit_7, &digit_8, &digit_9};
    if (c >= '0' && c <= '9') return digits[c - '0'];
    return c == ':' ? &digit_colon : c == '.' ? &digit_dot : &digit_dash;
}
