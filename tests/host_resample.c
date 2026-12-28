// Unit test for the window's lanczos scaling (src/win32/resample.c): the filter's weights, a flat picture staying
// flat, and a partial redraw matching a whole one. No game files needed.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/win32/resample.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define CHECK(what, want) check_(__LINE__, #what, (long)(what), (long)(want))

// Every output's weights sum to exactly 1, come in pairs and stay inside the source.
static void weights(int n_in, int n_out, double sharpen) {
    struct resample_axis a = {0};
    resample_axis_build(&a, n_in, n_out, sharpen);
    for (int o = 0; o < n_out; o++) {
        int sum = 0;
        for (int k = 0; k < a.taps[o]; k++) sum += a.w[o * RESAMPLE_MAX_TAPS + k];
        if (sum != RESAMPLE_ONE || a.taps[o] % 2 || a.start[o] < 0 || a.start[o] + a.taps[o] > n_in || a.taps[o] < 1) {
            printf("FAIL weights %d->%d sharpen %.1f: output %d sums %d, taps %d from %d\n", n_in, n_out, sharpen, o,
                   sum, a.taps[o], a.start[o]);
            failures++;
            break;
        }
    }
    resample_axis_free(&a);
}

int main(void) {
    weights(1024, 2880, 0.5);
    weights(768, 2160, 0.5);
    weights(1024, 1440, 1.5);
    weights(800, 801, 0.5);
    weights(1024, 4096, 0);

    // A flat picture comes out the same colour everywhere, sharpening or not.
    enum { SW = 64, SH = 48, DW = 179, DH = 134 };
    static uint32_t src[SW * SH], a[DW * DH], b[DW * DH];
    for (int i = 0; i < SW * SH; i++) src[i] = 0x00336699;
    struct resample_rect r;
    resample_frame(src, SW, SH, SW * 4, a, DW, DH, 0.8, &r);
    CHECK(r.w, DW);
    CHECK(r.h, DH);
    int off = 0;
    for (int i = 0; i < DW * DH; i++) off += (a[i] & 0xffffff) != 0x336699;
    CHECK(off, 0);

    // Nothing changed: nothing redrawn.
    resample_frame(src, SW, SH, SW * 4, a, DW, DH, 0.8, &r);
    CHECK(r.w, 0);

    // A picture with detail, then one pixel changed: the redraw is local and matches a whole redraw.
    srand(1);
    for (int i = 0; i < SW * SH; i++) src[i] = (uint32_t)rand() & 0xffffff;
    resample_frame(src, SW, SH, SW * 4, a, DW, DH, 0.8, &r);
    src[20 * SW + 30] ^= 0x808080;
    resample_frame(src, SW, SH, SW * 4, a, DW, DH, 0.8, &r);
    CHECK(r.w > 0 && r.w < DW / 3, 1);
    CHECK(r.h > 0 && r.h < DH / 3, 1);
    resample_frame(src, SW, SH, SW * 4, b, DW, DH, 0.8, &r);  // a new dst: redrawn whole
    CHECK(r.w, DW);
    int differ = 0;
    for (int i = 0; i < DW * DH; i++) differ += (a[i] & 0xffffff) != (b[i] & 0xffffff);
    CHECK(differ, 0);

    if (failures) return 1;
    printf("host_resample: all checks passed\n");
    return 0;
}
