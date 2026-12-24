// Made by v2/tools/gen_poses.py from v2/poses. Don't edit by hand.
#pragma once
#include <lvgl.h>

constexpr int OWN_POSES = 0;
static const lv_img_dsc_t own_art[OWN_POSES + 1] = {
    {},
};
struct OwnSet { int first, count, ms; };  // one for each Feeling, in order
static const OwnSet own_sets[11] = {
    {0, 0, 250},  // calm
    {0, 0, 250},  // sunny
    {0, 0, 250},  // windy
    {0, 0, 250},  // wet
    {0, 0, 250},  // cold
    {0, 0, 250},  // drowsy
    {0, 0, 250},  // sleepy
    {0, 0, 250},  // lonely
    {0, 0, 250},  // happy
    {0, 0, 250},  // excited
    {0, 0, 250},  // puffed
};
