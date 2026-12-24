// Shared by the two halves of the odd star's screens.
#pragma once
#include "../core/brain.h"
#include "../core/odd_star.h"
#include "widgets.h"

lv_color_t odd_colour(int i);  // gold, pink, blue, cream
void odd_dot(lv_draw_ctx_t *ctx, int x, int y, lv_color_t c);
void odd_paint(lv_draw_ctx_t *ctx, int x, int y, const OddLook &l);
std::string odd_day(Brain &b, int64_t utc);  // "TODAY", "TUESDAY", "DEC 18" or ""
inline OddStars &odd_stars(Brain &b) { return *(OddStars *)b.features.find("odd"); }

void odd_star_compose(int page, int x, int y);         // opens the words
void odd_star_hidden(int page, int x, int y, bool theirs);  // they were hidden: say so
