// Unit test for the sound front end's pure parts (src/engine/sound.c): the tick's pan ramp, the mood slots, the
// engine sound chosen for a unit's design and the effects' file names. The values are worked out from the
// disassembly (0x445650, 0x446b40's jump table at 0x446cd8, 0x446d10, 0x445bb0); no game files needed.
#include <stdio.h>
#include <string.h>

#include "../src/engine/sound.h"

static int failures;

static void check_(const char *what, int got, int want) {
    if (got != want) {
        printf("FAIL %s = %d (%#x), expected %d (%#x)\n", what, got, got, want, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(#expr, (expr), (want))

static int effect(int plan, int chassis, int proto, int native, int offense, int speed, int triad) {
    int always;
    return sound_veh_effect(plan, chassis, proto, native, offense, speed, triad, &always);
}
static int always(int plan, int chassis, int proto, int native) {
    int a;
    sound_veh_effect(plan, chassis, proto, native, 1, 1, 0, &a);
    return a;
}

int main(void) {
    // The ramp: 300 left from 0 and the right, 200 right from the left; reset on reaching 1200 either way.
    EXPECT(sound_ramp_next(0), -300);
    EXPECT(sound_ramp_next(-300), -100);
    EXPECT(sound_ramp_next(-100), 100);
    EXPECT(sound_ramp_next(100), -200);
    EXPECT(sound_ramp_next(-1), 199);
    EXPECT(sound_ramp_next(-1000), -800);
    EXPECT(sound_ramp_next(-1100), -900);
    EXPECT(sound_ramp_next(-1400), 0);  // reaching -1200 resets
    EXPECT(sound_ramp_next(-1401), 0);          // -1201 is past -1200
    EXPECT(sound_ramp_next(1499), 1199);
    EXPECT(sound_ramp_next(1500), 0);
    EXPECT(sound_ramp_next(-1199), -999);

    // Mood ids and their slots (0xc8 and 0xd0 share the timer's); anything else is a bank effect.
    EXPECT(sound_mood_slot(0xc7), 0);
    EXPECT(sound_mood_slot(0xc8), 0x13c);
    EXPECT(sound_mood_slot(0xc9), 0x130);
    EXPECT(sound_mood_slot(0xca), 0x140);
    EXPECT(sound_mood_slot(0xcc), 0x148);
    EXPECT(sound_mood_slot(0xcf), 0x134);
    EXPECT(sound_mood_slot(0xd0), 0x13c);
    EXPECT(sound_mood_slot(0xd1), 0x154);
    EXPECT(sound_mood_slot(0xd5), 0x164);
    EXPECT(sound_mood_slot(0xd6), 0);
    EXPECT(sound_mood_slot(-1), 0);
    EXPECT(sound_mood_slot(5), 0);

    // A unit's engine sound. Plan 8: native 0x5c (only when quiet), else 0x42 always.
    EXPECT(effect(8, 0, 0, 1, 1, 1, 0), 0x5c);
    EXPECT(always(8, 0, 0, 1), 0);
    EXPECT(effect(8, 3, 0, 0, 1, 1, 0), 0x42);
    EXPECT(always(8, 3, 0, 0), 1);
    EXPECT(always(0, 3, 0, 0), 0);
    // Infantry: unarmed 0x42; armed 0x40, or for native life by design.
    EXPECT(effect(0, 0, 20, 0, 0, 1, 0), 0x42);
    EXPECT(effect(0, 0, 20, 1, 0, 1, 0), 0x42);
    EXPECT(effect(0, 0, 20, 0, 4, 1, 0), 0x40);
    EXPECT(effect(0, 0, 20, 0, -1, 1, 0), 0x40);  // psi counts as armed
    EXPECT(effect(0, 0, 0x10, 1, 4, 1, 0), 0x5d);
    EXPECT(effect(0, 0, 0x12, 1, 4, 1, 0), 0x5d);
    EXPECT(effect(0, 0, 8, 1, 4, 1, 0), 0x38);
    EXPECT(effect(0, 0, 0xf, 1, 4, 1, 0), 0x5e);
    EXPECT(effect(0, 0, 0xe, 1, 4, 1, 0), 0x5b);
    // Other chassis: 1 and 2 before the native designs 0xe and 9, the rest after.
    EXPECT(effect(0, 1, 0xe, 0, 1, 1, 0), 0x48);
    EXPECT(effect(0, 2, 9, 0, 1, 1, 0), 0x31);
    EXPECT(effect(0, 3, 0xe, 0, 1, 1, 0), 0x5f);
    EXPECT(effect(0, 7, 9, 0, 1, 1, 0), 0x60);
    EXPECT(effect(0, 3, 20, 0, 1, 1, 0), 0x45);
    EXPECT(effect(0, 4, 20, 0, 1, 1, 0), 0x46);
    EXPECT(effect(0, 5, 20, 0, 1, 1, 0), 0x47);
    EXPECT(effect(0, 6, 20, 0, 1, 1, 0), 0x44);
    EXPECT(effect(0, 7, 20, 0, 1, 1, 0), 0x43);
    EXPECT(effect(0, 8, 20, 0, 1, 1, 0), 0x4b);
    // Past the nine chassis: design 8, the triad, plan 0xc, then the weapon against the speed.
    EXPECT(effect(0, 9, 8, 0, 1, 1, 1), 0x38);
    EXPECT(effect(0, 9, 20, 0, 1, 1, 1), 0xc);
    EXPECT(effect(0, 9, 20, 0, 1, 1, 2), 0x12);
    EXPECT(effect(0xc, 9, 20, 0, 1, 1, 0), 0x14);
    EXPECT(effect(0, 9, 20, 0, 0, 1, 0), 0x2e);
    EXPECT(effect(0, 9, 20, 0, 3, 3, 0), 0x1a);
    EXPECT(effect(0, 9, 20, 0, 4, 3, 0), 7);
    EXPECT(effect(0, 9, 20, 0, -2, 0, 0), 0x1a);

    // File names: ".wav" added when there is no dot.
    char buf[256];
    sound_fx_file(buf, "fx\\", "zap.wav", ".wav");
    EXPECT(strcmp(buf, "fx\\zap.wav"), 0);
    sound_fx_file(buf, "fx\\", "fx\\hum", ".wav");
    EXPECT(strcmp(buf, "fx\\fx\\hum.wav"), 0);
    sound_fx_file(buf, "", "fx\\hum", ".wav");
    EXPECT(strcmp(buf, "fx\\hum.wav"), 0);
    sound_fx_file(buf, "x.", "boom", ".wav");  // a dot in the prefix counts
    EXPECT(strcmp(buf, "x.boom"), 0);

    if (failures) return 1;
    printf("engine_sound: ok\n");
    return 0;
}
