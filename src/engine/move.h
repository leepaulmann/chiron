// Units on the move: orders to go somewhere, and the AI's courses (move.c).
#pragma once

void set_course(int veh, int icon, int x, int y);
void assemble_passengers(int base, int type, int priority);
void action_go_to(int veh);
void action_road_to(int veh);
int action_home(int veh, int type);
int valid_patrol(int veh, int x, int y);
int contribution(int veh, int terraform);
void action_patrol(int veh, int x, int y);
int terraform_cost(int x, int y, int faction);
int can_terraform(int faction, int x, int y, int keen, int base);
int action_terraform(int veh, int terraform, int toggle);
int action(int veh);
int action_build(int veh, char *name);
void action_staple(int base);
void action_oblit(int veh, int base);
void action_gate(int veh, int base);
void action_destroy(int veh, int item, int x, int y);
void action_arty(int veh, int x, int y);
void action_destruct(int veh);
void action_tectonic(int veh, int x, int y);
void action_fungal(int veh, int x, int y);
// A missile shot down by `other`'s defenses (1) or not (0).
int shoot_it(int faction, int other, int x, int y, int fungal);
// An orbital strike on a faction's satellite of a kind (4: a base's facility).
void action_sat_attack(int faction, int target, int kind, int base);
// A unit, with those it carries, given to another faction.
void action_give(int veh, int faction);
// A unit's air drop at (x, y) (flags: 1 the player's order, 2 do it); 1 if dropped or allowed.
int action_airdrop(int veh, int x, int y, int flags);
// A unit's step in a direction (8 or a negative one: a stay); type 1 the
// player sees it, 2 it happens. 1 if the unit moved or may go on.
int order_veh(int veh, int dir, int type);
// For other modules' sweeps: the step held, and whether action_destroy()
// might start a fight.
void move_hold_steps(int on);
int move_destroy_fights(int veh, int x, int y);
// A supply crawler's menu at a base, for the player; 1 if it was used up
// there (or the call was a question only), 0 if it set off on a convoy or
// nothing was offered.
int supply_options(int veh, int base);
