// The Start Game setup dialogs (map menu, world size, custom planet, config_game). See setupdlg.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// The ocean setting a random map takes: a roll r of rand() picks 2, 1 or 0 (seven faces, (r % 7 + 1) / 2 clamped to 2,
// taken from 2).
int setupdlg_random_ocean(int r);
// The erosion setting a random map takes: 1, or 2 when r % 6 is 5.
int setupdlg_random_erosion(int r);
// A custom map's side as typed: clamped to 16..256.
int setupdlg_clamp_side(int v);
// The custom planet's picture name for one of its three pictures (index 0 to 2) of a setting (1 ocean, 5 clouds, 6 life):
// "S?L?C?.PCX" with the setting's own letter at the index and the other two from the current settings (each clamped to 1..3
// after adding 1). Writes into name, which holds the original's template.
void setupdlg_planet_pcx(char *name, int setting, int index, int ocean, int clouds, int life);
// The custom rules dialog's check boxes as a bit field from the rules word and the game state word (the dialog's order),
// and the rules word's bits back from them (ORed into the rules word; the state bits are returned in *state_bits).
uint32_t setupdlg_rules_to_boxes(uint32_t rules, uint32_t state);
uint32_t setupdlg_boxes_to_rules(uint32_t boxes, uint32_t *state_bits);
