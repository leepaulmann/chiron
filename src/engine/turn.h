// The world's own turn: Planet's growth and native life (see turn.c).
#pragma once

struct map_tile;

void native_life_spawn(void);
void fungal_tower_spread(void);
void turn_phase(void);

// What forest or kelp growing next to a square scores there: -1 where it can't grow (too low, dry and high, a
// landmark, rocky, built on), else the drier the better, less a point for rockiness.
int growth_score(const struct map_tile *t);
// How many random squares growth tries in a turn.
int growth_tries(int turn, int area);
// Whether it is early enough in the game for one native at a time.
int natives_early(int turn, int native_life, int difficulty);
// How many mind worms an Isle of the Deep brings (at most its cargo).
int natives_count(int turn, int native_life, int difficulty, int doubled, int early);

// An air unit's damage after a turn out of fuel: a copter (range 1) loses three points a reactor, any other all its hit
// points; the byte the game keeps.
int air_damage(int damage, int reactor, int chassis, int range, int plan);
// An air unit's hit points as turn_phase counts them: 1 for plan 12, else ten a reactor (1 to 100).
int air_hp(int reactor, int plan);
// The sea level's step for the warming's coming change: 1 up, -1 down, 0 none.
int climate_step(int change);
// The chance of the aliens' landing on a turn: 1 in the result (1 for certain, 0 for none).
int aliens_odds(int turn);
