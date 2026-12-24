// The map's unit move animation (veh_scoot) and explosions (boom), vehanim.c.
#pragma once

#include <stdint.h>

void veh_scoot(int veh, int x, int y, int dir, int flags);
int boom(int x, int y, int flags);

// What they work out, kept apart for the unit test.
// A move's pace: the milliseconds per step (16, 10 in a network game; two thirds of it at sea and a third in the air,
// truncated; 0 for the player's own unit in a network game) and the number of steps (FastUnitAnim below 0: 9, 0: 6, above
// 0: 3; 4 in a network game).
void vehanim_scoot_pace(int net, int own, int triad, int fast, int *delay, int *steps);
// The turn's speed vehdraw_turn takes before a move: 0x19, 0x10 or 8 as FastUnitAnim is below 0, 0 or above.
int vehanim_turn_speed(int fast);
// A flic explosion's rectangle (left, top, right, bottom) around the point (px, py) under the square, for the planet buster's
// reach n over d at the window's zoom (num over den when num is positive, else (zoom + 16) / 16).
void boom_flic_rect(int px, int py, int n, int d, int zoom, int num, int den, int32_t r[4]);
// A sprite explosion's rectangle: w by h pixels at zoom 0, centred across (px) and standing on (py).
void boom_sprite_rect(int px, int py, int w, int h, int zoom, int num, int den, int32_t r[4]);
// The milliseconds a frame of an explosion is held: 50 for flags 0x12, else 25; none with Shift down, in a network game, or
// with the fast-battle preference for an explosion without 0x12.
int boom_frame_wait(int flags, int shift, int fast_pref, int net);
// The row of the explosion sprites (0x7ab460) for a unit's explosion that is not a weapon's: 3 for flags 0x100 (a native or
// a missile), 2 for 0x80, else 1 when the unit's reactor is past the first.
int boom_kind(int flags, int reactor);
