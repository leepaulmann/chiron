// Unit test for the transitions' arithmetic and the interface's mode stack (src/ui/transitions.c): no game files
// needed. The numbers are worked out by hand from the original's code (0x45d310, 0x45d380, 0x45d440, 0x45d970,
// 0x45dea0, 0x45e540).
#include <stdio.h>

#include "../src/ui/transitions.h"

static int failures;
static void check_(int line, const char *what, long got, long want) {
    if (got != want) {
        printf("FAIL line %d: %s = %ld, expected %ld\n", line, what, got, want);
        failures++;
    }
}
#define EXPECT(expr, want) check_(__LINE__, #expr, (long)(expr), (long)(want))

static void expect_stack(int line, int32_t depth, const int32_t *stack, int32_t want_depth, const int32_t *want) {
    check_(line, "depth", depth, want_depth);
    for (int i = 0; i <= want_depth; i++) check_(line, "stack entry", stack[i], want[i]);
}
#define EXPECT_STACK(d, s, wd, ...) expect_stack(__LINE__, d, s, wd, (const int32_t[]){__VA_ARGS__})

int main(void) {
    // Pushing: the same mode twice is one push; mode 10 only goes onto mode 0.
    int32_t stack[30] = {0}, depth = 0, old = -1;
    EXPECT(transitions_mode_push(&depth, stack, 3, &old), 1);
    EXPECT(old, 0);
    EXPECT(transitions_mode_push(&depth, stack, 3, &old), 0);
    EXPECT(transitions_mode_push(&depth, stack, 10, &old), 0);
    EXPECT(transitions_mode_push(&depth, stack, 5, &old), 1);
    EXPECT(old, 3);
    EXPECT(transitions_mode_push(&depth, stack, 3, &old), 1);
    EXPECT_STACK(depth, stack, 3, 0, 3, 5, 3);

    // Releasing from below the top takes out every entry from 1 up that holds the mode, and answers 0.
    EXPECT(transitions_mode_push(&depth, stack, 7, &old), 1);
    EXPECT(transitions_mode_release(&depth, stack, 3), 0);
    EXPECT_STACK(depth, stack, 2, 0, 5, 7);
    // On top it is popped.
    EXPECT(transitions_mode_release(&depth, stack, 7), 1);
    EXPECT_STACK(depth, stack, 1, 0, 5);
    // A mode not on the stack changes nothing; entry 0 is never looked at.
    EXPECT(transitions_mode_release(&depth, stack, 0), 0);
    EXPECT_STACK(depth, stack, 1, 0, 5);
    EXPECT(transitions_mode_release(&depth, stack, 5), 1);
    EXPECT(transitions_mode_release(&depth, stack, 5), 0);
    EXPECT(depth, 0);
    // Mode 10 onto an empty stack (mode 0 on top).
    EXPECT(transitions_mode_push(&depth, stack, 10, &old), 1);
    EXPECT_STACK(depth, stack, 1, 0, 10);

    // The slides.
    EXPECT(transitions_min_top(800), 0x5e);
    EXPECT(transitions_min_top(1024), 0xee);
    EXPECT(transitions_show_frames(0), 5);
    EXPECT(transitions_show_frames(1), 3);
    // 480 high in 5 frames: 96 each; 481: rounded up to 97.
    EXPECT(transitions_show_step(100, 580, 5), 96);
    EXPECT(transitions_show_step(100, 581, 5), 97);
    EXPECT(transitions_show_step(0, 7, 3), 3);
    EXPECT(transitions_hide_frames(0, 0, 0), 5);
    EXPECT(transitions_hide_frames(1, 0, 0), 3);
    EXPECT(transitions_hide_frames(0, 1, 0), 3);
    EXPECT(transitions_hide_frames(0, 0, 1), 3);
    EXPECT(transitions_hide_delay(25, 0, 0), 25);
    EXPECT(transitions_hide_delay(25, 1, 0), 12);
    EXPECT(transitions_hide_delay(25, 0, 1), 12);
    // A delay past 2^31 is halved as a signed number, towards zero.
    EXPECT(transitions_hide_delay(0xfffffffbu, 1, 0), 0xfffffffeu);

    // The scroll bar.
    EXPECT(transitions_scroll_frames(0), 6);
    EXPECT(transitions_scroll_frames(1), 3);
    EXPECT(transitions_scroll_side_step(0), 4);
    EXPECT(transitions_scroll_side_frames(0), 8);
    EXPECT(transitions_scroll_side_step(1), 8);
    EXPECT(transitions_scroll_side_frames(1), 4);

    if (failures) return 1;
    printf("ui_transitions: all passed\n");
    return 0;
}
