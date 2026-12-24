// A unit's description strings (unittext.c): its morale and its orders, a design's statistics, a facility's name and a
// place, added to a text.
#pragma once

void say_morale(char *buf, int veh, int faction_vs);
void say_morale_2(int veh, int faction_vs);
void say_orders(char *buf, int veh);
void say_orders_2(int veh);
void say_offense(char *buf, int proto);
void say_defense(char *buf, int proto);
void say_stats_3(char *buf, int proto);
void say_stats_2(char *buf, int proto);
void say_stats(char *buf, int proto, char *spacer);  // spacer: between attack, defense and moves, or NULL
void says(char *s);                                  // adds s to the shared text
void say_facility(char *buf, int fac, int flag);
void say_loc(char *buf, int x, int y, int near, int coords, int of);
