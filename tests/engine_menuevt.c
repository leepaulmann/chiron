// Unit test for menuevt.c's pure part: how a PullDown line's or a Menu title's label becomes its text and its key,
// worked out from PullDown_add_item (0x5f89d0), rename_item (0x5f8e50) and Menu_add_menu (0x5faef0). No game files.
#include <stdio.h>
#include <string.h>

#include "../src/engine/menu.h"

static int failures;

static void label(const char *in, const char *text, int key_at, const char *after) {
    char src[64], out[64];
    char *hotkey = NULL;
    strcpy(src, in);
    out[0] = 0;
    menuevt_copy_label(out, &hotkey, src);
    int at = hotkey ? (int)(hotkey - out) : -1;
    if (strcmp(out, text) || at != key_at || strcmp(src, after)) {
        printf("FAIL \"%s\": text \"%s\" key at %d, label left \"%s\"; expected \"%s\", %d, \"%s\"\n", in, out, at, src, text, key_at,
               after);
        failures++;
    }
}

int main(void) {
    label("Plain", "Plain", -1, "Plain");
    label("&Game", "Game", 0, "&Game");
    label("Sa&ve Game", "Save Game", 2, "Sa&ve Game");
    label("Fish & Chips", "Fish & Chips", -1, "Fish & Chips");  // "& " is not a key
    label("A&&B", "A&B", -1, "A&&B");                          // "&&" keeps one '&' and has no key
    label("&", "", 0, "&");                                      // the key is the terminating NUL
    label("x&y&z", "xy&z", 1, "x&y&z");                          // only the first '&' counts
    if (failures) return 1;
    printf("engine_menuevt: ok\n");
    return 0;
}
