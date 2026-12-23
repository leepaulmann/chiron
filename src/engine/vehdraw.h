// The model builders of the unit renderer (vehdraw.c): they put a vehicle's 3D parts into a Model object.
#pragma once

#include <stdint.h>

void vehdraw_construct_vehicle(int veh, void *model);
void model_build_abil(uint32_t abilities, void *model, int faction);
void model_build_chassis(int faction, int chassis, int weapon, int armor, int reactor, void *model);
void model_build_weapon(int faction, int chassis, int weapon, void *model);
void model_build_armor(int owner, int chassis, int weapon, int armor, int flag, void *model);
void model_build_reactor(int owner, int chassis, int weapon, int reactor, int abilities, void *model);
void vehdraw_projection(void);
// Entry `index` (corner heights h1..h4 at 1..7: ((h1 - 1) * 7 + h2 - 1) * 7 ...) of slope table 0..3: a triangle's normal.
float *vehdraw_slope(int table, int index);
// The slope entry's index for corner heights 1..7 (each table's entry 0 is all 1s).
int vehdraw_slope_index(const int corner[4]);
void vehdraw_view(int veh, int facing, int steps, int flags);
void vehdraw_draw(void *buf, int x, int y, int step, int zoom);
void vehdraw_draw_tilt(void *buf, int veh, int x, int y, int flags, int zoom, int tilt);
int vehdraw_turn(int veh, int facing, int speed, int flags);
int vehdraw_turn_frames(float from, float to, int speed, float full, float k, float *step);
void vehdraw_draw_turn(void *buf, int x, int y, int step, int zoom);
// The matrix that stands a model on ground whose up vector is `up` (three floats); `out` is a 3 by 3 matrix.
void vehdraw_mat_from_up(const float *up, float *out);

// The Model object's fields these functions touch.
enum {
    MODEL_SCALE = 0xd5,      // float, unaligned
    MODEL_PART_PTRS = 0x74c, // per part slot: three heap blocks of 1, 12 and 36 bytes
    MODEL_COUNT = 0x13cc,    // parts in use, at most MODEL_PARTS
    MODEL_SIZE = 0x13d0,     // every field a part add writes is below this
    MODEL_PARTS = 200,
};
