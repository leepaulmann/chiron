// Unit test for the dialog widgets' key movement (dlgwidget.c): where an arrow moves a RadioButton's, CheckBox's and
// SpriteBox's cursor, worked out from the originals' jump tables (0x60e184, 0x60fa18, 0x611580). No game files needed.
#include <stdio.h>

#include "../src/engine/dlgwidget.h"

static int failures;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (!(cond)) printf("FAIL " __VA_ARGS__), failures++; \
    } while (0)

static void radio(int key, int sel, int rows, int count, int taken, int want) {
    int out = -99;
    int r = dw_radio_key(key, sel, rows, count, &out);
    CHECK(r == taken && (!taken || out == want), "radio key 0x%x sel %d rows %d count %d: %d %d, expected %d %d\n", key, sel,
          rows, count, r, out, taken, want);
}

static void sprite(int key, int sel, int rows, int cols, int count, int taken, int moved, int want) {
    int out = -99, m = -1;
    int r = dw_sprite_box_key(key, sel, rows, cols, count, &out, &m);
    CHECK(r == taken && (!taken || (m == moved && out == want)),
          "sprite key 0x%x sel %d rows %d cols %d count %d: %d %d %d, expected %d %d %d\n", key, sel, rows, cols, count, r, m, out,
          taken, moved, want);
}

int main(void) {
    // RadioButton: 7 items in columns of 3.
    radio(0x25, 1, 3, 7, 1, 4);   // Left goes a column on
    radio(0x64, 5, 3, 7, 1, 5);   // past the end: back where it was
    radio(0x27, 4, 3, 7, 1, 1);   // Right a column back
    radio(0x66, 1, 3, 7, 1, 1);   // before the start: back where it was
    radio(0x26, 0, 3, 7, 1, 0);   // Up at the top stays
    radio(0x68, 3, 3, 7, 1, 2);
    radio(0x28, 6, 3, 7, 1, 6);   // Down at the end stays
    radio(0x62, 2, 3, 7, 1, 3);
    for (int key = 0; key < 0x100; key++) {
        int known = key == 0x25 || key == 0x26 || key == 0x27 || key == 0x28 || key == 0x62 || key == 0x64 || key == 0x66 || key == 0x68;
        int out;
        CHECK(dw_radio_key(key, 2, 3, 7, &out) == known, "radio key 0x%x taken?\n", key);
    }
    // CheckBox: Space toggles and stays; the arrows as the RadioButton's.
    int out, toggle;
    CHECK(dw_checkbox_key(0x20, 3, 3, 7, &out, &toggle) && toggle && out == 3, "checkbox Space\n");
    CHECK(dw_checkbox_key(0x25, 1, 3, 7, &out, &toggle) && !toggle && out == 4, "checkbox Left\n");
    CHECK(!dw_checkbox_key(0x0d, 1, 3, 7, &out, &toggle), "checkbox Return is not taken\n");
    CHECK(!dw_checkbox_key(0x61, 1, 3, 7, &out, &toggle), "checkbox pad 1 is not taken\n");
    // SpriteBox: 7 sprites, 3 rows, 3 columns.
    sprite(0x25, 4, 3, 3, 7, 1, 1, 1);  // Left a column back
    sprite(0x25, 2, 3, 3, 7, 1, 0, 2);  // in the first column: taken, no move
    sprite(0x25, 4, 3, 1, 7, 1, 0, 4);  // one column: no move
    sprite(0x27, 2, 3, 3, 7, 1, 1, 5);  // Right a column on
    sprite(0x27, 4, 3, 3, 7, 1, 0, 4);  // nothing to its right (7 is past the end)
    sprite(0x27, 6, 3, 3, 7, 1, 0, 6);  // last column
    sprite(0x26, 0, 3, 3, 7, 1, 0, 0);
    sprite(0x68, 5, 3, 3, 7, 1, 1, 4);
    sprite(0x28, 6, 3, 3, 7, 1, 0, 6);
    sprite(0x62, 5, 3, 3, 7, 1, 1, 6);
    sprite(0x20, 5, 3, 3, 7, 0, 0, 0);
    if (!failures) printf("engine_dlgwidget: all passed\n");
    return failures != 0;
}
