// The model builders of the unit renderer (vehdraw.c): they put a vehicle's 3D parts into a Model object.
#pragma once

#include <stdint.h>

void vehdraw_construct_vehicle(int veh, void *model);
void model_build_abil(uint32_t abilities, void *model, int faction);
void model_build_chassis(int faction, int chassis, int weapon, int armor, int reactor, void *model);
void model_build_weapon(int faction, int chassis, int weapon, void *model);
void model_build_armor(int owner, int chassis, int weapon, int armor, int flag, void *model);
void model_build_reactor(int owner, int chassis, int weapon, int reactor, int abilities, void *model);

// The Model object's fields these functions touch.
enum {
    MODEL_SCALE = 0xd5,      // float, unaligned
    MODEL_PART_PTRS = 0x74c, // per part slot: three heap blocks of 1, 12 and 36 bytes
    MODEL_COUNT = 0x13cc,    // parts in use, at most MODEL_PARTS
    MODEL_SIZE = 0x13d0,     // every field a part add writes is below this
    MODEL_PARTS = 200,
};
