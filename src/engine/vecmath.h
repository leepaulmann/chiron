// The game's 3-D vector and matrix helpers (0x627d00..0x6282e0) and two small integer helpers (0x628ab0, 0x6290e0).
// Vectors are 3 floats, matrices 3 by 3 floats in rows. All are cdecl, as the game calls them.
#pragma once

#include <stdint.h>

void mat_from_angles(const float *angles, float *m);                // 0x627d00
void mat_multiply(const float *a, const float *b, float *out);      // 0x627e20
void mat_inverse(const float *m, float *out);                       // 0x627f50
void mat_apply(const float *m, const float *v, float *out);         // 0x6280e0
void vec_add(const float *a, const float *b, float *out);           // 0x628150
void vec_sub(const float *a, const float *b, float *out);           // 0x628180
void vec_scale(const float *v, float k, float *out);                // 0x6281b0
long double vec_length(const float *v);                             // 0x6281e0, left unrounded on the x87 stack
void vec_normalize(const float *v, float *out);                     // 0x628220
void vec_cross(const float *a, const float *b, float *out);         // 0x628290
uint8_t vec_off_view(const float *p, float radius, const void *view);  // 0x6282e0
int bit_count_signed(int x);                                        // 0x628ab0
int quick_root(int x);                                              // 0x6290e0

// What vec_off_view reads besides its arguments, as plain values (the unit test passes them in).
uint8_t vec_off_view_with(const float *p, float radius, const void *view, float scale, float factor);
// mat_inverse and vec_normalize divide 1 by a float the game keeps at 0x670c08 (1.0).
void mat_inverse_with(const float *m, float *out, float one);
void vec_normalize_with(const float *v, float *out, float one);
