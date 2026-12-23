// Unit test for the setup screen's default player records (startup.c): made-up faction definitions and labels.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/startup.h"

static struct faction_def defs[FACTION_COUNT];
static char *label_list[1100], **labels_ptr = label_list;
static char label_1017[] = "Open";
static int failures;
static char *__attribute__((thiscall)) strings_get_stub(void *table, char *s) { return s; }

#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (expr);                                                    \
        if (got_ != (want)) {                                                 \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)
#define EXPECT_TEXT(got, want)                                                 \
    do {                                                                       \
        if (strcmp(got, want)) {                                               \
            printf("FAIL %s = \"%s\", expected \"%s\"\n", #got, got, want); \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static uint8_t *at(uint32_t a) { return (uint8_t *)game_at(a); }

int main(void) {
    game_test_image = calloc(0x5ca000, 1);
    game_faction_defs = defs, game_labels = &labels_ptr, game_strings_get = strings_get_stub;
    label_list[1017] = label_1017;
    for (int f = 1; f < FACTION_COUNT; f++) {
        snprintf(defs[f].leader_name, sizeof defs[f].leader_name, "Leader%d", f);
        snprintf(defs[f].formal_name, sizeof defs[f].formal_name, "Formal%d", f);
        snprintf(defs[f].adjective, sizeof defs[f].adjective, "Adj%d", f);
        snprintf(defs[f].leader_title, sizeof defs[f].leader_title, "Title%d", f);
        snprintf(defs[f].adj_leader, sizeof defs[f].adj_leader, "AdjL%d", f);
        defs[f].leader_female = f & 1;
    }
    memset(at(0x90dd14), 0x55, 0x90e8ec - 0x90dd14);
    *at(0x93d4b0) = 0x42;
    setup_defaults();
    EXPECT(*(int32_t *)at(0x90e778), 0);
    EXPECT(*at(0x90e79c), 0);
    EXPECT(*at(0x90e79d), 0x55);  // not written
    static const uint8_t block[12] = {0xff, 0x42, 2, 0x55, 0, 0, 2, 2, 2, 2, 2, 0xff};  // 0x90e8e0..0x90e8eb
    for (int i = 0; i < 12; i++) EXPECT(*at(0x90e8e0 + (uint32_t)i), block[i]);
    for (int k = 0; k < 7; k++) {
        uint8_t *r = at(0x90dd14 + 0x17c * (uint32_t)k);
        char want[32];
        EXPECT(r[0], 0xff);
        EXPECT(r[1], 0);
        EXPECT(r[2], 2);
        EXPECT(r[3], 0xff);
        EXPECT(r[4], 2);
        snprintf(want, sizeof want, "Leader%d", k + 1);
        EXPECT_TEXT((char *)r + 5, want);
        snprintf(want, sizeof want, "Formal%d", k + 1);
        EXPECT_TEXT((char *)r + 0x1d, want);
        EXPECT_TEXT((char *)r + 0x45, "Open");
        snprintf(want, sizeof want, "Adj%d", k + 1);
        EXPECT_TEXT((char *)r + 0x5d, want);
        snprintf(want, sizeof want, "Title%d", k + 1);
        EXPECT_TEXT((char *)r + 0xdd, want);
        snprintf(want, sizeof want, "AdjL%d", k + 1);
        EXPECT_TEXT((char *)r + 0xf5, want);
        EXPECT(r[0x175], (k + 1) & 1);
        EXPECT(r[0x176], 0x55);
        EXPECT(*(int32_t *)(r + 0x178), 0);
    }
    if (failures) return 1;
    printf("engine_startup: ok\n");
    return 0;
}
