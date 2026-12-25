// The network game's own code in the game-logic range (see netgame.c): the NetDaemon's player records and list of
// deleted units, its reset and hang-up, the network's pump, the hotseat hand-over and the time controls.
#pragma once

#include <stdint.h>

#include "shadow.h"

// The list of deleted units at NetDaemon+0x158c: an entry per round of deletions, with the humans that have
// acknowledged it (all of them: free) and the units taken off, then the current round's number.
struct net_deleted {
    uint8_t acked;
    uint8_t pad[3];
    int32_t round;
    int16_t count;
    int16_t veh[25];
};
struct net_deleted_list {
    struct net_deleted entry[24];
    int32_t round;  // 0x5a0
};
_Static_assert(sizeof(struct net_deleted) == 0x3c, "deleted entry");
_Static_assert(sizeof(struct net_deleted_list) == 0x5a4, "deleted list");

int THISCALL net_player_slot(void *d, int id);
int THISCALL net_player_faction(void *d, int id);
int THISCALL net_player_id(void *d, int faction);
int THISCALL net_faction_slot(void *d, int faction);
void THISCALL del_clear(struct net_deleted_list *l, int i);
int THISCALL del_free(struct net_deleted_list *l);
int THISCALL del_adjust(struct net_deleted_list *l, int veh, int round);
int THISCALL del_add(struct net_deleted_list *l, int veh);
int THISCALL net_fix_packet(void *d, uint8_t *packet);
void THISCALL net_daemon_clear(void *d);
int THISCALL net_daemon_start(void *d, int how);
void THISCALL net_hang_up(void *d);
int net_next_human(void);
void turn_time_budget(void);
void net_synch_round(void);
void net_pump(void);
int file_check_byte(const char *name);
void THISCALL net_synch_game(void *d);
void THISCALL net_synch_setup(void *d);
int net_turn_done(int stage);
void net_static_init_a(void);
void net_static_init_b(void);
void net_static_init_c(void);
