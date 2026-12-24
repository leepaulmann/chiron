// The EA video library's decoders (eavideo.c): the colour tables, the TQI video codec and the SCDl sound codec of
// the game's movie player.
#ifndef CHIRON_EAVIDEO_H
#define CHIRON_EAVIDEO_H

#include <stdint.h>

#include "hooks.h"

int __attribute__((fastcall)) eavideo_bit_count(uint32_t mask);
uint32_t __attribute__((fastcall)) eavideo_pack(int32_t red, int32_t green, int32_t blue, int unused, int rbits,
                                                 int gbits, int bbits, int rshift, int gshift, int bshift);
void __attribute__((fastcall)) eavideo_tables16(int unused, int rbits, int gbits, int bbits, int rshift, int gshift,
                                                int bshift);
void __attribute__((fastcall)) eavideo_tables32(int alpha);
void __attribute__((fastcall)) eavideo_tables_rgb(const int32_t *fmt, void *ctx);
void eavideo_tqi_qtable(int32_t *q, int quality);
void __attribute__((fastcall)) eavideo_tqi16(uint8_t *ctx, uint32_t data, uint8_t *dst, int unused, int32_t pitch);
void __attribute__((fastcall)) eavideo_tqi32(uint8_t *ctx, uint32_t data, uint8_t *dst, int unused, int32_t pitch);
void __attribute__((fastcall)) eavideo_tqi_yuy2(uint8_t *ctx, uint32_t data, uint8_t *dst, int unused, int32_t pitch);
void eavideo_xa_decode(int count, int32_t *pos, int32_t *l1, int32_t *l2, int32_t *r1, int32_t *r2, const uint8_t *src,
                       int16_t **out);

extern struct hook_module eavideo_module;

#endif
