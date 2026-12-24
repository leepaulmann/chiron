// The scenario editor's screens (src/ui/scened.c): the pure parts, for the unit test.
#pragma once

#include <stdint.h>

#include "ui.h"

// The check boxes of the editor's questions (X_pop's checks word, 0x9bc06c) and the game words they stand for. Each
// function packs the words into the checks, leaving the bits it does not use as they were, or unpacks the checks into
// the words, clearing first the bits it owns.

// The personality of an AI faction (Ctrl+Shift+F8): the four "emphasis" words 0x3e0..0x3ec and the fight word 0x3dc
// of its faction record, four bits of its flags (0x400000..0x2000000) and its flags_ext bit 0x20.
struct scened_personality {
    int32_t emphasis[4];  // the faction's words 0x3e0, 0x3e4, 0x3e8, 0x3ec
    int32_t fight;        // 0x3dc: 1, -1 or 0
    uint32_t flags, flags_ext;
};
uint32_t scened_personality_pack(uint32_t checks, const struct scened_personality *p);
void scened_personality_unpack(uint32_t checks, struct scened_personality *p);

// The strategy of an AI faction (Shift+F12... 0x613): seven bits of its flags and six of its flags_ext.
uint32_t scened_strategy_pack(uint32_t checks, uint32_t flags, uint32_t flags_ext);
void scened_strategy_unpack(uint32_t checks, uint32_t *flags, uint32_t *flags_ext);

// The game rules (0x614): sixteen bits of the rules word (one of them inverted) and two of the view flags. The view
// flags are passed with those two bits already cleared, as the original clears them before it reads them.
uint32_t scened_rules_pack(uint32_t rules, uint32_t view);
void scened_rules_unpack(uint32_t checks, uint32_t *rules, uint32_t *view);

// The scenario rules (0x615): eleven bits of the rules word and four of the scenario word 0x9a681c.
uint32_t scened_scen_rules_pack(uint32_t checks, uint32_t rules, uint32_t scen);
void scened_scen_rules_unpack(uint32_t checks, uint32_t *rules, uint32_t *scen);

// The victory conditions (0x617): five bits of the rules word and eight of the view flags.
uint32_t scened_victory_pack(uint32_t checks, uint32_t rules, uint32_t view);
void scened_victory_unpack(uint32_t checks, uint32_t *rules, uint32_t *view);

// A unit's switches (the unit editor's first question): six bits of its flags and its state bit 0x100.
uint32_t scened_veh_pack(uint32_t checks, uint16_t flags, uint32_t state);
void scened_veh_unpack(uint32_t checks, uint16_t *flags, uint32_t *state);

// The diplomacy editor's layout (0x4db080), from its client width: the title strip, the faction list's box on the left
// third and the check boxes' box on the right half (both before their 3-pixel inset), and the four buttons along the
// bottom of the given rectangle (the Buffer's), left to right: 3, 2, 1 and OK (-1).
struct scened_diplo_layout {
    struct ui_rect title, list_box, check_box;
    struct ui_rect button[4];
};
void scened_diplo_layout(struct scened_diplo_layout *l, int width, struct ui_rect frame);

// The paint button's picture for a paint mode (0x4e0a50): 0x3f3 + the mode, or for an item mode (6..0x19) 0x3f9 + the
// item's place among the twenty paint items, one less for each item without a bit (`bits`, the items' bit words) at or
// before it, counted from the last item down.
int scened_paint_pic(int mode, const int32_t bits[20]);
