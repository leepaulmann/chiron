// The network game's set-up window, "MULTIPLAYER SETUP" (the game's object at 0x80a6f8).
#ifndef CHIRON_UI_NETSETUP_H
#define CHIRON_UI_NETSETUP_H

#include <stdint.h>

enum { NETSETUP_RULES, NETSETUP_RULES2, NETSETUP_FLAGS };

uint32_t netsetup_option_bit(int id, int *which);
int netsetup_players_pick(int pick, int base);

#endif
