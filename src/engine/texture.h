// The game's Texture class: the polygon fills that draw the map's terrain textures (see texture.c).
#pragma once

#include <stdint.h>

#include "game.h"

#define TEX_THIS __attribute__((thiscall))

// Sets up one edge of the polygon whose corners are in the points table of
// the fill that calls it (the scratch globals): `e` is 15 ints, the first of
// them the direction (+1 or -1) to walk round the polygon from corner `idx`.
// 1, or 0 if the edge is flat or leaves the polygon. The gouraud one also
// interpolates the shading values. (Plain C functions, not methods.)
int texture_setup_edge(int32_t *e, int idx);
int texture_setup_edge_gouraud(int32_t *e, int idx);

// The fills draw a polygon of `n` corners (pairs of x, y in `pts`, with the
// texture's own pair for each in `uv`) on the buffer, clipped to the
// buffer's clip rectangle.
void TEX_THIS texture_draw_trans(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int n, const int32_t *uv);
void TEX_THIS texture_draw_trans_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int big);
void TEX_THIS texture_draw_trans_3(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int big);
void TEX_THIS texture_draw_upper_threshold_trans(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int n, const int32_t *uv);
void TEX_THIS texture_draw(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int threshold);
void TEX_THIS texture_draw_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv);
void TEX_THIS texture_draw_trans_4(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv);
void TEX_THIS texture_draw_mask_dest(struct game_texture *t, struct game_buffer *b, const int32_t *pts, const uint8_t *mask, const uint8_t *table, int n, const int32_t *uv);
void TEX_THIS texture_draw_coast(struct game_texture *t, struct game_buffer *b, const int32_t *pts, const int32_t *z, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv);
void TEX_THIS texture_draw_trans_5(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color);
void TEX_THIS texture_draw_3(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int color);
void TEX_THIS texture_draw_trans_6(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int n, const int32_t *uv, int color);
void TEX_THIS texture_draw_upper_threshold_trans_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int n, const int32_t *uv, int color);
void TEX_THIS texture_draw_coast_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, const int32_t *z, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv, int color);
void TEX_THIS texture_draw_4(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int threshold, int color);

// Cuts the rectangle of a Buffer out as the texture's pixels (a block of the game's heap) and
// corner tables; see texture.c. The first takes the rectangle as left, top, width and height.
int TEX_THIS texture_extract_2(struct game_texture *t, struct game_buffer *b, int x, int y, int w, int h, void *pool);
int TEX_THIS texture_extract(struct game_texture *t, struct game_buffer *b, const int32_t *rect, void *unused);

// A Texture made new, deleted (its picture freed unless it is another's) and closed (and its size cleared too).
void *TEX_THIS texture_ctor(struct game_texture *t);
void TEX_THIS texture_dtor(struct game_texture *t);
void TEX_THIS texture_close(struct game_texture *t);

// The fills no game code calls (see texture.c): wrapping fills with shading, a key or the coast
// tables of a second texture (`over`), the coast fill of integer spans (rows_coast), and the
// `color == -1` wrappers.
void TEX_THIS texture_wrap_shade_key(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int big);
void TEX_THIS texture_wrap_shade(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int big);
void TEX_THIS texture_wrap_coast(struct game_texture *t, struct game_buffer *b, const int32_t *pts, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv);
void TEX_THIS texture_wrap_coast_own(struct game_texture *t, struct game_buffer *b, const int32_t *pts, const struct game_texture *over, const uint8_t *table, int big);
void TEX_THIS texture_wrap_coast_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv, int color);
void TEX_THIS texture_wrap_coast_shade(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, const struct game_texture *over, const uint8_t *table, int big);
void TEX_THIS texture_wrap_coast_dark(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv, int thr, const uint8_t *table2);
void TEX_THIS texture_wrap_coast_dark_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv, int thr, const uint8_t *table2, int color);
void TEX_THIS texture_rows_coast(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, const struct game_texture *over, const uint8_t *table, const uint8_t *words, int big);

// The integer spans on their own (cdecl; two edges as setup_edge leaves them), and the edge
// helpers: the shaded set-up without the half-pixel bias, and one row down an edge (0 when no
// edge follows).
void texture_span_copy(const int32_t *a, const int32_t *b);
void texture_span_key(const int32_t *a, const int32_t *b);
void texture_span_shade(const int32_t *a, const int32_t *b);
void texture_span_coast(const int32_t *a, const int32_t *b);
void texture_span_words(const int32_t *a, const int32_t *b);
int texture_setup_edge_gouraud_2(int32_t *e, int idx);
// The uncalled shaded quad 0x626a00 (cdecl: four corners, a shading int each) and its edge set-up 0x626900.
int texture_quad(struct game_buffer *b, const int32_t *pts, const int32_t *z);
int texture_quad_edge(int32_t *e, int idx);
int texture_edge_next(int32_t *e);
int texture_edge_next_gouraud(int32_t *e);
int texture_edge_next_gouraud_2(int32_t *e);

// The fills with an edge cache (uncalled; see texture.c) and their `color == -1` wrappers, and the
// cached edge set-ups.
void TEX_THIS texture_cwrap_key(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache);
void TEX_THIS texture_cwrap_shade_key(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache);
void TEX_THIS texture_cwrap_shade_key_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache);
void TEX_THIS texture_cwrap_coast(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv, uint8_t *cache);
void TEX_THIS texture_cwrap_thr(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache);
void TEX_THIS texture_cwrap_key_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int n, const int32_t *uv, uint8_t *cache, int color);
void TEX_THIS texture_cwrap_shade_key_3(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache, int color);
void TEX_THIS texture_cwrap_shade_key_4(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, uint8_t *cache, int color);
void TEX_THIS texture_cwrap_coast_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, const struct game_texture *over, const uint8_t *table, int n, const int32_t *uv, uint8_t *cache, int color);
void TEX_THIS texture_cwrap_thr_2(struct game_texture *t, struct game_buffer *b, const int32_t *pts, int32_t *z, int n, const int32_t *uv, int thr, uint8_t *cache, int color);
int texture_setup_edge_cached(int32_t *e, int idx, uint8_t *cache);
int texture_setup_edge_gouraud_cached(int32_t *e, int idx, uint8_t *cache);
