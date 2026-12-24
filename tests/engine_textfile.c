// Unit test for textfile.c's pure parts: the generators, the text variables, the clamp and the other small helpers,
// on a made-up image of the game's memory. The numbers are worked out from the disassembly.
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/textfile.h"

static int failures;
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (int)(expr);                                               \
        if (got_ != (int)(want)) {                                            \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

static uint8_t image[0x600000];  // the game's memory from 0x400000
static int32_t *word(uint32_t addr) { return (int32_t *)(image + (addr - 0x400000)); }
static char *str(uint32_t addr) { return (char *)(image + (addr - 0x400000)); }

static char *__attribute__((thiscall)) strings_get_stub(void *t, char *s) { return s ? s : "(base)"; }

int main(void) {
    game_test_image = image;
    game_strings_get = strings_get_stub;

    // range: the low bound wins when the bounds cross.
    EXPECT(range(5, 0, 10), 5);
    EXPECT(range(-1, 0, 10), 0);
    EXPECT(range(11, 0, 10), 10);
    EXPECT(range(5, 10, 0), 10);
    EXPECT(range(-7, 10, 0), 10);

    // swap_ints: with xors, so one pointer twice is zeroed.
    int a = 3, b = 9;
    EXPECT(swap_ints(&a, &b) == &a, 1);
    EXPECT(a, 9);
    EXPECT(b, 3);
    swap_ints(&a, &a);
    EXPECT(a, 0);

    // fixed_div: 16.16, truncated toward zero.
    EXPECT(fixed_div(3, 2), 98304);
    EXPECT(fixed_div(-3, 2), -98304);
    EXPECT(fixed_div(-1, 3), -21845);
    EXPECT(fixed_div(1, -1), -65536);

    // rfind_char: from the end pointer down to just after the start.
    static const char s[] = "abcabc";
    EXPECT(rfind_char(s, s + 5, 'a') == s + 3, 1);
    EXPECT(rfind_char(s, s + 2, 'a') == NULL, 1);
    EXPECT(rfind_char(s, s + 2, 'b') == s + 1, 1);
    EXPECT(rfind_char(s, s, 'a') == NULL, 1);
    EXPECT(rfind_char(NULL, s + 2, 'a') == NULL, 1);

    // The generators: 0 becomes 0x3c6ef35f, whose low half 0xf35f scales the range.
    uint32_t r = 5;
    EXPECT(rng_ctor(&r) == &r, 1);
    EXPECT(r, 0);
    EXPECT(rng_get(&r, 0, 100), 95);
    EXPECT(r, 0x3c6ef35f);
    rng_seed(&r, 0);
    EXPECT(rng_get(&r, 100, 0), 95);
    rng_seed(&r, 0);
    EXPECT(rng_get(&r, -10, 10), 9);
    EXPECT(rng_seed(&r, 7), 0x3c6ef35f);
    rng_clear(&r);
    EXPECT(r, 0);
    *word(0x9bb568) = 0x1234;
    EXPECT(random_reseed(0), 0x1234);
    EXPECT(random_fn(0, 100), 95);
    EXPECT(*word(0x9bb568), 0x3c6ef35f);

    // The text variables: a negative gender or number takes the default.
    *word(0x9bbfec) = 1, *word(0x9bbff0) = 0;
    EXPECT(parse_num(4, -77), 0);
    EXPECT(*word(0x9bb598 + 16), -77);
    EXPECT(parse_num(10, 1), 3);
    EXPECT(parse_says(3, "word", -1, -1), 0);
    EXPECT(*word(0x9bb5c0 + 12), 1);
    EXPECT(*word(0x9bb570 + 12), 0);
    EXPECT(strcmp(str(0x9bb5e8 + 0x300), "word"), 0);
    EXPECT(parse_says(3, NULL, 0, 0), 3);
    EXPECT(parse_says(10, "x", 0, 0), 3);
    EXPECT(parse_say(0, 0, 2, 1), 0);
    EXPECT(strcmp(str(0x9bb5e8), "(base)"), 0);
    EXPECT(*word(0x9bb5c0), 2);
    EXPECT(*word(0x9bb570), 1);

    // clear_scenario: 9999 twice, two zeros, then the rules' words (the last by difficulty).
    *word(0x949854) = 11, *word(0x949858) = 22, *word(0x94985c) = 33, *word(0x9a64c4) = 3;
    clear_scenario();
    EXPECT(*word(0x94b4c0), 9999);
    EXPECT(*word(0x94b4c4), 9999);
    EXPECT(*word(0x94b4c8), 0);
    EXPECT(*word(0x94b4d0), 11);
    EXPECT(*word(0x94b4d4), 33);
    *word(0x9a64c4) = 2;
    clear_scenario();
    EXPECT(*word(0x94b4d4), 22);
    *word(0x703dec + 8) = 5, *word(0x703e0c + 8) = 6;
    clear_council_notify_one(2);
    EXPECT(*word(0x703dec + 8) | *word(0x703e0c + 8), 0);

    // The edge set-up: a flat edge is skipped, an edge going up gives 0.
    int32_t verts[] = {0, 0, 10, 0, 20, 30, 0, 20};
    *(int32_t **)word(0x9bc018) = verts;
    *word(0x9bc038) = 4, *word(0x9bc010) = 3;
    struct poly_edge e = {.dir = 1};
    EXPECT(poly_edge_setup(&e, 0), 1);
    EXPECT(e.dy, 30);
    EXPECT(e.next, 2);
    EXPECT(e.x, 10);
    EXPECT(e.x_step, 0);
    EXPECT(e.x_sign, 1);
    EXPECT(e.err, 0);
    EXPECT(e.rem, 10);
    EXPECT(e.den, 30);
    e.dir = -1;
    EXPECT(poly_edge_setup(&e, 2), 0);
    EXPECT(poly_edge_setup(&e, 3), 0);
    int32_t left[] = {10, 0, 0, 4};
    *(int32_t **)word(0x9bc018) = left;
    *word(0x9bc038) = 2, *word(0x9bc010) = 5;
    e.dir = 1;
    EXPECT(poly_edge_setup(&e, 0), 1);
    EXPECT(e.x_sign, -1);
    EXPECT(e.err, -3);
    EXPECT(e.x_step, -2);
    EXPECT(e.rem, 2);
    EXPECT(e.den, 4);

    if (failures) printf("%d failures\n", failures);
    else printf("textfile: all passed\n");
    return failures != 0;
}
