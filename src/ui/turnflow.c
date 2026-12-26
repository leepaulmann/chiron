// The turn drivers (survey section I): the game's outer loop and the player's turn.
//
// run_game (0x52aa30, Thinker's control_game; WinMain calls it once and it returns when the player quits) starts the
// game's systems, plays the opening movie unless Shift is held or the registry says not to, and then loops: the main
// menu (or the network lobby), the desktop built, the game run round after round (control_turn, or the network's
// net_control_turn at 0x52a2e0), the desktop closed, and again while a game is to be loaded (ControlTurnB, 0x93a948).
//
// control_turn (0x5275b0) runs rounds until the game ends or the player leaves: the world's turn (turn_phase) and then
// each faction's in order, the AI's through enemy_turn and the human's through the Console's human_turn; after the
// round, the Console gets a pass over the player's units (for watching, when the player's own turn did not run). In a
// hotseat or e-mail game, the next human player is handed the screen: the panels are blanked, the password popup asked
// (three wrong tries save and quit), the map centred on the faction's first base, and what the others did told
// (combat, tampering, techs earned, diplomacy, the Council).
//
// The Console's human_turn (0x514050) runs the player's turn: the selected unit, or the next one ready, is given its
// turn (veh_turn); with none left, the end-of-turn notice and the wait (end_of_turn, inlined; the original also has a
// copy at 0x513fc0 that nothing calls) until the player ends the turn. veh_turn (0x513b90) waits on the message pump
// while the unit is the player's to move, and moves units on orders or automated (enemy_veh), giving up on one after 20
// passes (100 for a go-to). turn_hints (0x511800) puts up the tutorial's notes about the turn: the first base on turn
// 1, more colony pods by turn 20, more bases every 24 turns, and a pact's first contact.
//
// wait_loop (0x51f200) and pump (0x51f2c0) are one pass of the message pump for the turn's waits and the modal base
// screen: do_all_tasks outside a network game, the network daemon's pump (and, for wait_loop, the AI's pending talks)
// in one.
//
// All of it is the game's own flow: popups, the message pump, windows and the heap. The functions are hooked as a
// screen is (UI_HOOK, no shadow check: the same code runs in on and shadow mode), and checked by soaks (an AI soak
// runs every round through control_turn and human_turn and every unit of the player's through veh_turn) and scenes.
// Every function the original calls is called at its game address, so Chiron's hooks (and shadow mode's checks and
// quiet hooks) on them stay in front, in the same order.
//
// STATUS. Six hooked (CHIRON_SKIP=turnflow gives them back), each proven by a planted wrong value that a scene
// caught:
// - turn_hints: the turn-1 note's label 0x68a5f8 for 0x68a5e0 (first_turn.scene's note frame). The note's mode and
//   second square (0x100, -1) planted as 0 and 3 changed nothing visible.
// - veh_turn: "waited" answered 0 (console_orders.scene: the turn ends otherwise and the patrol-set snap's units,
//   bases, map and Console words differ). The unit cleared at the end even when the loop ran changed nothing (the
//   next pass makes another unit ready).
// - human_turn: group_count set to 2 at the start (console_orders.scene's con_pick state from the wait snap on); the
//   call of turn_hints left out (first_turn.scene's globals state).
// - control_turn: enemy_turn left out (mapwin_turn.scene's turn-2 units, factions and map); the hand-over's last
//   light frame left out (turnflow_hotseat.scene's switch-2 and switch-1 frames). Skipping enemy_turn for faction 7
//   alone changed nothing in mapwin_turn.
// - run_game: 0x68f21c left at 1 before the desktop (first_turn.scene's note, map and menu frames); the more rules'
//   bit 0x20 set before control_turn (every first_turn snap: the hand-over popup comes up for the player). The
//   Console's ready unit (0x23be0) set to 0 in place of -1 changed nothing.
// - wait_loop (0x51f200, the turn's waits' pump pass): the pump left out outside a network game (first_turn.scene: the game
//   hangs at the first wait and no snap is taken).
// Written but NOT hooked: pump (0x51f2c0, the modal base screen's pump): leaving the pump out changed nothing in
// basewin.scene nor popups_front.scene, and a trace of 18 scenes saw no call. Its one caller is basewin_zoom's modal
// loop, reached when a base is founded (basewin.scene's `b`) or upkeep zooms to a base, but the base screen's show
// makes the window modal and runs the modal loop itself, so by the time zoom gets to its loop the screen has closed.
// Not walked by a scene or a soak: the network game's paths (net_control_turn, the network words in veh_turn, the network
// branches of wait_loop and pump, written from the disassembly), the
// e-mail game, the hand-over's password checks (a scene presses Return with no password), its save and exit, its
// news (battles, tampering, earned techs, diplomacy, the Council), run_game's reload path (a scene's load opens
// the save from the title screen) and the opening movie's registry check.
//
// Things that cannot be seen and differ: control_turn's popup object lives in our frame rather than the original's
// (only the hotseat hand-over uses it, and nothing records its address), and the original's SEH frame that destroys
// it when an exception unwinds is not built (nothing throws through the turn loop).
//
// Quirks kept: turn_hints writes the turn of its last "more bases" note into the faction's last_base_turn (0x14), the
// field the game also sets when a base is founded; in the hotseat hand-over the diplomacy loop leaves the player's own
// entry of DiploStateA (0x93f67c) set; after a restart of the round (ControlTurnMove set by the player's turn) the
// faction loop resumes at faction 1, not 0.
//
// Differences from OpenSMACX/Thinker: OpenSMACX has none of these. Thinker (MIT; Copyright (c) Thinker Mod authors)
// has control_turn, Console_veh_turn and Console_human_turn rewritten with its own changes (mod_enemy_veh, its own
// wait_loop_tutorial, its own victory checks); the order of calls here is the original's.
#include "turnflow.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/game.h"
#include "ui.h"

// ---- Pure parts -------------------------------------------------------------------------------------------------

int turnflow_skip_limit(int order) { return order != 0x18 ? 20 : 100; }

int turnflow_end_choice(int pause, int net, int pbem, int waited, int screen_up) {
    if (!pause && !net && !pbem && waited && !screen_up) return 0;
    if (!pause || net) return 1;
    return 2;
}

void turnflow_inset(int32_t rect[4]) { rect[0] += 3, rect[1] += 3, rect[3] -= 3, rect[2] -= 3; }

uint32_t turnflow_switch_label(int32_t password) { return password ? 0x68ba64 : 0x68ba70; }

// ---- The game's objects and words -------------------------------------------------------------------------------

enum {
    CONSOLE = 0x9156b0, CONSOLE_MENU = 0x22a2c, MAPWIN_PTR = 0x7d3c3c,
    PREFS = 0x9a6490, NET_GAME = 0x93f660, PBEM = 0x93a95c, TURN = 0x9a64d4, MISSION_YEAR = 0x9a64d8,
    GAME_STATE = 0x9a64c0, GAME_RULES = 0x9a649c, MORE_RULES = 0x9a681c, W_VEH_COUNT = 0x9a64c8, W_BASE_COUNT = 0x9a64cc,
    FACTION_STATUS = 0x9a64e8, CURRENT_FACTION = 0x9a6820, PLAYER = 0x939284,
    CONTROL_A = 0x9b2068, CONTROL_B = 0x93a948, CONTROL_MOVE = 0x9b2070, CONTROL_C = 0x93a938,
    WORD_93A940 = 0x93a940, WORD_90D930 = 0x90d930, WORD_68F21C = 0x68f21c,
    NET_WORD = 0x93e8e0, NET_AUTOMATED = 0x93f664, NET_STATE = 0x93cd90,
    TUT_BUSY = 0x8cc210, TUT_TOUR = 0x8cc228, TUT_PENDING = 0x8cc248, TUTWIN = 0x8c6e68,
    INFOWIN = 0x7ad2a0, INFO_SUSPENDED = 0x7ad34c, STATUSWIN = 0x8c5568, WORLDWIN = 0x8e9f60, BASEWIN = 0x6a7628,
    REPORTWIN = 0x876478, BATTLEWIN = 0x6eeed8, MULTIWIN = 0x7fd648, MESSAGEWIN = 0x7f67f8, MESSAGE_LIST = 0x7f685c,
    MAIN_INFC = 0x7ae820, MAIN_CANVAS = 0x7aec64, STRING_BOX = 0x7cd2ec, BUTTON_GROUP = 0x7cd098,
    BUTTON_SELECTED = 0x7cd11c, MAP_BUF_WIN = 0x937118, ALPHAMENU = 0x9380dc, NETMSG = 0x805338, SOUNDS = 0x749cf8,
    WAVE_57 = 0x74b504, MOVIE_SOUND = 0x945ed0, INFC_USED = 0x7d392c, INFC_LIST = 0x7ae778,
    DRAW_STATE = 0x90d91c, COMBAT_WON = 0x93a96c, COMBAT_LOST = 0x93a98c, TAMPER_BY = 0x93a9b8,
    TAMPER_COUNT = 0x93a9d8, DIPLO_A = 0x93f67c, DIPLO_B = 0x93f698, DIPLO_C = 0x7388e0,
    COUNCIL_PENDING = 0x703de8, COUNCIL_VOTE = 0x703e0c, COUNCIL_PROPOSAL = 0x703dec, PROPOSALS = 0x9a6828,
    GOVERNOR = 0x9a6614, SCRIPT_FILE = 0x691b0c, TUTOR_FILE = 0x691b14, POPUP_FILE = 0x9b8aa8,
    PARSE_STR = 0x9bb5e8, SAVE_NAME = 0x9b2078, LOAD_NAME = 0x93aa0c, RULES_DEFAULT = 0x94b470,
    PREFS_DEFAULT = 0x94b464,
    BOX_DARK = 0x78d870, BOX_LIGHT = 0x78d7f8,
};
enum { FACTION_PASSWORD = 0x2088 };
_Static_assert(offsetof(struct faction_data, earned_techs_saved) == 0x3d4, "earned_techs_saved");
_Static_assert(offsetof(struct faction_data, last_base_turn) == 0x14, "last_base_turn");

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }

// The Console's words of the turn flow (0x23bc8 on; console.c has the whole object).
struct console_turn {
    int32_t word_23bc8;
    int32_t screen_w, screen_h;
    int32_t player;        // 0x23bd4 (cOwner, also the game's 0x939284)
    int32_t veh_mode;      // 0x23bd8: a unit is selected for orders (InVehMode, also read at 0x939288)
    int32_t veh;           // 0x23bdc: the selected unit (VehID)
    int32_t ready_veh;     // 0x23be0
    int32_t turn_state;    // 0x23be4: veh_turn or the end-of-turn wait is running
    int32_t turn_active;   // 0x23be8: the player's turn goes on
    int32_t selectable;    // 0x23bec: the selected unit need only be selectable, not ready
    int32_t word_23bf0;    // 0x23bf0: 2 when an order restarted the unit's turn
    int32_t moved;         // 0x23bf4
    int32_t view_a, view_b;  // 0x23bf8
    int32_t survey;        // 0x23c00
    int32_t word_23c04;
    int32_t ring_index, ring_last;  // 0x23c08
    int32_t ring_x[32], ring_y[32];  // 0x23c10
    int32_t cursor_type, cursor_range, word_23d18;  // 0x23d10
    int32_t group_count;   // 0x23d1c
    int32_t word_23d20;
    int32_t net_first;     // 0x23d24: the network's first pass of ready_search
};
_Static_assert(offsetof(struct console_turn, player) == 0x23bd4 - 0x23bc8, "player");
_Static_assert(offsetof(struct console_turn, turn_state) == 0x23be4 - 0x23bc8, "turn_state");
_Static_assert(offsetof(struct console_turn, view_a) == 0x23bf8 - 0x23bc8, "view_a");
_Static_assert(offsetof(struct console_turn, ring_x) == 0x23c10 - 0x23bc8, "ring_x");
_Static_assert(offsetof(struct console_turn, group_count) == 0x23d1c - 0x23bc8, "group_count");
_Static_assert(offsetof(struct console_turn, net_first) == 0x23d24 - 0x23bc8, "net_first");
static struct console_turn *turn_words(void *con) { return (struct console_turn *)((char *)con + 0x23bc8); }

// A window's GraphicWin virtual base: the object plus the displacement its vbtable's second word gives.
static void *vbase(uint32_t obj) { return (char *)game_at(obj) + (*(int32_t **)game_at(obj))[1]; }

// ---- Calls into the game ----------------------------------------------------------------------------------------

typedef int(UI_CDECL *fn_v)(void);
typedef int(UI_CDECL *fn_i)(int);
typedef int(UI_CDECL *fn_ii)(int, int);
typedef int(UI_CDECL *fn_iii)(int, int, int);
typedef int(UI_THIS *meth_v)(void *);
typedef int(UI_THIS *meth_i)(void *, int);
typedef int(UI_THIS *meth_ii)(void *, int, int);
typedef int(UI_THIS *meth_iii)(void *, int, int, int);

static int call(uint32_t a) { return ((fn_v)game_at(a))(); }
static int call1(uint32_t a, int x) { return ((fn_i)game_at(a))(x); }
static int call2(uint32_t a, int x, int y) { return ((fn_ii)game_at(a))(x, y); }
static int call3(uint32_t a, int x, int y, int z) { return ((fn_iii)game_at(a))(x, y, z); }
static int method(uint32_t a, void *obj) { return ((meth_v)game_at(a))(obj); }
static int method1(uint32_t a, void *obj, int x) { return ((meth_i)game_at(a))(obj, x); }
static int method2(uint32_t a, void *obj, int x, int y) { return ((meth_ii)game_at(a))(obj, x, y); }
static int method3(uint32_t a, void *obj, int x, int y, int z) { return ((meth_iii)game_at(a))(obj, x, y, z); }

static void parse_says(int slot, const char *s, int gender, int plural) {
    ((void(UI_CDECL *)(int, const char *, int, int))game_at(0x625ec0))(slot, s, gender, plural);
}
static void parse_num(int slot, int n) { call2(0x625e30, slot, n); }
static void x_pop(uint32_t label) { ((int(UI_CDECL *)(const char *, int))game_at(0x5bf310))(text(label), 0); }
static void popp(uint32_t label, uint32_t picture) {
    ((int(UI_CDECL *)(const char *, const char *, int, const char *, int))game_at(0x48c0a0))(
        *(char **)game_at(SCRIPT_FILE), text(label), 0, text(picture), 0);
}
static int end_of_game(int flag) { return call1(0x524870, flag); }
static int veh_ready(int veh) { return call1(0x5c1b70, veh); }
static int veh_selectable(int veh) { return call1(0x5c1a20, veh); }
static void veh_skip(int veh) { call1(0x5c1d20, veh); }
static void wait_loop(void) { call(0x51f200); }
static void ambience(int id) { call1(0x446b40, id); }
static void draw_cursor(void) { call(0x46ae00); }
static int win_visible(uint32_t win) { return method(0x5f7e90, game_at(win)); }
static void *mapwin(void) { return *(void **)game_at(MAPWIN_PTR); }
static void menu_check(void *con, int veh) { method1(0x460dd0, (char *)con + CONSOLE_MENU, veh); }
static void tut_tour_if_pending(void) {
    if (*word(TUT_PENDING)) {
        *word(TUT_PENDING) = 0;
        method(0x4bc6e0, game_at(TUTWIN));
    }
}
static void net_synch(int veh) {
    call1(0x593220, veh);
    method(0x531480, game_at(NET_STATE));
    method(0x5310f0, game_at(NET_STATE));
}

// A faction's leader title, leader name and noun into slots base, base + 1 and base + 2, each with its grammar.
static void say_faction(int base, int f) {
    struct faction_def *d = &game_faction_defs[f];
    *game_default_gender = d->leader_female, *game_default_plural = 0;
    parse_says(base, d->leader_title, -1, -1);
    *game_default_gender = d->leader_female, *game_default_plural = 0;
    parse_says(base + 1, d->leader_name, -1, -1);
    *game_default_gender = d->noun_gender, *game_default_plural = d->noun_plural;
    parse_says(base + 2, d->noun, -1, -1);
}

static int is_human(int f) { return (*(uint8_t *)game_at(FACTION_STATUS) & (1 << f)) != 0; }

// The Console's view mode (set_view(1), 0x511480, which the turn code inlines): the unit deselected, the cursor
// words set, the survey cleared (the map redrawn), the cursor, the info and status panels, the caption and the menu
// bar brought up to date.
static void view_mode(void *con) {
    struct console_turn *t = turn_words(con);
    ambience(0x1e);
    t->veh_mode = 0;
    t->view_a = 1, t->view_b = 1;
    if (t->survey) {
        t->survey = 0;
        method1(0x46a550, mapwin(), 1);
    }
    draw_cursor();
    method1(0x458900, game_at(INFOWIN), 0);
    method(0x4b9ea0, game_at(STATUSWIN));
    method(0x46fb10, mapwin());
    menu_check(con, t->veh);
}

// ---- turn_hints (0x511800) --------------------------------------------------------------------------------------

// The tutorial's notes about the turn, when its notes are on (preference bit 0x20), outside a network game and with no
// note up: on turn 1 the base under the cursor (its name, and the selected unit's design); from turn 20, with one base
// of two or more citizens and no colony pod built or being built, the note to build one, centred on the base under
// the cursor; else every 24 turns (from the last note) with two to five bases, the note to found more; then the first
// faction with a pact and its first contact (treaty bits 8 and 0x10).
static void UI_THIS turnflow_turn_hints(void *con) {
    struct console_turn *t = turn_words(con);
    if (!(*word(PREFS) & 0x20) || *word(NET_GAME) || *word(TUT_BUSY)) return;
    int f = t->player;
    int x = t->ring_x[t->ring_index], y = t->ring_y[t->ring_index];
    struct faction_data *fd = &game_factions[f];
    int more_bases = 1;
    if (*word(TURN) == 1 && call1(0x4ba5f0, 1)) {
        int b = call3(0x4e3c60, x, y, f);
        if (b >= 0) {
            parse_says(0, game_bases[b].name, -1, -1);
            int veh = t->veh;
            if (veh >= 0) {
                parse_says(1, game_protos[game_vehs[veh].proto].name, -1, -1);
                *word(TUT_TOUR) = 0;
                ((void(UI_THIS *)(void *, const char *, int, int, int, int, int, int, int))game_at(0x4be650))(
                    game_at(TUTWIN), text(0x68a5e0), t->ring_x[t->ring_index], t->ring_y[t->ring_index], -1, 0,
                    0x100, -1, -1);
            }
        }
    }
    if (*word(TURN) >= 20 && fd->base_count == 1 && fd->pop_total >= 2 && !fd->units_active[0] &&
        !fd->units_queue[0]) {
        if (call1(0x4ba5f0, 0x100000)) {
            more_bases = 0;
            x = t->ring_x[t->ring_index], y = t->ring_y[t->ring_index];
            int b = call3(0x4e3c60, x, y, f);
            if (b >= 0) {
                struct base *base = &game_bases[b];
                method3(0x5108a0, con, base->x, base->y, f);
                parse_says(0, base->name, -1, -1);
                ((void(UI_THIS *)(void *, const char *, int, int, int, int, int, int, int))game_at(0x4be650))(
                    game_at(TUTWIN), text(0x68a5ec), base->x, base->y, -2 - b, 0, 0, -1, -1);
                fd->last_base_turn = *word(TURN);
            }
        }
    }
    if (more_bases && *word(TURN) - fd->last_base_turn >= 24 && !fd->units_active[0] && fd->base_count <= 5 &&
        fd->base_count > 1) {
        x = t->ring_x[t->ring_index], y = t->ring_y[t->ring_index];
        int b = call3(0x4e3c60, x, y, f);
        if (b >= 0) {
            struct base *base = &game_bases[b];
            ((void(UI_THIS *)(void *, const char *, int, int, int, int, int, int, int))game_at(0x4be650))(
                game_at(TUTWIN), text(0x68a5f8), base->x, base->y, -2 - b, 0, 0, -1, -1);
            fd->last_base_turn = *word(TURN);
        }
    }
    for (int i = 1; i < 8; i++) {
        if (i == f) continue;
        uint32_t st = game_factions[f].diplo_status[i];
        if (!(st & 8) || !(st & 0x10)) continue;
        if (call1(0x4ba5f0, 0x80)) {
            say_faction(0, i);
            ((int(UI_CDECL *)(const char *, const char *, int))game_at(0x5bf330))(*(char **)game_at(TUTOR_FILE),
                                                                                 text(0x68a604), 0);
        }
        return;
    }
}

// ---- veh_turn (0x513b90) and the end-of-turn wait (0x513fc0) ----------------------------------------------------

// The selected unit's turn. The tutorial's notes first (for a unit without orders); then, while the unit stays as it
// was (still selectable and as ready as at the start, and without orders if it was not ready; or no unit mode at all),
// the turn goes on and the game is not over: in a network game waiting for the others, view mode or the pump; else the
// unit's orders carried out (an automated or exploring one by enemy_veh, given up after 20 passes; one on orders by
// the network daemon's action, given up after the skip limit, a go-to by clearing its order) or the pump waited on
// for the player. Answers whether it waited for the player.
static int UI_THIS turnflow_veh_turn(void *con) {
    struct console_turn *t = turn_words(con);
    int waited = 0, entered = 0, skips = 0;
    t->turn_state = 1;
    if ((*word(PREFS) & 0x20) && !game_vehs[t->veh].order) method(0x511bb0, con);
    int was_ready = veh_ready(t->veh);
    for (;;) {
        int same = veh_selectable(t->veh) && veh_ready(t->veh) == was_ready &&
                   (was_ready || !game_vehs[t->veh].order);
        if (!same && t->veh_mode) break;
        if (!t->turn_state && t->word_23bf0 != 2) break;
        if (!t->turn_active || *word(CONTROL_A) || end_of_game(0)) break;
        if (*word(NET_GAME) && (*word(GAME_STATE) & 0x800)) break;
        entered = 1;
        if (t->word_23bf0 == 2) {
            t->word_23bf0 = 0;
            t->turn_state = game_vehs[t->veh].order == 0x18;
        }
        if (*word(NET_WORD)) {
            if (t->veh_mode) {
                view_mode(con);
            } else {
                waited = 1;
                wait_loop();
            }
            continue;
        }
        if (t->net_first) {
            uint32_t st = game_vehs[t->veh].state;
            if (!(st & 0x200) && (st & 0x1000200) != 0x1000200 && !(st & 0x4000) && !game_vehs[t->veh].order) {
                t->net_first = 0;
                t->veh = -1;
                break;
            }
        }
        int wait = 0;
        if (!t->veh_mode) {
            wait = 1;
        } else if (!veh_ready(t->veh)) {
            if (game_vehs[t->veh].order || (game_vehs[t->veh].state & 0x4200)) {
                t->veh = -1;
                break;
            }
            wait = 1;
        } else if (win_visible(BASEWIN) || win_visible(REPORTWIN)) {
            wait = 1;
        } else if (game_vehs[t->veh].state & 0x4200) {
            if (method2(0x531150, game_at(NET_STATE), (int)(intptr_t)&t->veh, 4)) break;
            ++*word(NET_AUTOMATED);
            if (++skips > 20) {
                veh_skip(t->veh);
                if (*word(NET_GAME)) net_synch(t->veh);
                --*word(NET_AUTOMATED);
                continue;
            }
            if (call1(0x579240, t->veh)) {
                if (*word(NET_GAME)) {
                    method(0x5310f0, game_at(NET_STATE));
                    t->veh = -1;
                }
                --*word(NET_AUTOMATED);
                break;
            }
            --*word(NET_AUTOMATED);
            continue;
        } else {
            int veh = t->veh, order = game_vehs[veh].order;
            if (!order) {
                skips = 0;
            } else if (++skips > turnflow_skip_limit(order)) {
                if (order == 0x18) game_vehs[veh].order = 0;
                else veh_skip(veh);
                if (*word(NET_GAME)) net_synch(t->veh);
                continue;
            }
            if (method2(0x532570, game_at(NET_STATE), veh, 0)) continue;
            game_vehs[t->veh].state |= 0x4000000;
            wait = 1;
        }
        if (wait) {
            waited = 1;
            wait_loop();
            tut_tour_if_pending();
        }
    }
    t->turn_state = 0;
    if (!entered) t->veh = -1;
    return waited;
}

// The wait at the end of the turn, with no unit left to move (0x513fc0, inlined in human_turn): the pump waited on
// while no unit is selected, the turn goes on, the game is not over and no unit was made or lost.
static void UI_THIS turnflow_end_of_turn(void *con) {
    struct console_turn *t = turn_words(con);
    t->turn_state = 1;
    int count = *word(W_VEH_COUNT);
    while (!t->veh_mode && t->turn_state && t->turn_active && !*word(CONTROL_A) && !end_of_game(0) &&
           count == *word(W_VEH_COUNT) && (!*word(NET_GAME) || !(*word(GAME_STATE) & 0x800))) {
        wait_loop();
        tut_tour_if_pending();
    }
    t->turn_state = 0;
}

// ---- human_turn (0x514050) --------------------------------------------------------------------------------------

// The planet conquered (state bit 0x2000 and the conquest victory on, not told yet): the player told, once.
static void conquest_notice(void) {
    if (!(*word(GAME_STATE) & 0x2000) || (*word(GAME_STATE) & 1) || !(*word(GAME_RULES) & 2)) return;
    say_faction(0, *word(PLAYER));
    x_pop(0x68a7ac);
    *word(GAME_STATE) |= 1;
}

// The unit for the next pass: the selected one if it is still valid (selectable or ready, as 0x23bec says, and no unit
// made or lost since the last pass); in unit mode the cursor brought to it and the panels to it unless the unit had
// just moved (or an order restarted a go-to). Else the next unit made ready.
static void next_unit(void *con, int last_count) {
    struct console_turn *t = turn_words(con);
    int veh = t->veh;
    int valid = 0;
    if (veh >= 0 && *word(W_VEH_COUNT) == last_count)
        valid = (t->selectable ? veh_selectable(veh) : veh_ready(veh)) != 0;
    if (!valid) {
        method(0x510f50, con);
        return;
    }
    if (!t->veh_mode || t->moved) return;
    int x = game_vehs[t->veh].x, y = game_vehs[t->veh].y;
    t->view_a = 0;
    if (t->survey) {
        t->survey = 0;
        method1(0x46a550, mapwin(), 1);
    }
    method(0x46ad60, mapwin());
    method2(0x5109b0, con, x, y);
    if (t->word_23bf0 && game_vehs[t->veh].order == 0x18) return;
    struct veh *v = &game_vehs[t->veh];
    method3(0x5108a0, con, v->x, v->y, v->faction);
    method1(0x458900, game_at(INFOWIN), 0);
    method(0x4b9ea0, game_at(STATUSWIN));
    method(0x46fb10, mapwin());
    menu_check(con, t->veh);
}

// The sound of the end of the turn (effect 57 started unless it plays) and the turn's end ambience.
static void end_turn_sound(void) {
    void *wave = game_at(WAVE_57);
    void **vt = *(void ***)wave;
    if (!((meth_v)vt[0x5c / 4])(wave)) {
        vt = *(void ***)wave;
        ((meth_v)vt[0x8c / 4])(wave);
        vt = *(void ***)wave;
        ((meth_i)vt[0xe0 / 4])(wave, 0);
        vt = *(void ***)wave;
        ((meth_v)vt[0x1c / 4])(wave);
    }
    ambience(0xcb);
}

// The player's turn: the world map shown, the units' "seen this turn" bit (0x8000000) cleared, unit or view mode as
// the restart of the round says, the panels reset; then pass after pass, a unit's turn or the end-of-turn wait, until
// the turn ends, the player leaves or the game is over.
static void UI_THIS turnflow_human_turn(void *con) {
    struct console_turn *t = turn_words(con);
    int waited = 0, last_count = -1;
    *word(WORD_90D930) = 0;
    method(0x4c3990, game_at(WORLDWIN));
    *word(WORD_93A940) = 1;
    *word(GAME_STATE) &= ~0x400;
    t->group_count = 0;
    for (int i = 0, n = *word(W_VEH_COUNT); i < n; i++) game_vehs[i].state &= ~0x8000000u;
    if (!*word(CONTROL_MOVE)) {
        t->veh = -1;
        method1(0x511520, con, 0);
    } else if (t->veh_mode) {
        method1(0x511520, con, 1);
    } else {
        view_mode(con);
    }
    menu_check(con, t->veh);
    method(0x4b8970, game_at(STATUSWIN));
    method(0x459280, game_at(INFOWIN));
    t->turn_active = 1;
    t->net_first = 0;
    if (*word(CONTROL_MOVE)) {
        int keep = t->veh >= 0 && veh_ready(t->veh) && !(game_vehs[t->veh].state & 0x4200) &&
                   !game_vehs[t->veh].order;
        if (!keep && t->veh_mode) view_mode(con);
    }
    if (*word(NET_GAME)) method1(0x446a00, game_at(SOUNDS), 0x21);
    *word(CONTROL_MOVE) = 0;
    do {
        conquest_notice();
        next_unit(con, last_count);
        last_count = *word(W_VEH_COUNT);
        t->moved = 0, t->word_23bf0 = 0, t->selectable = 0;
        if (t->veh < 0) {
            *word(GAME_STATE) |= 2;
            if (win_visible(BASEWIN) || win_visible(REPORTWIN)) *word(GAME_STATE) |= 4;
            t->turn_active = 1;
            if (!method(0x4e1f40, con)) {
                int choice = turnflow_end_choice(*word(PREFS) & 1, *word(NET_GAME), *word(PBEM), waited,
                                                 (*word(GAME_STATE) & 4) != 0);
                if (choice == 0) {
                    t->turn_active = 0;
                } else if (choice == 1) {
                    parse_num(0, call1(0x5c89a0, *word(TURN)));
                    ((int(UI_THIS *)(void *, const char *, int, int, int))game_at(0x47a890))(
                        game_at(NETMSG), text(waited ? 0x68a7c8 : 0x68a7bc), 5000, 0, 0);
                }
            }
            if (!t->turn_active) break;
            view_mode(con);
            method3(0x5108a0, con, t->ring_x[t->ring_index], t->ring_y[t->ring_index], t->player);
        }
        method(0x511800, con);
        *word(GAME_STATE) &= ~4;
        if (t->veh >= 0) {
            *word(GAME_STATE) &= ~2;
            waited |= method(0x513b90, con);
        } else {
            end_turn_sound();
            turnflow_end_of_turn(con);
        }
        if (*word(CONTROL_A)) return;
        if (*word(GAME_STATE) & 4) waited = 0;
        if (t->view_a) draw_cursor();
    } while (t->turn_active && !*word(CONTROL_A) && (!*word(NET_GAME) || !(*word(GAME_STATE) & 0x800)) &&
             !end_of_game(0));
    ambience(0x1e);
    call(0x5fd120);
    t->turn_active = 0;
    call(0x50ef50);
}

// ---- control_turn (0x5275b0) ------------------------------------------------------------------------------------

// The panels framed for the hand-over: a dark frame and a light one inside it, or the light one alone.
static void frame_panel(uint32_t rect_addr, int both) {
    int32_t r[4];
    memcpy(r, game_at(rect_addr), sizeof r);
    typedef void(UI_THIS * box_fn)(void *, int32_t *, void *);
    box_fn box = (box_fn)game_at(0x5e2dd3);
    if (both) {
        box(game_at(MAIN_CANVAS), r, game_at(BOX_DARK));
        turnflow_inset(r);
    }
    box(game_at(MAIN_CANVAS), r, game_at(BOX_LIGHT));
}

// What happened to the player since their last turn, told when the screen is handed over: the battles won and lost, a
// faction's tampering, the techs earned meanwhile, the diplomacy waiting (human factions' calls and completed talks,
// the AI's by communicate) and the Council's session or result.
static void hotseat_news(void) {
    int p = *word(PLAYER);
    if (word(COMBAT_WON)[p] || word(COMBAT_LOST)[p]) {
        parse_num(0, word(COMBAT_WON)[p]);
        parse_num(1, word(COMBAT_LOST)[p]);
        popp(0x68ba98, 0x68ba8c);
        p = *word(PLAYER);
    }
    if (call1(0x51e530, p)) method2(0x62b870, game_at(BUTTON_GROUP), 1000, 1);
    if (*word(BUTTON_SELECTED) == 1000) method1(0x5ed9d0, vbase(MESSAGE_LIST), 0);
    method1(0x514880, game_at(CONSOLE), 0);
    call(0x50f3d0);
    call(0x5fcbb0);
    p = *word(PLAYER);
    int other = word(TAMPER_BY)[p];
    if (other) {
        say_faction(0, other);
        parse_num(0, word(TAMPER_COUNT)[*word(PLAYER)]);
        x_pop(0x68baa0);
        p = *word(PLAYER);
        word(TAMPER_BY)[p] = 0;
        word(TAMPER_COUNT)[p] = 0;
    }
    while (game_factions[p].earned_techs_saved > 0) {
        game_factions[p].earned_techs_saved--;
        call1(0x5be530, p);
        p = *word(PLAYER);
    }
    for (int i = 1; i < 8; i++) {
        int32_t *a = &word(DIPLO_A)[i];
        *a = word(DIPLO_B)[i + p * 8];
        word(DIPLO_B)[i + p * 8] = 0;
        if (i == p) continue;
        if (is_human(i)) {
            if (*a) {
                int32_t *c = (int32_t *)game_at(DIPLO_C + (uint32_t)(i + p * 8) * 0x90);
                if (*c == 3) {
                    *c = 0;
                    say_faction(0, i);
                    x_pop(0x68baac);
                } else {
                    call2(0x444d90, p, i);
                }
                p = *word(PLAYER);
            }
        } else if (*a) {
            call3(0x54ffd0, p, i, 0);
            p = *word(PLAYER);
        }
        *a = 0;
    }
    if (*word(COUNCIL_PENDING)) {
        call3(0x428350, p, 0, 0);
        return;
    }
    if (!word(COUNCIL_VOTE)[p]) return;
    int proposal = word(COUNCIL_PROPOSAL)[p];
    ((void(UI_CDECL *)(int, int, int, int))game_at(0x625e50))(0, *(int32_t *)game_at(PROPOSALS + proposal * 12), -1,
                                                             -1);
    p = *word(PLAYER);
    if (word(COUNCIL_PROPOSAL)[p]) {
        int vote = word(COUNCIL_VOTE)[p];
        if (vote == 1) popp(0x68bacc, 0x68babc);
        else if (vote == -2) popp(0x68baec, 0x68badc);
        else popp(0x68bb0c, 0x68bafc);
    } else {
        int gov = *word(GOVERNOR);
        if (gov > 0) {
            say_faction(1, gov);
            gov = *word(GOVERNOR);
            p = *word(PLAYER);
        }
        if (word(COUNCIL_VOTE)[p] == 1) popp(0x68bb2c, 0x68bb1c);
        else if (gov > 0) popp(0x68bb50, 0x68bb40);
        else popp(0x68bb74, 0x68bb64);
    }
    call1(0x4243d0, *word(PLAYER));
}

// The save and quit of the hand-over (the save called off, or three wrong passwords): the map window hidden and the
// game left.
static void hotseat_leave(void) {
    *word(CONTROL_A) = 1;
    *word(CONTROL_B) = 0;
}

// The screen handed to human faction f in a hotseat or e-mail game (or the player's own turn with "always ask",
// more rules bit 0x20). Answers 0 when the player leaves (control_turn returns).
static int hotseat_handover(uint8_t *pop, int f, int *tries) {
    parse_says(0, text(0x93aa04), -1, -1);
    say_faction(1, f);
    parse_num(0, *word(MISSION_YEAR));
    *word(PLAYER) = f;
    if (word(INFC_LIST)[*word(INFC_USED)] == 10) {
        method(0x421b40, game_at(BATTLEWIN));
        method(0x45d380, game_at(BATTLEWIN));
    }
    call(0x50f440);
    method(0x41a4c0, game_at(BASEWIN));
    method(0x403830, game_at(ALPHAMENU));
    method(0x479c00, game_at(MULTIWIN));
    method(0x5edcd0, vbase(MESSAGE_LIST));
    method(0x5edcd0, game_at(STRING_BOX));
    method(0x4c3a40, game_at(WORLDWIN));
    frame_panel(0x7af4fc, 1);
    frame_panel(0x7af4ec, 1);
    frame_panel(0x7af50c, 1);
    frame_panel(0x7af51c, 1);
    frame_panel(0x7af53c, 1);
    frame_panel(0x7af52c, 0);
    method1(0x5d56b0, game_at(MAIN_INFC), 0);
    *word(INFO_SUSPENDED) = 1;
    method1(0x5d5250, game_at(MAP_BUF_WIN), 0);
    method1(0x5ed9d0, game_at(MAP_BUF_WIN), 0);
    call(0x5fcbb0);
    method(0x629780, game_at(STRING_BOX));
    int32_t *password = (int32_t *)((char *)&game_factions[f] + FACTION_PASSWORD);
    typedef int(UI_THIS * start_fn)(void *, const char *, const char *, int, int, int, int);
    for (;;) {
        ((start_fn)game_at(0x406380))(pop, text(POPUP_FILE), text(turnflow_switch_label(*password)), -1, 0, 0x800004,
                                      0);
        if (method2(0x602600, pop, 0, 0) >= 0) {
            if (*(int32_t *)(pop + 0x3100)) {
                *word(MORE_RULES) |= 0x40;
                if (!call1(0x5a9eb0, 0)) {
                    hotseat_leave();
                    method(0x5edcd0, vbase(CONSOLE));
                    return 0;
                }
                *word(MORE_RULES) &= ~0x40;
                if (*word(CONTROL_A)) return 0;
                continue;
            }
            int chk = call1(0x5390c0, (int)game_va(PARSE_STR));
            if (chk == *password) break;
            if (!*password) {
                typedef int(UI_CDECL * ask_fn)(const char *, int, char *, int, int);
                if (!((ask_fn)game_at(0x5bfab0))(text(0x68ba7c), 0x50, text(0x93aa08), 0, 0x800000) &&
                    call1(0x5390c0, (int)game_va(PARSE_STR)) == chk) {
                    *password = chk;
                    break;
                }
            } else if (++*tries >= 3) {
                *word(MORE_RULES) |= 0x40;
                call1(0x5a9eb0, 0);
                method(0x5edcd0, vbase(CONSOLE));
                hotseat_leave();
                return 0;
            }
        }
        if (*word(CONTROL_A)) return 0;
    }
    if (*word(CONTROL_A)) return 0;
    int b = 0;
    for (; b < *word(W_BASE_COUNT); b++) {
        if (game_bases[b].faction != *word(PLAYER)) continue;
        struct base *base = &game_bases[b];
        method3(0x46b1f0, game_at(CONSOLE), base->x, base->y, 1);
        method2(0x5147e0, game_at(CONSOLE), base->x, base->y);
        break;
    }
    if (b >= *word(W_BASE_COUNT)) {
        for (int v = 0; v < *word(W_VEH_COUNT); v++) {
            if (game_vehs[v].faction != *word(PLAYER)) continue;
            method3(0x46b1f0, game_at(CONSOLE), game_vehs[v].x, game_vehs[v].y, 1);
            method2(0x5147e0, game_at(CONSOLE), game_vehs[v].x, game_vehs[v].y);
            break;
        }
    }
    *word(INFO_SUSPENDED) = 0;
    method(0x5edcd0, game_at(MAP_BUF_WIN));
    method(0x4b8890, game_at(STATUSWIN));
    *word(DRAW_STATE) |= 4;
    method(0x4c39d0, game_at(WORLDWIN));
    method(0x5d5a70, game_at(WORLDWIN));
    method1(0x5ed9d0, game_at(STRING_BOX), 0);
    method(0x4717a0, game_at(MESSAGEWIN));
    hotseat_news();
    return 1;
}

// The world's turn at the start of a round: the message list cleared, then turn_phase (or, after a restart of the
// round, the rankings only). Answers 0 when the game is over.
static int round_start(void) {
    if (!*word(PBEM)) method(0x4717a0, game_at(MESSAGEWIN));
    if (*word(CONTROL_MOVE)) {
        call1(0x5ac690, 1);
        return 1;
    }
    *word(CONTROL_C) = 1;
    call(0x5258c0);
    return !end_of_game(1);
}

// One faction's turn in the round. Answers -1 to leave control_turn, 1 to restart the round's faction loop (the
// player's turn set ControlTurnMove), else 0.
static int faction_turn(uint8_t *pop, int f, int *skip_human, int *tries) {
    int bit = 1 << f;
    *word(CURRENT_FACTION) = f;
    if ((*(uint8_t *)game_at(FACTION_STATUS) & bit) &&
        (f != *word(PLAYER) || (*word(MORE_RULES) & 0x20) || *word(PBEM))) {
        if (!hotseat_handover(pop, f, tries)) return -1;
    }
    if (*word(CONTROL_A)) return -1;
    if (!*word(CONTROL_MOVE) || (*word(PBEM) && (*word(MORE_RULES) & 0x40))) {
        *word(CONTROL_C) = 1;
        call1(0x527290, f);
        if (end_of_game(0)) return -1;
    }
    *word(CONTROL_C) = 0;
    *word(MORE_RULES) &= ~0x40;
    int humans = *(uint8_t *)game_at(FACTION_STATUS);
    if (humans & bit) {
        if (f == *word(PLAYER) || call1(0x50ba30, humans) > 1) {
            method(0x514050, game_at(CONSOLE));
            if (*word(CONTROL_MOVE)) return 1;
            *skip_human = 1;
        }
    } else {
        call1(0x579510, f);
    }
    *word(CONTROL_MOVE) = 0;
    if (*word(CONTROL_A) || end_of_game(0)) return -1;
    return 0;
}

static void control_turn_rounds(uint8_t *pop) {
    int tries = 0;
    if (!*word(TURN) && !*word(CONTROL_MOVE) && is_human(*word(PLAYER)) && !*word(PBEM)) call1(0x5ae120, *word(PLAYER));
    if (!*word(PBEM)) call1(0x46b190, 1);
    *word(WORD_93A940) = 1;
    if (*word(CONTROL_MOVE) && !is_human(*word(PLAYER))) method(0x514050, game_at(CONSOLE));
    for (;;) {
        if (!round_start()) return;
        int skip_human = 0;
        for (int f = 0; f < 8; f++) {
            uint32_t status = *(uint32_t *)game_at(FACTION_STATUS);
            if (!(status >> 8 & 1u << f) || f < *word(CONTROL_MOVE)) continue;
            int r = faction_turn(pop, f, &skip_human, &tries);
            if (r < 0) return;
            if (r > 0) f = 0;
        }
        if (!skip_human) method(0x514050, game_at(CONSOLE));
        if (*word(CONTROL_A)) return;
    }
}

// The game's rounds until it ends or the player leaves. The popup the hotseat hand-over asks with is built first and
// destroyed on the way out, as the original's frame holds one.
static void UI_CDECL turnflow_control_turn(void) {
    enum { POPUP_SIZE = 0x5400 };
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    ((void(UI_THIS *)(void *))game_at(0x4048a0))(pop);
    control_turn_rounds(pop);
    ((void(UI_THIS *)(void *))game_at(0x406c00))(pop);
}

// ---- run_game (0x52aa30) ----------------------------------------------------------------------------------------

// Whether the opening movie is skipped: Shift held, or the registry's value (0x68bedc under 0x68be94, HKLM) equal to
// 0x68bee8, case aside.
static int skip_opening(void) {
    typedef short(__attribute__((stdcall)) * key_fn)(int);
    if (((key_fn)(*(void **)game_at(0x669330)))(0x10) & 0xff00) return 1;
    typedef long(__attribute__((stdcall)) * open_fn)(uint32_t, const char *, uint32_t, uint32_t, void **);
    typedef long(__attribute__((stdcall)) * query_fn)(void *, const char *, uint32_t *, uint32_t *, char *, uint32_t *);
    typedef long(__attribute__((stdcall)) * close_fn)(void *);
    void *key;
    if (((open_fn)(*(void **)game_at(0x66900c)))(0x80000002u, text(0x68be94), 0, 0, &key)) return 0;
    char buf[12];
    uint32_t type, size = 10;
    int skip = 0;
    if (!((query_fn)(*(void **)game_at(0x669000)))(key, text(0x68bedc), NULL, &type, buf, &size) &&
        !call2(0x64fd20, (int)(intptr_t)buf, (int)game_va(0x68bee8)))
        skip = 1;
    ((close_fn)(*(void **)game_at(0x669010)))(key);
    return skip;
}

static void game_words_reset(void) {
    *word(CONTROL_B) = 0;
    *word(WORD_68F21C) = 1;
    *word(CONTROL_A) = 0;
    *word(NET_GAME) = 0;
}

// A game to be loaded (ControlTurnB set by the load): the music faded, the main window hidden, the save's name made
// the alternate search path, the interface rebuilt and the game set up. Answers 0 when the rebuild fails.
static int reload_game(void) {
    if (method(0x4c6b10, game_at(MOVIE_SOUND))) method1(0x4c6600, game_at(MOVIE_SOUND), 2000);
    method(0x5edcd0, vbase(CONSOLE));
    call(0x5fcbb0);
    call2(0x645460, (int)game_va(SAVE_NAME), (int)game_va(LOAD_NAME));
    call1(0x6003b0, (int)game_va(SAVE_NAME));
    if (call2(0x58f450, 0, 1)) return 0;
    *word(W_VEH_COUNT) = 0;
    call1(0x5b3920, 1);
    *word(GAME_RULES) = *word(RULES_DEFAULT);
    *word(MORE_RULES) = 0;
    return 1;
}

static void UI_CDECL turnflow_run_game(void) {
    if (call(0x58f040)) return;
    if (call2(0x58f2f0, 0, 1)) return;
    game_words_reset();
    typedef int(UI_THIS * lobby_fn)(void *, const char *, const char *, int, int);
    int lobby = ((lobby_fn)game_at(0x62d9e0))(game_at(NET_STATE), text(0x7d3970), text(0x689218), 3, 9);
    typedef short(__attribute__((stdcall)) * key_fn)(int);
    if (!lobby) {
        call2(0x600400, (int)game_va(0x68beec), skip_opening());
        call1(0x59dcf0, 0);
        *word(PREFS) = *word(PREFS_DEFAULT);
        int seen = call3(0x59db40, (int)game_va(0x68bf04), 0, 0);
        call3(0x59e530, (int)game_va(0x68bf18), seen, 0);
        if (!seen && (*word(PREFS) & 0x10000000)) call1(0x403be0, (int)game_va(0x68bf2c));
    }
    if (!(((key_fn)(*(void **)game_at(0x669330)))(0x10) & 0x8000)) method(0x445cd0, game_at(SOUNDS));
    for (;;) {
        if (*word(CONTROL_B) && !reload_game()) break;
        game_words_reset();
        call(0x5fd120);
        if (!lobby) {
            if (call1(0x58e360, 0)) goto opening;
        } else {
            call1(0x59dcf0, 0);
            call(0x59e950);
            if (call1(0x58db30, 1)) goto opening;
        }
        lobby = 0;
        if (*word(PBEM)) {
            method1(0x5d5250, game_at(MAP_BUF_WIN), 0);
            method1(0x5ed9d0, game_at(MAP_BUF_WIN), 0);
        } else {
            method1(0x5d5250, game_at(MAP_BUF_WIN), 9);
            method(0x5edcd0, game_at(MAP_BUF_WIN));
        }
        if (call1(0x58ee60, *word(CONTROL_MOVE) == 0)) goto opening;
        *word(WORD_68F21C) = 0;
        *(uint32_t *)((char *)mapwin() + 0x1dd70) |= 0x8c0;
        turn_words(game_at(CONSOLE))->ready_veh = -1;
        if (*word(NET_GAME)) call(0x52a2e0);
        else call(0x5275b0);
        call(0x58eff0);
        if (!*word(CONTROL_B)) break;
    }
    goto close;
opening:
    call(0x589b20);
close:
    call1(0x58f430, 0);
    call(0x58f250);
}

// ---- The waits ---------------------------------------------------------------------------------------------------

enum { QUITTING = 0x93a934, TURN_DONE = 0x93e8ec, T_DIPLO_PENDING = 0x68b064 };

// wait_loop (0x51f200): one pass of the message pump, which every modal wait of the turn makes. Outside a network
// game it is the pump's do_all_tasks (0x5fc700). In one, the daemon's pump (0x530360); then, unless the game is
// quitting (0x93a934, 0x93a938) or the player's turn is marked done (0x93e8ec), each other faction that is not human
// and has a request waiting (0x93f67c, a word for factions 1 to 7) is logged and talked to (the daemon's 0x5304a0),
// and if that fails 0x54ffd0 is told. Written from the disassembly; no scene walks the network path.
static void UI_CDECL turnflow_wait_loop(void) {
    if (!*word(NET_GAME)) {
        call(0x5fc700);
        return;
    }
    method(0x530360, game_at(NET_STATE));
    if (*word(QUITTING) || *word(CONTROL_C)) return;
    if (*word(TURN_DONE) & (1 << *word(PLAYER))) return;
    for (int f = 1; f < 8; f++) {
        int player = *word(PLAYER);
        if (f == player || (*(uint8_t *)game_at(FACTION_STATUS) & (uint8_t)(1 << f)) || !word(DIPLO_A)[f - 1]) continue;
        ((void(UI_CDECL *)(const char *, int, int, int))game_at(0x6262f0))(text(T_DIPLO_PENDING), player, f, 0);
        int done = method2(0x5304a0, game_at(NET_STATE), *word(PLAYER), f);
        if (!done) call3(0x54ffd0, *word(PLAYER), f, 0);
    }
}

// pump (0x51f2c0): the daemon's pump in a network game, else do_all_tasks.
static void UI_CDECL __attribute__((unused)) turnflow_pump(void) {
    if (*word(NET_GAME)) method(0x530360, game_at(NET_STATE));
    else call(0x5fc700);
}

// ---- Hooks ------------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec

static const struct hook turnflow_hooks[] = {
    UI_HOOK(0x511800, turnflow_turn_hints, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x513b90, turnflow_veh_turn, PROLOGUE, 0x83, 0xec, 0x14),
    // Not hooked: nothing calls it (human_turn has its own copy inlined, which turnflow_human_turn calls as this).
    // UI_HOOK(0x513fc0, turnflow_end_of_turn, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK(0x514050, turnflow_human_turn, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x5275b0, turnflow_control_turn, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x52aa30, turnflow_run_game, PROLOGUE, 0x83, 0xec, 0x1c),
    UI_HOOK(0x51f200, turnflow_wait_loop, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // mov eax, [net_game]
    // Not hooked: no plant showed (the pump left out changed nothing in basewin.scene nor popups_front.scene, whose base
    // screens never wait in the modal loop that calls it).
    // UI_HOOK(0x51f2c0, turnflow_pump, 0xa1, 0x60, 0xf6, 0x93, 0x00),
};

struct hook_module turnflow_module = {"turnflow", turnflow_hooks, UI_HOOK_COUNT(turnflow_hooks), NULL, NULL, -1};
