// Unit test for the preferences file's binary digits (prefs.c). No game files needed.
#include <stdio.h>
#include <string.h>

#include "../src/engine/prefs.h"

static int failures;

static void expect(uint32_t bits, const char *start, const char *want) {
    char out[80];
    strcpy(out, start);
    prefs_binary(out, bits, "1", "0");
    if (strcmp(out, want)) {
        printf("FAIL prefs_binary(0x%x) after \"%s\" = \"%s\", expected \"%s\"\n", bits, start, out, want);
        failures++;
    }
}

int main(void) {
    expect(0, "", "00000000");                 // eight digits at least
    expect(1, "", "00000001");
    expect(0x80, "", "10000000");
    expect(0x100, "", "100000000");            // a higher bit, and every zero below it
    expect(0x1a0e, "", "1101000001110");       // the rules' default
    expect(0x3a7168, "", "1110100111000101101000");
    expect(0x80000000u, "", "10000000000000000000000000000000");
    expect(0xbbe1dd96u, "0", "010111011111000011101110110010110");  // prefs_load's default, after prefs_get_2's "0"
    char out[16] = "";
    prefs_binary(out, 5, "x", "-");
    if (strcmp(out, "-----x-x")) printf("FAIL digit texts: \"%s\"\n", out), failures++;
    if (failures) return 1;
    printf("engine_prefs: ok\n");
    return 0;
}
