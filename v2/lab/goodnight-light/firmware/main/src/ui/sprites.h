// Pictures. Kirby and the icons are v1's, unchanged, and shown at double size.
#pragma once
#include <lvgl.h>
#include "../core/mood.h"
#include "../core/weather.h"

enum class Pose { Idle, Blink, Wave, Wave2, Inhale, Squash };
constexpr int KIRBY_SIZE = 128;

// Call once, after lv_init(). Returns false if memory ran out.
bool sprites_init();

const lv_img_dsc_t *kirby_sprite(Pose p);
// The owner's own drawings for a mood, from v2/poses. count is 0 if there are none.
struct PoseSet { const lv_img_dsc_t *frames; int count, ms; };
PoseSet own_poses(Feeling f);

const lv_img_dsc_t *digit_sprite(char c);
const lv_img_dsc_t *weather_sprite(Sky s, bool large);  // 64 or 32 pixels

const lv_img_dsc_t *sky_sprite(int room);  // both pages of a room, one above the other

extern lv_img_dsc_t star_sprite, chevron_up_sprite, chevron_down_sprite;
extern lv_img_dsc_t cloud_big_sprite, cloud_mid_sprite, cloud_small_sprite;
