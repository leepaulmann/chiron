// The turn drivers (turnflow.c): their pure parts, for the unit test.
#pragma once

#include <stdint.h>

// How many passes veh_turn (0x513b90) gives a unit on orders before it gives up on it: 100 for a go-to (order 0x18),
// else 20.
int turnflow_skip_limit(int order);

// What human_turn (0x514050) does when no unit is left to move, unless the scenario editor holds the turn: 0 ends the
// turn at once (turn_active cleared), 1 shows the end-of-turn notice and goes on waiting, 2 goes on waiting without
// it. `pause` is the "pause at the end of the turn" preference (bit 0 of 0x9a6490), `net` and `pbem` the network and
// e-mail games, `waited` whether the turn has waited for the player, `screen_up` whether the base screen or a report
// was up (bit 4 of the game's state).
int turnflow_end_choice(int pause, int net, int pbem, int waited, int screen_up);

// A rectangle taken in by 3 on each side, as control_turn (0x5275b0) frames the main screen's panels when it hands
// the screen to the next player of a hotseat game.
void turnflow_inset(int32_t rect[4]);

// The label of the hotseat hand-over popup: the password prompt when the faction has a password, else the plain one
// (game addresses).
uint32_t turnflow_switch_label(int32_t password);
