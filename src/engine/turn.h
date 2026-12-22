// The world's own turn: Planet's growth and native life (see turn.c).
#pragma once

struct map_tile;

void native_life_spawn(void);
void fungal_tower_spread(void);

// What forest or kelp growing next to a square scores there: -1 where it can't grow (too low, dry and high, a
// landmark, rocky, built on), else the drier the better, less a point for rockiness.
int growth_score(const struct map_tile *t);
// How many random squares growth tries in a turn.
int growth_tries(int turn, int area);
// Whether it is early enough in the game for one native at a time.
int natives_early(int turn, int native_life, int difficulty);
// How many mind worms an Isle of the Deep brings (at most its cargo).
int natives_count(int turn, int native_life, int difficulty, int doubled, int early);
