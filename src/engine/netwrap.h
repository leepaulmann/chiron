// The network wrappers (see netwrap.c): the NetDaemon's locks, waits and orders, the diplomacy senders, the
// packet builders (message_*), the synch_* notices and the lock table's helpers.
#pragma once

#include <stdint.h>

#include "shadow.h"

// The lock table at NetDaemon+0x14a0: an entry per faction, each with two lock squares, then the holder of the
// global lock and whether it is still to be announced.
struct net_lock_square {
    int32_t x, y;
    uint32_t flags;  // 1 held, 4 a radius (8 the larger), 0x10 the square alone
};
struct net_lock_entry {
    uint8_t busy;
    uint8_t pad[3];
    struct net_lock_square square[2];
};
struct net_locks {
    struct net_lock_entry entry[8];
    int32_t holder;   // 0xe0: the faction holding the global lock, or 0
    int32_t pending;  // 0xe4: its grant still to be sent
    int32_t unk_e8;
};
_Static_assert(sizeof(struct net_lock_entry) == 0x1c, "lock entry");
_Static_assert(sizeof(struct net_locks) == 0xec, "lock table");

// The daemon's methods (this is the NetDaemon at 0x93cd90).
int THISCALL net_receive(void *d);
void THISCALL net_daemon_pump(void *d);
int THISCALL net_wait(void *d, const char *text, int32_t *word, int value, unsigned ms);
int THISCALL net_talk(void *d, int a, int b);
int THISCALL net_talk_end(void *d);
int THISCALL net_lock(void *d, int flags, int x, int y, int a, int b, int c);
int THISCALL net_add_lock(void *d, int a, int b, int c);
int THISCALL net_add_global(void *d);
int THISCALL net_unlock(void *d);
int THISCALL net_lock_base(void *d, int base, int a, int b, int c);
void THISCALL net_unlock_base(void *d, int base);
int THISCALL net_lock_veh(void *d, int32_t *veh, int type, int a, int b, int c);
int THISCALL net_unlock_veh(void *d);
int THISCALL net_auto_lock(void *d, int32_t *veh, int type);
int THISCALL net_await_exec(void *d, int release);
int THISCALL net_await_synch(void *d);
void THISCALL net_await_diplo(void *d, int code);
int THISCALL net_maybe_lock(void *d, int32_t *veh, int a, int b, int x, int y, int type);
int THISCALL net_order_veh(void *d, int veh, int dir, int unk);
int THISCALL net_airdrop(void *d, int veh, int x, int y);
int THISCALL net_action(void *d, int veh, int unk);
void THISCALL net_note(void *d, int faction, int value);
int THISCALL net_send(void *d, void *packet, int size, int to);

// The diplomacy senders: in a network game a message (and, with `wait`, the answer awaited), else the local call.
void net_treaty_on(int faction, int other, uint32_t status, int wait);
void net_treaty_off(int faction, int other, uint32_t status, int wait);
void net_set_treaty(int faction, int other, uint32_t status, int on, int wait);
void net_agenda_on(int faction, int other, uint32_t agenda, int wait);
void net_agenda_off(int faction, int other, uint32_t agenda, int wait);
void net_set_agenda(int faction, int other, uint32_t agenda, int on, int wait);
void net_energy(int faction, int amount, int other, int other_amount, int wait);
void net_loan(int faction, int other, int balance, int payment);
void net_maps(int faction, int other, int wait);
void net_tech(int faction, int tech, int from, int wait);
void net_pact_end(int faction, int other, int wait);
int net_withdrawal(int faction, int other, int wait);
void net_cede_base(int base, int faction, int wait);
void net_double_cross(int faction, int other, int third, int wait);
int net_diplo_lock(int patience);
int net_diplo_unlock(void);

// The packet builders and the notices.
int net_pace_set(int pace);
int net_pace_scale(int value);
int net_in_rect(int x, int y, int x0, int y0, int x1, int y1);
int net_send_packet(void *packet, int size, int to);
int message_veh(int type, int a, int b, int to);
int message_base(int type, int a, const char *text, int to);
int message_data(int type, int to, int a, int b, int c, int d);
int message_wide(int type, int to, int a, int b, int c, int d, int e, int f, int g, int h);
int message_words(int type, int to, const int32_t *words, int count);
int message_lock(int type, int a1, int a2, int a3, int a4, int a5, int a6, int to);
int message_text(int type, int to, const char *text, int a, int b, int c, int d);
int message_chat(int type, int to, const char *text);
int net_synch(int code, int arg);
int net_synch2(int code, int a, int b);
int synch_veh(int veh);
int synch_base(int base);
int synch_energy(int faction);
int synch_research(int faction);
int synch_leader(int faction);
int synch_8(int a);
int synch_9(int a);
int synch_all(void);
int synch_alloc(int faction);
int synch_soc(int faction);
int synch_proto(int proto);
int synch_obs(int proto);
int synch_pair(int a, int b);
int synch_17(int a);
int synch_18(int a);
int synch_23(int a);

// The lock table's helpers.
void THISCALL lock_square_release(struct net_lock_square *s, int faction);
int THISCALL lock_square_take(struct net_lock_square *s, int faction, int flags, int x, int y);
void THISCALL lock_entry_clear(struct net_lock_entry *e);
int THISCALL lock_entry_busy(struct net_lock_entry *e);
void THISCALL lock_entry_release(struct net_lock_entry *e, int faction);
int THISCALL lock_entry_take(struct net_lock_entry *e, int faction, int f1, int x1, int y1, int f2, int x2, int y2);
int THISCALL lock_entry_take_second(struct net_lock_entry *e, int faction, int flags, int x, int y);
void THISCALL lock_clear(struct net_locks *l);
void lock_map_clear(void);
void THISCALL lock_release_faction(struct net_locks *l, int faction);
void THISCALL lock_tick(struct net_locks *l);
int THISCALL lock_check(struct net_locks *l, int faction);
int THISCALL lock_global(struct net_locks *l, int faction);
int THISCALL lock_take(struct net_locks *l, int faction, int flags, int x1, int y1, int f2, int x2, int y2);
int THISCALL lock_take_second(struct net_locks *l, int faction, int flags, int x, int y);
int THISCALL lock_any_human(struct net_locks *l);

// The small network questions and the e-mail game's tamper check.
int not_my_turn(void);                       // 0x52dc70
int net_is_host(void);                       // 0x52dba0
int checksum_password(const char *password); // 0x5390c0
void check_tamper(void);                     // 0x51e110
void console_check_bit(int bit, int on);     // 0x51dcc0 (unhooked: only the original on_key_click called it)

// For netgame.c's sweep (shadow mode): netwrap's mocks of the network library and the callees, and its network runs
// (all of the game's writable memory compared, the mocked calls recorded in the original's run and replayed to ours).
struct hook_writes;
struct hook_stats;
int netwrap_mock_enter(uint32_t addr, const int32_t *a, int n, uint32_t hash, int32_t *answer);
void netwrap_run_begin(struct hook_writes *w, int effect, int poll_after);
void netwrap_run_middle(struct hook_writes *w);
void netwrap_run_end(struct hook_writes *w, struct hook_stats *s, const char *what, int got, int want);
uint32_t netwrap_packet_hash(const void *p, int size);
// A block of the mocked mem_get's arena (each run starts it afresh), which the mocked free takes back.
void *netwrap_mock_block(int n);
// The e-mail game's tamper table's registry load (0x51e000) and save (0x51e090): nothing calls them.
void tamper_load(void);
void tamper_save(void);
void __attribute__((stdcall)) net_split(int a, int *parts, int *rem, int b);
