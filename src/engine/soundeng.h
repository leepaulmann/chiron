// The game's sound engine over soundx.dll (soundeng.c).
#pragma once

#include <stdint.h>

// The pure parts (tested in tests/engine_soundeng.c).
int soundeng_clamp(int v, int lo, int hi);
uint32_t soundeng_own_from_flags(uint32_t own, uint32_t flags);
uint32_t soundeng_flags_from_own(uint32_t r, uint32_t own, int looping);
uint32_t soundeng_cue_flags(uint32_t own);
uint32_t soundeng_kind_bit(int kind);
uint32_t soundeng_channel_volume(int v, double scale, uint32_t channel_vol);
