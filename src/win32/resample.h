// The window's "lanczos" scaling (CHIRON_SCALE=lanczos): the frame enlarged with a Lanczos-3 filter and a little
// sharpening, on the CPU, since SDL2's renderer has no shaders. Display only; nothing reads the result back.
#pragma once
#include <stdint.h>

struct resample_rect {
    int x, y, w, h;
};

// Enlarges src (sw x sh XRGB pixels, `stride` bytes a row) to dst (dw x dh, packed). Only the part of dst that the
// pixels changed since the last call reach is redrawn; it is returned in `changed` (w 0 when nothing changed). A new
// size, a new dst or a new sharpening amount redraws everything. `sharpen` is the unsharp mask's amount (0 none).
void resample_frame(const uint32_t *src, int sw, int sh, int stride, uint32_t *dst, int dw, int dh, double sharpen,
                    struct resample_rect *changed);

// One axis's filter, for the unit test: n_out rows of `taps[o]` weights (an even count; 1 is RESAMPLE_ONE) from
// source index `start[o]`.
struct resample_axis {
    int n_in, n_out;
    int *start, *taps;
    int16_t *w;  // RESAMPLE_MAX_TAPS a row
};
#define RESAMPLE_MAX_TAPS 32
#define RESAMPLE_ONE 4096
void resample_axis_build(struct resample_axis *a, int n_in, int n_out, double sharpen);
void resample_axis_free(struct resample_axis *a);
