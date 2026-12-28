// What the Texture fills (texture.c) tell a high-resolution layer about the terrain they draw
// (win32/gdi32_terrain.c). Unset in the unit tests and in shadow mode.
#pragma once

#include <stdint.h>

struct texture_layer {
    // Before a fill on the pixels at `bits` (w x h, rows `pitch` bytes apart) that can touch the rectangle `rect`
    // (left, top, right, bottom): whether the layer follows it. If so, end must be called after it.
    int (*begin)(const uint8_t *bits, int pitch, int w, int h, const int32_t *rect);
    // After the fill: the plane to make it again on (rows `*pitch` bytes apart, `*scale` times the size, with the
    // corners multiplied by it, clipped to `clip`), or NULL if it changed nothing. `reads_dest`: the fill reads the
    // pixels under it.
    uint8_t *(*again)(int reads_dest, int *pitch, int *scale, int32_t *clip);
    void (*end)(void);
};

extern const struct texture_layer *texture_layer;
