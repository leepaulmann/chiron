// Map generation, reimplemented from terranx.exe 2.0; see mapgen.c.
#pragma once

#include <stdint.h>

// Changing altitude.
void alt_set(int x, int y, int altitude);
void alt_set_both(int x, int y, int altitude);
void world_alt_set(int x, int y, int altitude, int both);
void world_raise_alt(int x, int y);
void world_lower_alt(int x, int y);

// Painting land.
void brush(int x, int y, int altitude);
void paint_land(int x, int y, int altitude, int size);
void build_continent(int size);
void build_hills(int altitude);
void world_riverbeds(void);

// Making a map.
void map_wipe(void);
int world_validate(void);
void world_temperature(void);
void world_analysis(void);
void world_alt_put_detail(int x, int y);
void world_polar_caps(void);
void world_linearize_contours(void);
void world_erosion(void);
void world_rocky(void);
void world_fungus(void);
void world_rivers(void);
void world_shorelines(void);
void world_rainfall(void);
void world_climate(void);
void world_build(void);

// Value noise that shapes erosion and fungus (a C++ object on the original's stack): a random 18 x 18 grid of 0 to 15
// at 0x169, wrapped to 19 x 19, and a 17 x 17 copy of its corner at 0, wrapped at 16, that the samples read. The game's
// methods on it, which only the original's erosion and fungus call: fill it from rand(); a sample at (x, y) in 256ths
// of a cell, 0 to 480; and two scales of it, 0 to 100, the fine one's coordinates shifted by `shift` more.
struct noise {
    int8_t cell[0x2e4];
};
void __attribute__((thiscall)) world_noise_fill(struct noise *n);
int __attribute__((thiscall)) world_noise_sample(struct noise *n, int x, int y);
int __attribute__((thiscall)) world_noise_octaves(struct noise *n, int x, int y, int shift);

// Landmarks: each at (x, y), or a site of its own when that is off the map.
void world_crater(int x, int y);
void world_monsoon(int x, int y);
void world_sargasso(int x, int y);
void world_ruin(int x, int y);
void world_dune(int x, int y);
void world_diamond(int x, int y);
void world_fresh(int x, int y);
void world_volcano(int x, int y, int no_name);
void world_borehole(int x, int y);
void world_temple(int x, int y);
void world_unity(int x, int y);
void world_fossil(int x, int y);
void world_canyon(int x, int y);
void world_mesa(int x, int y);
void world_ridge(int x, int y);
void world_geothermal(int x, int y);
void world_landmarks(void);
