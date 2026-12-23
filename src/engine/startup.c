// Two small tables the game fills before play: the setup screen's player records, reset to their defaults each time the
// main menu is entered (setup_defaults, 0x481e90; it sits among the multiplayer lobby's code, but single player runs it
// too), and the text colours the screens draw with, read from text.pcx at start-up (text_colors_load, 0x4ba220).
// Reimplemented from terranx.exe 2.0's disassembly.
//
// setup_defaults sets a block of setup bytes (0x90e778..0x90e8eb: the second of them copied from the byte 0x93d4b0) and
// the seven player records (0x17c bytes each from 0x90dd14), one per faction 1..7: four marker bytes, the faction's
// leader name, formal name, label 1017, adjective, leader title and leader adjective copied from its faction definition,
// its leader's sex, and a last word cleared. The original writes the marker bytes twice over (the second time the
// third one from the setup byte 0x90e8e2, set to 2 just before); only the final values are kept here.
//
// text_colors_load reads text.pcx into a Buffer on the stack (with its palette made the screen's), then takes the colour
// table's words (0x8c6b5c..0x8c6e63) from pixels of it: groups of pairs, one pair a row 16 pixels apart down a column
// pair, the second of a pair -1 where the pixel is colour 9 (none), and one group of triples taken as they are.
//
// Shadow checks. setup_defaults is a SHADOW_WRITER over what it writes; the game calls it only at the main menu, so a
// sweep (chained from the unit text module's) checks it each turn. text_colors_load makes and frees a Buffer, which a
// check cannot rewind: in shadow mode the original runs, and Chiron's is checked by a scene that compares the table
// with the original's (a state region in tests/scenes/unit_text.scene).
#include "startup.h"

#include <string.h>

#include "bufimg.h"
#include "bufobj.h"
#include "buffer.h"
#include "game.h"
#include "screen.h"
#include "shadow.h"

enum {
    SETUP_RECORDS = 0x90dd14, SETUP_RECORD_SIZE = 0x17c, SETUP_RECORD_COUNT = 7,
    SETUP_BYTES = 0x90e778,  // to 0x90e8eb
    SETUP_END = 0x90e8ec,
    SETUP_SOURCE = 0x93d4b0,  // byte copied to 0x90e8e1
    TEXT_COLORS = 0x8c6b5c, TEXT_COLORS_END = 0x8c6e64,
    TEXT_PCX = 0x687504,   // the picture's file name
    SCREEN_PALETTE = 0x94c590,
};

static uint8_t *byte_at(uint32_t addr) { return (uint8_t *)game_at(addr); }

void setup_defaults(void) {
    *(int32_t *)game_at(SETUP_BYTES) = 0;
    *byte_at(0x90e79c) = 0;
    *byte_at(0x90e8e0) = 0xff;
    *byte_at(0x90e8e4) = 0;
    *byte_at(0x90e8e5) = 0;
    *byte_at(0x90e8eb) = 0xff;
    *byte_at(0x90e8e1) = *byte_at(SETUP_SOURCE);
    *byte_at(0x90e8e2) = 2;
    for (uint32_t a = 0x90e8e6; a <= 0x90e8ea; a++) *byte_at(a) = 2;
    for (int i = 0; i < SETUP_RECORD_COUNT; i++) {
        uint8_t *r = byte_at(SETUP_RECORDS + SETUP_RECORD_SIZE * (uint32_t)i);
        const struct faction_def *D = &game_faction_defs[i + 1];
        *(int32_t *)(r + 0x178) = 0;
        r[0] = 0xff, r[1] = 0, r[2] = *byte_at(0x90e8e2), r[3] = 0xff, r[4] = 2;
        strcpy((char *)r + 0x05, D->leader_name);
        strcpy((char *)r + 0x1d, D->formal_name);
        strcpy((char *)r + 0x45, game_label(1017));
        strcpy((char *)r + 0x5d, D->adjective);
        strcpy((char *)r + 0xdd, D->leader_title);
        strcpy((char *)r + 0xf5, D->adj_leader);
        r[0x175] = (uint8_t)D->leader_female;
    }
}

// The colour table's groups in the original's order: where each starts (its first word), how many entries, the
// columns read and the first row (each entry the next row 16 pixels down).
static const struct color_group {
    uint32_t at;
    int count, x1, x2, y;
} pair_groups[] = {
    {0x8c6b8c, 9, 0x8, 0x12, 0x15},     {0x8c6ca4, 29, 0xcd, 0xd7, 0x24},   {0x8c6d8c, 11, 0x173, 0x17d, 0x24},
    {0x8c6e2c, 7, 0x234, 0x23e, 0x24},  {0x8c6c6c, 7, 0x232, 0x23c, 0xb0},  {0x8c6de4, 4, 0x2ce, 0x2d8, 0x25},
    {0x8c6bd4, 4, 0x7, 0x11, 0xbe},     {0x8c6bf4, 6, 0x6, 0x10, 0x126},    {0x8c6e04, 5, 0x175, 0x17f, 0x11e},
    {0x8c6b5c, 6, 0x175, 0x17f, 0x19e},
};
static const struct color_group triple_group = {0x8c6c24, 6, 0x8, 0x12, 0x1a4};  // a third column at 0x1c

static void text_colors_load(void) {
    struct game_buffer b;
    buffer_ctor(&b);
    buffer_load_pcx(&b, (const char *)game_at(TEXT_PCX), NULL, 10, 0xec);
    palette_set(game_at(SCREEN_PALETTE));
    for (size_t g = 0; g < sizeof pair_groups / sizeof pair_groups[0]; g++) {
        const struct color_group *G = &pair_groups[g];
        int32_t *w = (int32_t *)game_at(G->at);
        for (int i = 0; i < G->count; i++, w += 2) {
            int y = G->y + 16 * i;
            w[0] = buffer_get_pixel(&b, G->x1, y);
            w[1] = buffer_get_pixel(&b, G->x2, y);
            if (w[1] == 9) w[1] = -1;
        }
    }
    int32_t *w = (int32_t *)game_at(triple_group.at);
    for (int i = 0; i < triple_group.count; i++, w += 3) {
        int y = triple_group.y + 16 * i;
        w[0] = buffer_get_pixel(&b, triple_group.x1, y);
        w[1] = buffer_get_pixel(&b, triple_group.x2, y);
        w[2] = buffer_get_pixel(&b, 0x1c, y);
    }
    buffer_dtor(&b);
}

extern struct hook_module startup_module;

SHADOW_WRITER(&startup_module, void, setup_defaults, (void), (),
              WRITES(game_at(SETUP_RECORDS), SETUP_END - SETUP_RECORDS), "%s", "")
SHADOW_PASS(NULL, void, text_colors_load, (void), ())  // at start-up, before the labels a sweep needs

// setup_defaults once a turn, with the byte it copies changed (once the labels it copies one of are loaded).
static void startup_sweep(void) {
    if (!*game_labels) return;
    static unsigned slice;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    uint8_t keep = *byte_at(SETUP_SOURCE);
    *byte_at(SETUP_SOURCE) = (uint8_t)(slice++ * 37u);
    check_setup_defaults();
    *byte_at(SETUP_SOURCE) = keep;
    hooks_sweeping = sweeping;
}

static const struct hook startup_hooks[] = {
    HOOK(0x481e90, setup_defaults, 0xa0, 0xb0, 0xd4, 0x93, 0x00),                             // mov al, [0x93d4b0]
    HOOK(0x4ba220, text_colors_load, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xdb, 0x9b, 0x65, 0x00),  // ...; push -1; push handler
};
struct hook_module startup_module = {"startup", startup_hooks, HOOK_COUNT(startup_hooks), startup_sweep, NULL, -1};
