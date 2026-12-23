/*******************************************************************************
 * Size: 8 px
 * Bpp: 1
 * Opts: authored pixel HUD, hard-edged, MSB first, rows padded to bytes
 ******************************************************************************/

#include <lvgl.h>

#ifndef PHOS_FONT_8
    #define PHOS_FONT_8 1
#endif

#if PHOS_FONT_8

/*-----------------
 *    BITMAPS
 *----------------*/

static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0020 " " */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    /* U+0021 "!" */
    0x30, 0x30, 0x30, 0x30, 0x30, 0x00, 0x30, 0x00,

    /* U+0022 "\"" */
    0x48, 0x48, 0x48, 0x00, 0x00, 0x00, 0x00, 0x00,

    /* U+0023 "#" */
    0x50, 0x50, 0xf8, 0x50, 0xf8, 0x50, 0x50, 0x00,

    /* U+0024 "$" */
    0x20, 0x78, 0xa0, 0x70, 0x28, 0xf0, 0x20, 0x00,

    /* U+0025 "%" */
    0xc4, 0xc8, 0x10, 0x20, 0x40, 0x98, 0x18, 0x00,

    /* U+0026 "&" */
    0x60, 0x90, 0xa0, 0x60, 0xa8, 0x90, 0x68, 0x00,

    /* U+0027 "'" */
    0x30, 0x30, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00,

    /* U+0028 "(" */
    0x10, 0x20, 0x40, 0x40, 0x40, 0x20, 0x10, 0x00,

    /* U+0029 ")" */
    0x40, 0x20, 0x10, 0x10, 0x10, 0x20, 0x40, 0x00,

    /* U+002A "*" */
    0x00, 0x50, 0x20, 0xf8, 0x20, 0x50, 0x00, 0x00,

    /* U+002B "+" */
    0x00, 0x20, 0x20, 0xf8, 0x20, 0x20, 0x00, 0x00,

    /* U+002C "," */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x30, 0x40,

    /* U+002D "-" */
    0x00, 0x00, 0x00, 0xf8, 0x00, 0x00, 0x00, 0x00,

    /* U+002E "." */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x30, 0x00,

    /* U+002F "/" */
    0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x00, 0x00,

    /* U+0030 "0" */
    0x70, 0x88, 0x98, 0xa8, 0xc8, 0x88, 0x70, 0x00,

    /* U+0031 "1" */
    0x20, 0x60, 0x20, 0x20, 0x20, 0x20, 0x70, 0x00,

    /* U+0032 "2" */
    0x70, 0x88, 0x08, 0x10, 0x20, 0x40, 0xf8, 0x00,

    /* U+0033 "3" */
    0x70, 0x88, 0x08, 0x30, 0x08, 0x88, 0x70, 0x00,

    /* U+0034 "4" */
    0x10, 0x30, 0x50, 0x90, 0xf8, 0x10, 0x10, 0x00,

    /* U+0035 "5" */
    0xf8, 0x80, 0xf0, 0x08, 0x08, 0x88, 0x70, 0x00,

    /* U+0036 "6" */
    0x70, 0x80, 0x80, 0xf0, 0x88, 0x88, 0x70, 0x00,

    /* U+0037 "7" */
    0xf8, 0x08, 0x10, 0x20, 0x20, 0x20, 0x20, 0x00,

    /* U+0038 "8" */
    0x70, 0x88, 0x88, 0x70, 0x88, 0x88, 0x70, 0x00,

    /* U+0039 "9" */
    0x70, 0x88, 0x88, 0x78, 0x08, 0x08, 0x70, 0x00,

    /* U+003A ":" */
    0x00, 0x30, 0x30, 0x00, 0x30, 0x30, 0x00, 0x00,

    /* U+003B ";" */
    0x00, 0x30, 0x30, 0x00, 0x30, 0x30, 0x40, 0x00,

    /* U+003C "<" */
    0x00, 0x10, 0x20, 0x40, 0x20, 0x10, 0x00, 0x00,

    /* U+003D "=" */
    0x00, 0x00, 0xf8, 0x00, 0xf8, 0x00, 0x00, 0x00,

    /* U+003E ">" */
    0x00, 0x40, 0x20, 0x10, 0x20, 0x40, 0x00, 0x00,

    /* U+003F "?" */
    0x70, 0x88, 0x08, 0x10, 0x20, 0x00, 0x20, 0x00,

    /* U+0040 "@" */
    0x70, 0x88, 0xb8, 0xa8, 0xb8, 0x80, 0x70, 0x00,

    /* U+0041 "A" */
    0x70, 0x88, 0x88, 0xf8, 0x88, 0x88, 0x88, 0x00,

    /* U+0042 "B" */
    0xf0, 0x88, 0x88, 0xf0, 0x88, 0x88, 0xf0, 0x00,

    /* U+0043 "C" */
    0x70, 0x88, 0x80, 0x80, 0x80, 0x88, 0x70, 0x00,

    /* U+0044 "D" */
    0xf0, 0x88, 0x88, 0x88, 0x88, 0x88, 0xf0, 0x00,

    /* U+0045 "E" */
    0xf8, 0x80, 0x80, 0xf0, 0x80, 0x80, 0xf8, 0x00,

    /* U+0046 "F" */
    0xf8, 0x80, 0x80, 0xf0, 0x80, 0x80, 0x80, 0x00,

    /* U+0047 "G" */
    0x70, 0x88, 0x80, 0xb8, 0x88, 0x88, 0x70, 0x00,

    /* U+0048 "H" */
    0x88, 0x88, 0x88, 0xf8, 0x88, 0x88, 0x88, 0x00,

    /* U+0049 "I" */
    0x70, 0x20, 0x20, 0x20, 0x20, 0x20, 0x70, 0x00,

    /* U+004A "J" */
    0x38, 0x10, 0x10, 0x10, 0x10, 0x90, 0x60, 0x00,

    /* U+004B "K" */
    0x88, 0x90, 0xa0, 0xc0, 0xa0, 0x90, 0x88, 0x00,

    /* U+004C "L" */
    0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xf8, 0x00,

    /* U+004D "M" */
    0x88, 0xd8, 0xa8, 0xa8, 0x88, 0x88, 0x88, 0x00,

    /* U+004E "N" */
    0x88, 0xc8, 0xa8, 0xa8, 0x98, 0x88, 0x88, 0x00,

    /* U+004F "O" */
    0x70, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70, 0x00,

    /* U+0050 "P" */
    0xf0, 0x88, 0x88, 0xf0, 0x80, 0x80, 0x80, 0x00,

    /* U+0051 "Q" */
    0x70, 0x88, 0x88, 0x88, 0xa8, 0x90, 0x68, 0x00,

    /* U+0052 "R" */
    0xf0, 0x88, 0x88, 0xf0, 0xa0, 0x90, 0x88, 0x00,

    /* U+0053 "S" */
    0x70, 0x88, 0x80, 0x70, 0x08, 0x88, 0x70, 0x00,

    /* U+0054 "T" */
    0xf8, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00,

    /* U+0055 "U" */
    0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70, 0x00,

    /* U+0056 "V" */
    0x88, 0x88, 0x88, 0x88, 0x88, 0x50, 0x20, 0x00,

    /* U+0057 "W" */
    0x88, 0x88, 0x88, 0xa8, 0xa8, 0xa8, 0x50, 0x00,

    /* U+0058 "X" */
    0x88, 0x88, 0x50, 0x20, 0x50, 0x88, 0x88, 0x00,

    /* U+0059 "Y" */
    0x88, 0x88, 0x50, 0x20, 0x20, 0x20, 0x20, 0x00,

    /* U+005A "Z" */
    0xf8, 0x08, 0x10, 0x20, 0x40, 0x80, 0xf8, 0x00,

    /* U+005B "[" */
    0x70, 0x40, 0x40, 0x40, 0x40, 0x40, 0x70, 0x00,

    /* U+005C "\\" */
    0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x00, 0x00,

    /* U+005D "]" */
    0x70, 0x10, 0x10, 0x10, 0x10, 0x10, 0x70, 0x00,

    /* U+005E "^" */
    0x20, 0x50, 0x88, 0x88, 0x00, 0x00, 0x00, 0x00,

    /* U+005F "_" */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf8, 0x00,

    /* U+0060 "`" */
    0x40, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    /* U+0061 "a" */
    0x70, 0x88, 0x88, 0xf8, 0x88, 0x88, 0x88, 0x00,

    /* U+0062 "b" */
    0xf0, 0x88, 0x88, 0xf0, 0x88, 0x88, 0xf0, 0x00,

    /* U+0063 "c" */
    0x70, 0x88, 0x80, 0x80, 0x80, 0x88, 0x70, 0x00,

    /* U+0064 "d" */
    0xf0, 0x88, 0x88, 0x88, 0x88, 0x88, 0xf0, 0x00,

    /* U+0065 "e" */
    0xf8, 0x80, 0x80, 0xf0, 0x80, 0x80, 0xf8, 0x00,

    /* U+0066 "f" */
    0xf8, 0x80, 0x80, 0xf0, 0x80, 0x80, 0x80, 0x00,

    /* U+0067 "g" */
    0x70, 0x88, 0x80, 0xb8, 0x88, 0x88, 0x70, 0x00,

    /* U+0068 "h" */
    0x88, 0x88, 0x88, 0xf8, 0x88, 0x88, 0x88, 0x00,

    /* U+0069 "i" */
    0x70, 0x20, 0x20, 0x20, 0x20, 0x20, 0x70, 0x00,

    /* U+006A "j" */
    0x38, 0x10, 0x10, 0x10, 0x10, 0x90, 0x60, 0x00,

    /* U+006B "k" */
    0x88, 0x90, 0xa0, 0xc0, 0xa0, 0x90, 0x88, 0x00,

    /* U+006C "l" */
    0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xf8, 0x00,

    /* U+006D "m" */
    0x88, 0xd8, 0xa8, 0xa8, 0x88, 0x88, 0x88, 0x00,

    /* U+006E "n" */
    0x88, 0xc8, 0xa8, 0xa8, 0x98, 0x88, 0x88, 0x00,

    /* U+006F "o" */
    0x70, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70, 0x00,

    /* U+0070 "p" */
    0xf0, 0x88, 0x88, 0xf0, 0x80, 0x80, 0x80, 0x00,

    /* U+0071 "q" */
    0x70, 0x88, 0x88, 0x88, 0xa8, 0x90, 0x68, 0x00,

    /* U+0072 "r" */
    0xf0, 0x88, 0x88, 0xf0, 0xa0, 0x90, 0x88, 0x00,

    /* U+0073 "s" */
    0x70, 0x88, 0x80, 0x70, 0x08, 0x88, 0x70, 0x00,

    /* U+0074 "t" */
    0xf8, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00,

    /* U+0075 "u" */
    0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70, 0x00,

    /* U+0076 "v" */
    0x88, 0x88, 0x88, 0x88, 0x88, 0x50, 0x20, 0x00,

    /* U+0077 "w" */
    0x88, 0x88, 0x88, 0xa8, 0xa8, 0xa8, 0x50, 0x00,

    /* U+0078 "x" */
    0x88, 0x88, 0x50, 0x20, 0x50, 0x88, 0x88, 0x00,

    /* U+0079 "y" */
    0x88, 0x88, 0x50, 0x20, 0x20, 0x20, 0x20, 0x00,

    /* U+007A "z" */
    0xf8, 0x08, 0x10, 0x20, 0x40, 0x80, 0xf8, 0x00,

    /* U+007B "{" */
    0x18, 0x20, 0x20, 0x40, 0x20, 0x20, 0x18, 0x00,

    /* U+007C "|" */
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00,

    /* U+007D "}" */
    0x60, 0x10, 0x10, 0x08, 0x10, 0x10, 0x60, 0x00,

    /* U+007E "~" */
    0x00, 0x00, 0x64, 0x98, 0x00, 0x00, 0x00, 0x00,
};

/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 8, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 16, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 24, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 32, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 40, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 48, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 56, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 64, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 72, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 80, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 88, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 96, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 104, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 112, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 120, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 128, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 136, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 144, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 152, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 160, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 168, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 176, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 184, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 192, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 200, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 208, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 216, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 224, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 232, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 240, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 248, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 256, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 264, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 272, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 280, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 288, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 296, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 304, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 312, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 320, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 328, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 336, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 344, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 352, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 360, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 368, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 376, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 384, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 392, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 400, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 408, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 416, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 424, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 432, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 440, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 448, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 456, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 464, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 472, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 480, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 488, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 496, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 504, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 512, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 520, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 528, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 536, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 544, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 552, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 560, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 568, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 576, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 584, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 592, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 600, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 608, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 616, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 624, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 632, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 640, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 648, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 656, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 664, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 672, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 680, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 688, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 696, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 704, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 712, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 720, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 728, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 736, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 744, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 752, .adv_w = 128, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const lv_font_fmt_txt_cmap_t cmaps[] = {
    {
        .range_start = 32, .range_length = 95, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0,
        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    }
};

/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LV_VERSION_CHECK(8, 0, 0)
static lv_font_fmt_txt_glyph_cache_t cache;
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = 1,
    .bpp = 1,
    .kern_classes = 0,
    .bitmap_format = 0,
#if LV_VERSION_CHECK(8, 0, 0)
    .cache = &cache
#endif
};

/*-----------------
 *  PUBLIC FONT
 *----------------*/

#if LV_VERSION_CHECK(8, 0, 0)
const lv_font_t phos_font_8 = {
#else
lv_font_t phos_font_8 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = 8,
    .base_line = 0,
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = 0,
    .underline_thickness = 0,
#endif
    .dsc = &font_dsc,
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};

#endif /* PHOS_FONT_8 */
