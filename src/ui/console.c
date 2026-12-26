// The main screen's Console, the game's map window of the main screen with the turn flow, the cursor, the unit orders and the
// menu bar (Thinker calls the class Console; the object is game_map_wins[0]). It is one global object (0x9156b0, 0x247a8 bytes)
// built by a static initializer: a MapWin (mapwin.c) with a GraphicWin, a Buffer, a Time, the main menu (an AlphaMenu: a Menu, a
// Buffer and four Sprites) and the fields of the turn flow added after it, and its own GraphicWin as a virtual base at 0x23d94. The
// functions the game calls by name get the object as `this`; the class's own virtual overrides get the GraphicWin base.
//
// The rest of the game reads the Console's fields all over (the player's faction at 0x23bd4 is read in more than a hundred
// functions; the selected unit, the selection mode, the cursor ring and the network words by many), and load_daemon saves the cursor
// ring: every word of state lives in the object, none in C statics.
//
// Rebuilt from the original as one class in phases (see "Rebuilding a screen" in CLAUDE.md and the survey's phase table):
// CHIRON_SKIP=console gives every function here back. The game functions it calls that Chiron has not rebuilt are called at
// their game addresses (the `call_*` wrappers below), which also keeps quiet.c's shadow-only hooks on them in front.
//
// STATUS. Hooked, each proven by a planted wrong value that changed a scene's snaps or state:
// - the constructor (0x50f460; the virtual base's displacement word off by 8: console_cursor.scene's state con_vb),
// - init (0x51d890; the main window's second height word one more: state desk),
// - close (0x51d7d0, reached first thing from init; 0x23bc8 set to -2: state con_word),
// - menu_daemon (0x51d720; the fourth pick dropped: console_cursor.scene's "zoom" snap, the map not zoomed),
// - pfncProcZoomKey (0x5150d0; zoom in by 4: console_map_menu.scene's zoom_in snap and the main map's state).
// Proven by console_orders.scene (unit mode: the scout clicked in the unit bar, letter orders as a key and its character; each
// plant, given with each, changed that scene's state or frames):
// - cursor_next (0x5109b0; the ring's y two more: the cursor snap), focus (0x5108a0; group_count 4: every snap from scout on),
//   update_data (0x514880; group_count 5), set_move (0x511520; the unit's state bit 0x10: the scout's state from the scout snap),
//   ready (0x510f50; group_count 3: the wait snap, the next unit made ready), ready_search (0x510ce0; 0x23d24 set to 3: no unit
//   is made ready, the turn's first unit is not shown and the scene goes no further), wait (0x4d04a0; state bit 4 as well as 2),
//   hold (0x4d24c0; three more turns: the hold snap's order_turns), sentry (0x4d2220; order_turns 5), go_home (0x4d7de0; the
//   next base as home), road_to (0x4d7be0; the message for land units at sea in place of the formers' one: the road snap's
//   frame), set_patrol (0x4d7ee0; two waypoints), cursor_on_2 (0x510490; the pick's range 7), selecting (0x5105c0; the cursor of
//   kind 1 in place of the patrol's 8: patrol-pick's map_cursor), selected (0x5107e0; the pick's kind left at 9: patrol-set).
// Proven by console_orders3.scene (the big unit orders; units made by the scene's host steps):
// - new_base (0x4cf7c0, b; a pod joining the base adds 2 to its size: the bases state from the join snap on),
// - destroy (0x4d52a0, d; the popup's title by triad swapped, air for land: the destroy-pop frame only),
// - use_ability (0x4d7f60, i; the drop range one more: the drop snap's pick state),
// - terraform (0x4d3470, r; the former's order one past the road's: the units state from the road snap on).
// Proven by console_orders4.scene (go_to and upgrade; designs, units and a second base made by the scene's host steps):
// - upgrade (0x4d06c0, Ctrl+U, and the AI's call for an obsolete unit: the player's cost ten more, the ask snap's text
//   and the faction's credits from the upgraded snap on; a list line's cost one more, the list snap; the AI's price one
//   more, the ai snap's factions state),
// - go_to (0x4d61a0, g, I and the base and map lists: the go-to list's title for order 0x18 swapped for the go-now one,
//   the list1 to bydist snaps; a distance one more, every list's frame; the picked waypoint two squares east, the scout
//   walks off and every snap from picked on differs),
// - goto_routine (0x4d6070, the list's callback, which go_to stores at the popup's 0x220c and calls for the first line;
//   the line's end four squares east: the plan window in the list1, list2 and gates snaps). 0x4d7040, once listed as
//   the list's callback, is not a function: it is an address inside go_to (its bytes are the middle of an
//   instruction), near go_to's inline copies of the two sorts (0x4d7058-0x4d7126).
// Proven by console_keys1.scene (unit-mode keys on the scout and on Formers made by veh_init) and console_orders.scene:
// - veh_key (0x5171d0, from on_key_click in unit mode; its three switches each planted: q's item 13 for 15, the q snap's
//   message; ]'s item 17 for 16, the rb snap's message and the pick state after; Ctrl+Shift+R's automation 2 for 1, every
//   snap from csr on; Shift+P not showing the patrol orders, the patrol snaps' main map state; h giving sentry in place of
//   hold, console_orders.scene's hold snap). Through it Chiron's own toggle_patrol (P), unload (U), skip (Space) and
//   explore (/) run where the original inlines the toggle or calls the others at their addresses. Not walked by a scene:
//   a (activate), b's air and armed paths (oblit; a pod's b is console_orders3's), g/G/I (console_orders4 and _orders
//   walk g, Shift+G, I), the convoy of o for a supply unit, Ctrl+D (console_orders2), Ctrl+R (console_orders), Ctrl+U
//   (console_orders4) and Ctrl+Shift+U (the game takes it for the quit question), and the network game's guard.
// Proven by console_keys2.scene (menu commands sent by the host's `menu ID` step, as the menus and on_key_click send them):
// - menu_proc (0x51bc70, from menu_daemon and on_key_click; plants in each region of its switch: 0x51 calling the simple
//   menus' work, the detail snap's message; 0x20a toggling the base grid in place of the grid, grid_on; 0x216 moving the
//   ring on in place of back, prev's ring state; 0x9f3 automation 2 for 1, every snap from auto1 on; 0x321 sentry for one
//   turn, the units state from the sentry snap on; 0x720 the next lesson, the lesson0 snap; the terraform ids' item one
//   more, from tf_mine on). The preamble's inlined cursor_off (the pick's kind set to 1 in place of 0) changed nothing: the
//   pick is cleared again before any snap. Through it Chiron's toggles, survey, base names, centre, patrol orders and cursor
//   ring run in place of the original's inlined copies.
// - survey (0x515450, also on_key_click's T; the mode 3 after 1, the survey2 to patrol_on snaps) and next_cursor (0x510b70,
//   also Shift+Backspace; the ring left where it is, every snap from next on).
//   Not walked by a scene: the network game's filter and log, the scenario editor's lock and its commands (0x600..0x61b,
//   0xa00..0xa54), the preference pages (0x53..0x58), save, load, retire and quit (0x59..0x5d), 0x105..0x115 (the reports,
//   help, datalinks, the hall of fame), the landmarks (0x211, 0x212), 0x213, the ACTION ids other than 0x30a, 0x314, 0x315,
//   0x31c, 0x321, 0x322 and 0x9f1..0x9f6 (found a base, obliterate, artillery, convoy, destroy, disband, activate, go_home,
//   go_to, assemble, explore, unload, upgrade, give, designate, skip, patrol, 0x9f0 and 0x9f7..0x9f9), the help pages, the
//   lessons past 0x720, the movies, chat, custom faction, time controls and the end of the turn (0x750..0x808). 0x103 (the
//   design workshop) is walked, its window snapped only once closed (its unit picture turns). Section G's scenes since walk
//   0x106, 0x107 and 0x114 (console_market), 0x60e (console_movies) and 0x807 (console_cursorkeys).
// Proven by console_orders2.scene (commit c3843ac): designate, automate, convoy, arty, disband, disband_2, oblit, give_veh.
// Proven by console_orders5.scene (the scout, a Transport Foil, a Supply Crawler, Formers and a Unity Scout Chopper made by
// the host's steps; each plant changed the snaps or state from its own snap on):
// - activate (0x4d2f00, a in unit mode: the lone scout's early return skipped, the PICKUNIT popup in the activate1 snap;
//   the picked unit's faction test turned round, the scout not made the unit in the picked snap),
// - unload (0x4d04e0, U on the foil with the scout sentried aboard: the scout's order 1 left, the unload snap),
// - skip (0x4d0450, Space: the network order's direction 2 in place of none, the scout walks off in the skip snap),
// - explore (0x4d8f40, /: the explore bit left unset, the foil stays in the explore snap),
// - set_road_to (0x4d8dc0, the map's click in Ctrl+R's pick: the road's end two columns east, the road-set snap),
// - set_bombing_run (0x4d8cd0, the map's click in b's pick for an armed air unit: NOTINOCEAN in place of NOBOMB, the
//   bomb-set snap's message),
// - assemble (0x4d95f0, menu 0x31a: group_count 2, the assembled snap; Cancel Group Orders giving order 1 in place of 0,
//   the cancelled snap), group (0x4d92d0, from assemble's Assemble At Cursor and the map's click in the group move: the
//   copied order one more, the assembled and group snaps).
// The scene found that Chiron's automate began kind 10's pick as kind 0xa (artillery's) where the original's is 0xb (the
// bombing run's); fixed.
// Proven by console_dialogs.scene (menu commands sent by the host's `menu` step):
// - name_landmark (0x5162a0, 0x211: a new landmark made two columns east, the named snap's landmarks state; a renamed
//   landmark's name with an x added, the renamed snap), erase_landmark (0x516490, 0x212: the landmark kept, the erased
//   snap), show_scen_objectives (0x516c50, 0x115: the second number one more, the objectives snap's text).
// Proven by console_hints.scene (the tutorial's notes about the unit whose turn it is; units made by the scene's host steps):
// - give_hints (0x511bb0; the chain is console_hints, which tests/ui_console.c checks branch by branch on a made-up world). Each
//   of these plants changed a snap: the worms' design 9 for 8 (the worms snap's frame and the notes' state from there on), the
//   damaged unit's label swapped for the worms' (the damage frame), the fungus note's land and shallow-water labels swapped
//   (the fungus frame), the resource's picture one back and the pod's picture by (5x + 7y) % 3 (the resource and pod frames),
//   the other faction's adjective for its noun (the base frame's text), the formers' label for the solar collector's (the
//   formers frame), the pod note's seen bit 0x4000 for 0x2000 (the notes' state from the pod snap on). Plants that changed
//   nothing, as the scene cannot show them: the colony-site search keeping the first of equal sites (no two candidates tie),
//   the map not centred on the pod first (it already shows it), the note-up guard dropped (no call with a note up would have
//   shown one), and the search's filters (the window's bounds, the continent, rockiness) each left out: every candidate the
//   pod's revealed corner of the map offers passes them; the unit test covers them.
// Proven by console_keyclick.scene (the keys on the map, the base screen's keys, the popups the keys open, and the scenario
// editor turned on by a poke; each plant changed its own snap's state or frame first):
// - on_key_click (0x5178c0, the GraphicWin's slot 0x64): Ctrl+Shift+P's byte 'q' (the pirate snap's state); the debug
//   view's flag 0x3000 for 0x1000 (debug-on's view word); Shift's scroll a third plus one (scroll-up's main map); F11's
//   simple and detailed menus swapped (f11's preferences); the NetMsg close leaving the main notice up (netmsg-closed's
//   frame); z zooming as Z (zoom-z's main map); the cursor's step two columns over (left2's cursor ring); Ctrl+N's second
//   state 0x3000 (n1's preferences); Ctrl+G toggling the base grid (grid-on's preferences); u opening the workshop on slot 0
//   (workshop-closed's designs); v not entering unit mode (unit-mode's selection); the base screen's digit refused
//   (basewin-keys' frame, no production list); the editor's view flag 0x180 for 0x80 (editor-view's view word); Ctrl+Shift+F2's techs
//   stopping at 80 (editor-techs' techs); a Ctrl+arrow move order 0x1a for 0x19 (scout-order's units).
//   The base screen's digit passed one more changed nothing (the production list opens alike), nor did the editor's 1 as
//   paint mode 1 (no snap shows the mode), and Ctrl+Shift+Left and Right change nothing with no unit in the status panel.
// - load_proc (0x51bba0, Ctrl+L and menu_proc's 0x5a and 0x61a): the load dialog asked as the editor's (the load snap's
//   frame). Its exit and reload paths are not walked (the scene cancels the dialog).
// Not walked by a scene: a network game's locked turn, its ^, T, P and chat keys and Ctrl+Space (each returns at once in a
// single game); auto play (Ctrl+Shift+F11); the tutorial note's Return and Escape; Scroll Lock; Return on a go-to in the
// editor's view; pick_key's j, g and Space (they need a patrol pick in a map window with the go-to window open, 0x68a5cc,
// which only a press on a map sets); the report pane's Return and Escape; Ctrl+Return (ends the turn), Escape, Ctrl+Q,
// Shift+Q and Ctrl+Shift+Q (quit or retire), Ctrl+S (save), Ctrl+F4 and Ctrl+Shift+F4 (movies), Pause, the credits; the
// editor's F-keys other than Ctrl+Shift+F2, its ;, & and ! (the sync dump) and @ (odds_test, which never returns); 1 to 6
// (diplomacy), e, t, A, j, D, comma, + and R, Backspace and Shift+Backspace, Ctrl+B, Ctrl+Shift+N and
// the preference pages (Ctrl+A, I, M, O, P, W).
// Survey section G (commands, timers and the go-to press), each plant run against the original's frames:
// - corner the energy market (0x4e2000, menu 0x114; console_market.scene: the cost one more, the poor and ask snaps' text),
//   set_tech (0x515010, 0x107: half the points kept as a quarter, the faction state from tech-pick2 on; the question's
//   number one more, the tech-q snap), set_ai (0x514f50, 0x106 with the game flags' 0x200; through governor_directives,
//   the boxes' bits read one over, the ai-ask snap on),
// - cursor_key (0x5166d0, on_key_click's keys out of unit mode; console_cursorkeys.scene: p not showing the patrol orders,
//   patrol-on; b's base looked up for the next faction, nearest; g not giving the go-to orders, goto; Space's owner test
//   dropped, units activated in place of the base screen, space-base; a not activating, activate), zoom_to_upkeep_base
//   (0x5165b0, *: state bit 0x20 in place of 0x10, the base state from upkeep-closed on), end_my_turn (0x5169f0, 0x807:
//   the question skipped, endturn-ask),
// - show_movies (0x515f70, the editor's 0x60e; console_movies.scene: the list left unsorted, the list snap),
// - the edge-scroll timer (0x50ea40; console_edge.scene: the step up one row more, the top snap) and start_timers
//   (0x50f3d0: the edge-scroll timer not started, top and bottom),
// - go_reset (0x50ef50; mapwin_mouse.scene: the hover word left at 3, goto-done on) and go_timer (0x50f170: the pick of
//   kind 2 in place of 1, goto-drag on), set_cursor (0x5147e0, the map menu's Move cursor to here: two columns east,
//   mapwin_mouse's rmenu-closed on), set_view (0x511480; console_view.scene: unit mode left on, the con_sel state from
//   protected on, where the scenario editor's protection lets the unit go), center (0x515400; console_view.scene: centred
//   on the square four columns east, the centred snap on: the base screen's exit, which Chiron's basewin.c and scened.c
//   call by its address, as their originals do; quiet.c's hold stays chained in front),
// - mandate_color (0x50e820; picktech.scene: the colour of the next category, every snap).
// See the notes in each order for what the original does that OpenSMACX does not say.
// Written but NOT hooked (kept compiled in console_unhooked):
// - the MAP menu's toggles, base labels and prev_cursor (toggle_flatten, toggle_grid, toggle_base_grid, toggle_dest,
//   toggle_patrol, base_names, prev_cursor): Chiron's menu_proc, veh_key and on_key_click call them (console_keys1
//   and 2, console_keyclick), but the game's own code has no caller of their addresses (its menu_proc, veh_key and
//   on_key_click inline them), so a hook would change nothing.
// - stop_timers (0x50f440; stopping none changed nothing in reportwin_open.scene: each callback returns at once over the
//   base screen and the other screens), the clock (0x50ee30; its one effect, the end-turn button's movie frame, animates,
//   and a snap skips animated pixels, its frame count depends on wall time), the blink (0x50ee80; the route lines drawn
//   again by every redraw anyway: no 0x467970 call changed nothing in mapwin_mouse.scene), the network panel's timer
//   (0x50ef10; nothing in a single game).
// - the go_to list's sorts (0x4d5f70 by key, 0x4d5ff0 by base name): the game's code has no caller of either (go_to
//   inlines its own copies at 0x4d7058), so nothing can reach them; console_sort_by_key and console_sort_by_name are
//   their tested pure parts, which Chiron's go_to calls.
// - on_sys_close (slot 0x38): a scene's `close` ends the process in DefWindowProc, so nothing can see it.
// - survey2, menu_detail/simple (menu_proc's 0x51 and 0x52, which inline them in the game's code), base_me, menu_update,
//   0x51d760, 0x515430: not reached by any scene yet (several have no static caller).
// Hooked although the game's code never calls them, and checked by console_unhooked.scene through its open entries con_*,
// each plant run against the original's frames: cursor_on (0x510400; the next kind's cursor: cursor-on's map cursor field),
// cursor_off (0x510520; the arrow not put back: cursor-off), cursor_to (0x510c90; two columns east: move-east, where the
// step starts from it), move_cursor (0x5148b0; the direction's neighbour: move-east), clear_group (0x50f650; unit 0 left in
// the group: the units' state at group-cleared) and the six preference pages (0x514ef0..0x514f40; each the wrong page:
// prefs-0 to prefs-5). The Win part's thunks for the key (0x51ded0; the key one more: first_turn's lab and quit-dialog)
// and the mouse move (0x51de70; y 40 lower: mapwin_mouse.scene's hover and goto-drag) are hooked too (see "The virtual-table
// thunks").
// Not written yet: chat (0x515770), time_controls (0x515900) and use_time_bonus (0x517060) act only in a network game
// (in a single game they return at once, so no scene can see them); governor_directives (0x516da0) has no caller and
// needs the network turn's words; quit_game (0x514990, no caller: on_key_click's quit question is inlined) and new_game;
// the auto-play timer (0x50e890, Ctrl+Shift+F11); the static initializers and
// destructors around the Console (0x50e850, 0x50e870, 0x50e9b0..0x50ea30: the CRT's thunks to the hooked constructor and
// their atexit records, which change nothing a scene sees; 0x50e980 and its handler are statinit.c's); the frame handlers (nc_hittest 0x50f680, the post-redraw
// 0x50f960, nc_left_down 0x50fb10, nc_left_up 0x50fe70, nc_mouse_move 0x510110: Chiron's user32 sends no WM_NCHITTEST or
// WM_NC* mouse messages, so only scene.c's direct calls reach the map's own, mapwin.c); the scenario editor's commands
// (C8; on_key_click calls them at their addresses).
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the field names are Thinker's where it has one (cOwner,
// InVehMode, VehID, the cursor ring), our own elsewhere.
#include "console.h"
#include "alphamenu.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "../engine/base.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/faction.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/move.h"
#include "../engine/score.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/tech.h"
#include "../engine/veh.h"
#include "../engine/win.h"
#include "ui.h"

// ---- Pure parts -------------------------------------------------------------------------------------------------

int console_ring_next(int slot) {
    int n = (slot + 1) % 32;
    return n;
}

int console_ring_prev(int slot) { return slot - 1 < 0 ? 31 : slot - 1; }

// The column difference the short way round the map, as the original takes it: |dx|, or the width less it when the map wraps
// and |dx| is more than the game's half width.
static int column_span(int dx, const struct console_map *m) {
    int a = dx < 0 ? -dx : dx;
    if (!m->flat && a > m->half) return m->width - a;
    return a;
}

int console_distance(int dx, int dy, const struct console_map *m) {
    int a = column_span(dx, m), b = dy < 0 ? -dy : dy;
    return (a + b) >> 1;
}

int console_base_rank(int dx, int dy, const struct console_map *m) {
    int a = column_span(dx, m), b = dy < 0 ? -dy : dy;
    if (a < 0) a = -a;
    int hi = a > b ? a : b, lo = a < b ? a : b;
    return hi - ((((a + b) >> 1) - lo + 1) >> 1);
}

int console_step(int x, int y, int dx, int dy, const struct console_map *m, int *nx, int *ny) {
    int cx = x + dx;
    if (!m->flat) {
        if (cx < 0) cx += m->width;
        else if (cx >= m->width) cx -= m->width;
    }
    int cy = y + dy;
    if (cy < 0 || cy >= m->height || cx < 0 || cx >= m->width) return 0;
    *nx = cx, *ny = cy;
    return 1;
}

uint32_t console_ai_bits(const int32_t words[4]) {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++)
        if (words[i]) v |= 1u << i;
    return v;
}

int console_destroy_lists(int item, uint32_t square_bits, uint32_t item_bit) {
    if (item == 5 ? (square_bits & 8) : item == 0 ? (square_bits & 0x80000) : item == 11) return 0;
    return item_bit && (square_bits & item_bit) && item != 10;
}

int console_tectonic_count(uint8_t climate, const int32_t *table) {
    int alt = (climate >> 5) + 1;
    if (alt > 6) return table[6];
    if (alt > 3) return table[alt];
    return 1;
}

static void swap_words(int32_t *a, int32_t *b) {
    int32_t t = *a;
    *a = *b;
    *b = t;
}

void console_sort_by_key(int32_t *items, int32_t *keys, int n) {
    int swapped;
    do {
        swapped = 0;
        for (int i = 0; i < n - 1; i++) {
            if (keys[i] >= keys[i + 1]) continue;
            swapped = 1;
            swap_words(&keys[i], &keys[i + 1]);
            swap_words(&items[i], &items[i + 1]);
        }
    } while (swapped);
}

void console_sort_by_name(int32_t *ids, int count, const char *(*name)(int id)) {
    int swapped;
    do {
        swapped = 0;
        for (int i = 0; i < count - 1; i++) {
            if (strcasecmp(name(ids[i]), name(ids[i + 1])) <= 0) continue;
            swapped = 1;
            swap_words(&ids[i], &ids[i + 1]);
        }
    } while (swapped);
}

int console_upgrade_fits(const struct console_design *o, const struct console_design *n, int human) {
    if (!n->active || (!n->built && !human) || n->obsolete) return 0;
    if (!human && n->group != o->group) return 0;
    if (n->chassis != o->chassis || n->sets != o->sets) return 0;
    if (!(human && (unsigned)o->plan <= 3 && (unsigned)n->plan <= 3) && n->plan != o->plan) return 0;
    if (o->offense ? o->offense > n->offense : n->weapon != o->weapon) return 0;
    if (o->defense > n->defense) {
        if (!human || n->defense == 1) return 0;
        if (o->offense && n->offense <= o->offense) return 0;
    }
    return 1;
}

int console_upgrade_ai_price(int cost, int difficulty, int top_ranking, int credits, int rival_credits, int defensive, int wealth,
                             int power, int bases) {
    int discount = difficulty * cost / 10 / (8 - top_ranking);
    if (credits > rival_credits) {
        if (credits >= 1000) discount /= 2;
        if (credits >= 2000) discount = 0;
    }
    int price = cost - discount;
    if (price >= credits / (!defensive - power + wealth + bases + 1)) return -1;
    return price;
}

// ---- The object -------------------------------------------------------------------------------------------------

enum { CONSOLE_BASE = 0x9156b0, CONSOLE_WIN = 0x23d94, RING = 32 };

// The main menu (an AlphaMenu): a Menu with a Buffer and four Sprites after it.
// struct game_alpha_menu: alphamenu.h.

struct game_console {
    uint8_t map[0x21a68];             // 0x0: the MapWin part (mapwin.c); its first word points to the table of virtual bases
    struct game_win view_win;         // 0x21a68: a GraphicWin over the map window's client area (StatusWin and others draw in it)
    struct game_buffer view_buf;      // 0x21eac
    GAME_PAD(0x22434, 0x2247c);
    struct game_buffer canvas;        // 0x2247c
    struct game_time timer;           // 0x22a04
    struct game_alpha_menu main_menu; // 0x22a2c: the menu bar
    int32_t word_23bc8;               // 0x23bc8: -1 from the constructor and close
    int32_t screen_w, screen_h;       // 0x23bcc: the screen's size, the menu bar's height taken off the height
    int32_t player;                   // 0x23bd4: the human player's faction (cOwner)
    int32_t veh_mode;                 // 0x23bd8: a unit is selected for orders (InVehMode)
    int32_t veh;                      // 0x23bdc: the selected unit (VehID)
    int32_t ready_veh;                // 0x23be0: -1 from init (control_game, veh_kill)
    int32_t turn_state;               // 0x23be4 (load_daemon, the network turn)
    int32_t word_23be8;               // 0x23be8 (load_daemon, the network turn)
    int32_t word_23bec;               // 0x23bec: 0 from init (BaseWin_garrison_click)
    int32_t word_23bf0;               // 0x23bf0 (action_airdrop, order_veh)
    int32_t moved;                    // 0x23bf4: set_move has run
    int32_t view_a, view_b;           // 0x23bf8: the map view's two "redraw the cursor" words (set_view sets both)
    int32_t survey;                   // 0x23c00: the survey mode, 0 to 3 (the map drawn without some layers)
    int32_t word_23c04;               // 0x23c04
    int32_t ring_index, ring_last;    // 0x23c08: the cursor ring: where the cursor is and the newest slot
    int32_t ring_x[RING], ring_y[RING];  // 0x23c10
    int32_t cursor_type;              // 0x23d10: the mouse cursor for a pick on the map (0 none, 1 a plain look)
    int32_t cursor_range;             // 0x23d14: how far from the unit a pick may go, or -1
    int32_t word_23d18;               // 0x23d18
    int32_t group_count;              // 0x23d1c: the units of the group move (clear_group)
    int32_t word_23d20, word_23d24;   // 0x23d20 (MessageWin, game_data)
    struct game_sprite sprite_a;      // 0x23d28: the frame's two pictures (the nonclient handlers)
    struct game_sprite sprite_b;      // 0x23d54
    int32_t frame[4];                 // 0x23d80: desktop_init's four frame words
    int32_t vb_shift;                 // 0x23d90: the virtual base's displacement word (0)
    struct game_win win;              // 0x23d94: the GraphicWin virtual base
    struct game_buffer buf;           // 0x241d8
    GAME_PAD(0x24760, 0x247a8);
};
GAME_AT(struct game_console, view_win, 0x21a68);
GAME_AT(struct game_console, view_buf, 0x21eac);
GAME_AT(struct game_console, canvas, 0x2247c);
GAME_AT(struct game_console, timer, 0x22a04);
GAME_AT(struct game_console, main_menu, 0x22a2c);
GAME_AT(struct game_console, word_23bc8, 0x23bc8);
GAME_AT(struct game_console, player, 0x23bd4);
GAME_AT(struct game_console, veh_mode, 0x23bd8);
GAME_AT(struct game_console, veh, 0x23bdc);
GAME_AT(struct game_console, ready_veh, 0x23be0);
GAME_AT(struct game_console, moved, 0x23bf4);
GAME_AT(struct game_console, view_a, 0x23bf8);
GAME_AT(struct game_console, survey, 0x23c00);
GAME_AT(struct game_console, ring_index, 0x23c08);
GAME_AT(struct game_console, ring_x, 0x23c10);
GAME_AT(struct game_console, ring_y, 0x23c90);
GAME_AT(struct game_console, cursor_type, 0x23d10);
GAME_AT(struct game_console, group_count, 0x23d1c);
GAME_AT(struct game_console, sprite_a, 0x23d28);
GAME_AT(struct game_console, sprite_b, 0x23d54);
GAME_AT(struct game_console, frame, 0x23d80);
GAME_AT(struct game_console, vb_shift, 0x23d90);
GAME_AT(struct game_console, win, CONSOLE_WIN);
_Static_assert(sizeof(struct game_console) == 0x247a8, "layout of the game's Console");

// The tables the constructor sets: the table of virtual bases, the GraphicWin's and its Buffer's, the main menu's.
enum { VBTABLE = 0x66ef04, VTABLE_WIN = 0x66ec18, VTABLE_BUF = 0x66ec10, VTABLE_MENU = 0x66ed88, VTABLE_MENU_BUF = 0x66ed80 };

// ---- Game words and functions it uses (by address) ----------------------------------------------------------------

enum {
    MAP_WINS = 0x7d3c3c,       // the eight map windows (the Console first)
    MAPWIN_ON = 0x1dd74,       // a map window's words (mapwin.c)
    MAPWIN_FLAGS = 0x1dd70,
    MAPWIN_ZOOM = 0x1dd98,
    MAPWIN_CENTER_X = 0x1dd9c,
    MAPWIN_CENTER_Y = 0x1dda0,
    MAPWIN_CURSOR = 0x1ef4c,   // the mouse cursor a map window has set, and its shape
    MAPWIN_CURSOR_SHAPE = 0x1ef50,
    SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20, MENU_H = 0x7af59c,
    DESKTOP_RECT = 0x939ee8,   // the main window's rectangle (left, top, right, bottom), and the words beside it
    DESKTOP_W = 0x939e5c, DESKTOP_H = 0x939e58, DESKTOP_H2 = 0x939ef4, DESKTOP_FLAGS = 0x939ed8,
    QUITTING = 0x9b2068,       // set by on_sys_close
    MAIN_WIN = 0x9b8dd0,       // the main window (the Console's GraphicWin)
    GAME_STRINGS = 0x9b90d8, GAME_LABELS = 0x9b90f8,
    VEH_TOTAL = 0x9a64c8,
    GAME_PREFS = 0x9a6494, GAME_MORE_PREFS = 0x9a6490, PREFS_COPY = 0x94b468, MORE_PREFS_COPY = 0x94b464,
    PREFWIN = 0x8578d8,
};
static int32_t *word_at(uint32_t addr) { return (int32_t *)game_at(addr); }
static uint8_t *map_win(int i) { return ((uint8_t **)game_at(MAP_WINS))[i]; }
static int32_t *mw_word(uint8_t *mw, uint32_t off) { return (int32_t *)(mw + off); }

typedef void(UI_THIS *menu_proc_fn)(struct game_console *c, int id);
typedef void(UI_THIS *menu_update_fn)(struct game_menu *m, int veh);
typedef int(UI_THIS *alpha_menu_init_fn)(struct game_alpha_menu *m);
typedef void(UI_CDECL *void_fn)(void);

static void call_menu_proc(struct game_console *c, int id) { ((menu_proc_fn)game_at(0x51bc70))(c, id); }
// pfncMainMenuUpdateVisible (0x460dd0): the menu bar's items shown and enabled for the selected unit.
static void call_menu_update(struct game_console *c, int veh) { ((menu_update_fn)game_at(0x460dd0))(&c->main_menu.menu, veh); }

// ---- Life cycle -------------------------------------------------------------------------------------------------

static void console_clear_fields(struct game_console *c);

// The constructor (`most_derived` set for the global object, whose virtual base it builds first): the GraphicWin base, the MapWin
// part, the class's GraphicWin, Buffer, Time and main menu (whose own tables it sets), the two Sprites, this class's tables on the
// GraphicWin and its Buffer, the displacement word, and the fields of the turn flow cleared.
static void *UI_THIS console_ctor(struct game_console *c, int most_derived) {
    if (most_derived) {
        *(uint32_t *)c->map = game_va(VBTABLE);
        graphic_win_ctor(&c->win);
    }
    game_basewin_render_ctor(c, 0);
    graphic_win_ctor(&c->view_win);
    buffer_ctor(&c->canvas);
    time_ctor(&c->timer);
    struct game_alpha_menu *m = &c->main_menu;
    menu_ctor(&m->menu);
    buffer_ctor(&m->buf);
    sprite_ctor(&m->sprite);
    for (int i = 0; i < 3; i++) sprite_ctor(&m->sprites[i]);
    *(uint32_t *)&m->menu = game_va(VTABLE_MENU);
    *(uint32_t *)((uint8_t *)&m->menu + 0x444) = game_va(VTABLE_MENU_BUF);
    sprite_ctor(&c->sprite_a);
    sprite_ctor(&c->sprite_b);
    int32_t vb = ((int32_t *)*(uint32_t **)c)[1];
    *(uint32_t *)((uint8_t *)c + vb) = game_va(VTABLE_WIN);
    *(uint32_t *)((uint8_t *)c + vb + 0x444) = game_va(VTABLE_BUF);
    *(int32_t *)((uint8_t *)c + vb - 4) = vb - CONSOLE_WIN;
    console_clear_fields(c);
    return c;
}

// What the constructor and close clear: 0x23bc8 to -1, the selection, the network words, the survey, the cursor ring (each slot
// cleared at the ring's current index, as the original's loop does: with the index just set to 0, slot 0 thirty-two times),
// the pick cursor, and desktop_init's four frame words.
static void console_clear_fields(struct game_console *c) {
    c->word_23bc8 = -1;
    c->veh_mode = 0;
    c->turn_state = 0;
    c->word_23be8 = 0;
    c->word_23bf0 = 0;
    c->moved = 0;
    c->survey = 0;
    c->word_23c04 = 0;
    c->view_b = 0;
    c->view_a = 0;
    c->ring_index = 0;
    for (int i = 0; i < RING; i++) {
        c->ring_x[c->ring_index] = 0;
        c->ring_y[c->ring_index] = 0;
    }
    c->cursor_type = 0;
    c->word_23d18 = 0;
    c->frame[2] = 0;
    c->frame[0] = 0;
    c->frame[3] = 0;
    c->frame[1] = 0;
}

// The main window's rectangle and size from the screen's (the menu bar's height taken off), and the "set" bit of its flags.
static void console_desktop_rect(struct game_console *c) {
    int32_t w = *word_at(SCREEN_W);
    c->screen_w = w;
    int32_t h = *word_at(SCREEN_H) - *word_at(MENU_H);
    *word_at(DESKTOP_W) = w;
    c->screen_h = h;
    *word_at(DESKTOP_H) = h;
    *word_at(DESKTOP_H2) = h;
    word_at(DESKTOP_RECT)[0] = 0;
    word_at(DESKTOP_RECT)[1] = 0;
    word_at(DESKTOP_RECT)[2] = *word_at(DESKTOP_W);
    *word_at(DESKTOP_FLAGS) |= 1;
}

// 0x51d760 (no static caller): the main window's rectangle set again from the screen's.
static void UI_THIS console_reset_rect(struct game_console *c) { console_desktop_rect(c); }

// close (0x51d7d0, from system_close): the fields cleared as the constructor clears them, the class's Buffer and Time closed, the
// main menu's window closed, and the MapWin part cleared.
static void UI_THIS console_close(struct game_console *c) {
    console_clear_fields(c);
    buffer_close(&c->canvas);
    time_close(&c->timer);
    graphic_win_close(&c->main_menu.menu.win);
    game_map_win_clear_all(c, 0);
}

// init (0x51d890, from system_init; its argument is not used): closed first, the ready unit to -1, the main window's rectangle
// set from the screen's unless it is already, the window made with its title (label 28) and the main menu as its owner, the
// map's GraphicWin made over its client area, the default focus, the main menu built with menu_daemon as its callback, the map
// cursors loaded (0x454fc0), and the window kept as the game's main window.
static void UI_THIS console_init(struct game_console *c, int arg) {
    (void)arg;
    console_close(c);
    c->ready_veh = -1;
    c->word_23bec = 0;
    if (!(*word_at(DESKTOP_FLAGS) & 1)) console_desktop_rect(c);
    const char *title = game_label(28);
    int32_t *r = word_at(DESKTOP_RECT);
    graphic_win_init(&c->win, r[0], r[1], r[2] - r[0], r[3] - r[1], title, 0x2400000, NULL, &c->main_menu.menu.win, NULL);
    graphic_win_init(&c->view_win, 0, 0, c->buf.width, -c->buf.neg_height, NULL, 0x1000022, &c->win, NULL, NULL);
    win_set_def_focus(&c->win);
    ((alpha_menu_init_fn)game_at(0x45fb20))(&c->main_menu);
    menu_set_menu_proc(&c->main_menu.menu, (void(__attribute__((cdecl)) *)(int))game_at(0x51d720));
    ((void_fn)game_at(0x454fc0))();
    *(struct game_win **)game_at(MAIN_WIN) = &c->win;
}

// The main menu's callback (0x51d720, cdecl): the command to menu_proc on the Console.
static void UI_CDECL console_menu_daemon(int id) { call_menu_proc(game_at(CONSOLE_BASE), id); }

// menu_update (0x51d740, no static caller): the menu bar updated for the selected unit.
static void UI_THIS console_menu_update(struct game_console *c) { call_menu_update(c, c->veh); }

// on_sys_close (slot 0x38, `this` the GraphicWin base): the game told to quit.
static void UI_THIS console_on_sys_close(struct game_win *w) {
    (void)w;
    *word_at(QUITTING) = 1;
}

// clear_group (0x50f650, from assemble): the group move emptied and every unit's "in the group" bit (0x08000000) cleared.
static void UI_THIS console_clear_group(struct game_console *c) {
    c->group_count = 0;
    int n = *word_at(VEH_TOTAL);
    for (int i = 0; i < n; i++) game_vehs[i].state &= ~0x08000000u;
}

// ---- Map commands and toggles (the MAP menu and its keys) ------------------------------------------------------

enum {
    WORLD_WIN = 0x8e9f60,          // the world map window (the small map on the main screen's panel); its Buffer's size
    WORLD_W = 0x8ea424, WORLD_NEG_H = 0x8ea428,
    FACTION_FLAGS = 0x96c9e0, FACTION_SIZE = 0x20cc,  // a faction's flags word (0x200: sees the whole map)
    VIEW_FLAGS = 0x9a64c0,         // 0x80: everything visible (the editor's view)
    MAP_SQUARES = 0x94a30c,        // the map squares, 0x2c bytes each; byte 4 the factions that have seen it
    TUTWIN = 0x8c6e68,
    BASEWIN = 0x6a7628,
};

typedef void(UI_THIS *mw_int_fn)(uint8_t *mw, int a);
typedef void(UI_THIS *mw_center_fn)(uint8_t *mw, int x, int y, int flag);
typedef int(UI_THIS *pixel_to_square_fn)(void *w, int px, int py, int32_t *x, int32_t *y);
typedef void(UI_CDECL *int_fn)(int a);
typedef int(UI_CDECL *int_ret_fn)(int a);
typedef int(UI_CDECL *x_pop_fn)(const char *label, int a);
typedef void(UI_THIS *win_fn)(void *w);
typedef void(UI_THIS *prefwin_fn)(void *w, int page);

static uint8_t *console_map(void) { return map_win(0); }
// The Console itself, for the functions that use its address rather than `this`.
static struct game_console *console(void) { return game_at(CONSOLE_BASE); }
// The map cursor: the cursor ring's current place.
static int cursor_x(const struct game_console *c) { return c->ring_x[c->ring_index]; }
static int cursor_y(const struct game_console *c) { return c->ring_y[c->ring_index]; }
static void draw_map(uint8_t *mw) { ((mw_int_fn)game_at(0x46a550))(mw, 1); }
static void draw_map_all(void) { ((int_fn)game_at(0x46b190))(1); }
static void prefs_save(void) { ((int_fn)game_at(0x59e5d0))(0); }

// Whether the player's faction has seen the square (x, y), or sees the whole map, or everything is shown.
static int square_seen(int x, int y) {
    int f = console()->player;
    if (*word_at(FACTION_FLAGS + FACTION_SIZE * f) & 0x200) return 1;
    uint8_t *sq = *(uint8_t **)game_at(MAP_SQUARES) + (*word_at(0x68faf0) * y + (x >> 1)) * 0x2c;
    if (sq[4] & (1u << f)) return 1;
    return (*word_at(VIEW_FLAGS) & 0x80) != 0;
}

static int on_map(int x, int y) { return y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width; }

// The six preference pages (0x514ef0..0x514f40): the preferences window opened at a page.
static void open_prefs(int page) { ((prefwin_fn)game_at(0x48fa00))(game_at(PREFWIN), page); }
static void UI_CDECL console_set_preferences(void) { open_prefs(0); }
static void UI_CDECL console_set_adv_preferences(void) { open_prefs(1); }
static void UI_CDECL console_set_auto_preferences(void) { open_prefs(3); }
static void UI_CDECL console_set_base_preferences(void) { open_prefs(2); }
static void UI_CDECL console_set_av_preferences(void) { open_prefs(4); }
static void UI_CDECL console_set_map_preferences(void) { open_prefs(5); }

// pfncProcZoomKey (0x5150d0; its `this` is not used): a zoom command (0x203 in by 2 up to 16, 0x204 out by 2 down to -14, 0x205
// the standard 0, 0x206 the standard out -6, 0x207 all the way in 16, 0x208 all the way out -14) for map window `which`, or,
// when `which` is negative, for the window under the mouse: first the world map (whose square under the mouse, if the faction has
// seen it, becomes the main map's centre), else the first zoomed-out map window (its zoom below 0) with the mouse over a seen
// square, which becomes its centre. If neither, every map window that is on (the Console always) zooms. Each zoomed window is
// drawn again, then the world map.
static void UI_THIS console_proc_zoom_key(void *unused, int key, int which) {
    (void)unused;
    if (which < 0) {
        int32_t px, py, x, y;
        struct game_win *world = game_at(WORLD_WIN);
        win_get_mouse_pos(world, &px, &py);
        if (in_box(px, py, 0, 0, *word_at(WORLD_W), -*word_at(WORLD_NEG_H))
            && !((pixel_to_square_fn)game_at(0x4c43f0))(world, px, py, &x, &y) && on_map(x, y) && square_seen(x, y)) {
            *mw_word(console_map(), MAPWIN_CENTER_X) = x;
            *mw_word(console_map(), MAPWIN_CENTER_Y) = y;
            which = 0;
        } else {
            for (int i = 0; i < 8; i++) {
                uint8_t *mw = map_win(i);
                if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
                if (*mw_word(mw, MAPWIN_ZOOM) >= 0) continue;
                uint8_t *w = mw + ((int32_t *)*(uint32_t **)mw)[1];
                win_get_mouse_pos((struct game_win *)w, &px, &py);
                if (!in_box(px, py, 0, 0, *(int32_t *)(w + 0x4c4), -*(int32_t *)(w + 0x4c8))) continue;
                if (((pixel_to_square_fn)game_at(0x463040))(mw, px, py, &x, &y) || !on_map(x, y)) continue;
                if (!square_seen(x, y)) continue;
                *mw_word(map_win(i), MAPWIN_CENTER_X) = x;
                *mw_word(map_win(i), MAPWIN_CENTER_Y) = y;
                which = i;
                break;
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (which >= 0 && i != which) continue;
        int32_t *zoom = mw_word(mw, MAPWIN_ZOOM);
        switch (key) {
        case 0x203: if (*zoom < 16) *zoom += 2; break;
        case 0x204: if (*zoom > -14) *zoom -= 2; break;
        case 0x205: *zoom = 0; break;
        case 0x206: *zoom = -6; break;
        case 0x207: *zoom = 16; break;
        case 0x208: *zoom = -14; break;
        }
        draw_map(map_win(i));
    }
    ((win_fn)game_at(0x5d5a70))(game_at(WORLD_WIN));
}

// center (0x515400, "Center screen", C): the main map centred on the map cursor (the Console's by its address).
static void UI_CDECL console_center(void) {
    struct game_console *c = console();
    ((mw_center_fn)game_at(0x46b1f0))(console_map(), cursor_x(c), cursor_y(c), 1);
}

// 0x515430 (no static caller): the desktop laid out again (its rectangle's "set" bit cleared, desktop_init).
static void UI_CDECL console_desktop_again(void) {
    *word_at(DESKTOP_FLAGS) = 0;
    ((int_fn)game_at(0x58ee60))(1);
}

// The main map drawn once with the drawing flags `flags`, its own flags put back after.
static void draw_with_flags(uint32_t flags) {
    int32_t *f = mw_word(console_map(), MAPWIN_FLAGS);
    int32_t keep = *f;
    *f = (int32_t)flags;
    draw_map(console_map());
    *mw_word(console_map(), MAPWIN_FLAGS) = keep;
}

// survey (0x515450, "Terrain Survey", T): the survey mode one on, 0 to 1 to 2 to 3 to 0; the main map is drawn with the mode's
// flags (1: 0x623, 2: 0x603, 3: 0x402), or, back at 0, with its own.
static void UI_THIS console_survey(struct game_console *c) {
    switch (c->survey) {
    case 1: c->survey = 2; draw_with_flags(0x603); break;
    case 2: c->survey = 3; draw_with_flags(0x402); break;
    case 0: c->survey = 1; draw_with_flags(0x623); break;
    default: c->survey = 0; draw_map(console_map()); break;
    }
}

// survey2 (0x515530): the survey mode switched between 0 and 1; turning it on draws the main map with its own flags less 0x800
// and with 0x1000, then the tutorial's note on the survey at the cursor, if it is due.
static void UI_THIS console_survey2(struct game_console *c) {
    if (c->survey) {
        c->survey = 0;
        draw_map(console_map());
        return;
    }
    c->survey = 1;
    int32_t *f = mw_word(console_map(), MAPWIN_FLAGS);
    int32_t keep = *f;
    *f = keep & ~0x800;
    *mw_word(console_map(), MAPWIN_FLAGS) |= 0x1000;
    draw_map(console_map());
    *mw_word(console_map(), MAPWIN_FLAGS) = keep;
    *mw_word(console_map(), MAPWIN_FLAGS) &= ~0x1000;
    if (((int_ret_fn)game_at(0x4ba5f0))(0x400)) {
        game_tut_map(game_at(TUTWIN), (char *)game_at(0x68a8e0), cursor_x(console()), cursor_y(console()), -1, NULL, 0, -1, -1);
    }
}

// base_names (0x515600, "Hide/Show Names & Production", Ctrl+N): the base labels' two bits (0x2000 names, 0x1000 production)
// stepped none to names to both to none, kept in the saved preferences, and every map drawn again.
static void UI_CDECL console_base_names(void) {
    uint32_t p = (uint32_t)*word_at(GAME_PREFS);
    if (p & 0x1000) p &= ~0x3000u;
    else if (p & 0x2000) p |= 0x1000;
    else p |= 0x2000;
    *word_at(GAME_PREFS) = (int32_t)p;
    *word_at(PREFS_COPY) = (int32_t)p;
    prefs_save();
    draw_map_all();
}

// A preference bit switched, the menu line `item` (of the MAP menu, 2) checked or not to match, the word kept in the saved
// preferences, and every map drawn again.
static void toggle_pref(struct game_console *c, uint32_t word, uint32_t copy, uint32_t bit, int item) {
    uint32_t p = (uint32_t)*word_at(word) ^ bit;
    *word_at(word) = (int32_t)p;
    if (p & bit) menu_check_menu_item(&c->main_menu.menu, 2, item);
    else menu_uncheck_menu_item(&c->main_menu.menu, 2, item);
    *word_at(copy) = *word_at(word);
    prefs_save();
    draw_map_all();
}

// toggle_flatten (0x515640, Ctrl+Shift+X), toggle_grid (0x5156a0, Ctrl+G), toggle_base_grid (0x5156f0, Ctrl+Shift+G).
static void UI_THIS console_toggle_flatten(struct game_console *c) { toggle_pref(c, GAME_PREFS, PREFS_COPY, 0x10000, 0x209); }
static void UI_THIS console_toggle_grid(struct game_console *c) { toggle_pref(c, GAME_MORE_PREFS, MORE_PREFS_COPY, 0x100, 0x20a); }
static void UI_THIS console_toggle_base_grid(struct game_console *c) { toggle_pref(c, GAME_MORE_PREFS, MORE_PREFS_COPY, 0x200, 0x20b); }

// toggle_dest (0x515740, "Show autoforward routes"): the main map's flag 0x40000 switched, every map drawn again.
static void UI_CDECL console_toggle_dest(void) {
    *mw_word(console_map(), MAPWIN_FLAGS) ^= 0x40000;
    draw_map_all();
}

// toggle_patrol (0x515ef0, "Show patrol orders"): the flag 0x400000 set on every map window that is on (the Console always) when
// the main map has it clear, each then drawn with its patrol orders (0x467970), or cleared on each and each drawn again.
static void UI_CDECL console_toggle_patrol(void) {
    int on = *mw_word(console_map(), MAPWIN_FLAGS) & 0x400000;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (!on) {
            *mw_word(mw, MAPWIN_FLAGS) |= 0x400000;
            ((mw_int_fn)game_at(0x467970))(map_win(i), 1);
        } else {
            *mw_word(mw, MAPWIN_FLAGS) &= ~0x400000;
            draw_map(map_win(i));
        }
    }
}

// menu_detail (0x516930) and menu_simple (0x516970): the detailed menus' preference bit (0x200000) set or cleared, the menu bar
// updated for the selected unit, and the matching message shown.
static void UI_THIS console_menu_detail(struct game_console *c) {
    *word_at(GAME_PREFS) |= 0x200000;
    call_menu_update(c, c->veh);
    ((x_pop_fn)game_at(0x5bf310))((const char *)game_at(0x68a9c0), 0);
}

static void UI_THIS console_menu_simple(struct game_console *c) {
    *word_at(GAME_PREFS) &= ~0x200000;
    call_menu_update(c, c->veh);
    ((x_pop_fn)game_at(0x5bf310))((const char *)game_at(0x68a9cc), 0);
}

// base_me (0x5169b0): the base screen of the viewing faction's base at the cursor, if one is there.
static void UI_CDECL console_base_me(void) {
    struct game_console *c = console();
    int b = game_base_find2(cursor_x(c), cursor_y(c), c->player);
    if (b >= 0) game_base_win_zoom(game_at(BASEWIN), b, 0);
}

// ---- The map cursor ---------------------------------------------------------------------------------------------

enum { INFOWIN = 0x7ad2a0, STATUSWIN = 0x8c5568, FOCUS_ANYWAY = 0x93a938 };

typedef int(UI_THIS *mw_focus_fn)(uint8_t *mw, int x, int y);
typedef void(UI_THIS *mw_fn)(uint8_t *mw);
typedef void(UI_THIS *win_int_fn)(void *w, int a);
typedef void(UI_THIS *win_xy_fn)(void *w, int x, int y);

static int map_focus(uint8_t *mw, int x, int y) { return ((mw_focus_fn)game_at(0x46b310))(mw, x, y); }
static void draw_cursor(void) { ((mw_fn)game_at(0x46ad60))(console_map()); }
static void draw_cursor_all(void) { ((void_fn)game_at(0x46ae00))(); }
static void status_set_loc(int x, int y) { ((win_xy_fn)game_at(0x4b9f90))(game_at(STATUSWIN), x, y); }
static void status_redraw(void) { ((win_fn)game_at(0x4b9ea0))(game_at(STATUSWIN)); }
static void info_change(int a) { ((win_int_fn)game_at(0x458900))(game_at(INFOWIN), a); }
static void main_caption(void) { ((mw_fn)game_at(0x46fb10))(console_map()); }

// The survey mode switched off, the main map drawn again if it was on.
static void survey_off(struct game_console *c) {
    if (c->survey) {
        c->survey = 0;
        draw_map(console_map());
    }
}

// cursor_next (0x5109b0): the map cursor to (x, y). A square whose column and row differ in parity is not one (the debug log
// says so when the view's flag 0x1000 is set), and is moved to the even column of the pair and then one column on if the row is
// odd. The status window shows the square; if it is not where the cursor is, it becomes the newest place in the ring.
static void UI_THIS console_cursor_next(struct game_console *c, int x, int y) {
    if ((x ^ y) & 1) {
        if (*word_at(VIEW_FLAGS) & 0x1000) game_danger((const char *)game_at(0x68a5d0), (char *)game_at(0x939ff0), x, y, 0);
        if (x & 1) x--;
        if (y & 1) x++;
    }
    status_set_loc(x, y);
    if (x != cursor_x(c) || y != cursor_y(c)) {
        c->ring_last = console_ring_next(c->ring_last);
        c->ring_index = c->ring_last;
        c->ring_x[c->ring_last] = x;
        c->ring_y[c->ring_last] = y;
    }
}

// focus (0x5108a0): the map windows brought to (x, y). Each window that is on (the Console always) and shows the faction's
// view (its flags have 0x20000000 for the player's faction, 0x40000000 for another, either for a negative faction) focuses on
// the square; the Console moves its cursor there first (the Console's by its address), switches the survey off (then, if its
// map would not move, drawing it again), and is also reached without the flag when 0x93a938 is set. Answers whether the main map
// moved, after which the input waiting is flushed.
static int UI_THIS console_focus(struct game_console *c, int x, int y, int faction) {
    uint32_t mask = faction < 0 ? 0x60000000u : faction != c->player ? 0x40000000u : 0x20000000u;
    int moved = 0;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (!(mask & (uint32_t)*mw_word(mw, MAPWIN_FLAGS))) {
            if (i || !*word_at(FOCUS_ANYWAY)) continue;
        }
        if (i == 0) {
            console_cursor_next(console(), x, y);
            if (c->survey) {
                c->survey = 0;
                if (map_focus(console_map(), x, y)) moved = 1;
                else draw_map(console_map());
                continue;
            }
        }
        if (map_focus(map_win(i), x, y) && i == 0) moved = 1;
    }
    if (moved) game_flush_input();
    return moved;
}

// What prev_cursor and next_cursor do first: the view's "cursor drawn" word cleared, the survey off, the cursor drawn again; out
// of unit mode (with its sound, 30) if in it: the view words set, the cursors and the panels drawn again, the menu bar updated.
static void leave_for_cursor(struct game_console *c) {
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    if (!c->veh_mode) return;
    game_ambience(0x1e);
    c->veh_mode = 0;
    c->view_a = 1;
    c->view_b = 1;
    survey_off(c);
    draw_cursor_all();
    info_change(0);
    status_redraw();
    main_caption();
    call_menu_update(c, c->veh);
}

// prev_cursor (0x510a60, "Previous Cursor Position", Backspace): back one place in the ring (31 after 0), and the status
// window and the main map brought there.
static void UI_THIS console_prev_cursor(struct game_console *c) {
    leave_for_cursor(c);
    c->ring_index = console_ring_prev(c->ring_index);
    status_set_loc(cursor_x(c), cursor_y(c));
    map_focus(console_map(), cursor_x(c), cursor_y(c));
}

// next_cursor (0x510b70, "Next Cursor Position", Shift+Backspace): on one place, unless the cursor is at the newest.
static void UI_THIS console_next_cursor(struct game_console *c) {
    leave_for_cursor(c);
    if (c->ring_index == c->ring_last) return;
    c->ring_index = console_ring_next(c->ring_index);
    status_set_loc(cursor_x(c), cursor_y(c));
    map_focus(console_map(), cursor_x(c), cursor_y(c));
}

// 0x510c90: the cursor moved to (x, y) without unit mode's changes: the "cursor drawn" word cleared, the survey off, the cursor
// drawn again, then cursor_next. Answers 0.
static int UI_THIS console_cursor_to(struct game_console *c, int x, int y) {
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    console_cursor_next(c, x, y);
    return 0;
}

// set_view (0x511480): out of unit mode, when in it or when `force` is set, as leave_for_cursor does after its first steps.
static void UI_THIS console_set_view(struct game_console *c, int force) {
    if (!c->veh_mode && !force) return;
    game_ambience(0x1e);
    c->veh_mode = 0;
    c->view_a = 1;
    c->view_b = 1;
    if (c->survey) {
        c->survey = 0;
        draw_map(console_map());
    }
    draw_cursor_all();
    info_change(0);
    status_redraw();
    main_caption();
    call_menu_update(c, c->veh);
}

// set_cursor (0x5147e0): the cursor to (x, y) if it is on the map (else answers 1): the survey off, the cursor drawn, cursor_next,
// the status window drawn again, both view words set, and the cursor drawn again. Answers 0.
static int UI_THIS console_set_cursor(struct game_console *c, int x, int y) {
    if (!on_map(x, y)) return 1;
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    console_cursor_next(c, x, y);
    status_redraw();
    c->view_a = 1;
    c->view_b = 1;
    draw_cursor();
    return 0;
}

// update_data (0x514880): the info panel changed (`a` passed on), the status window and the main map's caption drawn again.
static void UI_THIS console_update_data(struct game_console *c, int a) {
    info_change(a);
    status_redraw();
    main_caption();
}

// ---- The mouse cursor on the maps --------------------------------------------------------------------------------

enum {
    CURSOR_SPRITES = 0x93aa70, CURSOR_SPRITE_SIZE = 0x2c,  // the map cursors' pictures, one by kind
    CURSOR_HOT_X = 0x93aa10, CURSOR_HOT_Y = 0x93aa40,      // and their hot spots
    CURSOR_OUT_OF_RANGE = 5,                               // the cursor of a pick beyond its range
    IDC_ARROW = 0x7f00,
};

typedef void(UI_THIS *win_cursor_sprite_fn)(void *w, void *sprite, int hx, int hy);

// A map window's GraphicWin (its virtual base).
static void *mw_win(uint8_t *mw) { return mw + ((int32_t *)*(uint32_t **)mw)[1]; }
// The mouse cursor shown again after a change (0x5fca30).
static void cursor_refresh(void) { ((void_fn)game_at(0x5fca30))(); }

// The map cursor of kind `type` set on every map window that is on (the Console always) and does not show it already, then
// the mouse cursor shown again.
static void set_map_cursors(int type) {
    uint8_t *sprite = (uint8_t *)game_at(CURSOR_SPRITES) + CURSOR_SPRITE_SIZE * type;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (*(uint8_t **)(mw + MAPWIN_CURSOR) == sprite) continue;
        ((win_cursor_sprite_fn)game_at(0x5ec740))(mw_win(mw), sprite, word_at(CURSOR_HOT_X)[type], word_at(CURSOR_HOT_Y)[type]);
        *(uint8_t **)(mw + MAPWIN_CURSOR) = sprite;
    }
    cursor_refresh();
}

// The map windows' cursors put back to the arrow: each window that is on (the Console always) and has a map cursor set, or a
// shape other than the arrow, gets the arrow; one that draws a pick's lines (flags 0xc40000) has them cleared and its map drawn
// again; and the mouse cursor is shown again after each window.
static void clear_map_cursors(void) {
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (*mw_word(mw, MAPWIN_CURSOR) || *mw_word(mw, MAPWIN_CURSOR_SHAPE) != IDC_ARROW) {
            ((win_int_fn)game_at(0x5ec7c0))(mw_win(mw), IDC_ARROW);
            *mw_word(mw, MAPWIN_CURSOR_SHAPE) = IDC_ARROW;
            *mw_word(mw, MAPWIN_CURSOR) = 0;
        }
        int32_t *flags = mw_word(map_win(i), MAPWIN_FLAGS);
        if (*flags & 0xc40000) {
            *flags &= ~0xc40000;
            draw_map(map_win(i));
        }
        cursor_refresh();
    }
}

// cursor_on (0x510400): the map cursor of kind `type` on the map windows (the pick's kind is not kept).
static void UI_THIS console_cursor_on(struct game_console *c, int type) {
    (void)c;
    set_map_cursors(type);
}

// cursor_on_2 (0x510490): a pick begins: its kind and range (or -1) kept, and its map cursor on the map windows.
static void UI_THIS console_cursor_on_2(struct game_console *c, int type, int range) {
    c->cursor_range = range;
    c->cursor_type = type;
    set_map_cursors(type);
}

// cursor_off (0x510520): the pick ended, the map windows' cursors back to the arrow.
static void UI_THIS console_cursor_off(struct game_console *c) {
    c->cursor_type = 0;
    clear_map_cursors();
}

// selected (0x5107e0): as cursor_off, when a pick is on; answers the pick's kind (0 for none).
static int UI_THIS console_selected(struct game_console *c) {
    int type = c->cursor_type;
    if (!type) return 0;
    c->cursor_type = 0;
    clear_map_cursors();
    return type;
}

// selecting (0x5105c0): the mouse over the square (x, y) during a pick. With no pick answers 0, with a plain look (kind 1) 1.
// Otherwise the map cursor shows the pick's own kind, or the out-of-range cursor when the square is further from the selected
// unit than the pick's range (when it has one), or, for a patrol (kind 8), when valid_patrol refuses the square. Answers 1.
static int UI_THIS console_selecting(struct game_console *c, int x, int y) {
    int type = c->cursor_type;
    if (type == 1) return 1;
    if (!type) return 0;
    if (c->cursor_range >= 0) {
        const struct veh *v = &game_vehs[c->veh];
        struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
        if (console_distance(x - v->x, y - v->y, &m) > c->cursor_range) {
            set_map_cursors(CURSOR_OUT_OF_RANGE);
            return 1;
        }
    }
    if (c->cursor_type == 8 && !((int (*)(int, int, int))game_at(0x4cd6a0))(c->veh, x, y)) {
        set_map_cursors(CURSOR_OUT_OF_RANGE);
        return 1;
    }
    set_map_cursors(c->cursor_type);
    return 1;
}

// ---- Selecting the unit ------------------------------------------------------------------------------------------

enum { NET_GAME = 0x93f660 };

static int call_veh_ready(int veh) { return ((int_ret_fn)game_at(0x5c1b70))(veh); }
static int call_veh_selectable(int veh) { return ((int_ret_fn)game_at(0x5c1a20))(veh); }
static void ambience_veh(int veh) { ((int_fn)game_at(0x446d10))(veh); }
static int not_my_turn(void) { return ((int (*)(void))game_at(0x52dc70))(); }

static int console_ready_search(struct game_console *c, int veh);
static int UI_THIS console_focus(struct game_console *c, int x, int y, int faction);

// ready_search (0x510ce0): the player's unit to give orders to next, or -1. The search is from the unit `veh` if it is the
// player's (else from the map cursor, `veh` then counting as -1): the nearest ready unit (veh_ready) not waiting (state bit 2), by
// console_base_rank; of two as near the earlier, unless the later is the selected unit. A network game searches first only among
// units on an order or automated (state 0x200 or 0x4000, or 0x1000200), and before that takes the unit kept ready (0x23be0,
// then cleared) if it is still the player's and ready. When a pass finds none, every unit's waiting bit is cleared (but the
// selected unit's, on the first pass, when the search is from a unit) and the search is made again, three passes in all.
// 0x23d24 tells whether the find was the network's first pass.
static int UI_THIS console_ready_search_entry(struct game_console *c, int veh) { return console_ready_search(c, veh); }
static int console_ready_search(struct game_console *c, int veh) {
    int best = 9999, found = -1, cx, cy;
    int player = console()->player;
    if (veh >= 0 && game_vehs[veh].faction == player) {
        cx = game_vehs[veh].x;
        cy = game_vehs[veh].y;
    } else {
        veh = -1;
        cx = cursor_x(console());
        cy = cursor_y(console());
    }
    struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
    int pass = *word_at(NET_GAME) ? -1 : 0;
    for (; pass < 3; pass++) {
        int total = *word_at(VEH_TOTAL);
        if (*word_at(NET_GAME) && pass == 0 && c->ready_veh >= 0 && c->ready_veh < total
            && game_vehs[c->ready_veh].faction == console()->player && call_veh_ready(c->ready_veh)) {
            found = c->ready_veh;
            c->ready_veh = -1;
            break;
        }
        for (int i = 0; i < *word_at(VEH_TOTAL); i++) {
            if (!call_veh_ready(i)) continue;
            uint32_t st = game_vehs[i].state;
            if (pass < 0 && !(st & 0x200) && (st & 0x1000200) != 0x1000200 && !(st & 0x4000) && !game_vehs[i].order) continue;
            if (game_vehs[i].state & 2) continue;
            int rank = console_base_rank(cx - game_vehs[i].x, cy - game_vehs[i].y, &m);
            if (rank < best) {
                best = rank;
                found = i;
            } else if (rank == best && i == c->veh) {
                found = i;
            }
        }
        if (found >= 0) break;
        if (pass >= 0) {
            int n = *word_at(VEH_TOTAL);
            for (int i = 0; i < n; i++)
                if (pass || i != c->veh || veh < 0) game_vehs[i].state &= ~2u;
        }
    }
    c->word_23d24 = *word_at(NET_GAME) && pass < 0;
    return found;
}

// Whether the square (x, y) is far enough inside the Console's view that the map need not move to show a unit there: three
// squares in from each edge (the columns taken round the map when it wraps). A square of high ground (altitude 4 up) is drawn
// higher, so it needs its altitude in more rows from the top.
static int in_view(struct game_console *c, int x, int y) {
    uint8_t *mw = (uint8_t *)c;
    int w = *game_map_width;
    if (y >= 0 && y < *game_map_height && x >= 0 && x < w) {
        uint8_t climate = (*game_map)[(*word_at(0x68faf0) * y + (x >> 1))].climate;
        if ((climate & 0xe0) > 0x60 && y - (climate >> 5) + 3 < *mw_word(mw, 0x1dda8) + 3) return 0;
    }
    int top = *mw_word(mw, 0x1dda8);
    if (y < top + 3) return 0;
    if (y >= *mw_word(mw, 0x1ddd8) + *mw_word(mw, 0x1ddd0) + top - 3) return 0;
    int left = *mw_word(mw, 0x1dda4);
    if (!(*(uint8_t *)game_at(0x94988c) & 1)) {
        if (x < left + 3) x += w;
        if (x >= *mw_word(mw, 0x1ddd4) + *mw_word(mw, 0x1ddcc) + left - 3) x -= w;
    }
    if (x < left + 3) return 0;
    return x < *mw_word(mw, 0x1ddd4) + *mw_word(mw, 0x1ddcc) + left - 3;
}

// ready (0x510f50): the next unit made the selected one (ready_search from the selected unit, or from the cursor when 0x23d18 says
// so). In unit mode, a unit not on an order (or on one from 0x18 up, the moves to a place) gets the cursor, the panels and the
// caption, and the map moves to it (focus; or, if focus did not move it and the unit is near the edge of the view, the view is
// centred on it), unless the preference 0x80000 keeps the view for a unit on an order; then the menu bar is updated, the input
// flushed and the unit's count of tries cleared. Then a unit of the player's in a base with an autoforward route for its kind of
// unit (and not on an order) is sent there (order 0x18), and one just built (flag 0x1000) plays its sound (by its kind and arms).
// Its ambient sound is played and the input flushed.
static void UI_THIS console_ready(struct game_console *c) {
    c->view_a = 0;
    draw_cursor_all();
    int v = console_ready_search(c, c->word_23d18 ? -1 : c->veh);
    c->veh = v;
    c->word_23d18 = 0;
    if (v < 0 || !console()->veh_mode) return;
    struct veh *u = &game_vehs[v];
    if (!u->order || (int8_t)u->order >= 0x18) {
        int x = u->x, y = u->y;
        c->view_a = 0;
        survey_off(c);
        draw_cursor();
        console_cursor_next(c, x, y);
        info_change(0);
        status_redraw();
        main_caption();
        u = &game_vehs[c->veh];
        int keep = (*word_at(GAME_MORE_PREFS) & 0x80000)
            && (u->order || (u->state & 0x200) || (u->state & 0x1000200) == 0x1000200);
        if (!keep && !console_focus(c, u->x, u->y, u->faction)) {
            u = &game_vehs[c->veh];
            if (!in_view(c, u->x, u->y)) ((mw_center_fn)game_at(0x46b1f0))((uint8_t *)c, u->x, u->y, 1);
        }
        call_menu_update(c, c->veh);
        game_flush_input();
        game_vehs[c->veh].iter_count = 0;
    }
    u = &game_vehs[c->veh];
    int base = game_base_at(u->x, u->y);
    u = &game_vehs[c->veh];
    if (!u->order && !(u->state & 0x200) && (u->state & 0x1000200) != 0x1000200 && !(u->state & 0x4000) && base >= 0) {
        int triad = game_chassis[game_protos[u->proto].chassis].triad;
        int16_t dest = *(int16_t *)((uint8_t *)&game_bases[base] + 0x110 + 2 * triad);
        if (dest >= 0 && dest != base) {
            u->order = 0x18;
            game_vehs[c->veh].waypoint_x[0] = (int16_t)game_bases[dest].x;
            game_vehs[c->veh].waypoint_y0 = (int16_t)game_bases[dest].y;
        }
    }
    u = &game_vehs[c->veh];
    if (u->faction == console()->player && (u->flags & 0x1000) && !u->order && !(u->state & 0x200)) {
        u->flags &= ~0x1000;
        u = &game_vehs[c->veh];
        const struct unit_proto *p = &game_protos[u->proto];
        int chassis = p->chassis, armed = game_weapons[p->weapon].offense != 0, sound;
        switch (game_chassis[chassis].triad) {
        case 0: sound = !chassis && armed ? 0x40 : armed ? 0x41 : 0x42; break;
        case 1: sound = armed ? 0x45 : 0x46; break;
        case 2: sound = !game_chassis[chassis].range ? 0x43 : game_chassis[chassis].range == 1 ? 0x44 : 0x47; break;
        default: sound = -1; break;
        }
        if (sound >= 0) game_fx_play_loc(game_at(0x749cf8), sound, u->x, u->y);
    }
    ambience_veh(c->veh);
    game_flush_input();
}

// set_move (0x511520): unit mode for the selected unit. A network game does nothing while another player moves (0x93a938,
// 0x93e944, and either not_my_turn in a simultaneous game or the faction's bit of 0x93e8ec, or 0x93e8e0). Out of unit mode, or
// with `force`, unit mode begins (the cursors drawn again around it, the turn's state word cleared). A unit that cannot be
// selected gives way to the next (ready); else its ambient sound plays. The unit then, if it can be selected, is seen around
// (spot_all, at the start of its move in a single player game) and gets the cursor; at the start of unit mode also the panels, the
// caption, the map's focus and the menu bar. With no unit, unit mode ends (sound 30, as set_view) and the status window and the
// map go to the cursor.
static void UI_THIS console_set_move(struct game_console *c, int force) {
    int began = 0;
    if (*word_at(NET_GAME)) {
        if (*word_at(FOCUS_ANYWAY) || *word_at(0x93e944)) return;
        if (*word_at(0x9a681c) & 0x10) {
            if (not_my_turn()) return;
        } else if ((*word_at(0x93e8ec) & (1 << c->player)) || *word_at(0x93e8e0)) {
            return;
        }
    }
    if (!console()->veh_mode || force) {
        c->veh_mode = 0;
        c->view_a = 0;
        c->view_b = 1;
        began = 1;
        survey_off(c);
        draw_cursor_all();
        c->veh_mode = 1;
        c->turn_state = 0;
    }
    if (!call_veh_selectable(c->veh)) {
        console_ready(c);
        began = 0;
    } else {
        ambience_veh(c->veh);
    }
    if (c->veh >= 0 && call_veh_selectable(c->veh)) {
        if (!game_vehs[c->veh].moves_spent && !*word_at(NET_GAME)) ((void (*)(int, int))game_at(0x5b6260))(c->veh, 0);
        int x = game_vehs[c->veh].x, y = game_vehs[c->veh].y;
        c->view_a = 0;
        survey_off(c);
        draw_cursor();
        console_cursor_next(c, x, y);
        if (began) {
            info_change(0);
            status_redraw();
            main_caption();
            console_focus(c, cursor_x(console()), cursor_y(console()), game_vehs[c->veh].faction);
            call_menu_update(c, c->veh);
        }
        c->moved = 1;
        return;
    }
    c->turn_state = 0;
    if (console()->veh_mode) {
        game_ambience(0x1e);
        c->veh_mode = 0;
        c->view_a = 1;
        c->view_b = 1;
        survey_off(c);
        draw_cursor_all();
        info_change(0);
        status_redraw();
        main_caption();
        call_menu_update(c, c->veh);
    }
    status_set_loc(cursor_x(console()), cursor_y(console()));
    console_focus(c, cursor_x(console()), cursor_y(console()), c->player);
}

// move_cursor (0x5148b0): the map cursor one square in direction `dir` (the game's tables of steps), if that is on the map
// (round it when it wraps): the cursor drawn there, the status window drawn again, both view words set, the cursor drawn again,
// and the main map's focus there.
static void UI_THIS console_move_cursor(struct game_console *c, int dir) {
    struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
    int x, y;
    if (!console_step(cursor_x(console()), cursor_y(console()), word_at(0x66ef50)[dir], word_at(0x66ef74)[dir], &m, &x, &y)) return;
    c->view_a = 0;
    survey_off(c);
    draw_cursor();
    console_cursor_next(c, x, y);
    status_redraw();
    c->view_a = 1;
    c->view_b = 1;
    draw_cursor();
    map_focus(console_map(), x, y);
}

// ---- Small unit orders ------------------------------------------------------------------------------------------

enum { NET_DAEMON = 0x93cd90 };

typedef int(UI_THIS *this_fn)(void *self);

// skip (0x4d0450, Space): a unit that is ready, on the player's own turn, is sent to the network daemon's "order" with no
// direction (its turn skipped the way a network game would have it); otherwise the turn's state word is cleared.
static void UI_THIS console_skip(struct game_console *c, int veh) {
    if (((int_ret_fn)game_at(0x5c1b70))(veh)) {
        int r = ((int (*)(void))game_at(0x52dc70))();
        if (!r) {
            game_net_order_veh(game_at(NET_DAEMON), veh, -1, r);
            return;
        }
    }
    c->turn_state = 0;
}

// wait (0x4d04a0, W): the unit marked as waiting (its state's bit 2), the "keep this unit" word cleared, the next unit made
// ready (ready, 0x510f50), and the turn's state word cleared.
static void UI_THIS console_wait(struct game_console *c, int veh) {
    c->word_23d18 = 0;
    game_vehs[veh].state |= 2;
    ((this_fn)game_at(0x510f50))(c);
    c->turn_state = 0;
}

// The unit's square: a base of some faction is there (a base's square has the base bit and an owner 0 to 7).
static int veh_in_base(const struct map_tile *sq) {
    int owner = sq->owner_site & 0xf;
    return (sq->bits & MAP_BASE) && owner < 8 && owner >= 0;
}
static struct map_tile *veh_square(int veh) {
    return &(*game_map)[*word_at(0x68faf0) * game_vehs[veh].y + (game_vehs[veh].x >> 1)];
}
static int veh_triad(int veh) { return game_chassis[game_protos[game_vehs[veh].proto].chassis].triad; }
// The network daemon's lock on a unit (0 when it is taken), and its release.
static int lock_veh(int *veh) { return game_net_lock_veh(game_at(NET_DAEMON), veh, 0, -1, -1, 0); }
static void unlock_veh(void) { game_net_unlock_veh(game_at(NET_DAEMON)); }
// A network message (NetMsg_pop on the game's message object) shown for `ms` milliseconds.
static void netmsg_for(uint32_t label, int ms) { game_netmsg_pop(game_at(0x805338), (char *)game_at(label), ms, 0, NULL); }

// hold (0x4d24c0, h with `turns` 0, H with 10; its `this` is not used): the unit put on hold (order 2) for `turns` turns, once the
// network daemon lets go of it. A land unit at sea may hold only in a base; an air unit with a range only in a base or at an
// airbase (0x40000). The unit is then synchronised, the base screen told, its square drawn again, and a supply unit (plan 12) in a
// base of its own faction is sent on (the network's order with no direction).
static void UI_THIS console_hold(struct game_console *c, int veh, int turns) {
    (void)c;
    if (lock_veh(&veh)) return;
    struct map_tile *sq = veh_square(veh);
    int x = game_vehs[veh].x, y = game_vehs[veh].y;
    int triad = veh_triad(veh);
    if ((sq->climate & 0xe0) < 0x60 && triad == 0 && !veh_in_base(sq)) {
        unlock_veh();
        return;
    }
    const struct rules_chassis *ch = &game_chassis[game_protos[game_vehs[veh].proto].chassis];
    if (ch->triad == 2 && ch->range && !veh_in_base(sq) && !(sq->bits & 0x40000)) {
        unlock_veh();
        return;
    }
    game_vehs[veh].order_turns = (int16_t)(turns);
    game_vehs[veh].order = 2;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
    game_base_win_check_veh(game_at(BASEWIN), veh);
    game_draw_tile(x, y, 1);
    if (game_protos[game_vehs[veh].proto].plan != 12) return;
    sq = &(*game_map)[*word_at(0x68faf0) * y + (x >> 1)];
    int owner = (sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8 ? sq->owner_site & 0xf : -1;
    if (owner == game_vehs[veh].faction) game_net_order_veh(game_at(NET_DAEMON), veh, -1, 0);
}

// sentry (0x4d2220, l): the unit on sentry (veh_sleep) for `turns` turns (0 for no end). An air unit out of a base and off an
// airbase is asked about first (stack_check: unless something carries it, popp; a no leaves it as it is). A land unit out of a
// base and off an airbase whose stack has an air unit of plan 7 is asked about too, in the words for the player's kind of faction
// (its rule flag 0x80). Then the unit is synchronised, the turn's state word cleared and its square drawn again.
static void UI_THIS console_sentry(struct game_console *c, int veh, int turns) {
    if (veh_triad(veh) == 2) {
        struct map_tile *sq = veh_square(veh);
        if (!veh_in_base(sq) && !(sq->bits & 0x40000) && !game_stack_check(veh, 6, 0x80, -1, -1)) return;
    }
    if (veh_triad(veh) == 0) {
        struct map_tile *sq = veh_square(veh);
        if (!veh_in_base(sq) && !(sq->bits & 0x40000) && veh >= 0) {
            int top = veh;
            while (game_vehs[top].prev_in_stack >= 0) top = game_vehs[top].prev_in_stack;
            for (int v = top; v >= 0; v = game_vehs[v].next_in_stack) {
                const struct unit_proto *p = &game_protos[game_vehs[v].proto];
                if (game_chassis[p->chassis].triad != 2 || p->plan != 7) continue;
                int alien = ((uint8_t *)&game_faction_defs[c->player])[0x508] & 0x80;
                if (!game_popp(*game_script_file, (char *)game_at(alien ? 0x6887c4 : 0x6887d8), 0,
                               (char *)game_at(alien ? 0x6887b4 : 0x6887cc), 0))
                    return;
                break;
            }
        }
    }
    if (lock_veh(&veh)) return;
    game_veh_sleep(veh);
    if (turns) game_vehs[veh].order_turns = (int16_t)turns;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
    c->turn_state = 0;
    game_draw_tile(game_vehs[veh].x, game_vehs[veh].y, 1);
}

// set_patrol (0x4d7ee0, P): the unit's patrol points cleared and, unless a patrol pick is on already (then it ends:
// cursor_off), every map window that is on (the Console always) shows the patrol orders (flag 0x400000, drawn with them) and the
// pick of the patrol's square begins (cursor_on_2 on the Console by its address: kind 8, no range).
static void UI_THIS console_set_patrol(struct game_console *c, int veh) {
    game_vehs[veh].waypoint_count = 0;
    if (c->cursor_type == 8) {
        console_cursor_off(c);
        return;
    }
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        *mw_word(mw, MAPWIN_FLAGS) |= 0x400000;
        ((mw_int_fn)game_at(0x467970))(map_win(i), 1);
    }
    console_cursor_on_2(console(), 8, -1);
}

// explore (0x4d8f40, /): the unit's order cleared and its state set to explore (0x4000), synchronised through the network
// daemon.
static void UI_THIS console_explore(struct game_console *c, int veh) {
    (void)c;
    if (lock_veh(&veh)) return;
    game_vehs[veh].order = 0;
    game_vehs[veh].state |= 0x4000;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
}

// set_bombing_run (0x4d8cd0, the map's click in the pick that automate's kind 0xa begins, and its right menu; `this` not
// used): an air unit sent on a bombing run against the base on the square, if there is one of a faction its own is at
// war with (vendetta, 0x10); otherwise the message that says no. The run is an automation (state 0x200, the two goal
// bits cleared, the automation byte 10) with the target in the second waypoint, as go_to's mode 0x80 sets it.
static void UI_THIS console_set_bombing_run(struct game_console *c, int veh, int x, int y) {
    (void)c;
    int base = game_base_at(x, y);
    if (base < 0 || !(game_factions[game_vehs[veh].faction].diplo_status[game_bases[base].faction] & 0x10)) {
        netmsg_for(0x688ec0, 5000);
        return;
    }
    if (lock_veh(&veh)) return;
    struct veh *v = &game_vehs[veh];
    v->state = (v->state & ~0x3000000u) | 0x200;
    v->order_auto_type = 10;
    v->waypoint_x[1] = (int16_t)x;
    v->waypoint_y[1] = (int16_t)y;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
}

// set_road_to (0x4d8dc0, the map's click in road_to's pick, kind 2 with order 0x1b, 3 with 0x1c; `this` not used): the
// former given the order to build a road (or magtube) to the square, which must be on the map, two or more apart by the
// game's measure (the columns the short way round plus the rows, its low bit dropped), and in the former's own region.
// A square at sea gets the message that says so; any other refusal is silent.
static void UI_THIS console_set_road_to(struct game_console *c, int veh, int x, int y, int order) {
    (void)c;
    if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) return;
    struct veh *v = &game_vehs[veh];
    struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
    int span = x - v->x < 0 ? v->x - x : x - v->x;
    if (!m.flat && span > m.half) span = m.width - span;
    int dy = y - v->y < 0 ? v->y - y : y - v->y;
    if (((span + dy) & ~1) < 2) return;
    struct map_tile *to = &(*game_map)[*word_at(0x68faf0) * y + (x >> 1)];
    if ((to->climate & 0xe0) < 0x60) {
        netmsg_for(0x688ec8, 5000);
        return;
    }
    if (to->region != veh_square(veh)->region) return;
    if (lock_veh(&veh)) return;
    v = &game_vehs[veh];
    v->order = (uint8_t)order;
    v->waypoint_x[0] = (int16_t)x;
    v->waypoint_y[0] = (int16_t)y;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
}

// group (0x4d92d0, from the map's click in a group move, go_to's go-now and assemble): the units of the group take the
// unit's orders. The unit joins the group (state 0x08000000); then every other unit of its faction that is in the group
// (when a group move is on: group_count) or on its square (when not) copies its order, waypoints and patrol point, its
// own goal and explore bits cleared and the unit's automation bits (0x2000200) and the group bit set. A unit whose square
// is in another region than the first waypoint's copies only when it is an air unit, or a sea unit when one of the two
// regions is land and the other sea (a sea unit in a port) and, when both squares are bases, the two bases' ports are
// joined (0x50e160); a land unit, or a unit whose region is of the same kind, keeps its orders. Then on each map window
// that is on (the Console always) the route lines of the player's group units are drawn (dest_line with the window's
// "drawing routes" word set), and the Console's window drawn (its virtual slot 0xfc) after each; the group move is on and
// the map drawn again.
static void UI_THIS console_group(struct game_console *c, int veh) {
    struct veh *v = &game_vehs[veh];
    int x = v->x, y = v->y, faction = v->faction;
    int dest = (*game_map)[*word_at(0x68faf0) * v->waypoint_y[0] + (v->waypoint_x[0] >> 1)].region;
    v->state |= 0x8000000;
    int total = *word_at(VEH_TOTAL);
    for (int i = 0; i < total; i++) {
        struct veh *u = &game_vehs[i];
        if (i == veh || u->faction != faction) continue;
        if (c->group_count) {
            if (!(u->state & 0x8000000)) continue;
        } else if (u->x != x || u->y != y) {
            continue;
        }
        int region = (*game_map)[*word_at(0x68faf0) * u->y + (u->x >> 1)].region;
        if (region != dest) {
            int triad = game_chassis[game_protos[u->proto].chassis].triad;
            if (triad != 2) {
                if ((region < 0x40) == (dest < 0x40) || triad == 0) continue;
                if (triad == 1) {
                    int b1 = game_base_at(v->waypoint_x[0], v->waypoint_y[0]);
                    int b2 = game_base_at(u->x, u->y);
                    if (b1 >= 0 && b2 >= 0 && !((int (*)(int, int))game_at(0x50e160))(b1, b2)) continue;
                }
            }
        }
        u->state &= 0xfcffbdffu;
        u->order = v->order;
        u->waypoint_count = v->waypoint_count;
        u->patrol_point = v->patrol_point;
        for (int k = 0; k < 4; k++) {
            u->waypoint_x[k] = v->waypoint_x[k];
            u->waypoint_y[k] = v->waypoint_y[k];
        }
        u->state |= (v->state & 0x2000200) | 0x8000000;
    }
    typedef void(UI_THIS * dest_line_fn)(uint8_t *, int, int, int, int, int, int, int, int, int, int, int);
    for (int w = 0; w < 8; w++) {
        uint8_t *mw = map_win(w);
        if (!mw || (w && !*mw_word(mw, MAPWIN_ON))) continue;
        *mw_word(mw, 0x1dd84) = 1;
        for (int i = 0; i < *word_at(VEH_TOTAL); i++) {
            struct veh *u = &game_vehs[i];
            if (u->faction != *word_at(0x939284) || !(u->state & 0x8000000)) continue;
            int triad = game_chassis[game_protos[u->proto].chassis].triad;
            ((dest_line_fn)game_at(0x467430))(map_win(w), u->x, u->y, u->waypoint_x[0], u->waypoint_y[0], u->proto, u->faction,
                                              triad, 0, 2, 2, 0);
        }
        UI_VCALL(void(UI_THIS *)(void *), &c->win, 0xfc);
        *mw_word(map_win(w), 0x1dd84) = 0;
    }
    c->group_count = 1;
    draw_map_all();
}

int console_assemble_excludes(int mask, int dist, int order, uint32_t state, int triad, int plan) {
    if ((mask & 1) && dist > 4) return 1;
    if ((mask & 2) && (order == 1 || order == 2)) return 1;
    if ((mask & 4) && ((state & 0x1000200) == 0x1000200 || (state & 0x4200))) return 1;
    if ((mask & 8) && triad == 0) return 1;
    if ((mask & 0x10) && triad == 1) return 1;
    if ((mask & 0x20) && triad == 2) return 1;
    if ((mask & 0x40) && (plan == 0 || plan == 1 || plan == 5 || plan == 6)) return 1;
    if ((mask & 0x80) && (plan == 2 || plan == 4)) return 1;
    if ((mask & 0x100) && plan == 9) return 1;
    if ((mask & 0x200) && plan == 0xb) return 1;
    if ((mask & 0x400) && (plan == 8 || plan == 0xa || plan == 7 || plan == 0xc)) return 1;
    return 0;
}

// assemble (0x4d95f0, the ACTION menu's 0x31a): a group move put together. The popup's twelve check boxes (the word at
// 0x9bc06c) start from the preference (default 7) and say which units to leave out (console_assemble_excludes); a cancel
// leaves everything. Otherwise the group is emptied (clear_group) and begun, and every unit of the player's that passes
// joins it (the last one is remembered). The popup's choice (0x9bc070) then says what the group does: 1, the last unit
// sent to the map cursor (order 0x18, its goal and explore bits cleared) and the group given its orders (group); 2, every
// group unit's orders cleared. The map is drawn again and the boxes kept as the preference (bits 0 to 11 only).
static void UI_THIS console_assemble(struct game_console *c) {
    int pref = game_prefs_get_2((char *)game_at(0x688f0c), 7, 0);
    uint32_t *boxes = (uint32_t *)game_at(0x9bc06c);
    for (int i = 0; i < 12; i++) {
        if (pref & (1 << i)) *boxes |= 1u << i;
        else *boxes &= ~(1u << i);
    }
    if (((int (*)(char *, int, int))game_at(0x5bf3f0))((char *)game_at(0x688f1c), 0x41, 0) < 0) return;
    console_clear_group(c);
    int mask = (int)(*boxes & 0xfff);
    c->group_count = 1;
    int last = -1;
    struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
    for (int i = 0; i < *word_at(VEH_TOTAL); i++) {
        struct veh *u = &game_vehs[i];
        if (u->faction != c->player) continue;
        int dist = 0;
        if (mask & 1) {
            int span = u->x - cursor_x(console());
            span = span < 0 ? -span : span;
            if (!m.flat && span > m.half) span = m.width - span;
            int dy = u->y - cursor_y(console());
            dist = (span + (dy < 0 ? -dy : dy)) & ~1;
        }
        const struct unit_proto *p = &game_protos[u->proto];
        if (console_assemble_excludes(mask, dist, u->order, u->state, game_chassis[p->chassis].triad, p->plan)) continue;
        u->state |= 0x8000000;
        last = i;
    }
    int choice = *word_at(0x9bc070);
    if (choice == 1) {
        if (last < 0) goto done;
        struct veh *u = &game_vehs[last];
        u->order = 0x18;
        u->waypoint_x[0] = (int16_t)cursor_x(console());
        u->waypoint_y[0] = (int16_t)cursor_y(console());
        u->state &= 0xfcffbdffu;
        console_group(c, last);
    }
    if (*word_at(0x9bc070) == 2) {
        for (int i = 0; i < *word_at(VEH_TOTAL); i++) {
            struct veh *u = &game_vehs[i];
            if (u->faction != c->player || !(u->state & 0x8000000)) continue;
            u->order = 0;
            u->state &= 0xfcffbdffu;
        }
    }
done:
    draw_map_all();
    game_prefs_put_2((char *)game_at(0x688f2c), mask, 0);
}

// go_home (0x4d7de0, Shift+G): in a base of its own faction the unit takes the base as its home (the base screen told about its
// old home, if it had one, and the new, and the panels updated: update_data); in another faction's base nothing; out of a base
// it is sent home (action_home). Each change is synchronised through the network daemon.
static void UI_THIS console_go_home(struct game_console *c, int veh) {
    if (lock_veh(&veh)) return;
    int base = game_base_at(game_vehs[veh].x, game_vehs[veh].y);
    if (base < 0) {
        ((void (*)(int, int))game_at(0x4cbaa0))(veh, 0);
        game_synch_veh(veh);
        game_net_await_synch(game_at(NET_DAEMON));
        unlock_veh();
        return;
    }
    if (game_bases[base].faction != game_vehs[veh].faction) {
        unlock_veh();
        return;
    }
    int old = game_vehs[veh].home_base;
    game_vehs[veh].home_base = (int16_t)(base);
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
    if (old >= 0) game_base_win_check_base(game_at(BASEWIN), old);
    game_base_win_check_base(game_at(BASEWIN), base);
    console_update_data(c, 0);
}

// road_to (0x4d7be0, R with 0x1b, Shift+R with 0x1c a magtube): a pick of where to build a road to, for a former (plan 9) on
// land; any other unit gets the network message that says why not (not a former, not a land unit, at sea). A magtube needs its
// tech (0x691940) first, and then nothing happens without it. The pick is kind 3 for a magtube, 2 for a road, with no range
// (cursor_on_2 on the Console by its address).
static void netmsg(uint32_t label) { game_netmsg_pop(game_at(0x805338), (char *)game_at(label), 5000, 0, NULL); }
static void UI_THIS console_road_to(struct game_console *c, int veh, int order) {
    (void)c;
    const struct unit_proto *p = &game_protos[game_vehs[veh].proto];
    if (p->plan != 9) {
        netmsg(0x688e18);
        return;
    }
    if (game_chassis[p->chassis].triad) {
        netmsg(0x688e2c);
        return;
    }
    if ((veh_square(veh)->climate & 0xe0) < 0x60) {
        netmsg(0x688e38);
        return;
    }
    if (order == 0x1c && !has_tech(*word_at(0x691940), game_vehs[veh].faction)) return;
    console_cursor_on_2(console(), order == 0x1c ? 3 : 2, -1);
}

// designate (0x4d7cf0, Ctrl+D; its `this` is not used): the unit's "designated" bit (state 0x80) switched for an armed
// unit (a weapon with offense, as every order that hands the unit over gates on), and a message that says which way it
// went, with the unit's name. Nothing else: the bit is what messages and the score read.
static void UI_THIS console_designate(struct game_console *c, int veh) {
    (void)c;
    if (!game_weapons[game_protos[game_vehs[veh].proto].weapon].offense) return;
    if (lock_veh(&veh)) return;
    game_vehs[veh].state ^= 0x80u;
    game_synch_veh(veh);
    unlock_veh();
    game_parse_says(0, (char *)&game_protos[game_vehs[veh].proto], -1, -1);
    netmsg(game_vehs[veh].state & 0x80 ? 0x688e44 : 0x688e50);
}

// automate (0x4d8a70; A with type 0, the terraform keys with the kind of automation, menu items for the rest; its
// `this` is not used): the unit put on automation of `type`, kept in its order_auto_type byte. A former (plan 9) is
// checked first: kinds 1 and 2 (roads) only for a land former on land, 2 (a magtube network) only with the tech
// (0x691940), 4 and 5 only where no faction's base stands. Kind 0xa instead begins a pick on the map (cursor kind
// 0xb) for an air unit with a weapon — where to automate. Otherwise the unit's destination waypoints are cleared
// (kind 0xb sends it home first, by action_home, when its chassis has a range, keeping the move order's waypoint),
// its order and waypoint count cleared, and its state put on an order (bit 0x200, the two goal bits cleared).
static void UI_THIS console_automate(struct game_console *c, int veh, int type) {
    (void)c;
    const struct unit_proto *p = &game_protos[game_vehs[veh].proto];
    if (p->plan == 9) {
        if (type == 1 || type == 2) {
            if (veh_triad(veh)) return;
            if ((veh_square(veh)->climate & 0xe0) < 0x60) return;
        }
        if (type == 2) {
            if (!has_tech(*word_at(0x691940), game_vehs[veh].faction)) return;
        } else if (type == 4 || type == 5) {
            struct map_tile *sq = veh_square(veh);
            if ((sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8) return;
        }
    }
    if (type == 0xa) {
        if (game_chassis[p->chassis].triad != 2 || !game_weapons[p->weapon].offense) return;
        game_vehs[veh].order = 0;
        console_cursor_on_2(console(), 0xb, -1);
        return;
    }
    if (lock_veh(&veh)) return;
    if (type == 0xb) {
        struct veh *v = &game_vehs[veh];
        v->waypoint_x[1] = v->x;
        v->waypoint_y[1] = v->y;
        if (game_chassis[game_protos[v->proto].chassis].range) {
            ((void (*)(int, int))game_at(0x4cbaa0))(veh, 0);  // action_home
            v = &game_vehs[veh];
            if (v->order == 0x18) {
                v->waypoint_x[1] = v->waypoint_x[0];
                v->waypoint_y[1] = v->waypoint_y0;
            }
        }
        game_vehs[veh].order = 0;
    }
    struct veh *v = &game_vehs[veh];
    v->order_auto_type = (uint8_t)type;
    v->order = 0;
    v->state = (v->state & ~0x03000000u) | 0x200;
    v->waypoint_count = 0;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
}

// convoy (0x4d8fa0, o for a supply unit): in a base the base's supply window opened (game_supply_options, with the
// attack-mode word 0x93e904 set to 3 for it). Out of a base the unit needs a home base and a square a convoy may cross
// (can_convoy: no former in the stack, no base working the square); the message then names the three resources the
// route would carry (counted by resource_yield from the home base, singular or plural) and its base, and the player
// picks what to convoy (X_pop's list, 0x40): the answer goes in the unit's order_auto_type and its order becomes a
// convoy (3).
static void UI_THIS console_convoy(struct game_console *c, int veh) {
    if (lock_veh(&veh)) return;
    struct veh *v = &game_vehs[veh];
    int base = game_base_at(v->x, v->y);

    if (base >= 0) {
        *game_veh_attack_flags = 3;
        game_supply_options(veh, base);
        unlock_veh();
        return;
    }
    if (v->home_base < 0) {
        unlock_veh();
        return;
    }
    if (!can_convoy(v->x, v->y)) {
        netmsg(0x688ed4);
        unlock_veh();
        return;
    }
    for (int i = 0; i < 3; i++) {
        int count = resource_yield(i, c->player, v->home_base, v->x, v->y);
        game_parse_num(0, count);
        game_parse_say(0, (int)(intptr_t) *(char **)(0x946158 + 8 * (size_t)i + (count == 1 ? 0 : 4)), -1, -1);
    }
    game_parse_says(3, game_bases[v->home_base].name, -1, -1);
    int answer = ((int (*)(char *, int, int))game_at(0x5bf3f0))((char *)game_at(0x688ee0), 0x40, 0);
    if (answer >= 0) {
        v = &game_vehs[veh];
        v->order = 3;
        v->order_auto_type = (uint8_t)answer;
        game_synch_veh(veh);
        game_net_await_synch(game_at(NET_DAEMON));
    }
    unlock_veh();
}

// arty (0x4d9170, f; its `this` is not used): an artillery duel begins, for a unit that can artillery (can_arty with
// sea allowed) that is ready on the player's own turn. At sea the unit must be air or in a base. The pick of the
// target square begins (cursor kind 0xa, the artillery range from the rules), and the map window is given the mouse's
// place at once, as a mouse move over it would. At sea only a sea unit (or one in a base) may duel.
static void UI_THIS console_arty(struct game_console *c, int veh) {
    (void)c;
    if (!can_arty(game_vehs[veh].proto, 1)) return;
    if (not_my_turn()) {
        netmsg(0x688ef0);
        return;
    }
    if (!veh_ready(veh)) {
        netmsg(0x688ef8);
        return;
    }
    struct map_tile *sq = veh_square(veh);
    if ((sq->climate & 0xe0) < 0x60 && veh_triad(veh) != 1 && !veh_in_base(sq)) {
        netmsg(0x688f04);
        return;
    }
    console_cursor_on_2(console(), 0xa, *word_at(0x949744));
    int32_t x, y;
    win_get_mouse_pos(&console()->win, &x, &y);
    UI_VCALL(void(UI_THIS *)(void *, int, int), &console()->win, 0x44, x, y);
}

// The parts of disband and its kin shared with the popups: the string built in the game's buffer (0x645470 is the
// CRT's strcat), and the alien rule flag of a faction (its faction_def byte 0x508).
static void cat_text(char *dst, uint32_t src) { ((char *(*)(char *, const char *))game_at(0x645470))(dst, (const char *)game_at(src)); }
static int alien_faction(int faction) { return ((uint8_t *)&game_faction_defs[faction])[0x508] & 0x80; }

// disband (0x4d2ac0, C in unit mode, the right-click menu, the Orders menu): a unit that may not be disbanded
// (flags 0x20; the editor's view-all lets it go anyway) tells the player so. Another faction's unit is only
// disbanded in a network game or the editor. The question names the unit (and the open country when out of a base)
// and its kind by the player's rules (alien or human words for air, sea and land); agreeing (the answer 1) adds the
// unit's cost as minerals to a base it stands in — half its cost times the cost factor, unless its weapon is psi or
// it is the fifteenth design, and only for a design of its own or any basic one... the original adds them for every
// prototype from 0x40 up and for the basic ones whose weapon's offense is not negative — and then the unit is gone
// (game_kill). The answer 2 takes the unit apart without the minerals (action_destruct); 0 leaves it.
static void UI_THIS console_disband(struct game_console *c, int veh) {
    if ((game_vehs[veh].flags & VEH_FLAG_UNK_20) && !(*word_at(0x9a64c0) & 0x40)) {
        netmsg(0x688898);
        return;
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 4, -1, -1, 0)) return;
    struct veh *v = &game_vehs[veh];
    if (v->faction != c->player && !*word_at(NET_GAME) && !(*word_at(0x9a64c0) & 0x80)) {
        unlock_veh();
        return;
    }
    c->turn_state = 0;
    v = &game_vehs[veh];
    int base = game_base_at(v->x, v->y);
    game_parse_says(0, (char *)&game_protos[v->proto], -1, -1);
    *game_str_buffer = 0;
    cat_text(game_str_buffer, 0x6888a4);
    if (base < 0) cat_text(game_str_buffer, 0x6888ac);
    int triad = veh_triad(veh);
    uint32_t label = alien_faction(c->player)
        ? (triad == 2 ? 0x6888b0 : triad == 1 ? 0x6888c0 : 0x6888d0)
        : (triad == 2 ? 0x6888e0 : triad == 1 ? 0x6888ec : 0x6888fc);
    int answer = game_popp(*game_script_file, game_str_buffer, 0, (char *)game_at(label), 0);

    if (!answer) {
        unlock_veh();
        return;
    }
    v = &game_vehs[veh];
    int minerals = answer != 2
        && (v->proto >= 0x40 || (game_weapons[game_protos[v->proto].weapon].offense >= 0 && v->proto != 0xf));
    if (base >= 0 && minerals) {
        struct base *b = &game_bases[base];
        int amount = cost_factor(v->faction, 1, -1) * game_protos[v->proto].cost / 2;
        b->minerals += amount;
        b->minerals_2 = b->minerals;
        b->production_last = b->queue_size;
        game_synch_base(base);
        game_base_win_check_base(game_at(BASEWIN), base);
    }
    if (*word_at(NET_GAME)) {
        game_message_veh(0x2407, veh, answer, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        return;
    }
    if (answer == 2) {
        action_destruct(veh);
        return;
    }
    game_kill(veh);
}

// disband_2 (0x4d2de0, C out of unit mode): the top unit on the square (x, y) disbanded (disband). With none there,
// the editor (the view-all bit 0x40, no network game) may take a whole base apart instead: after the game's own
// step before the deed (0x5abf20) the base is named, the question asked in the words of its faction's rules, and
// agreeing kills the base, redraws the map and the status window, and eliminates its faction.
static void UI_THIS console_disband_2(struct game_console *c, int x, int y) {
    int veh = game_veh_at(x, y);
    if (veh >= 0) {
        console_disband(c, veh);
        return;
    }
    if (!(*word_at(0x9a64c0) & 0x40)) return;
    if (*word_at(NET_GAME)) return;
    ((void (*)(void))game_at(0x5abf20))();
    int base = game_base_at(x, y);
    if (base < 0) return;
    game_parse_says(0, game_bases[base].name, -1, -1);
    int faction = game_bases[base].faction;
    int answer = game_popp(*game_script_file, (char *)game_at(alien_faction(faction) ? 0x688918 : 0x688930), 0,
                           (char *)game_at(alien_faction(faction) ? 0x688908 : 0x688920), 0);
    if (!answer) return;
    game_base_kill(base);
    draw_map_all();
    status_redraw();
    game_eliminate_player(faction, 0);
}

// oblit (0x4d5d30, b for an armed unit that is no colony pod or former): a base of the unit's own faction
// obliterated. Only on the player's own turn, with the unit ready, standing in such a base that holds no secret
// project (is_objective). The question names the base, in the words of the player's rules and with the atrocities
// count (0x949860) picking the angrier form; agreeing (in a network game the message carries it instead) calls the
// game's obliteration.
static void UI_THIS console_oblit(struct game_console *c, int veh) {
    (void)c;
    if (not_my_turn()) {
        netmsg(0x688ccc);
        return;
    }
    if (!veh_ready(veh)) {
        netmsg(0x688cd4);
        return;
    }
    struct veh *v = &game_vehs[veh];
    int base = game_base_at(v->x, v->y);
    if (base < 0) {
        netmsg(0x688ce0);
        return;
    }
    if (game_bases[base].faction != v->faction) {
        netmsg(0x688cec);
        return;
    }
    if (is_objective(base)) {
        netmsg(0x688cfc);
        return;
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 4, -1, -1, 0)) return;
    v = &game_vehs[veh];
    base = game_base_at(v->x, v->y);
    if (base < 0 || game_bases[base].faction != v->faction) return;
    game_parse_says(0, game_bases[base].name, -1, -1);
    int atrocities = *word_at(0x949860);
    uint32_t label = alien_faction(v->faction)
        ? (atrocities ? 0x688d20 : 0x688d28)
        : (atrocities ? 0x688d40 : 0x688d48);
    int answer = game_popp(*game_script_file, (char *)game_at(label), 0,
                           (char *)game_at(alien_faction(v->faction) ? 0x688d10 : 0x688d30), 0);

    if (!answer) {
        unlock_veh();
        return;
    }
    if (game_net_daemon_add_global(game_at(NET_DAEMON))) return;
    if (*word_at(NET_GAME)) {
        game_message_veh(0x2409, veh, base, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        return;
    }
    action_oblit(veh, base);
}

// give_veh (0x4d26a0, Ctrl+Shift+U): the unit handed to the faction whose territory it stands in, once that faction
// is known (the diplomacy word's bits 0x8 met and 0x10 clear; the unit's own faction, or none, or an unknown faction,
// goes on to the checks of the unit itself: a basic design may only be given when its weapon is psi — a negative
// offense — or it is the probe team, the fifteenth design). An air unit may not stand just anywhere (a faction's base
// or an airbase, else the message). The leader of the faction that would take it and the unit are named, and the
// question asked — one form for the psi and probe units, another with the unit's kind for the rest; the answer 2
// leaves the unit where it is (given to no one). A network game sends the message instead of the game's own give, and
// neither path releases the daemon's lock (the original does not either).
static void UI_THIS console_give_veh(struct game_console *c, int veh) {
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 4, -1, -1, 0)) return;
    struct veh *v = &game_vehs[veh];
    int x = v->x, y = v->y, whose = *word_at(0x939284);
    if (v->faction != whose) {
        unlock_veh();
        return;
    }
    int other = game_whose_territory(whose, x, y, 0, 0);
    if (other == c->player || other < 0) goto checks;
    uint32_t diplo = game_factions[c->player].diplo_status[other];
    if (!(diplo & 0x8)) goto checks;
    if (!(diplo & 0x10)) goto leader;
checks:
    if (v->proto >= 0x40) goto refuse;
    if (game_weapons[game_protos[v->proto].weapon].offense >= 0 && v->proto != 0xf) goto refuse;
    other = 0;
leader:;
    int triad = game_chassis[game_protos[game_vehs[veh].proto].chassis].triad;
    if (triad == 2) {
        struct map_tile *sq = &(*game_map)[(*word_at(0x68faf0) * y + (x >> 1))];
        int owner = (sq->bits & 1) ? sq->owner_site & 0xf : 0xf;
        if (!(owner < 8 && owner >= 0) && !(sq->bits & 0x40000)) {
            unlock_veh();
            netmsg(0x6887ec);
            return;
        }
    }
    // the leader of the faction that would take it, then the unit, for the question's words
    uint8_t *fd = (uint8_t *)&game_faction_defs[other];
    *(uint32_t *)game_at(0x9bbfec) = *(uint32_t *)(fd + 0x2fc);
    *(uint32_t *)game_at(0x9bbff0) = *(uint32_t *)(fd + 0x300);
    game_parse_says(0, (char *)(fd + 0x2e4), -1, -1);
    game_parse_says(1, (char *)&game_protos[game_vehs[veh].proto], -1, -1);
    int answer;
    if (game_vehs[veh].proto < 0x40
        && (game_weapons[game_protos[game_vehs[veh].proto].weapon].offense < 0 || game_vehs[veh].proto == 0xf)) {
        // a psi or probe unit
        if (other) {
            answer = game_popp(*game_script_file, (char *)game_at(0x688808), 0, (char *)game_at(0x6887f8), 0);
            if (!answer) {
                unlock_veh();
                return;
            }
            if (answer == 2) other = 0;
        } else {
            answer = game_popp(*game_script_file, (char *)game_at(0x688824), 0, (char *)game_at(0x688814), 0);
            if (!answer) {
                unlock_veh();
                return;
            }
        }
    } else {
        uint32_t label = alien_faction(c->player)
            ? (triad == 2 ? 0x688830 : triad == 1 ? 0x688840 : 0x688850)
            : (triad == 2 ? 0x688868 : triad == 1 ? 0x688874 : 0x688884);
        answer = game_popp(*game_script_file, (char *)game_at(alien_faction(c->player) ? 0x688860 : 0x688890), 0,
                           (char *)game_at(label), 0);
        if (!answer) {
            unlock_veh();
            return;
        }
    }
    if (*word_at(NET_GAME)) {
        game_message_veh(0x2416, veh, other, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        return;
    }
    ((void (*)(int, int))game_at(0x4cede0))(veh, other);
    return;
refuse:
    unlock_veh();
    netmsg(0x6887e0);
}

// ---- new_base -------------------------------------------------------------------------------------------------

// The gender and plural words the next parse_says takes (its own arguments are always -1 here).
static void parse_gender(int32_t gender, int32_t plural) {
    *word_at(0x9bbfec) = gender;
    *word_at(0x9bbff0) = plural;
}
static int sq_ocean(const struct map_tile *sq) { return (sq->climate & 0xe0) < 0x60; }
static struct map_tile *square_at(int x, int y) { return &(*game_map)[*game_map_half_width * y + (x >> 1)]; }

// Whether a faction's base (owner below 8) stands on one of the eight squares round (x, y): the map wraps unless flat.
static int base_next_to(int x, int y) {
    int flat = *game_map_flat & 1, w = *game_map_width;
    for (int i = 0; i < 8; i++) {
        int nx = x + game_radius_near_x[i];
        if (!flat) {
            if (nx < 0) nx += w;
            else if (nx >= w) nx -= w;
        }
        int ny = y + game_radius_near_y[i];
        if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= w) continue;
        struct map_tile *sq = square_at(nx, ny);
        if (!(sq->bits & MAP_BASE)) continue;
        int owner = sq->owner_site & 0xf;
        if (owner < 8 && owner >= 0) return 1;
    }
    return 0;
}

// The checks new_base makes twice, before the name is asked and again once the unit is locked: a colony pod (plan 8)
// on its own medium (a sea pod at sea, a land pod on land), not on fungus above the ocean floor or on a monolith. The
// first failing check's message label, or 0.
static uint32_t pod_refusal(int veh, uint32_t not_pod, uint32_t medium, uint32_t fungus, uint32_t monolith) {
    const struct unit_proto *p = &game_protos[game_vehs[veh].proto];
    if (p->plan != 8) return not_pod;
    struct map_tile *sq = veh_square(veh);
    if (sq_ocean(sq) != (game_chassis[p->chassis].triad == 1)) return medium;
    if ((sq->bits & MAP_FUNGUS) && (sq->climate & 0xe0) >= 0x40) return fungus;
    if (sq->bits & MAP_MONOLITH) return monolith;
    return 0;
}

// Another faction's territory: what its leader says. In a pact the base may not be built (a message); under a treaty
// or in a network game the player is asked (X_pop) and may give up (the answer 0 ends the order); otherwise the
// other faction's leader speaks up (wants_to_speak, with the diplomacy caption word set to 8) and, if the player
// founds the base anyway, says something angry (one of seven, by game_random) and the two are no longer talking
// (diplomacy_ends). Answers 0 when new_base is to end there.
static int territory_check(int faction, int x, int y) {
    int other = game_whose_territory(faction, x, y, 0, 0);
    if (!game_factions[faction].base_count || other < 0 || other == faction) return 1;
    uint32_t diplo = game_factions[faction].diplo_status[other];
    if (diplo & 0x10) return 1;
    struct faction_def *mine = &game_faction_defs[faction], *theirs = &game_faction_defs[other];
    int ocean = sq_ocean(square_at(x, y));
    parse_gender(mine->leader_female, 0);
    game_parse_says(0, mine->leader_title, -1, -1);
    game_parse_says(1, game_get_pact_hood(faction, other), -1, -1);
    parse_gender(theirs->noun_gender, theirs->noun_plural);
    game_parse_says(2, theirs->noun, -1, -1);
    game_parse_says(3, theirs->adjective, -1, -1);
    parse_gender(theirs->leader_female, 0);
    game_parse_says(5, theirs->leader_title, -1, -1);
    parse_gender(theirs->leader_female, 0);
    game_parse_says(6, theirs->leader_name, -1, -1);
    if (diplo & 1) {
        netmsg(ocean ? 0x6883c8 : 0x6883d4);
        return 0;
    }
    if (diplo & 2) return game_x_pop((char *)game_at(ocean ? 0x6883e0 : 0x6883ec), 0) != 0;
    if (*word_at(NET_GAME)) return game_x_pop((char *)game_at(ocean ? 0x6883f8 : 0x688404), 0) != 0;
    *game_diplo_caption_off = 8;
    wants_to_speak(faction, other);
    game_parse_says(0, theirs->adjective, -1, -1);
    parse_gender(mine->leader_female, 0);
    game_parse_says(1, mine->leader_title, -1, -1);
    parse_gender(mine->leader_female, 0);
    game_parse_says(2, mine->leader_name, -1, -1);
    game_parse_says(3, mine->adj_insult_faction, -1, -1);
    if (!game_x_pops((char *)game_at(ocean ? 0x688410 : 0x688424), game_faction_portraits[other], 0)) {
        game_diplomacy_ends(faction, other);
        return 0;
    }
    *game_str_buffer = 0;
    parse_gender(mine->leader_female, 0);
    game_parse_says(0, mine->leader_title, -1, -1);
    parse_gender(mine->leader_female, 0);
    game_parse_says(1, mine->leader_name, -1, -1);
    game_parse_says(2, mine->adj_insult_faction, -1, -1);
    game_parse_says(3, mine->adj_leader, -1, -1);
    game_parse_says(4, game_get_phrase(other, 0xd), -1, -1);
    game_parse_says(5, game_get_noun_phrase(faction, 0xa), -1, -1);
    cat_text(game_str_buffer, 0x688438);
    char num[16];
    snprintf(num, sizeof(num), "%d", game_random(0, 7));
    strcat(game_str_buffer, num);
    game_x_pops(game_str_buffer, game_faction_portraits[other], 0);
    game_diplomacy_ends(faction, other);
    return 1;
}

// The base map's preview of a new base's square (the map drawn again when the preference to show it is on).
static void redraw_if_preview(void) {
    if (*word_at(GAME_MORE_PREFS) & 0x200) draw_map_all();
}

// new_base (0x4cf7c0, b for a colony pod): a base founded where the pod stands, or the pod added to a base already
// there. The pod and its square are checked first (pod_refusal; then rocky land with no base, the player's turn and
// the unit ready), each failure a message. A new base may not be next to another (a message), and in another
// faction's territory its leader has a say (territory_check); then when the faction's base count is a multiple of
// the number psych_check gives, the player is warned that its bases are many (popp; a negative answer ends it). The
// name comes from name_base and, for a new base, is asked of the player (X_pop_ask; the map's home square words
// 0x685478 point at the square meanwhile, -99 after; cancelled, the order ends). The founding sound, then the unit is
// locked and checked again. Joining a base adds one to its population and the pod is gone (killed, or the network
// message in a network game). A new base is built by action_build (or the network message, and the base looked up
// after); the turn's search for a ready unit runs (none left sets the flag word's bit 4), the base is named in the
// founding message (popp, in the words of the player's rules and its medium; a network message in a network game),
// and the base screen opens on it.
static void UI_THIS console_new_base(struct game_console *c, int veh) {
    int x = game_vehs[veh].x, y = game_vehs[veh].y, faction = game_vehs[veh].faction;
    uint32_t refusal = pod_refusal(veh, 0x688360, 0x688370, 0x68837c, 0x68838c);
    if (refusal) {
        netmsg(refusal);
        return;
    }
    int base = game_base_at(x, y);
    struct map_tile *sq = square_at(x, y);
    if ((sq->rocky_lock & 0xc0) > 0x40 && !sq_ocean(sq) && base < 0) {
        netmsg(0x68839c);
        return;
    }
    if (not_my_turn()) {
        netmsg(0x6883a8);
        return;
    }
    if (!veh_ready(veh)) {
        netmsg(0x6883b0);
        return;
    }
    if (base < 0) {
        if (base_next_to(x, y)) {
            netmsg(0x6883bc);
            return;
        }
        if (!territory_check(faction, x, y)) return;
        int content, limit;
        psych_check(faction, &content, &limit);
        int count = game_factions[faction].base_count;
        if (count && count % limit == 0) {
            game_parse_num(0, limit);
            if (game_popp(*game_script_file, (char *)game_at(count == limit ? 0x688450 : 0x68845c), 0x40,
                          (char *)game_at(0x688440), 0) < 0)
                return;
        }
    }
    char name[0x100];
    name[0] = 0;
    name_base(faction, name, 0, sq_ocean(square_at(x, y)));
    if (base < 0) {
        *word_at(0x685478) = x;
        *word_at(0x68547c) = y;
        redraw_if_preview();
        int cancelled = game_x_pop_ask((char *)game_at(0x68846c), 0x17, name, 0, 0);
        *word_at(0x68547c) = -99;
        *word_at(0x685478) = -99;
        if (cancelled) {
            redraw_if_preview();
            return;
        }
        strcpy(name, game_parse_text);
    }
    game_ambience(0xd1);
    if (not_my_turn()) {
        netmsg(0x688474);
        redraw_if_preview();
        return;
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 4, -1, -1, 0)) {
        redraw_if_preview();
        return;
    }
    refusal = pod_refusal(veh, 0x68847c, 0x68848c, 0x688498, 0x6884a8);
    if (!refusal && !veh_ready(veh)) refusal = 0x6884b8;
    if (refusal) {
        unlock_veh();
        netmsg(refusal);
        redraw_if_preview();
        return;
    }
    base = game_base_at(x, y);
    if (base >= 0) {
        game_bases[base].pop_size += 1;
        game_synch_base(base);
        if (*word_at(NET_GAME)) game_message_veh(0x2407, veh, 0, 0);
        else game_kill(veh);
        game_base_win_check_base(game_at(BASEWIN), base);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        return;
    }
    if (base_next_to(x, y)) {
        unlock_veh();
        netmsg(0x6884c4);
        redraw_if_preview();
        return;
    }
    if (*word_at(NET_GAME)) {
        game_log_say5((char *)game_at(0x6884d0), name, veh, faction, 0);
        game_message_base(0x2408, veh, name, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
        base = game_base_at(x, y);
    } else {
        game_log_say((char *)game_at(0x6884ec), 0, 0, 0);
        base = action_build(veh, name);
        if (base < 0) return;
    }
    if (console_ready_search(c, -1) < 0) *word_at(0x9a64c0) |= 4;
    game_parse_says(0, game_bases[base].name, -1, -1);
    game_parse_num(0, *word_at(0x9a64d8));
    if (*word_at(NET_GAME)) {
        netmsg(0x688504);
    } else {
        int ocean = sq_ocean(square_at(x, y));
        if (alien_faction(faction))
            game_popp(*game_script_file, (char *)game_at(0x688530), 0, (char *)game_at(ocean ? 0x688510 : 0x688520), 0);
        else
            game_popp(*game_script_file, (char *)game_at(0x68855c), 0, (char *)game_at(ocean ? 0x68853c : 0x68854c), 0);
    }
    if (!*word_at(NET_GAME)) game_base_win_zoom(game_at(BASEWIN), base, 1);
    console_update_data(console(), 1);
}

// ---- The popup the big orders keep on their stacks ------------------------------------------------------------

// The originals build a Popup (0x5394 bytes) in their frames with its constructor and take it apart, inlined, member by
// member on the way out (councwin.c's popup_end is the same sequence; some exits of the originals call one wrapper,
// 0x406e60, for the four steps in the middle, which does the same).
enum { POPUP_SIZE = 0x5400, POPUP_DIALOGS = 0x21d0 };
static void popup_end(uint8_t *pop) {
    *(uint32_t *)pop = game_va(0x6695c8);
    *(uint32_t *)(pop + 0x444) = game_va(0x6695c0);
    game_popup_close(pop);
    *(uint32_t *)(pop + 0x3230) = game_va(0x669d58);
    *(uint32_t *)(pop + 0x3674) = game_va(0x669d50);
    game_scroll_close(pop + 0x3230);
    game_flat_button_dtor(pop + 0x4828);
    game_flat_button_dtor(pop + 0x3cdc);
    game_graphic_win_dtor(pop + 0x3230);
    game_base_pop_dtor(pop);
}

// destroy (0x4d52a0, d; the right-click menu): a terrain improvement under the unit taken away. Only on the player's own
// turn with the unit ready (asked before and after the unit is locked), for an armed unit or a former (weapon mode 9),
// not in a faction's base, and an air unit anywhere but a land or sea unit only on its own medium. The popup lists the
// square's improvements by their names for land or sea (the terraform rules) but for item 11, item 10, item 5 when the
// square has bit 8 and item 0 when it has bit 0x80000; with
// none the message, with one it is taken (as the item 0, the original's quirk: the bit is not passed), with more the
// player picks (Escape ends it). Another faction's territory may cost a treaty (break_treaty; called off, the order
// ends; without a pact the double-cross, or its network messages). The turn's state word is cleared and the deed is
// done (action_destroy, or the network message).
static void UI_THIS console_destroy(struct game_console *c, int veh) {
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    if (not_my_turn()) {
        netmsg(0x688c68);
        popup_end(pop);
        return;
    }
    if (!veh_ready(veh)) {
        netmsg(0x688c70);
        popup_end(pop);
        return;
    }
    if (lock_veh(&veh)) {
        popup_end(pop);
        return;
    }
    if (not_my_turn()) {
        netmsg(0x688c7c);
        unlock_veh();
        popup_end(pop);
        return;
    }
    if (!veh_ready(veh)) {
        netmsg(0x688c84);
        unlock_veh();
        popup_end(pop);
        return;
    }
    struct veh *v = &game_vehs[veh];
    int x = v->x, y = v->y, faction = v->faction;
    struct map_tile *sq = square_at(x, y);
    int ocean = sq_ocean(sq);
    const struct unit_proto *p = &game_protos[v->proto];
    const struct rules_weapon *w = &game_weapons[p->weapon];
    if (!w->offense && w->mode != 9) {
        netmsg(0x688c90);
        unlock_veh();
        popup_end(pop);
        return;
    }
    if ((sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8) {
        unlock_veh();
        netmsg(0x688c9c);
        popup_end(pop);
        return;
    }
    int triad = game_chassis[p->chassis].triad;
    if (triad != 2 && (triad == 1) != ocean) {
        unlock_veh();
        netmsg(0x688ca4);
        popup_end(pop);
        return;
    }
    uint32_t bits = sq->bits;
    game_popup_start(pop, (char *)game_at(0x9b8aa8), (char *)game_at(triad == 2 ? 0x688cb0 : 0x688cbc), -1, 0, 0x40, 0);
    int count = 0;
    for (int i = 0; i < TERRAFORM_COUNT; i++) {
        uint32_t bit = game_terraform[i].bit;
        if (!console_destroy_lists(i, bits, bit)) continue;
        char *name = ocean ? game_terraform[i].name_sea : game_terraform[i].name;
        game_dialogs_item(pop + POPUP_DIALOGS, game_strings_get(game_at(GAME_STRINGS), name), (int)bit);
        count++;
    }
    if (!count) {
        unlock_veh();
        netmsg(0x688cc4);
        popup_end(pop);
        return;
    }
    int item = 0;
    if (count >= 2) {
        item = game_base_pop_exec_3(pop, 0, 0);
        if (item == -1) {
            unlock_veh();
            popup_end(pop);
            return;
        }
    }
    int other = game_whose_territory(faction, x, y, 0, 0);
    if (other >= 0 && other != faction) {
        if (game_break_treaty(faction, other, 7)) {
            unlock_veh();
            popup_end(pop);
            return;
        }
        if (!(game_factions[faction].diplo_status[other] & 0x10)) {
            if (*word_at(NET_GAME)) {
                game_message_data(0x2440, 0, faction, other, -1, 0);
                game_net_await_exec(game_at(NET_DAEMON), 0);
                game_message_data(0x2214, 0, 0, 0, 0, 0);
            } else {
                game_double_cross(faction, other, -1);
            }
        }
    }
    c->turn_state = 0;
    if (*word_at(NET_GAME)) {
        game_message_veh(0x2406, veh, item, 0);
        game_net_await_exec(game_at(NET_DAEMON), 1);
    } else {
        action_destroy(veh, item, -1, -1);
    }
    popup_end(pop);
}

// use_ability (0x4d7f60, i): a missile's payload set off or a drop pod's drop begun. Only on the player's own turn. A
// missile of plan 13 (tectonic) or 14 (fungal) on a missile chassis: not over a faction's base, a tectonic one not at
// sea; each square it will touch (the tectonic one's count by the altitude, from the table 0x66f8b8 above altitude 3;
// the fungal one's nine) that is another faction's territory under a pact, treaty or truce may cost the treaty
// (break_treaty; called off, the order ends; else the double-cross or its network message), each such square locking
// the unit once more (the original never unlocks those); then the unit is locked and the payload goes off
// (action_tectonic, action_fungal, or the network messages). A unit with the drop pod ability (0x10) must not have
// moved and be ready; the original's menu of the unit's abilities is asked only when the ability bits it counts hold
// more than one, and it counts the drop pod's bit alone, so it never shows (written here as it is). The drop needs an
// own base or an airbase under the unit, not one dropped this turn (state bit 0x20) and no moves spent (each refusal a
// popup), and begins the pick of where (cursor kind 4, the drop range).
static void UI_THIS console_use_ability(struct game_console *c, int veh) {
    (void)c;
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    int x = game_vehs[veh].x, y = game_vehs[veh].y, faction = game_vehs[veh].faction;
    if (not_my_turn()) {
        netmsg(0x688e60);
        popup_end(pop);
        return;
    }
    const struct unit_proto *p = &game_protos[game_vehs[veh].proto];
    uint32_t drop = p->abilities & 0x10;
    int missile = game_chassis[p->chassis].missile && (p->plan == 0xd || p->plan == 0xe);
    if (!missile) {
        if (!drop) {
            netmsg(0x688e68);
            popup_end(pop);
            return;
        }
        if (game_vehs[veh].moves_spent || !veh_ready(veh)) {
            netmsg(0x688e74);
            popup_end(pop);
            return;
        }
        uint32_t ability = drop;
        if (game_bit_count(drop) > 1) {
            game_base_pop_init(pop, 0x40, 0);
            for (int i = 0; i < 29; i++) {
                uint32_t bit = 1u << i;
                if (game_has_abil(game_vehs[veh].proto, bit))
                    game_dialogs_item(pop + POPUP_DIALOGS, game_strings_get(game_at(GAME_STRINGS), game_abilities[i].name), (int)bit);
            }
            int picked = game_base_pop_exec_3(pop, 0, 0);
            if (picked < 0) {
                popup_end(pop);
                return;
            }
            ability = (uint32_t)picked;
        }
        if (ability & 0x10) {
            struct map_tile *sq = square_at(x, y);
            int own_base = (sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8;
            uint32_t refusal = 0;
            if (!own_base && !(sq->bits & 0x40000)) refusal = 0x688e9c;
            else if (game_vehs[veh].state & 0x20) refusal = 0x688ea8;
            else if (game_vehs[veh].moves_spent) refusal = 0x688eb4;
            if (refusal) {
                game_x_pop((char *)game_at(refusal), 0);
                popup_end(pop);
                return;
            }
        }
        if (ability == 0x10) console_cursor_on_2(console(), 4, drop_range(faction));
        popup_end(pop);
        return;
    }
    struct map_tile *sq = square_at(x, y);
    if ((sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8) {
        netmsg(0x688e80);
        popup_end(pop);
        return;
    }
    int count;
    if (p->plan == 0xd) {
        if (sq_ocean(sq)) {
            netmsg(0x688e8c);
            popup_end(pop);
            return;
        }
        count = console_tectonic_count(sq->climate, word_at(0x66f8b8));
    } else {
        count = 9;
    }
    int w = *game_map_width;
    for (int i = 0; i < count; i++) {
        int nx = x + game_radius_x[i];
        if (!(*game_map_flat & 1)) {
            if (nx < 0) nx += w;
            else if (nx >= w) nx -= w;
        }
        int ny = y + game_radius_y[i];
        if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= w) continue;
        int other = game_whose_territory(faction, nx, ny, 0, 0);
        if (other < 0 || other == faction || !(game_factions[faction].diplo_status[other] & 7)) continue;
        if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 2, -1, -1, 0)) {
            popup_end(pop);
            return;
        }
        if (game_break_treaty(faction, other, 7)) {
            unlock_veh();
            popup_end(pop);
            return;
        }
        if (*word_at(NET_GAME)) {
            game_message_data(0x2440, 0, faction, other, -1, 0);
            game_net_await_exec(game_at(NET_DAEMON), 1);
        } else {
            game_double_cross(faction, other, -1);
        }
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 2, -1, -1, 0)) {
        popup_end(pop);
        return;
    }
    int plan = game_protos[game_vehs[veh].proto].plan;
    if (plan == 0xd) {
        if (*word_at(NET_GAME)) {
            game_message_veh(0x2417, veh, x, y);
            game_net_await_exec(game_at(NET_DAEMON), 1);
        } else {
            action_tectonic(veh, x, y);
        }
    } else if (plan == 0xe) {
        if (*word_at(NET_GAME)) {
            game_message_veh(0x2418, veh, x, y);
            game_net_await_exec(game_at(NET_DAEMON), 1);
        } else {
            action_fungal(veh, x, y);
        }
    }
    popup_end(pop);
}

// ---- terraform ----------------------------------------------------------------------------------------------------

// The terraform rules' table as the original walks it: by item and medium (preq_tech then preq_tech_sea, name then
// name_sea, as int words), and past its nineteen items where the original's loop of twenty does.
static int32_t *terraform_word(int item, int field) { return (int32_t *)game_at(0x691878 + 0x20 * (uint32_t)item + 4 * (uint32_t)field); }
static int terraform_preq(int item, int sea) { return terraform_word(item, 2 + sea)[0]; }
static uint32_t terraform_bit(int item) { return (uint32_t)terraform_word(item, 4)[0]; }
static void say_name(int slot, int item, int sea) { game_parse_say(slot, terraform_word(item, sea)[0], -1, -1); }

// A message naming the tech an improvement needs (say_tech into the game's string buffer), or the one with no tech
// when the tech is disabled (negative).
static void tech_refusal(int tech, uint32_t none, uint32_t named) {
    if (tech < 0) {
        netmsg(none);
        return;
    }
    *game_str_buffer = 0;
    game_say_tech(game_str_buffer, tech, 0);
    game_parse_says(0, game_str_buffer, -1, -1);
    netmsg(named);
}

// The refunds of raise and lower land's energy when the order is called off after it was paid.
static void refund(struct game_console *c, int cost) {
    if (!cost) return;
    game_factions[c->player].energy_credits += cost;
    game_synch_energy(c->player);
    console_update_data(c, 0);
}

// terraform (0x4d3470; the former's keys and Orders menu items, with the improvement `item`): a former (plan 9) on its
// own medium told to build an improvement. Some items are turned into others first: a road where there is one into a
// magtube (when the rules have one for the medium), a farm order on fungus above the ocean floor into its removal
// (10), on a land farm into a soil enricher (when there is one). Then the checks, each failure a message (some
// silent): the item exists for the medium (else why not), a soil enricher needs a farm and a magtube a road, the
// faction knows the tech (or a fungus removal by a former with the 0x2000 ability; the message names the tech), not in
// a faction's base, not already there, not on a monolith (but roads and magtubes and item 11), the ocean floor only
// for a faction with the rule (0x100) and tech 0x3e (but raise and lower), a square with bits2 0x2 (and not 0x80000000):
// a message built from two labels unless the item is no farm or forest and the high byte is set, no farm or forest on
// rocky land, and on fungus a road or other improvement needs the fungus techs (0x94977c, 0x949774). Then by item: a
// solar collector needs energy_yield's consent; a thermal borehole not next to another or to one being dug by the
// player's units, nor below a neighbour; an aquifer not next to a river; levelling needs rocks. Raise and lower land
// need the rule bit 0x800000 clear and the altitude in range (lowering at the lowest gives the message and goes on,
// the original's quirk), then cost energy (terraform_cost, asked in a popup whose second line, 0x688ba4, comes only
// when the credits cover it; none when another former of the stack is on it), and each square it changes (the tectonic table by altitude) in
// another faction's territory under a treaty may cost the treaty, as for a missile. Then an improvement that clears
// another the square has is asked about (X_pop with the first such improvement named), and the former's order is
// set (item + 4), synchronised and logged, the unit released (or handed to the network daemon), and the turn's
// state word cleared.
static void UI_THIS console_terraform(struct game_console *c, int veh, int item) {
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    const struct unit_proto *p = &game_protos[game_vehs[veh].proto];
    if (p->plan != 9) {
        netmsg(0x6889f4);
        popup_end(pop);
        return;
    }
    int x = game_vehs[veh].x, y = game_vehs[veh].y, player = c->player;
    struct map_tile *sq = square_at(x, y);
    int alt = sq->climate & 0xe0, ocean = alt < 0x60;
    int triad = game_chassis[p->chassis].triad;
    if (triad != 2 && (triad == 1) != ocean) {
        netmsg(0x688a08);
        popup_end(pop);
        return;
    }
    if (item == 5) {
        if ((sq->bits & MAP_ROAD) && terraform_preq(6, ocean) >= -1) item = 6;
    } else if (item == 0) {
        if ((sq->bits & MAP_FUNGUS) && alt >= 0x40) item = 0xa;
        else if ((sq->bits & MAP_FARM) && alt >= 0x60 && terraform_preq(1, ocean) >= -1) item = 1;
    }
    game_parse_say(6, word_at(0x96c8a8)[3 * item + ocean], -1, -1);
    if (terraform_preq(item, ocean) < -1) {
        netmsg(terraform_preq(item, !ocean) < -1 ? 0x688a14 : ocean ? 0x688a20 : 0x688a2c);
        popup_end(pop);
        return;
    }
    if ((item == 1 && !(sq->bits & MAP_FARM)) || (item == 6 && !(sq->bits & MAP_ROAD))) {
        popup_end(pop);
        return;
    }
    if (!game_terrain_avail(item, ocean, player) && !(item == 0xa && game_has_abil(game_vehs[veh].proto, 0x2000))) {
        *game_str_buffer = 0;
        game_say_tech(game_str_buffer, terraform_preq(item, ocean), 0);
        game_parse_says(0, game_str_buffer, -1, -1);
        netmsg(item == 6 ? 0x688a38 : item == 1 ? 0x688a40 : 0x688a48);
        popup_end(pop);
        return;
    }
    if ((sq->bits & MAP_BASE) && (sq->owner_site & 0xf) < 8) {
        netmsg(0x688a58);
        popup_end(pop);
        return;
    }
    uint32_t bit = terraform_bit(item);
    if (bit && (sq->bits & bit) == bit) {
        say_name(0, item, ocean);
        netmsg(0x688a60);
        popup_end(pop);
        return;
    }
    if ((sq->bits & MAP_MONOLITH) && bit && item != 5 && item != 6 && item != 0xb) {
        netmsg(0x688a70);
        popup_end(pop);
        return;
    }
    if (ocean && alt < 0x40 && item != 0x10 && item != 0x11) {
        uint32_t refusal = 0;
        if (!(game_faction_defs[player].rule_flags & 0x100)) refusal = 0x688a80;
        else if (!has_tech(0x3e, player)) refusal = 0x688a8c;
        if (refusal) {
            netmsg(refusal);
            popup_end(pop);
            return;
        }
    }
    if ((sq->bits2 & 0x80000002) == 2 && ((bit & 0x208000) || !(sq->bits2 & 0xff000000))) {
        *game_str_buffer = 0;
        cat_text(game_str_buffer, 0x688a9c);
        if (!(bit & 0x208000)) cat_text(game_str_buffer, 0x688aac);
        game_netmsg_pop(game_at(0x805338), game_str_buffer, 5000, 0, NULL);
        popup_end(pop);
        return;
    }
    if (!ocean && (sq->rocky_lock & 0xc0) > 0x40 && (bit & 0x208000)) {
        netmsg(0x688ab0);
        popup_end(pop);
        return;
    }
    if ((sq->bits & MAP_FUNGUS) && alt >= 0x40) {
        int tech = -2;
        uint32_t none = 0, named = 0;
        if (bit & MAP_ROAD) tech = *word_at(0x94977c), none = 0x688abc, named = 0x688ac8;
        else if (bit) tech = *word_at(0x949774), none = 0x688ad8, named = 0x688ae4;
        if (none && !has_tech(tech, player)) {
            tech_refusal(tech, none, named);
            popup_end(pop);
            return;
        }
    }
    int flat = *game_map_flat & 1, w = *game_map_width;
    if (item == 3) {
        if (!energy_yield(player, -1, x, y, 1)) {
            netmsg(0x688af4);
            popup_end(pop);
            return;
        }
    } else if (item == 0xe) {
        int own_alt = sq->climate >> 5;
        for (int i = 0; i < 8; i++) {
            int nx = x + game_radius_near_x[i];
            if (!flat) {
                if (nx < 0) nx += w;
                else if (nx >= w) nx -= w;
            }
            int ny = y + game_radius_near_y[i];
            if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= w) continue;
            struct map_tile *n = square_at(nx, ny);
            if ((n->climate & 0xe0) < 0x60) continue;
            uint32_t refusal = 0;
            if (n->bits & MAP_THERMAL_BORE) refusal = 0x688b00;
            for (int v = game_veh_at(nx, ny); !refusal && v >= 0; v = game_vehs[v].next_in_stack)
                if (game_vehs[v].faction == player && game_vehs[v].order == 0x12) refusal = 0x688b10;
            if (!refusal && (square_at(nx, ny)->climate >> 5) < own_alt) refusal = 0x688b20;
            if (refusal) {
                game_x_pop((char *)game_at(refusal), 0);
                popup_end(pop);
                return;
            }
        }
    } else if (item == 0xf) {
        for (int i = 0; i < 8; i++) {
            int nx = x + game_radius_near_x[i];
            if (!flat) {
                if (nx < 0) nx += w;
                else if (nx >= w) nx -= w;
            }
            int ny = y + game_radius_near_y[i];
            if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= w) continue;
            struct map_tile *n = square_at(nx, ny);
            if ((n->climate & 0xe0) >= 0x60 && (n->bits & MAP_RIVER)) {
                netmsg(0x688b2c);
                popup_end(pop);
                return;
            }
        }
    } else if (item == 0x12) {
        if (!(sq->rocky_lock & 0xc0)) {
            game_x_pop((char *)game_at(0x688b38), 0);
            popup_end(pop);
            return;
        }
    } else if (item == 0x10 || item == 0x11) {
        if (*word_at(0x9a649c) & 0x800000) {
            netmsg(0x688b40);
            popup_end(pop);
            return;
        }
        if (item == 0x10 ? (alt < 0x60 ? alt >= 0x40 : alt >= 0xc0) : alt == 0x60) {
            netmsg(item == 0x11 ? 0x688b70 : alt < 0x60 ? 0x688b50 : 0x688b5c);
            popup_end(pop);
            return;
        }
        if (item == 0x11 && alt == 0) netmsg(0x688b64);
        int cost = 0;
        game_log_say((char *)game_at(0x688b78), player, 0, 0);
        if (!game_stack_check(veh, 9, item + 4, -1, -1)) {
            cost = game_terraform_cost(x, y, player);
            if (cost) {
                game_parse_num(0, cost);
                game_parse_num(1, game_factions[player].energy_credits);
                *game_str_buffer = 0;
                cat_text(game_str_buffer, 0x688b8c);
                cat_text(game_str_buffer, item == 0x11 ? 0x688b98 : 0x688ba0);
                game_popup_start(pop, (char *)game_at(0x9b8aa8), game_str_buffer, -1, 0, 0, 0);
                if (game_factions[player].energy_credits >= cost) {
                    game_popup_start(pop, (char *)game_at(0x9b8aa8), (char *)game_at(0x688ba4), -1, 0, 0x80, 0);
                    game_log_say((char *)game_at(0x688bb0), 0, 0, 0);
                }
                if (!game_base_pop_exec_3(pop, 0, 0)) {
                    game_log_say((char *)game_at(0x688bdc), 0, 0, 0);
                    popup_end(pop);
                    return;
                }
                game_log_say((char *)game_at(0x688bc8), 0, 0, 0);
                game_factions[player].energy_credits -= cost;
                game_synch_energy(player);
                console_update_data(c, 0);
            }
        }
        sq = square_at(x, y);
        int count = 1;
        if (item == 0x10) {
            count = console_tectonic_count(sq->climate, word_at(0x66f8b8));
        } else {
            int a = (sq->climate >> 5) - 1;
            if (a < 0) a = 0;
            if (a < 3) count = word_at(0x66f8c8)[3 - a];
        }
        for (int i = 0; i < count; i++) {
            int nx = x + game_radius_x[i];
            if (!flat) {
                if (nx < 0) nx += w;
                else if (nx >= w) nx -= w;
            }
            int ny = y + game_radius_y[i];
            if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= w) continue;
            int other = game_whose_territory(player, nx, ny, 0, 0);
            if (other < 0 || other == player || !(game_factions[player].diplo_status[other] & 7)) continue;
            if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 2, -1, -1, 0)) {
                refund(c, cost);
                popup_end(pop);
                return;
            }
            if (game_break_treaty(player, other, 7)) {
                refund(c, cost);
                unlock_veh();
                popup_end(pop);
                return;
            }
            if (*word_at(NET_GAME)) {
                game_message_data(0x2440, 0, player, other, -1, 0);
                game_net_await_exec(game_at(NET_DAEMON), 1);
            } else {
                game_double_cross(player, other, -1);
            }
        }
        if (game_tut_check(0x800)) game_popt(*(char **)game_at(0x691b14), (char *)game_at(0x688c00), -1, 0, 0);
    }
    sq = square_at(x, y);
    alt = sq->climate & 0xe0;
    if (item != 0xa && item != 0x10 && item != 0x11 && alt >= 0x40) {
        uint32_t cleared = (uint32_t)terraform_word(item, 5)[0] & sq->bits;
        if (cleared) {
            for (int j = 0; j < 20; j++) {
                if (!(terraform_bit(j) & cleared)) continue;
                say_name(0, j, alt < 0x60);
                if (!game_x_pop((char *)game_at(0x688c0c), 0)) {
                    popup_end(pop);
                    return;
                }
                break;
            }
        }
    }
    if (*word_at(0x93e940)) game_log_say((char *)game_at(0x688c14), 0, 0, 0);
    if (!*word_at(0x93e940) && game_net_lock_veh(game_at(NET_DAEMON), &veh, 0, -1, -1, 0)) {
        popup_end(pop);
        return;
    }
    game_vehs[veh].order = (uint8_t)(item + 4);
    game_synch_veh(veh);
    game_log_say((char *)game_at(0x688c38), veh, item + 4, 0);
    int moves = -1;
    if (*word_at(NET_GAME)) moves = veh_speed(veh, 0) - game_vehs[veh].moves_spent;
    if (moves >= 0 && (moves > 999 || moves != 0)) game_net_daemon_action(game_at(NET_DAEMON), veh, 1);
    else unlock_veh();
    game_log_say((char *)game_at(0x688c50), veh, item + 4, 0);
    c->turn_state = 0;
    popup_end(pop);
}

// unload (0x4d04e0, u; NOT HOOKED, see the header): the units carried set down. A unit with no cargo and no carrier
// ability (0x80) does nothing. The stack under the carrier is walked: a unit on board (order 1) is taken off it, and
// one of the carrier's own medium wakes and is made the selected unit (set_move) when it has not moved; the message
// says when nothing could be unloaded.
static void UI_THIS console_unload(struct game_console *c, int veh) {
    if (lock_veh(&veh)) return;
    if (!game_veh_cargo(veh) && !game_has_abil(game_vehs[veh].proto, 0x80)) {
        unlock_veh();
        return;
    }
    int medium = game_has_abil(game_vehs[veh].proto, 0x80) ? 2 : 0;
    int v = veh;
    if (v >= 0)
        while (game_vehs[v].next_in_stack >= 0) v = game_vehs[v].next_in_stack;
    int found = 0;
    for (; v >= 0; v = game_vehs[v].prev_in_stack) {
        if (game_vehs[v].order == 1) {
            game_vehs[v].order = 0;
            game_synch_veh(v);
        }
        if (veh_triad(v) == medium) {
            found |= 1;
            if (veh_unmoved(v) && !game_vehs[v].order) {
                console()->veh = v;
                found |= 2;
            }
        }
    }
    unlock_veh();
    if (!found) {
        netmsg(0x688568);
        return;
    }
    if (!(found & 2)) {
        netmsg(0x688574);
        return;
    }
    c->turn_state = 0;
    console_set_move(c, 1);
}


// ---- upgrade -----------------------------------------------------------------------------------------------------

enum { ABILITY_COUNT_UPGRADE = 29, PBEM_GAME = 0x9bc054, DESIGN_SETS = 0x8000, ABL_HIGH_MORALE_BIT = 0x4000 };

// A design's line as upgrade writes it into the game's text buffer: its name, the stats (say_stats_2) and, when it has any
// abilities, their abbreviations.
static void upgrade_describe(char *t, int proto) {
    t[0] = 0;
    strcat(t, game_protos[proto].name);
    cat_text(t, 0x682820);
    cat_text(t, 0x682e9c);
    game_say_stats_2(t, proto);
    if (game_protos[proto].abilities) {
        cat_text(t, 0x682820);
        for (int a = 0; a < ABILITY_COUNT_UPGRADE; a++)
            if (has_abil(proto, 1u << a)) strcat(t, game_strings_get(game_at(GAME_STRINGS), game_abilities[a].abbreviation));
    }
    cat_text(t, 0x682e98);
}

// One design as upgrade's comparisons read it (console_upgrade_fits).
static struct console_design upgrade_design(int proto, int faction) {
    const struct unit_proto *p = &game_protos[proto];
    struct console_design d = {
        .active = p->flags & 1, .built = (p->flags & 4) != 0, .obsolete = (p->obsolete_factions >> faction) & 1,
        .group = p->group, .chassis = p->chassis, .plan = p->plan, .weapon = p->weapon,
        .offense = game_weapons[p->weapon].offense, .defense = game_armor[p->armor].defense,
        .sets = has_abil(proto, DESIGN_SETS),
    };
    return d;
}

// A picture by the design's triad: air, sea, else land.
static char *by_triad(int proto, uint32_t air, uint32_t sea, uint32_t land) {
    int t = game_chassis[game_protos[proto].chassis].triad;
    return (char *)game_at(t == 2 ? air : t == 1 ? sea : land);
}

// upgrade (0x4d06c0, Ctrl+U, the Orders menu; also the AI's, from strategy for each obsolete unit; its `this` is not used):
// the unit given a better design of its faction's own (the 64 designs from faction * 64), answering 1 when it was (or the
// player declined the offer), else 0. A human's unit must not have moved (asked before and after it is locked); the popup's
// first line is the unit's design and its picture the faction's (alien or not) for the unit's triad. A basic design that
// is psi or the design 15 has no upgrade. The faction's designs that fit (console_upgrade_fits) are listed with their cost
// (ten times upgrade_cost) and, for a prototype, a note; the AI takes the first that fits if it will pay the price
// (console_upgrade_ai_price): its credits less the price, the design counts moved, the unit's design changed and, but for
// an air unit, the unit skipped. The player is told when none fits, picks when more than one does (Escape ends it), and is
// asked to pay (or told it is too much) in a popup by alien faction, the new design's triad, and whether it is built yet.
// Paid, the unit takes the design, is skipped, its square drawn and its state sent on, and a prototype becomes built.
// The original's morale step after the change asks whether the new design has high morale training (0x4000) and the
// unit's design (already the new one) has not, and the reverse, so it never changes the morale: written so here.
static int UI_THIS console_upgrade(struct game_console *c, int veh) {
    (void)c;
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    if (veh < 0) {
        popup_end(pop);
        return 0;
    }
    char *t = game_battle_text;
    int faction = game_vehs[veh].faction;
    uint8_t bit = (uint8_t)(1u << faction);
    int human = (*game_human_factions & bit) != 0;
    if (game_vehs[veh].moves_spent && human) {
        netmsg(*word_at(PBEM_GAME) ? 0x68858c : 0x688580);
        popup_end(pop);
        return 0;
    }
    int count = 0, pick = 0;
    if (human) {
        if (lock_veh(&veh)) {
            popup_end(pop);
            return 0;
        }
        if (game_vehs[veh].moves_spent) {
            netmsg(*word_at(PBEM_GAME) ? 0x6885a4 : 0x688598);
            unlock_veh();
            popup_end(pop);
            return 0;
        }
        upgrade_describe(t, game_vehs[veh].proto);
        game_parse_says(0, t, -1, -1);
        game_popup_start(pop, (char *)game_at(0x9b8aa8), (char *)game_at(0x6885b0), -1, 0, 0x40, 0);
        int alien = alien_faction(faction), old = game_vehs[veh].proto, w, h;
        char *dims = alien ? by_triad(old, 0x6885c0, 0x6885d0, 0x6885e0) : by_triad(old, 0x688620, 0x68862c, 0x68863c);
        if (!game_pcx_dimensions(dims, &w, &h)) {
            char *pic = alien ? by_triad(old, 0x6885f0, 0x688600, 0x688610) : by_triad(old, 0x688648, 0x688654, 0x688664);
            if (!game_sprite_init(pop + 0x2118, pic, w, h)) *(void **)(pop + 0x2144) = pop + 0x2118;
        }
    }
    int old = game_vehs[veh].proto;
    if (!(old < 64 && (game_weapons[game_protos[old].weapon].offense < 0 || old == 15))) {
        struct console_design o = upgrade_design(old, faction);
        for (int i = 0; i < 64; i++) {
            int p = faction * 64 + i;
            uint16_t flags = game_protos[p].flags;
            if (!(flags & 1) || (!(flags & 4) && !human) || (game_protos[p].obsolete_factions & bit) || p == old) continue;
            struct console_design n = upgrade_design(p, faction);
            if (!console_upgrade_fits(&o, &n, human)) continue;
            int cost = upgrade_cost(faction, p, old) * 10;
            if (!human) {
                struct faction_data *f = &game_factions[faction];
                int price = console_upgrade_ai_price(cost, *game_difficulty, game_factions[game_ranked_faction[0]].ranking,
                                                     f->energy_credits, game_factions[game_ranked_faction[1]].energy_credits,
                                                     game_protos[p].plan == PLAN_DEFENSIVE, f->ai_wealth, f->ai_power,
                                                     f->base_count);
                if (price < 0) {
                    popup_end(pop);
                    return 0;
                }
                f->energy_credits -= price;
                f->units_active[game_vehs[veh].proto]--;
                game_vehs[veh].proto = (int16_t)p;
                f->units_active[p]++;
                if (game_chassis[game_protos[p].chassis].triad != 2) veh_skip(veh);
                popup_end(pop);
                return 1;
            }
            upgrade_describe(t, p);
            cat_text(t, 0x688670);
            strcat(t, game_label(88));
            cat_text(t, 0x682e94);
            char num[16];
            snprintf(num, sizeof num, "%d", cost);
            strcat(t, num);
            if (!(game_protos[p].flags & 4)) cat_text(t, 0x688674);
            count++;
            game_dialogs_item(pop + POPUP_DIALOGS, t, p);
            pick = p;
        }
    }
    if (!human) {
        popup_end(pop);
        return 0;
    }
    if (!count) {
        netmsg(0x688678);
        unlock_veh();
        popup_end(pop);
        return 0;
    }
    if (count > 1) {
        pick = game_base_pop_exec_3(pop, 0, 0);
        if (pick < 0) {
            unlock_veh();
            popup_end(pop);
            return 0;
        }
    }
    upgrade_describe(t, game_vehs[veh].proto);
    game_parse_says(0, t, -1, -1);
    upgrade_describe(t, pick);
    game_parse_says(1, t, -1, -1);
    struct faction_data *f = &game_factions[faction];
    int cost = upgrade_cost(faction, pick, game_vehs[veh].proto) * 10;
    game_parse_num(0, cost);
    game_parse_num(1, f->energy_credits);
    int alien = alien_faction(faction), built = (game_protos[pick].flags & 4) != 0;
    if (cost > f->energy_credits) {
        unlock_veh();
        char *pic = alien ? by_triad(pick, 0x688714, 0x688724, 0x688734) : by_triad(pick, 0x688768, 0x688774, 0x688784);
        uint32_t label = alien ? (built ? 0x688744 : 0x688754) : (built ? 0x688790 : 0x6887a0);
        game_popp(*game_script_file, (char *)game_at(label), 0, pic, (int)game_va(0x5398e0));
        popup_end(pop);
        return 0;
    }
    char *pic = alien ? by_triad(pick, 0x688684, 0x688694, 0x6886a4) : by_triad(pick, 0x6886d0, 0x6886dc, 0x6886ec);
    uint32_t label = alien ? (built ? 0x6886b4 : 0x6886c0) : (built ? 0x6886f8 : 0x688704);
    if (game_popp(*game_script_file, (char *)game_at(label), 0, pic, 0)) {
        f->energy_credits -= cost;
        game_synch_energy(faction);
        struct veh *v = &game_vehs[veh];
        f->units_active[v->proto]--;
        v->proto = (int16_t)pick;
        f->units_active[pick]++;
        if (has_abil(pick, ABL_HIGH_MORALE_BIT) && !has_abil(v->proto, ABL_HIGH_MORALE_BIT)) {
            int m = v->morale + 1;
            v->morale = (uint8_t)(m < 0 ? 0 : m > 6 ? 6 : m);
        }
        if (!has_abil(pick, ABL_HIGH_MORALE_BIT) && has_abil(v->proto, ABL_HIGH_MORALE_BIT)) {
            int m = v->morale - 1;
            v->morale = (uint8_t)(m < 0 ? 0 : m > 6 ? 6 : m);
        }
        veh_skip(veh);
        game_draw_tile(v->x, v->y, 1);
        game_synch_veh(veh);
        game_net_await_synch(game_at(NET_DAEMON));
        if (!(game_protos[pick].flags & 4)) {
            game_protos[pick].flags |= 4;
            game_synch_proto(pick);
            game_net_await_synch(game_at(NET_DAEMON));
        }
    }
    unlock_veh();
    popup_end(pop);
    return 1;
}

// ---- go_to -------------------------------------------------------------------------------------------------------

enum {
    PLANWIN = 0x834d70, PLANWIN_WIN = 0x856dc0,  // the plan window (planwin.c) and its GraphicWin
    PLAN_X = 0x915680, PLAN_Y = 0x915650,        // where the plan window's lines start, and copies of them
    PLAN_X2 = 0x852b0c, PLAN_Y2 = 0x852b10,
    GOTO_FROM_UNIT = 0x688348,                   // 1 while the list measures from a unit or base, 0 from the map cursor
    GOTO_LAST = 0x68834c,                        // the base picked last, or -1
    FACTION_COLORS_GOTO = 0x68f9f0,              // a line colour per faction
    GOTO_HOME_BASE = 0x9a6564, GOTO_HOME_LABEL = 0x9a5c48,  // a base the transport note names, and its label
    GOTO_KEY = 0x688d50, GOTO_SORT = 0x688ddc,   // the preference the list's order is kept under (read, written)
    POP_PICKED = 0xa44, POP_LIST_CALLBACK = 0x220c, POP_BUTTON = 0x3100,
};

typedef void(UI_THIS *plan_line_fn)(void *w, int x1, int y1, int x2, int y2, int color);
typedef void(UI_THIS *plan_opti_fn)(void *w, int x1, int y1, int x2, int y2, int force);
typedef int(UI_THIS *pop_text_fn)(void *pop, char *text);
typedef void(UI_THIS *pop_loc_fn)(void *pop, int x, int y);
typedef int(UI_THIS *dialog_sel_fn)(void *dialogs);

static int goto_color(void) { return ((int32_t *)game_at(FACTION_COLORS_GOTO))[console()->player]; }

// goto_routine (0x4d6070, cdecl): the go-to list's callback for the base under the highlight: the plan window's lines
// cleared and, for a base, a line drawn to it, from the unit or base the list measures from (the window centred on both)
// or, from the map cursor, a point on the base (the window centred on it); the plan window drawn. Off the list, its
// background drawn again.
static void UI_CDECL console_goto_routine(int base) {
    void *pw = game_at(PLANWIN);
    game_plan_win_clear_lines(pw);
    if (base < 0 || base >= *game_base_count) {
        game_plan_win_back_redraw(pw);
        game_plan_win_on_redraw(game_at(PLANWIN_WIN));
        return;
    }
    struct base *b = &game_bases[base];
    if (*word_at(GOTO_FROM_UNIT)) {
        ((plan_opti_fn)game_at(0x48b630))(pw, *word_at(PLAN_X), *word_at(PLAN_Y), b->x, b->y, 0);
        if (base >= *game_base_count) {
            game_plan_win_on_redraw(game_at(PLANWIN_WIN));
            return;
        }
        ((plan_line_fn)game_at(0x48ae40))(pw, *word_at(PLAN_X), *word_at(PLAN_Y), b->x, b->y, goto_color());
    } else {
        game_plan_win_monocenter(pw, b->x, b->y, 0);
        ((plan_line_fn)game_at(0x48ae40))(pw, b->x, b->y, b->x, b->y, goto_color());
    }
    game_plan_win_on_redraw(game_at(PLANWIN_WIN));
}

int base_on_sea(int base, int sea);     // map.c (its header's on_map clashes with this file's)
int port_to_port(int base, int other);

static struct console_map goto_map(void) {
    struct console_map m = {*game_map_width, *game_map_height, *word_at(0x68faf0), *(uint8_t *)game_at(0x94988c) & 1};
    return m;
}
// The distance go_to measures: half the sum of the column difference (the short way round) and the row difference.
static int goto_distance(int x0, int y0, int x1, int y1) {
    struct console_map m = goto_map();
    return console_distance(x0 - x1, y0 - y1, &m);
}
static const char *goto_base_name(int id) { return game_bases[id].name; }
static int base_has_fac(int base, int fac) {
    int off;
    uint32_t mask;
    bitmask(fac, &off, &mask);
    return (game_bases[base].facilities_built[off] & (uint8_t)mask) != 0;
}

// What the go-to list asks of a base (b) the unit (veh, of `triad` from square x, y in `region`, at sea when `sea`) could go
// to, after the faction tests: by triad, sea units only to a base on the same sea (from land, one port_to_port reaches), land
// units only to one on the same continent, and air units with mode 0x80 only within `range` of (ax, ay); with a real order,
// only within the fuel left (the chassis' range less the turns aloft, less one, at the unit's speed, plus the moves left,
// over the movement rate); with no range, any.
static int goto_reaches(int veh, int mode, int b, int triad, int x, int y, int region, int sea, int ax, int ay, int range) {
    struct base *B = &game_bases[b];
    int bregion = square_at(B->x, B->y)->region;
    if (triad == 1) {
        if (sea) return base_on_sea(b, region) != 0;
        int here = base_at(x, y);
        if (b < 0) return 1;
        return port_to_port(here, b) != 0;
    }
    if (triad == 0) return bregion == region;
    if (triad != 2) return 1;
    if (mode == 0x80) return goto_distance(ax, ay, B->x, B->y) <= range;
    if (mode < 0) return 1;
    struct veh *v = &game_vehs[veh];
    const struct rules_chassis *ch = &game_chassis[game_protos[v->proto].chassis];
    if (!ch->range) return 1;
    int left = veh_speed(veh, 0) - v->moves_spent;
    left = left < 0 ? 0 : left > 999 ? 999 : left;
    int d = goto_distance(x, y, B->x, B->y);
    int fuel = (veh_speed(veh, 0) * (ch->range - v->movement_turns - 1) + left) / game_rules_basic->move_rate_roads;
    return d <= fuel;
}

// go_to (0x4d61a0, g with mode 0x18, the menus with 0x18 and `now` set, the gate with -3, a base's go-to with -1, the map
// with -2; also 27, 28 and 0x80, the orders that end at a base): a list of bases to pick, and what the pick does by mode.
// Mode -1 (`veh` a base, locked; the main map drawn with flag 0x40000 and without 0x40 meanwhile): a popup of the three
// triads with the base's go-to base for each; the triad picked lists bases for it, with a first line for none (9999), and
// the pick becomes the base's go-to base for that triad (the map drawn). Mode -2: bases measured from the map cursor; the
// pick centres the map and the cursor on it, and the list's fourth button opens the base screen of an own base. Else the
// unit (or, with none, a made-up unit at the cursor) is locked; a transport (plan 12, or a unit carrying one) has its
// bases' notes. Mode -3: the unit must stand in a base with a psi gate not used this turn (else a message); the list
// shows gate bases, the pick (not this base) is reached through the gate (action_gate, or the network message). Mode 0x80
// (air units): the range from the base the unit stands in, else from its home (action_home; with no move to it, the order
// ends); the list shows bases of pact factions in range; the pick becomes the unit's second waypoint with order type 10.
// Other modes: the pick becomes the unit's order and first waypoint (mode 0x18 also clears state bit 0x10000 and, with
// `now`, moves the unit at once, 0x4d92d0). The list (the plan window open over the main map, drawing a line to the
// highlighted base, goto_routine) holds the faction's own bases and, but for modes below 0, those of factions with a
// treaty (mode 0x80: a pact only), each seen by the faction unless everything is shown, which the unit's triad reaches;
// each line gives the base's name, its faction if not the unit's, transport notes, the gate's state (mode -3) or the
// distance (and with the list by size, the size). The three buttons order the list by name, size or distance (kept in the
// preferences; the list is made again, the quirk being that the plan window stays closed after the first). The pick is
// kept for the next time (GOTO_LAST), which, or the unit's home base, is highlighted first.
static void UI_THIS console_go_to(struct game_console *c, int veh, int mode, int now) {
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    int32_t ids[512], keys[512] = {0};
    int transport = 0;
    game_popup_ctor(pop);
    int32_t saved_flags = *mw_word(console_map(), MAPWIN_FLAGS);
    int sort = game_prefs_get_2((char *)game_at(GOTO_KEY), 0, 0);
    *word_at(GOTO_FROM_UNIT) = 1;
    int faction, x, y, triad = 0, base = -1, ax = 0, ay = 0, range = 0;
    if (mode == -1) {
        base = veh;
        struct base *B = &game_bases[base];
        faction = B->faction, x = B->x, y = B->y;
        set_base(base);
        if (game_net_lock_base(game_at(NET_DAEMON), base, 0, -1, -1)) {
            popup_end(pop);
            return;
        }
        if (!(saved_flags & 0x40000)) {
            *mw_word(console_map(), MAPWIN_FLAGS) &= ~0x40;
            *mw_word(console_map(), MAPWIN_FLAGS) |= 0x40000;
            draw_map_all();
        }
        game_parse_says(0, B->name, -1, -1);
        game_popup_start(pop, (char *)game_at(0x9b8aa8), (char *)game_at(0x688d5c), -1, 0, 0x40, 0);
        char **triads = (char **)game_at(0x94f1a8);
        for (int i = 0; i < 3; i++) {
            char *t = game_battle_text;
            t[0] = 0;
            strcat(t, game_strings_get(game_at(GAME_STRINGS), triads[i]));
            cat_text(t, 0x682820);
            cat_text(t, 0x682e9c);
            say_base(t, B->autoforward[i]);
            cat_text(t, 0x682e98);
            game_dialogs_item(pop + POPUP_DIALOGS, t, i);
        }
        triad = game_base_pop_exec_3(pop, 0, 0);
        if (triad < 0) goto unlock_base;
        game_parse_say(0, (int)(intptr_t)triads[triad], -1, -1);
        game_parse_says(1, B->name, -1, -1);
    } else if (mode == -2) {
        faction = c->player;
        triad = -1;
        x = cursor_x(c), y = cursor_y(c);
        *word_at(GOTO_FROM_UNIT) = 0;
    } else {
        if (veh < 0) {
            if (mode == -3) {
                popup_end(pop);
                return;
            }
            veh = veh_fake(0, c->player);
            struct veh *f = &game_vehs[veh];
            f->x = (int16_t)c->ring_x[c->ring_index];
            f->y = (int16_t)c->ring_y[c->ring_index];
            f->state = 0;
        }
        if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 0, -1, -1, 0)) {
            popup_end(pop);
            return;
        }
        struct veh *v = &game_vehs[veh];
        faction = v->faction, x = v->x, y = v->y;
        triad = game_chassis[game_protos[v->proto].chassis].triad;
        game_parse_says(0, game_protos[v->proto].name, -1, -1);
        if (game_protos[v->proto].plan == 12) transport = 1;
        if (game_veh_cargo(veh) && game_stack_check(veh, 2, 12, -1, -1)) transport = 1;
        if (mode == -3) {
            int here = base_at(x, y);
            uint32_t msg;
            if (here < 0) msg = 0x688d68;
            else if (!base_has_fac(here, 0x21)) msg = 0x688d74;
            else if (!(game_bases[here].state & 0x20000000)) msg = 0;
            else {
                game_parse_says(0, game_bases[here].name, -1, -1);
                msg = 0x688d80;
            }
            if (msg) {
                netmsg(msg);
                goto unlock_veh;
            }
        } else if (mode == 0x80) {
            const struct rules_chassis *ch = &game_chassis[game_protos[v->proto].chassis];
            range = ch->range == 1 ? veh_speed(veh, 0) / 2 : veh_speed(veh, 0);
            struct map_tile *sq = square_at(x, y);
            int owner = sq->owner_site & 0xf;
            if ((sq->bits & MAP_BASE) && owner < 8) {
                ax = x, ay = y;
            } else {
                action_home(veh, 0);
                if (v->order != 0x18) {
                    unlock_veh();
                    popup_end(pop);
                    return;
                }
                ax = v->waypoint_x[0], ay = v->waypoint_y[0];
                v->order = 0;
            }
        }
    }
    {
        struct map_tile *start = square_at(x, y);
        int region = start->region, sea = (start->climate & 0xe0) < 0x60;
        game_plan_win_init(game_at(PLANWIN), (int)(intptr_t)game_label(538));
        *word_at(PLAN_X) = x, *word_at(PLAN_X2) = x;
        *word_at(PLAN_Y) = y, *word_at(PLAN_Y2) = y;
        uint8_t *pw = game_at(PLANWIN);
        game_win_show(pw + ((int32_t *)*(uint32_t **)pw)[1], 0);
        for (;;) {
            char *t = game_battle_text;
            t[0] = 0;
            switch (mode) {
            case 0x18: cat_text(t, now ? 0x688d8c : 0x688d94); break;
            case 27: cat_text(t, 0x688d9c); break;
            case 28: cat_text(t, 0x688da4); break;
            case 0x80: cat_text(t, 0x688dac); break;
            case -1: cat_text(t, 0x688db4); break;
            case -2: cat_text(t, 0x688dbc); break;
            case -3: cat_text(t, 0x688dc4); break;
            }
            game_popup_start(pop, (char *)game_at(0x9b8aa8), t, -1, 0, 0x42, 0);
            for (int i = 0x1c3; i <= 0x1c5; i++) ((pop_text_fn)game_at(0x6019f0))(pop, game_label(i));
            ((pop_loc_fn)game_at(0x601b80))(pop, -10, -10);
            if (mode == -2) ((pop_text_fn)game_at(0x6019f0))(pop, game_label(0x1c6));
            int count = 0;
            if (mode == -1) {
                t[0] = 0;
                cat_text(t, 0x682e9c);
                strcat(t, game_label(251));
                cat_text(t, 0x682e98);
                game_dialogs_item(pop + POPUP_DIALOGS, t, 9999);
                count = 1;
            }
            int n = *game_base_count;
            for (int i = 0; i < n; i++) {
                ids[i] = i;
                if (sort == 1) keys[i] = game_bases[i].pop_size;
                else if (sort == 2) keys[i] = -goto_distance(x, y, game_bases[i].x, game_bases[i].y);
            }
            if (sort) console_sort_by_key(ids, keys, n);
            else console_sort_by_name(ids, n, goto_base_name);
            for (int k = 0; k < *game_base_count; k++) {
                int b = ids[k];
                struct base *B = &game_bases[b];
                if (B->faction != faction) {
                    if (mode == 0x80) {
                        if (!(game_factions[faction].diplo_status[B->faction] & 0x10)) continue;
                        if (!goto_reaches(veh, mode, b, triad, x, y, region, sea, ax, ay, range)) continue;
                    } else {
                        if (mode < 0 || !(game_factions[faction].diplo_status[B->faction] & 1)) continue;
                        if (!goto_reaches(veh, mode, b, triad, x, y, region, sea, ax, ay, range)) continue;
                    }
                } else {
                    if (mode == 0x80) continue;
                    if (mode == -3) {
                        if (!base_has_fac(b, 0x21)) continue;
                    } else if (!goto_reaches(veh, mode, b, triad, x, y, region, sea, ax, ay, range)) continue;
                }
                if (B->faction != faction && !((B->visibility >> faction) & 1) && !(*word_at(VIEW_FLAGS) & 0x80)) continue;
                t[0] = 0;
                strcat(t, B->name);
                cat_text(t, 0x688dcc);
                if (B->faction != faction) {
                    struct faction_def *d = &game_faction_defs[B->faction];
                    cat_text(t, 0x682820);
                    cat_text(t, 0x682e9c);
                    *word_at(0x9bbfec) = d->noun_gender;
                    *word_at(0x9bbff0) = d->noun_plural;
                    strcat(t, d->noun);
                    cat_text(t, 0x682e98);
                }
                if (transport && B->faction == faction) {
                    char *note = NULL;
                    if (b == *word_at(GOTO_HOME_BASE)) note = game_strings_get(game_at(GAME_STRINGS), *(char **)game_at(GOTO_HOME_LABEL));
                    else if (base_has_fac(b, 8) && !(B->state & 0x400)) note = game_label(305);
                    if (note) {
                        cat_text(t, 0x682820);
                        cat_text(t, 0x682e9c);
                        strcat(t, note);
                        cat_text(t, 0x682e98);
                    }
                }
                cat_text(t, 0x682820);
                if (mode == -3) {
                    strcat(t, game_label(B->state & 0x20000000 ? 530 : 529));
                } else {
                    strcat(t, game_label(250));
                    cat_text(t, 0x682e94);
                    char num[16];
                    snprintf(num, sizeof num, "%d", goto_distance(x, y, B->x, B->y));
                    strcat(t, num);
                    if (sort == 1) {
                        cat_text(t, 0x682e90);
                        strcat(t, game_label(579));
                        cat_text(t, 0x682e94);
                        snprintf(num, sizeof num, "%d", B->pop_size);
                        strcat(t, num);
                    }
                }
                game_dialogs_item(pop + POPUP_DIALOGS, t, b);
                count++;
                int32_t *picked = (int32_t *)(pop + POP_PICKED);
                if (mode == -2) {
                    if (b == *word_at(GOTO_LAST)) *picked = b;
                } else if (mode == -1) {
                    if (b == game_bases[base].autoforward[triad]) *picked = b;
                } else if (*word_at(GOTO_LAST) < 0) {
                    if (b == game_vehs[veh].home_base) *picked = b;
                } else if (b == *word_at(GOTO_LAST)) {
                    *picked = b;
                }
            }
            if (!count) {
                if (mode == -3) netmsg(0x688dd0);
                game_plan_win_close(game_at(PLANWIN));
                goto tail;
            }
            *(uint32_t *)(pop + POP_LIST_CALLBACK) = game_va(0x4d6070);
            uint8_t *dlg = pop + POPUP_DIALOGS;
            console_goto_routine(((dialog_sel_fn)game_at(0x609a50))(dlg + ((int32_t *)*(uint32_t **)dlg)[2]));
            int pick = game_base_pop_exec_3(pop, 0, 0);
            game_plan_win_close(game_at(PLANWIN));
            if (pick < 0) goto tail;
            *word_at(GOTO_LAST) = pick;
            int button = *(int32_t *)(pop + POP_BUTTON);
            if (button > 0 && button <= 3) {
                sort = button - 1;
                game_prefs_put_2((char *)game_at(GOTO_SORT), sort, 0);
                continue;
            }
            struct base *P = &game_bases[pick];
            if (mode == -2) {
                console_cursor_next(console(), P->x, P->y);
                game_map_win_set_center(console_map(), P->x, P->y, 1);
                if (button == 4 && P->faction == c->player) game_base_win_zoom(game_at(BASEWIN), pick, 0);
                goto restore;
            }
            if (mode == -1) {
                if (pick == 9999) pick = -1;
                game_bases[base].autoforward[triad] = (int16_t)pick;
                draw_map_all();
                goto unlock_base;
            }
            if (mode == -3) {
                struct veh *v = &game_vehs[veh];
                if (P->x == v->x && P->y == v->y) goto unlock_veh;
                game_log_say((char *)game_at(0x688de8), veh, pick, 0);
                if (game_net_add_lock(game_at(NET_DAEMON), 0, P->x, P->y)) goto unlock_veh;
                if (*word_at(NET_GAME)) {
                    game_message_veh(0x2410, veh, pick, 0);
                    game_net_await_exec(game_at(NET_DAEMON), 1);
                } else {
                    action_gate(veh, pick);
                }
                goto unlock_veh;
            }
            game_log_say((char *)game_at(0x688dfc), veh, mode, 0);
            struct veh *v = &game_vehs[veh];
            if (mode == 0x80) {
                v->state = (v->state & ~0x3000000u) | 0x200;
                v->order_auto_type = 10;
                v->waypoint_x[1] = P->x;
                v->waypoint_y[1] = P->y;
            } else {
                v->order = (uint8_t)mode;
                v->waypoint_x[0] = P->x;
                v->waypoint_y[0] = P->y;
                if (mode == 0x18) {
                    v->state &= ~0x10000u;
                    if (now) console_group(c, veh);
                }
            }
            game_synch_veh(veh);
            game_net_await_synch(game_at(NET_DAEMON));
            goto tail;
        }
    }
tail:
    if (mode == -2) goto restore;
    if (mode != -1) goto unlock_veh;
unlock_base:
    game_net_unlock_base(game_at(NET_DAEMON), *game_current_base_id);
    goto restore;
unlock_veh:
    unlock_veh();
restore:
    if (*mw_word(console_map(), MAPWIN_FLAGS) != saved_flags) {
        *mw_word(console_map(), MAPWIN_FLAGS) = saved_flags;
        draw_map_all();
    }
    popup_end(pop);
}

// The go-to list's two sorts as the game would call them (0x4d5f70, 0x4d5ff0; NOT HOOKED: nothing calls them, see the
// header): items by their keys, and base ids by the bases' names, as many as there are bases.
static const char *base_name(int id) { return game_bases[id].name; }
static void UI_CDECL console_sort_by_key_entry(int32_t *items, int32_t *keys, int n) { console_sort_by_key(items, keys, n); }
static void UI_CDECL console_sort_bases(int32_t *ids) { console_sort_by_name(ids, *game_base_count, base_name); }

// ---- Key dispatch -------------------------------------------------------------------------------------------------

// The PICKUNIT popup (0x48d0d0): the player picks a unit of the stack under `veh`; the unit, or below 0 for none.
static int pick_unit(int veh, uint32_t label) { return ((int (*)(int, const char *, int))game_at(0x48d0d0))(veh, game_at(label), 1); }
static int veh_stack_one(int veh, int faction) { return game_stack_check(veh, 1, faction, -1, -1); }

// activate (0x4d2f00; a in unit mode with `flag` 1, the map's clicks, the right menu, cursor_key and menu_proc's 0x31c):
// the unit at (x, y) woken and made the one to move.
// - In a network game where another player moves (0x93e93c or 0x93e944 set: nothing), or where the faction's turn is done
//   or the game is a watched one, the unit (one, or the one picked from the stack) is only selected and a message says
//   whether it has moved (ALREADYDONE, when it is a ready unit of a faction whose turn bit is set) or not (FIRSTMOVE).
// - In unit mode with `flag`, the selected unit: when it is the only one of the player's on its square and can move, it
//   stays (0x23bec set); else the player picks one of the stack. Otherwise the top unit on the square (none, or none of the
//   player's: only the turn's state word cleared); a stack of more than one is picked from, and a lone unit that cannot
//   move, has no order and neither explores nor is automated is picked from too. A lone unit on an order (above 2, unless
//   the preference 0x40000 says not to ask) asks first, with its orders (and for a terraform order the turns left): a no
//   leaves it, the "don't ask again" answer (2) sets the preference and saves it.
// - The picked unit must be the player's; one in jail (0x5c1c40) gets the message INJAIL. In a network game a free unit
//   with no orders is selected at once. Else, under the network daemon's lock, it is woken (0x5c1d70); one that cannot move
//   is drawn and, outside unit mode and the editor's view, the player is told it has moved (ALREADYMOVED2 with the unit,
//   unit mode on a yes; in a network game a message; ALREADYMOVED with the unit when another player watches), and the turn's
//   state word is cleared when it can. It is then the selected unit, synchronised, and unit mode is on (set_move with 1)
//   with 0x23bec set.
static void UI_THIS console_activate(struct game_console *c, int x, int y, int flag) {
    game_log_say((char *)game_at(0x688938), x, y, 0);
    int veh;
    if (*word_at(NET_GAME)) {
        if (*word_at(0x93e93c) || *word_at(0x93e944)) return;
        int bit = 1 << *word_at(0x939284);
        if (((*word_at(0x93e8ec) & bit) && !(*word_at(0x9a681c) & 0x10)) || *word_at(FOCUS_ANYWAY)) {
            veh = game_veh_at(x, y);
            if (game_stack_check(veh, 1, -1, -1, -1) != 1) {
                veh = pick_unit(veh, 0x68894c);
                if (veh < 0) goto watched;
            }
            c->veh = veh;
            if (veh >= 0) c->ready_veh = veh;
        watched:
            bit = 1 << *word_at(0x939284);
            if ((*word_at(0x93e8ec) & bit) && call_veh_ready(veh)) netmsg_for(0x688958, 2000);
            else netmsg_for(0x688964, 2000);
            return;
        }
    }
    if (*word_at(0x939288) && flag) {
        c->turn_state = 0;
        veh = c->veh;
        if (veh_stack_one(veh, *word_at(0x939284)) == 1 && call_veh_selectable(veh)) {
            c->word_23bec = 1;
            return;
        }
        goto pick;
    }
    veh = game_veh_at(x, y);
    if (veh < 0 || !veh_stack_one(veh, *word_at(0x939284))) {
        c->turn_state = 0;
        return;
    }
    if (game_stack_check(veh, 1, -1, -1, -1) != 1) goto pick;
    if (!call_veh_selectable(veh) && !game_vehs[veh].order && !(game_vehs[veh].state & 0x4200)) goto pick;
    game_log_say((char *)game_at(0x688970), veh, 0, 0);
    if ((int8_t)game_vehs[veh].order > 2 && !(*word_at(GAME_PREFS) & 0x40000)) {
        game_parse_says(0, game_protos[game_vehs[veh].proto].name, -1, -1);
        game_battle_text[0] = 0;
        game_say_orders_2(veh);
        game_parse_says(1, game_battle_text, -1, -1);
        game_battle_text[0] = 0;
        cat_text(game_battle_text, 0x68897c);
        int order = (int8_t)game_vehs[veh].order;
        if (order >= 4 && order < 0x18) {
            game_parse_num(0, game_action_terraform(veh, order - 4, 0) + 1);
            cat_text(game_battle_text, 0x688988);
        }
        int r = game_x_pop(game_battle_text, 0);
        if (!r) return;
        if (r == 2) {
            *word_at(GAME_PREFS) |= 0x40000;
            prefs_save();
        }
    }
    goto picked;
pick:
    veh = pick_unit(veh, 0x68898c);
    if (veh < 0) return;
picked:
    if (game_vehs[veh].faction != c->player) return;
    game_log_say((char *)game_at(0x688998), veh, game_vehs[veh].x, game_vehs[veh].y);
    if (((int_ret_fn)game_at(0x5c1c40))(veh)) {
        netmsg_for(0x6889a8, 5000);
        return;
    }
    if (*word_at(NET_GAME) && call_veh_selectable(veh) && !game_vehs[veh].order && !(game_vehs[veh].state & 0x8004200)) {
        c->veh = veh;
        goto move;
    }
    if (lock_veh(&veh)) return;
    game_log_say((char *)game_at(0x6889b0), veh, game_vehs[veh].x, game_vehs[veh].y);
    ((int_ret_fn)game_at(0x5c1d70))(veh);
    if (!call_veh_selectable(veh)) {
        game_draw_tile(game_vehs[veh].x, game_vehs[veh].y, 1);
        int net = *word_at(NET_GAME);
        typedef int (*popv_fn)(char *, const char *, int, int);
        if (!*word_at(0x939288) && !(*word_at(VIEW_FLAGS) & 2) && (!net || (!*word_at(FOCUS_ANYWAY) && !*word_at(0x93e944)))) {
            if (((popv_fn)game_at(0x48c360))(*game_script_file, game_at(0x6889e4), veh, 0)) console_set_move(c, 0);
        } else if (net) {
            netmsg_for(0x6889c4, 5000);
        } else {
            ((popv_fn)game_at(0x48c360))(*game_script_file, game_at(0x6889d4), veh, 0);
        }
    } else {
        c->turn_state = 0;
    }
    c->veh = veh;
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    unlock_veh();
move:
    console_set_move(c, 1);
    c->word_23bec = 1;
}
static void call_activate(struct game_console *c, int x, int y, int flag) { console_activate(c, x, y, flag); }

static const struct rules_weapon *veh_weapon(int veh) { return &game_weapons[game_protos[game_vehs[veh].proto].weapon]; }
static int veh_plan(int veh) { return game_protos[game_vehs[veh].proto].plan; }

// veh_key (0x5171d0, from on_key_click in unit mode): a key's orders for the selected unit. `ch` is the character (letters
// by case), `lower` the character in lower case and `key` the key code with the modifier bits (0x10000 Shift, 0x20000 Ctrl).
// In a network game nothing is ordered while another player moves (0x93a938, 0x93e944, the faction's bit of 0x93e8ec), but
// for a: activate. The original then goes through three switches in turn, one on each argument, so one press can give an
// order by its character, another by its lower-case character and a third by its key code (each reads the selected unit
// afresh: an order can change it). Not covered by OpenSMACX/Thinker. The terraform orders are by their item number in the
// terraforming table:
// - by the character: a activate (the network's busy word read before the switch: set, nothing), b by the unit (an air
//   unit with a weapon but no colony plan automates a bombing run, 10; any other unit with a weapon obliterates; a former
//   builds a bunker, 14; else a base is founded or joined), q 15, B 14, E 13, f artillery for a unit that can (can_arty at
//   sea) else a farm (0), F 4, g go_to a base (0x18), G go_home, h hold, H hold ten turns, i use_ability, I go_to (-3),
//   n 12, o a convoy for a supply unit else 9, L automate (11), l sentry, p set_patrol, P the patrol orders shown or hidden
//   on every map (the original inlines toggle_patrol), U unload, r 5;
// - by the lower-case character: m 2, s 3, / explore, space skip, ] 16, [ 17, _ 18, d destroy, k 7, . 8;
// - by the key code, each returning at once: Ctrl+D designate, Ctrl+F 11, Ctrl+H go_home, Ctrl+R and Ctrl+T road_to (0x1b
//   and 0x1c), Ctrl+U upgrade, and with Ctrl+Shift the automations: A (an air unit with a weapon 12, else 3), F 6, M 5,
//   O 7, R 1, S 4, T 2, and U give_veh.
static void UI_THIS console_veh_key(struct game_console *c, int ch, int lower, int key) {
    int32_t busy = *word_at(0x93e944);
    if (*word_at(NET_GAME) && lower != 'a') {
        if (*word_at(FOCUS_ANYWAY) || busy || (*word_at(0x93e8ec) & (1 << c->player))) return;
    }
    int veh = c->veh;
    switch (ch) {
    case 'a':
        if (busy) break;
        call_activate(c, game_vehs[veh].x, game_vehs[veh].y, 1);
        break;
    case 'b': {
        int triad = veh_triad(veh), plan = veh_plan(veh);
        int armed = veh_weapon(veh)->offense != 0;
        if (triad == 2 && plan != 8 && armed) console_automate(c, veh, 10);
        else if (armed && triad != 2) console_oblit(c, veh);
        else if (plan == 9) console_terraform(c, veh, 0xe);
        else console_new_base(c, veh);
        break;
    }
    case 'q': console_terraform(c, veh, 0xf); break;
    case 'B': console_terraform(c, veh, 0xe); break;
    case 'E': console_terraform(c, veh, 0xd); break;
    case 'f':
        if (can_arty(game_vehs[veh].proto, 1)) console_arty(c, c->veh);
        else console_terraform(c, c->veh, 0);
        break;
    case 'F': console_terraform(c, veh, 4); break;
    case 'g': console_go_to(c, veh, 0x18, 0); break;
    case 'G': console_go_home(c, veh); break;
    case 'h': console_hold(c, veh, 0); break;
    case 'H': console_hold(c, veh, 10); break;
    case 'i': console_use_ability(c, veh); break;
    case 'I': console_go_to(c, veh, -3, 0); break;
    case 'n': console_terraform(c, veh, 0xc); break;
    case 'o':
        if (veh_plan(veh) == 10) console_convoy(c, veh);
        else console_terraform(c, veh, 9);
        break;
    case 'L': console_automate(c, veh, 0xb); break;
    case 'l': console_sentry(c, veh, 0); break;
    case 'p': console_set_patrol(c, veh); break;
    case 'P': console_toggle_patrol(); break;
    case 'U': console_unload(c, veh); break;
    case 'r': console_terraform(c, veh, 5); break;
    default: break;
    }
    veh = c->veh;
    switch (lower) {
    case 'm': console_terraform(c, veh, 2); break;
    case 's': console_terraform(c, veh, 3); break;
    case '/': console_explore(c, veh); break;
    case ' ': console_skip(c, veh); break;
    case ']': console_terraform(c, veh, 0x10); break;
    case '[': console_terraform(c, veh, 0x11); break;
    case '_': console_terraform(c, veh, 0x12); break;
    case 'd': console_destroy(c, veh); break;
    case 'k': console_terraform(c, veh, 7); break;
    case '.': console_terraform(c, veh, 8); break;
    default: break;
    }
    veh = c->veh;
    switch (key) {
    case 0x20044: console_designate(c, veh); break;
    case 0x20046: console_terraform(c, veh, 0xb); break;
    case 0x20048: console_go_home(c, veh); break;
    case 0x20052: console_road_to(c, veh, 0x1b); break;
    case 0x20054: console_road_to(c, veh, 0x1c); break;
    case 0x20055: console_upgrade(c, veh); break;
    case 0x30041:
        console_automate(c, veh, veh_triad(veh) == 2 && veh_weapon(veh)->offense ? 0xc : 3);
        break;
    case 0x30046: console_automate(c, veh, 6); break;
    case 0x3004d: console_automate(c, veh, 5); break;
    case 0x3004f: console_automate(c, veh, 7); break;
    case 0x30052: console_automate(c, veh, 1); break;
    case 0x30053: console_automate(c, veh, 4); break;
    case 0x30054: console_automate(c, veh, 2); break;
    case 0x30055: console_give_veh(c, veh); break;
    default: break;
    }
}

// ---- The menu commands --------------------------------------------------------------------------------------------

typedef void(UI_THIS *this2_fn)(void *self, int a, int b);
typedef void(UI_CDECL *int2_fn)(int a, int b);
typedef void(UI_THIS *mw_xyf_fn)(uint8_t *mw, int x, int y, int flag);

// The game functions menu_proc calls that Chiron has not rebuilt, at their addresses: with `this` (and up to two words),
// and cdecl with none to two words.
static void call_this(uint32_t addr, void *self) { ((this_fn)game_at(addr))(self); }
static void call_this1(uint32_t addr, void *self, int a) { ((win_int_fn)game_at(addr))(self, a); }
static void call_this2(uint32_t addr, void *self, int a, int b) { ((this2_fn)game_at(addr))(self, a, b); }
static void call_cdecl(uint32_t addr) { ((void_fn)game_at(addr))(); }
static void call_cdecl1(uint32_t addr, int a) { ((int_fn)game_at(addr))(a); }
static void call_cdecl2(uint32_t addr, int a, int b) { ((int2_fn)game_at(addr))(a, b); }

enum { GAME_FLAGS = 0x9a649c, HOTSEAT = 0x93a95c, HUMANS = 0x9a64e8, NET_QUIT = 0x93a948 };

// The two ways out (0x5c Quit, 0x5d its other entry): the question (when humans share the machine and more than one is left,
// the one that says the others play on), and on a yes the player's bit taken out of the humans' and the game saved for them
// (0x5a9eb0), the scenario's score kept (0x5abd20) when the game flags ask and no one else plays, a network game closed down,
// and the game told to quit (0x6262f0, the debug log's line). 0x5c asks the long question only in a hotseat game, 0x5d also
// in a network game (`net_counts`). Answers whether the player said yes.
static int quit_question(int net_counts) {
    uint32_t label = 0x68a7e4;
    if ((net_counts && *word_at(NET_GAME)) || *word_at(HOTSEAT)) {
        if (((int_ret_fn)game_at(0x50ba30))(*(uint8_t *)game_at(HUMANS)) > 1) label = 0x68a7d4;
    }
    if (!game_x_pop((char *)game_at(label), 0)) return 0;
    if (*word_at(HOTSEAT)) {
        *(uint8_t *)game_at(HUMANS) &= (uint8_t)~(1u << console()->player);
        call_cdecl1(0x5a9eb0, 0);
    }
    if ((*word_at(GAME_FLAGS) & 0x400) && !*word_at(HOTSEAT)) call_cdecl(0x5abd20);
    if (*word_at(NET_GAME)) {
        call_this(0x52e050, game_at(NET_DAEMON));
        call_this(0x51dd00, game_at(NET_DAEMON));
        *word_at(NET_GAME) = 0;
    }
    *word_at(QUITTING) = 1;
    ((void (*)(const char *, int, int, int))game_at(0x6262f0))((const char *)game_at(0x68a7f0), 0, 0, 0);
    return 1;
}

// GAME > Retire (0x5b, retire_game 0x514b30): the scenario's score kept first (0x5abd20) when the game flags ask (0x400), then
// the question: in a network or hotseat game the one that says the others play on when 0x50ba30 answers non-zero (the original
// passes it whether the humans' byte is above 1, not the byte as the quit question does), else the scenario's (flag 0x400) or
// the plain one. On a yes: in a hotseat game the player's bit taken out of the humans' and the game saved for them (0x5a9eb0);
// a network game closed down (the daemon's hang-up, its turn words cleared, 0x93e960 set to 0xff, the lock table cleared,
// Alpha's close, the network word cleared); the scenario's score (0x5abd10) when the flags ask; the score report (0x4acb80(1));
// unless the game flags' bit 0x10 (0x9a64c0), the player's end (quayle) and the Hall of Fame (0x44ae50(1)); the replay
// (0x5adbf0) unless a network game was closed; then 0x93a948 says whether it was not one, the game is told to end (0x9b2068)
// and the debug log has its line.
static void UI_THIS console_retire_game(struct game_console *c) {
    (void)c;
    int closed = 0;
    if (*word_at(GAME_FLAGS) & 0x400) call_cdecl(0x5abd20);
    uint32_t label;
    if ((*word_at(NET_GAME) || *word_at(HOTSEAT)) &&
        ((int_ret_fn)game_at(0x50ba30))(*(uint8_t *)game_at(HUMANS) > 1))
        label = 0x68a818;
    else
        label = *word_at(GAME_FLAGS) & 0x400 ? 0x68a828 : 0x68a838;
    if (!game_x_pop((char *)game_at(label), 0)) return;
    if (*word_at(HOTSEAT)) {
        *(uint8_t *)game_at(HUMANS) &= (uint8_t)~(1u << *word_at(0x939284));
        call_cdecl1(0x5a9eb0, 0);
    }
    if (*word_at(NET_GAME)) {
        call_this(0x52e050, game_at(NET_DAEMON));
        static const uint32_t net_words[] = {0x93e8c0, 0x93e8c4, 0x93e8c8, 0x93e8cc, 0x93e8f0, 0x93e8ec, 0x93e8fc, 0x93e8f8,
                                             0x93e90c, 0x93e938, 0x93e930, 0x93e934, 0x93e95c, 0x93e958, 0x93e8e0, 0x93e8e4,
                                             0x93e8e8, 0x93e954, 0x93e950, 0x93e940, 0x93e93c, 0x93e944, 0x93e8d0, 0x93e8d4,
                                             0x93e968, 0x93e964, 0x93e8d8, 0x93e8dc};
        for (unsigned i = 0; i < sizeof net_words / sizeof net_words[0]; i++) *word_at(net_words[i]) = 0;
        *word_at(0x93e960) = 0xff;
        *word_at(0x93e908) = 0;
        memset(word_at(0x93e910), 0, 8 * 4);
        call_this(0x5900d0, game_at(0x93e230));
        call_this(0x4e25b0, game_at(NET_DAEMON));
        *word_at(NET_GAME) = 0;
        closed = 1;
    }
    if (*word_at(GAME_FLAGS) & 0x400) call_cdecl(0x5abd10);
    call_cdecl1(0x4acb80, 1);
    if (!(*(uint8_t *)game_at(0x9a64c0) & 0x10)) {
        call_cdecl1(0x496670, *word_at(0x939284));
        call_cdecl1(0x44ae50, 1);
    }
    if (!closed) call_cdecl(0x5adbf0);
    *word_at(NET_QUIT) = !closed;
    *word_at(QUITTING) = 1;
    ((void (*)(const char *, int, int, int))game_at(0x6262f0))((const char *)game_at(0x68a848), 0, 0, 0);
}

// Governor directives (0x106, when the game flags have 0x200): the faction's four directive words (0x3e0..0x3ec of its
// faction record) shown as the list popup's checked lines (the bits of 0x9bc06c), and on an answer set from them and the
// faction's bases told (0x593310).
static void governor_directives(int faction) {
    int32_t *w = word_at(FACTION_FLAGS + FACTION_SIZE * (uint32_t)faction + 0x3e0);
    uint32_t bits = 0;
    for (int i = 0; i < 4; i++)
        if (w[i]) bits |= 1u << i;
    *word_at(0x9bc06c) = (int32_t)bits;
    if (((int (*)(char *, int, int))game_at(0x5bf3f0))((char *)game_at(0x68a8c8), 1, 0) < 0) return;
    int8_t b = *(int8_t *)game_at(0x9bc06c);
    for (int i = 0; i < 4; i++) w[i] = (b & (1 << i)) >> i;
    call_cdecl1(0x593310, faction);
}

// ---- Dialog commands ------------------------------------------------------------------------------------------------

typedef int (*square_fn)(int x, int y, int a);
// The landmark on the square (0x592550, with 1), or below 0; whether `faction` may name or erase one there (0x592650).
static int landmark_at(int x, int y) { return ((square_fn)game_at(0x592550))(x, y, 1); }
static int landmark_allowed(int x, int y, int faction) { return ((square_fn)game_at(0x592650))(x, y, faction); }
// The square given, or the map cursor's when it is off the map.
static void landmark_square(int *x, int *y) {
    if (*y < 0 || *y >= *game_map_height || *x < 0 || *x >= *game_map_width) {
        *x = cursor_x(console());
        *y = cursor_y(console());
    }
}
// The player's text from the ask popup, trimmed (0x6007b0) in the game's parse buffer: whether there is any.
static int asked_text(void) {
    ((void (*)(char *))game_at(0x6007b0))(game_parse_text);
    return strlen(game_parse_text) != 0;
}

// name_landmark (0x5162a0, menu_proc's 0x211 with (-1, -1), the map's right menu with the square): the landmark on the
// square (or the cursor's) renamed, or a new one named there. Out of the editor's view (0x9a64c0 bit 0x80) the player must
// be allowed (0x592650, at the landmark's own square when there is one), else a message. The name is asked (31 letters at
// most; the landmark's name, or the last name given (0x939fec), to start from); a cancel or an empty name does nothing. In
// a network game the change is sent as a message (0x2e03 renaming, 0x2e01 a new one) and nothing else; otherwise the name
// is copied in, or the landmark made (0x592600; with none free, the message with 64, the most there may be), and the map
// drawn again.
static void UI_THIS console_name_landmark(struct game_console *c, int x, int y) {
    (void)c;
    landmark_square(&x, &y);
    int id = landmark_at(x, y);
    if (!(*word_at(VIEW_FLAGS) & 0x80)) {
        int ok = id >= 0 ? landmark_allowed(game_landmarks[id].x, game_landmarks[id].y, *word_at(0x939284))
                         : landmark_allowed(x, y, *word_at(0x939284));
        if (!ok) {
            netmsg_for(0x68a960, 5000);
            return;
        }
    }
    typedef void (*net_text_fn)(int, int, char *, int, int, int, int);
    if (id >= 0) {
        struct landmark *lm = &game_landmarks[id];
        if (game_x_pop_ask((char *)game_at(0x68a96c), 0x1f, lm->name, 0, 0)) return;
        if (!asked_text()) return;
        if (*word_at(NET_GAME)) {
            ((net_text_fn)game_at(0x593110))(0x2e03, 0, game_parse_text, lm->x, lm->y, 0, 0);
            return;
        }
        strcpy(lm->name, game_parse_text);
        draw_map_all();
        return;
    }
    if (game_x_pop_ask((char *)game_at(0x68a978), 0x1f, (char *)game_at(0x939fec), 0, 0)) return;
    if (!asked_text()) return;
    if (*word_at(NET_GAME)) {
        ((net_text_fn)game_at(0x593110))(0x2e01, 0, game_parse_text, x, y, 0, 0);
        return;
    }
    if (((int (*)(int, int, char *))game_at(0x592600))(x, y, game_parse_text) < 0) {
        game_parse_num(0, 0x40);
        netmsg_for(0x68a984, 5000);
    }
    draw_map_all();
}

// erase_landmark (0x516490, menu_proc's 0x212 with (-1, -1), the map's right menu): the landmark on the square (or the
// cursor's) erased once the player says yes to the question that names it. No landmark there, or (out of the editor's view)
// one the player may not touch at that square: a message. In a network game the erasure is sent as a message (0x2e02);
// otherwise it is erased (0x5926f0) and the map drawn again.
static void UI_THIS console_erase_landmark(struct game_console *c, int x, int y) {
    (void)c;
    landmark_square(&x, &y);
    int id = landmark_at(x, y);
    if (id < 0) {
        netmsg_for(0x68a994, 5000);
        return;
    }
    if (!(*word_at(VIEW_FLAGS) & 0x80) && !landmark_allowed(x, y, *word_at(0x939284))) {
        netmsg_for(0x68a9a4, 5000);
        return;
    }
    game_parse_says(0, game_landmarks[id].name, -1, -1);
    if (!game_x_pop((char *)game_at(0x68a9b0), 0)) return;
    if (*word_at(NET_GAME)) {
        game_message_data(0x2e02, 0, x, y, 0, 0);
        return;
    }
    ((void (*)(int, int))game_at(0x5926f0))(game_landmarks[id].x, game_landmarks[id].y);
    draw_map_all();
}

// show_scen_objectives (0x516c50, menu_proc's 0x115; no `this` used): the scenario's objectives in a popup: the numbers
// (0x94b4c0, 0x94b4c4, the player's score (0x5ac110, with the scenario rule 0x1000) and 0x94b4d4) and the player's
// faction's names, each with its grammar words (the noun's gender, and for the third its plural), then the victory
// conditions (0x5c89b0) put in the game's text buffer as both string 4 and string 0.
static void UI_THIS console_show_scen_objectives(struct game_console *c) {
    (void)c;
    int p = *word_at(0x939284);
    game_parse_num(0, *word_at(0x94b4c0));
    game_parse_num(1, *word_at(0x94b4c4));
    game_parse_num(2, ((int (*)(int, int))game_at(0x5ac110))(p, *word_at(0x9a649c) & 0x1000));
    game_parse_num(3, *word_at(0x94b4d4));
    uint8_t *def = (uint8_t *)&game_faction_defs[p];
    *game_parse_plural = 0;
    *game_parse_gender = *(int32_t *)def;
    game_parse_says(1, (char *)def + 0x4c, -1, -1);
    *game_parse_plural = 0;
    *game_parse_gender = *(int32_t *)def;
    game_parse_says(2, (char *)def + 0x34, -1, -1);
    *game_parse_gender = *(int32_t *)(def + 0x2fc);
    *game_parse_plural = *(int32_t *)(def + 0x300);
    game_parse_says(3, (char *)def + 0x2e4, -1, -1);
    game_battle_text[0] = 0;
    ((void (*)(char *))game_at(0x5c89b0))(game_battle_text);
    game_parse_says(4, game_battle_text, -1, -1);
    game_parse_says(0, game_battle_text, -1, -1);
    game_x_pop2((char *)game_at(0x68aa18), (char *)game_at(0x68aa0c), 0);
}

// Section G's commands (defined before on_key_click), for the editor's keys.
static void UI_THIS console_show_movies(struct game_console *c);

// ---- The keyboard (on_key_click) ------------------------------------------------------------------------------------

// load_proc (0x51bba0; from Ctrl+L, Ctrl+Shift+L, Ctrl+Shift+F7 in the editor and menu_proc's 0x5a and 0x61a): the base screen
// closed, then, unless a network or hotseat game is on without the debug flag (0x1000 of the view flags), the load dialog
// (0x5aaab0, `editor` and `a` passed on); when a game was loaded (the dialog answers 0) the game set up for it (0x58ee60, or, when
// 0x9b2074 is set, 0x58f450 and, if that answers, the process ended with code 3), and for the editor's load everything made
// visible and the maps drawn again; the menu bar updated for the selected unit.
static void UI_THIS console_load_proc(struct game_console *c, int editor, int a) {
    call_this(0x41a4c0, game_at(BASEWIN));
    if (*word_at(NET_GAME) && !(*word_at(VIEW_FLAGS) & 0x1000)) return;
    if (*word_at(HOTSEAT) && !(*word_at(VIEW_FLAGS) & 0x1000)) return;
    if (((int (*)(int, int))game_at(0x5aaab0))(editor, a)) return;
    if (*word_at(0x9b2074)) {
        if (((int (*)(int, int))game_at(0x58f450))(1, 0)) {
            call_cdecl1(0x644dff, 3);  // exit(3): does not come back (the original would go on to 0x58ee60 with 3)
            call_cdecl1(0x58ee60, 3);
        }
    } else {
        call_cdecl1(0x58ee60, 0);
    }
    if (editor) {
        *word_at(VIEW_FLAGS) |= 0xe0;
        call_cdecl(0x5fcbb0);
        draw_map_all();
        *word_at(0x90d91c) |= 4;
        ((win_fn)game_at(0x5d5a70))(game_at(WORLD_WIN));
    }
    call_menu_update(c, c->veh);
}

enum {
    REPORT_IF = 0x885f38, SCREEN_KIND = 0x7ae778, SCREEN = 0x7d392c,  // the report pane; the screen shown and each screen's kind
    NETMSG_MAIN = 0x805338, NETMSG_OTHER = 0x7fff80,
    MAIN_IFACE = 0x7ae820, IFACE_GROUPS = 0x7cd098, IFACE_GROUP = 0x7cd11c,  // MainInterface, its button group and the one down
    ALPHANET = 0x9380dc,       // a window on_key_click closes and whose visibility it reads (thiscall 0x403830 closes it)
    DATALINK = 0x7fd648, DATALINK_ON = 0x7fe06c,
    DIR_DX = 0x66ef50, DIR_DY = 0x66ef74,  // the eight directions' steps (dir 0 north-east, clockwise)
    AUTO_PLAY_TIMER = 0x939e88, DEBUG_SCALE = 0x68a5c8, DEBUG_BUF = 0x9b86a0,
};

typedef void(UI_CDECL *say5_fn)(const char *a, const char *b, int c, int d, int e);
typedef int(UI_THIS *time_start_fn)(void *t, uint32_t callback, int a, int period, int b);
typedef void(UI_THIS *base_key_fn)(void *w, int a, int b);
typedef void(UI_THIS *net_order_fn)(void *d, int veh, int dir);
typedef int(UI_CDECL *sum_fn)(const void *p, int n, int seed);
typedef void(UI_THIS *log_name_fn)(void *log, const char *name);
typedef void(UI_THIS *log_line_fn)(void *log, const char *s, const char *a, int b, int c, int d);

static int visible(uint32_t win) { return ((this_fn)game_at(0x5f7e90))(game_at(win)); }
static int edit_lock(struct game_console *c) { return ((this_fn)game_at(0x4e1f40))(c); }
static void basewin_call(uint32_t addr) { call_this(addr, game_at(BASEWIN)); }

// The game's debug log file (the class at 0x625fb0..0x626190: a file name and a flag that stops the writing), a local of
// on_key_click's that only the editor's sync dump uses; its destructor (0x626020) frees the name.
struct key_log {
    char *name;
    int32_t off;
};
static void log_line(struct key_log *l, const char *s, const char *a, int b) {
    ((log_line_fn)game_at(0x6260f0))(l, s, a, b, 0, 0);
}
static void log_text(struct key_log *l, uint32_t addr) { log_line(l, (const char *)game_at(addr), NULL, 0); }

// The dump's line buffer (0x9b86a0) as the original builds it with _itoa and strcat.
static char *dump_buf(void) { return (char *)game_at(DEBUG_BUF); }
static void dump_num(int v) {
    char t[16];
    snprintf(t, sizeof t, "%d", v);
    strcat(dump_buf(), t);
}
static void dump_str(const char *s) { strcat(dump_buf(), s); }
static void dump_text(uint32_t addr) { dump_str((const char *)game_at(addr)); }
static int dump_sum(const void *p, int n, int seed) { return ((sum_fn)game_at(0x539090))(p, n, seed) & 0xff; }
// "<value><label>" as a line of its own.
static void dump_value(struct key_log *l, int v, uint32_t label) {
    dump_buf()[0] = 0;
    dump_num(v);
    dump_text(label);
    log_line(l, dump_buf(), NULL, 0);
}
// "<value><label><index>".
static void dump_indexed(struct key_log *l, int v, uint32_t label, int k) {
    dump_buf()[0] = 0;
    dump_num(v);
    dump_text(label);
    dump_num(k);
    log_line(l, dump_buf(), NULL, 0);
}
static const char *faction_noun(int f) { return (const char *)game_at(0x946d54 + 0x59c * (uint32_t)f); }
static const char *proto_name(int p) { return (const char *)game_at(0x9ab868 + 0x34 * (uint32_t)p); }
static uint8_t *base_rec(int b) { return (uint8_t *)game_at(0x97d040 + 0x134 * (uint32_t)b); }

// The sync dump (! in the editor with the debug flag 0x1000): a file named after the player's faction (its name from the
// labels 0x68ab04 and 0x68ab10), emptied, then the checksums and fields of every base, the factions 1 to 7, every unit, every map
// square, and again every base and unit field by field; the log is then stopped and the debug message 0x68ad14 shown.
static void sync_dump(struct key_log *l, int player) {
    char *buf = dump_buf();
    buf[0] = 0;
    dump_text(0x68ab04);
    dump_num(player);
    dump_text(0x68ab10);
    ((log_name_fn)game_at(0x626040))(l, buf);
    call_this(0x6260d0, l);
    l->off = 0;
    log_text(l, 0x68ab18);
    for (int i = 0; i < *word_at(0x9a64cc); i++) {
        uint8_t *b = base_rec(i);
        int h = dump_sum(b, 7, 0);
        h = dump_sum(b + 0x3c, 4, h);
        h = dump_sum(b + 0x40, 4, h);
        h = dump_sum(b + 0x4c, 4, h);
        h = dump_sum(b + 0x50, 4, h);
        h = dump_sum(b + 0x78, 4, h);
        h = dump_sum(b + 0x84, 8, h);
        h = dump_sum(b + 0x8c, 9, h);
        buf[0] = 0;
        dump_num(h);
        dump_text(0x68ab28);
        dump_num(i);
        log_line(l, buf, (const char *)b + 0x13, h);
    }
    log_text(l, 0x68ab30);
    log_text(l, 0x68ab34);
    // The factions 1 to 7: a pointer into the faction rules (0x9472e8 for faction 1, whose name is 0x18 before it) and one
    // into the faction's data (0x96ee78 for faction 1). Each name is shown after the original copies its rules' first 8 bytes
    // to 0x9bbfec, as it does for each of the eight factions' names in the tables below.
    static const struct {
        int32_t off;
        uint32_t label;
    } tables[] = {{-0x3b4, 0x68ab98}, {-0x394, 0x68aba8}, {-0x374, 0x68abb8}, {-0x314, 0x68abc8},
                  {-0x334, 0x68abd8}, {-0x354, 0x68abe4}, {-0x280, 0x68abf4}};
    for (int f = 1; f < 8; f++) {
        uint8_t *def = (uint8_t *)game_at(0x9472e8 + 0x59c * (uint32_t)(f - 1));
        uint8_t *fac = (uint8_t *)game_at(0x96ee78 + 0x20cc * (uint32_t)(f - 1));
        log_text(l, 0x68ab48);
        *word_at(0x9bbfec) = ((int32_t *)def)[0];
        *word_at(0x9bbff0) = ((int32_t *)def)[1];
        log_line(l, (const char *)def - 0x18, NULL, 0);
        dump_value(l, *(int32_t *)(fac - 4), 0x68ab4c);
        dump_value(l, *(int32_t *)fac, 0x68ab58);
        dump_value(l, *(int32_t *)(fac + 0x98), 0x68ab68);
        dump_value(l, *(int32_t *)(fac - 0x1ac), 0x68ab70);
        dump_value(l, *(int32_t *)(fac - 0x2a8), 0x68ab78);
        for (int k = 0; k < 4; k++) dump_indexed(l, ((int32_t *)(fac - 0x1a4))[k], 0x68ab84, k);
        for (int k = 0; k < 4; k++) dump_indexed(l, ((int32_t *)(fac + 0x43c))[k], 0x68ab8c, k);
        for (unsigned t = 0; t < sizeof tables / sizeof tables[0]; t++) {
            for (int g = 0; g < 8; g++) {
                uint8_t *gdef = (uint8_t *)game_at(0x946d4c + 0x59c * (uint32_t)g);
                int v = tables[t].off == -0x314 ? ((int8_t *)(fac - 0x314))[g] : ((int32_t *)(fac + tables[t].off))[g];
                buf[0] = 0;
                dump_num(v);
                dump_text(tables[t].label);
                *word_at(0x9bbfec) = ((int32_t *)gdef)[0];
                *word_at(0x9bbff0) = ((int32_t *)gdef)[1];
                dump_str((const char *)gdef - 0x18);
                log_line(l, buf, NULL, 0);
            }
        }
    }
    log_text(l, 0x68ac04);
    log_text(l, 0x68ac08);
    for (int v = 0; v < *word_at(VEH_TOTAL); v++) {
        uint8_t *u = (uint8_t *)&game_vehs[v];
        int h = dump_sum(u, 2, 0);
        h = dump_sum(u + 2, 2, h);
        h = dump_sum(u + 0xa, 3, h);
        h = dump_sum(u + 0x24, 1, h);
        h = dump_sum(u + 0x28, 1, h);
        h = dump_sum(u + 0x2e, 2, h);
        buf[0] = 0;
        dump_num(h);
        dump_text(0x68ac18);
        dump_num(v);
        dump_text(0x682e94);
        dump_str(faction_noun(u[0xe]));
        dump_text(0x682820);
        dump_str(proto_name(*(int16_t *)(u + 0xa)));
        log_line(l, buf, NULL, h);
    }
    log_text(l, 0x68ac20);
    log_text(l, 0x68ac24);
    uint8_t *sq = *(uint8_t **)game_at(MAP_SQUARES);
    for (int y = 0; y < *game_map_height; y++) {
        for (int x = y & 1; x < *game_map_width; x += 2, sq += 0x2c) {
            int h = dump_sum(sq, 1, 0);
            h = dump_sum(sq + 3, 1, h);
            h = dump_sum(sq + 8, 4, h);
            h = dump_sum(sq + 1, 1, h);
            h = dump_sum(sq + 7, 1, h);
            h = dump_sum(sq + 0xc, 1, h);
            buf[0] = 0;
            dump_num(h);
            dump_text(0x68ac34);
            dump_num(x);
            dump_text(0x68ac38);
            dump_num(y);
            dump_text(0x68ac3c);
            log_line(l, buf, NULL, h);
        }
    }
    log_text(l, 0x68ac40);
    log_text(l, 0x68ac44);
    for (int i = 0; i < *word_at(0x9a64cc); i++) {
        uint8_t *b = base_rec(i);
        log_text(l, 0x68ac58);
        buf[0] = 0;
        dump_num(i);
        dump_text(0x682820);
        dump_str((const char *)b + 0x13);
        log_line(l, buf, NULL, 0);
        dump_value(l, *(int16_t *)b, 0x68ac5c);
        dump_value(l, *(int16_t *)(b + 2), 0x68ac60);
        dump_value(l, (int8_t)b[6], 0x68ac64);
        dump_value(l, b[5], 0x68ac6c);
        dump_value(l, *(int32_t *)(b + 0x3c), 0x68ac74);
        dump_value(l, *(int32_t *)(b + 0x40), 0x68ac80);
        dump_value(l, *(int32_t *)(b + 0x4c), 0x68ac8c);
        dump_value(l, *(int32_t *)(b + 0x50), 0x68ac98);
        dump_value(l, *(int32_t *)(b + 0x78), 0x68aca0);
        dump_value(l, *(int32_t *)(b + 0x84), 0x68aca8);
        dump_value(l, *(int32_t *)(b + 0x88), 0x68acb0);
        for (int k = 0; k < 9; k++) dump_indexed(l, b[0x8c + k], 0x68acb8, k);
    }
    log_text(l, 0x68acc0);
    log_text(l, 0x68acc4);
    for (int v = 0; v < *word_at(VEH_TOTAL); v++) {
        uint8_t *u = (uint8_t *)&game_vehs[v];
        log_text(l, 0x68acd8);
        buf[0] = 0;
        dump_num(v);
        dump_text(0x682820);
        dump_str(faction_noun(u[0xe]));
        dump_text(0x682820);
        dump_str(proto_name(*(int16_t *)(u + 0xa)));
        log_line(l, buf, NULL, 0);
        dump_value(l, *(int16_t *)u, 0x68acdc);
        dump_value(l, *(int16_t *)(u + 2), 0x68ace0);
        dump_value(l, *(int16_t *)(u + 0xa), 0x68ace4);
        dump_value(l, u[0xe], 0x68acec);
        dump_value(l, u[0x10], 0x68acf4);
        dump_value(l, u[0x24], 0x68acfc);
        dump_value(l, u[0x28], 0x68ad04);
        dump_value(l, *(int16_t *)(u + 0x2e), 0x68ad0c);
    }
    l->off = 1;
    game_danger((const char *)game_at(0x68ad14), (char *)game_at(0x939ff0), 0, 0, 0);
}

// @ in the editor: a test of random odds that never ends (the original has no way out of the loop: the game hangs, running its
// message pump once a round). Rounds of 30 against 20 are drawn with odds `chance` (from 160) to 48; each finished set of four
// raises the chance by half once, and the sets start over.
static void __attribute__((noreturn)) odds_test(void) {
    int half = 0, chance = 0xa0, outer = 1, sets = 4, left = 0x1e, right = 0x14;
    for (;;) {
        while (left) {
            if (!right) break;
            int r1 = game_rnd(chance);
            int r2 = game_rand() % 0x30;
            if (r1 > r2) right--;
            else left--;
        }
        if (left) {
            if (chance + 0x2f <= 0 || game_rand() % (chance + 0x30) < 0x30) {
                if (!half) {
                    half = 1;
                    chance += chance / 2;
                }
            }
            if (--sets > 0) {
                right = 0x14;
            } else {
                sets = 4, outer = 1, left = 0x1e, right = 0x14, chance = 0xa0;
            }
        } else if (--outer > 0) {
            left = 0x1e, half = 0, chance = 0xa0;
        } else {
            sets = 4, outer = 1, left = 0x1e, right = 0x14, half = 0, chance = 0xa0;
        }
        game_do_task();
    }
}

// & in the editor: the units checked. Without the debug flag (and outside a network game), a unit off the map is killed
// (0x5c08c0) and one that is its own neighbour in a stack is taken off its square and put back (0x5bffa0, 0x5c0080), each with
// a debug message, and a last message if any was; with it, each unit that is its own neighbour is reported (its faction, design
// and square). Both walk the units with the Console's selected unit word as the index, as the original does: it is left at -1 or
// at the unit count.
static void check_units(struct game_console *c) {
    char *dbg = (char *)game_at(0x939ff0);
    if (*word_at(VIEW_FLAGS) & 0x1000) {
        for (c->veh = 0; c->veh < *word_at(VEH_TOTAL); c->veh++) {
            int v = c->veh;
            struct veh *u = &game_vehs[v];
            if (u->prev_in_stack != v && u->next_in_stack != v) continue;
            char *buf = dump_buf();
            buf[0] = 0;
            dump_str(faction_noun(u->faction));
            dump_text(0x682820);
            dump_str(proto_name(u->proto));
            dump_text(0x682820);
            dump_text(0x68aaec);
            dump_num(game_vehs[c->veh].x);
            dump_text(0x68aaf0);
            dump_num(game_vehs[c->veh].y);
            dump_text(0x68aaf4);
            v = c->veh;
            game_danger((const char *)game_at(0x68aaf8), buf, v, game_vehs[v].prev_in_stack, game_vehs[v].next_in_stack);
        }
        return;
    }
    if (*word_at(NET_GAME)) return;
    int bad = 0;
    for (c->veh = *word_at(VEH_TOTAL) - 1; c->veh >= 0; c->veh--) {
        int v = c->veh;
        int y = game_vehs[v].y, x = game_vehs[v].x;
        if (y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width) continue;
        call_cdecl1(0x5c08c0, v);
        game_danger((const char *)game_at(0x68aac0), dbg, 0, 0, 0);
        bad = 1;
    }
    for (c->veh = *word_at(VEH_TOTAL) - 1; c->veh >= 0; c->veh--) {
        int v = c->veh;
        if (game_vehs[v].prev_in_stack != v && game_vehs[v].next_in_stack != v) continue;
        int x = game_vehs[v].x, y = game_vehs[v].y;
        call_cdecl1(0x5bffa0, v);
        ((void (*)(int, int, int))game_at(0x5c0080))(c->veh, x, y);
        game_danger((const char *)game_at(0x68aad0), dbg, 0, 0, 0);
        bad = 1;
    }
    if (bad) game_danger((const char *)game_at(0x68aae0), dbg, 0, 0, 0);
}

// The editor's view switched (y in the editor, menu_proc's 0x601): everything visible (0x80) toggled, the editor's pane shown
// or hidden (slots 4 and 8 of 0x7b0cb8), the maps and panels drawn again. on_key_click's copy first recounts what each faction
// sees (0x592a80).
static void editor_view(int recount) {
    int32_t v = *word_at(VIEW_FLAGS) ^ 0x80;
    *word_at(VIEW_FLAGS) = v;
    void *pane = game_at(0x7b0cb8);
    if ((v & 0x80) && (v & 0x40)) UI_VCALL(void(UI_THIS *)(void *, int), pane, 4, 0);
    else UI_VCALL(void(UI_THIS *)(void *), pane, 8);
    if (recount) call_cdecl(0x592a80);
    draw_map_all();
    ((win_fn)game_at(0x5d5a70))(game_at(WORLD_WIN));
    call_cdecl(0x58ee50);
    info_change(0);
    status_redraw();
    main_caption();
}

// Ctrl+Shift+F2 in the editor: every tech the player lacks whose prerequisites are set (not below -1) given (0x50ba00), each
// counted twice into the faction's word 0x35c (the original's second count is behind a test of the tech's address that always
// holds); with none to give, the word set to 1 and all 89 techs taken away.
static void editor_all_techs(int player) {
    int given = 0;
    int32_t *count = word_at(FACTION_FLAGS + FACTION_SIZE * (uint32_t)player + 0x35c);
    for (int t = 0; t < 88; t++) {
        if (((int (*)(int, int))game_at(0x5b9f20))(t, player)) continue;
        int32_t *preq = word_at(0x94f37c + 0x2c * (uint32_t)t);
        if (preq[0] < -1 || preq[1] < -1) continue;
        given++;
        int32_t a, b;
        ((void (*)(int, int32_t *, int32_t *))game_at(0x50ba00))(t, &a, &b);
        game_tech_achieved[t] |= (uint8_t)(1u << player);
        (*count)++;
        (*count)++;
    }
    if (given) return;
    *count = 1;
    for (int t = 0; t < 0x59; t++) game_tech_achieved[t] &= (uint8_t)~(1u << player);
}

// The editor's commands by key (key codes with 0x10000 for Shift, 0x20000 for Ctrl, 0x40000 for Alt).
static void editor_key(struct game_console *c, int key) {
    switch (key) {
    case 0x10070: call_this(0x4ded00, c); break;
    case 0x10071: call_cdecl1(0x5be530, c->player); break;
    case 0x10072: call_this(0x4df4f0, c); break;
    case 0x10073: call_this(0x4e0120, c); break;
    case 0x10074: call_this(0x4e0210, c); break;
    case 0x10075: call_this(0x4e05e0, c); break;
    case 0x10076: call_cdecl(0x5adbf0); break;
    case 0x10077: console_show_movies(c); break;
    case 0x10078: call_this(0x4db870, c); break;
    case 0x10079: call_this(0x4dc230, c); break;
    case 0x1007a: call_this(0x4dc520, c); break;
    case 0x1007b: call_this(0x4dccc0, c); break;
    case 0x20071: call_this(0x4dfad0, c); break;
    case 0x20074: call_this(0x4e09e0, c); break;
    case 0x20075: call_this(0x4e09b0, c); break;
    case 0x20076: call_cdecl1(0x5a9eb0, 1); break;
    case 0x20077: call_this(0x4dbc40, c); break;
    case 0x20078: call_this(0x4dbd20, c); break;
    case 0x30070: call_this1(0x4dda50, c, -1); break;
    case 0x30071: editor_all_techs(c->player); break;
    case 0x30072: call_this(0x4dd6f0, c); break;
    case 0x30074: call_this(0x4e0a00, c); break;
    case 0x30075: call_this(0x4e0290, c); break;
    case 0x30076: console_load_proc(c, 1, 0); break;
    case 0x30077: call_this(0x4dbb40, c); break;
    case 0x30078: call_this(0x4dbfb0, c); break;
    case 0x30079: call_this(0x4e1f70, c); break;
    case 0x3007b: call_this(0x4dc860, c); break;
    case 0x40008: call_this(0x4e1f20, c); break;
    default: break;
    }
}

// The editor's keys by character: 1 to 5 the paint modes (0x4e0a50), 6 to 0 the terrain, brush, climate, generate and fast
// commands, and with the debug flag $, % and * switching the main map's flags 4, 0x2000 and 0x10000 (every map drawn again
// after any of the three, flag or no flag). Every key ends with the world map drawn again (its flag 4 set).
static void editor_char(struct game_console *c, int lower) {
    uint32_t bit = 0;
    switch (lower) {
    case '1': case '2': case '3': case '4': case '5': call_this1(0x4e0a50, c, lower - '1'); break;
    case '6': call_this(0x4e0b00, c); break;
    case '7': call_this(0x4e0ea0, c); break;
    case '8': call_this(0x4e0fa0, c); break;
    case '9': call_this(0x4e0fd0, c); break;
    case '0': call_this(0x4e10c0, c); break;
    case '$': bit = 4; goto flag;
    case '%': bit = 0x2000; goto flag;
    case '*': bit = 0x10000;
    flag:
        if (*word_at(VIEW_FLAGS) & 0x1000) *mw_word(console_map(), MAPWIN_FLAGS) ^= (int32_t)bit;
        draw_map_all();
        break;
    default: break;
    }
    *word_at(0x90d91c) |= 4;
    ((win_fn)game_at(0x5d5a70))(game_at(WORLD_WIN));
}

// ; in the editor with the debug flag: a faction number asked for (0x5bfd10, label 0x68aab0, the last one given), its bit
// cleared in 0x9a64a4 and the faction handed to 0x5230e0.
static void editor_pick_faction(void) {
    if (((int (*)(const char *, int, int))game_at(0x5bfd10))((const char *)game_at(0x68aab0), *word_at(0x939fcc), 0)) return;
    int f = ((int (*)(const char *))game_at(0x645da7))((const char *)game_at(0x9bb5e8));
    *word_at(0x939fcc) = f;
    *word_at(0x9a64a4) &= ~(1 << f);
    ((void (*)(int, int, int, int))game_at(0x5230e0))(f, 0, 1, 0);
}

// What the base screen does with a key while it is up (the rest of on_key_click then runs only after the keys it does not
// take): Return and Escape close it; PageUp, Left and the keypad's 4 and 9 go to the previous base, PageDown, Right and the
// keypad's 3 and 6 to the next; by character the digits and p and c pick a production line (0x417040; refused when another
// faction's network turn has the base locked), h the hurry (not when locked), , < and . > n the previous and next base, r
// 0x41a2b0, and in the editor e 0x41c7a0 and - _ + = the base's size down to 1 or up to 99. Answers 1 when the key was taken
// whole, 0 when on_key_click goes on with its "handled" flag set.
static int basewin_key(int lower, int key, int locked) {
    switch (key) {
    case 0xd: case 0x1b: basewin_call(0x41a4c0); return 1;
    case 0x21: case 0x25: case 0x64: case 0x69: basewin_call(0x41a010); return 1;
    case 0x22: case 0x27: case 0x63: case 0x66: basewin_call(0x41a160); return 1;
    default: break;
    }
    int refused = locked && (!*word_at(0x93a934) || (*word_at(0x93e8f0) & (1 << console()->player)));
    if (lower >= '0' && lower <= '9') {
        if (!refused) ((base_key_fn)game_at(0x417040))(game_at(BASEWIN), lower - '0', 0);
        return 1;
    }
    int8_t *size;
    switch (lower) {
    case 'p': case 'c':
        if (!refused) ((base_key_fn)game_at(0x417040))(game_at(BASEWIN), 0, 0);
        return 1;
    case 'h':
        if (!locked) basewin_call(0x418df0);
        return 1;
    case ',': case '<': basewin_call(0x41a010); return 1;
    case '.': case '>': case 'n': basewin_call(0x41a160); return 1;
    case 'r': basewin_call(0x41a2b0); return 1;
    case 'e':
        if (*word_at(VIEW_FLAGS) & 0x40) basewin_call(0x41c7a0);
        return 1;
    case '-': case '_':
        if (!(*word_at(VIEW_FLAGS) & 0x40)) break;
        basewin_call(0x415dd0);
        size = *(int8_t **)game_at(0x90ea30) + 6;
        if (*size <= 1) break;
        (*size)--;
        call_this1(0x416d90, game_at(BASEWIN), 0);
        break;
    case '+': case '=':
        if (!(*word_at(VIEW_FLAGS) & 0x40)) break;
        basewin_call(0x415dd0);
        size = *(int8_t **)game_at(0x90ea30) + 6;
        if (*size >= 0x63) break;
        (*size)++;
        call_this1(0x416d90, game_at(BASEWIN), 0);
        break;
    default: break;
    }
    return 0;
}

// A key while a pick on the map waits for a square (the patrol's, kind 1, in map window 0x68a5cc; or kind 8 on the main map with
// its word 0x1dd80 set): j switches the window's word 0x1dd84; g or Space adds a waypoint (counting 1 to 3 and round again for an
// automated unit with a goal, else starting the patrol's list or adding to it until the fourth, which ends it); the window then
// sees the mouse move again (slot 0x44) where it is. Answers 1 when the key was taken; any other key in the patrol's pick ends
// the unit's patrol (state bits 0x2000000 and 0x200, its order), and 0 is answered.
static void pick_mouse_again(uint8_t *mw, int lines) {
    int32_t px, py;
    win_get_mouse_pos(mw_win(mw), &px, &py);
    if (lines) *mw_word(mw, 0x1de10) = -1;
    *mw_word(mw, 0x1de0c) = -1;
    UI_VCALL(void(UI_THIS *)(void *, int, int), mw_win(mw), 0x44, px, py);
}
static int pick_key(struct game_console *c, int lower) {
    int vm = c->veh_mode;
    int gw = *word_at(0x68a5cc);
    if (c->cursor_type == 1 && gw >= 0 && c->veh >= 0 && vm) {
        if (lower == 'j') {
            uint8_t *mw = map_win(gw);
            *mw_word(mw, 0x1dd84) = !*mw_word(mw, 0x1dd84);
            int32_t px, py;
            win_get_mouse_pos(mw_win(mw), &px, &py);
            UI_VCALL(void(UI_THIS *)(void *, int, int), mw_win(map_win(gw)), 0x44, px, py);
            return 1;
        }
        struct veh *u = &game_vehs[c->veh];
        if (lower == 'g' || lower == ' ') {
            if ((u->state & 0x1000200) == 0x1000200) {
                u->waypoint_count = u->waypoint_count < 3 ? u->waypoint_count + 1 : 0;
            } else if (!(u->state & 0x2000000)) {
                u->state |= 0x2000000;
                game_vehs[c->veh].patrol_point = 0;
                game_vehs[c->veh].waypoint_count = 1;
            } else {
                u->waypoint_count++;
                if (game_vehs[c->veh].waypoint_count >= 4) {
                    game_vehs[c->veh].state &= ~0x2000000u;
                    game_vehs[c->veh].waypoint_count = 0;
                }
            }
            pick_mouse_again(map_win(gw), 1);
            return 1;
        }
        u->state &= 0xfdfffdffu;
        game_vehs[c->veh].order = 0;
    }
    if (c->cursor_type == 8 && *mw_word(c->map, 0x1dd80) && c->veh >= 0 && vm && (lower == ' ' || lower == 'g')) {
        struct veh *u = &game_vehs[c->veh];
        u->waypoint_count = u->waypoint_count < 3 ? u->waypoint_count + 1 : 0;
        pick_mouse_again(console_map(), 0);
        return 1;
    }
    return 0;
}

// The debug view (~ outside the editor, after enough presses: the count 0x68a5c8 starts at -1, : makes it 0, and outside a
// network game each ~ counts one up to 4; a network game needs four): the debug flag 0x1000 switched (in a network game with
// everything made visible as well, unless 0x20 is set), what each faction sees recounted and everything drawn again.
static void debug_view(int lower) {
    int32_t *n = word_at(DEBUG_SCALE);
    if (lower == ':') {
        if (*n == -1) *n = 0;
        return;
    }
    if (lower != '~') return;
    if (!(*word_at(VIEW_FLAGS) & 0x60)) {
        int v = *n;
        if (v == -1) {
            if (!*word_at(NET_GAME)) *n = ++v;
        } else if (v < 4) {
            *n = ++v;
        }
        if (v < (*word_at(NET_GAME) ? 4 : 0)) return;
    }
    int32_t f = *word_at(VIEW_FLAGS) ^ 0x1000;
    *word_at(VIEW_FLAGS) = f;
    if (*word_at(NET_GAME) && (f & 0x1000) && !(f & 0x20)) *word_at(VIEW_FLAGS) = f | 0xa0;
    call_cdecl(0x592a80);
    draw_map_all();
    ((win_fn)game_at(0x5d5a70))(game_at(WORLD_WIN));
    info_change(0);
    status_redraw();
    main_caption();
}

// Return (or Shift+Return) on the map: with the view flag 2 (outside the edit lock) the network turn's two words cleared; else
// the base at the cursor, if it is the player's, or seen by the player (its bit in the base's byte 0xa) or everything is shown,
// and, for another faction's base when not everything is shown, if the player may look in (0x55bc00), opened in the base screen.
static void return_key(struct game_console *c) {
    if ((*word_at(VIEW_FLAGS) & 2) && !edit_lock(c)) {
        c->turn_state = 0;
        c->word_23be8 = 0;
        return;
    }
    int b = game_base_at(cursor_x(c), cursor_y(c));
    if (b < 0) return;
    uint8_t *rec = base_rec(b);
    int f = rec[4];
    if (f != c->player && !(rec[0xa] & (1u << c->player)) && !(*word_at(VIEW_FLAGS) & 0x80)) return;
    if (!(*word_at(VIEW_FLAGS) & 0x80) && f != console()->player && !((int_ret_fn)game_at(0x55bc00))(f)) return;
    call_this2(0x41a920, game_at(BASEWIN), b, 0);
}

// Pause: in a network game, a pause asked for (0x592ee0 with 0x4c01) when the player's bit is in 0x93e8e0; otherwise, when the
// game's settings (0x9a681c bit 0x10) forbid a pause, the message 0x68ad34, else a pause given (0x4c00); either way the datalink
// panel told (0x479330).
static void pause_key(int player) {
    typedef void (*net_send_fn)(int, int, int, int, int, int);
    if (!*word_at(NET_GAME)) return;
    if (*word_at(0x93e8e0) & (1 << player)) {
        ((net_send_fn)game_at(0x592ee0))(0x4c01, 0, 0, 0, 0, 0);
    } else if (*(uint8_t *)game_at(0x9a681c) & 0x10) {
        game_netmsg_pop(game_at(NETMSG_MAIN), (char *)game_at(0x68ad34), 5000, 0, NULL);
    } else {
        ((net_send_fn)game_at(0x592ee0))(0x4c00, 0, 0, 0, 0, 0);
    }
    call_this1(0x479330, game_at(DATALINK), 0);
}

// The credits (Ctrl+F4, menu_proc's 0x751): the two pictures' slots set (0x625ec0) and the movie played (0x48c0a0).
static void show_credits(void) {
    typedef void(UI_CDECL * str_fn)(int slot, int s, int a, int b);
    ((str_fn)game_at(0x625ec0))(0, *word_at(0x691870), -1, -1);
    ((str_fn)game_at(0x625ec0))(1, *word_at(0x691874), -1, -1);
    ((void(UI_CDECL *)(int, const char *, int, const char *, int))game_at(0x48c0a0))(
        *word_at(0x691b0c), (const char *)game_at(0x68aa8c), 0, (const char *)game_at(0x68aa7c), 0);
}

// Shift and an arrow (or the keypad's 8, 6, 2, 4) scrolls the main map a third of its view (rounded up, at least none) up,
// right, down or left: up no farther than its top margin (0x1dda8), down no farther than the map's bottom, sideways round a map
// that wraps.
static void scroll_map(int which) {
    uint8_t *mw = console_map();
    int32_t cx = *mw_word(mw, MAPWIN_CENTER_X), cy = *mw_word(mw, MAPWIN_CENTER_Y);
    int nx = cx, ny = cy;
    if (which == 0 || which == 2) {
        int d = (*mw_word(mw, 0x1ddd0) + 2) / 3;
        int lim = which == 0 ? *mw_word(mw, 0x1dda8)
                             : *game_map_height - 2 * *mw_word(mw, 0x1ddd8) - *mw_word(mw, 0x1dda8) + 1;
        if (d < 0 || lim < 0) d = 0;
        else if (d > lim) d = lim;
        ny = which == 0 ? cy - d : cy + d;
        if (ny == cy) return;
    } else {
        int d = (*mw_word(mw, 0x1ddcc) + 2) / 3;
        nx = which == 1 ? cx + d : cx - d;
        if (!(*(uint8_t *)game_at(0x94988c) & 1)) {
            if (nx < 0) nx += *game_map_width;
            else if (nx >= *game_map_width) nx -= *game_map_width;
        }
        if (nx == cx) return;
    }
    ((mw_center_fn)game_at(0x46b1f0))(mw, nx, ny, 1);
}

// The direction of a key on the map (0 north-east, clockwise to 7 north): PageUp 0, Right 1, PageDown 2, Down 3, End 4, Left 5,
// Home 6, Up 7, and the keypad's 9 6 3 2 1 4 7 8 the same way; -1 for any other key. `key` has Ctrl's and Shift's bits taken
// off when Ctrl is down (Shift alone keeps its bit, for the scrolling keys).
int console_key_dir(int key) {
    switch (key) {
    case 0x21: case 0x69: return 0;
    case 0x27: case 0x66: return 1;
    case 0x22: case 0x63: return 2;
    case 0x28: case 0x62: return 3;
    case 0x23: case 0x61: return 4;
    case 0x25: case 0x64: return 5;
    case 0x24: case 0x67: return 6;
    case 0x26: case 0x68: return 7;
    default: return -1;
    }
}

// Shift and a scrolling key: 0 up (Shift+Up, Shift and the keypad's 8), 1 right, 2 down, 3 left; -1 for any other key.
int console_key_scroll(int key) {
    switch (key) {
    case 0x10026: case 0x10068: return 0;
    case 0x10027: case 0x10066: return 1;
    case 0x10028: case 0x10062: return 2;
    case 0x10025: case 0x10064: return 3;
    default: return -1;
    }
}

// A direction key: a unit in unit mode moves (Ctrl gives it a move order of one step, order 0x19 with the direction and its
// square as the waypoint; a move is refused while the network daemon is busy, 0x52dc70, or the unit is not ready, which clears
// the turn's state word; else the network daemon's order 0x531780); under the edit lock unit mode is left first; outside unit
// mode the cursor steps that way (round a map that wraps) and the main map follows it.
static void dir_key(struct game_console *c, int dir, int ctrl, int locked) {
    if (c->veh_mode) {
        if (!edit_lock(c)) {
            if (locked || c->veh < 0) return;
            int veh = c->veh;
            if (ctrl) {
                game_vehs[veh].order = 0x19;
                game_vehs[c->veh].waypoint_x[0] = (int16_t)dir;
                game_vehs[c->veh].waypoint_x[1] = game_vehs[c->veh].x;
                game_vehs[c->veh].waypoint_y[1] = game_vehs[c->veh].y;
                return;
            }
            if (((int (*)(void))game_at(0x52dc70))()) {
                netmsg(0x68ad40);
                return;
            }
            if (!call_veh_ready(c->veh)) {
                netmsg(0x68ad48);
                c->turn_state = 0;
                return;
            }
            ((net_order_fn)game_at(0x531780))(game_at(NET_DAEMON), c->veh, dir);
            return;
        }
        if (c->veh_mode) console_set_view(c, 1);
    }
    int x = word_at(DIR_DX)[dir] + cursor_x(c);
    if (!(*(uint8_t *)game_at(0x94988c) & 1)) {
        if (x < 0) x += *game_map_width;
        else if (x >= *game_map_width) x -= *game_map_width;
    }
    int y = word_at(DIR_DY)[dir] + cursor_y(c);
    if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) return;
    console_set_cursor(c, x, y);
    map_focus(console_map(), x, y);
}

// ---- Commands, timers and the go-to press (survey section G) ----------------------------------------------------

enum {
    GO_TIME = 0x939e60,            // the go-to press's Time (go_timer arms it, go_reset stops it)
    GO_WINDOW = 0x68a5cc,          // the map window the go-to press is on, or -1
    EDIT_PRESS_2 = 0x9b7ac0,       // the second word of the press pair (game_edit_press, 0x9b7abc, is the first)
    POPUP_UP = 0x915620,           // a popup is up: the timers do nothing
    TIMERS_OFF = 0x68f21c,         // set while the game holds its timers off
    AUTO_PLAY = 0x9b7ae4,          // auto play (Ctrl+Shift+F11)
    MAP_COLS = 0x949870, MAP_ROWS = 0x949874, MAP_FLAT = 0x94988c, MAP_HALF = 0x68faf0,
    TUT_WIN_GAME = 0x8a6270,       // a window the timers wait for (the second of the two the clock checks)
    MAPWIN_TRACKS = 0x1dd80, MAPWIN_PRESS_84 = 0x1dd84, MAPWIN_PRESS_88 = 0x1dd88, MAPWIN_EDIT_MODE = 0x1dd8c,
    MAPWIN_TILE_TOP = 0x1dda8, MAPWIN_COLS_A = 0x1ddcc, MAPWIN_ROWS_A = 0x1ddd0, MAPWIN_COLS_B = 0x1ddd4, MAPWIN_ROWS_B = 0x1ddd8,
    MAPWIN_HOVER_X = 0x1de0c, MAPWIN_SCROLLING = 0x21a44,
    CURSOR_GOTO = 0x93aa9c, CURSOR_BASE_DEST = 0x93abfc,
    VK_CONTROL_KEY = 0x11,
};

// A Windows function the game imports, read from its import table at the call (so the journal's wrappers stay in front).
static void *import_fn(uint32_t slot) { return *(void **)game_at(slot); }

int console_edge_scroll(const struct console_edge *e, int *nx, int *ny) {
    int x = e->cx, y = e->cy;
    if (e->px == 0) {
        x -= (e->cols + 2) / 3;
        if (!e->flat) {
            if (x < 0) x += e->width;
            else if (x >= e->width) x -= e->width;
        }
    }
    if (e->px >= e->screen_w - 10 && e->px < e->screen_w + 10) {
        int v = (e->cols + 2) / 3 + x;
        if (!e->flat) {
            if (v < 0) v += e->width;
            else if (v >= e->width) v -= e->width;
        }
        x = v;
    }
    if (e->py == 0 && e->top > -2) {
        int lim = e->top + 2, d = (e->rows + 2) / 3;
        y -= (d < 0 || lim < 0) ? 0 : d <= lim ? d : lim;
    }
    if (e->py >= e->screen_h - 10 && e->py < e->screen_h + 10 && e->top + e->rows_b * 2 - 2 < e->height + 2) {
        int lim = (2 - e->rows_b) * 2 - e->top + e->height, d = (e->rows + 2) / 3;
        y += (d < 0 || lim < 0) ? 0 : d > lim ? lim : d;
    }
    if (x & 1) x--;
    if (y & 1) x++;
    *nx = x, *ny = y;
    return x != e->cx || y != e->cy;
}

// mandate_color (0x50e820, cdecl): the colour of a tech category (the research picker, the base screen's lists, the reports):
// the game's four colour words 0x8c6de4, 0x8c6dec, 0x8c6df4 and 0x8c6dfc, 8 apart, for categories 0, 1, 2 and anything else.
static int UI_CDECL console_mandate_color(int category) {
    switch (category) {
    case 0: return *word_at(0x8c6de4);
    case 1: return *word_at(0x8c6dec);
    case 2: return *word_at(0x8c6df4);
    default: return *word_at(0x8c6dfc);
    }
}

// corner the energy market (0x4e2000, menu_proc's 0x114 and on_key_click; its `this` is not used): only with the economic victory
// allowed (game rules 0x9a649c bit 4) and the tech it needs (rules' tech_economic_victory). Without a base of the player's own
// holding the Headquarters (facility 1) a message; with the market already cornered (its turn still ahead) a message with the turn's
// year; with fewer credits than the price (corner_market) a message with the price. Else the price and the year the win would come
// (now plus the rules' turns) are asked about, and on a yes, when the network lets the faction act (diplo_lock 0x32), the turn and
// price kept, the credits paid, the faction synchronised and the deed sent, the lock let go, the Console's data updated and the
// news told with the year and the price.
static void UI_THIS console_corner_market(struct game_console *c) {
    (void)c;
    if (!(*(uint8_t *)game_at(GAME_FLAGS) & 4)) return;
    int f = console()->player;
    if (!has_tech(game_rules_basic->tech_economic_victory, f)) return;
    int i = 0;
    for (; i < *game_base_count; i++) {
        if (game_bases[i].faction != f) continue;
        int off;
        uint32_t mask;
        bitmask(1, &off, &mask);
        if (game_bases[i].facilities_built[off] & (uint8_t)mask) break;
    }
    if (i >= *game_base_count) {
        netmsg(0x6891b0);
        return;
    }
    int cost = corner_market(f);
    game_parse_num(0, cost);
    game_parse_num(1, game_year(game_rules_basic->turns_corner_market + *game_turn));
    struct faction_data *F = &game_factions[f];
    if (F->corner_market_turn > *game_turn) {
        game_parse_num(0, game_year(F->corner_market_turn));
        netmsg(0x6891bc);
        return;
    }
    if (F->energy_credits < cost) {
        game_parse_num(1, F->energy_credits);
        netmsg(0x6891cc);
        return;
    }
    char *script = *(char **)game_at(0x691b0c);
    if (!game_popp(script, (char *)game_at(0x6891ec), 0, (char *)game_at(0x6891dc), 0)) return;
    if (game_diplo_lock(0x32)) return;
    F->corner_market_turn = game_rules_basic->turns_corner_market + *game_turn;
    F->corner_market_cost = cost;
    F->energy_credits -= cost;
    game_synch_leader(f);
    game_message_data(0x244f, 0, f, F->corner_market_turn, cost, 0);
    game_diplo_unlock();
    console_update_data(console(), 0);
    game_parse_num(0, game_year(F->corner_market_turn));
    game_parse_num(1, F->corner_market_cost);
    game_popp(*(char **)game_at(0x691b0c), (char *)game_at(0x68920c), 0, (char *)game_at(0x6891fc), 0);
}

// set_ai (0x514f50, the governor's directives, Shift+R and menu_proc's 0x106 when the game flags have 0x200): see
// governor_directives.
static void UI_THIS console_set_ai(struct game_console *c, int faction) {
    (void)c;
    governor_directives(faction);
}

// set_tech (0x515010, Shift+R and menu_proc's 0x107 without the game flags' 0x200, the labs report): with research points
// gathered towards a tech being researched, the question whether to change (the tech's name and the points), a no ending it;
// then the research picker (tech_pick), and a pick that is not the tech being researched halves the points; the faction is
// synchronised (0x593340) even when nothing was picked.
static void UI_THIS console_set_tech(struct game_console *c, int faction) {
    (void)c;
    int32_t *accumulated = word_at(FACTION_FLAGS + FACTION_SIZE * (uint32_t)faction + 0x3c8);
    struct faction_data *F = &game_factions[faction];
    if (*accumulated && F->tech_research_id >= 0) {
        game_parse_say(0, (int)(intptr_t)game_tech[F->tech_research_id].name, -1, -1);
        game_parse_num(0, *accumulated);
        if (!game_x_pop((char *)game_at(0x68a8d4), 0)) return;
    }
    int t = game_tech_pick(faction, 0, -1, NULL);
    if (t >= 0) {
        if (F->tech_research_id >= 0 && t != F->tech_research_id) *accumulated /= 2;
        F->tech_research_id = t;
    }
    call_cdecl1(0x593340, faction);
}

// show_movies (0x515f70; the scenario editor's 0x60e and its key): the list of the game's movies (each entry's name from the
// movie table, 0x9a5888, 0x30 bytes each, up to 0x9a6488), sorted by name; a pick plays the movie and opens the list again.
static void UI_THIS console_show_movies(struct game_console *c) {
    (void)c;
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    for (;;) {
        game_popup_start(pop, (char *)game_at(0x9b8aa8), (char *)game_at(0x68a954), -1, 0, 0x42, 0);
        char *buf = (char *)game_at(0x9b86a0);
        int i = 0;
        for (uint32_t e = 0x9a5888; e < 0x9a6488; e += 0x30, i++) {
            buf[0] = 0;
            strcat(buf, game_strings_get(game_at(GAME_STRINGS), *(char **)game_at(e)));
            game_dialogs_item(pop + POPUP_DIALOGS, buf, i);
        }
        uint8_t *dlg = pop + POPUP_DIALOGS;
        strlist_sort((struct game_strlist *)(dlg + 0xbc + ((int32_t *)*(uint32_t **)dlg)[2]), 0);
        int pick = game_base_pop_exec_3(pop, 0, 0);
        if (pick < 0) break;
        game_amovie_project(pick);
    }
    popup_end(pop);
}

// zoom_to_upkeep_base (0x5165b0, * and menu_proc's 0x805): the base screen of the player's base with state bit 0x10 nearest the
// main map's centre (the measure ready_search ranks by; of equal ones the last), if there is one.
static void UI_THIS console_zoom_to_upkeep_base(struct game_console *c) {
    (void)c;
    uint8_t *mw = console_map();
    int cx = *mw_word(mw, MAPWIN_CENTER_X), cy = *mw_word(mw, MAPWIN_CENTER_Y);
    struct console_map m = goto_map();
    int best = 99999, pick = -1;
    for (int i = 0; i < *game_base_count; i++) {
        struct base *B = &game_bases[i];
        if (B->faction != console()->player || !(B->state & 0x10)) continue;
        int d = console_base_rank(cx - B->x, cy - B->y, &m);
        if (d <= best) best = d, pick = i;
    }
    if (pick >= 0) game_base_win_zoom(game_at(BASEWIN), pick, 0);
}

// cursor_key (0x5166d0, on_key_click's keys out of unit mode that nothing else took): Space opens the base screen of the base
// under the map cursor when everything is shown, it is the player's, or the player has seen it and its owner is spied on, else
// goes on as a: the units under the cursor activated (unless 0x93e944); b the base screen of the player's base nearest the
// cursor; g (unless 0x93a938 or 0x93e944) the go-to orders of the base under the cursor (go_to's mode -1); p the patrol orders
// shown or hidden (toggle_patrol's work).
static void UI_THIS console_cursor_key(struct game_console *c, int ch, int lower, int key) {
    (void)ch, (void)key;
    int x = cursor_x(c), y = cursor_y(c);
    switch (lower) {
    case ' ': {
        int b = game_base_at(x, y);
        if (b >= 0) {
            int owner = game_bases[b].faction, p = console()->player;
            if ((*word_at(VIEW_FLAGS) & 0x80) || owner == p
                || ((game_bases[b].visibility & (1u << p)) && game_spying(owner))) {
                game_base_win_zoom(game_at(BASEWIN), b, 0);
                return;
            }
        }
    }
        // fall through
    case 'a':
        if (!*word_at(0x93e944)) console_activate(c, cursor_x(c), cursor_y(c), 1);
        return;
    case 'b': {
        int b = game_base_find2(x, y, console()->player);
        if (b >= 0) game_base_win_zoom(game_at(BASEWIN), b, 0);
        return;
    }
    case 'g': {
        if (*word_at(FOCUS_ANYWAY) || *word_at(0x93e944)) return;
        int b = game_base_at(x, y);
        if (b >= 0) console_go_to(c, b, -1, 0);
        return;
    }
    case 'p': console_toggle_patrol(); return;
    default: return;
    }
}

// end_my_turn (0x5169f0; Ctrl+Return, menu_proc's 0x807 and 0x808, the main screen's turn button): the tutorial's and the status
// window's state reset and sound 15 played; nothing more while 0x93a938 is set. The editor's lock refuses with a message. In a
// network game, while a faction other than the player holds the turn (0x9a681c bit 0x10, 0x9a6820), a message naming it; with the
// turn already ended (view flags 2) and the player's bit among those still to finish (0x93e8ec, not every one), a message and the
// network told (0x2302). Then, once the turn has begun (0x23be8): unless already ended, unit mode set again and, for a unit
// selected that still moves or another that is ready, the question whether to end the turn (no ends it here); the turn ended
// (view flags 2), the turn's two words cleared and the selected unit kept as the ready one.
static void UI_THIS console_end_my_turn(struct game_console *c) {
    *word_at(0x6e8150) = 0;
    *word_at(0x7ad348) = 0;
    game_tutwin_reset(game_at(TUTWIN));
    game_status_win_reset(game_at(STATUSWIN));
    game_fx_play(game_at(0x749cf8), 0xf);
    if (*word_at(FOCUS_ANYWAY)) return;
    if (edit_lock(c)) {
        netmsg(0x68a9d8);
        return;
    }
    uint8_t view = *(uint8_t *)game_at(VIEW_FLAGS);
    if (*word_at(NET_GAME)) {
        int held = *word_at(0x9a681c) & 0x10;
        int holder = *word_at(0x9a6820);
        if (held && holder != c->player) {
            uint8_t *rules = game_at(0x946a50 + 0x59c * (uint32_t)holder);
            *word_at(0x9bbff0) = 0;
            *word_at(0x9bbfec) = *(int32_t *)rules;
            ((void (*)(int, char *, int, int))game_at(0x625ec0))(0, (char *)(rules + 0x4c), -1, -1);
            *word_at(0x9bbff0) = 0;
            *word_at(0x9bbfec) = *(int32_t *)rules;
            ((void (*)(int, char *, int, int))game_at(0x625ec0))(1, (char *)(rules + 0x34), -1, -1);
            *word_at(0x9bbfec) = *(int32_t *)(rules + 0x2fc);
            *word_at(0x9bbff0) = *(int32_t *)(rules + 0x300);
            ((void (*)(int, char *, int, int))game_at(0x625ec0))(2, (char *)(rules + 0x2e4), -1, -1);
            int who = ((int(UI_THIS *)(void *, int, int, int))game_at(0x4e2660))(game_at(NET_DAEMON), holder, -1, -1);
            char *name = ((char *(UI_THIS *)(void *, int))game_at(0x631a20))(game_at(NET_DAEMON), who);
            ((void (*)(int, char *, int, int))game_at(0x625ec0))(3, name, -1, -1);
            netmsg(0x68a9e4);
            return;
        }
        int pending = *word_at(0x93e8ec);
        if ((view & 2) && !held && (pending & (1 << c->player)) && pending != 0xff) {
            netmsg(0x68a9f0);
            game_message_data(0x2302, 0, *game_turn, 0, 0, 0);
            return;
        }
    }
    if (!c->word_23be8) return;
    if (!(view & 2)) {
        console_set_move(c, 1);
        if (c->veh_mode && c->veh >= 0) {
            if ((veh_ready(c->veh) || console_ready_search(console(), c->veh) >= 0)) {
                if (!game_x_pop((char *)game_at(0x68aa00), 0)) return;
            }
        }
    }
    *word_at(VIEW_FLAGS) |= 2;
    c->turn_state = 0;
    c->word_23be8 = 0;
    c->ready_veh = c->veh;
}

// The go-to press's end for one map window: its press words cleared (press 0x88 set, the tracking, edit mode and press 0x84
// cleared, no square hovered), the press pair let go of it (the first word's window told, slot 0x10), the window drawn again
// (slot 0xfc) and the status window's title cleared.
static void go_release(uint8_t *mw) {
    *mw_word(mw, MAPWIN_PRESS_88) = 1;
    *mw_word(mw, MAPWIN_TRACKS) = 0;
    *mw_word(mw, MAPWIN_EDIT_MODE) = 0;
    *mw_word(mw, MAPWIN_PRESS_84) = 0;
    *mw_word(mw, MAPWIN_HOVER_X) = -1;
    struct game_win *w = mw_win(mw);
    if (game_edit_press[0] == w) {
        game_edit_press[0] = NULL;
        UI_VCALL(void(UI_THIS *)(void *), w, 0x10);
    }
    if (*(struct game_win **)game_at(EDIT_PRESS_2) == w) *(struct game_win **)game_at(EDIT_PRESS_2) = NULL;
    UI_VCALL(void(UI_THIS *)(void *), w, 0xfc);
    call_this1(0x4b4a20, game_at(STATUSWIN), 0);
}
// The arrow put back on a map window that has a map cursor or another shape.
static void go_arrow(uint8_t *mw) {
    if (!*mw_word(mw, MAPWIN_CURSOR) && *mw_word(mw, MAPWIN_CURSOR_SHAPE) == IDC_ARROW) return;
    ((win_int_fn)game_at(0x5ec7c0))(mw_win(mw), IDC_ARROW);
    *mw_word(mw, MAPWIN_CURSOR_SHAPE) = IDC_ARROW;
    *mw_word(mw, MAPWIN_CURSOR) = 0;
}

// go_reset (0x50ef50, cdecl: the map's clicks and presses, on_key_click, menu_proc): the Console's view window hidden, the go-to
// press's timer stopped, every map window that is on (the Console always) and tracks the mouse, but the go-to's own, released;
// the main map's arrow put back; and the go-to's window, if any, given the arrow when it shows the go-to's or the base
// destination's cursor, released, and the go-to ended (-1).
static void UI_CDECL console_go_reset(void) {
    game_win_hide(&console()->view_win);
    time_close(game_at(GO_TIME));
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (i == *word_at(GO_WINDOW) || !*mw_word(mw, MAPWIN_TRACKS)) continue;
        go_release(mw);
    }
    go_arrow(console_map());
    int g = *word_at(GO_WINDOW);
    if (g < 0) return;
    uint8_t *mw = map_win(g);
    uint32_t cur = (uint32_t)*mw_word(mw, MAPWIN_CURSOR);
    if (cur == game_va(CURSOR_GOTO) || cur == game_va(CURSOR_BASE_DEST)) go_arrow(mw);
    go_release(mw);
    *word_at(GO_WINDOW) = -1;
}

// go_timer (0x50f170, the go-to press's Time callback, and on_left_down's own call with Shift held): the timer stopped; with a
// go-to window and no popup up, the pick begins there: kind 9 (the base destinations) on a window that shows them (flags
// 0x40000), or with Ctrl held out of unit mode and no group; else kind 1 (go to), which out of unit mode and without a group needs
// a unit: the selected one if it stands on the cursor, can be selected, has no orders and is not exploring or automated (state
// 0x4200), else the player's top unit on the cursor (veh_find) if it can be selected, has no orders, is not exploring (0x200)
// but is the player's own (0x4000), made the selected one; with none the press is reset. The window gets the kind's cursor,
// takes the press pair if no window has it, the pick's kind is set, the Console's view window filled with colour 9 and shown,
// the window tracks the mouse (and its press 0x84 is set out of unit mode with a group), and it is sent a move to the mouse.
static void UI_CDECL console_go_timer(void) {
    time_close(game_at(GO_TIME));
    int g = *word_at(GO_WINDOW);
    if (g < 0 || *word_at(POPUP_UP)) return;
    uint8_t *mw = map_win(g);
    struct game_console *c = console();
    int32_t px, py;
    win_get_mouse_pos(mw_win(mw), &px, &py);
    int ctrl = (((int(__attribute__((stdcall)) *)(int))import_fn(0x669330))(VK_CONTROL_KEY) >> 8) & 0xff;
    int kind = (ctrl && !c->veh_mode && !c->group_count) ? 9 : 1;
    if (*mw_word(mw, MAPWIN_FLAGS) & 0x40000) {
        kind = 9;
    } else if (kind == 1 && !c->veh_mode && !c->group_count) {
        int veh = c->veh, keep = 0;
        if (veh >= 0) {
            struct veh *V = &game_vehs[veh];
            if (V->x == cursor_x(c) && V->y == cursor_y(c) && veh_selectable(veh) && !V->order && !(V->state & 0x4200)) keep = 1;
        }
        if (!keep) {
            int v = veh_find(cursor_x(c), cursor_y(c), c->player, -1);
            if (v < 0 || !veh_selectable(v) || game_vehs[v].order || (game_vehs[v].state & 0x200) || !(game_vehs[v].state & 0x4000)) {
                console_go_reset();
                return;
            }
            c->veh = v;
        }
    }
    uint8_t *sprite = (uint8_t *)game_at(CURSOR_SPRITES) + CURSOR_SPRITE_SIZE * kind;
    if (*(uint8_t **)(mw + MAPWIN_CURSOR) != sprite) {
        ((win_cursor_sprite_fn)game_at(0x5ec740))(mw_win(mw), sprite, word_at(CURSOR_HOT_X)[kind], word_at(CURSOR_HOT_Y)[kind]);
        *(uint8_t **)(mw + MAPWIN_CURSOR) = sprite;
    }
    if (!game_edit_press[0]) {
        *(struct game_win **)game_at(EDIT_PRESS_2) = NULL;
        game_edit_press[0] = mw_win(mw);
    }
    c->cursor_type = kind;
    graphic_win_fill(&c->view_win, 9);
    game_win_show(&c->view_win, 0);
    *mw_word(mw, MAPWIN_TRACKS) = 1;
    *mw_word(mw, MAPWIN_PRESS_84) = (!c->veh_mode && c->group_count) ? 1 : 0;
    UI_VCALL(void(UI_THIS *)(void *, int, int), mw_win(mw), 0x44, px, py);
}

// The Console's four timers (start_timers 0x50f3d0, from the interface's set-up; stop_timers 0x50f440 stops the first three only,
// the network one runs on): the edge scroll and blink of 150 ms (id 1), the main screen's clock of 100 ms (2), the plan window's
// and route lines' blink of 100 ms (3) and the network panel's of 500 ms (4), each calling the game's address of its callback.
enum { TIME_SCROLL = 0x915688, TIME_CLOCK = 0x939eb0, TIME_BLINK = 0x915658, TIME_NET = 0x915628 };
static void UI_CDECL console_start_timers(void) {
    time_start(game_at(TIME_SCROLL), game_at(0x50ea40), (void *)1, 0x96, 0x96);
    time_start(game_at(TIME_CLOCK), game_at(0x50ee30), (void *)2, 100, 100);
    time_start(game_at(TIME_BLINK), game_at(0x50ee80), (void *)3, 100, 100);
    time_start(game_at(TIME_NET), game_at(0x50ef10), (void *)4, 500, 500);
}
static void UI_CDECL console_stop_timers(void) {
    time_close(game_at(TIME_CLOCK));
    time_close(game_at(TIME_SCROLL));
    time_close(game_at(TIME_BLINK));
}

// The edge-scroll timer (0x50ea40, every 150 ms): nothing while the timers are held or a popup is up; over the base screen or the
// other window the tutorial's arrow is drawn instead. Else the plan window blinks, the object at 0x7cd2ec is told (0x629a70,
// 150), and, only during the player's turn (0x23be8, or a network game's ended turn) and not quitting, the map cursor blinks
// (view word 0x23bf8 flipped, cursors drawn; else the second view word is cleared). Then, with the game's window focused, no
// tutorial note up, the four frame words set and either the scroll-at-edge preference (0x9a6490 bit 0x1000), the left button
// down or auto play, each map window that is on (and tracks the mouse, while the button is down) and shows less than the map's
// width is scrolled by a third of its view when the mouse touches the screen's edge (console_edge_scroll) and the centre stays
// on the map, through set_center with the window's scrolling word set (the Console only; cleared on every window after).
static void UI_CDECL console_scroll_timer(void) {
    if (*word_at(TIMERS_OFF) || *word_at(POPUP_UP)) return;
    if (win_is_visible(game_at(BASEWIN)) || win_is_visible(game_at(TUT_WIN_GAME))) {
        call_this(0x4bdea0, game_at(TUTWIN));
        return;
    }
    call_this(0x48bc20, game_at(PLANWIN));
    call_this1(0x629a70, game_at(0x7cd2ec), 0x96);
    struct game_console *c = console();
    uint8_t view = *(uint8_t *)game_at(VIEW_FLAGS);
    int net = *word_at(NET_GAME);
    if (!(c->word_23be8 || (net && (view & 2))) || *word_at(QUITTING)) {
        c->view_b = 0;
        return;
    }
    if (!c->turn_state && !(net && (view & 2))) return;
    c->view_a = !c->view_a;
    draw_cursor_all();
    typedef int(__attribute__((stdcall)) * key_fn)(int);
    typedef void *(__attribute__((stdcall)) * focus_fn)(void);
    typedef int32_t(__attribute__((stdcall)) * long_fn)(void *, int);
    int button = (((key_fn)import_fn(0x669330))(1) >> 8) & 0xff;
    if (((long_fn)import_fn(0x66934c))(((focus_fn)import_fn(0x669348))(), -6) != *word_at(0x9b7b14)) return;
    if (win_is_visible(game_at(TUTWIN))) return;
    for (int k = 0; k < 4; k++)
        if (c->frame[k] == -1) return;
    if (!(*word_at(GAME_MORE_PREFS) & 0x1000) && !button && !*word_at(AUTO_PLAY)) return;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if (button && !*mw_word(mw, MAPWIN_TRACKS)) continue;
        if (*mw_word(mw, MAPWIN_COLS_B) + *mw_word(mw, MAPWIN_COLS_A) >= *word_at(MAP_COLS)) continue;
        struct console_edge e = {0};
        e.cx = *mw_word(mw, MAPWIN_CENTER_X), e.cy = *mw_word(mw, MAPWIN_CENTER_Y);
        win_get_mouse_pos(mw_win(mw), &e.px, &e.py);
        win_client_to_screen_2(mw_win(mw), &e.px, &e.py);
        e.screen_w = *word_at(SCREEN_W), e.screen_h = *word_at(SCREEN_H);
        e.cols = *mw_word(mw, MAPWIN_COLS_A), e.rows = *mw_word(mw, MAPWIN_ROWS_A);
        e.top = *mw_word(mw, MAPWIN_TILE_TOP), e.rows_b = *mw_word(mw, MAPWIN_ROWS_B);
        e.width = *word_at(MAP_COLS), e.height = *word_at(MAP_ROWS), e.flat = *(uint8_t *)game_at(MAP_FLAT) & 1;
        int x, y;
        if (!console_edge_scroll(&e, &x, &y)) continue;
        if (y < 0 || y >= e.height || x < 0 || x >= e.width) continue;
        if (mw == (uint8_t *)c) *mw_word(mw, MAPWIN_SCROLLING) = 1;
        game_map_win_set_center(mw, x, y, 1);
        *mw_word(mw, MAPWIN_SCROLLING) = 0;
    }
}

// The main screen's clock (0x50ee30, every 100 ms): with neither the base screen nor the other window up, no popup, not quitting
// and the timers not held, the Console's tick count (0x23c04) one more and the main screen told (0x45c3a0).
static void UI_CDECL console_clock_timer(void) {
    if (win_is_visible(game_at(BASEWIN)) || win_is_visible(game_at(TUT_WIN_GAME)) || *word_at(POPUP_UP) || *word_at(QUITTING)
        || *word_at(TIMERS_OFF))
        return;
    console()->word_23c04++;
    game_main_interface_redraw_complete(game_at(0x7ae820));
}

// The blink (0x50ee80, every 100 ms): with the timers not held, no popup and neither the base screen nor the other window up, the
// route lines' dash counter (0x939fd4) one less, the plan window drawn again, and each map window that is on and draws routes or a
// pick's lines (flags 0xc40000) has them drawn again (0x467970).
static void UI_CDECL console_blink_timer(void) {
    if (*word_at(TIMERS_OFF) || *word_at(POPUP_UP)) return;
    if (win_is_visible(game_at(BASEWIN)) || win_is_visible(game_at(TUT_WIN_GAME))) return;
    (*word_at(0x939fd4))--;
    game_plan_win_on_redraw(game_at(PLANWIN_WIN));
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if ((*mw_word(mw, MAPWIN_FLAGS) & 0xc40000)) ((mw_int_fn)game_at(0x467970))(mw, 1);
    }
}

// The network panel's timer (0x50ef10, every 500 ms): in a network game with no popup up, the chat window drawn again when it is
// open (0x703de0) and the Commlink panel drawn (0x479330 with 1).
static void UI_CDECL console_net_timer(void) {
    if (!*word_at(NET_GAME) || *word_at(POPUP_UP)) return;
    if (*word_at(0x703de0)) game_graphic_win_redraw(game_at(0x6fec80));
    call_this1(0x479330, game_at(0x7fd648), 1);
}

// on_key_click (0x5178c0, the GraphicWin's slot 0x64; BaseWin's on_key_click and TutWin_tut_win forward to it): every key on the
// main screen, `ch` the character (0 for none) and `key` the key code with 0x10000 for Shift, 0x20000 for Ctrl, 0x40000 for Alt.
// In order: the quit flag and Alt alone stop it; Ctrl+Shift and the letters of "pirate" each set one byte of 0x939fe0, and
// Ctrl+Shift+F11 starts or stops auto play (a timer on auto_play_callback, the humans' byte 0 while it runs, 0x10 after);
// 0x9380dc is closed; before the game has started (0x93a940) the key is only noted (0x93a944); Return and Escape take a
// tutorial note down and stop; Scroll Lock goes to MainInterface (0x45b550); Return and Space close the popups that are up
// (MainInterface's group, 0x9380dc, the datalink panel, 0x7cd2e8's pane) and a NetMsg notice, the last of which stops the key;
// the info and status panels are reset; the keypad's digits lose their character; Return on a unit with a go-to order in the
// editor's view (0x80, the main map's flag 0x4000) moves the stack's go-to unit (0x59bc10) and stops; the key goes to the debug
// log; a network game's locked turn refuses most keys (`locked`; with 0x93a938 set, every key); a pick on the map takes j, g and
// Space (pick_key); g and p are dropped while a map shows the patrol orders or a pick is on; the pick ends; Return over the
// report pane closes it; the base screen's keys (basewin_key); Ctrl+Return ends the turn, Ctrl+Space uses the time bonus; the
// keys by character (zoom, survey, the reports, the centre, disband, corner the market, the objectives, custom faction, and
// outside the edit lock automate, the datalink, time controls, assemble, go now, the directives or the tech, the view); the
// debug view; the editor's keys; outside the edit lock * (the upkeep base) and 1 to 6 (the diplomacy with that faction); w and
// Tab (wait, or the move mode); the keys by code (Backspace, Return, Pause, Escape, the F-keys, the preference pages, the
// toggles, the landmarks, chat, quit, save, load, the credits); and last, unless a handled key stopped it there, a direction (a
// unit's move or the cursor's step), Shift's scrolling, or the key to veh_key in unit mode or cursor_key (0x5166d0) outside it.
// The original answers 1 whatever happened.
static int UI_THIS console_on_key_click(struct game_win *w, int ch, int key) {
    struct game_console *c = (struct game_console *)((uint8_t *)w - CONSOLE_WIN);
    struct key_log log = {NULL, 0};
    int handled = 0, lower, locked = 0;
    uint8_t *humans = (uint8_t *)game_at(HUMANS);

    if (*word_at(QUITTING)) goto done;
    if ((key & ~0x30000) == 0x12) goto done;
    switch (key) {
    case 0x30050: *(uint8_t *)game_at(0x939fe0) = 'p'; break;
    case 0x30049: *(uint8_t *)game_at(0x939fe1) = 'i'; break;
    case 0x30052: *(uint8_t *)game_at(0x939fe2) = 'r'; break;
    case 0x30041: *(uint8_t *)game_at(0x939fe3) = 'a'; break;
    case 0x30054: *(uint8_t *)game_at(0x939fe4) = 't'; break;
    case 0x30045: *(uint8_t *)game_at(0x939fe5) = 'e'; break;
    case 0x3007a:
        if (*word_at(AUTO_PLAY_TIMER + 4)) {
            call_this(0x616730, game_at(AUTO_PLAY_TIMER));
            *humans = 0x10;
        } else {
            *humans = 0;
            ((time_start_fn)game_at(0x616350))(game_at(AUTO_PLAY_TIMER), game_va(0x50e890), 0, 100, 5);
        }
        break;
    default: break;
    }
    call_this(0x403830, game_at(ALPHANET));
    if (!*word_at(0x93a940)) {
        *word_at(0x93a944) = 1;
        goto done;
    }
    if (((this_fn)game_at(0x4bdde0))(game_at(TUTWIN)) && (key == 0xd || key == 0x1b)) goto done;

    // Return and Space over the popups.
    if (key == 0x91) {
        call_this(0x45b550, game_at(MAIN_IFACE));
        if (ch != ' ') goto return_popups;
    } else if (key != 0xd && ch != ' ') {
        goto return_popups;
    }
    if (*word_at(0x80a6bc) || *word_at(0x805304) || *word_at(0x7cd2e8)) goto close_popups;
    if (*word_at(IFACE_GROUP) == 1000 && !visible(BASEWIN)) goto close_popups;
return_popups:
    if (key != 0xd || (!visible(ALPHANET) && !*word_at(DATALINK_ON))) goto panels;
close_popups:
    if (!visible(BASEWIN)) call_this1(0x62b8a0, game_at(IFACE_GROUPS), 0x3e9);
    if (visible(ALPHANET)) call_this(0x403830, game_at(ALPHANET));
    if (*word_at(DATALINK_ON)) call_this(0x479c00, game_at(DATALINK));
    if (*word_at(0x7cd2e8)) call_this(0x45c170, game_at(MAIN_IFACE));
    if (*word_at(0x80a6bc) || *word_at(0x805304)) {
        game_netmsg_close(game_at(NETMSG_MAIN));
        game_netmsg_close(game_at(NETMSG_OTHER));
        goto done;
    }
panels:
    call_this(0x459280, game_at(INFOWIN));
    call_this(0x4b8970, game_at(STATUSWIN));
    if (key >= 0x60 && key <= 0x69) ch = 0;
    if (key == 0xd && (*word_at(VIEW_FLAGS) & 0x80) && (*mw_word(console_map(), MAPWIN_FLAGS) & 0x4000)) {
        int v = game_veh_at(cursor_x(c), cursor_y(c));
        for (; v >= 0; v = game_vehs[v].next_in_stack) {
            if (game_vehs[v].order == 0x18) {
                ((int(UI_THIS *)(void *, int, int))game_at(0x59bc10))(game_at(0x945b00), v, game_vehs[v].faction);
                break;
            }
        }
        draw_map_all();
        goto done;
    }

    lower = ((int (*)(int))game_at(0x6466ef))(ch);
    {
        char text[2] = {(char)ch, 0};
        ((say5_fn)game_at(0x626350))((const char *)game_at(0x68aa9c), text, ch, key, 0);
    }
    if (*word_at(NET_GAME) && (*word_at(FOCUS_ANYWAY) || *word_at(0x93e944) || *word_at(0x93e8c8))) {
        locked = 1;
        if (*word_at(FOCUS_ANYWAY)) goto done;
    }
    if (pick_key(c, lower)) goto done;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || (i && !*mw_word(mw, MAPWIN_ON))) continue;
        if ((*mw_word(mw, MAPWIN_FLAGS) & 0x400000) && (lower == 'g' || lower == 'p')) key = ch = lower = 0;
    }
    if (c->cursor_type && (lower == 'g' || lower == 'p')) key = ch = lower = 0;
    console_go_reset();
    c->cursor_type = 0;
    clear_map_cursors();
    if (key == 0xd && word_at(SCREEN_KIND)[*word_at(SCREEN)] == 5) {
        call_this(0x4a3930, game_at(REPORT_IF));
        if (visible(BASEWIN)) basewin_call(0x41a4c0);
        goto done;
    }
    if (visible(BASEWIN)) {
        if (basewin_key(lower, key, locked)) goto done;
        handled = 1;
    } else if (*word_at(IFACE_GROUP) == 1000) {
        call_this1(0x62b8a0, game_at(IFACE_GROUPS), 0x3e9);
    }
    if (key == 0x2000d) {
        console_end_my_turn(c);
        goto done;
    }
    if (key == 0x20020) {
        call_this(0x517060, c);
        goto done;
    }

    // The keys by character.
    if (!handled) {
        switch (ch) {
        case 'Z': console_proc_zoom_key(c, 0x205, 0); call_cdecl(0x5fd120); goto done;
        case 'X': console_proc_zoom_key(c, 0x206, 0); call_cdecl(0x5fd120); goto done;
        case 'z': console_proc_zoom_key(c, 0x203, 0); call_cdecl(0x5fd120); goto done;
        case 'x': console_proc_zoom_key(c, 0x204, 0); call_cdecl(0x5fd120); goto done;
        case 't': console_survey(c); goto done;
        case 'e':
            if (!locked) call_cdecl1(0x5b5620, c->player);
            goto done;
        case 'u':
            if (!locked) call_cdecl2(0x583cb0, c->player, -1);
            goto done;
        case 'c': ((mw_center_fn)game_at(0x46b1f0))(console_map(), cursor_x(c), cursor_y(c), 1); goto done;
        case 'D':
            if (locked) goto done;
            if (c->veh_mode && c->veh >= 0) console_disband(c, c->veh);
            else console_disband_2(c, cursor_x(c), cursor_y(c));
            goto done;
        case ',':
            if (!locked) console_corner_market(c);
            goto done;
        case '=':
            if ((*word_at(VIEW_FLAGS) & 0x10) || *word_at(0x94b4c0) < 9000 || *word_at(0x94b4c4) < 9000)
                console_show_scen_objectives(c);
            goto done;
        case '+': call_this(0x4dd1b0, c); goto done;
        default: break;
        }
        if (edit_lock(c) && (ch == 'v' || ch == 'a')) netmsg(0x68aaa4);
        if (!edit_lock(c)) {
            switch (ch) {
            case 'A':
                if (!locked) console_automate(c, c->veh, 0);
                break;
            case 'P':
                if (*word_at(NET_GAME)) call_this1(0x477f00, game_at(DATALINK), 2);
                break;
            case 'T': call_this(0x515900, c); break;
            case '^': call_this(0x517060, c); break;
            case 'J': console_assemble(c); break;
            case 'j': console_go_to(c, c->veh, 0x18, 1); break;
            case 'R':
                if (*word_at(GAME_FLAGS) & 0x200) console_set_ai(c, c->player);
                else console_set_tech(c, c->player);
                break;
            case 'v':
                if (locked) break;
                if (!c->veh_mode) {
                    console_set_move(c, 0);
                } else {
                    console_set_view(c, 1);
                    console_focus(c, cursor_x(c), cursor_y(c), c->player);
                }
                break;
            default: break;
            }
        }
        debug_view(lower);
    }

    // The scenario editor's keys.
    if (*word_at(VIEW_FLAGS) & 0x40) {
        if (!handled) {
            switch (lower) {
            case 'y': editor_view(1); break;
            case '@': odds_test();
            case ';':
                if (*word_at(VIEW_FLAGS) & 0x1000) editor_pick_faction();
                break;
            case '&': check_units(c); break;
            case '!':
                if (*word_at(VIEW_FLAGS) & 0x1000) sync_dump(&log, c->player);
                break;
            default: break;
            }
            editor_key(c, key);
        }
        if ((*word_at(VIEW_FLAGS) & 0x40) && !handled) {
            editor_char(c, lower);
            goto keys;
        }
    }
    if (!edit_lock(c)) {
        if (lower == '*') console_zoom_to_upkeep_base(c);
        if (key >= '1' && key <= '6') {
            int f = key - '0';
            if (f >= c->player) f++;
            int player = c->player;
            int open = (*word_at(FACTION_FLAGS + FACTION_SIZE * (uint32_t)player + 0x18 + 4 * (uint32_t)f) & 8)
                       || (*word_at(VIEW_FLAGS) & 0x80);
            if (!open) {
                int b = *word_at(0x9a6524);
                open = b >= 0 && base_rec(b)[4] == player;
            }
            if (open || ((*humans & (1u << f)) && ((int (*)(void))game_at(0x539160))())) call_cdecl1(0x558c60, f);
        }
    }
keys:
    if (lower == 'w' || key == 9) {
        if (!locked && !handled && !edit_lock(c)) {
            if (!c->veh_mode) console_set_move(c, 0);
            else console_wait(c, c->veh);
        } else if (edit_lock(c)) {
            netmsg(0x68ad28);
        }
    }

    // The keys by code.
    switch (key) {
    case 8:
        if (handled) goto done;
        console_prev_cursor(c);
        goto dirs;
    case 0xd: case 0x1000d: return_key(c); break;
    case 0x13: pause_key(c->player); break;
    case 0x1b:
        if (word_at(SCREEN_KIND)[*word_at(SCREEN)] == 5) call_this(0x4a3930, game_at(REPORT_IF));
        else quit_question(1);
        break;
    case 0x70: call_this2(0x429180, game_at(0x703ea0), 0xe, 0); break;
    case 0x71: call_cdecl(0x4ac9a0); break;
    case 0x72: call_cdecl(0x4ac9f0); break;
    case 0x73: call_cdecl(0x4aca40); break;
    case 0x74: call_cdecl(0x4aca90); break;
    case 0x75: call_cdecl(0x4acae0); break;
    case 0x76: call_cdecl(0x4acb30); break;
    case 0x77: call_cdecl1(0x4acb80, 0); break;
    case 0x78: call_cdecl1(0x476a50, 0); break;
    case 0x79: call_cdecl1(0x44ae50, 0); break;
    case 0x7a:
        if (*word_at(GAME_PREFS) & 0x200000) console_menu_simple(c);
        else console_menu_detail(c);
        break;
    case 0x7b: call_this1(0x45d170, game_at(0x7af234), 0x3ec); break;
    case 0x10008:
        if (handled) goto done;
        console_next_cursor(c);
        goto dirs;
    case 0x1004e:
        if (handled) goto done;
        console_name_landmark(c, -1, -1);
        goto dirs;
    case 0x10051:
        call_this(0x514b30, c);
        quit_question(1);
        break;
    case 0x20041: console_set_auto_preferences(); break;
    case 0x20042:
        if (handled) goto done;
        console_go_to(c, -1, -2, 0);
        goto dirs;
    case 0x20043: call_this1(0x515770, c, 0); break;
    case 0x20047: console_toggle_grid(c); break;
    case 0x20049: console_set_av_preferences(); break;
    case 0x2004b: call_this(0x4d9970, c); break;
    case 0x2004c:
        if (!*word_at(NET_GAME) || (*word_at(VIEW_FLAGS) & 0x1000)) console_load_proc(c, 0, 0);
        break;
    case 0x2004d: console_set_map_preferences(); break;
    case 0x2004e: {
        int32_t p = *word_at(GAME_PREFS);
        if (p & 0x1000) p &= ~0x3000;
        else if (p & 0x2000) p |= 0x1000;
        else p |= 0x2000;
        *word_at(GAME_PREFS) = p;
        *word_at(PREFS_COPY) = p;
        prefs_save();
        draw_map_all();
        break;
    }
    case 0x2004f: console_set_adv_preferences(); break;
    case 0x20050: console_set_preferences(); break;
    case 0x20051: quit_question(1); break;
    case 0x20053: call_cdecl1(0x5a9eb0, 0); break;
    case 0x20057: console_set_base_preferences(); break;
    case 0x20058:
        if (handled) goto done;
        console_proc_zoom_key(c, 0x208, 0);
        goto dirs;
    case 0x2005a:
        if (handled) goto done;
        console_proc_zoom_key(c, 0x207, 0);
        goto dirs;
    case 0x20073: show_credits(); break;
    case 0x30041: console_toggle_dest(); break;
    case 0x30047: console_toggle_base_grid(c); break;
    case 0x3004c: console_load_proc(c, 0, 0); break;
    case 0x3004e:
        if (handled) goto done;
        console_erase_landmark(c, -1, -1);
        goto dirs;
    case 0x30051:
        if (*word_at(NET_GAME)) break;
        quit_question(0);
        if (*word_at(QUITTING)) *word_at(NET_QUIT) = 1;
        break;
    case 0x30057:
        *word_at(GAME_PREFS) ^= 1;
        draw_map_all();
        prefs_save();
        break;
    case 0x30058: console_toggle_flatten(c); break;
    case 0x30073: call_cdecl(0x428df0); break;
    default: break;
    }
    if (handled) goto done;

dirs: {
    int ctrl = key & 0x20000;
    int code = ctrl ? key & ~0x30000 : key;
    int dir = console_key_dir(code);
    if (dir >= 0) {
        if (ctrl && (key & 0x10000)) {
            if (dir == 5) call_this(0x4b89c0, game_at(STATUSWIN));
            else if (dir == 1) call_this(0x4b8bd0, game_at(STATUSWIN));
            goto done;
        }
        dir_key(c, dir, ctrl, locked);
        goto done;
    }
    int scroll = console_key_scroll(code);
    if (scroll >= 0) scroll_map(scroll);
    if (!c->veh_mode) goto cursor_key;
    if (edit_lock(c)) {
        if (c->veh_mode) console_set_view(c, 1);
        goto cursor_key;
    }
    if (c->veh >= 0) console_veh_key(c, ch, lower, key);
    goto done;
}
cursor_key:
    console_cursor_key(c, ch, lower, key);
done:
    call_this(0x626020, &log);
    return 1;
}

// menu_proc (0x51bc70, from menu_daemon and on_key_click): a menu command by its id. Until the game is set up (0x93a940) the
// command only marks that one came (0x93a944); while the game quits, nothing. Any command first ends a go-to's arming
// (go_reset, after the tutorial's check 0x4bdde0) and a pick (cursor_off, inlined: the pick's kind cleared and the map windows'
// cursors back to the arrow). In a network game, while another player moves only the commands of the menus 0, 7 and 8
// (the id's high byte) go on, each written to the debug log. In unit mode the scenario editor's lock (edit_lock) takes the
// Console out of unit mode (set_view's work, inlined) and ends the command; with no unit selected only 0x5d goes on.
// The ids 0x900..0x912 are terraform orders by their item (id - 0x900). Then by the id (the original's inlined work done by
// calling the matching Console function here, where it is the same code; see the header for what this means for those):
// - GAME: 0x51 detailed and 0x52 simple menus, 0x53..0x58 the preference pages (0, 2, 1, 3, 4, 5), 0x59 save, 0x5a load,
//   0x5b retire, 0x5c and 0x5d quit, 0x103 the design workshop (0x583cb0), 0x105 0x5b5620, 0x106 governor directives,
//   0x107 the research picker (set_tech) unless the game flags have 0x200, 0x108 and 0x701 help (0x44cb60 page 2), 0x109..0x10f
//   the reports (0x4ac9a0.. 0x4acb80), 0x110 0x476a50, 0x111 the hall of fame, 0x113 the datalinks (0x479c00 open or
//   0x479970), 0x114 corner the market, 0x115 the scenario's objectives, 0x200 unit mode (set_move) unless edit_lock (then
//   the message 0x68ad70);
// - MAP: 0x201 out of unit mode, 0x203..0x208 zoom (pfncProcZoomKey), 0x209..0x20c the toggles, 0x20d the desktop again,
//   0x20f survey, 0x210 base names, 0x211 and 0x212 name and erase a landmark, 0x213 go_to with no unit (-1, -2), 0x214
//   centre, 0x215 the patrol orders, 0x216 and 0x217 the cursor ring;
// - ACTION: 0x300 and 0x301 found a base, 0x302 obliterate, 0x304 automate (12 for an air unit with a weapon, else 3), 0x305
//   artillery, 0x306 a bombing run (10), 0x307 11, 0x308 convoy, 0x309 and 0x30a use_ability, 0x310 go_to (-3), 0x311
//   destroy, 0x312 disband (out of unit mode disband_2 at the cursor), 0x313 activate at the cursor unless edit_lock (the
//   message 0x68ad7c), 0x314 automate 0, 0x315 hold, 0x316 and 0x317 go_home, 0x318 and 0x319 go_to a base (0x18; 0 and 1),
//   0x31a assemble, 0x31b explore, 0x31c wait, 0x31d unload, 0x31e upgrade, 0x31f give_veh, 0x320 designate, 0x321 sentry,
//   0x322 sentry ten turns, 0x323 skip, 0x324 set_patrol, 0x9f0 and 0x9f1 road_to (0x1b, 0x1c), 0x9f2..0x9f9 the
//   automations 0, 1, 2, 7, 6, 3, 4, 5;
// - HELP and the rest: 0x600 the scenario editor on, 0x702..0x70e help pages, 0x720..0x725 the tutorial's lessons (the
//   lesson word 0x8cc228, then 0x4bc6e0), 0x750 0x428df0, 0x751 the credits' movie (0x48c0a0), 0x800 chat, 0x801 a message
//   with a callback, 0x802 0x477f00, 0x803 custom faction, 0x804 time controls, 0x805 the upkeep base, 0x806 the time bonus,
//   0x807 and 0x808 end the turn.
// In the scenario editor (0x9a64c0 & 0x40) the editor's own commands follow: 0x601 (the view's 0x80 switched and the
// editor's pane shown or hidden, everything drawn again), 0x602..0x61b and 0xa00..0xa54 the editor's functions.
static void UI_THIS console_menu_proc(struct game_console *c, int id) {
    if (!*word_at(0x93a940)) {
        *word_at(0x93a944) = 1;
        return;
    }
    if (*word_at(QUITTING)) return;
    call_this(0x4bdde0, game_at(TUTWIN));
    console_go_reset();
    c->cursor_type = 0;
    clear_map_cursors();
    if (*word_at(NET_GAME)) {
        if (*word_at(FOCUS_ANYWAY) || *word_at(0x93e944) || *word_at(0x93e8c8)) {
            int menu = (id >> 8) & 0xff;
            if (menu && menu != 7 && menu != 8) return;
        }
        ((void (*)(const char *, int, int, int))game_at(0x6263f0))((const char *)game_at(0x68ad54), id, 0, 0);
    }
    if (c->veh_mode) {
        if (((this_fn)game_at(0x4e1f40))(c)) {
            console_set_view(c, 1);
            return;
        }
        if (c->veh_mode && c->veh < 0 && id != 0x5d) return;
    }
    if (id >= 0x900 && id < 0x913) console_terraform(c, c->veh, id - 0x900);

    switch (id) {
    case 0x51: console_menu_detail(c); break;
    case 0x52: console_menu_simple(c); break;
    case 0x53: console_set_preferences(); break;
    case 0x54: console_set_base_preferences(); break;
    case 0x55: console_set_adv_preferences(); break;
    case 0x56: console_set_auto_preferences(); break;
    case 0x57: console_set_av_preferences(); break;
    case 0x58: console_set_map_preferences(); break;
    case 0x59: call_cdecl1(0x5a9eb0, 0); break;
    case 0x5a: console_load_proc(c, 0, 0); break;
    case 0x5b: call_this(0x514b30, c); break;
    case 0x5c:
        if (*word_at(NET_GAME)) break;
        quit_question(0);
        if (*word_at(QUITTING)) *word_at(NET_QUIT) = 1;
        break;
    case 0x5d: quit_question(1); break;
    case 0x103: call_cdecl2(0x583cb0, c->player, -1); break;
    case 0x105: call_cdecl1(0x5b5620, c->player); break;
    case 0x106:
        if (*word_at(GAME_FLAGS) & 0x200) console_set_ai(c, c->player);
        break;
    case 0x107:
        if (!(*word_at(GAME_FLAGS) & 0x200)) console_set_tech(c, c->player);
        break;
    case 0x108: case 0x701: call_cdecl2(0x44cb60, 2, 0); break;
    case 0x109: call_cdecl(0x4ac9a0); break;
    case 0x10a: call_cdecl(0x4ac9f0); break;
    case 0x10b: call_cdecl(0x4aca40); break;
    case 0x10c: call_cdecl(0x4aca90); break;
    case 0x10d: call_cdecl(0x4acae0); break;
    case 0x10e: call_cdecl(0x4acb30); break;
    case 0x10f: call_cdecl1(0x4acb80, 0); break;
    case 0x110: call_cdecl1(0x476a50, 0); break;
    case 0x111: call_cdecl1(0x44ae50, 0); break;
    case 0x113:
        if (*word_at(0x7fe06c)) call_this(0x479c00, game_at(0x7fd648));
        else call_this(0x479970, game_at(0x7fd648));
        break;
    case 0x114: console_corner_market(c); break;
    case 0x115: console_show_scen_objectives(c); break;
    case 0x200:
        if (((this_fn)game_at(0x4e1f40))(c)) netmsg(0x68ad70);
        else console_set_move(c, 0);
        break;
    case 0x201: console_set_view(c, 0); break;
    case 0x203: case 0x204: case 0x205: case 0x206: case 0x207: case 0x208: console_proc_zoom_key(c, id, 0); break;
    case 0x209: console_toggle_flatten(c); break;
    case 0x20a: console_toggle_grid(c); break;
    case 0x20b: console_toggle_base_grid(c); break;
    case 0x20c: console_toggle_dest(); break;
    case 0x20d: console_desktop_again(); break;
    case 0x20f: console_survey(c); break;
    case 0x210: console_base_names(); break;
    case 0x211: console_name_landmark(c, -1, -1); break;
    case 0x212: console_erase_landmark(c, -1, -1); break;
    case 0x213: console_go_to(c, -1, -2, 0); break;
    case 0x214: console_center(); break;
    case 0x215: console_toggle_patrol(); break;
    case 0x216: console_prev_cursor(c); break;
    case 0x217: console_next_cursor(c); break;
    case 0x300: case 0x301: console_new_base(c, c->veh); break;
    case 0x302: console_oblit(c, c->veh); break;
    case 0x304: {
        int veh = c->veh;
        console_automate(c, veh, veh_triad(veh) == 2 && veh_weapon(veh)->offense ? 0xc : 3);
        break;
    }
    case 0x305: console_arty(c, c->veh); break;
    case 0x306: console_automate(c, c->veh, 10); break;
    case 0x307: console_automate(c, c->veh, 0xb); break;
    case 0x308: console_convoy(c, c->veh); break;
    case 0x309: case 0x30a: console_use_ability(c, c->veh); break;
    case 0x310: console_go_to(c, c->veh, -3, 0); break;
    case 0x311: console_destroy(c, c->veh); break;
    case 0x312:
        if (!c->veh_mode) console_disband_2(c, cursor_x(c), cursor_y(c));
        else console_disband(c, c->veh);
        break;
    case 0x313:
        if (((this_fn)game_at(0x4e1f40))(c)) netmsg(0x68ad7c);
        else call_activate(c, cursor_x(c), cursor_y(c), 1);
        break;
    case 0x314: console_automate(c, c->veh, 0); break;
    case 0x315: console_hold(c, c->veh, 0); break;
    case 0x316: case 0x317: console_go_home(c, c->veh); break;
    case 0x318: console_go_to(c, c->veh, 0x18, 0); break;
    case 0x319: console_go_to(c, c->veh, 0x18, 1); break;
    case 0x31a: console_assemble(c); break;
    case 0x31b: console_explore(c, c->veh); break;
    case 0x31c: console_wait(c, c->veh); break;
    case 0x31d: console_unload(c, c->veh); break;
    case 0x31e: console_upgrade(c, c->veh); break;
    case 0x31f: console_give_veh(c, c->veh); break;
    case 0x320: console_designate(c, c->veh); break;
    case 0x321: console_sentry(c, c->veh, 0); break;
    case 0x322: console_sentry(c, c->veh, 10); break;
    case 0x323: console_skip(c, c->veh); break;
    case 0x324: console_set_patrol(c, c->veh); break;
    case 0x600: call_this(0x4d9970, c); break;
    case 0x702: call_cdecl2(0x44cb60, 0, 0); break;
    case 0x703: call_cdecl2(0x44cb60, 1, 0); break;
    case 0x704: call_cdecl2(0x44cb60, 0xe, 0); break;
    case 0x705: call_cdecl2(0x44cb60, 4, 0); break;
    case 0x706: call_cdecl2(0x44cb60, 6, 0); break;
    case 0x707: call_cdecl2(0x44cb60, 7, 0); break;
    case 0x708: call_cdecl2(0x44cb60, 5, 0); break;
    case 0x709: call_cdecl2(0x44cb60, 8, 0); break;
    case 0x70a: call_cdecl2(0x44cb60, 3, 0); break;
    case 0x70b: call_cdecl2(0x44cb60, 0xa, 0); break;
    case 0x70c: call_cdecl2(0x44cb60, 0xb, 0); break;
    case 0x70d: call_cdecl2(0x44cb60, 0xc, 0); break;
    case 0x70e: call_cdecl2(0x44cb60, 0xf, 0); break;
    case 0x720: case 0x721: case 0x722: case 0x723: case 0x724: case 0x725: {
        static const int8_t lesson[6] = {0, 3, 1, 5, 7, 6};
        *word_at(0x8cc228) = lesson[id - 0x720];
        call_this(0x4bc6e0, game_at(TUTWIN));
        break;
    }
    case 0x750: call_cdecl(0x428df0); break;
    case 0x751: show_credits(); break;
    case 0x800: call_this1(0x515770, c, 0); break;
    case 0x801: game_x_pop((char *)game_at(0x68ad60), (int)game_va(0x5398e0)); break;
    case 0x802: call_this1(0x477f00, game_at(0x7fd648), 2); break;
    case 0x803: call_this(0x4dd1b0, c); break;
    case 0x804: call_this(0x515900, c); break;
    case 0x805: console_zoom_to_upkeep_base(c); break;
    case 0x806: call_this(0x517060, c); break;
    case 0x807: case 0x808: console_end_my_turn(c); break;
    case 0x9f0: console_road_to(c, c->veh, 0x1b); break;
    case 0x9f1: console_road_to(c, c->veh, 0x1c); break;
    case 0x9f2: console_automate(c, c->veh, 0); break;
    case 0x9f3: console_automate(c, c->veh, 1); break;
    case 0x9f4: console_automate(c, c->veh, 2); break;
    case 0x9f5: console_automate(c, c->veh, 7); break;
    case 0x9f6: console_automate(c, c->veh, 6); break;
    case 0x9f7: console_automate(c, c->veh, 3); break;
    case 0x9f8: console_automate(c, c->veh, 4); break;
    case 0x9f9: console_automate(c, c->veh, 5); break;
    default: break;
    }

    if (!(*word_at(VIEW_FLAGS) & 0x40)) return;
    switch (id) {
    case 0x601: editor_view(0); break;
    case 0x602: call_this(0x4ded00, c); break;
    case 0x603: call_this1(0x4dda50, c, -1); break;
    case 0x604: call_cdecl1(0x5be530, c->player); break;
    case 0x605: call_this(0x4dfad0, c); break;
    case 0x606: call_this(0x4df4f0, c); break;
    case 0x607: call_this(0x4dd6f0, c); break;
    case 0x608: call_this(0x4e0120, c); break;
    case 0x609: call_this(0x4e0210, c); break;
    case 0x60a: call_this(0x4e05e0, c); break;
    case 0x60b: call_this(0x4e0290, c); break;
    case 0x60c: call_this(0x4e09b0, c); break;
    case 0x60d: call_cdecl(0x5adbf0); break;
    case 0x60e: console_show_movies(c); break;
    case 0x60f: call_this(0x4dbc40, c); break;
    case 0x610: call_this(0x4dbb40, c); break;
    case 0x611: call_this(0x4db870, c); break;
    case 0x612: call_this(0x4dbd20, c); break;
    case 0x613: call_this(0x4dbfb0, c); break;
    case 0x614: call_this(0x4dc230, c); break;
    case 0x615: call_this(0x4dc520, c); break;
    case 0x616: call_this(0x4dccc0, c); break;
    case 0x617: call_this(0x4dc860, c); break;
    case 0x618: call_this(0x4e1f20, c); break;
    case 0x619: call_this(0x4e1f30, c); break;
    case 0x61a: console_load_proc(c, 1, 0); break;
    case 0x61b: call_cdecl1(0x5a9eb0, 1); break;
    case 0xa00: call_this(0x4e09e0, c); break;
    case 0xa01: call_this(0x4e0a00, c); break;
    case 0xa10: case 0xa11: case 0xa12: case 0xa13: case 0xa14: call_this1(0x4e0a50, c, id - 0xa10); break;
    case 0xa15: call_this(0x4e0b00, c); break;
    case 0xa16: call_this1(0x4e0a50, c, 5); break;
    case 0xa17: call_this1(0x4e14d0, c, 1); break;
    case 0xa18: call_this1(0x4e14d0, c, 0); break;
    case 0xa19: call_this(0x4e0ad0, c); break;
    case 0xa20: case 0xa21:
        ((mw_xyf_fn)game_at(0x46b510))(console_map(), cursor_x(console()), cursor_y(console()), id - 0xa20);
        break;
    case 0xa24: call_this(0x4e0ea0, c); break;
    case 0xa30: call_this(0x4e0fa0, c); break;
    case 0xa31: call_this(0x4e0fd0, c); break;
    case 0xa32: call_this(0x4e10c0, c); break;
    case 0xa36: call_this(0x4e13e0, c); break;
    case 0xa37: call_this(0x4e14a0, c); break;
    case 0xa40: call_this(0x4e1190, c); break;
    case 0xa41: call_this(0x4e1200, c); break;
    case 0xa48: call_this(0x4e0f30, c); break;
    case 0xa50: call_this(0x4e1290, c); break;
    case 0xa51: call_this(0x4e0f80, c); break;
    case 0xa52: call_this(0x4e1300, c); break;
    case 0xa53: call_this(0x4e1380, c); break;
    case 0xa54: call_this(0x4e1f70, c); break;
    default: break;
    }
}

// ---- give_hints ---------------------------------------------------------------------------------------------------

// The tutorial's notes about the unit whose turn it is (give_hints, 0x511bb0; veh_turn calls it when the tutorial is on, bit 0x20
// of 0x9a6490, and the unit has no order). A chain of conditions: the first that holds shows its note (TutWin's tut_map, with a
// label, the square the note points at, a unit or -1, a picture or none, the answer bits the note's buttons add to 0x9a64bc and a
// second square or -1) and ends the chain, with three exceptions: the note about a base left empty goes on down the chain (so a
// second note can follow it in the same call), the notes about formers' work (and the formers' first one) add bit 0x400 to the
// game's state word, which ends the chain at that point in later calls, and the formers' note for goal 0x29 shows only on a solar
// collector but adds the bit either way. tut_check and tut_check2 both mark the note they let through as shown, so the order of
// their calls matters: where a condition is tested after one (the turn number after tut_check(8)), a false one still marks the
// note. The sea and air units' first notes (0x68a674, 0x68a67c) sit in the land units' part of the chain, which only land units
// reach: no unit can see them.

static struct map_tile *hint_square(int x, int y) { return &(*game_map)[(x >> 1) + y * *game_map_half_width]; }
static int hint_flat(void) { return *game_map_flat & 1; }
static int hint_on_map(int x, int y) { return y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width; }
static int hint_wrap(int x) {
    if (hint_flat()) return x;
    if (x < 0) return x + *game_map_width;
    if (x >= *game_map_width) return x - *game_map_width;
    return x;
}
static int hint_altitude(int x, int y) { return hint_square(x, y)->climate & 0xe0; }

// Whether the square shows well inside the main map window: two squares in from each edge (the window's column count
// wrapped round a map that is not flat), and for a square above altitude 3 its raised picture still two rows under the top.
static int hint_in_view(const struct console_hints_io *io, int x, int y) {
    const int32_t *v = io->view;
    if (hint_on_map(x, y)) {
        unsigned c = hint_square(x, y)->climate;
        if ((c & 0xe0) > 0x60 && y - (int)(c >> 5) + 3 < v[1] + 2) return 0;
    }
    if (y < v[1] + 2 || y >= v[13] + v[11] + v[1] - 2) return 0;
    if (!hint_flat()) {
        if (x < v[0] + 2) x += *game_map_width;
        if (x >= v[12] + v[10] + v[0] - 2) x -= *game_map_width;
    }
    return x >= v[0] + 2 && x < v[12] + v[10] + v[0] - 2;
}

// How good a base site the square is: 0 inside a base's radius, else the site value the square keeps, worked out (world_site)
// and kept (site_set) when it has none yet.
static int hint_site(const struct console_hints_io *io, int x, int y) {
    const struct map_tile *t = hint_square(x, y);
    if (t->bits & MAP_BASE_RADIUS) return 0;
    int s = t->owner_site >> 4;
    if (s) return s;
    s = io->world_site(x, y);
    io->site_set(x, y, s);
    return s;
}

// A base or a unit of a faction (0 to 7) on the square, as the map's bits and its owner nibble tell (`bits` 1: a base only).
static int hint_occupied(int x, int y, uint32_t bits) {
    const struct map_tile *t = hint_square(x, y);
    return (t->bits & bits) && (t->owner_site & 0xf) < 8;
}

// The faction's leader and name for a note's text: its title, the leader's name and the faction's noun as parse_says' slots 1 to
// 3, each with its grammar.
static void hint_say_faction(const struct console_hints_io *io, int f) {
    const struct faction_def *d = &game_faction_defs[f];
    *io->plural = 0;
    *io->gender = d->leader_female;
    io->parse_says(1, d->leader_title);
    *io->plural = 0;
    *io->gender = d->leader_female;
    io->parse_says(2, d->leader_name);
    *io->gender = d->noun_gender;
    *io->plural = d->noun_plural;
    io->parse_says(3, d->noun);
}

static void hint_say_unit(const struct console_hints_io *io, int proto, int stats_slot, int name_slot) {
    io->buf[0] = 0;
    io->say_stats(io->buf, proto);
    io->parse_says(stats_slot, io->buf);
    io->parse_says(name_slot, game_protos[proto].name);
}

static void hint_say_home(const struct console_hints_io *io, const struct veh *V) {
    io->buf[0] = 0;
    io->say_base(io->buf, V->home_base);
    io->parse_says(0, io->buf);
}

_Static_assert(offsetof(struct faction_data, units_active) == 0x858, "units_active");
_Static_assert(offsetof(struct faction_data, total_combat_units) == 0x1058, "total_combat_units");
_Static_assert(offsetof(struct faction_data, region_best_site) == 0x187c, "region_best_site");
_Static_assert(offsetof(struct faction_def, leader_title) == 0x4c, "leader_title");
_Static_assert(offsetof(struct faction_def, leader_name) == 0x34, "leader_name");
_Static_assert(offsetof(struct faction_def, noun_gender) == 0x2fc, "noun_gender");

void console_hints(const struct console_hints_io *io) {
    int veh = *io->veh, me;
    const struct veh *V = &game_vehs[veh];
    if (V->state & 0x4200) return;
    if (*io->net_game) return;
    if (io->win_visible(0x6a7628) || io->win_visible(0x8a6270)) return;  // the base screen, or 0x8a6270
    int x = V->x, y = V->y;
    const struct unit_proto *P = &game_protos[V->proto];
    int triad = game_chassis[P->chassis].triad;

    if (V->state & 0x2000) {
        // A unit that has just been built.
        if (P->plan <= 3 && V->home_base >= 0 && io->tut_check(8) && *io->turn < 25) {
            hint_say_home(io, V);
            io->parse_says(1, P->name);
            io->tut_map(0x68a610, x, y, veh, 0, 0, -1, -1);
            return;
        }
        if (P->plan <= 3 && io->tut_check(0x10) && *io->turn >= 40) {
            io->tut_map(0x68a618, x, y, veh, 0, 0, -1, -1);
            return;
        }
        me = *io->player;
        if (P->plan == 9 && game_factions[me].units_active[V->proto] == 1 && io->tut_check(0x10000) && triad != TRIAD_SEA) {
            hint_say_home(io, V);
            io->parse_says(1, P->name);
            *io->tour = 2;
            io->tut_map(0x68a624, x, y, veh, 0, 0x100, -1, -1);
            *io->state |= 0x400;
            return;
        }
        if (P->plan == 8 && triad == TRIAD_LAND && !(*io->answered & 0x1000000)) {
            // A colony pod: the best base site among the radius table's squares 49 to 288 that show in the main map window, on
            // the pod's continent, in the player's territory, seen, neither fungus on land nor rocky (the last of equal ones).
            int best_x = -1, best_y = -1, best = 0;
            io->focus(x, y, *io->current_faction);
            for (int i = 49; i < 49 + 240; i++) {
                int sx = io->base_dx[i] + x;
                if (!hint_flat()) sx = hint_wrap(sx);
                int sy = io->base_dy[i] + y;
                if (!hint_on_map(sx, sy) || !hint_in_view(io, sx, sy)) continue;
                const struct map_tile *t = hint_square(sx, sy);
                if (t->region != hint_square(x, y)->region) continue;
                me = *io->player;
                if (io->whose_territory(me, sx, sy) != me) continue;
                if (!(game_factions[me].flags & 0x200) && !(t->visibility & (1u << me))) continue;
                if ((t->bits & MAP_FUNGUS) && (t->climate & 0xe0) >= 0x40) continue;
                if ((t->rocky_lock & 0xc0) > 0x40) continue;
                int s = hint_site(io, sx, sy);
                if (s >= best) best = s, best_x = sx, best_y = sy;
            }
            veh = *io->veh;
            hint_say_home(io, &game_vehs[veh]);
            if (game_faction_defs[*io->current_faction].rule_flags & 0x100) return;  // an aquatic faction
            io->tut_map(0x68a634, x, y, *io->veh, 0, 0x1000000, best_x, best_y);
            return;
        }
    }

    if (*io->note_shown) return;
    int air = triad == TRIAD_AIR;
    if (V->damage && io->tut_check(0x200000)) {
        io->tut_map(0x68a640, x, y, veh, 0, 0, -1, -1);
        return;
    }
    if (triad == TRIAD_LAND && hint_altitude(x, y) >= 0x60) {
        // A land unit on land. Mind worms next to it first.
        for (int d = 0; d < 8; d++) {
            int nx = hint_wrap(io->near_dx[d] + x), ny = io->near_dy[d] + y;
            if (!hint_on_map(nx, ny)) continue;
            int u = io->veh_at(nx, ny);
            if (u >= 0 && !game_vehs[u].faction && game_vehs[u].proto == 8 && io->tut_check(0x4000000)) {
                io->tut_map(0x68a648, nx, ny, u, 0, 0, -1, -1);
                return;
            }
        }
        const struct rules_chassis *C = &game_chassis[P->chassis];
        int offense = game_weapons[P->weapon].offense;
        if (C->triad == TRIAD_LAND && C->speed == 2 && offense && io->tut_check(0x2000000)) {
            hint_say_unit(io, V->proto, 1, 0);
            io->tut_map(0x68a654, x, y, veh, 0, 0, -1, -1);
            return;
        }
        if (C->triad == TRIAD_LAND && C->speed == 1 && offense > 1 && !io->can_arty(V->proto) && io->tut_check(0x40000000)) {
            hint_say_unit(io, V->proto, 1, 0);
            io->tut_map(0x68a660, x, y, veh, 0, 0, -1, -1);
            return;
        }
        if (C->triad == TRIAD_LAND && io->can_arty(V->proto) && io->tut_check((int)0x80000000)) {
            io->buf[0] = 0;
            io->parse_says(0, P->name);
            io->tut_map(0x68a668, x, y, veh, 0, 0, -1, -1);
            return;
        }
        if (C->triad == TRIAD_SEA) {
            if (!(*io->seen & 0x20)) {
                io->tut_map(0x68a674, x, y, veh, 0, 0, -1, -1);
                *io->seen |= 0x20;
                return;
            }
            *io->seen |= 0x20;
        }
        if (C->triad == TRIAD_AIR) {
            if (!(*io->seen & 0x40)) {
                io->tut_map(0x68a67c, x, y, veh, 0, 0, -1, -1);
                *io->seen |= 0x40;
                return;
            }
            *io->seen |= 0x40;
        }
        // In one of the player's bases: what the AI would do with the unit, for a base with more than two citizens, a player with
        // more than three combat units or more than one unit of the design.
        int b = io->base_at(x, y);
        me = *io->player;
        if (b >= 0 && game_bases[b].faction == me
            && (game_bases[b].pop_size > 2 || game_factions[me].total_combat_units > 3 || game_factions[me].units_active[V->proto] > 1)
            && io->enemy_move(-1 - veh) && !(*io->answered & 0x800000)) {
            io->buf[0] = 0;
            io->say_stats(io->buf, V->proto);
            io->parse_says(2, io->buf);
            io->parse_says(0, game_bases[b].name);
            io->parse_says(1, P->name);
            uint32_t label = 0x68a690;
            if (P->plan == 2) {
                int off = game_weapons[P->weapon].offense;
                if (game_armor[P->armor].defense > off && off == 1) label = 0x68a684;
            }
            io->tut_map(label, x, y, veh, 0, 0x800000, -1, -1);
            return;
        }
        // From turn 20, for an armed unit: a base of the player's with no unit in it and more than one citizen, shown in the map
        // window, once (tut_check2(0x100)) and again every 20 turns. The chain goes on after this note.
        if (*io->turn >= 20 && !(*io->answered & 0x4000000) && game_weapons[P->weapon].offense) {
            for (int i = 0; i < *game_base_count; i++) {
                const struct base *B = &game_bases[i];
                if (B->faction != *io->player || io->veh_at(B->x, B->y) >= 0 || B->pop_size == 1) continue;
                if (!hint_in_view(io, B->x, B->y)) continue;
                if (io->tut_check2(0x100) || *io->turn % 20 == 0) {
                    io->parse_says(0, B->name);
                    io->tut_map(0x68a69c, B->x, B->y, -1, 0, 0x4000000, -1, -1);
                    break;
                }
            }
        }
    }

    // Every unit not in a base. A supply crawler; the three ships that come with the game's first designs (16 to 18).
    if (hint_occupied(x, y, MAP_BASE)) return;
    if (P->plan == 12 && io->tut_check(0x1000000)) {
        io->tut_map(0x68a6a8, x, y, veh, 0, 0, -1, -1);
        return;
    }
    if (io->tut_check2(0x20000) && (V->proto == 16 || V->proto == 17 || V->proto == 18)) {
        io->tut_map(0x68a6b4, x, y, veh, 0, 0, -1, -1);
        return;
    }
    // Native life next to it: Isles of the Deep (15) and Sealurks (14).
    for (int d = 0; d < 8; d++) {
        int nx = hint_wrap(io->near_dx[d] + x), ny = io->near_dy[d] + y;
        if (!hint_on_map(nx, ny)) continue;
        int u = io->veh_at(nx, ny);
        if (u < 0 || game_vehs[u].faction) continue;
        if (game_vehs[u].proto == 15 && io->tut_check2(0x80000)) {
            io->tut_map(0x68a6bc, nx, ny, u, 0, 0, -1, -1);
            return;
        }
        if (game_vehs[u].proto == 14 && io->tut_check2(0x40000)) {
            io->tut_map(0x68a6cc, nx, ny, u, 0, 0, -1, -1);
            return;
        }
    }
    // A resource next to it, on a square free of bases, units, pods and improvements: its kind's note, with its picture.
    for (int d = 0; d < 8; d++) {
        int nx = hint_wrap(io->near_dx[d] + x), ny = io->near_dy[d] + y;
        if (!hint_on_map(nx, ny) || hint_occupied(nx, ny, MAP_BASE | MAP_UNIT)) continue;
        if (hint_square(nx, ny)->bits & 0x81e02850) continue;
        if (io->goody_at(nx, ny)) continue;
        int kind = io->bonus_at(nx, ny);
        static const uint32_t labels[3] = {0x68a6d4, 0x68a6e4, 0x68a6f4};
        static const int bits[3] = {0x20000, 0x40000, 0x80000};
        if (kind < 1 || kind > 3 || !io->tut_check(bits[kind - 1])) continue;
        int k = io->bonus_at(nx, ny);
        io->tut_map(labels[kind - 1], nx, ny, -1, 0x75b230 + 88 * (uint32_t)(air + 2 * k - 2), 0, -1, -1);
        return;
    }
    // Fungus under it, on land or (altitude 2) in shallow water.
    const struct map_tile *here = hint_square(x, y);
    if ((here->bits & MAP_FUNGUS) && (here->climate & 0xe0) >= 0x40) {
        if ((here->climate & 0xe0) >= 0x60) {
            if (io->tut_check(0x100)) {
                io->tut_map(0x68a700, x, y, -1, 0, 0, -1, -1);
                return;
            }
        } else if (io->tut_check(0x8000)) {
            io->tut_map(0x68a710, x, y, -1, 0, 0, -1, -1);
            return;
        }
    }
    if (*io->state & 0x400) return;

    if (P->plan == 8 && !(*io->answered & 0x10000)) {
        // A colony pod on a good site: one of 4 or more or at least as good as the best site the player knows of on the
        // continent (reset_territory's count), and no square of its radius outside other factions' land better.
        int s = hint_site(io, x, y);
        me = *io->player;
        if (s < 4 && s < game_factions[me].region_best_site[hint_square(x, y)->region]) return;
        for (int i = 0; i < 21; i++) {
            int sx = hint_wrap(io->base_dx[i] + x), sy = io->base_dy[i] + y;
            if (!hint_on_map(sx, sy)) continue;
            int o = io->whose_territory(*io->player, sx, sy);
            if (o >= 0 && o != *io->player) continue;
            if (hint_site(io, sx, sy) > s) return;
        }
        io->tut_map(0x68a71c, x, y, *io->veh, 0, 0x10000, -1, -1);
        return;
    }
    if (P->plan == 9 && !air) {
        // Formers near one of the player's bases (within two squares): what to build where they stand.
        int b = io->base_find2(x, y, *io->player);
        if (b < 0) return;
        if (*io->base_find_dist <= 2) {
            me = *io->player;
            if (io->at_goal(me, 0x29, x, y) && !(*io->answered & 0x200000)) {
                io->parse_says(0, (*io->current_base)->name);
                if (hint_square(x, y)->bits & MAP_SOLAR) io->tut_map(0x68a728, x, y, -1, 0, 0x200000, -1, -1);
                *io->state |= 0x400;
                return;
            }
            int t = io->can_terraform(*io->player, x, y, b);
            if (t == 4) {
                if (!(*io->answered & 0x100000) && !(hint_square(x, y)->bits & MAP_FARM)) {
                    *io->state |= 0x400;
                    io->parse_says(0, game_bases[b].name);
                    io->tut_map(0x68a734, x, y, -1, 0x79204c, 0x100000, -1, -1);
                    return;
                }
            } else if (t == 6 && !(*io->answered & 0x40000)) {
                io->tut_map(0x68a740, x, y, -1, 0x776a50, 0x40000, -1, -1);
                *io->state |= 0x400;
                return;
            } else if (t == 7 && !(*io->answered & 0x20000)) {
                io->tut_map(0x68a74c, x, y, -1, 0x7991f8, 0x20000, -1, -1);
                *io->state |= 0x400;
                return;
            } else if (t == 8 && !(*io->answered & 0x400000)) {
                io->tut_map(0x68a758, x, y, -1, 0, 0x400000, -1, -1);
                *io->state |= 0x400;
                return;
            }
            if ((io->at_goal(*io->player, 0x79, x, y) || io->good_sensor(*io->current_faction, x, y))
                && !(*io->answered & 0x2000000)) {
                io->tut_map(0x68a764, x, y, -1, 0, 0x2000000, -1, -1);
                *io->state |= 0x400;
                return;
            }
            uint32_t bits = hint_square(x, y)->bits;
            if (!(bits & MAP_ROAD) && !(*io->answered & 0x80000) && ((bits & MAP_MINE) || io->at_goal(*io->player, 9, x, y))) {
                io->tut_map(0x68a770, x, y, -1, 0, 0x80000, -1, -1);
                *io->state |= 0x400;
                return;
            }
        }
    }

    // A pod next to it (on land for a unit not of the air, at sea for an air unit), with its picture.
    if (!(*io->seen & 0x2000)) {
        for (int d = 0; d < 8; d++) {
            int nx = hint_wrap(io->near_dx[d] + x), ny = io->near_dy[d] + y;
            if (!hint_on_map(nx, ny) || !io->goody_at(nx, ny)) continue;
            if ((hint_altitude(nx, ny) < 0x60) != air) continue;
            if (!io->tut_check(0x2000)) return;
            io->tut_map(0x68a77c, nx, ny, -1, 0x77aff8 + 44 * (uint32_t)(air + 2 * ((7 * nx + 5 * ny) % 3)), 0, -1, -1);
            return;
        }
    }
    // Another faction's base next to it.
    if (!(*io->seen & 0x8000000)) {
        for (int d = 0; d < 8; d++) {
            int nx = hint_wrap(io->near_dx[d] + x), ny = io->near_dy[d] + y;
            if (!hint_on_map(nx, ny)) continue;
            int b = io->base_at(nx, ny);
            if (b < 0 || game_bases[b].faction == *io->player) continue;
            if (!io->tut_check(0x8000000)) return;
            io->parse_says(0, game_bases[b].name);
            hint_say_faction(io, game_bases[b].faction);
            io->tut_map(0x68a788, nx, ny, -1, 0, 0, -1, -1);
            return;
        }
    }
    // Another faction's unit next to it, not in a base.
    if (!(*io->seen & 0x10000000)) {
        for (int d = 0; d < 8; d++) {
            int nx = hint_wrap(io->near_dx[d] + x), ny = io->near_dy[d] + y;
            if (!hint_on_map(nx, ny) || hint_occupied(nx, ny, MAP_BASE)) continue;
            int u = io->veh_at(nx, ny);
            if (u < 0 || game_vehs[u].faction == *io->player || !game_vehs[u].faction) continue;
            if (!io->tut_check(0x10000000)) return;
            hint_say_faction(io, game_vehs[u].faction);
            io->tut_map(0x68a794, nx, ny, u, 0, 0, -1, -1);
            return;
        }
    }
    // Another faction's territory next to it, on a free square, the unit's own square not in it.
    if (*io->seen & 0x20000000) return;
    for (int d = 0; d < 8; d++) {
        int nx = hint_wrap(io->near_dx[d] + x), ny = io->near_dy[d] + y;
        if (!hint_on_map(nx, ny) || hint_occupied(nx, ny, MAP_BASE | MAP_UNIT)) continue;
        int o = io->whose_territory(*io->player, nx, ny);
        if (o == *io->player || o < 0) continue;
        if (io->whose_territory(*io->player, x, y) == o) continue;
        if (!io->tut_check(0x20000000)) return;
        hint_say_faction(io, o);
        io->tut_map(0x68a7a0, nx, ny, -1, 0, 0, -1, -1);
        return;
    }
}

// The game's side of give_hints: its words by address and its functions called at their game addresses (so quiet.c's shadow-only
// hooks stay in front of the ones Chiron has rebuilt).
typedef int(UI_CDECL *hint_int2_fn)(int a, int b);
typedef int(UI_CDECL *hint_int3_fn)(int a, int b, int c);
typedef void(UI_CDECL *hint_say_fn)(char *buf, int id);
typedef int(UI_THIS *hint_visible_fn)(void *w);
typedef void(UI_THIS *hint_focus_fn)(void *c, int x, int y, int faction);
static int hint_win_visible(uint32_t win) { return ((hint_visible_fn)game_at(0x5f7e90))(game_at(win)); }
static int hint_tut_check(int bit) { return game_tut_check(bit); }
static int hint_tut_check2(int bit) { return game_tut_check2(bit); }
static void hint_tut_map(uint32_t label, int x, int y, int veh, uint32_t picture, int mode, int x2, int y2) {
    game_tut_map(game_at(TUTWIN), (char *)game_at(label), x, y, veh, picture ? game_at(picture) : NULL, mode, x2, y2);
}
static void hint_focus(int x, int y, int faction) { ((hint_focus_fn)game_at(0x5108a0))(game_at(CONSOLE_BASE), x, y, faction); }
static int hint_whose_territory(int faction, int x, int y) { return game_whose_territory(faction, x, y, 0, 0); }
static int hint_world_site(int x, int y) { return game_world_site(x, y, 0); }
static void hint_site_set(int x, int y, int site) { ((hint_int3_fn)game_at(0x591b50))(x, y, site); }
static int hint_veh_at(int x, int y) { return game_veh_at(x, y); }
static int hint_can_arty(int proto) { return ((hint_int2_fn)game_at(0x5c0db0))(proto, 1); }
static int hint_enemy_move(int veh) { return game_enemy_move(veh); }
static int hint_base_at(int x, int y) { return game_base_at(x, y); }
static int hint_goody_at(int x, int y) { return ((hint_int2_fn)game_at(0x592140))(x, y); }
static int hint_bonus_at(int x, int y) { return ((hint_int3_fn)game_at(0x592030))(x, y, 0); }
static int hint_base_find2(int x, int y, int faction) { return game_base_find2(x, y, faction); }
static int hint_at_goal(int faction, int goal, int x, int y) { return game_at_goal(faction, goal, x, y); }
static int hint_can_terraform(int faction, int x, int y, int base) { return game_can_terraform(faction, x, y, 0, base); }
static int hint_good_sensor(int faction, int x, int y) { return ((hint_int3_fn)game_at(0x564eb0))(faction, x, y); }
static void hint_say_base_fn(char *buf, int base) { ((hint_say_fn)game_at(0x4e3a00))(buf, base); }
static void hint_say_stats(char *buf, int proto) { game_say_stats_3(buf, proto); }
static void hint_parse_says(int slot, const char *text) { game_parse_says(slot, (char *)text, -1, -1); }

static void UI_THIS console_give_hints(struct game_console *c) {
    struct console_hints_io io = {
        .veh = &c->veh, .player = &c->player,
        .turn = game_turn, .net_game = game_net_multiplayer, .note_shown = game_tutorial_moves_seen, .tour = word_at(0x8cc228),
        .base_find_dist = game_base_find_dist, .current_faction = game_current_faction, .gender = game_parse_gender,
        .plural = game_parse_plural, .seen = (uint32_t *)word_at(0x9a64ac), .answered = (uint32_t *)word_at(0x9a64bc),
        .state = game_state, .current_base = game_current_base, .buf = game_at(0x9b86a0),
        .view = mw_word(console_map(), 0x1dda4), .near_dx = game_radius_near_x, .near_dy = game_radius_near_y,
        .base_dx = game_radius_x, .base_dy = game_radius_y,
        .win_visible = hint_win_visible, .tut_check = hint_tut_check, .tut_check2 = hint_tut_check2, .tut_map = hint_tut_map,
        .focus = hint_focus, .whose_territory = hint_whose_territory, .world_site = hint_world_site, .site_set = hint_site_set,
        .veh_at = hint_veh_at, .can_arty = hint_can_arty, .enemy_move = hint_enemy_move, .base_at = hint_base_at,
        .goody_at = hint_goody_at, .bonus_at = hint_bonus_at, .base_find2 = hint_base_find2, .at_goal = hint_at_goal,
        .can_terraform = hint_can_terraform, .good_sensor = hint_good_sensor, .say_base = hint_say_base_fn,
        .say_stats = hint_say_stats, .parse_says = hint_parse_says,
    };
    console_hints(&io);
}

// ---- The virtual-table thunks of the Console's Win part (0x51de30..0x51df20) ----------------------------------
//
// The Console's Win part (0x939444) has its own vtable (0x66ec18), whose slots for the Win's handlers are thunks: each
// takes the Console back from the Win part by the displacement word before it, and, for a MapWin method, on to the
// MapWin part by 0x2328 less, then jumps to the method. Ours call the method at its game address, so its hook applies.
// The frame handlers' thunks (0x51def0, 0x51df00, 0x51df10, 0x51df30, 0x51df40) are left with the handlers they reach
// (see the header), the deleting destructors' (0x51dde0, 0x51df50, 0x51df70) with the destructor, and on_sys_close's
// (0x51de60, slot 0x38) with on_sys_close: a scene's `close` ends the process in DefWindowProc, so nothing sees it.
typedef int(UI_THIS *th2_fn)(void *, int, int);
static uint8_t *th_console(void *p) { return (uint8_t *)p - *(int32_t *)((uint8_t *)p - 4); }
#define TH2(name, target, adj) \
    static int UI_THIS name(void *p, int a, int b) { return ((th2_fn)game_at(target))(th_console(p) - (adj), a, b); }
TH2(con_th_mouse_move, 0x46f000, 0x2328)     // 0x51de70, slot 0x44
TH2(con_th_key_click, 0x5178c0, 0)           // 0x51ded0, slot 0x64: on_key_click (ch, key)
#define CON_TH() 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00  // sub ecx, [ecx-4]; sub ecx, 0x2328
#define CON_TH0(rel0) 0x2b, 0x49, 0xfc, 0xe9, rel0                         // sub ecx, [ecx-4]; jmp (rel32's first byte)
// Left to the original: the thunks whose plants no scene could show, or that no scene reaches: slot 0x10 (0x51de30, to
// MapWin's forward to go_reset), on_redraw (0x51de40), on_resize (0x51de50), left click (0x51de80), left up (0x51dea0, to a
// lone `ret 8`), right click (0x51deb0), right down (0x51dec0), left down (0x51de90: its y moved by 40 changed no snap of
// mapwin_mouse.scene), left double click (0x51dee0, to a lone `ret 8`) and
// on_button_clicked (0x51df20: the Console reaches its map's buttons only through its frame handlers, which nothing sends).

// ---- Hooks ----------------------------------------------------------------------------------------------------

static const struct hook console_hooks[] = {
    UI_HOOK(0x510400, console_cursor_on, 0x55, 0x8b, 0xec, 0x51, 0x53),                        // push ebp; mov ebp, esp; push ecx; push ebx
    UI_HOOK(0x510520, console_cursor_off, 0x56, 0x57, 0xc7, 0x81, 0x10, 0x3d, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x510c90, console_cursor_to, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),                  // ...; push esi; mov esi, ecx
    UI_HOOK(0x5148b0, console_move_cursor, 0x55, 0x8b, 0xec, 0x8b, 0x15, 0xb8, 0x92, 0x93, 0x00),
    UI_HOOK(0x50f650, console_clear_group, 0xc7, 0x81, 0x1c, 0x3d, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x514ef0, console_set_preferences, 0x6a, 0x00, 0xb9, 0xd8, 0x78, 0x85, 0x00),      // push 0; mov ecx, PrefWin
    UI_HOOK(0x514f00, console_set_adv_preferences, 0x6a, 0x01, 0xb9, 0xd8, 0x78, 0x85, 0x00),
    UI_HOOK(0x514f10, console_set_auto_preferences, 0x6a, 0x03, 0xb9, 0xd8, 0x78, 0x85, 0x00),
    UI_HOOK(0x514f20, console_set_base_preferences, 0x6a, 0x02, 0xb9, 0xd8, 0x78, 0x85, 0x00),
    UI_HOOK(0x514f30, console_set_av_preferences, 0x6a, 0x04, 0xb9, 0xd8, 0x78, 0x85, 0x00),
    UI_HOOK(0x514f40, console_set_map_preferences, 0x6a, 0x05, 0xb9, 0xd8, 0x78, 0x85, 0x00),
    UI_HOOK(0x51de70, con_th_mouse_move, CON_TH()),
    UI_HOOK(0x51ded0, con_th_key_click, CON_TH0(0xe8), 0x99, 0xff, 0xff),
    UI_HOOK(0x50f460, console_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xe5, 0xd2, 0x65, 0x00),  // push ebp; mov ebp, esp; push -1; push handler
    UI_HOOK(0x51d7d0, console_close, 0x56, 0x57, 0x8b, 0xf1, 0x33, 0xff),                         // push esi; push edi; mov esi, ecx; xor edi, edi
    UI_HOOK_CALL(0x51d890, console_init, 0x53, 0x56, 0x8b, 0xf1, 0xe8, 0x37, 0xff, 0xff, 0xff),    // push ebx; push esi; mov esi, ecx; call close
    UI_HOOK(0x51d720, console_menu_daemon, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),                   // push ebp; mov ebp, esp; mov eax, [ebp+8]
    UI_HOOK(0x5150d0, console_proc_zoom_key, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // push ebp; mov ebp, esp; sub esp, 16
    UI_HOOK(0x510490, console_cursor_on_2, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x53),           // ...; mov eax, [ebp+12]; push ebx
    UI_HOOK(0x5105c0, console_selecting, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0xf1),             // ...; push ebx; push esi; mov esi, ecx
    UI_HOOK(0x5107e0, console_selected, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x81, 0x10, 0x3d, 0x02, 0x00),  // ...; push ecx; mov eax, [ecx+0x23d10]
    UI_HOOK(0x510ce0, console_ready_search_entry, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),          // ...; sub esp, 28
    UI_HOOK(0x510f50, console_ready, 0x55, 0x8b, 0xec, 0x51, 0x56, 0x57),                       // ...; push ecx; push esi; push edi
    UI_HOOK(0x511520, console_set_move, 0x55, 0x8b, 0xec, 0x51, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // ...; push ecx; mov eax, [0x93f660]
    UI_HOOK(0x4d24c0, console_hold, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),                        // ...; sub esp, 8
    UI_HOOK(0x4d2220, console_sentry, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x55, 0x08),                // ...; push ecx; mov edx, [ebp+8]
    UI_HOOK(0x4d7ee0, console_set_patrol, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),                  // ...; mov eax, [ebp+8]
    UI_HOOK(0x4d7de0, console_go_home, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x6a, 0x00),               // ...; push ebx; push esi; push 0
    UI_HOOK(0x5109b0, console_cursor_next, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x53),  // ...; mov eax, [ebp+12]; push ebx
    UI_HOOK(0x5108a0, console_focus, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // ...; sub esp, 8
    UI_HOOK(0x514880, console_update_data, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0xd2, 0x7a, 0x00),  // ...; mov eax, [ebp+8]; mov ecx, InfoWin
    UI_HOOK(0x4d04a0, console_wait, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56),  // ...; mov eax, [ebp+8]; push esi
    UI_HOOK(0x4d7be0, console_road_to, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56),              // ...; mov eax, [ebp+8]; push esi
    UI_HOOK(0x4d7cf0, console_designate, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x8d, 0x0c, 0x40),  // ...; lea ecx,[eax+eax*2]
    UI_HOOK(0x4d8a70, console_automate, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x53, 0x8b, 0x5d, 0x0c),  // ...; mov ebx,[ebp+12]
    UI_HOOK(0x4d8fa0, console_convoy, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x18, 0x6a, 0x00, 0x6a, 0xff),  // ...; sub esp,24; push 0; push -1
    UI_HOOK(0x4d9170, console_arty, 0x55, 0x8b, 0xec, 0x51, 0x56, 0x57, 0x8b, 0x7d, 0x08),    // ...; push ecx; push esi; push edi; mov edi,[ebp+8]
    UI_HOOK(0x4d2ac0, console_disband, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x08, 0x53, 0x56, 0x8b, 0xf1),  // ...; mov esi,ecx
    UI_HOOK(0x4d2de0, console_disband_2, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0x75, 0x0c),     // ...; mov esi,[ebp+12]
    UI_HOOK(0x4d5d30, console_oblit, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x33, 0xd2),         // ...; xor edx,edx
    UI_HOOK(0x4d26a0, console_give_veh, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x57, 0x6a, 0x00),  // ...; push 0
    UI_HOOK(0x4d06c0, console_upgrade, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xff),  // ...; mov eax, fs:0; push -1
    UI_HOOK(0x4d61a0, console_go_to, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xff),  // ...; mov eax, fs:0; push -1
    UI_HOOK(0x4d6070, console_goto_routine, 0x55, 0x8b, 0xec, 0x56, 0x57, 0xb9, 0x70, 0x4d, 0x83, 0x00),  // ...; push esi; push edi; mov ecx, PlanWin
    UI_HOOK(0x4cf7c0, console_new_base, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x7c, 0x01, 0x00, 0x00),  // ...; sub esp, 0x17c
    UI_HOOK(0x4d52a0, console_destroy, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // ...; mov eax, fs:[0]
    UI_HOOK(0x4d3470, console_terraform, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // ...; mov eax, fs:[0]
    UI_HOOK(0x511bb0, console_give_hints, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x24, 0x53, 0x56, 0x57, 0x8b, 0xf9),  // ...; sub esp, 36; push ebx..edi; mov edi, ecx
    UI_HOOK(0x4d7f60, console_use_ability, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // ...; mov eax, fs:[0]
    UI_HOOK(0x5162a0, console_name_landmark, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),  // ...; push ebx; mov ebx, [ebp+12]
    UI_HOOK(0x516490, console_erase_landmark, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),  // ...; push ebx; mov ebx, [ebp+12]
    UI_HOOK(0x516c50, console_show_scen_objectives, 0xa1, 0xc0, 0xb4, 0x94, 0x00, 0x50),  // mov eax, [0x94b4c0]; push eax
    UI_HOOK(0x4d2f00, console_activate, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x8b, 0x75, 0x0c),  // ...; push ecx; push ebx; push esi; mov esi, [ebp+12]
    UI_HOOK(0x4d8cd0, console_set_bombing_run, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x10),  // ...; push esi; mov esi, [ebp+16]
    UI_HOOK(0x4d8dc0, console_set_road_to, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10, 0x53),  // ...; mov eax, [ebp+16]; push ebx
    UI_HOOK(0x4d92d0, console_group, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x18, 0x53),  // ...; sub esp, 24; push ebx
    UI_HOOK(0x4d95f0, console_assemble, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14, 0x56, 0x57),  // ...; sub esp, 20; push esi; push edi
    UI_HOOK(0x51bc70, console_menu_proc, 0x55, 0x8b, 0xec, 0xa1, 0x40, 0xa9, 0x93, 0x00),  // ...; mov eax, [0x93a940]
    UI_HOOK(0x5171d0, console_veh_key, 0x55, 0x8b, 0xec, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // ...; mov eax, [0x93f660]
    UI_HOOK(0x515450, console_survey, 0x8b, 0x81, 0x00, 0x3c, 0x02, 0x00, 0x56),  // mov eax, [ecx+0x23c00]; push esi (T)
    UI_HOOK(0x510b70, console_next_cursor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),  // push esi; mov esi, ecx; ... (Shift+Backspace)
    UI_HOOK(0x514b30, console_retire_game, 0xa1, 0x9c, 0x64, 0x9a, 0x00, 0x56, 0x57),  // mov eax, [0x9a649c]; push esi; push edi
    UI_HOOK(0x5178c0, console_on_key_click, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xd8, 0xd4, 0x65, 0x00),  // ...; push -1; push handler
    UI_HOOK(0x51bba0, console_load_proc, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0xf9),  // ...; push esi; push edi; mov edi, ecx
    // Reached from basewin.c and scened.c by their addresses (console_view.scene).
    UI_HOOK(0x515400, console_center, 0xa1, 0xb8, 0x92, 0x93, 0x00, 0x6a, 0x01),    // mov eax, [0x9392b8]; push 1
    UI_HOOK(0x511480, console_set_view, 0x55, 0x8b, 0xec, 0xa1, 0x88, 0x92, 0x93, 0x00),  // ...; mov eax, [0x939288]
    // NOT HOOKED (written; no plant showed in a scene, see the header):
    // UI_HOOK(0x515600, console_base_names, 0xa1, 0x94, 0x64, 0x9a, 0x00, 0xf6, 0xc4, 0x10),  // mov eax, [0x9a6494]; test ah, 0x10
    // UI_HOOK(0x515640, console_toggle_flatten, 0xa1, 0x94, 0x64, 0x9a, 0x00, 0x68, 0x09, 0x02),  // mov eax, [0x9a6494]; push 0x209
    // UI_HOOK(0x5156a0, console_toggle_grid, 0xa1, 0x90, 0x64, 0x9a, 0x00, 0x68, 0x0a, 0x02),     // mov eax, [0x9a6490]; push 0x20a
    // UI_HOOK(0x5156f0, console_toggle_base_grid, 0xa1, 0x90, 0x64, 0x9a, 0x00, 0x68, 0x0b, 0x02),  // mov eax, [0x9a6490]; push 0x20b
    // UI_HOOK(0x515740, console_toggle_dest, 0xa1, 0x3c, 0x3c, 0x7d, 0x00, 0x6a, 0x01),  // mov eax, [0x7d3c3c]; push 1
    // UI_HOOK(0x515ef0, console_toggle_patrol, 0xa1, 0x3c, 0x3c, 0x7d, 0x00, 0x56, 0x57),  // mov eax, [0x7d3c3c]; push esi; push edi
    // UI_HOOK(0x510a60, console_prev_cursor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),          // push esi; mov esi, ecx; push edi; xor edi, edi
    // UI_HOOK(0x510400, console_cursor_on, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x8b, 0x5d, 0x08),         // ...; push ecx; push ebx; mov ebx, [ebp+8]
    // UI_HOOK(0x510520, console_cursor_off, 0x56, 0x57, 0xc7, 0x81, 0x10, 0x3d, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),  // push esi; push edi; mov [ecx+0x23d10], 0
    // UI_HOOK(0x5148b0, console_move_cursor, 0x55, 0x8b, 0xec, 0x8b, 0x15, 0xb8, 0x92, 0x93, 0x00),  // ...; mov edx, [0x9392b8]
    UI_HOOK(0x4d8f40, console_explore, 0x55, 0x8b, 0xec, 0x6a, 0x00, 0x6a, 0xff),               // ...; push 0; push -1
    // UI_HOOK(0x510c90, console_cursor_to, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0x33, 0xc0),  // ...; push esi; mov esi, ecx; xor eax, eax
    UI_HOOK(0x5147e0, console_set_cursor, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c, 0x56),  // ...; mov eax, [ebp+12]; push esi
    UI_HOOK(0x4d04e0, console_unload, 0x55, 0x8b, 0xec, 0x53, 0x33, 0xdb, 0x57),  // ...; push ebx; xor ebx, ebx; push edi
    // Section G: commands, timers and the go-to press.
    UI_HOOK(0x50e820, console_mandate_color, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x83, 0xe8, 0x00),  // ...; mov eax, [ebp+8]; sub eax, 0
    UI_HOOK(0x4e2000, console_corner_market, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c, 0xa0, 0x9c, 0x64, 0x9a, 0x00),  // ...; mov al, [0x9a649c]
    UI_HOOK(0x514f50, console_set_ai, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0x7d, 0x08),         // ...; push esi; push edi; mov edi, [ebp+8]
    UI_HOOK(0x515010, console_set_tech, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0x7d, 0x08),       // ...; push esi; push edi; mov edi, [ebp+8]
    UI_HOOK(0x515f70, console_show_movies, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xff),  // ...; mov eax, fs:0; push -1
    UI_HOOK(0x5165b0, console_zoom_to_upkeep_base, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14, 0xa1, 0x3c, 0x3c, 0x7d, 0x00),  // ...; mov eax, [0x7d3c3c]
    UI_HOOK(0x5166d0, console_cursor_key, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x0c, 0x56, 0x57),  // ...; push ecx; mov eax, [ebp+12]
    UI_HOOK(0x5169f0, console_end_my_turn, 0x53, 0x56, 0x57, 0x8b, 0xf1, 0x33, 0xff),          // push ebx; push esi; push edi; mov esi, ecx; xor edi, edi
    UI_HOOK(0x50ef50, console_go_reset, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x57, 0xb9, 0x18, 0x71, 0x93, 0x00),  // ...; mov ecx, 0x937118
    UI_HOOK(0x50f170, console_go_timer, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c, 0x53, 0x56, 0x57, 0xb9, 0x60, 0x9e, 0x93, 0x00),  // ...; mov ecx, GO_TIME
    UI_HOOK(0x50f3d0, console_start_timers, 0x68, 0x96, 0x00, 0x00, 0x00, 0x68, 0x96, 0x00, 0x00, 0x00),  // push 150; push 150
    // UI_HOOK(0x50f440, console_stop_timers, 0xb9, 0xb0, 0x9e, 0x93, 0x00),                      // mov ecx, 0x939eb0
    UI_HOOK(0x50ea40, console_scroll_timer, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14, 0xa1, 0x1c, 0xf2, 0x68, 0x00),  // ...; mov eax, [0x68f21c]
    // UI_HOOK(0x50ee30, console_clock_timer, 0xb9, 0x28, 0x76, 0x6a, 0x00),                      // mov ecx, BaseWin
    // UI_HOOK(0x50ee80, console_blink_timer, 0xa1, 0x1c, 0xf2, 0x68, 0x00, 0x85, 0xc0),          // mov eax, [0x68f21c]; test eax, eax
    // UI_HOOK(0x50ef10, console_net_timer, 0xa1, 0x60, 0xf6, 0x93, 0x00, 0x85, 0xc0),            // mov eax, [0x93f660]; test eax, eax
    UI_HOOK(0x4d0450, console_skip, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0x7d, 0x08),  // ...; push esi; push edi; mov edi, [ebp+8]
};

// Written but not hooked (kept compiled; see the header).
void *console_unhooked[] = {(void *)console_menu_update, (void *)console_reset_rect, (void *)console_clear_group,
                            (void *)console_set_preferences, (void *)console_set_adv_preferences, (void *)console_set_auto_preferences,
                            (void *)console_set_base_preferences, (void *)console_set_av_preferences, (void *)console_set_map_preferences,
                            (void *)console_desktop_again, (void *)console_survey2, (void *)console_menu_detail,
                            (void *)console_menu_simple, (void *)console_base_me, (void *)console_on_sys_close,
                            (void *)console_center, (void *)console_base_names, (void *)console_toggle_flatten,
                            (void *)console_toggle_grid, (void *)console_toggle_base_grid, (void *)console_toggle_dest,
                            (void *)console_toggle_patrol, (void *)console_prev_cursor,
                            (void *)console_cursor_to, (void *)console_set_view,
                            (void *)console_cursor_on, (void *)console_cursor_off, (void *)console_move_cursor,
                            (void *)console_sort_by_key_entry, (void *)console_sort_bases, (void *)console_net_timer, (void *)console_clock_timer, (void *)console_blink_timer, (void *)console_stop_timers};

struct hook_module console_module = {"console", console_hooks, UI_HOOK_COUNT(console_hooks), NULL, NULL, -1};
