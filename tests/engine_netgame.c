// Unit test for netgame.c: the NetDaemon's player records, the list of deleted units and the renumbering of a
// packet's units, the hotseat hand-over's next player and the time controls' budget, on made-up data. The numbers
// are worked out from the disassembly.
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/netgame.h"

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

enum { DAEMON = 0x93cd90, HUMANS = 0x9a64e8, NET_FLAGS = 0x9a681c, NET_PLAYER = 0x9a6820, NET_HOST = 0x93e8c0 };

static struct veh vehs[16];
static int32_t veh_count = 16, turn = 10;
static int logs, log_a, log_b, sent, sent_type, sent_a;
static void log_say(char *t, int a, int b, int c) { logs++, log_a = a, log_b = b; }
static void message_data(int type, int to, int a, int b, int c, int d) { sent++, sent_type = type, sent_a = a; }

static void set_record(int i, int id, int faction) {
    *word(DAEMON + 0x78c + i * 0x19c) = id;
    *(int8_t *)at(DAEMON + 0x790 + i * 0x19c) = (int8_t)faction;
}

int main(void) {
    game_test_image = image;
    game_vehs = vehs, game_veh_count = &veh_count, game_turn = &turn;
    game_log_say = log_say, game_message_data = message_data;
    void *d = at(DAEMON);

    // The player records: record 0 is never looked at.
    set_record(0, 0x500, 6);
    set_record(2, 0x501, 3);
    set_record(5, 0x502, -1);
    EXPECT(net_player_slot(d, 0x501), 2);
    EXPECT(net_player_slot(d, 0x500), 0);
    EXPECT(net_player_faction(d, 0x502), -1);
    EXPECT(net_player_faction(d, 0x999), 0);
    EXPECT(net_player_id(d, 3), 0x501);
    EXPECT(net_player_id(d, 6), 0);
    EXPECT(net_faction_slot(d, -1), 5);
    EXPECT(net_faction_slot(d, 0), 1);  // (records 1, 3, 4, 6, 7 hold faction 0)

    // The list of deleted units, with humans 0x06.
    *(uint8_t *)at(HUMANS) = 0x06;
    struct net_deleted_list *l = (struct net_deleted_list *)at(DAEMON + 0x158c);
    for (int i = 0; i < 24; i++) l->entry[i].acked = 0x06;  // all free
    l->round = 3;
    EXPECT(del_free(l), 0);
    l->entry[0].acked = 0x02;
    EXPECT(del_free(l), 1);
    // Adding to round 3 takes the first free entry (1), then fills it.
    vehs[4].x = 7, vehs[4].y = 9;
    EXPECT(del_add(l, 4), 0);
    EXPECT(log_a, 4); EXPECT(log_b, 7);
    EXPECT(l->entry[1].round, 3); EXPECT(l->entry[1].acked, 0); EXPECT(l->entry[1].veh[0], 4);
    EXPECT(del_add(l, 9), 1);
    EXPECT(l->entry[1].count, 2);
    // Round 2's entry (0) has unit 2 deleted.
    l->entry[0].round = 2, l->entry[0].count = 1, l->entry[0].veh[0] = 2;
    // A unit numbered at round 1: 10 -> 9 (unit 2 below it) -> 8 (4 below it in round 3; the 9 deleted after it
    // is a number from after the 4 went, and 9 is not below 8).
    logs = 0;
    EXPECT(del_adjust(l, 10, 1), 8);
    EXPECT(logs, 1);
    EXPECT(del_adjust(l, 1, 1), 1);
    EXPECT(del_adjust(l, 2, 1), -1);
    EXPECT(del_adjust(l, 10, 2), -1);  // (9 is deleted in round 3, after the 4)
    EXPECT(del_adjust(l, 10, 3), 10);
    // The packets: a unit order about unit 10 from round 1, and a unit record's carried unit gone.
    uint8_t p[0x40] = {0};
    *(uint16_t *)p = 0x2403, *(int32_t *)(p + 0xc) = 1, *(int32_t *)(p + 0x10) = 10;
    EXPECT(net_fix_packet(d, p), 0);
    EXPECT(*(int32_t *)(p + 0x10), 8);
    *(int32_t *)(p + 0x10) = 2;
    EXPECT(net_fix_packet(d, p), 1);
    memset(p, 0, sizeof p);
    *(uint16_t *)p = 0x2101, *(int16_t *)(p + 0x10) = 0x11, *(int32_t *)(p + 0xc) = 1;
    *(int32_t *)(p + 0x14) = 12, p[0x35] = 1, *(int16_t *)(p + 0x38) = 2;
    EXPECT(net_fix_packet(d, p), 0);
    EXPECT(*(int32_t *)(p + 0x14), 9);
    EXPECT(*(int16_t *)(p + 0x38), -1);
    EXPECT(p[0x35], 0);
    del_clear(l, 1);
    EXPECT(l->entry[1].acked, 0xff); EXPECT(l->entry[1].count, 0);

    // The hotseat hand-over: humans 1, 3 and 6, all playing; after 3 comes 6, after 6 none.
    *(uint8_t *)at(NET_FLAGS) = 0x10, *word(NET_HOST) = 1;
    *(uint8_t *)at(HUMANS) = 0x4a, *(uint8_t *)at(HUMANS + 1) = 0xff;
    *word(NET_PLAYER) = 3;
    EXPECT(net_next_human(), 0);
    EXPECT(sent_type, 0x4309); EXPECT(sent_a, 6);
    *word(NET_PLAYER) = 6;
    EXPECT(net_next_human(), 1);
    EXPECT(*word(0x93a950), 1);
    *word(NET_HOST) = 0;
    EXPECT(net_next_human(), 0);

    // The time budget: setting 1 gives 60 s, 2 per base, 1 per unit; faction 1 human with 5 bases and 3 units
    // (one of them on hold), turn 10: (10 + 2) / 1 + 0 = 12 < 60, so 60 s.
    int32_t *row = word(0x94f1bc + 0x20);
    row[0] = 60, row[1] = 2, row[2] = 1, row[3] = 0;
    *word(0x9a64e0) = 1;
    *(uint8_t *)at(HUMANS) = 0x02;
    *word(0x96fb08) = 5;
    veh_count = 3;
    for (int v = 0; v < 3; v++) memset(&vehs[v], 0, sizeof vehs[v]), vehs[v].faction = 1;
    vehs[1].order = 2;
    turn_time_budget();
    EXPECT(*word(0x9a64e4), 60000);
    row[1] = 30;  // now (150 + 2) / 1 = 152
    turn_time_budget();
    EXPECT(*word(0x9a64e4), 152000);
    turn = 4;  // doubled in the first five turns
    turn_time_budget();
    EXPECT(*word(0x9a64e4), 304000);

    if (failures) return 1;
    printf("engine_netgame: ok\n");
    return 0;
}
