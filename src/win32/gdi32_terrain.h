// The high-resolution terrain layer (CHIRON_TERRAIN_HIRES=N): see gdi32_terrain.c.
#pragma once

#include "../engine/texlayer.h"
#include "gdi.h"

// N, or 0 when the layer is off.
int terrain_hires_scale(void);
void terrain_surface_new(struct surface *s);
void terrain_surface_gone(struct surface *s);
// A rectangle has been copied between surfaces (an unscaled SRCCOPY blit, inside both).
void terrain_blit(const struct surface *src, int sx, int sy, struct surface *dst, int dx, int dy, int w, int h);
// The game's Buffer copies (buffer.c's buffer_pixels_copied): rows of w bytes from src to dst; with `over` only some
// pixels were written (a colour key).
void terrain_engine_copy(const uint8_t *src, const uint8_t *dst, int w, int h, int over);
// Before presenting: fills `out` ((width * N) x (height * N)) with the frame in `pixels` (rows `stride` bytes apart),
// its terrain drawn from the layer where it stands, the other pixels blown up smoothly (bilinear) if `smooth`, else as
// blocks; 0 (and nothing written) if the layer is off. `out` is kept between calls: only what changed is made again.
int terrain_compose(struct surface *fb, const uint32_t *pixels, int stride, uint32_t *out, int smooth);
extern const struct texture_layer terrain_texture_layer;
