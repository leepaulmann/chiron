// Unit test for netwrap.c: the single-player paths of the network wrappers (the calls they stand in front of, the
// words they write), the packets' layouts as the network library gets them, the synch codes and the lock table's
// helpers on a small made-up map. The numbers are worked out from the disassembly.
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/jackalnet.h"
#include "../src/engine/netwrap.h"

static int failures;
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (int)(expr);                                               \
        if (got_ != (int)(want)) {                                            \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

static uint8_t image[0x600000];  // the game's memory from 0x400000
static uint8_t *at(uint32_t addr) { return image + (addr - 0x400000); }
static int32_t *word(uint32_t addr) { return (int32_t *)at(addr); }

enum { DAEMON = 0x93cd90, NET = 0x93f660, AUTOMATED = 0x93f664, PLAYER = 0x939284, PACKET_ID = 0x93e8bc };

// A map 8 squares wide (4 stored a row) and 8 high.
static struct map_tile tiles[4 * 8];
static struct map_tile *tiles_ptr = tiles;
static int32_t width = 8, height = 8, half_width = 4, area = 32;
static struct faction_data factions[8];
static struct veh vehs[4];

// The stand-ins record their last call.
static int calls, last[8];
static void rec(int id, int a, int b, int c, int d) {
    calls++;
    last[0] = id, last[1] = a, last[2] = b, last[3] = c, last[4] = d;
}
static void treaty_on(int f, int o, uint32_t s) { rec(1, f, o, (int)s, 0); }
static void treaty_off(int f, int o, uint32_t s) { rec(2, f, o, (int)s, 0); }
static void set_treaty(int f, int o, uint32_t s, int on) { rec(3, f, o, (int)s, on); }
static void agenda_on(int f, int o, uint32_t s) { rec(4, f, o, (int)s, 0); }
static void agenda_off(int f, int o, uint32_t s) { rec(5, f, o, (int)s, 0); }
static void set_agenda(int f, int o, uint32_t s, int on) { rec(6, f, o, (int)s, on); }
static void trade_maps(int f, int o) { rec(7, f, o, 0, 0); }
static void tech_achieve(int f, int t, int from, int steal) { rec(8, f, t, from, steal); }
static void pact_ends(int f, int o) { rec(9, f, o, 0, 0); }
static int give_a_base(int b, int f) { rec(10, b, f, 0, 0); return 0; }
static void double_cross(int f, int o, int t) { rec(11, f, o, t, 0); }
static int order_veh(int v, int dir, int type) { rec(12, v, dir, type, 0); return 7; }
static int airdrop(int v, int x, int y, int type) { rec(13, v, x, y, type); return 8; }
static int action(int v) { rec(14, v, 0, 0, 0); return 9; }
static void THISCALL console_update(void *c, int unk) { rec(15, unk, 0, 0, 0); }
static int do_withdrawal(int f, int o) { rec(16, f, o, 0, 0); return 0; }
static int logs;
static void log_say(char *t, int a, int b, int c) { logs++; }
static uint32_t __attribute__((stdcall)) clock_now(void) { return 1234; }

static uint8_t sent[0x200];
static int sent_size, sent_to, sent_flag, sends;
static int THISCALL send_raw(void *d, void *p, int size, int to, int flag) {
    sends++;
    memcpy(sent, p, (size_t)size);
    sent_size = size, sent_to = to, sent_flag = flag;
    return 0x55;
}
static int synch_args[8];
static void THISCALL daemon_synch(void *d, int a, int b, int c, int dd, int e, int f, int g) {
    int v[8] = {(int)(intptr_t)d == (int)(intptr_t)at(DAEMON), a, b, c, dd, e, f, g};
    memcpy(synch_args, v, sizeof v);
}

// The map's lock marks: squares locked by a faction, as the stand-ins of 0x591c90 and 0x591cf0 keep them.
static int locked[8][8];
static int lock_square(int x, int y, int f) {
    if (locked[y][x] && locked[y][x] != f) return 1;
    locked[y][x] = f;
    return 0;
}
static void unlock_square(int x, int y, int f) {
    if (locked[y][x] == f) locked[y][x] = 0;
}
static int netmsgs;
static void THISCALL netmsg_pop(void *m, char *label, int delay, int unk, char *sound) { netmsgs++; }
static int host;
static int is_host(void) { return host; }

// CharUpperA, as the password check gets it through the import table.
static char *__attribute__((stdcall)) char_upper(char *t) {
    for (char *p = t; *p; p++)
        if (*p >= 'a' && *p <= 'z') *p -= 32;
    return t;
}

static int32_t w32(const uint8_t *p, int off) {
    int32_t v;
    memcpy(&v, p + off, 4);
    return v;
}

int main(void) {
    game_test_image = image;
    game_map = &tiles_ptr, game_map_width = &width, game_map_height = &height, game_map_area = &area;
    game_map_half_width = &half_width;
    game_factions = factions, game_vehs = vehs;
    game_treaty_on = treaty_on, game_treaty_off = treaty_off, game_set_treaty = (void *)set_treaty;
    game_agenda_on = agenda_on, game_agenda_off = agenda_off, game_set_agenda = (void *)set_agenda;
    game_trade_maps = (void *)trade_maps, game_tech_achieve = tech_achieve, game_pact_ends = (void *)pact_ends;
    game_give_a_base = (void *)give_a_base, game_double_cross = (void *)double_cross;
    game_do_withdrawal = (void *)do_withdrawal;
    game_order_veh = order_veh, game_action_airdrop = (void *)airdrop, game_action = (void *)action;
    game_console_update_data = console_update;
    game_log_say = (void *)log_say, game_time_get_time = clock_now;
    *(void **)at(0x669368) = (void *)clock_now;  // the import table's slot, which now() reads
    game_net_send_raw = send_raw, game_net_daemon_synch = daemon_synch;
    game_map_lock_square = lock_square, game_map_unlock_square = unlock_square, game_net_is_host = is_host;
    game_netmsg_pop = (void *)netmsg_pop;
    void *d = at(DAEMON);
    *word(PLAYER) = 3;

    // Outside a network game: the senders make the local call, the orders theirs with type 3.
    net_treaty_on(1, 2, 0x10, 1);
    EXPECT(last[0], 1); EXPECT(last[1], 1); EXPECT(last[2], 2); EXPECT(last[3], 0x10);
    net_set_treaty(2, 3, 4, 1, 0);
    EXPECT(last[0], 3); EXPECT(last[4], 1);
    net_agenda_off(4, 5, 0x20, 1);
    EXPECT(last[0], 5); EXPECT(last[3], 0x20);
    net_maps(1, 6, 1);
    EXPECT(last[0], 7); EXPECT(last[2], 6);
    net_tech(2, 40, 5, 1);
    EXPECT(last[0], 8); EXPECT(last[2], 40); EXPECT(last[3], 5); EXPECT(last[4], 0);
    net_cede_base(9, 4, 0);
    EXPECT(last[0], 10); EXPECT(last[1], 9); EXPECT(last[2], 4);
    net_double_cross(1, 2, 3, 0);
    EXPECT(last[0], 11); EXPECT(last[3], 3);
    EXPECT(net_withdrawal(1, 2, 0), 0);
    EXPECT(last[0], 16);
    EXPECT(net_order_veh(d, 2, 5, 0), 7);
    EXPECT(last[0], 12); EXPECT(last[1], 2); EXPECT(last[2], 5); EXPECT(last[3], 3);
    EXPECT(net_airdrop(d, 1, 4, 6), 8);
    EXPECT(last[0], 13); EXPECT(last[4], 3);
    EXPECT(net_action(d, 3, 0), 9);
    EXPECT(last[0], 14);

    // net_energy: both sides' credits (faction 0 skipped), then the info panel; net_loan: the loan words.
    factions[2].energy_credits = 100, factions[5].energy_credits = 10;
    net_energy(2, -30, 5, 30, 1);
    EXPECT(factions[2].energy_credits, 70); EXPECT(factions[5].energy_credits, 40); EXPECT(last[0], 15);
    net_energy(0, 99, 5, 1, 0);
    EXPECT(factions[0].energy_credits, 0); EXPECT(factions[5].energy_credits, 41);
    net_loan(3, 4, 120, 12);
    EXPECT(factions[3].loan_balance[4], 120); EXPECT(factions[3].loan_payment[4], 12);

    // The daemon's single-player answers and words.
    *(int32_t *)((uint8_t *)d + 0x1bac) = 1, *(int32_t *)((uint8_t *)d + 0x1bc4) = 1;
    *(int32_t *)((uint8_t *)d + 0x1b78) = 5;
    EXPECT(net_unlock_veh(d), 0);
    EXPECT(*(int32_t *)((uint8_t *)d + 0x1b78), 0); EXPECT(*(int32_t *)((uint8_t *)d + 0x1bc4), 0);
    EXPECT(*(int32_t *)((uint8_t *)d + 0x1bac), 1);  // the lock word stays outside a network game
    int32_t v = 0;
    *(int32_t *)((uint8_t *)d + 0x1bcc) = 4;
    EXPECT(net_maybe_lock(d, &v, 1, 0, 0, 0, 0), 0);
    EXPECT(*(int32_t *)((uint8_t *)d + 0x1bcc), 4);
    EXPECT(net_maybe_lock(d, &v, 0, 0, 0, 0, 0), 1);  // a lock held: refused, with a NetMsg from the second time
    EXPECT(netmsgs, 1);
    *(int32_t *)((uint8_t *)d + 0x1bac) = 0;
    EXPECT(net_maybe_lock(d, &v, 0, 0, 0, 0, 0), 0);
    EXPECT(*(int32_t *)((uint8_t *)d + 0x1bcc), 0);
    EXPECT(net_lock(d, 0, 1, 1, 0, 0, 0), 0);
    EXPECT(net_talk(d, 1, 2), 0);
    EXPECT(net_add_global(d), 0);
    logs = 0;
    EXPECT(net_lock_base(d, 0, 0, 0, 0), 0);
    net_unlock_base(d, 0);
    EXPECT(logs, 2);
    EXPECT(net_diplo_lock(0), 0);
    EXPECT(net_diplo_unlock(), 0);
    EXPECT(logs, 4);
    EXPECT(message_data(0x2212, 0, 1, 2, 3, 4), 0);
    EXPECT(sends, 0);

    // The synch codes.
    synch_veh(17);
    EXPECT(synch_args[0], 1); EXPECT(synch_args[1], 0x11); EXPECT(synch_args[2], 17); EXPECT(synch_args[3], 0);
    EXPECT(synch_args[6], 1); EXPECT(synch_args[7], 0x2101);
    synch_research(2);
    EXPECT(synch_args[1], 0xa);
    synch_pair(5, 6);
    EXPECT(synch_args[1], 0x16); EXPECT(synch_args[2], 5); EXPECT(synch_args[3], 6);
    synch_all();
    EXPECT(synch_args[1], 1); EXPECT(synch_args[2], 0);
    synch_23(9);
    EXPECT(synch_args[1], 0x23);

    // In a network game (the host, which sends to `to`): the packets.
    *word(NET) = 1, *word(0x93e8d0) = 1, *word(PACKET_ID) = 77;
    EXPECT(message_data(0x0105, 6, 1, 2, 3, 4), 0x55);
    EXPECT(sent_size, 0x20); EXPECT(sent_to, 6); EXPECT(sent_flag, 1);
    EXPECT(sent[0] | sent[1] << 8, 0x0105); EXPECT(w32(sent, 4), 3); EXPECT(w32(sent, 8), 1234);
    EXPECT(w32(sent, 12), 77); EXPECT(w32(sent, 16), 1); EXPECT(w32(sent, 28), 4);
    EXPECT(*word(AUTOMATED), 0);
    message_lock(0x2210, 11, 12, 13, 14, 15, 16, 2);
    EXPECT(sent_size, 0x28); EXPECT(w32(sent, 16), 12); EXPECT(w32(sent, 20), 13); EXPECT(w32(sent, 24), 11);
    EXPECT(w32(sent, 28), 15); EXPECT(w32(sent, 32), 16); EXPECT(w32(sent, 36), 14);
    message_base(0x4304, 8, "Alpha", 1);
    EXPECT(sent_size, 0x2c); EXPECT(w32(sent, 16), 8); EXPECT(strcmp((char *)sent + 0x14, "Alpha"), 0);
    EXPECT(sent_to, 0);  // a broadcast (0x4000)
    message_veh(0x2401, 4, 6, 2);
    EXPECT(sent_size, 0x18); EXPECT(w32(sent, 16), 4); EXPECT(w32(sent, 20), 6);
    message_text(0x0110, 2, "hi", 1, 2, 3, 4);
    EXPECT(sent_size, 0x40); EXPECT(w32(sent, 28), 4); EXPECT(strcmp((char *)sent + 0x20, "hi"), 0);
    int32_t words[3] = {7, 8, 9};
    EXPECT(message_words(0x0120, 2, words, 3), 0);
    EXPECT(sent_size, 0x90); EXPECT(w32(sent, 24), 9); EXPECT(w32(sent, 28), 0);
    message_chat(0x0130, 2, "chat");
    EXPECT(sent_size, 0x110); EXPECT(strcmp((char *)sent + 0x10, "chat"), 0);
    // The treaty sender in a network game: logged and sent, not called.
    calls = 0;
    net_treaty_off(1, 2, 0x40, 0);
    EXPECT(calls, 0); EXPECT(sent[0] | sent[1] << 8, 0x2442); EXPECT(w32(sent, 24), 0x40);
    *word(NET) = 0;

    // The pace helpers and the rectangle.
    EXPECT(net_pace_set(-3), 0); EXPECT(net_pace_set(16), 16); EXPECT(net_pace_scale(-5), -10);
    EXPECT(net_in_rect(2, 3, 2, 3, 4, 4), 1); EXPECT(net_in_rect(5, 3, 2, 3, 4, 4), 0);

    // The lock table: a square alone (flag 0x10) and a radius (flag 4) of the 21 offsets' first 25.
    struct net_locks *l = (struct net_locks *)((uint8_t *)d + 0x14a0);
    EXPECT(lock_take(l, 2, 0x10, 3, 3, 0x10, 5, 5), 0);
    EXPECT(locked[3][3], 2); EXPECT(locked[5][5], 2);
    EXPECT(lock_entry_busy(&l->entry[2]), 1);
    EXPECT(lock_take(l, 4, 0x10, 5, 5, 0x10, 1, 1), 1);  // faction 2 holds (5, 5): refused, all given back
    EXPECT(locked[1][1], 0); EXPECT(lock_entry_busy(&l->entry[4]), 0);
    EXPECT(lock_global(l, 4), 0);
    EXPECT(l->holder, 4); EXPECT(l->pending, 1);
    EXPECT(lock_global(l, 5), 1);
    EXPECT(lock_take(l, 5, 0, 0, 0, 0, 0, 0), 1);  // another holds the global lock
    host = 1;
    EXPECT(lock_check(l, 4), 0);  // faction 2 still holds squares
    lock_release_faction(l, 2);
    EXPECT(locked[3][3], 0); EXPECT(locked[5][5], 0);
    EXPECT(lock_check(l, 4), 1);
    EXPECT(l->pending, 0);
    lock_release_faction(l, 4);
    EXPECT(l->holder, 0);
    game_human_factions = at(0x9a64e8);
    at(0x9a64e8)[0] = 1 << 6, at(0x9a64e8)[1] = 1 << 6;
    EXPECT(lock_any_human(l), 0);
    EXPECT(lock_take_second(l, 6, 0, 7, 7), 0);
    EXPECT(lock_any_human(l), 1);
    // Off the map: taken (the square's words set) but nothing locked.
    struct net_lock_square s = {0};
    EXPECT(lock_square_take(&s, 1, 4, -1, 2), 0);
    EXPECT(s.flags, 5); EXPECT(s.x, -1); EXPECT(s.y, 2);
    lock_square_release(&s, 1);
    EXPECT(s.flags, 0); EXPECT(s.x, -1); EXPECT(s.y, -1);
    // lock_clear: the table emptied and the map's lock bits (0x38 of byte 5) cleared.
    for (int i = 0; i < 32; i++) ((uint8_t *)&tiles[i])[5] = 0xff;
    lock_clear(l);
    EXPECT(((uint8_t *)&tiles[31])[5], 0xc7); EXPECT(l->entry[6].square[1].x, -1); EXPECT(l->holder, 0);

    // not_my_turn: only in a network game with simultaneous turns (0x9a681c bit 0x10), when the turn's player
    // (0x9a6820) is another; net_is_host: the same test turned round, or the host word 0x93e8c0 while waiting.
    *word(NET) = 0, *word(0x9a681c) = 0x10, *word(0x9a6820) = 2;
    EXPECT(not_my_turn(), 0);
    *word(NET) = 1;
    EXPECT(not_my_turn(), 1);
    *word(0x9a6820) = 3;
    EXPECT(not_my_turn(), 0);
    *word(0x9a681c) = 0, *word(0x9a6820) = 2;
    EXPECT(not_my_turn(), 0);
    *word(0x93e8c0) = 5, *word(0x93a938) = 0;
    EXPECT(net_is_host(), 5);
    *word(0x9a681c) = 0x10;
    EXPECT(net_is_host(), 0);
    *word(0x9a6820) = 3;
    EXPECT(net_is_host(), 1);
    *word(0x93a938) = 1;
    EXPECT(net_is_host(), 5);
    *word(NET) = 0;
    // The hotseat password's number: one more than the XOR of its bytes in upper case; 0 for none.
    *(void **)at(0x66931c) = (void *)char_upper;
    EXPECT(checksum_password(""), 0);
    EXPECT(checksum_password("a"), 'A' + 1);
    EXPECT(checksum_password("Ab"), ('A' ^ 'B') + 1);
    EXPECT(checksum_password("AB"), ('A' ^ 'B') + 1);
    EXPECT(checksum_password("aa"), 1);
    // The questions' check-box word.
    *word(0x9bc06c) = 0x10;
    console_check_bit(2, 1);
    EXPECT(*word(0x9bc06c), 0x14);
    console_check_bit(4, 0);
    EXPECT(*word(0x9bc06c), 4);

    // The network object without DirectPlay (0x9be600): the ticks do nothing, a talk key answers 7, and the
    // talk's end does nothing unless a talk is on.
    *word(0x9be600) = 0, *word(0x9be608) = DAEMON;
    EXPECT(jackal_tick(), 0);
    EXPECT(jackal_tick_2(), 0);
    *word(DAEMON + 0xd8) = 0, *word(DAEMON + 0xd4) = 9;
    EXPECT(jackal_talk_start(d, 3), 7);
    EXPECT(jackal_talk_start_2(d, 3), 7);
    EXPECT(*word(DAEMON + 0xd4), 9);
    jackal_talk_stop(d);
    EXPECT(*word(DAEMON + 0xd8), 0);
    EXPECT(jackal_system_messages(d), 0);

    if (failures) printf("%d failures\n", failures);
    else printf("netwrap: all passed\n");
    return failures != 0;
}
