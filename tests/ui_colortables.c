// Unit test for the colour tables' pure parts (src/ui/colortables.c): no game files needed. The shade is checked against
// the original's x87 arithmetic, trunc(a * b * (float)(1/255)), for every pair of bytes with the FPU's precision control
// at 24, 53 and 64 bits; the share and the overlay's weights against the original's integer code (0x423000's
// multiply-by-reciprocal division by 255, 0x4242db's by 24).
#include <stdint.h>
#include <stdio.h>

#include "../src/ui/colortables.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static uint16_t fpu_cw(void) {
    uint16_t cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    return cw;
}
static void fpu_set(uint16_t cw) { __asm__ volatile("fldcw %0" : : "m"(cw)); }

// The original's sequence: fild a; fimul b; fmul dword [1/255f]; then _ftol (truncation), all at the current precision.
static int x87_shade(int a, int b, float k) {
    int32_t prod;
    __asm__ volatile("fildl %1\n\t"
                     "fimull %2\n\t"
                     "fmuls %3\n\t"
                     "subl $4, %%esp\n\t"
                     "fnstcw (%%esp)\n\t"
                     "movw (%%esp), %%ax\n\t"
                     "orw $0x0c00, %%ax\n\t"
                     "movw %%ax, 2(%%esp)\n\t"
                     "fldcw 2(%%esp)\n\t"
                     "fistpl %0\n\t"
                     "fldcw (%%esp)\n\t"
                     "addl $4, %%esp"
                     : "=m"(prod)
                     : "m"(a), "m"(b), "m"(k)
                     : "eax", "memory");
    return prod;
}

// The original's /255 of 0x423000: imul by 0x80808081, add, sar 7, plus the sign bit.
static int div255(int x) {
    int32_t hi = (int32_t)(((int64_t)x * (int32_t)0x80808081) >> 32) + x;
    hi >>= 7;
    return hi + (int)((uint32_t)hi >> 31);
}
// The original's /24 of 0x4242db: imul by 0x2aaaaaab, sar 2, plus the sign bit.
static int div24(int x) {
    int32_t hi = (int32_t)(((int64_t)x * 0x2aaaaaab) >> 32);
    hi >>= 2;
    return hi + (int)((uint32_t)hi >> 31);
}

int main(void) {
    const float k = 1.0f / 255.0f;  // the game's constant at 0x66aa90, 0.0039215688593685627
    uint16_t saved = fpu_cw();
    static const uint16_t precisions[3] = {0x0000, 0x0200, 0x0300};  // 24, 53 and 64 bits
    for (int pc = 0; pc < 3; pc++) {
        fpu_set((uint16_t)((saved & ~0x0300) | precisions[pc]));
        int bad = 0;
        for (int a = 0; a < 256; a++)
            for (int b = 0; b < 256; b++)
                if (x87_shade(a, b, k) != colortables_shade(a, b) && bad++ < 3)
                    printf("FAIL precision %d: shade(%d, %d) = %d, the x87 gives %d\n", pc, a, b, colortables_shade(a, b),
                           x87_shade(a, b, k));
        if (bad) failures++;
    }
    fpu_set(saved);
    EXPECT(colortables_shade(255, 255), 255);
    EXPECT(colortables_shade(254, 255), 254);
    EXPECT(colortables_shade(128, 2), 1);

    for (int v = 0; v < 256; v++) EXPECT(colortables_share(v), div255(((v - 10) & 0xff) * 100));
    EXPECT(colortables_share(10), 0);
    EXPECT(colortables_share(9), 100);  // (9 - 10) & 0xff is 255
    EXPECT(colortables_share(61), 20);

    for (int from = -5; from <= 110; from += 5)
        for (int to = -5; to <= 110; to += 5)
            for (int i = 0; i < 24; i++) EXPECT(colortables_trans_weight(i, from, to), div24((24 - i) * from + i * to));
    EXPECT(colortables_trans_weight(0, 0x32, 0x64), 0x32);
    EXPECT(colortables_trans_weight(23, 0x32, 0x64), 97);  // (50 + 23 * 100) / 24

    if (failures) return 1;
    printf("ok\n");
    return 0;
}
