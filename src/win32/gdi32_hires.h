// The high-resolution text layer (on unless CHIRON_TEXT_HIRES=0): see gdi32_hires.c.
#pragma once

#include <ft2build.h>
#include FT_FREETYPE_H

#include "gdi.h"

#define HIRES_MAX_GLYPHS 256

// What TextOutA tells the layer about a string, besides the pixels it sets.
struct hires_string {
    FT_Face face;
    int em_x, em_y, fake_bold;
    int x, baseline, width;  // surface coordinates of the pen's start, and the advance of the whole string
    int n;
    uint32_t cp[HIRES_MAX_GLYPHS];
    long advance[HIRES_MAX_GLYPHS];  // unhinted, 16.16 low-resolution pixels
    int underline, strikeout;        // rows relative to the baseline, or INT32_MIN for none
    int missing;  // some character has no glyph in the font
    char text[HIRES_MAX_GLYPHS + 1];
};

// Called around a TextOutA's glyph drawing: begin, then every span drawn (surface coordinates, [x0, x1), already
// clipped), then end.
void hires_text_begin(void);
void hires_text_span(int x0, int x1, int y);
void hires_text_end(struct surface *s, const struct hires_string *str, const RECT *clip, uint32_t raw);
