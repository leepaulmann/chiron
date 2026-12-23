// Helpers of the diplomacy between factions that sit between the talks and
// the AI's diplomacy (see relations.c).
#pragma once

#include <stdint.h>

// Whether the game is near its end for the AI's reckoning: a human player
// has cornered the energy market, a faction is about to win the Council, or
// with the Voice of Planet built a human player has the tech for the Psi
// Gate or the Voice.
int climactic_battle(void);
// Whether a base of `faction` joins up with one of `other`'s through their
// own territory (by land, or with `by_sea` also over water), within
// `region` (0 for any). Marks the squares it looks at (map_tile.unk_6).
int contiguous(int faction, int other, int region, int by_sea);
// Whether contact is made at once in a network or email game (the
// players' preference).
int auto_contact(void);
// `faction` pledges a truce with `other`; with `show`, the diplomacy
// window's caption and a message say so.
void pledge_truce(int faction, int other, int show);
// The diplomacy window's caption: the other faction's name and its mood.
void diplomacy_caption(int faction, int other);
// The index of the caption's mood word for the talks' friction (which a
// vendetta raises to 15).
int caption_mood(int vendetta);
// The debug popup on a square of interest (two texts and three numbers).
void danger(char *a, char *b, int n1, int n2, int n3);
// The popups' wait callbacks: 1 when a popup may go on (in a network game
// after pumping the other players' messages), 0 when the game is quitting.
int pop_wait(void);
int pop_wait_state(void);
// The network's checksum: `seed` xor every byte of p[0..n).
int checksum(const uint8_t *p, int n, int seed);
// Bits of a faction's agenda towards another: read, and set or cleared.
int has_agenda(int faction, int other, uint32_t agenda);
void set_agenda(int faction, int other, uint32_t agenda, int on);
// Whether the current faction sees into `faction`'s affairs.
int spying(int faction);
// The messages and treaties of a pact broken, and of a faction joining another against a human player.
void pact_unpact(int faction, int other);
void enemies_unpact(int faction, int other);
void enemies_team_up(int faction, int other, int target);
// The third faction whose base `other`'s units cross `faction`'s land to attack, while asked to withdraw, or 0.
int dont_withdrawal(int faction, int other);
// The base of `faction` to attack `base` from.
int attack_from(int base, int faction);
// Logs the seed and seeds the C runtime's generator.
void my_srand(int seed);
