#ifndef KIRBY_FONT_H
#define KIRBY_FONT_H

#ifdef __cplusplus
extern "C" {
#endif
LV_FONT_DECLARE(kirby_font_48);
LV_FONT_DECLARE(phos_font_8);
LV_FONT_DECLARE(phos_font_16);
#ifdef __cplusplus
}
#endif
#define KIRBY_FONT_CLOCK   (&kirby_font_48)
#define KIRBY_FONT_LARGE   (&phos_font_16)
#define KIRBY_FONT_MEDIUM  (&phos_font_16)
#define KIRBY_FONT_SMALL   (&phos_font_8)
#endif
