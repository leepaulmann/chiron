// The Caviar voxel engine (0x6381f0..0x63b071, 0x63e950..0x640a41), which loads the 3-D unit models and draws them.
// All are cdecl, as the game calls them. A "context" is the engine's 0x80-byte drawing state (the game keeps one at
// 0x9bb478), a "scene" is the part list the Model hands it (the Model's field 0x18 on), a "view" the camera
// (the Model's field 0xa5 on), an "object" one level of detail of a voxel model.
#pragma once

#include <stdint.h>

void *caviar_load(int handle);                                                 // 0x6381f0: a model, or 0
void caviar_free(void *model);                                                 // 0x638430
int caviar_init(const uint32_t *callbacks);                                    // 0x6392e0: 0, or 1 on failure
void caviar_close(void);                                                       // 0x639380
void *caviar_context(uint32_t flags, const void *colours, const void *shades, void *target, int depth);  // 0x6393c0
void caviar_context_free(void *ctx);                                           // 0x639630
void caviar_render(void *ctx, void *scene, void *view, int frame);             // 0x639e60
void caviar_bounds(void *scene, int frame, float *low, float *high);           // 0x63a6f0
void caviar_fill16(void *dst, int value, int count);                           // 0x63af60

// The pieces, exposed for the harness and the unit test.
const void *caviar_lod(const void *obj, float scale);                          // 0x6385d0
long double caviar_camera(void *ctx, void *scene, void *view, int frame, float *out1, float *out2);  // 0x6396a0
void caviar_extent(void *ctx, void *scene, void *view, int frame);             // 0x63a280
void caviar_box(const float *o, const float *a, const float *b, const float *c, float *low, float *high);  // 0x63a9d0
void caviar_spans_a(void *ctx);                                                // 0x63ad60
void caviar_spans_b(void *ctx);                                                // 0x63ae20
void caviar_splat(void *ctx, const void *obj, const float *pos, const float *mat, const void *view_mat,
                  const float *light, float scale, int flag);                  // 0x63e950
void caviar_splat_shadow(void *ctx, const void *obj, const float *pos, const float *mat, int flag);  // 0x63f000
void caviar_splat_rect(void *ctx, const void *obj, const float *pos, const float *mat, const int32_t *clip,
                       int32_t *out);                                          // 0x63f5e0
int caviar_rows(void *ctx);                                                    // 0x63f9b0: 0, or 1 on failure
void caviar_fixed_matrix(const float *mat);                                    // 0x63fa80
void caviar_shade(const float *mat, const float *light, float scale, const void *view_mat);  // 0x63fca0
void caviar_normal(const void *ctx);                                           // 0x63fe00
void caviar_normal_shadow(const float *mat);                                   // 0x63ffe0
void caviar_block_rect(const int16_t *origin, const int16_t *dims, int32_t *out);  // 0x6401b0
void caviar_steps(void);                                                       // 0x6404f0
