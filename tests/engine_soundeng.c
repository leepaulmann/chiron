// Unit test for the sound engine's pure parts (src/engine/soundeng.c): the clamps, the flag mappings between a Wave's
// own word and the flags soundx takes, the kinds' flag bits and the channel volume. The numbers are worked out from
// the original's disassembly (set_flags 0x4c6f20, get_flags 0x4c6f80, cue 0x4c6ce0, set_kind 0x4c61e0, volume
// 0x4c7130).
#include <stdio.h>

#include "../src/engine/soundeng.h"

static int failures;
static void check_(const char *what, long long got, long long want, int line) {
    if (got != want) {
        printf("FAIL line %d: %s = %lld (%#llx), expected %lld (%#llx)\n", line, what, got, got, want, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(#expr, (long long)(expr), (long long)(want), __LINE__)

int main(void) {
    // Pan and priority clamps.
    EXPECT(soundeng_clamp(-2000, -1200, 1200), -1200);
    EXPECT(soundeng_clamp(1201, -1200, 1200), 1200);
    EXPECT(soundeng_clamp(17, -1200, 1200), 17);
    EXPECT(soundeng_clamp(-65, -64, 63), -64);
    EXPECT(soundeng_clamp(64, -64, 63), 63);

    // set_flags: 1 -> 1, 4 -> 2, 0x40 -> 8, 0x80 -> 0x10; 0x10 -> 4 and 0x100 -> 0x20 only without 4.
    EXPECT(soundeng_own_from_flags(0, 0x1), 0x1);
    EXPECT(soundeng_own_from_flags(0, 0x4), 0x2);
    EXPECT(soundeng_own_from_flags(0, 0x10), 0x4);
    EXPECT(soundeng_own_from_flags(0, 0x14), 0x2);
    EXPECT(soundeng_own_from_flags(0, 0x1c0), 0x38);
    EXPECT(soundeng_own_from_flags(0, 0x1c4), 0x1a);
    EXPECT(soundeng_own_from_flags(0x40, 0), 0x40);  // or'd onto what is there

    // get_flags: the inverse, with the loop as 2.
    EXPECT(soundeng_flags_from_own(0, 0x3f, 0), 0x1d5);
    EXPECT(soundeng_flags_from_own(0, 0, 1), 0x2);
    EXPECT(soundeng_flags_from_own(0x8000, 0x2, 0), 0x8004);

    // The cue's flags for bits 4..0x20: 4 -> 0x11; 8 -> 0x40, with 1 unless 0x20; 0x10 -> 0x80; 0x20 -> 0x100.
    EXPECT(soundeng_cue_flags(0x4), 0x11);
    EXPECT(soundeng_cue_flags(0x8), 0x41);
    EXPECT(soundeng_cue_flags(0x28), 0x140);
    EXPECT(soundeng_cue_flags(0x10), 0x80);
    EXPECT(soundeng_cue_flags(0x3), 0);

    // set_kind's jump table.
    EXPECT(soundeng_kind_bit(1), 0x4);
    EXPECT(soundeng_kind_bit(2), 0x8);
    EXPECT(soundeng_kind_bit(3), 0);
    EXPECT(soundeng_kind_bit(4), 0x10);
    EXPECT(soundeng_kind_bit(5), 0x28);
    EXPECT(soundeng_kind_bit(6), 0x100);
    EXPECT(soundeng_kind_bit(7), 0x80);
    EXPECT(soundeng_kind_bit(0), 0);
    EXPECT(soundeng_kind_bit(8), 0);

    // The channel volume: v * scale * channel volume, truncated.
    EXPECT(soundeng_channel_volume(0x7f, 1.0 / 127, 0x7f), 0x7e);  // 1/127 is a little under: 126.99... truncated
    EXPECT(soundeng_channel_volume(0x40, 1.0 / 127, 0x40), 32);  // 32.25... truncated
    EXPECT(soundeng_channel_volume(0x7f, 1.0 / 127, 0), 0);
    EXPECT(soundeng_channel_volume(100, 0.5, 3), 150);

    if (failures) printf("%d failures\n", failures);
    else printf("engine_soundeng: all passed\n");
    return failures != 0;
}
