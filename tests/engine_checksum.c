// Unit test for checksum.c: checksum_all's sums over a made-up image of the game's memory and do_checksums' log
// lines and kept set. The numbers are worked out from the disassembly.
#include <stdio.h>
#include <string.h>

#include "../src/engine/checksum.h"
#include "../src/engine/game.h"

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
static uint8_t *at(uint32_t addr) { return image + (addr - 0x400000); }
static int32_t *word(uint32_t addr) { return (int32_t *)at(addr); }
static uint8_t squares[64 * 0x2c];

static int lines, log_says;
static char last_line[0x100];
static int last_value;
static void log_say_stub(char *text, int a, int b, int c) {
    (void)text, (void)a, (void)b, (void)c;
    log_says++;
}
static void log_hex_stub(char *text, int a, int b, int c) {
    (void)b, (void)c;
    lines++;
    snprintf(last_line, sizeof last_line, "%s", text);
    last_value = a;
}

int main(void) {
    game_test_image = image;
    game_log_say = log_say_stub;
    game_log_say_hex_2 = log_hex_stub;

    // The globals: the rules' bytes 04 03 02 01, two units, and the techs (two bits at place 1, eight at place 3).
    *word(0x9a649c) = 0x01020304;
    *word(0x9a64c8) = 2;
    at(0x9a6670)[0] = 0x03;
    at(0x9a6670)[2] = 0xff;
    // Faction 1's first diplomacy word all ones: masked with 0xb1d3c7f in the short set, whole in the long.
    *word(0x96c9e0 + 0x20cc + 0x18) = -1;
    // A map 4 wide and 32 high (two squares a row): square 5's bytes 0 and 0xc.
    *word(0x949870) = 4, *word(0x949874) = 32, *word(0x949884) = 64, *word(0x68faf0) = 2;
    *(uint8_t **)at(0x94a30c) = squares;
    squares[5 * 0x2c] = 0x10;
    squares[5 * 0x2c + 0xc] = 0x20;
    // Unit 0 of faction 3 (byte 0x10 set), unit 1 of faction 0 (byte 0 set).
    at(0x952828)[0xe] = 3;
    at(0x952828)[0x10] = 0x44;
    at(0x952828 + 0x34)[0] = 0x11;

    int32_t out[47];
    memset(out, 0x77, sizeof out);
    EXPECT(checksum_all(NULL, out), 0);
    EXPECT(out[0], 0x04 ^ 0x02 ^ 0x02 ^ 0x18);
    EXPECT(out[1], 0x7f ^ 0x3c ^ 0x1d ^ 0x0b);
    EXPECT(out[2], 0x30);
    EXPECT(out[3], 0x11 ^ 0x03 ^ 0x44);
    EXPECT(out[4], 0);
    EXPECT(out[5], 0);
    EXPECT(out[6], 0x10);  // rows 2 and 3, without the byte at 0xc
    EXPECT(out[20], 0);
    EXPECT(out[21], 0x77777777);  // no detail word: 21 only

    *word(0x93a94c) = 1;
    EXPECT(checksum_all(NULL, out), 0);
    EXPECT(out[21], 0x04 ^ 0x02);
    EXPECT(out[22], 0);
    EXPECT(out[23], 0x02 ^ 0x18);
    EXPECT(out[24], 0);  // four bytes of 0xff
    EXPECT(out[31], 0x10);
    EXPECT(out[36], 0x20);
    EXPECT(out[38], 0x11);
    EXPECT(out[41], 0);  // the faction's byte and byte 0x10 are not in the long set
    EXPECT(out[46], 0);

    // The last band takes the rows left over: 35 rows, bands of 2, the last 5 (rows 30 to 34).
    *word(0x949874) = 35, *word(0x949884) = 70;
    static uint8_t more[70 * 0x2c];
    *(uint8_t **)at(0x94a30c) = more;
    more[69 * 0x2c + 3] = 0x5;
    more[60 * 0x2c + 1] = 0x6;
    EXPECT(checksum_all(NULL, out), 0);
    EXPECT(out[20], 0x5 ^ 0x6);
    EXPECT(out[19], 0);

    // do_checksums: nothing without the detail word but for stage 4, which keeps the first 21.
    strcpy((char *)at(0x682820), " ");
    strcpy((char *)at(0x68b050), "bases");
    *word(0x93a94c) = 0;
    do_checksums(2);
    EXPECT(lines + log_says, 0);
    do_checksums(4);
    EXPECT(lines, 47);
    EXPECT(log_says, 3);
    EXPECT(memcmp(at(0x93a008), out, 21 * 4), 0);
    EXPECT(strcmp(last_line, "0 bases"), 0);
    *word(0x93a94c) = 1;
    do_checksums(7);
    EXPECT(lines, 94);
    EXPECT(log_says, 5);

    // tamper_reset clears its words and no others.
    memset(at(0x93a9a8), 0xee, 0x58);
    tamper_reset();
    EXPECT(*word(0x93a9a8), (int32_t)0xeeeeeeee);
    EXPECT(*word(0x93a9ac) | *word(0x93a9b4) | *word(0x93a9b8) | *word(0x93a9f4), 0);
    EXPECT(*word(0x93a9f8), (int32_t)0xeeeeeeee);

    if (failures) return 1;
    printf("engine_checksum: all passed\n");
    return 0;
}
