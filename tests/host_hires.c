// Unit test for the high-resolution text layer's tracking and validation (src/win32/gdi32_hires.c): no game files needed.
// Strings are "drawn" as runs of set pixels on a made-up 8-bit DIB, copied to a 32-bit window surface, and composed. The
// strings are marked as missing a glyph, so that no font is needed to draw them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/win32/gdi32.h"
#include "../src/win32/gdi32_hires.h"

// ---- The three pixel accessors the layer uses -----------------------------
uint32_t gdi_get_raw(const struct surface *s, int x, int y) {
    const uint8_t *row = surface_row(s, y);
    return s->bpp == 32 ? ((const uint32_t *)row)[x] : row[x];
}
uint32_t gdi_raw_to_rgb(const struct surface *s, uint32_t raw) { return s->bpp == 8 ? s->colors[raw & 255] : raw & 0xffffff; }
uint32_t gdi_rgb_to_raw(struct surface *s, uint32_t rgb) {
    if (s->bpp == 32) return rgb;
    for (int i = 0; i < 256; i++)
        if (s->colors[i] == rgb) return (uint32_t)i;
    return 0;
}

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

enum { W = 40, H = 24, INK = 1, OTHER = 2 };
static uint8_t back_bits[W * H];
static uint32_t screen_bits[W * H], frame[W * H];
static struct surface back = {.width = W, .height = H, .bpp = 8, .stride = W, .bits = back_bits,
                              .colors = {0x000000, 0xff0000, 0x00ff00}, .ncolors = 3};
static struct surface screen = {.width = W, .height = H, .bpp = 32, .stride = W * 4, .bits = (uint8_t *)screen_bits};

// A "string": a solid bar with a gap, n pixels wide and 3 high, at (x, y) of the back buffer.
static void draw(const char *text, int x, int y, int n, uint8_t colour) {
    static struct hires_string s;
    s.n = 1;
    s.missing = 1;
    s.underline = s.strikeout = INT32_MIN;
    s.x = x, s.baseline = y + 3, s.width = n;
    strcpy(s.text, text);
    hires_text_begin();
    for (int r = 0; r < 3; r++) {
        memset(back_bits + (y + r) * W + x, colour, (size_t)n);
        hires_text_span(x, x + n, y + r);
    }
    hires_text_end(&back, &s, &(RECT){0, 0, W, H}, colour);
}

// The whole back buffer to the window, as BitBlt does it.
static void flip(void) {
    for (int i = 0; i < W * H; i++) screen_bits[i] = back.colors[back_bits[i]];
    hires_blit(&back, 0, 0, &screen, 0, 0, W, H);
}

static int compose(void) {
    uint32_t *overlay;
    RECT dirty;
    return hires_compose(&screen, frame, W * 2, H * 2, &overlay, &dirty);
}

int main(void) {
    setenv("CHIRON_TEXT_HIRES", "1", 1);
    hires_surface_new(&back);

    // A string follows the copy to the window, and is painted out of the frame there.
    draw("one", 4, 4, 10, INK);
    flip();
    EXPECT(compose(), 1);
    EXPECT(frame[5 * W + 6], 0);
    EXPECT(screen_bits[5 * W + 6], 0xff0000);  // the framebuffer itself is left alone

    // A pixel drawn over it on the window: the old look.
    screen_bits[5 * W + 6] = 0x00ff00;
    EXPECT(compose(), 0);
    screen_bits[5 * W + 6] = 0xff0000;
    EXPECT(compose(), 1);

    // A pixel or two of its colour beside it (a menu line's ruled letter) is let by; a patch around it is not the string.
    screen_bits[5 * W + 14] = 0xff0000;
    EXPECT(compose(), 1);
    screen_bits[5 * W + 14] = 0;
    for (int x = 4; x < 14; x++) screen_bits[3 * W + x] = screen_bits[7 * W + x] = 0xff0000;
    EXPECT(compose(), 0);
    for (int x = 4; x < 14; x++) screen_bits[3 * W + x] = screen_bits[7 * W + x] = 0;

    // Erased where it was drawn, and copied again: nothing stands.
    memset(back_bits, 0, sizeof(back_bits));
    flip();
    EXPECT(compose(), 0);

    // A newer string drawn partly over an older one: what is left of the older one still stands, under the newer.
    draw("old", 4, 10, 10, INK);
    draw("new", 8, 10, 10, OTHER);
    flip();
    EXPECT(compose(), 2);

    // The older one written over on the window where the newer does not cover it: only the newer.
    screen_bits[11 * W + 5] = 0;
    EXPECT(compose(), 1);
    memset(back_bits, 0, sizeof(back_bits));
    flip();

    // The engine's copy within DIBs carries the string along (rows of w bytes, src to dst).
    memset(back_bits, 0, sizeof(back_bits));
    draw("moved", 2, 16, 8, INK);
    for (int r = 0; r < 3; r++) memcpy(back_bits + (16 + r) * W + 20, back_bits + (16 + r) * W + 2, 8);
    hires_engine_copy(back_bits + 16 * W + 2, back_bits + 16 * W + 20, 8, 3, 0);
    memset(back_bits + 16 * W, 0, 12), memset(back_bits + 17 * W, 0, 12), memset(back_bits + 18 * W, 0, 12);
    flip();
    EXPECT(compose(), 1);
    EXPECT(frame[17 * W + 22], 0);

    // A surface that goes away takes its strings with it.
    hires_surface_gone(&back);
    hires_surface_gone(&screen);
    EXPECT(compose(), 0);

    if (!failures) printf("ok\n");
    return failures != 0;
}
