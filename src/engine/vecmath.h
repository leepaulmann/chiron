// The game's 3-D vector and matrix helpers (0x627d00..0x6282e0) and two small integer helpers (0x628ab0, 0x6290e0).
// Vectors are 3 floats, matrices 3 by 3 floats in rows. All but the class methods at the end are cdecl, as the game calls them.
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

// The Vector3 and Matrix3 classes' methods (0x6343c0..0x634b70): thiscall, the object first. A method that answers a
// vector or matrix by value takes the place for it second and answers it.
#define VEC_THIS __attribute__((thiscall))
float *VEC_THIS v3_zero(float *t);                                          // 0x6343c0
void VEC_THIS v3_zero_b(float *t);                                          // 0x6343d0
float *VEC_THIS v3_add(const float *t, float *out, const float *v);         // 0x6343e0: v + t
float *VEC_THIS v3_sub(const float *t, float *out, const float *v);         // 0x634430: t - v
float *VEC_THIS v3_add_to(float *t, const float *v);                        // 0x634480
float *VEC_THIS v3_sub_from(float *t, const float *v);                      // 0x6344b0
uint8_t VEC_THIS v3_equal(const float *t, const float *v);                  // 0x6344e0
float *VEC_THIS v3_normalized(const float *t, float *out);                  // 0x634520
float *VEC_THIS v3_cross(const float *t, float *out, const float *v);       // 0x6345e0
long double VEC_THIS v3_dot(const float *t, const float *v);                // 0x634650
float *VEC_THIS v3_scale(float *t, float *out, float k);                    // 0x634670: t *= k, copied to out
float *VEC_THIS m3_identity(float *t);                                      // 0x6346c0
void VEC_THIS m3_identity_b(float *t);                                      // 0x6346f0
float *VEC_THIS m3_add(const float *t, float *out, const float *m);         // 0x634720
float *VEC_THIS m3_add_to(float *t, const float *m);                        // 0x6347c0
float *VEC_THIS m3_mul_by(float *t, const float *m);                        // 0x6347f0: t = t m
float *VEC_THIS m3_scale_by(float *t, float k);                             // 0x6348c0
float *VEC_THIS m3_sub_from(float *t, const float *m);                      // 0x6348f0
uint8_t VEC_THIS m3_equal(const float *t, const float *m);                  // 0x634920
float *VEC_THIS m3_mul(const float *t, float *out, const float *m);         // 0x634980: t m
float *VEC_THIS m3_apply(const float *t, float *out, const float *v);       // 0x634a50: t v
float *VEC_THIS m3_scaled(const float *t, float *out, float k);             // 0x634ad0
float *VEC_THIS m3_identity_c(float *t);                                    // 0x634b70
