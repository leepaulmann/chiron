// Unit test for the network debug window's text and layout (src/ui/debugwin.c): no game files needed. The expected strings and rows
// follow the original's draw (0x5c9920): strcat of the label and _itoa(value, 10), the heading "N" + ". " + " ", and the first
// record's row 3 + h + (3h)/2 with the half rounded towards zero (cdq; sub; sar).
#include <stdio.h>
#include <string.h>

#include "../src/ui/debugwin.h"

static int failures;
static void check_str(int line, const char *got, const char *want) {
    if (strcmp(got, want)) {
        printf("FAIL line %d: \"%s\", expected \"%s\"\n", line, got, want);
        failures++;
    }
}
static void check_int(int line, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %ld, expected %ld\n", line, got, want);
        failures++;
    }
}

int main(void) {
    char out[0x100];
    debugwin_line(out, "Host ID: ", 7);
    check_str(__LINE__, out, "Host ID: 7");
    debugwin_line(out, "Last time: ", -3);
    check_str(__LINE__, out, "Last time: -3");
    debugwin_line(out, "Flags: ", 255);
    check_str(__LINE__, out, "Flags: 255");
    debugwin_line(out, "Sending: ", (int32_t)0x80000000);
    check_str(__LINE__, out, "Sending: -2147483648");
    debugwin_heading(out, 0, ". ", " ");
    check_str(__LINE__, out, "0.  ");
    debugwin_heading(out, 15, ". ", " ");
    check_str(__LINE__, out, "15.  ");
    check_int(__LINE__, debugwin_first_row(16), 3 + 16 + 24);
    check_int(__LINE__, debugwin_first_row(15), 3 + 15 + 22);  // 45 / 2 = 22
    check_int(__LINE__, debugwin_first_row(-3), 3 - 3 - 4);    // -9 / 2 = -4, towards zero
    if (failures) return 1;
    printf("ui_debugwin: ok\n");
    return 0;
}
