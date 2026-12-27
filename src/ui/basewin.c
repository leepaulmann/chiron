// The base screen, the game's BaseWin: the window a base is managed in (its map of worked squares, citizens, production and queue,
// facilities, the units it supports and those inside it, the energy allocation, the governor, and so on). It is one global object
// (0x6a7628, 0x47838 bytes) built by a static initializer (0x4083b0) and destroyed by an atexit handler (0x4083d0, a jump to the
// destructor), with the Win base, its Buffer, and a sub interface at 0xa14 that makes the main screen send its clicks and moves here.
// It holds the production picker (src/ui/prodpicker.c) at 0xa1c, a second GraphicWin, sprites, 22 FlatButtons and one more (the alien
// factions' replacement for button 16), a Time, the 3-D model viewer, a map view of the base's surroundings (0x1e674, 0x22480 bytes), the
// panels' rectangles and numbers, a Font, two Spots, a Buffer and three Scrolls.
//
// SURVEY (phase 1; the full table, with callers, is in the scratch notes basewin/xref.txt). Window vtable 0x66a40c (byte offsets): 0x00
// scalar destructor 0x4213d0, 0x04 show, 0x08 hide, 0x0c GraphicWin_resize, 0x30 on_redraw, 0x40 GraphicWin_on_mouse_move, 0x44
// on_mouse_move, 0x48 on_mouse_leave, 0x4c on_left_click, 0x50 on_left_down, 0x54 on_left_up, 0x58 on_right_click, 0x64 on_key_click,
// 0x70 on_left_double_click, 0xb0 on_button_clicked, 0xb4 on_button_toggled, 0xc0 on_scrolled, 0xc4 on_scrolling, 0xe4/0xe8 Win's
// set/release modal, 0xf8 GraphicWin_redraw. Buffer vtable 0x66a404 (slot 0: operator_delete 0x421810). Sub interface vtable 0x66a3b8
// (17 slots): on_status, scrolled, scrolling, left click, right click, left down, left up, right down, mouse move, mouse leave,
// selected, left and right double click, button clicked, (0x38 a base no-op), button toggled. The constructor first sets the sub
// interface's base vtable 0x66a6e4. The timer callback (0x41af40, a lone ret) is the one function pointer the class hands the game
// (init pushes it).
//
// The class (0x408470 .. 0x421810, about 130 functions counting the ones Thinker leaves unnamed; 92 named BaseWin_* in Thinker, about
// 95 KB) falls into these groups, in the proposed order of work:
//   1. Life cycle and dispatch (this phase): ctor, dtor, scalar dtor, operator_delete, close, show, hide, on_status, on_redraw, the
//      thin window handlers (key, left/right/double click, mouse leave, scrolled, scrolling, button toggled, timer) and the sub
//      interface's thin handlers (scrolled, scrolling, left/right/double clicks, right down, selected, button clicked/toggled), UNK5.
//   2. init (0x41e8d0, 8560 bytes: the layout of every panel, the buttons, the scrolls) and on_nc_hittest, update_gov_buttons.
//   3. Drawing, panel by panel: draw_production, draw_queue, draw_info, draw_misc, draw_farm (pfncDrawCityMap), draw_pop,
//      draw_facilities, draw_commerce, draw_nutrients, draw_energy_alloc, draw_expenses (5.8 KB), draw_supported, draw_garrison,
//      draw_flash, draw_psych/psych_row, draw_support, and their unnamed helpers (0x408880, 0x408c70, 0x40c2a0, 0x40c680,
//      0x40cef0, 0x40d840, 0x40d8b0, 0x40e670, 0x40ed60, 0x40f2a0, 0x410100, 0x4101c0, 0x4115d0, 0x4115f0, 0x411be0, 0x412170,
//      0x412470, 0x414150, 0x414180, 0x4142c0, 0x415620, 0x415b00).
//   4. Input: click, iface_click, on_mouse_move, on_iface_mouse_move/leave, on_left_up/down, on_iface_left_up/down, farm_click,
//      pop_click, garrison_click (3.9 KB), facilities_click, queue_click, farm_get, bubble_me_elmo2(_2), on_button_clicked.
//   5. The production queue and actions: production (3.5 KB), add_queue, delete_queue, hurry (3.2 KB), governor, gov_on,
//      gov_activate, recompute, rename, prev, next, exit, nerve_staple, zoom, soft_zoom, focus, base_killed, check_base/loc/veh,
//      and the unnamed 0x416740, 0x417de0, 0x418630, 0x418b20, 0x419b50, 0x419bb0, 0x41a650, 0x41a840, 0x41d7d0, 0x41d8b0.
//   6. The scenario editor's base editor: base_editor (3.4 KB), base_editor_fac, _proj, _copy and helpers (0x41b620, 0x41b680,
//      0x41ba00, 0x41c670, 0x4216f0).
// Outside callers: the static initializer (ctor), the atexit handler (dtor), 0x58ee.. (init, close), the world map and the
// console (zoom, soft_zoom, focus, check_*, the governor's and production's entry points), and draw_farm from the interface
// (0x4bae86 on). prodpicker.c, statuswin.c and tutwin.c read the object by address.
//
// STATUS (phase 1). Every function below is written; only those a planted wrong value showed in a snap of
// tests/scenes/basewin.scene are hooked, the rest are commented out in the table with the reason. Hooked and caught: the
// constructor (its run crashes before the screen opens), show, on_status (its showing half: a button left hidden), on_redraw (a
// panel left undrawn), on_left_click and on_right_click (a click moved or dropped on the map of worked squares), the sub
// interface's left click (the queue's line no longer opens the picker) and right click (the help bubble of the units supported
// doesn't come up). Not caught, so unhooked: hide and on_status's hiding half (the hiding plants changed nothing: Escape closes the
// screen by another path, BaseWin_exit, phase 5, and the buttons are hidden with the window), on_key_click (Escape doesn't reach
// it), on_left_double_click (the double click on a square looks the same without it), and the functions no scene step reaches yet
// (close, the timer callback, UNK5, mouse leave, the Scrolls' handlers, the toggles, the sub interface's double
// clicks and button handlers; the destructors are hooked in uilife.c, checked on twins). on_status is hooked whole on the strength of its showing half.
//
// STATUS (phases 2 and 3). Hooked, each with the plant a snap of tests/scenes/basewin.scene caught: init (a frame's left edge
// moved by one: the governor's frame drawn a pixel over, and the fields' state), on_nc_hittest (always "caption": the click on a
// square starts moving the window instead), update_gov_buttons (the governor's button set the other way), draw_nutrients (full and
// empty boxes swapped), draw_misc (the lines a pixel lower), draw_info (the name's frame a few pixels narrower), draw_garrison (the
// strip's tile a row off), draw_commerce (the "no commerce" line in the warning colours), draw_facilities (the lines a pixel to the
// right), draw_queue (the lines' numbers one more), draw_pop (the citizens moved right: the first face is under the scenes' mask,
// since it is chosen at random), draw_production (the picture and model a pixel to the right) and draw_supported (its heading in
// the warning colours). tests/scenes/basewin_panels.scene also draws them for a base with a longer facilities' list (its Scroll),
// more citizens, a queue and another faction's name. Written from the disassembly but reached by no scene: the queue's marked
// lines, production of a facility, the supported units and their icons (init's 800-pixel-wide layout and the commerce lines of
// trading partners and the progenitor factions' branches: Hardening H2, below).
// Later, in tests/scenes/basewin_psych.scene (the PSYCH tab): draw_psych (its labels a pixel lower) and psych_row (the faces
// moved right, out of the mask over their random looks); in tests/scenes/prodpicker_slot_ok.scene: add_queue (prototype 1 queued
// in the place of the item chosen by a double click). delete_queue: nothing in the game calls it (no call of 0x416fb0 in the
// executable), so no scene reaches it; it is hooked and checked by uirec.c's sweep against a recorder.
// Round 4: draw_energy_alloc (0x411980 .. 0x412aa0; its heading 4 pixels lower, and a row's energy one more, in
// tests/scenes/basewin.scene) and draw_expenses (0x412aa0 .. 0x414b40; the numbers a pixel to the right, the empty boxes in
// another colour, the line below 4 pixels to the right, in tests/scenes/basewin_expenses.scene, which sets the base's numbers to
// losses, a negative intake, inefficiency and Stockpile Energy, then to large surpluses). Written but reached by no scene:
// draw_expenses' 800-pixel-wide paths (the allocation in its place while 0x1a1e4 is set, the first label from 0xbf; shown since,
// in Hardening H2, below).
// Then draw_flash (0x40d250 .. 0x40e360, the unit under the mouse, drawn over the production panel; its lines a pixel to the
// right, in tests/scenes/basewin_flash.scene, which hovers the garrison's unit, then gives it damage); reached by no scene: its
// lines for another faction's unit, a flier's range, cargo and a terraforming's turns.
// Round 5: hurry (0x418df0 .. 0x419a90; the price one more in the popup, the credits paid one more, in
// tests/scenes/basewin_hurry.scene: the price more than the faction has, then paid in full, then in part).
// Round 8: production (0x417040 .. 0x418dc0, the CHANGE button and the queue's lines: the picker and what its choices do, the
// retooling penalty's popup); its plants: the item chosen stored one more (the production panel's picture), the item not stored
// at all, the popup's number of minerals lost one more, the minerals kept after paying one more, all in
// tests/scenes/basewin_production.scene (each of the popup's answers), and in tests/scenes/prodpicker_slot.scene the queue not
// shortened when a line is taken out and the queue not drawn again after CANCEL. Reached by no scene: the network game's messages
// about secret projects, a design's upgrade (9999), the governor's choice from the picker (action 4 or 6 for what the base
// builds) and the Voice of Planet's interlude. Hooked. It was switched off for a time because tests/scenes/prodpicker_many.scene
// differed with it on from its first mouse wheel turn on; that came from the test runs' heap layout (the scene's frames differed
// only through where the game's allocations fell), and with the heap blocks of test runs aligned (HeapAlloc) the scene matches
// with it on, as do all prodpicker_* scenes and basewin_production.
// Then draw_farm (0x40f0f0 .. 0x40fcb3, the resource panel; Thinker's 0x40f2a0 is a place inside it, not a function) and the
// third tab's map view (0x408eb0, Thinker's draw_support), in tests/scenes/basewin_farm.scene, which leaves the map of the base's
// squares unmasked: their plants, the yields' icons a pixel to the right, the terrain a pixel to the right, the base not drawn,
// the event line a pixel to the right (each event poked in turn), and the map view copied a pixel to the right. The terrain's
// two looks (CLAUDE.md) reach this panel's map too: a few hundred to a few thousand pixels of rocks in (335..700, 109..281) in
// every snap of a run, in --modes original,original_b and on,on_b alike; the original against Chiron matched in full in two
// runs out of three. Reached by no scene: another faction's territory shaded, a square another base works, a
// hostile unit on a square, the icons of a yield a terraforming would lose.
// Round 6, the input (tests/scenes/basewin_input.scene, basewin_input_panel.scene and basewin_input_buttons.scene; the scenes'
// new "down X Y" and "up X Y" steps press and let go of the left button apart, for a drag). Hooked, each with the plant that
// changed a snap: click (0x4165d0; a left click on a square not passed on to farm_click: the base's record at the drag's
// snap), on_left_down (the press a pixel to the right: the drag's words), on_left_up (a drag let go outside
// both windows not cancelled: the hover word), on_mouse_move (the hover word kept 0, so no drag starts), farm_get (the
// neighbouring square's step left out: the worker dropped on another square), on_button_clicked (PSYCH giving tab 1),
// zoom (the facilities' list opened at its second line), next and prev (the wrap-round base taken instead of the next one by name:
// the screen stays on its base), exit (the main screen's panel not given back), rename (the new name not stored), governor (the
// settings' boxes shown one place off; the boxes chosen stored as the next flag), gov_on (a priority's button toggling the next
// priority), on_iface_mouse_move (the garrison's unit not drawn over production), on_iface_left_down (the press looked for
// 1000 pixels to the right: the drag's words after a click on a citizen), nerve_staple (the alien factions' messages), iface_click
// (a click on production not passed on: the picker stays shut) and soft_zoom (the screen opened as if it were shown, from the
// main map's base menu).
// Plants in click's right-click bubbles (every bubble's text replaced, or moved 20 pixels) changed no snap: the bubbles the
// scenes' right clicks bring up come by another path, so that half of click is written from the disassembly but unseen (shown
// since: Hardening H2, below).
// Written but not hooked then: bubble_me_elmo2 and _2 (nothing in the executable calls them; hooked since and checked by
// uirec.c's sweep, with on_key_click, on_left_double_click, on_mouse_leave, on_scrolled, on_scrolling, the sub interface's
// scrolled, scrolling, double clicks, button_clicked and button_toggled, and hide), on_iface_mouse_leave
// (then: with the queue empty there was no mark to take away; hooked in round 6 J, below), on_iface_left_up (a citizen dragged
// onto the resource map and let go: the plant, the drop not passed to the window, changed nothing a snap shows; hooked since and
// checked by uirec.c's sweep against a recorder). UNK3 (0x415e60, no caller in
// the executable) is written in uirec.c and checked there; the base editor is scened.c's.
// Round 6 J, the panels' click handlers (tests/scenes/basewin_clicks_fac.scene, _fac_all, _farm, _pop, _queue, _garrison and
// _leave; iface_click and click still call them through game_at, which reaches these once hooked). Hooked, each with the plant
// that changed a snap: facilities_click (0x40c070; the recycling value five times the cost made six: the question's number, the
// reserves after it), and in the "Scrap ALL" path the count one more (the question's number); farm_click (0x40a1d0; the
// specialist's type one more: the base's specialist words), pop_click (0x40a880; the job chosen one more: the specialist words),
// queue_click (0x409200; the place a left click gives the next item one further: from the saved template on, the template, the
// queue loaded from it and the popups), garrison_click (0x40b140; Hold giving the next
// order: the unit's record and its icon), and on_iface_mouse_leave (0x41e3e0; with a full queue now, the line's mark kept: the
// queue's pixels and the screen's words). Not hooked: on_iface_left_up again (a citizen dragged from the row onto a square now
// that the base has specialists; the plant, the drop not passed on, still changed nothing: the drop reaches farm_click by
// another path). The bubbles' source is still unknown.
// The farm and pop scenes mask the citizens' row (130..620): its faces differ between the runs already as the screen opens,
// before any handler runs, with no state differing, so pop_click and farm_click are checked through the base's record.
// Plants that changed nothing, in hooked functions also proven another way: on_left_up's mouse not let go, on_mouse_move's
// bubble not cleared, the queue's hover line one more (no mark is drawn on an empty queue), the governor's defaults without
// production (that flag was set already), iface_click's bubble for the citizens' frame (the scene's right click there lands on a
// citizen) and a click on a queue line not passed on (the click on the queue's first line is production's).
// iface_click differs from the original in one way that can't be seen: a click on the citizens' frame outside every citizen
// takes its id from an unset stack slot in the original (pop_click then treats it as a citizen's index); here it is -1.
// exit inlines MapWin's in-view test (0x4216f0) as the original does; here it is a call of that function.
// Round 10 AN, the rest of the game's calls on the screen (tests/scenes/basewin_rest.scene: in the scenario editor, the + and -
// keys change the base's size through focus and recompute; a garrison unit held, then disbanded). Hooked, each with the plant
// that changed a snap: recompute (0x416d90; the screen not drawn again: the size and the faces after +) and check_veh
// (0x41a8b0; nothing done for a unit at the base: the held unit's icon and record). In the game's own calls no plant in focus,
// check_base, check_loc or base_killed showed (recompute follows focus on that path, closing the disband popup draws the screen
// again, and no scene destroys a base while the screen shows it), so tests/scenes/basewin_calls.scene calls them by hand
// (host step `bw_call`, scene.c) after pokes that change the base without a redraw, with the screen's fields and the base as
// state. Hooked, each with the plant that changed it: check_base (0x41a7a0; the base's number not compared: "check-other"
// drawn again; nothing done: "check-own"), check_loc (0x41a7e0; the range 4 more: "loc-far" drawn again; nothing done:
// "loc-near"), base_killed (0x41a620; the screen's number not moved down: "killed-before"'s fields; the screen not closed for
// its own base: "killed-own"), focus (0x415dd0; nothing done: "focus", the base's numbers, with the worked-out base's
// number cleared first, since base_compute(0) does nothing for the base it last worked out) and gov_activate (0x415f00, which
// only other screens call; nothing done: "gov", the worked squares).
// UNK5 (0x41a610) is a bare ret 4. Four neighbours the survey
// listed have no caller in the executable: 0x408410 (reads the INVERTLIST and BASENAME lists into the table at 0x6a7528;
// hooked in uirec.c and checked by its sweep), 0x408470 (a rectangle's centre), 0x4090c0 (a table lookup) and 0x40b120 (a thunk to garrison_click); 0x421640
// is another class's scalar destructor, and 0x4216f0 is MapWin's in-view test (mapwin.c).
// Hardening H2, paths the earlier rounds left unseen, each with the plant that changed a snap:
// - The 800-pixel-wide layouts, in tests/scenes/basewin_800.scene (the whole game at 800x600, the scene's `screen 800 600`):
//   init's narrow frames (a frame one pixel wider, button 17 one pixel to the right: every snap), draw_queue's line step and
//   font, draw_facilities', draw_production's and the nutrients' narrow fonts, draw_energy_alloc's narrow heading and its
//   text in the allocation's place ("alloc", "alloc-hover", "losses-alloc"), and draw_expenses' first label from 0xbf and its
//   allocation-shown test (from "alloc" on). draw_flash's narrow font size one more changed nothing (10 and 11 give the same
//   GDI font).
// - click's right-click help bubbles (the earlier rounds' plants in them changed nothing): the governor's, the facilities',
//   the expenses', the allocation's and iface_click's garrison bubble, in basewin_800 and basewin_trade (each one's label one
//   off: its own bubble snap). Production's bubble in iface_click is never shown: it needs a click outside every spot inside
//   the production rectangle, and draw_production adds a spot of exactly that rectangle, so a right click there is
//   production's click (the picker opens; its label changed nothing).
// - draw_commerce's trading partners and the progenitor branches, in tests/scenes/basewin_trade.scene (pacts and treaties and
//   the commerce words poked; sanctions on faction 2; then the player made a progenitor faction with a second facility, and
//   under sanctions): the import's number, PACT and TREATY swapped, the potential's number, the sanctions' turns, the
//   progenitor heading, the energy grid's number, its sanctions line, and click's progenitor governor bubble (0x1190).
// - The resource map's foreign, hostile and neighbouring squares, in tests/scenes/basewin_farm_marks.scene (a native unit
//   next to the base, the squares' flags 0x90e99c poked): each of the three draws left out changed "marks".
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=basewin gives the functions
// rebuilt so far back. The object keeps the original's layout (basewin.h), the toolkit is called directly, and what is not
// rebuilt yet (the drawing, the click handlers, the production picker's life cycle, the map view) is called at the original's
// address through game_basewin_* pointers, so it reaches whichever code is there.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the destructor's inlined copies of the
// production picker's, the map view's and the Scrolls' destructors are calls of those destructors (the same calls in the same order);
// the vector constructors and destructors of the sprite and button arrays are loops.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names are Thinker's.
#include "basewin.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/base.h"
#include "../engine/base.h"
#include "../engine/buffer.h"
#include "../engine/build.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/faction.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/map.h"
#include "../engine/menu.h"
#include "../engine/move.h"
#include "../engine/score.h"
#include "../engine/scroll.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/tech.h"
#include "../engine/text.h"
#include "../engine/texture.h"
#include "../engine/veh.h"
#include "../engine/win.h"


// ---- Pure helpers ------------------------------------------------------------------------------------------------------------

int basewin_status_shows(int i, int alien_faction, int editor_mode) {
    if (i == BW_BUTTON_ALIEN_SWAP && alien_faction) return BW_SHOW_ALIEN;
    if (i == BW_BUTTON_EDITOR && !editor_mode) return BW_SHOW_NONE;
    return BW_SHOW_BUTTON;
}

int basewin_tab_button_state(int button, int tab) {
    switch (button) {
    case BW_TAB_BUTTON_0: return tab == 0;
    case BW_TAB_BUTTON_1: return tab == 1;
    case BW_TAB_BUTTON_2: return tab == 2;
    default: return 0;
    }
}

int basewin_gov_button_on(int k, uint32_t governor, int human, int32_t ai_weight) {
    if (!human) return ai_weight != 0;
    return (governor & (0x1000000u << k)) && (governor & 0x80000000u);
}

void basewin_box_grid(int total, int factor, int w, int h, int *cols, int *rows) {
    int c;
    if (2 * factor < w) {
        c = factor;
        while (2 * (total / c) > h) c *= 2;
    } else {
        c = 0;
        if (total > 0) do c++;
            while (c * c < total);
        c += 2;
    }
    int r = total / c;
    if (r * c < total) r++;
    *cols = c, *rows = r;
}

int basewin_growth_turns(int need, int surplus, int stored, int fallback) {
    if (need <= 0) return 1;
    if (surplus > 0) return (surplus + need - 1) / surplus + 1;
    if (surplus < 0) return (-surplus + stored - 1) / -surplus + 1;
    return fallback;
}

// A share of the energy (in tenths, rounded), at most `room` (none when either is negative).
static int energy_part(int tenths, int energy, int room) {
    int part = (tenths * energy + 4) / 10;
    if (part < 0 || room < 0) return 0;
    return part > room ? room : part;
}

void basewin_energy_split(int psych, int labs, int energy, int split[3]) {
    if (energy < 0) energy = 0;
    else if (energy > 9999) energy = 9999;
    split[0] = energy_part(psych, energy, energy);
    split[1] = energy_part(10 - psych - labs, energy, energy - split[0]);
    split[2] = energy - split[1] - split[0];
}

int basewin_retool_kept(int rows, int exemption, int penalty) { return (rows - exemption) * (100 - penalty) / 100 + exemption; }

int basewin_drag_hover(int hover, int press_kind, int kind, int same, int known) {
    if (press_kind != kind) return 2;
    if ((press_kind == 0 && known) || press_kind == 1) return same ? 1 : 2;
    return hover;
}

uint32_t basewin_drag_cursor(int type, int alien, int panel) {
    // The sprites (0x2c bytes each): [panel][alien] the plain ones (indexed by type) and the specialists' (by type - 4).
    static const uint32_t plain[2][2] = {{0x7764d0, 0x75b180}, {0x78cb80, 0x7ad1b0}};
    static const uint32_t spec[2][2] = {{0x779b78, 0x75b710}, {0x7765c0, 0x798cd0}};
    panel = panel != 0, alien = alien != 0;
    return type >= 4 ? spec[panel][alien] + (uint32_t)(type - 4) * 0x2c : plain[panel][alien] + (uint32_t)type * 0x2c;
}

int basewin_after_kill(int shown, int killed) {
    if (shown > killed) return shown - 1;
    return shown == killed ? -1 : shown;
}

int basewin_veh_concerns(int vx, int vy, int home, int bx, int by, int shown) { return (vx == bx && vy == by) || home == shown; }

int basewin_farm_cell(int x, int y, const struct ui_rect *map, int *dx, int *dy, int *px, int *py) {
    int mx = x + 0xc0 - (map->right - map->left) / 2 - map->left, my = y - map->top;
    if (mx < 0 || mx >= 0x180 || my < 0 || my >= 0xc0) return 0;
    *dx = mx / 96 * 2 - 3;
    *dy = my / 48 * 2 - 3;
    *px = mx % 96;
    *py = my % 48;
    return 1;
}

int basewin_farm_half(int num, int den) {
    int t = num > 0 ? num * 50 / den : 0x32;
    return (t + 1) / 4 * 2;
}

int basewin_icon_step(int most, float scale, float lo, float hi, int *fit) {
    double v = most ? scale / (double)most : HUGE_VAL;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    int step = (int)v;
    *fit = 0xc2 / step + 1;
    return step;
}

static void shrink(struct ui_rect *r, int d) {
    r->left += d, r->top += d;
    r->right -= d, r->bottom -= d;
}

// The panels' frames are constants (an 800-pixel-wide screen also has the two buttons below them at fixed places); a wider screen
// moves the energy allocation's frame down by its own height and a few frames of the left column with it, and puts the two
// buttons below that. The rest is fitted to the main interface's panels: the garrison into the fourth, the production, the queue
// and buttons 12 and 13 into the first, the population and base name and button 16 into the third, the units supported into the
// second; button 21 sits at the foot of the facilities' list.
int basewin_layout(struct game_basewin *bw, int wide, const struct ui_rect panel[BW_PANELS], int room) {
    struct ui_rect *r = bw->rects, *b = bw->button_rect;
    if (!wide) {
        b[1] = (struct ui_rect){0xbf, 0x162, 0x171, 0x176};
        b[0] = (struct ui_rect){0x175, 0x162, 0x227, 0x176};
    }
    r[BW_RECT_RES_WINDOW] = (struct ui_rect){0xa6, 0x21, 0x230, 0x101};
    r[BW_RECT_COMMERCE_LABEL] = (struct ui_rect){0x1e, 0xaa, 0xa0, 0x125};
    r[BW_RECT_COMMERCE] = (struct ui_rect){0x1e, 0x95, 0xa0, 0xa9};
    r[BW_RECT_GOVERNOR] = (struct ui_rect){0x1b, 0x92, 0xa3, 0x128};
    r[BW_RECT_FACILITY_2] = (struct ui_rect){0x236, 0x39, 0x2b8, 0xfe};
    r[BW_RECT_FACILITY_1] = (struct ui_rect){0x236, 0x24, 0x2b8, 0x38};
    r[BW_RECT_FACILITY_3] = (struct ui_rect){0x233, 0x21, 0x2bb, 0x101};
    r[BW_RECT_NUTRIENT_1] = (struct ui_rect){0x1e, 0x39, 0xa0, 0x8c};
    r[BW_RECT_NUTRIENT_2] = (struct ui_rect){0x1e, 0x24, 0xa0, 0x38};
    r[BW_RECT_NUTRIENT_3] = (struct ui_rect){0x1b, 0x21, 0xa3, 0x8f};
    r[BW_RECT_EXPENSES] = (struct ui_rect){0xa6, 0x104, 0x2bb, 0x15d};
    r[BW_RECT_ENERGY_ALLOC] = r[BW_RECT_EXPENSES];
    int height;
    if (!wide) {
        height = room > 0x18e ? 0x18e : room;
    } else {
        struct ui_rect *e = &r[BW_RECT_ENERGY_ALLOC];
        int half = (e->bottom - e->top) / 2;
        int step = e->bottom - e->top + 3;
        e->top += step, e->bottom += step;
        int half_moved = (e->bottom - e->top) / 2;
        r[BW_RECT_COMMERCE_LABEL].top += half_moved, r[BW_RECT_COMMERCE_LABEL].bottom += half_moved;
        r[BW_RECT_GOVERNOR].top += half, r[BW_RECT_GOVERNOR].bottom += half;
        r[BW_RECT_COMMERCE].top += half, r[BW_RECT_COMMERCE].bottom += half;
        r[BW_RECT_COMMERCE_LABEL].bottom += half;
        r[BW_RECT_GOVERNOR].bottom += half;
        r[BW_RECT_NUTRIENT_1].bottom += half;
        r[BW_RECT_NUTRIENT_3].bottom += half;
        int h = e->bottom - e->top;
        b[0] = (struct ui_rect){0x17d, h + 0x168, 0x26b, h + 0x168 + 0x14};
        b[1] = (struct ui_rect){0x83, h + 0x168, 0x171, h + 0x168 + 0x14};
        height = h + 0x191;
    }
    const struct ui_rect *gov = &r[BW_RECT_GOVERNOR];
    bw->rect_misc = (struct ui_rect){gov->left, gov->bottom + 3, gov->right, b[0].top - 6};
    bw->words_40b18[5] = 0;
    bw->words_40b18[6] = 0;

    struct ui_rect *garrison = &r[BW_RECT_GARRISON];
    *garrison = panel[BW_PANEL_D];
    shrink(garrison, 4);
    garrison->left -= 4;

    struct ui_rect *prod = &r[BW_RECT_PRODUCTION];
    *prod = panel[BW_PANEL_A];
    prod->right = (prod->right - prod->left) * 7 / 12;
    shrink(prod, 4);
    b[13] = (struct ui_rect){prod->right + 3, prod->bottom - 3 - 0x14, garrison->left - 7, prod->bottom - 3};
    b[12] = (struct ui_rect){prod->right + 3, b[13].top - 0x16, garrison->left - 7, prod->bottom - 3 - 0x16};
    const struct ui_rect *a = &panel[BW_PANEL_A];
    struct ui_rect *queue = &r[BW_RECT_QUEUE_PANEL];
    *queue = (struct ui_rect){prod->right + 4, a->top + 4, a->right - 4, b[12].top - 7};
    struct ui_rect *title = &r[BW_RECT_QUEUE_TITLE], *list = &r[BW_RECT_QUEUE_LIST];
    *title = *queue;
    shrink(title, 3);
    int list_bottom = title->bottom;
    title->bottom = title->top + 0x14;
    *list = (struct ui_rect){title->left, title->top, title->right, list_bottom};
    list->top = title->bottom + 2;
    b[20] = *title;

    const struct ui_rect *c = &panel[BW_PANEL_C];
    struct ui_rect *pop = &r[BW_RECT_POP];
    *pop = *c;
    shrink(pop, 4);
    pop->top = c->bottom - 4 - 0x36;
    pop->right = c->right - 0x3e;
    struct ui_rect *name = &r[BW_RECT_BASE_NAME];
    *name = *c;
    name->bottom = pop->top;
    shrink(name, 4);
    name->bottom++;
    b[16] = (struct ui_rect){pop->right + 7, pop->top + 3, c->right - 7, pop->bottom - 3};

    r[BW_RECT_SUPPORT_TAB] = panel[BW_PANEL_B];
    shrink(&r[BW_RECT_SUPPORT_TAB], 4);
    struct ui_rect *s1 = &r[BW_RECT_SUPPORT_1], *s2 = &r[BW_RECT_SUPPORT_2];
    *s1 = panel[BW_PANEL_B];
    shrink(s1, 7);
    *s2 = *s1;
    s1->bottom = s1->top + 0x14;
    s2->top = s1->bottom + 2;

    const struct ui_rect *fac = &r[BW_RECT_FACILITY_2];
    b[21] = (struct ui_rect){fac->left + 3, fac->bottom - 3 - 0x14, fac->right - 3, fac->bottom - 3};
    return height;
}

// ---- The object and the game's data it reads ---------------------------------------------------------------------------------

enum { BASEWIN_BASE = 0x6a7628 };
enum { VTABLE_WIN = 0x66a40c, VTABLE_BUF = 0x66a404, VTABLE_IFACE = 0x66a3b8, VTABLE_IFACE_BASE = 0x66a6e4 };
// The window's vtable slots it calls (byte offsets), and a button's.
enum { VT_ON_REDRAW = 0x30, VT_BUTTON_CLICKED = 0xb0, VT_BUTTON_TOGGLED = 0xb4, VT_SCROLLED = 0xc0, VT_SHOW = 0x4, VT_HIDE = 0x8 };
enum {
    MAIN_WIN = 0x7ae820,       // the main interface's window
    MODE_TABLE = 0x7ae778,     // a word by the interface's mode: 3 while the base screen is the screen shown
    MODE_INDEX = 0x7d392c,
    CONSOLE = 0x939444,        // the console, which takes the screen's keys
    WORLD_WINS = 0x8e9f60,
    SOUND = 0x6eee68,          // the music player; its Wave is played and faded with the screen
    CLOSE_WAVE = 0x74d960,     // the sound of the screen closing
    SOUND_FLAGS = 0x9a6490,    // the preferences; 0x400 is the base screen's music
    AMBIENCE_OPEN = 0xcd,
    AMBIENCE_CLOSE = 0xce,
};
enum { MODE_BASE = 3, PREF_BASE_MUSIC = 0x400, STATE_EDITOR = 0x40, RULE_ALIEN = 0x80 };

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static struct game_basewin *from_iface(void *iface) {
    return (struct game_basewin *)((uint8_t *)iface - offsetof(struct game_basewin, iface_vtable));
}
static void *main_win(void) { return game_at(MAIN_WIN); }
static struct game_win *panel_win(struct game_basewin *bw) { return (struct game_win *)bw->panel_win; }
static struct game_scroll *scroll(struct game_basewin *bw, int i) { return (struct game_scroll *)bw->scroll[i]; }
static void vshow(void *w, int flags) { UI_VCALL(void(UI_THIS *)(void *, int), w, VT_SHOW, flags); }
static void vhide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_HIDE); }

// ---- Construction ------------------------------------------------------------------------------------------------------------

static void *UI_THIS basewin_ctor(struct game_basewin *bw) {
    graphic_win_ctor(&bw->win);
    bw->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE_BASE);
    game_basewin_prodpicker_ctor(bw->prodpicker);
    graphic_win_ctor(panel_win(bw));
    for (int i = 0; i < 2; i++) sprite_ctor(&bw->sprite_a[i]);
    for (int i = 0; i < 2; i++) sprite_ctor(&bw->sprite_b[i]);
    for (int i = 0; i < 2; i++) sprite_ctor(&bw->sprite_c[i]);
    sprite_ctor(&bw->sprite_d);
    sprite_ctor(&bw->sprite_e);
    sprite_ctor(&bw->sprite_f);
    for (int i = 0; i < 3; i++) sprite_ctor(&bw->sprite_g[i]);
    flat_button_ctor(&bw->alien_button);
    for (int i = 0; i < 42; i++) sprite_ctor(&bw->sprite_h[i]);
    for (int i = 0; i < 7; i++) sprite_ctor(&bw->sprite_i[i]);
    buffer_ctor(&bw->buffer_a);
    for (int i = 0; i < BW_BUTTONS; i++) flat_button_ctor(&bw->button[i]);
    time_ctor(&bw->timer);
    game_model_ctor(bw->model);
    game_basewin_render_ctor(bw->render, 1);
    font_ctor(&bw->font);
    spot_ctor(&bw->spot_a);
    spot_ctor(&bw->spot_b);
    buffer_ctor(&bw->buffer_b);
    for (int i = 0; i < BW_SCROLLS; i++) scroll_ctor(scroll(bw, i));
    bw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    bw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    bw->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE);
    return bw;
}

// The parts unbuilt in the reverse order: the Scrolls, the Buffer, the Spots, the Font, the map view (its MapWin, then that as a
// GraphicWin), the model, the Time, the buttons, the sprites, the alien button, the second GraphicWin, the production picker, and
// the window.
void UI_THIS basewin_dtor(struct game_basewin *bw) {
    bw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    bw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    bw->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE);
    for (int i = BW_SCROLLS - 1; i >= 0; i--) scroll_dtor(scroll(bw, i));
    buffer_dtor(&bw->buffer_b);
    spot_dtor(&bw->spot_b);
    spot_dtor(&bw->spot_a);
    font_dtor(&bw->font);
    struct game_win *map = (struct game_win *)(bw->render + BW_RENDER_MAPWIN);
    game_basewin_mapwin_dtor(map);
    graphic_win_dtor(map);
    game_model_close(bw->model);
    time_dtor(&bw->timer);
    for (int i = BW_BUTTONS - 1; i >= 0; i--) flat_button_dtor(&bw->button[i]);
    buffer_dtor(&bw->buffer_a);
    for (int i = 6; i >= 0; i--) sprite_close(&bw->sprite_i[i]);
    for (int i = 41; i >= 0; i--) sprite_close(&bw->sprite_h[i]);
    flat_button_dtor(&bw->alien_button);
    for (int i = 2; i >= 0; i--) sprite_close(&bw->sprite_g[i]);
    sprite_close(&bw->sprite_f);
    sprite_close(&bw->sprite_e);
    sprite_close(&bw->sprite_d);
    for (int i = 1; i >= 0; i--) sprite_close(&bw->sprite_c[i]);
    for (int i = 1; i >= 0; i--) sprite_close(&bw->sprite_b[i]);
    for (int i = 1; i >= 0; i--) sprite_close(&bw->sprite_a[i]);
    graphic_win_dtor(panel_win(bw));
    game_basewin_prodpicker_dtor(bw->prodpicker);
    graphic_win_dtor(&bw->win);
}

void *UI_THIS basewin_scalar_dtor(struct game_basewin *bw, int flags) {
    basewin_dtor(bw);
    if (flags & 1) game_free(bw);
    return bw;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
void *UI_THIS basewin_operator_delete(struct game_buffer *buf, int flags) {
    return basewin_scalar_dtor((struct game_basewin *)((uint8_t *)buf - offsetof(struct game_basewin, buf)), flags);
}

// Called by the game's set-up and reload around init; the original's does nothing.
static void UI_THIS basewin_close(struct game_basewin *bw) { (void)bw; }

// The timer callback init hands the game, and UNK5: both do nothing.
static void UI_CDECL basewin_timer_callback(void) {}
static void UI_THIS basewin_unk5(struct game_basewin *bw, int a) { (void)bw, (void)a; }

// ---- Setting up ---------------------------------------------------------------------------------------------------------------

enum {
    MUSIC = 0x6eee68,          // the base screen's music (a Wave): its file (0x682e60) is loaded at init
    MUSIC_FILE = 0x682e60,
    MIXER = 0x90d978,
    IFACE_SUB = 0x7ae7fc,      // the main interface's sub interface: init makes it the base screen's
    SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20,
    IFACE_TOP = 0x7af59c,      // the main interface's height at the foot of the screen
    PANELS = 0x7af5a0,         // its panels (four rectangles)
    TEXT_FILE = 0x682830, TEXT_SECTION = 0x682824,  // a section of a text file whose lines init copies into NAMES
    NAMES = 0x6a7528, NAMES_COUNT = 0x6eee60,       // lines of 0x20 bytes, and how many there are
    BACKGROUND = 0x7acbb8,     // a Sprite drawn into the Buffer at 0x40ecc
    MODEL_DISTANCE = 0x66aa40, // a float: how far the model's eye is
    CONSOLE_PTR = 0x9156b0,    // the console, whose Win (a virtual base) is the window's parent
    PICTURES_A = 0x682e70, PICTURES_B = 0x682e80,   // the two pictures init cuts the sprites from
    FRAME_WINDOW = 0x78d690, FRAME_TITLE = 0x78d708, FRAME_BUTTONS = 0x78d5a0,
    TEXT_COLORS_A = 0x8c6c54, TEXT_COLORS_B = 0x8c6c60,  // three words each: the text colours of buttons
    LOOK_A = 0x77a754, LOOK_B = 0x77a5c8,  // a button's corner and edge sprites (see look())
    TIMER_CALLBACK = 0x41af40,
};
enum { MODEL_BYTE = 0xa4, MODEL_LIGHT_A = 0x60, MODEL_LIGHT_B = 0x6c, VT_REDRAW = 0xf8, FLAT_FLAG_A14 = 0xa14 };

static char *lab(int offset) { return game_label(offset / 4); }
// A label put in the game's scratch text, as it is or in capitals.
static char *label_text(int offset) {
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, lab(offset));
    return game_str_buffer;
}
static char *label_upper(int offset) {
    label_text(offset);
    (*game_char_upper)(game_str_buffer);
    return game_str_buffer;
}
static void vredraw(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW); }
static struct game_win *console_win(void) {
    uint8_t *console = game_at(CONSOLE_PTR);
    return (struct game_win *)(console + ((int32_t *)*(void **)console)[1]);
}

static void make_button(struct game_flat_button *b, const char *name, int id, const struct ui_rect *r, void *parent) {
    game_base_button_init(b, name, id, r->left, r->top, r->right - r->left, r->bottom - r->top, parent, 0);
}
// The three pictures (up, down, lit) of a picture button.
static void pictures(struct game_flat_button *b, struct game_sprite *first) {
    for (int i = 0; i < 3; i++) b->pic[i] = &first[i];
}
// The governor's row has corners and a top edge of its own: per state (0x84 apart from `at`), the top-left corner, the top edge
// (+0x2c) and the top-right corner (+0x58).
static void look(struct game_flat_button *b, uint32_t at) {
    for (int i = 0; i < 3; i++) {
        b->tl[i] = game_at(at + 0x84 * (uint32_t)i);
        b->top[i] = game_at(at + 0x2c + 0x84 * (uint32_t)i);
        b->tr[i] = game_at(at + 0x58 + 0x84 * (uint32_t)i);
    }
}
static void text_colors(struct game_flat_button *b, uint32_t at) { memcpy(b->text_color, game_at(at), 12); }

// Three sprites cut from the picture, one below the other `step` apart, from (x, y).
static void cut3(struct game_sprite *s, struct game_buffer *pic, int x, int y, int step, int w, int h) {
    for (int i = 0; i < 3; i++) sprite_extract_2(&s[i], pic, *game_flat_fill, x, y + step * i, w, h, NULL);
}
static void cut(struct game_sprite *s, struct game_buffer *pic, int x, int y) { sprite_extract_2(s, pic, *game_flat_fill, x, y, 0x14, 0x14, NULL); }

// A button with a name from the labels (in capitals) and, if `bubble`, a help bubble.
static void named_button(struct game_flat_button *b, int name, int id, struct ui_rect *place, void *parent, int bubble) {
    make_button(b, label_upper(name), id, place, parent);
    if (bubble) base_button_set_bubble_text(&b->base, lab(bubble));
}
// One of the governor's row: a name, its corners and edge, its text colours, a help bubble.
static void row_button(struct game_basewin *bw, int i, int name, struct ui_rect r, uint32_t corners, uint32_t colors, int bubble) {
    struct game_flat_button *b = &bw->button[i];
    label_upper(name);
    bw->button_rect[i] = r;
    make_button(b, game_str_buffer, i, &bw->button_rect[i], bw);
    look(b, corners);
    text_colors(b, colors);
    base_button_set_bubble_text(&b->base, lab(bubble));
}
static struct ui_rect sized(int x, int y, const struct game_sprite *s) { return (struct ui_rect){x, y, x + s->full_w, y + s->full_h}; }

// Called once a game is set up or loaded: the music loaded, the screen made the main interface's sub interface, the panels laid out
// (basewin_layout), the font made and a list of names read, the Buffer at 0x40ecc drawn, the screen's numbers reset, the 3-D
// model's view set, the timer started, the window made (centred above the main interface) and its frames drawn, the buttons'
// sprites cut from two pictures, and the 22 buttons and the alien button made (most with a name and a help bubble from the labels,
// the picture buttons with only a bubble), hidden and drawn with the screen's font. Buttons 14 and 15 are not made here, and 17
// (a picture button in the resource panel) only on a screen 800 pixels wide.
static void UI_THIS basewin_init(struct game_basewin *bw) {
    struct game_buffer pic;
    buffer_ctor(&pic);
    bw->hover_tile_id = -1;
    game_wave_load_flags(game_at(MUSIC), game_at(MUSIC_FILE), 0x10);
    game_mixer_set_channel(game_at(MIXER), 1, game_at(MUSIC));
    game_wave_set_volume(game_at(MUSIC), 0x41);
    game_wave_set_pan(game_at(MUSIC), 0x12c);
    int wide = word(SCREEN_W) != 800;
    bw->iface_mode = 3;
    *(void **)game_at(IFACE_SUB) = &bw->iface_vtable;
    int height = basewin_layout(bw, wide, game_at(PANELS), word(SCREEN_H) - word(IFACE_TOP));

    font_init(&bw->font, *game_font_face, 0xe, 1);
    if (!game_text_open(game_at(TEXT_FILE), game_at(TEXT_SECTION))) {
        game_text_get();
        *(int32_t *)game_at(NAMES_COUNT) = game_text_item_number();
        for (int i = 0; i < word(NAMES_COUNT); i++) {
            game_text_get();
            strcpy((char *)game_at(NAMES + 0x20 * (uint32_t)i), *game_text_line);
        }
        game_text_close();
    }
    buffer_init(&bw->buffer_b, 0x64, 0x32, 0, NULL);
    struct game_sprite *back = game_at(BACKGROUND);
    sprite_draw_2(back, &bw->buffer_b, back->key, 0, 0, 1, 1);
    bw->words_40b18[1] = bw->words_40b18[2] = bw->words_40b18[3] = -1;
    bw->hover = -1;
    bw->f40b58 = 0xdf;
    bw->res_tab = 0;
    bw->f40af4 = 0;
    bw->f40af8 = 0;
    bw->words_40b18[10] = 0;
    spot_init(&bw->spot_b, 0xc8);
    spot_init(&bw->spot_a, 0xc8);

    game_model_reset(bw->model);
    bw->model[MODEL_BYTE] = 0;
    bw->angles[0] = 0;
    bw->angles[1] = 0;
    uint32_t bits = 0x3f48f5c3;
    memcpy(&bw->angles[2], &bits, 4);
    game_matrix_from_angles(bw->angles, bw->matrix);
    bw->matrix[6] = -bw->matrix[6];
    bw->matrix[7] = -bw->matrix[7];
    bw->matrix[8] = -bw->matrix[8];
    float distance;
    memcpy(&distance, game_at(MODEL_DISTANCE), 4);
    float eye[3] = {bw->matrix[6] * distance, bw->matrix[7] * distance, bw->matrix[8] * distance};
    game_model_view(bw->model, eye, bw->matrix);
    game_model_scale(bw->model, 0x3e3851ec);
    float *light_a = (float *)(bw->model + MODEL_LIGHT_A), *light_b = (float *)(bw->model + MODEL_LIGHT_B);
    light_b[0] = light_a[0] = 0;
    light_b[1] = light_a[1] = 0;
    light_b[2] = light_a[2] = 1.0f;
    time_init_2(&bw->timer, (void *)(uintptr_t)game_va(TIMER_CALLBACK), NULL, (int)(uintptr_t)bw, 0x32, 5);

    graphic_win_init(&bw->win, (word(SCREEN_W) - 0x2d6) / 2, word(SCREEN_H) - word(IFACE_TOP) - height, 0x2f6, height, NULL,
                     0x5000000, console_win(), NULL, NULL);
    graphic_win_fill(&bw->win, 9);
    const int32_t *full = bw->buf.full;
    struct ui_rect r = {full[0] + 0x17, full[1], full[2] - 0x37, full[3] + 3};
    buffer_box_sprite(&bw->buf, &r.left, game_at(FRAME_WINDOW));
    r = (struct ui_rect){0x1b, 4, 0x2bb, 0x1e};
    buffer_box_sprite(&bw->buf, &r.left, game_at(FRAME_TITLE));
    game_union_rect(&r.left, &bw->button_rect[0].left, &bw->button_rect[1].left);
    shrink(&r, -3);
    buffer_box_sprite(&bw->buf, &r.left, game_at(FRAME_BUTTONS));

    buffer_load_pcx(&pic, game_at(PICTURES_A), NULL, 0xa, 0xec);
    cut3(bw->sprite_g, &pic, 0x300, 1, 0x31, 0x30, 0x30);
    buffer_load_pcx(&pic, game_at(PICTURES_B), NULL, 0xa, 0xec);
    cut3(&bw->sprite_h[0], &pic, 0xf7, 1, 0x15, 0x14, 0x14);
    cut3(&bw->sprite_h[3], &pic, 0x10c, 1, 0x15, 0x15, 0x14);
    cut3(&bw->sprite_h[6], &pic, 0x122, 0x40, 0x24, 0x14, 0x23);
    cut3(&bw->sprite_h[9], &pic, 0x137, 0x40, 0x24, 0x14, 0x23);
    cut3(&bw->sprite_h[12], &pic, 0x14c, 1, 0x31, 0x30, 0x30);
    cut(&bw->sprite_a[0], &pic, 0x18d, 1);
    cut(&bw->sprite_a[1], &pic, 0x1a2, 1);
    cut(&bw->sprite_c[0], &pic, 0x18d, 0x16);
    cut(&bw->sprite_c[1], &pic, 0x1a2, 0x16);
    cut(&bw->sprite_b[0], &pic, 0x18d, 0x2b);
    cut(&bw->sprite_b[1], &pic, 0x1a2, 0x2b);
    cut(&bw->sprite_d, &pic, 0x18d, 0x40);
    cut(&bw->sprite_e, &pic, 0x1a2, 0x40);
    cut(&bw->sprite_f, &pic, 0x1b7, 0x40);

    struct game_flat_button *b = bw->button;
    struct ui_rect *place = bw->button_rect;
    void *main = main_win();
    named_button(&b[20], 0x77c, 20, &place[20], main, 0xc30);

    // The arrows at the ends of the base's name (the previous and the next base): pictures and a help bubble.
    const struct ui_rect *name = &bw->rects[BW_RECT_BASE_NAME];
    int top = name->top + 3;
    place[2] = sized(name->left + 3, top, &bw->sprite_h[6]);
    label_text(0x108);
    make_button(&b[2], NULL, 2, &place[2], main);
    pictures(&b[2], &bw->sprite_h[6]);
    base_button_set_bubble_text(&b[2].base, game_str_buffer);
    label_text(0x104);
    int right = name->right - 3;
    place[3] = (struct ui_rect){right - bw->sprite_h[6].full_w, top, right, place[2].bottom};
    make_button(&b[3], NULL, 3, &place[3], main);
    pictures(&b[3], &bw->sprite_h[9]);
    *(int32_t *)((uint8_t *)&b[3] + FLAT_FLAG_A14) = 1;
    base_button_set_bubble_text(&b[3].base, game_str_buffer);

    named_button(&b[0], 0x194, 0, &place[0], bw, 0);
    named_button(&b[1], 0x1f4, 1, &place[1], bw, 0);
    named_button(&b[12], 0x814, 12, &place[12], main, 0xc28);
    named_button(&b[13], 0xac, 13, &place[13], main, 0xc2c);

    // The resource panel's tabs.
    place[10] = (struct ui_rect){0xa9, 0xea, 0x129, 0xfe};
    named_button(&b[10], 0x4fc, 10, &place[10], bw, 0xc1c);
    place[9] = (struct ui_rect){0x12b, 0xea, 0x1ab, 0xfe};
    named_button(&b[9], 0xd4, 9, &place[9], bw, 0xc20);
    place[11] = (struct ui_rect){0x1ad, 0xea, 0x22d, 0xfe};
    named_button(&b[11], 0x4f8, 11, &place[11], bw, 0xc24);

    // The governor's row along the top: two priorities, the governor between two zoom pictures, two more priorities.
    row_button(bw, 4, 0x824, (struct ui_rect){0x1e, 7, 0x8e, 0x1b}, LOOK_A, TEXT_COLORS_A, 0xc08);
    row_button(bw, 5, 0x828, (struct ui_rect){0x90, 7, 0x100, 0x1b}, LOOK_A, TEXT_COLORS_A, 0xc0c);
    label_upper(0xa54);
    place[18] = sized(0x102, 7, &bw->sprite_h[0]);
    make_button(&b[18], NULL, 18, &place[18], bw);
    pictures(&b[18], &bw->sprite_h[0]);
    base_button_set_bubble_text(&b[18].base, game_str_buffer);
    text_colors(&b[18], TEXT_COLORS_B);
    row_button(bw, 8, 0x724, (struct ui_rect){0x118, 7, 0x1be, 0x1b}, LOOK_B, TEXT_COLORS_B, 0xc18);
    label_upper(0xa54);
    place[19] = sized(0x1c0, 7, &bw->sprite_h[0]);
    make_button(&b[19], NULL, 19, &place[19], bw);
    pictures(&b[19], &bw->sprite_h[0]);
    base_button_set_bubble_text(&b[19].base, game_str_buffer);
    text_colors(&b[19], TEXT_COLORS_B);
    row_button(bw, 6, 0x82c, (struct ui_rect){0x1d6, 7, 0x246, 0x1b}, LOOK_A, TEXT_COLORS_A, 0xc10);
    row_button(bw, 7, 0x830, (struct ui_rect){0x248, 7, 0x2b8, 0x1b}, LOOK_A, TEXT_COLORS_A, 0xc14);

    // Button 16 and the alien factions' button in its place (both with id 16).
    label_upper(0xa58);
    make_button(&b[16], NULL, 16, &place[16], main);
    pictures(&b[16], &bw->sprite_h[12]);
    base_button_set_bubble_text(&b[16].base, game_str_buffer);
    label_upper(0xa58);
    make_button(&bw->alien_button, NULL, 16, &place[16], main);
    pictures(&bw->alien_button, bw->sprite_g);
    base_button_set_bubble_text(&bw->alien_button.base, game_str_buffer);

    named_button(&b[21], 0xd38, 21, &place[21], bw, 0xd3c);
    if (!wide) {
        label_upper(0xa4c);
        place[17] = sized(0xa9, 0x107, &bw->sprite_h[3]);
        make_button(&b[17], NULL, 17, &place[17], bw);
        pictures(&b[17], &bw->sprite_h[3]);
        base_button_set_bubble_text(&b[17].base, game_str_buffer);
    }

    for (int i = 0; i < BW_BUTTONS; i++) {
        vhide(&b[i]);
        buffer_set_font(&b[i].base.buf, &bw->font, NULL, NULL, NULL);
        vredraw(&b[i]);
        vredraw(&b[i]);
    }
    vhide(&bw->alien_button);
    buffer_set_font(&bw->alien_button.base.buf, &bw->font, NULL, NULL, NULL);
    vredraw(&bw->alien_button);
    vredraw(&bw->alien_button);
    buffer_dtor(&pic);
}

// The window's frame: a click left of 0x17, or within 0x37 of the right side, is on its caption; elsewhere Win's own hit test answers.
static int UI_THIS basewin_on_nc_hittest(struct game_basewin *bw, int x, int y) {
    if (x < 0x17 || x > bw->buf.width - 0x37) return 2;
    return win_on_nc_hittest(&bw->win, x, y);
}

// The governor's buttons set from the current base: the governor's from its governor word's top bit, the four priorities' as
// basewin_gov_button_on says. A priority button switched off whose group changed it is drawn again.
static void UI_THIS basewin_update_gov_buttons(struct game_basewin *bw) {
    int faction = (*game_current_base)->faction;
    button_set(&bw->button[BW_BUTTON_GOVERNOR].base, (int)((*game_current_base)->governor >> 31));
    uint8_t bit = (uint8_t)(1u << faction);
    const int32_t *weights = &game_factions[faction].ai_growth;
    for (int k = 0; k < 4; k++) {
        struct game_button *b = &bw->button[BW_BUTTON_GOV_FIRST + k].base;
        if (basewin_gov_button_on(k, (*game_current_base)->governor, (*game_human_factions & bit) != 0, weights[k])) {
            button_set(b, 1);
        } else {
            button_set(b, 0);
            if (b->changed) {
                b->changed = 0;
                vredraw(b);
            }
        }
    }
}

// ---- Showing and hiding ------------------------------------------------------------------------------------------------------

// Show and hide take the screen's interface mode, which brings the sub interface's on_status.
static void UI_THIS basewin_show(struct game_basewin *bw, int unused) {
    (void)unused;
    if (!win_is_visible(&bw->win)) game_set_iface_mode(&bw->iface_vtable);
}

static void UI_THIS basewin_hide(struct game_basewin *bw) {
    if (((int(UI_THIS *)(void *))game_at(0x5f7e90))(&bw->win)) game_release_iface_mode(&bw->iface_vtable);
}

// The sub interface is shown: the world's windows hidden, the screen drawn, its 22 buttons shown (an alien faction's base shows its
// own button in the place of button 16, and button 21 is shown only in the scenario editor's mode), the main window brought up to
// date, the base music started, the window slid in and shown; or hidden: the buttons and the second Scroll hidden, the closing
// sound, the window slid away.
static void UI_THIS basewin_on_status(void *iface, int shown) {
    struct game_basewin *bw = from_iface(iface);
    if (shown) {
        game_worldwin_hide_all(game_at(WORLD_WINS));
        UI_VCALL(void(UI_THIS *)(void *), bw, VT_ON_REDRAW);
        int alien = (game_faction_defs[game_bases[bw->base_id].faction].rule_flags & RULE_ALIEN) != 0;
        for (int i = 0; i < BW_BUTTONS; i++) {
            switch (basewin_status_shows(i, alien, (*game_state & STATE_EDITOR) != 0)) {
            case BW_SHOW_ALIEN: vshow(&bw->alien_button, 4); break;
            case BW_SHOW_BUTTON: vshow(&bw->button[i], 4); break;
            default: break;
            }
        }
        graphic_win_update_3(main_win(), 0);
        bw->hover = -1;
        if (word(SOUND_FLAGS) & PREF_BASE_MUSIC && !game_wave_is_playing(game_at(SOUND))) game_wave_play(game_at(SOUND));
        game_ambience(AMBIENCE_OPEN);
        game_do_all_draws();
        game_slide_show(bw, 0);
        game_win_show(bw, 3);
        if (word(SOUND_FLAGS) & PREF_BASE_MUSIC) game_sound_fade_all(game_at(SOUND));
    } else {
        for (int i = 0; i < BW_BUTTONS; i++) {
            if (i == BW_BUTTON_ALIEN_SWAP) vhide(&bw->alien_button);
            vhide(&bw->button[i]);
        }
        vhide(scroll(bw, 1));
        game_ambience(AMBIENCE_CLOSE);
        game_wave_play(game_at(CLOSE_WAVE));
        game_slide_hide(bw, 0);
        game_win_hide(bw);
        game_do_all_draws();
    }
}

// ---- Drawing -----------------------------------------------------------------------------------------------------------------

// The panels rebuilt so far (below).
static void UI_THIS basewin_draw_production(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_queue(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_supported(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_info(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_misc(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_pop(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_facilities(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_commerce(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_nutrients(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_garrison(struct game_basewin *bw, int flag);
static void UI_THIS basewin_draw_expenses(struct game_basewin *bw, int flag);

// While the base screen is the interface's mode: the main window's background put back, the governor's buttons brought up to date,
// the resource panel's three tab buttons set for the tab shown, every panel drawn, and the window and the main window put on screen.
static void UI_THIS basewin_on_redraw(struct game_basewin *bw) {
    if (((int32_t *)game_at(MODE_TABLE))[word(MODE_INDEX)] != MODE_BASE) return;
    game_main_interface_restore_back(main_win(), 1);
    basewin_update_gov_buttons(bw);
    static const int tabs[] = {BW_TAB_BUTTON_0, BW_TAB_BUTTON_1, BW_TAB_BUTTON_2};
    for (int i = 0; i < 3; i++) button_set(&bw->button[tabs[i]].base, basewin_tab_button_state(tabs[i], bw->res_tab));
    basewin_draw_production(bw, 0);
    basewin_draw_expenses(bw, 0);
    basewin_draw_queue(bw, 0);
    basewin_draw_info(bw, 0);
    basewin_draw_misc(bw, 0);
    game_basewin_draw_farm(bw, 0);
    basewin_draw_pop(bw, 0);
    basewin_draw_facilities(bw, 0);
    basewin_draw_commerce(bw, 0);
    basewin_draw_nutrients(bw, 0);
    basewin_draw_supported(bw, 0);
    basewin_draw_garrison(bw, 0);
    graphic_win_soft_update_2(&bw->win);
    graphic_win_soft_update_2(main_win());
}

enum {
    FRAME_PANEL = 0x78d5a0,    // the frame round a panel
    FRAME_HEADING = 0x78d618,  // the frame of a panel's heading
    FRAME_INNER = 0x78d528,    // the frame of a panel's inside
    COLORS_HEADING = 0x8c6ca4, // two words each: text colours
    COLORS_NUTRIENTS = 0x8c6cfc,
    STR_SPACE = 0x682e94, STR_SPACE_2 = 0x682820,  // short strings put between the words of a line
    STR_OPEN = 0x682b20, STR_CLOSE = 0x682b24, STR_STARVING = 0x682b28,
};
enum { L_NUTRIENTS = 0x820, L_GROWTH = 0x2f, L_STARVATION = 0x33, L_STAGNANT = 0x32, L_TURN = 0x30, L_TURNS = 0x31 };
enum { COLOR_BOX_FULL = 0x95, COLOR_BOX_EMPTY = 0x98, COLOR_MARK_LOSS = 0x6c, COLOR_MARK_GAIN = 0x95 };

static int font_line_height(const struct font *f) { return f->first < 0 ? f->ascent : f->first + f->height; }
static const char *str_at(uint32_t addr) { return game_at(addr); }
static void cat(const char *s) { strcat(game_str_buffer, s); }
static void cat_label_index(int i) { cat(game_label(i)); }
// A panel finished: put on screen now (flag 1) or when the window is next brought up to date.
static void win_done(struct game_win *w, int flag, struct ui_rect *r) {
    if (flag) graphic_win_update_2(w, &r->left, 0);
    else graphic_win_soft_update_3(w, &r->left);
}
static void panel_done(struct game_basewin *bw, int flag, struct ui_rect *r) { win_done(&bw->win, flag, r); }
static struct game_buffer *main_buffer(void) { return &((struct game_button *)main_win())->buf; }

enum {
    COLORS_LABEL = 0x8c6cfc, COLORS_VALUE = 0x8c6d04,  // two words each
    COLORS_CLEAN = 0x8c6ce4, COLORS_POLLUTED = 0x8c6cec,
};
enum { L_MISC_DATE = 0xb68, L_MISC_CREDITS = 0x90, L_MISC_ECO = 0xef8 };
static void colors_at(struct game_buffer *b, uint32_t at) {
    const int32_t *c = game_at(at);
    buffer_set_text_color(b, c[0], c[1], 1, 1);
}
static int write_left(struct game_buffer *b, int x, int y) {
    return buffer_write_l_3(b, game_str_buffer, x, y, (int)strlen(game_str_buffer));
}

// The panel below the governor's frame: three lines, centred in its height, of a label and a value: the date, the faction's energy
// credits less what it owes for hurrying, and the base's ecological damage (green when none). The clip is left on the panel.
static void UI_THIS basewin_draw_misc(struct game_basewin *bw, int flag) {
    struct game_buffer *buf = &bw->buf;
    struct ui_rect r = bw->rect_misc;
    buffer_set_clip(buf, &r.left);
    buffer_box_sprite(buf, &r.left, game_at(FRAME_PANEL));
    shrink(&r, 3);
    buffer_box_sprite(buf, &r.left, game_at(FRAME_INNER));
    shrink(&r, 3);
    struct font *f = game_find_font(0xc, 0);
    buffer_set_font(buf, f, NULL, NULL, NULL);
    int y = (r.bottom - 3 * font_line_height(f) - r.top) / 2 + r.top;
    colors_at(buf, COLORS_LABEL);
    label_text(L_MISC_DATE);
    int x = write_left(buf, r.left, y);
    colors_at(buf, COLORS_VALUE);
    game_str_buffer[0] = 0;
    cat(str_at(STR_SPACE_2));
    say_year(game_str_buffer);
    write_left(buf, x, y);

    y += font_line_height(f);
    int faction = (*game_current_base)->faction;
    label_text(L_MISC_CREDITS);
    cat(str_at(STR_SPACE));
    colors_at(buf, COLORS_LABEL);
    x = write_left(buf, r.left, y);
    char number[16];
    snprintf(number, sizeof number, "%d", game_factions[faction].energy_credits - game_factions[faction].hurry_cost_total);
    game_str_buffer[0] = 0;
    cat(number);
    colors_at(buf, COLORS_VALUE);
    write_left(buf, x, y);

    y += font_line_height(f);
    label_text(L_MISC_ECO);
    cat(str_at(STR_SPACE));
    cat(str_at(STR_SPACE_2));
    snprintf(number, sizeof number, "%d", (*game_current_base)->eco_damage);
    cat(number);
    colors_at(buf, (*game_current_base)->eco_damage == 0 ? COLORS_CLEAN : COLORS_POLLUTED);
    write_left(buf, r.left, y);
    panel_done(bw, flag, &bw->rect_misc);
}

enum {
    STACK_TILE = 0x78d6b0,     // the Buffer (a pointer here) the garrison's strip is tiled with
    ICON_SCALE = 0x691e6c, ICON_SCALE_DIV = 0x691e70,  // the icons' scale, a numerator and a denominator
    STRIP_AREA_LEFT = 0x7af2e4, STRIP_AREA_RIGHT = 0x7af2ec,  // the wider area the strip spreads over when its units don't fit
    STRIP_ARROW_A = 0x7b5080, STRIP_ARROW_B = 0x7b5bcc, STRIP_ARROW_C = 0x7b6718,  // the main interface's three arrow windows
    COLORS_GARRISON = 0x8c6d1c,
    STR_NUMBER_OPEN = 0x682e9c, STR_NUMBER_CLOSE = 0x682e98,
    DEBUG_IDS = 0x1040,        // the game's state bits that add the units' numbers to their names
};
enum { SPOT_GARRISON = 6, VT_WIN_SHOW = 0x4, VT_WIN_HIDE = 0x8 };
static int icon_width(void) { return word(ICON_SCALE) > 0 ? word(ICON_SCALE) * 100 / word(ICON_SCALE_DIV) : 0x38; }

// The units in the base on the main screen's panel: the strip tiled and framed, then from the first unit of the base square's stack,
// as many as fit in a row, each unit's picture (its shadow, then itself) with its prototype's name below, and a hit rectangle of
// kind 6 in the window's first Spot list. When more units are there than fit, the strip is spread over a wider area and two of the
// main interface's arrow windows are shown (the first is hidden in any case, as soon as the square has a unit).
static void UI_THIS basewin_draw_garrison(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    struct game_buffer *mb = main_buffer();
    struct ui_rect *place = &bw->rects[BW_RECT_GARRISON];
    struct ui_rect clip_to = *place, saved;
    memcpy(&saved, mb->clip, sizeof saved);
    buffer_set_clip(mb, &clip_to.left);
    font_init(&font, *game_font_face, 0xc, 0);
    int lh = font_line_height(&font);
    struct ui_rect r = *place;
    buffer_tile(mb, *(struct game_buffer **)game_at(STACK_TILE), r.left, r.top, r.left, r.top, r.right - r.left, r.bottom - r.top);
    buffer_box_sprite(mb, &r.left, game_at(FRAME_PANEL));
    shrink(&r, 3);
    spot_kill_type(&bw->spot_a, SPOT_GARRISON);
    int unit_w = icon_width();
    int veh = veh_at((*game_current_base)->x, (*game_current_base)->y);
    int per_row = 0;
    if (veh >= 0) {
        int count = 0, u = veh;
        while (game_vehs[u].prev_in_stack >= 0) u = game_vehs[u].prev_in_stack;
        for (; u >= 0; u = game_vehs[u].next_in_stack) count++;
        per_row = (r.right - r.left) / (unit_w + 5);
        UI_VCALL(void(UI_THIS *)(void *), game_at(STRIP_ARROW_A), VT_WIN_HIDE);
        if (count <= per_row) {
            UI_VCALL(void(UI_THIS *)(void *), game_at(STRIP_ARROW_B), VT_WIN_HIDE);
            UI_VCALL(void(UI_THIS *)(void *), game_at(STRIP_ARROW_C), VT_WIN_HIDE);
        } else {
            r.left = word(STRIP_AREA_LEFT) + 1;
            r.right = word(STRIP_AREA_RIGHT) - 1;
            unit_w = (r.right - r.left) / per_row - 5;
            UI_VCALL(void(UI_THIS *)(void *, int), game_at(STRIP_ARROW_B), VT_WIN_SHOW, 0);
            UI_VCALL(void(UI_THIS *)(void *, int), game_at(STRIP_ARROW_C), VT_WIN_SHOW, 0);
        }
    }
    int x = r.left, y = r.top;
    if (veh >= 0) {
        while (game_vehs[veh].prev_in_stack >= 0) veh = game_vehs[veh].prev_in_stack;
        for (int i = 0; veh >= 0 && i < per_row; i++) {
            buffer_set_clip_2(mb, x, y, unit_w, r.bottom - r.top);
            game_veh_draw(mb, veh, x, y, -7, 0x48, 0);
            game_veh_draw(mb, veh, x, y, 0, 0x1800, 0);
            game_str_buffer[0] = 0;
            game_say_stats_3(game_str_buffer, game_vehs[veh].proto);
            if ((*game_state & DEBUG_IDS) == DEBUG_IDS) {
                char number[16];
                snprintf(number, sizeof number, "%d", veh);
                cat(str_at(STR_SPACE_2));
                cat(str_at(STR_NUMBER_OPEN));
                cat(number);
                cat(str_at(STR_NUMBER_CLOSE));
            }
            buffer_set_font(mb, &font, NULL, NULL, NULL);
            colors_at(mb, COLORS_GARRISON);
            buffer_write_cent_l_5(mb, game_str_buffer, x, r.bottom - lh + 6, icon_width(), (int)strlen(game_str_buffer));
            int next_x = x + unit_w + 5;
            r.left = x, r.right = next_x;
            spot_add(&bw->spot_a, veh, SPOT_GARRISON, x, y, next_x - x, r.bottom - y);
            r.top = y;
            x = next_x;
            veh = game_vehs[veh].next_in_stack;
        }
    }
    buffer_set_clip(mb, mb->full);
    win_done(main_win(), flag, place);
    buffer_set_clip(mb, &saved.left);
    font_dtor(&font);
}

enum {
    COLORS_WARNING = 0x8c6d14,
    FACTION_TEXT_COLORS = 0x68fa30,  // a word per faction: its text colour
    STR_ALIEN_OPEN = 0x682b0c, STR_TRADE_OPEN = 0x682b10, STR_GAP = 0x682b14, STR_PAREN_OPEN = 0x682b18, STR_PAREN_CLOSE = 0x682b1c,
};
enum {
    L_COMMERCE = 0x4e4, L_COMMERCE_ALIEN = 0x114c, L_SANCTIONS = 0x1194, L_ENERGY = 0x90, L_PACT = 0xa14, L_TREATY = 0xa10,
    L_POTENTIAL = 0xa20, L_SANCTIONS_TURNS = 0x708, L_NO_COMMERCE = 0x64,
};
enum { RULE_ALIEN_FLAG = 0x80, SECRET_PROJECTS = 64, FACILITY_COUNT_ALIEN = 0x46 };

// The commerce panel (headed by the governor's frame's place): for a human-like faction, a line pair for each faction it has a pact
// or treaty with that trades with this base (neither alien): the partner's noun in its colour with the energy this base gets from
// it, and below, the kind of agreement and, when the base could get more, what (or, under sanctions, the turns they have left);
// a progenitor faction's base shows its energy from its facilities and projects instead. With nothing to show, "no commerce".
static void UI_THIS basewin_draw_commerce(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    int index = -1;  // the original leaves it unset when the current base isn't in the table (it always is)
    for (int i = 0; i < *game_base_count; i++)
        if (&game_bases[i] == *game_current_base) index = i;
    struct game_buffer *buf = &bw->buf;
    struct ui_rect clip_to = bw->rects[BW_RECT_GOVERNOR], saved;
    memcpy(&saved, buf->clip, sizeof saved);
    buffer_set_clip(buf, &clip_to.left);
    buffer_box_sprite(buf, &bw->rects[BW_RECT_GOVERNOR].left, game_at(FRAME_PANEL));
    font_init(&font, *game_font_face, 0xa, 1);
    struct ui_rect r = bw->rects[BW_RECT_COMMERCE];
    buffer_box_sprite(buf, &r.left, game_at(FRAME_HEADING));
    shrink(&r, 3);
    buffer_set_font(buf, &bw->font, NULL, NULL, NULL);
    colors_at(buf, COLORS_HEADING);
    game_str_buffer[0] = 0;
    if (game_faction_defs[game_bases[bw->base_id].faction].rule_flags & RULE_ALIEN_FLAG) {
        cat(lab(L_COMMERCE_ALIEN));
    } else {
        cat(lab(L_COMMERCE));
        (*game_char_upper)(game_str_buffer);
    }
    buffer_write_cent_l_7(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    buffer_set_font(buf, &font, NULL, NULL, NULL);
    colors_at(buf, COLORS_LABEL);
    r = bw->rects[BW_RECT_COMMERCE_LABEL];
    buffer_box_sprite(buf, &r.left, game_at(FRAME_INNER));
    shrink(&r, 3);
    int faction = (*game_current_base)->faction;
    int row_h = (r.bottom - r.top) / 6;
    int any = 0;
    char number[16];
    struct faction_data *mine = &game_factions[faction];
    if (game_faction_defs[faction].rule_flags & RULE_ALIEN_FLAG) {
        buffer_set_font(buf, &bw->font, NULL, NULL, NULL);
        int n = 0;
        for (int i = 0; i < FACILITY_COUNT_ALIEN; i++)
            if ((*game_current_base)->facilities_built[i >> 3] & (1 << (i & 7))) n++;
        for (int i = 0; i < SECRET_PROJECTS; i++)
            if (game_secret_projects[i] == index) n += 5;
        n /= 2;
        if (mine->sanction_turns == 0) {
            if (n == 0) goto none;
            game_str_buffer[0] = 0;
            buffer_set_text_color(buf, 0xff, -1, 1, 1);
            cat(str_at(STR_ALIEN_OPEN));
            snprintf(number, sizeof number, "%d", n);
            cat(number);
            cat(str_at(STR_SPACE_2));
            cat(lab(L_ENERGY));
            (*game_char_upper)(game_str_buffer);
            buffer_write_cent_l_7(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
            buffer_set_font(buf, &font, NULL, NULL, NULL);
        } else {
            buffer_set_font(buf, &bw->font, NULL, NULL, NULL);
            label_text(L_SANCTIONS);
            colors_at(buf, COLORS_WARNING);
            buffer_write_cent_l_7(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
            buffer_set_font(buf, &font, NULL, NULL, NULL);
        }
        goto done;
    }
    int y = r.top;
    for (int j = 1; j < FACTION_COUNT; j++) {
        if (j == faction || !(mine->diplo_status[j] & 3)) continue;
        if (!game_base_commerce_import[j] && !game_base_commerce_export[j]) continue;
        const struct faction_def *def = &game_faction_defs[j];
        if (def->rule_flags & RULE_ALIEN_FLAG) continue;
        any = 1;
        game_str_buffer[0] = 0;
        *game_parse_gender = def->noun_gender;
        *game_parse_plural = def->noun_plural;
        cat(def->noun);
        int color = word(FACTION_TEXT_COLORS + 4 * (uint32_t)j);
        buffer_set_text_color(buf, color, -1, 1, 1);
        (*game_char_upper)(game_str_buffer);
        int open = mine->sanction_turns == 0 && game_factions[j].sanction_turns == 0;
        if (open) {
            cat(str_at(STR_SPACE));
            cat(str_at(STR_TRADE_OPEN));
            snprintf(number, sizeof number, "%d", game_base_commerce_import[j]);
            cat(number);
        }
        write_left(buf, r.left, y);
        game_str_buffer[0] = 0;
        int y2 = font.height + y + 1, x2 = r.left + 5;
        if (mine->sanction_turns == 0 && game_factions[j].sanction_turns == 0) {
            cat(lab(game_factions[(*game_current_base)->faction].diplo_status[j] & 1 ? L_PACT : L_TREATY));
            x2 = write_left(buf, x2, y2);
            if (game_base_commerce_export[j] != game_base_commerce_import[j]) {
                buffer_set_text_color(buf, color, -1, 1, 1);
                game_str_buffer[0] = 0;
                cat(str_at(STR_SPACE_2));
                cat(str_at(STR_GAP));
                cat(lab(L_POTENTIAL));
                cat(str_at(STR_SPACE_2));
                cat(str_at(STR_PAREN_OPEN));
                snprintf(number, sizeof number, "%d", game_base_commerce_export[j]);
                cat(number);
                cat(str_at(STR_PAREN_CLOSE));
                write_left(buf, x2, y2);
            }
        } else {
            colors_at(buf, COLORS_WARNING);
            cat(lab(L_SANCTIONS_TURNS));
            cat(str_at(STR_SPACE_2));
            cat(str_at(STR_NUMBER_OPEN));
            int turns = game_factions[j].sanction_turns;
            if (mine->sanction_turns > turns) turns = mine->sanction_turns;
            snprintf(number, sizeof number, "%d", turns);
            cat(number);
            cat(str_at(STR_NUMBER_CLOSE));
            (*game_char_upper)(game_str_buffer);
            write_left(buf, x2, y2);
        }
        y += row_h;
    }
    if (any) goto done;
none:
    buffer_set_font(buf, &bw->font, NULL, NULL, NULL);
    colors_at(buf, COLORS_LABEL);
    label_text(L_NO_COMMERCE);
    buffer_write_cent_l_7(buf, game_str_buffer, &bw->rects[BW_RECT_COMMERCE_LABEL].left, (int)strlen(game_str_buffer));
done:
    panel_done(bw, flag, &bw->rects[BW_RECT_GOVERNOR]);
    buffer_set_clip(buf, &saved.left);
    font_dtor(&font);
}

enum {
    COLORS_FACILITY = 0x8c6d44, COLORS_REDUNDANT = 0x8c6d4c,
    STR_REDUNDANT_MARK = 0x682b08,
};
enum { L_FACILITIES = 0x110, L_HQ_NOTE = 0x3a0, SPOT_FACILITY = 2, FAC_COUNT = 0x46, FAC_LISTED = 0x41 };
enum { FAC_TOTAL = FAC_COUNT + SECRET_PROJECTS, FAC_NOTED = 8, BASE_STATE_NOTE = 0x400 };

// Whether the facilities' list shows facility (or secret project, from 0x46) `id` for the current base: a facility it has (for
// the first 0x41) or one made redundant for its faction; a project it holds.
static int facility_listed(int id) {
    if (id >= FAC_COUNT) return game_secret_projects[id - FAC_COUNT] == *game_current_base_id;
    if (id < FAC_LISTED && game_has_facility(&game_bases[*game_current_base_id], id)) return 1;
    return redundant(id, (*game_current_base)->faction) != 0;
}

// The facilities' list: its frame and heading, then a line for each facility the base has (the Pressure Dome, 26, first, in the
// place of facility 0), each redundant one (marked, and in their own colours) and each secret project it holds, from the list's
// first line (facility_scroll) as many as fit, each cut back word by word to the width and given a hit rectangle of kind 2 in
// the window's second Spot list. When there are as many as fit or more, the first Scroll is set up beside it; otherwise closed.
static void UI_THIS basewin_draw_facilities(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    struct game_buffer *buf = &bw->buf;
    struct ui_rect clip_to = bw->rects[BW_RECT_FACILITY_3], saved;
    memcpy(&saved, buf->clip, sizeof saved);
    buffer_set_clip(buf, &clip_to.left);
    spot_kill_type(&bw->spot_b, SPOT_FACILITY);
    font_init(&font, *game_font_face, word(SCREEN_W) != 800 ? 0xc : 0xa, 0);
    buffer_box_sprite(buf, &bw->rects[BW_RECT_FACILITY_3].left, game_at(FRAME_PANEL));
    game_str_buffer[0] = 0;
    struct ui_rect r = bw->rects[BW_RECT_FACILITY_1];
    buffer_box_sprite(buf, &r.left, game_at(FRAME_HEADING));
    shrink(&r, 3);
    buffer_set_font(buf, &bw->font, NULL, NULL, NULL);
    cat(lab(L_FACILITIES));
    colors_at(buf, COLORS_HEADING);
    (*game_char_upper)(game_str_buffer);
    buffer_write_cent_l_7(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    buffer_set_font(buf, &font, NULL, NULL, NULL);
    colors_at(buf, COLORS_LABEL);
    r = bw->rects[BW_RECT_FACILITY_2];
    if (win_is_visible(&bw->button[21].base.win)) r.bottom = bw->button_rect[21].top;
    buffer_box_sprite(buf, &r.left, game_at(FRAME_INNER));
    shrink(&r, 3);
    int lh = font_line_height(&font);
    int visible = (r.bottom - r.top) / lh;
    if (font_line_height(&font) * visible + font.height <= r.bottom - r.top) visible++;
    int count = 0;
    for (int i = 0; i < FAC_TOTAL; i++)
        if (facility_listed(i)) count++;
    struct game_scroll *bar = scroll(bw, 0);
    if (count >= visible) {
        struct ui_rect place = {r.right - 12, r.top, r.right, r.bottom};
        game_scroll_look_basewin();
        game_scroll_init_rect(bar, &place.left, bw, 1, 0);
        scroll_set_range(bar, 0, count - 1);
        scroll_set_pos(bar, bw->facility_scroll);
        bar->paging = visible - 1;
        vshow(bar, 0);
        game_scroll_look_default();
    } else {
        scroll_close(bar);
    }
    int y = r.top, row = -1;
    for (int i = 0; i < FAC_TOTAL; i++) {
        int id = i == 0 ? FAC_PRESSURE_DOME : i == FAC_PRESSURE_DOME ? 0 : i;
        if (!facility_listed(id)) continue;
        if (++row < bw->facility_scroll || row >= bw->facility_scroll + visible) continue;
        game_str_buffer[0] = 0;
        if (redundant(id, (*game_current_base)->faction)) {
            if (id < FAC_LISTED && game_has_facility(&game_bases[*game_current_base_id], id)) cat(str_at(STR_REDUNDANT_MARK));
            colors_at(buf, COLORS_REDUNDANT);
        } else {
            colors_at(buf, COLORS_FACILITY);
        }
        cat(game_strings_get(game_strings, game_facilities[id].name));
        if (id == FAC_NOTED && ((*game_current_base)->state & BASE_STATE_NOTE)) {
            cat(str_at(STR_SPACE_2));
            cat(str_at(STR_NUMBER_OPEN));
            cat(lab(L_HQ_NOTE));
            cat(str_at(STR_NUMBER_CLOSE));
        }
        int w = r.right - r.left;
        while (font_width(&font, game_str_buffer) > w && strlen(game_str_buffer) != 0) {
            char *space = strrchr(game_str_buffer, ' ');
            if (space) *space = 0;
            else game_str_buffer[strlen(game_str_buffer) - 1] = 0;
        }
        buffer_write_l_3(buf, game_str_buffer, r.left + 1, y, (int)strlen(game_str_buffer));
        spot_add(&bw->spot_b, id, SPOT_FACILITY, r.left, y, r.right - r.left, lh);
        y += lh;
    }
    panel_done(bw, flag, &bw->rects[BW_RECT_FACILITY_3]);
    buffer_set_clip(buf, &saved.left);
    font_dtor(&font);
}

enum {
    QUEUE_TILE_A = 0x78d9d0, QUEUE_TILE_B = 0x78d980,  // Buffers (pointers here) the marked lines are tiled with
    COLORS_QUEUE_ITEM = 0x8c6d7c, COLORS_QUEUE_EMPTY = 0x8c6d84,
    STR_QUEUE_DOT = 0x682bac, STR_ARTICLE = 0x682bb0, STR_ELLIPSIS_MEASURE = 0x682bb8, STR_ELLIPSIS = 0x682bbc,
    LANGUAGE = 0x9bc054,       // nonzero: not English (the article isn't dropped from names)
};
enum { L_QUEUE = 0x77c, L_QUEUE_EMPTY = 0x730, SPOT_QUEUE = 8, QUEUE_LINES = 8, COLOR_QUEUE_MARKED = 0x41 };

// The production queue on the main screen's panel (unless `flag` and the window isn't shown): its frame and heading, then lines
// 1 to 8, each a hit rectangle of kind 8 (id line + 2) in the window's first Spot list: the line's number and the item queued (a
// prototype's name, without a leading "The " in English, or a facility's), or "empty" past the queue's end. The lines marked in
// words_40b18[5] and [6] are tiled and written in their own colour. A line too wide is written in the smaller font, and if still
// too wide, cut and ended with an ellipsis. Both fonts have their first set to 4 by hand after they are made.
static void UI_THIS basewin_draw_queue(struct game_basewin *bw, int flag) {
    struct font font, small;
    font_ctor(&font);
    font_ctor(&small);
    if (flag && !win_is_visible(&bw->win)) goto out;
    struct game_buffer *mb = main_buffer();
    struct ui_rect clip_to = bw->rects[BW_RECT_QUEUE_PANEL], saved;
    memcpy(&saved, mb->clip, sizeof saved);
    buffer_set_clip(mb, &clip_to.left);
    buffer_box_sprite(mb, &bw->rects[BW_RECT_QUEUE_PANEL].left, game_at(FRAME_PANEL));
    int narrow = word(SCREEN_W) == 800;
    font_init(&font, *game_font_face, narrow ? 0xa : 0xc, 0);
    font.first = 4;
    font_init(&small, *game_font_face, narrow ? 8 : 0xa, 0);
    small.first = 4;
    spot_kill_type(&bw->spot_a, SPOT_QUEUE);
    struct ui_rect r = bw->rects[BW_RECT_QUEUE_TITLE];
    buffer_box_sprite(mb, &r.left, game_at(FRAME_HEADING));
    shrink(&r, 3);
    buffer_set_font(mb, &bw->font, NULL, NULL, NULL);
    colors_at(mb, COLORS_HEADING);
    label_upper(L_QUEUE);
    buffer_write_cent_l_7(mb, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    buffer_set_font(mb, &font, NULL, NULL, NULL);
    struct ui_rect *list = &bw->rects[BW_RECT_QUEUE_LIST];
    r = *list;
    buffer_box_sprite(mb, &r.left, game_at(FRAME_INNER));
    int dy = narrow ? 5 : 2;
    r.left += 5, r.right -= 5;
    r.top += dy, r.bottom -= dy;
    buffer_set_font(mb, &font, NULL, NULL, NULL);
    int y = r.top;
    for (int i = 1; i <= QUEUE_LINES; i++) {
        int x = r.left;
        buffer_set_font(mb, &font, NULL, NULL, NULL);
        struct ui_rect row = {x, y, r.right - r.left + x, font_line_height(&font) + y};
        spot_add(&bw->spot_a, i + 2, SPOT_QUEUE, x, y, row.right - x, row.bottom - y);
        int marked = bw->words_40b18[5] == i || bw->words_40b18[6] == i;
        if (bw->words_40b18[5] == i || bw->words_40b18[6] == i) {
            uint32_t tile = bw->words_40b18[5] == i ? QUEUE_TILE_A : QUEUE_TILE_B;
            buffer_tile(mb, *(struct game_buffer **)game_at(tile), x, y, x, y, row.right - x, row.bottom - y);
        }
        char number[16], item[256];
        snprintf(number, sizeof number, "%d", i);
        game_str_buffer[0] = 0;
        cat(number);
        cat(str_at(STR_QUEUE_DOT));
        struct ui_rect cell = row;
        item[0] = 0;
        struct base *base = *game_current_base;
        if (i > base->queue_size) {
            colors_at(mb, COLORS_QUEUE_EMPTY);
            strcat(item, lab(L_QUEUE_EMPTY));
        } else {
            colors_at(mb, COLORS_QUEUE_ITEM);
            int q = (*game_current_base)->queue[i];
            if (q >= 0) strcat(item, game_protos[q].name);
            else strcat(item, game_strings_get(game_strings, game_facilities[-q].name));
        }
        if (marked) buffer_set_text_color(mb, COLOR_QUEUE_MARKED, -1, 1, 1);
        const char *name = item;
        if (word(LANGUAGE) == 0 && strncmp(item, str_at(STR_ARTICLE), 4) == 0) name = item + 4;
        cat(name);
        if (font_width(&font, game_str_buffer) <= cell.right - cell.left) {
            buffer_set_clip(mb, &cell.left);
            buffer_write_l_4(mb, game_str_buffer, &cell.left, (int)strlen(game_str_buffer));
            buffer_set_clip(mb, mb->full);
        } else {
            buffer_set_font(mb, &small, NULL, NULL, NULL);
            int cut = 0;
            if (font_width(&small, game_str_buffer) > cell.right - cell.left) {
                cut = 1;
                cell.right -= font_width(&small, str_at(STR_ELLIPSIS_MEASURE));
            }
            buffer_set_clip(mb, &cell.left);
            buffer_write_l_4(mb, game_str_buffer, &cell.left, (int)strlen(game_str_buffer));
            buffer_set_clip(mb, mb->full);
            if (cut) {
                cell.left = cell.right;
                buffer_write_l_4(mb, str_at(STR_ELLIPSIS), &cell.left, (int)strlen(str_at(STR_ELLIPSIS)));
            }
        }
        y += font_line_height(&font);
    }
    win_done(main_win(), flag, list);
    buffer_set_clip(mb, &saved.left);
out:
    font_dtor(&small);
    font_dtor(&font);
}

enum {
    SPRITES_CITIZEN = 0x78cad0,        // the citizens' faces: four moods, then the same again (two looks, chosen at random)
    SPRITES_SPECIALIST = 0x7765c0,     // the specialists', by type
    SPRITES_CITIZEN_ALIEN = 0x7ad1b0,  // Alien Crossfire's progenitor citizens (four moods) and specialists
    SPRITES_SPECIALIST_ALIEN = 0x798cd0,
};
enum { SPOT_CITIZEN = 1, SPRITE_SIZE = 0x2c };

int basewin_citizen_mood(int i, int pop, int specialists, int talents, int drones, int superdrones) {
    int mood = i >= talents;
    if (i >= pop - drones - specialists) mood = 2;
    if (i >= pop - superdrones - specialists) mood = 3;
    return mood;
}

int basewin_citizen_step(int pop, int w, int h) {
    if (pop <= 1) return h;
    int step = (w - h) / (pop - 1);
    if (step < 1 || h < 1) return 1;
    return step <= h ? step : h;
}

// The game's little random number generator (0x625730 .. 0x625770): a word of state, a linear congruence, and a number from lo
// to hi (swapped if need be) taken from the low 16 bits of the state (never hi itself).
static int rand_range(uint32_t *state, int lo, int hi) {
    if (lo > hi) {
        int t = lo;
        lo = hi, hi = t;
    }
    *state = *state * 0x19660d + 0x3c6ef35f;
    return (int)(((uint32_t)(hi - lo) * (*state & 0xffff)) >> 16) + lo;
}
static struct game_sprite *sprite_at(uint32_t table, int i) { return game_at(table + SPRITE_SIZE * (uint32_t)i); }

// The base's citizens on the main screen's panel, left to right, overlapping as the width needs: workers by mood (talents, then
// content, drones and superdrones; human-like faces in one of two looks at random, seeded from the clock), then the specialists by
// type; each a hit rectangle of kind 1 in the window's first Spot list (id -1 for a worker, the specialist's place otherwise).
static void UI_THIS basewin_draw_pop(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    uint32_t random = 0;
    random = game_time_get_time();
    struct game_buffer *mb = main_buffer();
    struct ui_rect *place = &bw->rects[BW_RECT_POP];
    struct ui_rect clip_to = *place, saved;
    memcpy(&saved, mb->clip, sizeof saved);
    buffer_set_clip(mb, &clip_to.left);
    buffer_box_sprite(mb, &place->left, game_at(FRAME_PANEL));
    int counts[7] = {0};
    font_init(&font, *game_font_face, 9, 1);
    spot_kill_type(&bw->spot_a, SPOT_CITIZEN);
    struct ui_rect r = *place;
    shrink(&r, 3);
    buffer_set_clip(mb, &r.left);
    int pop = (*game_current_base)->pop_size;
    int h = r.bottom - r.top;
    int step = basewin_citizen_step(pop, r.right - r.left, h);
    int x = r.left, right = r.left + h, top = r.top, bottom = r.top + h;
    int alien = *game_expansion && (game_faction_defs[(*game_current_base)->faction].rule_flags & RULE_ALIEN_FLAG);
    for (int i = 0; i < (*game_current_base)->pop_size; i++) {
        struct base *base = *game_current_base;
        int workers = pop - base->specialist_total;
        int y = (bottom - top - 0x30) / 2 + top;
        struct game_sprite *s;
        int id = -1;
        if (i < workers) {
            int mood = basewin_citizen_mood(i, pop, base->specialist_total, base->talent_total, base->drone_total,
                                            base->superdrone_total);
            if (alien) s = sprite_at(SPRITES_CITIZEN_ALIEN, mood);
            else s = sprite_at(SPRITES_CITIZEN, mood + rand_range(&random, 0, 2) * 4);
        } else {
            id = i - workers;
            int type = id >= 16 ? game_best_specialist() : (int)(((*game_current_base)->specialist_types[id >> 3] >> ((id & 7) * 4)) & 0xf);
            counts[type]++;
            s = sprite_at(alien ? SPRITES_SPECIALIST_ALIEN : SPRITES_SPECIALIST, type);
        }
        sprite_draw_2(s, mb, s->key, x, y, 1, 1);
        spot_add(&bw->spot_a, id, SPOT_CITIZEN, x, top, right - x, bottom - top);
        right += step, x += step;
    }
    (void)counts;
    win_done(main_win(), flag, place);
    buffer_set_clip(mb, &saved.left);
    font_dtor(&font);
}

enum {
    SPRITES_FACILITY = 0x787200, SPRITES_PROJECT = 0x759320,  // the facilities' and projects' pictures (0x2c each)
    COLORS_PROTOTYPE = 0x8c6d34, COLORS_FACILITY_NAME = 0x8c6d2c, COLORS_BUILT = 0x8c6d3c,
    STR_PROTO_OPEN = 0x682b04, STR_PROTO_CLOSE = 0x682ea0,
    MODEL_SCALE = 0x66aa30, MODEL_LIGHT_SCALE = 0x66aa2c,  // floats
    BW_MODEL_DRAWN = 0x13cc,   // the model viewer's "drawn" flag
};
enum { L_PROTOTYPE = 0x2e4, L_TURNS_LEFT = 0xc4, L_STALLED = 0x10c, L_ALREADY_BUILT = 0x7a4, SPOT_PRODUCTION = 5 };
enum { COLOR_MINERAL_FULL = 0x42, COLOR_MINERAL_EMPTY = 0x6c, COLOR_MINERAL_DONE = 0xdf, COLOR_MINERAL_LOSS = 0x6c, COLOR_MINERAL_GAIN = 0x42 };

static float real_at(uint32_t addr) {
    float f;
    memcpy(&f, game_at(addr), 4);
    return f;
}
static uint32_t float_bits(float f) {
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

// What the base builds, on the main screen's panel: the panel's frame (two of its edges left out; the queue's frame and the frame
// round buttons 12 and 13 are drawn with it, one with a blank 6x6 sprite as its corner), then for a unit its picture and 3-D model,
// name and (for a prototype not built yet) the prototype's extra cost, or for a facility its picture in the colour of its
// category and its name; below, a grid of boxes for the minerals the item costs, filled as far as the base has them (with this
// turn's gain or loss framed while not complete), and the turns left (or "stalled"), or for a facility the base already has, that.
// The clip put back at the end is the main Buffer's, but it is put on the window's own Buffer (as the original does).
static void UI_THIS basewin_draw_production(struct game_basewin *bw, int flag) {
    struct font font, bold;
    struct game_sprite blank;
    font_ctor(&font);
    font_ctor(&bold);
    sprite_ctor(&blank);
    int prototype = 0;
    struct game_buffer *mb = main_buffer();
    struct ui_rect *place = &bw->rects[BW_RECT_PRODUCTION];
    struct ui_rect clip_to = *place, saved;
    memcpy(&saved, mb->clip, sizeof saved);
    buffer_set_clip(mb, mb->full);
    struct game_box_frame frame;
    memcpy(&frame, game_at(FRAME_PANEL), sizeof frame);
    frame.right = NULL;
    frame.bottom_right = NULL;
    struct ui_rect r = *place;
    buffer_box_sprite(mb, &r.left, &frame);
    const struct ui_rect *q = &bw->rects[BW_RECT_QUEUE_PANEL];
    r = (struct ui_rect){q->left - 5, q->top + 5, q->right - 5, q->bottom + 5};
    frame.top_left = NULL;
    frame.top = NULL;
    frame.top_right = NULL;
    buffer_box_sprite(mb, &r.left, &frame);
    game_union_rect(&r.left, &bw->button_rect[12].left, &bw->button_rect[13].left);
    shrink(&r, -3);
    sprite_create_blank(&blank, 6, 6, *game_flat_fill);
    memcpy(&frame, game_at(FRAME_PANEL), sizeof frame);
    frame.top_left = &blank;
    frame.left = NULL;
    frame.bottom_left = NULL;
    buffer_box_sprite(mb, &r.left, &frame);
    buffer_set_clip(mb, &clip_to.left);
    r = *place;
    shrink(&r, 3);
    buffer_box_sprite(mb, &r.left, game_at(FRAME_INNER));
    shrink(&r, 3);
    spot_kill_type(&bw->spot_a, SPOT_PRODUCTION);
    spot_add(&bw->spot_a, 0, SPOT_PRODUCTION, place->left, place->top, place->right - place->left, place->bottom - place->top);
    font_init(&font, *game_font_face, word(SCREEN_W) == 800 ? 0xa : 0xc, 0);
    font_init(&bold, *game_font_face, 0xc, 1);
    int item = (*game_current_base)->queue[0];
    int proto = -1, fac = -1;
    if (item >= 0) {
        proto = item;
        veh_cost(proto, *game_current_base_id, &prototype);
    } else {
        fac = -item;
    }
    int cx = (r.left + r.right) / 2, ytop = r.top + 0x28;
    int total, minerals, mult;
    if (proto >= 0) {
        int w4 = (r.right - r.left) * 3 / 4;
        int h = w4 * 75 / 100;
        int veh = veh_fake(proto, (*game_current_base)->faction);
        if (proto < 0x40 && game_weapons[game_protos[proto].weapon].offense < 0)
            game_vehs[veh].morale = (uint8_t)(breed_mod(*game_current_base_id, (*game_current_base)->faction) + 1);
        *(int32_t *)game_at(ICON_SCALE) = w4;
        *(int32_t *)game_at(ICON_SCALE_DIV) = 100;
        if (game_veh_draw(mb, veh, cx - w4 / 2, ytop - h / 2, 1, 0xcc, 0)) {
            *(int32_t *)(bw->model + BW_MODEL_DRAWN) = 0;
            game_vehdraw_construct_vehicle(veh, bw->model);
            game_model_scale(bw->model, float_bits((float)((double)w4 * real_at(MODEL_SCALE))));
            game_model_light(bw->model, float_bits((float)((double)(bw->f1e670 + 0x1e) * real_at(MODEL_LIGHT_SCALE))), 0, 0);
            game_model_draw(bw->model, mb, cx, ytop, 0);
        }
        *(int32_t *)game_at(ICON_SCALE) = -1;
        *(int32_t *)game_at(ICON_SCALE_DIV) = -1;
        r.top += 0x41;
        game_str_buffer[0] = 0;
        cat(game_protos[proto].name);
        (*game_char_upper)(game_str_buffer);
        colors_at(mb, COLORS_HEADING);
        buffer_set_font(mb, &bold, NULL, NULL, NULL);
        int y = buffer_wrap_cent_6(mb, game_str_buffer, &r.left);
        if (prototype) {
            colors_at(mb, COLORS_PROTOTYPE);
            label_text(L_PROTOTYPE);
            buffer_set_font(mb, &font, NULL, NULL, NULL);
            cat(str_at(STR_SPACE_2));
            cat(str_at(STR_PROTO_OPEN));
            char number[16];
            snprintf(number, sizeof number, "%d", prototype_factor(proto));
            cat(number);
            cat(str_at(STR_PROTO_CLOSE));
            y = buffer_wrap_cent_4(mb, game_str_buffer, cx, ytop, 0);
        }
        r.left += 2, r.right -= 2;
        r.top = y + 2;
        r.bottom = r.bottom - 2 - 2 * font_line_height(&font);
        mult = cost_factor((*game_current_base)->faction, 1, -1);
        minerals = (*game_current_base)->minerals;
        total = veh_cost(proto, *game_current_base_id, &prototype) * mult;
    } else {
        struct game_sprite *s;
        int color;
        uint32_t size;
        if (fac < FAC_COUNT) {
            color = game_mandate_color(game_basewin_picker_fac_kind(bw->prodpicker, fac));
            s = sprite_at(SPRITES_FACILITY, fac);
            size = (uint32_t)word(SPRITES_FACILITY + 0x18);
        } else {
            color = game_mandate_color(1);
            s = sprite_at(SPRITES_PROJECT, fac - FAC_COUNT);
            size = (uint32_t)word(SPRITES_PROJECT + 0x18);
        }
        sprite_draw_mono(s, mb, s->key, cx - 20, ytop - 20, color, 0x28, (int)size);
        r.top += 0x41;
        game_str_buffer[0] = 0;
        cat(game_strings_get(game_strings, game_facilities[fac].name));
        (*game_char_upper)(game_str_buffer);
        colors_at(mb, COLORS_FACILITY_NAME);
        int y = buffer_wrap_cent_3(mb, &bold, game_str_buffer, &r.left);
        r.top = y + 2;
        r.left += 2, r.right -= 2;
        r.bottom = r.bottom - 2 - 2 * font_line_height(&font);
        mult = cost_factor((*game_current_base)->faction, 1, -1);
        minerals = (*game_current_base)->minerals;
        total = game_facilities[fac].cost * mult;
    }
    if (total == 0) goto done;
    int surplus = (*game_current_base)->surplus[RESOURCE_MINERAL];
    int filled = total < minerals ? total : minerals, count = total < minerals ? minerals : total;
    int w = r.right - r.left, h = r.bottom - r.top;
    int cols, rows;
    basewin_box_grid(count, mult, w, h, &cols, &rows);
    int cell_w = w / cols, cell_h = h / rows;
    int x0 = (w - cell_w * cols) / 2 + r.left, y0 = (h - cell_h * rows) / 2 + r.top;
    struct ui_rect first = {x0, y0, x0 + cell_w - 1, y0 + cell_h - 1};
    if (cell_h >= 8) first.left++, first.top++;
    struct ui_rect cell = first;
    int i = 0;
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            int done = minerals >= total;
            if (i < filled) {
                if (cell_h < 8) game_graphic_win_fill_rect(main_win(), &cell.left, COLOR_MINERAL_FULL);
                else buffer_tile_2(mb, &bw->sprite_b[1], cell.left, cell.top, cell.left, cell.top, cell.right - cell.left, cell.bottom - cell.top);
            } else if (cell_h < 8) {
                game_graphic_win_fill_rect(main_win(), &cell.left, done ? COLOR_MINERAL_EMPTY : COLOR_MINERAL_DONE);
            } else {
                buffer_tile_2(mb, done ? &bw->sprite_e : &bw->sprite_b[0], cell.left, cell.top, cell.left, cell.top,
                              cell.right - cell.left, cell.bottom - cell.top);
            }
            if (!done) {
                if (surplus < 0) {
                    if (i >= filled + surplus && i < filled) buffer_box_rect(mb, &cell.left, COLOR_MINERAL_LOSS, COLOR_MINERAL_LOSS);
                } else if (surplus > 0) {
                    if (i + 1 <= filled + surplus && i + 1 > filled) buffer_box_rect(mb, &cell.left, COLOR_MINERAL_GAIN, COLOR_MINERAL_GAIN);
                }
            }
            cell.left += cell_w, cell.right += cell_w;
            if (++i > count) break;
        }
        first.top += cell_h, first.bottom += cell_h;
        cell = first;
        if (i > count) break;
    }
    int built = fac >= 0 && ((fac < FAC_LISTED && game_has_facility(&game_bases[*game_current_base_id], fac)) ||
                             (fac >= FAC_COUNT && game_secret_projects[fac - FAC_COUNT] == *game_current_base_id));
    if (built) {
        label_text(L_ALREADY_BUILT);
        colors_at(mb, COLORS_BUILT);
        buffer_write_cent_l_2(mb, &bold, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
        goto done;
    }
    game_str_buffer[0] = 0;
    if ((*game_current_base)->surplus[RESOURCE_MINERAL] > 0) {
        label_upper(L_TURNS_LEFT);
        cat(str_at(STR_SPACE));
        cat(str_at(STR_SPACE_2));
        int turns = 0;
        if (total > minerals) {
            int need = total - minerals, s = (*game_current_base)->surplus[RESOURCE_MINERAL];
            int div = s < 1 ? 1 : s > 99999 ? 99999 : s;
            turns = (s + need - 1) / div;
            if (turns < 0) turns = 0;
            else if (turns > 999999) turns = 999999;
        }
        char number[16];
        snprintf(number, sizeof number, "%d", turns);
        cat(number);
    } else {
        label_text(L_STALLED);
    }
    r.top = r.bottom;
    r.bottom += 2 * font.height;
    colors_at(mb, COLORS_LABEL);
    buffer_write_cent_l_2(mb, &font, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
done:
    win_done(main_win(), flag, place);
    buffer_set_clip(&bw->buf, &saved.left);
    sprite_close(&blank);
    font_dtor(&bold);
    font_dtor(&font);
}

enum {
    DRAW_SCALE = 0x696d18, DRAW_SCALE_DIV = 0x696d1c,  // the scale the unit pictures are drawn at
    ICON_FREE = 0x75af10, ICON_DRONE = 0x75af3c, ICON_MINERAL = 0x75b52c,  // the icons below a supported unit (Sprites)
    ICON_CONVOY_BASE = 0x75b47c, ICON_CONVOY = 0x75b4a8,  // a supply convoy's: 0xb0 apart by the resource it carries
    VEH_TOTAL = 0x9a64c8,      // how many units there are
};
enum { L_SUPPORT = 0x100, SPOT_SUPPORT = 7, SE_SUPPORT_AT = 2, SE_POLICE_AT = 5 };

void basewin_support_grid(int count, int area_w, int unit_w, int *cols, int *rows) {
    int c = (area_w - 12) / unit_w;
    c = c < 1 ? 1 : c > 3 ? 3 : c;
    int r = (c + count - 1) / c;
    r = r < 1 ? 1 : r > 3 ? 3 : r;
    *cols = c, *rows = r;
}

static void set_draw_scale(void) {
    int num = word(ICON_SCALE);
    *(int32_t *)game_at(DRAW_SCALE) = num > 0 ? num : 10;
    *(int32_t *)game_at(DRAW_SCALE_DIV) = num > 0 ? word(ICON_SCALE_DIV) : 16;
}
static int scaled(int n, int fallback) { return word(ICON_SCALE) > 0 ? word(ICON_SCALE) * n / word(ICON_SCALE_DIV) : fallback; }
static void icon(struct game_buffer *mb, uint32_t sprite, int x, int y) {
    struct game_sprite *s = game_at(sprite);
    sprite_draw_3(s, mb, s->key, x, y);
}
// The drones a unit away from home makes: the faction's police rating (2 more with a Brood Pit at the base) at -5 or less doubles it.
static int pacifism_drones(int faction) {
    int pit = game_has_facility(&game_bases[*game_current_base_id], FAC_BROOD_PIT);
    return (game_factions[faction].se_pending[SE_POLICE_AT] + pit * 2 <= -5) + 1;
}
// A supply convoy at work on a square of a base of a faction (bit 0 of the square's bits, an owner below 8) shows one icon;
// elsewhere, as many as the resources it brings in.
static int convoy_at_base(const struct veh *v) {
    const struct map_tile *t = &(*game_map)[v->y * *game_map_half_width + v->x / 2];
    int owner = t->owner_site & 0xf;
    return (t->bits & 1) && owner < 8;
}

// The units the base supports, on the main screen's panel: up to three columns and three rows of unit pictures (the second Scroll
// set up beside them, at the main window, when there are more), each with a row of icons for what it costs (minerals, drones from
// being away, a convoy's cargo) and a hit rectangle of kind 7 in the window's first Spot list. The icons are spaced by the step
// worked out for the unit; the first ones are placed with the step left from the unit before (the original's first unit uses an
// unset word there; here it starts at 0).
static void UI_THIS basewin_draw_supported(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    struct game_buffer *mb = main_buffer();
    struct ui_rect *panel = &bw->rects[BW_RECT_SUPPORT_TAB];
    struct ui_rect clip_to = *panel, saved;
    memcpy(&saved, mb->clip, sizeof saved);
    buffer_set_clip(mb, &clip_to.left);
    buffer_box_sprite(mb, &panel->left, game_at(FRAME_PANEL));
    font_init(&font, *game_font_face, 0xa, 1);
    spot_kill_type(&bw->spot_a, SPOT_SUPPORT);
    struct ui_rect r = bw->rects[BW_RECT_SUPPORT_1];
    buffer_box_sprite(mb, &r.left, game_at(FRAME_HEADING));
    shrink(&r, 3);
    buffer_set_font(mb, &bw->font, NULL, NULL, NULL);
    colors_at(mb, COLORS_HEADING);
    label_upper(L_SUPPORT);
    buffer_write_cent_l_7(mb, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    buffer_set_font(mb, &font, NULL, NULL, NULL);
    r = bw->rects[BW_RECT_SUPPORT_2];
    buffer_box_sprite(mb, &r.left, game_at(FRAME_INNER));
    shrink(&r, 3);
    int faction = (*game_current_base)->faction;
    set_draw_scale();
    int unit_w = scaled(100, 0x3e), unit_h = scaled(75, 0x2e), icon_w = scaled(22, 0xd), icon_h = scaled(22, 0xd);
    int count = 0;
    for (int i = 0; i < word(VEH_TOTAL); i++)
        if (game_vehs[i].faction == (*game_current_base)->faction && game_vehs[i].home_base == *game_current_base_id) count++;
    int cols, rows;
    basewin_support_grid(count, r.right - r.left, unit_w, &cols, &rows);
    int shown = count < cols ? count : cols;
    int x_off;
    struct game_scroll *bar = scroll(bw, 2);
    if (count > rows * cols) {
        x_off = (r.right - shown * unit_w - r.left - 12) / 2;
        struct ui_rect place = {r.right - 12, r.top, r.right, r.bottom};
        game_scroll_look_basewin();
        game_scroll_init_rect(bar, &place.left, main_win(), 2, 0);
        scroll_set_range(bar, 0, rows - 1);
        scroll_set_pos(bar, bw->support_scroll);
        bar->paging = (cols - 1) * rows;
        vshow(bar, 0);
        game_scroll_look_default();
        bw->words_40b18[2] = 1;
    } else {
        x_off = (r.right - shown * unit_w - r.left) / 2;
        scroll_close(bar);
        bw->words_40b18[2] = 0;
    }
    int y = (r.bottom - rows * unit_h - r.top) / 2 + r.top;
    int x0 = x_off + r.left, x = x0;
    int n = 0, row = 0, idx = -1, step = 0;
    for (int i = 0; i < word(VEH_TOTAL); i++) {
        struct veh *v = &game_vehs[i];
        if (v->faction != (*game_current_base)->faction || v->home_base != *game_current_base_id) continue;
        idx++;
        if (bw->words_40b18[2] &&
            (idx < bw->support_scroll * cols || idx >= (bw->support_scroll + rows) * cols)) continue;
        game_veh_draw(mb, i, x, y, -6, 0x48, 0);
        set_draw_scale();
        int iy = y - icon_h + unit_h;
        int icons = 0, minerals = 0, yield = 0;
        if (v->state & VEH_STATE_SUPPORTED) {
            if (game_has_abil(v->proto, ABILITY_CLEAN_REACTOR)) minerals = icons = 0;
            else minerals = icons = (game_factions[faction].se_pending[SE_SUPPORT_AT] <= -4) + 1;
        }
        if (v->state & (VEH_STATE_PACIFISM_DRONE | VEH_STATE_PACIFISM_FREE)) icons += pacifism_drones(faction);
        int convoy = game_protos[v->proto].plan == PLAN_SUPPLY && v->order == ORDER_CONVOY;
        if (convoy) {
            if (convoy_at_base(v)) icons++;
            else icons += yield = resource_yield(v->order_auto_type, faction, *game_current_base_id, v->x, v->y);
        }
        if (icons) {
            int ix = x;
            if (v->state & VEH_STATE_PACIFISM_FREE) {
                icon(mb, ICON_FREE, ix, iy);
                ix += step;
            } else if (v->state & VEH_STATE_PACIFISM_DRONE) {
                for (int k = 0; k < pacifism_drones(faction); k++) {
                    icon(mb, ICON_DRONE, ix, iy);
                    ix += step;
                }
            }
            step = basewin_citizen_step(icons, unit_w, icon_w);
            for (int k = 0; k < minerals; k++) {
                icon(mb, ICON_MINERAL, ix, iy);
                ix += step;
            }
            if (convoy) {
                uint32_t kind = 0xb0 * (uint32_t)v->order_auto_type;
                if (convoy_at_base(v)) {
                    icon(mb, ICON_CONVOY_BASE + kind, ix, iy);
                } else {
                    for (int k = 0; k < yield; k++) {
                        icon(mb, ICON_CONVOY + kind, ix, iy);
                        ix += step;
                    }
                }
            }
        }
        spot_add(&bw->spot_a, i, SPOT_SUPPORT, x, y, unit_w, unit_h);
        x += unit_w;
        if (++n % cols == 0) {
            x = x0;
            y += unit_h;
            if (++row >= rows) break;
        }
    }
    *(int32_t *)game_at(DRAW_SCALE) = 1;
    *(int32_t *)game_at(DRAW_SCALE_DIV) = 1;
    win_done(main_win(), flag, panel);
    buffer_set_clip(mb, &saved.left);
    font_dtor(&font);
}

enum {
    FACES_ROW_SIZE = 0x776438, FACES_ROW_H = 0x77643c,  // a psych row's face size and height (each less one)
    FACES_ALIEN = 0x75b180,    // the progenitors' faces: talent, worker, drone, superdrone (0x2c apart)
    FACES_ALIEN_SPECIALIST = 0x75b710,
    FACES_TALENT = 0x776420, FACES_WORKER = 0x77644c,  // the faces' looks, 0xb0 apart (three of each, chosen at random)
    FACES_SPECIALIST = 0x779b78,
    COLORS_PSYCH = 0x8c6d24,
};
enum { L_PSYCH_ASSIMILATED = 0xf28, L_PSYCH_STAPLED = 0xf2c, L_PSYCH_BASE = 0x508, L_PSYCH_FACILITIES = 0x50c, L_PSYCH_EXPAND = 0x510,
       L_PSYCH_POLICE = 0x145, L_PSYCH_NERVE = 0x51c, PSYCH_ROWS = 5 };

static struct game_buffer *buffer_of(struct game_basewin *bw) { return bw ? &bw->buf : NULL; }
static void face(struct game_buffer *b, struct game_sprite *s, int x, int y) { sprite_draw_3(s, b, s->key, x, y); }
static int specialist_type(int k) {
    if (k >= 16) return game_best_specialist();
    return (int)(((*game_current_base)->specialist_types[k >> 3] >> ((k & 7) * 4)) & 0xf);
}

// A row of the psych panel: the base's citizens as faces from (x, y), `size` wide each and spread over `w` (as draw_pop spreads
// them): the talents, the content workers, the drones (the last `superdrones` of them as superdrones), then the specialists.
// Human-like faces take one of three looks at random (seeded from the clock); progenitors' faces have one look.
static void UI_THIS basewin_psych_row(struct game_basewin *bw, int x, int y, int w, int size, int talents, int drones,
                                      int superdrones) {
    uint32_t random = 0;
    int step = basewin_citizen_step((*game_current_base)->pop_size, w, size);
    random = game_time_get_time();
    int alien = *game_expansion && (game_faction_defs[(*game_current_base)->faction].rule_flags & RULE_ALIEN_FLAG);
    for (int k = 0; k < talents; k++, x += step)
        face(buffer_of(bw), alien ? sprite_at(FACES_ALIEN, 0) : game_at(FACES_TALENT + 0xb0 * (uint32_t)rand_range(&random, 0, 2)), x, y);
    for (int k = 0; k < (*game_current_base)->pop_size - (*game_current_base)->specialist_total - talents - drones; k++, x += step)
        face(buffer_of(bw), alien ? sprite_at(FACES_ALIEN, 1) : game_at(FACES_WORKER + 0xb0 * (uint32_t)rand_range(&random, 0, 2)), x, y);
    int plain = drones - superdrones;
    for (int k = 0; k < drones; k++, x += step) {
        int kind = (k >= plain) + 2;
        face(buffer_of(bw), alien ? sprite_at(FACES_ALIEN, kind) : sprite_at(FACES_TALENT, kind + 4 * rand_range(&random, 0, 2)), x, y);
    }
    for (int k = 0; k < (*game_current_base)->specialist_total; k++, x += step)
        face(buffer_of(bw), sprite_at(alien ? FACES_ALIEN_SPECIALIST : FACES_SPECIALIST, specialist_type(k)), x, y);
}

// The PSYCH tab, in the resource panel's place (draw_farm calls it): up to five rows (base, facilities, expansion, police and
// nerve stapling; each label on the right, for police whether the rating is low), each with the citizens as they stand after
// that step (psych_row). A row the same as the one before it is left out and the next different one drawn in its place, the
// places still counting five (the original's quirk). Nothing is put on screen here: the caller does.
static void UI_THIS basewin_draw_psych(struct game_basewin *bw) {
    struct font font;
    font_ctor(&font);
    struct game_buffer *buf = &bw->buf;
    struct ui_rect *res = &bw->rects[BW_RECT_RES_WINDOW];
    struct ui_rect saved;
    memcpy(&saved, buf->clip, sizeof saved);
    buffer_set_clip(buf, &res->left);
    graphic_win_fill(&bw->win, 0);
    font_init(&font, *game_font_face, 0xc, 1);
    int faction = (*game_current_base)->faction;
    int left = res->left, right = res->right, w = res->right - res->left;
    int row_h = word(FACES_ROW_H) + 1;
    buffer_set_font(buf, &font, NULL, NULL, NULL);
    *(int32_t *)game_at(ICON_SCALE) = 0x1e;
    *(int32_t *)game_at(ICON_SCALE_DIV) = 0x26;
    int text_dy = row_h / 2 - font.height / 2;
    int y = res->top + 2;
    int i = 0;
    for (int n = PSYCH_ROWS; n > 0; n--, y += row_h, i++) {
        if (i != 0) {
            if (i >= PSYCH_ROWS) continue;
            while (game_psych_talents[i] == game_psych_talents[i - 1] && game_psych_drones[i] == game_psych_drones[i - 1] &&
                   game_psych_superdrones[i] == game_psych_superdrones[i - 1])
                if (++i >= PSYCH_ROWS) break;
        }
        if (i >= PSYCH_ROWS) continue;
        int lw = w / 2 - 4;
        int x = right - lw - 2;
        game_str_buffer[0] = 0;
        struct base *base = *game_current_base;
        switch (i) {
        case 0:
            if (base->assimilation_turns > 0 && base->faction_former != base->faction) cat(lab(L_PSYCH_ASSIMILATED));
            else if (base->nerve_staple_turns) cat(lab(L_PSYCH_STAPLED));
            else cat(lab(L_PSYCH_BASE));
            break;
        case 1: cat(lab(L_PSYCH_FACILITIES)); break;
        case 2: cat(lab(L_PSYCH_EXPAND)); break;
        case 3: {
            int pit = game_has_facility(&game_bases[*game_current_base_id], FAC_BROOD_PIT);
            cat_label_index(L_PSYCH_POLICE + (game_factions[faction].se_pending[SE_POLICE_AT] + pit * 2 <= -2));
            break;
        }
        default: cat(lab(L_PSYCH_NERVE)); break;
        }
        colors_at(buf, COLORS_PSYCH);
        buffer_write_cent_l_5(buf, game_str_buffer, x, text_dy + y - 2, lw, (int)strlen(game_str_buffer));
        basewin_psych_row(bw, left + 2, y, lw, word(FACES_ROW_SIZE) + 1, game_psych_talents[i], game_psych_drones[i],
                          game_psych_superdrones[i]);
    }
    *(int32_t *)game_at(ICON_SCALE) = -1;
    *(int32_t *)game_at(ICON_SCALE_DIV) = -1;
    buffer_set_clip(buf, &saved.left);
    font_dtor(&font);
}

enum {
    FRAME_FARM = 0x78d780, COLOR_FARM_BACK = 0x41, SPOT_FARM = 0, MAP_WIN_MAIN = 0x7d4060, RADIUS_DX = 0x66a1a0, RADIUS_DY = 0x66a1f4,
    FARM_POLY = 0x7d3c08, FARM_SHADE_TABLE = 0x6f0f7c, FARM_NEIGHBOUR_TEXTURE = 0x787fb8, YIELD_ICONS = 0x7a72a0, NO_YIELD_ICON = 0x78a520,
    TERRAIN_SHADE = 0x7f1dcc, TERRAIN_POLY_FLAGS = 0x4010621, FARM_SQUARES = 21,
    COLORS_EVENT_NUTRIENTS = 0x8c6cc4, COLORS_EVENT_MINERALS = 0x8c6cd4, COLORS_EVENT_ENERGY = 0x8c6cb4, L_EVENT_SQUARE = 0x2f6,
    L_EVENT_SQUARE_LESS = 0x2f7, STR_EVENT_SEP = 0x682e94,
};

enum { RENDER_HEIGHT_UNIT = 0x1dd6c, RENDER_FLAGS = 0x1dd70, RENDER_LEVEL = 0x1dd98, RENDER_X = 0x1dd9c, RENDER_Y = 0x1dda0 };

// The resource panel's third tab (0x408eb0; Thinker's draw_support): the whole map drawn by the window's map view at the largest of
// its zoom levels 2, 1, 0 (900, 850, ... down to 50 sixteenths, and half that in height, or the icon scale when it is set) at which
// half the map fits the view across and half its height fits it down, centred on the base, and copied into the middle of the
// panel. The map view is a MapWin reached through its virtual base (the offset in its table's second word).
static void UI_THIS basewin_draw_view(struct game_basewin *bw) {
    struct game_buffer *buf = &bw->buf;
    struct ui_rect *res = &bw->rects[BW_RECT_RES_WINDOW], saved;
    memcpy(&saved, buf->clip, sizeof saved);
    buffer_set_clip(buf, &res->left);
    game_graphic_win_fill_rect(&bw->win, &res->left, 0);
    struct ui_rect r = *res;
    uint8_t *render = bw->render;
    game_map_win_init_2(render, 2, 0);
    *(int32_t *)(render + RENDER_HEIGHT_UNIT) >>= 1;
    int32_t off = (*(int32_t **)render)[1];
    struct game_win *view = (struct game_win *)(render + off);
    struct game_buffer *vbuf = (struct game_buffer *)(render + off + 0x444);
    int h = -vbuf->neg_height, w = vbuf->width;
    *(int32_t *)(render + RENDER_FLAGS) = 0x200402;
    int half_w = *game_map_width / 2, level = 2, across = 900, down = 450;
    for (;;) {
        int num = word(ICON_SCALE);
        int v = num > 0 ? num * 50 / word(ICON_SCALE_DIV) : across / 16;
        if (half_w * v <= w) {
            int v2 = num > 0 ? num * 25 / word(ICON_SCALE_DIV) : down / 16;
            if (*game_map_height / 2 * v2 <= h) break;
        }
        level--, across -= 50, down -= 25;
        if (across <= 50) break;
    }
    *(int32_t *)(render + RENDER_LEVEL) = level;
    *(int32_t *)(render + RENDER_X) = (*game_current_base)->x;
    *(int32_t *)(render + RENDER_Y) = (*game_current_base)->y;
    vredraw(view);
    int x = (r.right - r.left) / 2 - w / 2 + r.left, y = (r.bottom - r.top) / 2 - h / 2 + r.top;
    buffer_copy_full(vbuf, buf, 0, 0, x, y, w, h);
    graphic_win_soft_update_3(&bw->win, &res->left);
    buffer_set_clip(buf, &saved.left);
}

// A square of the radius, when it is on the map: its map place, and its index in the radius table (game_radius_x/y; 0 when not
// found, as in the original).
static int farm_square(int i, int *x, int *y, int *j) {
    struct base *b = *game_current_base;
    int dx = ((int32_t *)game_at(RADIUS_DX))[i], dy = ((int32_t *)game_at(RADIUS_DY))[i];
    *x = b->x + dx;
    if (!(*game_map_flat & 1)) {
        if (*x < 0) *x += *game_map_width;
        else if (*x >= *game_map_width) *x -= *game_map_width;
    }
    *y = b->y + dy;
    if (*y < 0 || *y >= *game_map_height || *x < 0 || *x >= *game_map_width) return 0;
    for (*j = 0; *j < FARM_SQUARES; ++*j)
        if (game_radius_x[*j] == dx && game_radius_y[*j] == dy) break;
    if (*j == FARM_SQUARES) *j = 0;
    return 1;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int farm_scaled(int w) {
    int num = word(ICON_SCALE);
    return num > 0 ? w * num / word(ICON_SCALE_DIV) : w * 17 / 16;
}

static int lift(void *map, int x, int y) {
    int s = 0;
    for (int k = 4; k >= 1; k--) s += game_map_win_corner_offset(map, x, y, k);
    return s >> 2;
}

// The resource panel (draw_farm, the game's pfncDrawCityMap): its frame, then by the tab (or `flag` when above 1: 2 the PSYCH tab,
// 3 the third) the psych rows, the third tab's map view (basewin_draw_view) or the map of the base's squares: the 21
// squares' terrain drawn as the main map draws it at a fixed scale (another territory shaded, a square another base works fogged,
// the base itself or a hostile unit drawn on its square), then the worked squares' yields as rows of icons over them (the
// yield a terraforming would lose drawn grey behind, or a mark for none), and the base's event in the top right corner in its
// resource's colours. Then put on screen (with `flag`, at once) and the clip put back.
static void UI_THIS basewin_draw_farm(struct game_basewin *bw, int flag) {
    struct ui_rect *res = &bw->rects[BW_RECT_RES_WINDOW];
    struct game_buffer *buf = &bw->buf;
    struct ui_rect r = *res, saved;
    memcpy(&saved, buf->clip, sizeof saved);
    buffer_set_clip(buf, &r.left);
    buffer_box_sprite(buf, &res->left, game_at(FRAME_FARM));
    r.left++, r.top++, r.right--, r.bottom--;
    game_graphic_win_fill_rect(&bw->win, &r.left, COLOR_FARM_BACK);
    spot_kill_type(&bw->spot_b, SPOT_FARM);
    spot_add(&bw->spot_b, 0, SPOT_FARM, res->left, res->top, res->right - res->left, res->bottom - res->top);
    int view = flag > 1 ? flag - 1 : bw->res_tab;
    if (view == 1) {
        basewin_draw_psych(bw);
    } else if (view == 2) {
        basewin_draw_view(bw);
    } else {
        int hw = basewin_farm_half(word(ICON_SCALE), word(ICON_SCALE_DIV));
        int cx = (res->right - res->left) / 2 - 2 * hw + res->left, cy = 3 * hw + res->top + 4;
        void *map = game_at(MAP_WIN_MAIN);
        int32_t *flags = game_base_square_flags;
        game_map_win_clear_terrain(map);
        *(int32_t *)game_at(TERRAIN_SHADE) = 0;
        *(int32_t *)game_at(ICON_SCALE) = 1;
        *(int32_t *)game_at(ICON_SCALE_DIV) = 1;
        for (int i = 0; i < FARM_SQUARES; i++) {  // the terrain
            int x, y, j;
            if (!farm_square(i, &x, &y, &j) || (flags[j] & SQUARE_UNSEEN)) continue;
            int px = ((int32_t *)game_at(RADIUS_DX))[i] * 2 * hw + cx, py = ((int32_t *)game_at(RADIUS_DY))[i] * hw + cy;
            game_terrain_poly(buf, 0, 0, (*game_current_base)->faction, j, TERRAIN_POLY_FLAGS, x, y, px, py);
            if (flags[j] & SQUARE_FOREIGN) buffer_polygon_dest(buf, game_at(FARM_POLY), 4, game_at(FARM_SHADE_TABLE));
            if ((flags[j] & SQUARE_BASE) || j == 0) {
                int base = base_at(x, y);
                if (base >= 0) game_base_draw(buf, base, px, py - hw, 0, 0);
            } else if (flags[j] & SQUARE_HOSTILE) {
                int veh = game_veh_at(x, y);
                if (veh >= 0) game_veh_draw(buf, veh, px, py - hw, 0, 0, 0);
            } else if (flags[j] & SQUARE_NEIGHBOUR) {
                buffer_polygon_dest(buf, game_at(FARM_POLY), 4, game_at(FARM_SHADE_TABLE));
                texture_draw_trans_3(game_at(FARM_NEIGHBOUR_TEXTURE), buf, game_at(FARM_POLY), 0);
            }
        }
        game_map_win_clear_terrain(map);
        *(int32_t *)game_at(TERRAIN_SHADE) <<= 2;
        *(int32_t *)game_at(ICON_SCALE) = 1;
        *(int32_t *)game_at(ICON_SCALE_DIV) = 1;
        *(int32_t *)game_at(DRAW_SCALE) = 1;
        *(int32_t *)game_at(DRAW_SCALE_DIV) = 1;
        struct game_sprite *icons = game_at(YIELD_ICONS), *none_icon = game_at(NO_YIELD_ICON);
        for (int i = 0; i < FARM_SQUARES; i++) {  // the yields of the worked squares
            int x, y, j;
            if (!farm_square(i, &x, &y, &j) || (flags[j] & SQUARE_UNSEEN) || !((*game_current_base)->worked_tiles & (1u << j)))
                continue;
            int px = ((int32_t *)game_at(RADIUS_DX))[i] * 2 * hw + cx;
            int up = lift(map, x, y);
            struct base *b = *game_current_base;
            int down = lift(map, b->x, b->y);
            int top = ((int32_t *)game_at(RADIUS_DY))[i] * hw - up + down + cy;
            int yield[4], lost[4], sum = 0;
            for (int k = 0; k < 4; k++) {
                *game_terraform_reduce = 0;
                yield[k] = resource_yield(k, (*game_current_base)->faction, *game_current_base_id, x, y);
                sum += yield[k];
                lost[k] = *game_terraform_reduce;
            }
            int none = sum == 0, total = 0;
            if (none) total = farm_scaled(none_icon->full_w);
            else
                for (int k = 0; k < 4; k++)
                    if (yield[k]) total += farm_scaled(icons[k * 8 + clampi(yield[k] - 1, 0, 7)].width);
            int x0 = 4 * hw / 2 - total / 2 + px;
            int num2 = word(ICON_SCALE);
            int y0 = top - ((num2 > 0 ? 40 * num2 / word(ICON_SCALE_DIV) : 0x2a) >> 1) + hw;
            for (int k = 0; k < 4; k++) {
                if (!yield[k]) continue;
                int n = clampi(yield[k] - 1, 0, 7), e = clampi(lost[k] + n, 0, 7);
                struct game_sprite *s = &icons[k * 8 + n], *g = &icons[k * 8 + e];
                if (n != e) {
                    sprite_draw_mono(g, buf, g->key, x0, y0, 0, 1, 1);
                    sprite_draw_2(s, buf, s->key, x0 + (e - n) / 2, y0, 1, 1);
                } else {
                    sprite_draw_2(s, buf, s->key, x0, y0, 1, 1);
                }
                x0 += g->width;
            }
            if (none) sprite_draw_3(none_icon, buf, none_icon->key, x0, y0);
        }
        buffer_set_font(buf, game_find_font(0xc, 1), NULL, NULL, NULL);
        int tx = res->right - 2, ty = res->top + 2;
        *game_str_buffer = 0;
        static const struct { uint32_t bit; int label, square; uint32_t colors; } events[] = {
            {BASE_EVENT_BUMPER, 0x2f8, L_EVENT_SQUARE, COLORS_EVENT_NUTRIENTS},
            {BASE_EVENT_FAMINE, 0x2f9, L_EVENT_SQUARE_LESS, COLORS_EVENT_NUTRIENTS},
            {BASE_EVENT_INDUSTRY, 0x2fa, L_EVENT_SQUARE, COLORS_EVENT_MINERALS},
            {BASE_EVENT_BUST, 0x2fb, L_EVENT_SQUARE_LESS, COLORS_EVENT_MINERALS},
            {BASE_EVENT_HEAT_WAVE, 0x2fc, L_EVENT_SQUARE, COLORS_EVENT_ENERGY},
            {BASE_EVENT_CLOUD_COVER, 0x2fd, L_EVENT_SQUARE_LESS, COLORS_EVENT_ENERGY},
            {0, 0x2fe, L_EVENT_SQUARE_LESS, COLORS_EVENT_ENERGY},  // a dust cloud
        };
        uint32_t event = (*game_current_base)->event;
        for (int k = 0; k < 7; k++) {
            if (k < 6 ? !(event & events[k].bit) : *game_dust_cloud <= 0) continue;
            strcat(game_str_buffer, game_label(events[k].label));
            strcat(game_str_buffer, text(STR_EVENT_SEP));
            strcat(game_str_buffer, game_label(events[k].square));
            colors_at(buf, events[k].colors);
            break;
        }
        buffer_write_right_l_5(buf, game_str_buffer, tx, ty, (int)strlen(game_str_buffer));
    }
    *(int32_t *)game_at(DRAW_SCALE) = 1;
    *(int32_t *)game_at(DRAW_SCALE_DIV) = 1;
    *(int32_t *)game_at(ICON_SCALE) = -1;
    *(int32_t *)game_at(ICON_SCALE_DIV) = -1;
    if (flag) graphic_win_update_2(&bw->win, &res->left, 0);
    else graphic_win_soft_update_3(&bw->win, &res->left);
    buffer_set_clip(buf, &saved.left);
}

// ---- The production queue ----------------------------------------------------------------------------------------------------

enum { QUEUE_SLOTS = 9, QUEUE_STOCKPILE = -0x45, FAC_SPECIAL_FIRST = 0x41, FAC_SPECIAL_LAST = 0x44 };

// The queue's lines below `k` moved up one, from k to 8 (the tenth word is kept, so the ninth gets it).
static void queue_pull(struct base *b, int k) {
    for (int m = k; m < QUEUE_SLOTS; m++) b->queue[m] = b->queue[m + 1];
}
static int at_least_one(int n) { return n > 1 ? n : 1; }

// Puts `item` (a prototype, or a facility as a negative number) on the queue's marked line (words_40b18[5]; line 0 is what the
// base builds, 9 is past the queue): nothing when it is there already. A facility (other than the four special projects
// 0x41..0x44) already queued elsewhere is taken out first (the mark following it up). With `insert` the lines from the mark down
// move down to make room (the queue grows, at most to 9) and the mark goes past the queue's end; else the line is replaced (the
// queue grows when the mark was past its end). Then each Stockpile Energy line before the last is taken out (the queue drawn
// again each time) and the production panel is drawn again for each line looked at; at the end the queue is drawn.
static void UI_THIS basewin_add_queue(struct game_basewin *bw, int item, int insert) {
    int k = bw->words_40b18[5];
    if (k == 0 || k == QUEUE_SLOTS) return;
    struct base *b = *game_current_base;
    if (!insert && b->queue[k] == item && k <= b->queue_size) return;
    if (item < 0 && !(-item >= FAC_SPECIAL_FIRST && -item <= FAC_SPECIAL_LAST)) {
        int j = 1;
        while (j < QUEUE_SLOTS && b->queue[j] != item) j++;
        if (j < QUEUE_SLOTS) {
            if (k > j) bw->words_40b18[5] = --k;
            b->queue_size--;
            for (int m = j; m < 8; m++) b->queue[m] = b->queue[m + 1];
        }
    }
    if (insert) {
        for (int m = QUEUE_SLOTS; m > bw->words_40b18[5]; m--) b->queue[m] = b->queue[m - 1];
        if (b->queue_size < QUEUE_SLOTS) b->queue_size++;
    }
    b->queue[bw->words_40b18[5]] = item;
    if (bw->words_40b18[5] > b->queue_size) b->queue_size++;
    if (insert) {
        bw->words_40b18[6] = 0;
        bw->words_40b18[5] = b->queue_size + 1;
    }
    for (int i = 0; i < (*game_current_base)->queue_size + 1; i++) {
        b = *game_current_base;
        if (b->queue[i] == QUEUE_STOCKPILE && i < b->queue_size) {
            queue_pull(b, i);
            b->queue_size--;
            if (bw->words_40b18[5] > b->queue_size) bw->words_40b18[5] = at_least_one(b->queue_size);
            basewin_draw_queue(bw, 1);
        }
        basewin_draw_production(bw, 1);
    }
    basewin_draw_queue(bw, 1);
}

// Takes line `k` out of the queue (the lines below moving up) and keeps the mark within it; for a line past the queue's end only
// the mark moves up one (to 1 at least) and nothing is drawn.
// The queue is drawn by its game address, so that uirec.c's recorder sees the call (nothing in the game calls this).
static void UI_THIS basewin_delete_queue(struct game_basewin *bw, int k) {
    struct base *b = *game_current_base;
    if (k > b->queue_size) {
        bw->words_40b18[5] = at_least_one(bw->words_40b18[5] - 1);
        return;
    }
    queue_pull(b, k);
    b->queue_size--;
    if (bw->words_40b18[5] > b->queue_size) bw->words_40b18[5] = at_least_one(b->queue_size);
    ((void(UI_THIS *)(void *, int))game_at(0x415080))(bw, 1);
}

// ---- Hurry --------------------------------------------------------------------

// The popup the original keeps on its stack, taken down as it inlines it (see engine/production.c).
enum { POP_SIZE = 0x5394, POP_DIALOGS = 0x21d0, POP_FLAGS = 0x2f68 };
static void pop_end(uint8_t *pop) {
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

// The base's numbers worked out again; in a network game, when that changed the squares it works, the base is locked and let go
// at once (which tells the other players).
static void recompute(struct game_basewin *bw) {
    int id = bw->base_id;
    uint32_t worked = game_bases[id].worked_tiles;
    set_base(id);
    base_compute(0);
    if (*game_net_multiplayer && !*game_control_turn && worked != game_bases[id].worked_tiles &&
        !game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1))
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
}

enum {
    STR_HURRY = 0x682bf0, STR_HURRY_PROTO = 0x682bf8, STR_HURRY_ITEMS = 0x682c04, STR_HURRIED = 0x682c14,
    STR_HURRY_PARTIAL = 0x682c20, STR_HURRY_LOG = 0x682c30, PROJECT_FIRST = 0x46, FAC_HURRY_PROTO = 0x41,
    BASE_STATE_PRODUCTION_NEW = 0x2, BASE_STATE_HURRIED = 0x40000000, STATE_SCENARIO_EDIT = 0x800, STATE_ANY_BASE = 0x80,
    RETOOL_EXEMPTION = 0x949830, VOICE_OF_PLANET = 0x9a6590, POP_EXEC_CALLBACK = 0x539920, SOUND_HURRY = 0xf,
};

static void finish(uint8_t *pop, int locked) {
    if (locked) game_net_unlock_base(game_net_daemon, *game_current_base_id);
    pop_end(pop);
}

// The HURRY button: the price of finishing what the base builds, asked of the player (or the part of it they choose to pay).
static void UI_THIS basewin_hurry(struct game_basewin *bw) {
    uint8_t pop[POP_SIZE];
    game_popup_ctor(pop);
    recompute(bw);
    struct base *b = &game_bases[bw->base_id];
    if (b->faction != *game_current_faction && !(*game_state & STATE_ANY_BASE)) {
        pop_end(pop);
        return;
    }
    b = *game_current_base;
    int item = b->queue[0], faction = b->faction;
    int rows = item >= 0 ? game_veh_cost(item, *game_current_base_id, 0) : game_facilities[-item].cost;
    int cost = cost_factor(b->faction, 1, -1) * rows;
    int minerals = b->minerals, left = cost - minerals;
    int price = item >= 0 ? left * left / 20 + 2 * left : 2 * left;
    if (-item >= PROJECT_FIRST) {
        minerals = b->minerals;
        price *= 2;
        if (minerals < cost_factor(b->faction, 1, -1) * 4) price *= 2;
    }
    if (minerals < word(RETOOL_EXEMPTION)) price *= 2;
    if (word(VOICE_OF_PLANET) >= 0) price *= 2;
    int rate = game_faction_defs[faction].rule_hurry;
    if (rate != 100) price = rate * price / 100;
    if (price <= 0) {
        pop_end(pop);
        return;
    }
    b = *game_current_base;
    game_parse_says(0, b->name, -1, -1);
    char *name = b->queue[0] >= 0 ? game_protos[item].name : game_strings_get(game_strings, game_facilities[-item].name);
    game_parse_says(1, name, -1, -1);
    game_parse_num(0, price);
    struct faction_data *f = &game_factions[faction];
    game_parse_num(1, f->energy_credits - f->hurry_cost_total);
    game_popup_start(pop, game_pop_file, text(STR_HURRY), -1, 0, 0, 0);
    int locked = 0;
    b = *game_current_base;
    if ((b->state & BASE_STATE_PRODUCTION_NEW) && (b->queue[0] >= 0 || b->queue[0] <= -FAC_HURRY_PROTO)) {
        game_popup_start(pop, game_pop_file, text(STR_HURRY_PROTO), -1, 0, 0x80, 0);
        *(int32_t *)(pop + POP_FLAGS) = 0x1c;
    } else if (f->energy_credits - f->hurry_cost_total >= 0) {
        if (game_x_text_open(*game_script_file, text(STR_HURRY_ITEMS))) {
            pop_end(pop);
            return;
        }
        for (int i = 0; i < 3; i++) {
            game_text_get();
            *game_str_buffer = 0;
            game_parse_string(*game_text_line, game_str_buffer);
            if (i == 0) game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, 0);
            else if (i == 2) game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, 2);
            else if (f->energy_credits - f->hurry_cost_total >= price) {
                game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, 1);
                *(int32_t *)(pop + POP_FLAGS) = 0x20;
            } else {
                *(int32_t *)(pop + POP_FLAGS) = 9;
            }
        }
        if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) {
            pop_end(pop);
            return;
        }
        locked = 1;
    }
    int r = game_base_pop_exec_3(pop, 0, *game_control_turn ? 0 : (int)game_va(POP_EXEC_CALLBACK));
    game_fx_play(game_fx, SOUND_HURRY);
    recompute(bw);
    if (r < 1 || (*game_state & STATE_SCENARIO_EDIT)) {
        finish(pop, locked);
        return;
    }
    b = *game_current_base;
    if (b->state & BASE_STATE_HURRIED) {
        game_x_pop(text(STR_HURRIED), 0);
        finish(pop, locked);
        return;
    }
    if (r > 1) {
        int avail = f->energy_credits - f->hurry_cost_total;
        game_parse_num(0, price < avail ? price : avail);
        avail = f->energy_credits - f->hurry_cost_total;
        if (game_x_pop_ask_number(text(STR_HURRY_PARTIAL), price < avail ? price : avail, 0)) {
            finish(pop, locked);
            return;
        }
        avail = f->energy_credits - f->hurry_cost_total;
        int v = game_parse_nums[0];
        int pay = v < 0 || avail < 0 ? 0 : v > avail ? avail : v;
        b = *game_current_base;
        cost = (cost - b->minerals) * pay / price + b->minerals;
        price = pay;
        b->state |= BASE_STATE_HURRIED;
    }
    if (*game_net_multiplayer && *game_control_turn) {
        f->hurry_cost_total += price;
    } else {
        f->energy_credits -= price;
        *game_turn_start_credits -= price;
        if (*game_net_multiplayer) game_synch_energy(faction);
    }
    bw->words_40b18[8] = cost;
    b = *game_current_base;
    b->minerals_2 = cost;
    b->minerals = cost;
    b->production_last = b->queue[0];
    game_log_say(text(STR_HURRY_LOG), *game_current_base_id, 0, 0);
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
    vredraw(bw);
    game_graphic_win_redraw(game_main_interface);
    *(int32_t *)game_at(0x7ad330) = 0;  // the info panel's redraw (0x458910) is a lone ret
    pop_end(pop);
}

// ---- Production ---------------------------------------------------------------------------------------------------------------

enum {
    STR_RETOOL = 0x682bc0, STR_RETOOL_EXEMPT = 0x682bd0, STR_PRODUCTION_LOG = 0x682bd4, LABEL_RETOOL_INSERT = 0x2c3,
    LABEL_RETOOL_APPEND = 0x2c4, PICK_CANCEL = -9999, PICK_UPGRADE = 9999, PICK_FACILITY = 0x200, PROTO_BASIC_LAST = 0x40,
    BASE_STATE_UNK_800000 = 0x800000, GOV_ACTIVE_BITS = 0x40000000, PLAN_SUPPLY_CRAWLER = 0xa, PLAN_ARTIFACT = 0xc,
    VEH_STATE_UNK_200 = 0x200, SOUND_PICK = 0xf, WAVE_PROJECT = 0x24, STATE_EDITING = 0x800, FAC_VOICE = 0x65,
    INTERLUDE_VOICE = 0xa, INTERLUDE_STATE_VOICE = 0x800, MESSAGE_PROJECT = 0x4d00, PLAYER = 0x9392b8, CURSOR_X = 0x9392c0,
    CURSOR_Y = 0x939340, DESIGN_WIN_EXEC = 0x43e9a0, PICKER_EXEC = 0x494700, PICKER_CALCULATE = 0x492fa0, PICKER_ACTION = 0xa778,
    PROTO_UPGRADE = 0x583e30, HELP_UNIT_OR_FACILITY = 0xa, HELP_PROJECT = 0xb,
};
#define BASE_STATE_PRODUCTION_CHANGED 0x80000000u

// The units on the queue are counted out of the faction's units_queue while the picker is open, and back in at every way out.
static void count_queue(int faction, int delta) {
    struct base *b = *game_current_base;
    for (int i = 0; i <= b->queue_size; i++)
        if (b->queue[i] >= 0) game_factions[faction].units_queue[b->queue[i]] += delta;
}

static void production_end(uint8_t (*pop)[POP_SIZE], struct game_win *gwin) {
    graphic_win_dtor(gwin);
    for (int i = 3; i >= 0; i--) pop_end(pop[i]);
}

static void design(int proto) {
    ((int(UI_THIS *)(void *, int, int))game_at(DESIGN_WIN_EXEC))(game_design_win, (*game_current_base)->faction, proto);
}
static void picker_calculate(struct game_basewin *bw) { ((void(UI_THIS *)(void *))game_at(PICKER_CALCULATE))(bw->prodpicker); }
static void help_on(int id) { game_help_topic(id < PROJECT_FIRST ? HELP_UNIT_OR_FACILITY : HELP_PROJECT, id); }
// Tells the other players of a network game that a base started or stopped a secret project no other base works on.
static void project_message(int a, int b, int c) { game_message_data(MESSAGE_PROJECT, 0, a, b, c, 0); }

// The CHANGE button and the queue's lines (`slot` 0 is what the base builds, else a line of its queue): the production picker over
// the screen until the player closes it. `locked` says the caller has locked the base already (else it is locked here, and left
// alone when another player holds it). Each choice is acted on and the picker shown again while it stays open: its help button
// (a facility's or project's help topic, a unit's design in the workshop), the workshop's buttons, a line taken out of the queue
// or (for what the base builds) the choice left to the governor, a line inserted or replaced, a design's upgrade. A change of what
// the base builds costs minerals when the new item is of another kind than what was built last and the rules' retooling penalty
// applies at the faction's level: a popup offers to pay, to insert the item ahead in the queue, or (on an empty queue) to add it at
// the queue's end instead. The original keeps four popups on its stack (only the first is used), taken down at every way out.
// Quirk kept: a network game's count of the other bases building the old or new project compares this base's faction with
// itself, so it counts the bases of every faction.
static void UI_THIS basewin_production(struct game_basewin *bw, int slot, int locked) {
    uint8_t pop[4][POP_SIZE];
    _Alignas(4) uint8_t gwin_bytes[BW_GRAPHIC_WIN_SIZE];
    struct game_win *gwin = (struct game_win *)gwin_bytes, *picker = (struct game_win *)bw->prodpicker;
    struct game_buffer *gbuf = (struct game_buffer *)(gwin_bytes + 0x444);
    for (int i = 0; i < 4; i++) game_popup_ctor(pop[i]);
    graphic_win_ctor(gwin);
    recompute(bw);
    if (game_bases[bw->base_id].faction != *game_current_faction && !(*game_state & STATE_ANY_BASE)) {
        production_end(pop, gwin);
        return;
    }
    struct base *b = *game_current_base;
    int32_t saved[10];
    memcpy(saved, b->queue, sizeof saved);
    int saved_size = b->queue_size;
    bw->words_40b18[7] = b->production_last;
    int old = b->queue[slot];
    int faction = b->faction;
    if (!slot) b->state &= ~BASE_STATE_UNK_800000;
    if (!locked && game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) {
        production_end(pop, gwin);
        return;
    }
    count_queue(faction, -1);
    for (;;) {  // the picker set up again
        recompute(bw);
        graphic_win_init(gwin, 0x17, 0, bw->buf.width - 0x2e, -bw->buf.neg_height, NULL, 0x1000020, &bw->win, NULL, NULL);
        buffer_copy_full(&bw->buffer_a, gbuf, 0x17, 0, 0, 0, bw->buf.width - 0x2e, -bw->buf.neg_height);
        buffer_tile_2(gbuf, &bw->sprite_f, 0, 0, 3, 3, bw->buf.width - 6, -6 - bw->buf.neg_height);
        int again = 0;
        while (!again) {  // the picker shown again
            b = *game_current_base;
            int r = ((int(UI_THIS *)(void *, void *, int, void *, int))game_at(PICKER_EXEC))(bw->prodpicker, b, b->faction, gwin,
                                                                                           bw->words_40b18[5]);
            if (slot && r == PICK_CANCEL) {
                for (int i = 0; i < 10; i++) (*game_current_base)->queue[i] = saved[i];
                (*game_current_base)->queue_size = saved_size;
                basewin_draw_production(bw, 0);
            }
            recompute(bw);
            game_fx_play(game_fx, SOUND_PICK);
            if (r <= PICK_CANCEL || (*game_state & STATE_EDITING)) {
                bw->words_40b18[5] = 0;
                basewin_draw_queue(bw, 1);
                if (!locked) game_net_unlock_base(game_net_daemon, *game_current_base_id);
                count_queue(faction, 1);
                production_end(pop, gwin);
                return;
            }
            switch (*(int32_t *)(bw->prodpicker + PICKER_ACTION)) {
            case 1:  // help
                if (r < 0) help_on(-r);
                else if (r == PICK_UPGRADE) {
                } else if (r < PICK_FACILITY) design(r);
                else help_on(r - PICK_FACILITY);
                again = 1;
                continue;
            case 2:
            case 3:
                design(*(int32_t *)(bw->prodpicker + PICKER_ACTION) == 2 && r >= 0 ? r : -1);
                recompute(bw);
                picker_calculate(bw);
                again = 1;
                continue;
            case 4:
            case 6:
                if (!slot) {  // left to the governor
                    game_base_reset(*game_current_base_id, 0);
                    if (!locked) game_net_unlock_base(game_net_daemon, *game_current_base_id);
                    vredraw(bw);
                    game_graphic_win_redraw(game_main_interface);
                    count_queue(faction, 1);
                    production_end(pop, gwin);
                    return;
                }
                b = *game_current_base;
                if (bw->words_40b18[5] > b->queue_size) {
                    bw->words_40b18[5] = at_least_one(bw->words_40b18[5] - 1);
                    basewin_draw_queue(bw, 1);
                } else {
                    queue_pull(b, bw->words_40b18[5]);
                    b->queue_size--;
                    if (bw->words_40b18[5] > b->queue_size) bw->words_40b18[5] = at_least_one(b->queue_size);
                    basewin_draw_queue(bw, 1);
                    basewin_draw_queue(bw, 1);
                }
                break;
            case 5:
                if (slot) basewin_add_queue(bw, r, 1);
                break;
            case 7:
                if (slot) basewin_add_queue(bw, r, 0);
                break;
            }
            if (r == PICK_UPGRADE) {
                ((void (*)(int, int))game_at(PROTO_UPGRADE))((*game_current_base)->faction, 1);
                recompute(bw);
                picker_calculate(bw);
                again = 1;
                continue;
            }
            if (r >= PICK_FACILITY) r = PICK_FACILITY - r;
            b = *game_current_base;
            int log = 0, retool = 0;
            if (slot || r != b->queue[0]) {
                b->state |= BASE_STATE_PRODUCTION_CHANGED;
                b = *game_current_base;
                if (b->governor & GOV_ACTIVE_BITS) b->governor &= 0x3fffffff;
                if (slot) log = 1;
                b = *game_current_base;
            }
            if (!log && !b->minerals_2) log = 1;
            struct rules_basic *rb = game_rules_basic;
            if (!log) {
                int id = *game_current_base_id, last = bw->words_40b18[7];
                if (base_making(r, id) == base_making(last, id) || game_factions[faction].diff_level <= 1 || !rb->retool_penalty ||
                    (*game_current_base)->minerals_2 <= rb->retool_exemption || last == QUEUE_STOCKPILE)
                    (*game_current_base)->minerals = (*game_current_base)->minerals_2;
                else if (base_making((*game_current_base)->queue[0], id) == base_making(last, id))
                    retool = 1;
            }
            if (retool) {
                int q = (*game_current_base)->queue[0];
                if (q >= 0) game_parse_says(0, game_protos[q].name, -1, -1);
                else game_parse_say(0, (int)(uintptr_t)game_facilities[-q].name, -1, -1);
                if (r >= 0) game_parse_says(1, game_protos[r].name, -1, -1);
                else game_parse_say(1, (int)(uintptr_t)game_facilities[-r].name, -1, -1);
                int kept = basewin_retool_kept((*game_current_base)->minerals_2, rb->retool_exemption, rb->retool_penalty);
                game_parse_num(0, rb->retool_penalty);
                game_parse_num(1, rb->retool_exemption);
                game_parse_num(2, (*game_current_base)->minerals - kept);
                *game_str_buffer = 0;
                strcat(game_str_buffer, text(STR_RETOOL));
                char number[16];
                snprintf(number, sizeof number, "%d", rb->retool_strictness);
                strcat(game_str_buffer, number);
                if (rb->retool_exemption) strcat(game_str_buffer, text(STR_RETOOL_EXEMPT));
                game_popup_start(pop[0], game_pop_file, game_str_buffer, -1, 0, 0, 0);
                if (!(*game_current_base)->queue_size) game_dialogs_item(pop[0] + POP_DIALOGS, game_label(LABEL_RETOOL_INSERT), 2);
                game_dialogs_item(pop[0] + POP_DIALOGS, game_label(LABEL_RETOOL_APPEND), 3);
                switch (game_base_pop_exec_3(pop[0], 0, 0)) {
                case 0:  // cancelled
                    if (!locked) game_net_unlock_base(game_net_daemon, *game_current_base_id);
                    count_queue(faction, 1);
                    production_end(pop, gwin);
                    return;
                case 1:  // the minerals lost
                    (*game_current_base)->minerals = kept;
                    break;
                case 2: {  // put ahead of the queue
                    b = *game_current_base;
                    for (int i = 8; i >= 1; i--) b->queue[i + 1] = b->queue[i];
                    int n = b->queue_size + 1;
                    b->queue_size = n < 0 ? 0 : n > 9 ? 9 : n;
                    slot = 1;
                    b->queue[1] = r;
                    break;
                }
                case 3:  // added at the queue's end
                    b = *game_current_base;
                    if (b->queue_size < 9) b->queue_size++;
                    slot = b->queue_size;
                    b->queue[slot] = r;
                    break;
                }
            }
            b = *game_current_base;
            game_log_say(text(STR_PRODUCTION_LOG), *game_current_base_id, slot, b->queue[slot]);
            if (!slot) {
                b->queue[0] = r;
                if (b->queue[0] <= -PROJECT_FIRST) game_wave_it(WAVE_PROJECT);
                b = *game_current_base;
                game_draw_radius(b->x, b->y, 2, 2);
                b = *game_current_base;
                int q = b->queue[0];
                if (q <= -PROJECT_FIRST || (q > PROTO_BASIC_LAST && !(game_protos[q].flags & PROTO_FLAG_BUILT))) {
                    // The supply crawlers and artifacts on the base's square lose their orders (so that they can help).
                    for (int v = game_veh_at(b->x, b->y); v >= 0; v = game_vehs[v].next_in_stack) {
                        struct veh *u = &game_vehs[v];
                        if (u->faction != (*game_current_base)->faction) continue;
                        int plan = game_protos[u->proto].plan;
                        if (plan != PLAN_ARTIFACT && plan != PLAN_SUPPLY_CRAWLER) continue;
                        u->order = 0;
                        u->state &= ~VEH_STATE_UNK_200;
                        if (*game_net_multiplayer) game_synch_veh(v);
                    }
                }
            }
            if (win_is_visible(picker)) continue;
            // The picker closed.
            if (!locked) game_net_unlock_base(game_net_daemon, *game_current_base_id);
            count_queue(faction, 1);
            b = *game_current_base;
            int q = b->queue[0];
            if (*game_net_multiplayer && !slot && q != old) {
                int now_n = 0, old_n = 0;
                uint8_t shown = game_bases[bw->base_id].faction, mine = b->faction;
                for (int i = 0; i < *game_base_count; i++) {
                    if (shown != mine || i == *game_current_base_id) continue;
                    if (game_bases[i].queue[0] == q) now_n++;
                    if (game_bases[i].queue[0] == old) old_n++;
                }
                if (old <= -PROJECT_FIRST) {
                    if (q <= -PROJECT_FIRST) {
                        if (old_n && !now_n) project_message(-PROJECT_FIRST - q, 0, 0);
                        else if (!old_n) {
                            if (now_n) project_message(-PROJECT_FIRST - old, 1, 0);
                            else project_message(-PROJECT_FIRST - q, 2, -PROJECT_FIRST - old);
                        }
                    } else if (!old_n) project_message(-PROJECT_FIRST - old, 1, 0);
                } else if (q <= -PROJECT_FIRST && !now_n) project_message(-PROJECT_FIRST - q, 0, 0);
            }
            bw->words_40b18[5] = 0;
            base_compute(1);
            vredraw(bw);
            game_graphic_win_redraw(game_main_interface);
            b = *game_current_base;
            game_draw_radius(b->x, b->y, 1, 2);
            b = *game_current_base;
            int player = word(PLAYER);
            if (((int32_t *)game_at(CURSOR_X))[player] == b->x && ((int32_t *)game_at(CURSOR_Y))[player] == b->y)
                game_console_update_data(game_console, 0);
            if (!slot && (*game_current_base)->queue[0] == -FAC_VOICE) {
                game_interlude(INTERLUDE_VOICE, NULL, 1, 0);
                *game_interlude_state |= INTERLUDE_STATE_VOICE;
            }
            production_end(pop, gwin);
            return;
        }
    }
}

enum { STR_FACTION_OPEN = 0x682e9c, STR_FACTION_CLOSE = 0x682e98 };

// The base's name on the main screen's panel (and the frame round button 16 beside it): for another faction's base, followed by the
// faction's noun (which sets the grammar of the next noun), in capitals, in the largest of the sizes 32, 30, ... that fits, in the
// faction's colour. The clip it puts back is the main Buffer's whole surface (the original saves the clip after setting it so).
static void UI_THIS basewin_draw_info(struct game_basewin *bw, int flag) {
    struct game_buffer *mb = main_buffer();
    struct ui_rect r = bw->button_rect[16];
    shrink(&r, -3);
    buffer_set_clip(mb, mb->full);
    buffer_box_sprite(mb, &r.left, game_at(FRAME_PANEL));
    struct ui_rect *place = &bw->rects[BW_RECT_BASE_NAME];
    struct ui_rect clip_to = *place, saved;
    memcpy(&saved, mb->clip, sizeof saved);
    buffer_set_clip(mb, &clip_to.left);
    r = *place;
    buffer_box_sprite(mb, &r.left, game_at(FRAME_PANEL));
    int d = -6 - bw->sprite_h[6].full_w;
    r.left -= d, r.right += d;
    r.top += 3, r.bottom -= 3;
    buffer_box_sprite(mb, &r.left, game_at(FRAME_INNER));
    shrink(&r, 3);
    game_str_buffer[0] = 0;
    cat((*game_current_base)->name);
    int faction = (*game_current_base)->faction;
    if (faction != *game_current_faction) {
        cat(str_at(STR_SPACE_2));
        cat(str_at(STR_FACTION_OPEN));
        const struct faction_def *def = &game_faction_defs[(*game_current_base)->faction];
        *game_parse_gender = def->noun_gender;
        *game_parse_plural = def->noun_plural;
        cat(def->noun);
        cat(str_at(STR_FACTION_CLOSE));
    }
    (*game_char_upper)(game_str_buffer);
    int size = 0x20;
    while (font_width(game_find_font(size, 1), game_str_buffer) > r.right - r.left) {
        size -= 2;
        if (size <= 0) break;
    }
    buffer_set_text_color(mb, word(FACTION_TEXT_COLORS + 4 * (uint32_t)(*game_current_base)->faction), -1, 1, 1);
    buffer_set_font(mb, game_find_font(size, 1), NULL, NULL, NULL);
    buffer_write_cent_l_7(mb, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    win_done(main_win(), flag, place);
    buffer_set_clip(mb, &saved.left);
}

// The nutrients panel: its frame and heading, a grid of boxes (one per nutrient the base needs to grow, filled as far as it has
// stored them; with this turn's surplus or loss framed), and below them the turns until the base grows (or starves, or "stagnant").
static void UI_THIS basewin_draw_nutrients(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    struct game_buffer *buf = &bw->buf;
    struct ui_rect area = bw->rects[BW_RECT_NUTRIENT_3];
    struct ui_rect clip;
    memcpy(&clip, buf->clip, sizeof clip);
    buffer_set_clip(buf, &area.left);
    buffer_box_sprite(buf, &bw->rects[BW_RECT_NUTRIENT_3].left, game_at(FRAME_PANEL));
    font_init(&font, *game_font_face, word(SCREEN_W) == 800 ? 0xa : 0xc, 0);

    struct ui_rect head = bw->rects[BW_RECT_NUTRIENT_2];
    buffer_box_sprite(buf, &head.left, game_at(FRAME_HEADING));
    shrink(&head, 3);
    buffer_set_font(buf, &bw->font, NULL, NULL, NULL);
    const int32_t *colors = game_at(COLORS_HEADING);
    buffer_set_text_color(buf, colors[0], colors[1], 1, 1);
    label_upper(L_NUTRIENTS);
    buffer_write_cent_l_7(buf, game_str_buffer, &head.left, (int)strlen(game_str_buffer));

    struct ui_rect in = bw->rects[BW_RECT_NUTRIENT_1];
    buffer_box_sprite(buf, &in.left, game_at(FRAME_INNER));
    shrink(&in, 3);
    buffer_set_font(buf, &font, NULL, NULL, NULL);
    colors = game_at(COLORS_NUTRIENTS);
    buffer_set_text_color(buf, colors[0], colors[1], 1, 1);
    area = in;
    area.bottom -= 2 * font_line_height(&font);

    struct base *base = *game_current_base;
    int stored = base->nutrients;
    int factor = cost_factor(base->faction, 0, *game_current_base_id);
    int total = ((*game_current_base)->pop_size + 1) * factor;
    int surplus = (*game_current_base)->surplus[RESOURCE_NUTRIENT];
    int w = area.right - area.left, h = area.bottom - area.top;
    int cols, rows;
    basewin_box_grid(total, factor, w, h, &cols, &rows);
    int cell_w = w / cols, cell_h = h / rows;
    int x0 = (w - cell_w * cols) / 2 + area.left, y0 = (h - cell_h * rows) / 2 + area.top;
    struct ui_rect first = {x0, y0, x0 + cell_w - 1, y0 + cell_h - 1};
    if (cell_h >= 8) first.left++, first.top++;
    struct ui_rect cell = first;
    int i = 0;
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            int full = i < stored;
            if (cell_h < 8) {
                game_graphic_win_fill_rect(&bw->win, &cell.left, full ? COLOR_BOX_FULL : COLOR_BOX_EMPTY);
            } else {
                buffer_tile_2(buf, full ? &bw->sprite_c[1] : &bw->sprite_c[0], cell.left, cell.top, cell.left, cell.top,
                              cell.right - cell.left, cell.bottom - cell.top);
            }
            if (surplus < 0) {
                if (i >= stored + surplus && i < stored) buffer_box_rect(buf, &cell.left, COLOR_MARK_LOSS, COLOR_MARK_LOSS);
            } else if (surplus > 0) {
                if (i + 1 <= stored + surplus && i + 1 > stored) buffer_box_rect(buf, &cell.left, COLOR_MARK_GAIN, COLOR_MARK_GAIN);
            }
            cell.left += cell_w, cell.right += cell_w;
            // The original draws one box more than the base needs (it stops only once past the count).
            if (++i > total) break;
        }
        first.top += cell_h, first.bottom += cell_h;
        cell = first;
        if (i > total) break;
    }

    base = *game_current_base;
    int need = cost_factor(base->faction, 0, *game_current_base_id) * ((*game_current_base)->pop_size + 1) - base->nutrients;
    base = *game_current_base;
    int turns = basewin_growth_turns(need, base->surplus[RESOURCE_NUTRIENT], base->nutrients, flag);
    game_str_buffer[0] = 0;
    cat_label_index(base->surplus[RESOURCE_NUTRIENT] >= 0 ? L_GROWTH : L_STARVATION);
    surplus = (*game_current_base)->surplus[RESOURCE_NUTRIENT];
    if (surplus <= 0 && need > 0) {
        if (surplus == 0) {
            cat(str_at(STR_SPACE));
            cat(str_at(STR_OPEN));
            cat_label_index(L_STAGNANT);
            cat(str_at(STR_CLOSE));
        } else {
            cat(str_at(STR_STARVING));
        }
    } else {
        if (turns < 0) turns = 0;
        else if (turns > 9999) turns = 9999;
        char number[16];
        cat(str_at(STR_SPACE));
        snprintf(number, sizeof number, "%d", turns);
        cat(number);
        cat(str_at(STR_SPACE_2));
        cat_label_index(turns == 1 ? L_TURN : L_TURNS);
    }
    int y = in.bottom - font_line_height(&font) - 2;
    buffer_write_cent_l_5(buf, game_str_buffer, in.left, y, area.right - area.left, (int)strlen(game_str_buffer));
    panel_done(bw, flag, &bw->rects[BW_RECT_NUTRIENT_3]);
    buffer_set_clip(buf, &clip.left);
    font_dtor(&font);
}

enum {
    COLORS_ALLOC_HEADING = 0x8c6cb4, COLORS_ALLOC_TEXT = 0x8c6cac,  // two words each
    COLORS_ALLOC_ECONOMY = 0x8c6d5c, COLORS_ALLOC_LABS = 0x8c6d64, COLORS_ALLOC_PSYCH = 0x8c6d6c,
    STR_PERCENT = 0x682ea0, STR_STOCKPILE = 0x682b30,
    STR_ECONOMY_PLUS = 0x682b2c, STR_ECONOMY_EQUALS = 0x682b34, STR_LABS_PLUS = 0x682b38, STR_LABS_EQUALS = 0x682b3c,
    STR_PSYCH_PLUS = 0x682b40, STR_PSYCH_EQUALS = 0x682b44,
};
enum { L_ALLOCATION = 0xa38, L_ECONOMY = 0x5b8, L_LABS = 0xf0, L_PSYCH = 0x4f8, L_BONUS = 0x17c };
enum {
    ALLOC_ROW_STEP = 0x15, ALLOC_LABEL_RIGHT = 0x129, ALLOC_BOX_LEFT = 0x12b, ALLOC_BOX_RIGHT = 0x158, ALLOC_PERCENT_RIGHT = 0x150,
    ALLOC_PART_RIGHT = 0x178, ALLOC_BONUS_W = 0x1a, ALLOC_TOTAL_W = 0x1d, QUEUE_STOCKPILE_ENERGY = -0x45,
};

static void cat_number(int n) {
    char number[16];
    snprintf(number, sizeof number, "%d", n);
    cat(number);
}

// One of the energy allocation's rows: its label in a box, its percentage in another, then "part ENERGY + bonus BONUS = total"
// (the part right-aligned at 0x178, the bonus and the total each right-aligned a little after the words before them, all from the
// percentage box's left). The economy's bonus is marked when the base builds Stockpile Energy with minerals to spare.
static void alloc_row(struct game_buffer *buf, struct ui_rect row, uint32_t colors, int label, int tenths, int part, int bonus,
                      int total, uint32_t plus, uint32_t equals, int stockpile) {
    struct ui_rect r = row;
    r.right = ALLOC_LABEL_RIGHT;
    buffer_box_sprite(buf, &r.left, game_at(FRAME_HEADING));
    shrink(&r, 3);
    label_upper(label);
    buffer_write_cent_l_7(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    r = row;
    r.left = ALLOC_BOX_LEFT, r.right = ALLOC_BOX_RIGHT;
    buffer_box_sprite(buf, &r.left, game_at(FRAME_HEADING));
    r.right = ALLOC_PERCENT_RIGHT;
    game_str_buffer[0] = 0;
    cat_number(tenths * 10);
    cat(str_at(STR_PERCENT));
    buffer_write_right_l_6(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
    r.right = ALLOC_PART_RIGHT;
    game_str_buffer[0] = 0;
    cat_number(part);
    buffer_write_right_l_6(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));

    row.left = r.right;
    game_str_buffer[0] = 0;
    cat(str_at(STR_SPACE_2));
    cat(lab(L_ENERGY));
    (*game_char_upper)(game_str_buffer);
    cat(str_at(plus));
    colors_at(buf, COLORS_ALLOC_TEXT);
    row.left = buffer_write_l_4(buf, game_str_buffer, &row.left, (int)strlen(game_str_buffer));
    r.right = row.left + ALLOC_BONUS_W;
    colors_at(buf, colors);
    game_str_buffer[0] = 0;
    cat_number(bonus);
    if (stockpile) cat(str_at(STR_STOCKPILE));
    buffer_write_right_l_6(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));

    colors_at(buf, COLORS_ALLOC_TEXT);
    row.left = r.right;
    game_str_buffer[0] = 0;
    cat(str_at(STR_SPACE_2));
    cat(lab(L_BONUS));
    (*game_char_upper)(game_str_buffer);
    cat(str_at(STR_SPACE_2));
    cat(str_at(equals));
    row.left = buffer_write_l_4(buf, game_str_buffer, &row.left, (int)strlen(game_str_buffer));
    r.right = row.left + ALLOC_TOTAL_W;
    colors_at(buf, colors);
    game_str_buffer[0] = 0;
    cat_number(total);
    buffer_write_right_l_6(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
}

// The energy allocation, in the resource panel's lower part (draw_expenses calls it): the window's frame and the panel's, an inner
// frame, a heading ("ENERGY ALLOCATION", centred on a wide screen, written from 0xbf on an 800-pixel one), then the economy, labs
// and psych rows (each row's place kept in words_40cec, psych first) with the base's energy split as its faction's allocation
// says: psych first, the economy out of what is left, the labs the rest. The inner frame's left is the same number as its bottom
// (0x15a), as in the original.
static void UI_THIS basewin_draw_energy_alloc(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    int faction = (*game_current_base)->faction;
    int wide = word(SCREEN_W) != 800;
    struct ui_rect *place = &bw->rects[BW_RECT_ENERGY_ALLOC];
    struct game_buffer *buf = &bw->buf;
    struct ui_rect clip_to = *place, saved;
    memcpy(&saved, buf->clip, sizeof saved);
    buffer_set_clip(buf, &clip_to.left);
    font_init(&font, *game_font_face, 0xc, 1);
    buffer_set_font(buf, &font, NULL, NULL, NULL);
    struct ui_rect r = {buf->full[0] + 0x17, buf->full[1], buf->full[2] - 0x37, buf->full[3]};
    buffer_box_sprite(buf, &r.left, game_at(FRAME_WINDOW));
    buffer_box_sprite(buf, &place->left, game_at(FRAME_PANEL));
    int shift = wide ? place->bottom - place->top + 3 : 0;
    r = (struct ui_rect){0x15a, 0x11c + shift, 0x2b8, 0x15a + shift};
    buffer_box_sprite(buf, &r.left, game_at(FRAME_INNER));
    struct ui_rect row = {0xa9, 0x107 + shift, 0x2b8, 0x11b + shift};
    buffer_set_font(buf, &font, NULL, NULL, NULL);

    const struct faction_data *f = &game_factions[faction];
    int psych = f->alloc_psych, labs = f->alloc_labs, economy = 10 - psych - labs;
    struct base *base = *game_current_base;
    int energy = base->surplus[RESOURCE_ENERGY];
    int split[3];
    basewin_energy_split(psych, labs, energy, split);
    int psych_e = split[0], economy_e = split[1], labs_e = split[2];

    struct ui_rect head = row;
    head.left = wide ? place->left + 3 : 0xbf;
    buffer_box_sprite(buf, &head.left, game_at(FRAME_HEADING));
    shrink(&head, 3);
    colors_at(buf, COLORS_ALLOC_HEADING);
    label_text(L_ENERGY);
    cat(str_at(STR_SPACE_2));
    cat(lab(L_ALLOCATION));
    (*game_char_upper)(game_str_buffer);
    if (!wide) buffer_write_l_4(buf, game_str_buffer, &head.left, (int)strlen(game_str_buffer));
    else buffer_write_cent_l_7(buf, game_str_buffer, &head.left, (int)strlen(game_str_buffer));

    struct ui_rect *places = (struct ui_rect *)bw->words_40cec;  // psych, labs, economy
    row.top += ALLOC_ROW_STEP, row.bottom += ALLOC_ROW_STEP;
    colors_at(buf, COLORS_ALLOC_ECONOMY);
    places[2] = row;
    base = *game_current_base;
    int stockpile = base->queue[0] == QUEUE_STOCKPILE_ENERGY && base->surplus[RESOURCE_MINERAL] > 0;
    alloc_row(buf, row, COLORS_ALLOC_ECONOMY, L_ECONOMY, economy, economy_e, base->economy_total - economy_e, base->economy_total,
              STR_ECONOMY_PLUS, STR_ECONOMY_EQUALS, stockpile);
    row.top += ALLOC_ROW_STEP, row.bottom += ALLOC_ROW_STEP;
    places[1] = row;
    colors_at(buf, COLORS_ALLOC_LABS);
    alloc_row(buf, row, COLORS_ALLOC_LABS, L_LABS, labs, labs_e, base->labs_total - labs_e, base->labs_total, STR_LABS_PLUS,
              STR_LABS_EQUALS, 0);
    row.top += ALLOC_ROW_STEP, row.bottom += ALLOC_ROW_STEP;
    places[0] = row;
    colors_at(buf, COLORS_ALLOC_PSYCH);
    alloc_row(buf, row, COLORS_ALLOC_PSYCH, L_PSYCH, psych, psych_e, base->psych_total - psych_e, base->psych_total,
              STR_PSYCH_PLUS, STR_PSYCH_EQUALS, 0);
    panel_done(bw, flag, place);
    buffer_set_clip(buf, &saved.left);
    font_dtor(&font);
}

enum {
    COLORS_EXP_NUTRIENTS = 0x8c6cc4, COLORS_EXP_NUTRIENT_SURPLUS = 0x8c6ccc, COLORS_EXP_MINERALS = 0x8c6cd4,
    COLORS_EXP_MINERAL_SURPLUS = 0x8c6cdc, COLORS_EXP_ENERGY_SURPLUS = 0x8c6cbc,
    STR_EXP_N_MINUS = 0x682b48, STR_EXP_N_LESS = 0x682b4c, STR_EXP_N_EQUALS = 0x682b50, STR_EXP_N_PLUS = 0x682b58,
    STR_EXP_N_NEGATIVE = 0x682b5c, STR_EXP_M_MINUS = 0x682b60, STR_EXP_M_LESS = 0x682b64, STR_EXP_M_EQUALS = 0x682b68,
    STR_EXP_M_PLUS = 0x682b70, STR_EXP_M_NEGATIVE = 0x682b74, STR_EXP_M_STOCKPILE = 0x682b78, STR_EXP_E_MINUS = 0x682b7c,
    STR_EXP_E_LESS = 0x682b80, STR_EXP_E_EQUALS = 0x682b84, STR_EXP_E_PLUS = 0x682b8c, STR_EXP_E_NEGATIVE = 0x682b90,
    STR_EXP_FOOT = 0x682b94, STR_EXP_FOOT_GAP = 0x682b9c, STR_EXP_INEFF_OPEN = 0x682ba0, STR_EXP_INEFF_CLOSE = 0x682ba4,
    STR_EXP_INEFF_END = 0x682ba8,
    ICON_STEP_SCALE = 0x66aa3c, ICON_STEP_MIN = 0x66aa34, ICON_STEP_MAX = 0x66aa38,  // floats: 194, 1 and 5
};
enum { L_MINERALS = 0xa0, L_SHORTAGE = 0xae4, L_SURPLUS_OK = 0xd0, L_COMMERCE_LABEL = 0xa3c, L_INEFFICIENCY = 0xa40, L_INEFF_WARN = 0xe0 };
enum { EXP_NUMBERS_LEFT = 0x133, EXP_LABEL_RIGHT = 0x128, COLOR_ICON_GAP = 0xf0, EXP_ALLOC_SHOWN = 0x1a1e4 };

// The text in the scratch buffer written from r's left, which moves to where it ended; the buffer emptied.
static void put(struct game_buffer *buf, struct ui_rect *r) {
    r->left = buffer_write_l_4(buf, game_str_buffer, &r->left, (int)strlen(game_str_buffer));
    game_str_buffer[0] = 0;
}
static void put_zero(struct game_buffer *buf, struct ui_rect *r) {
    cat_number(0);
    put(buf, r);
}
// A row's first number, padded to three digits with zeros written one at a time: a negative one has its sign written first and
// only the tens' zero (the hundreds' is left out).
static void put_signed(struct game_buffer *buf, struct ui_rect *r, int n, uint32_t minus) {
    if (n < 0) {
        cat(str_at(minus));
        put(buf, r);
    }
    int a = n < 0 ? -n : n;
    if (a < 100 && n >= 0) put_zero(buf, r);
    if (a < 10) put_zero(buf, r);
    cat_number(a);
    put(buf, r);
}
// The zeros of a number padded to three digits (compared as `n`), the number itself left in the buffer.
static void put_padding(struct game_buffer *buf, struct ui_rect *r, int n, int abs_n) {
    if (n < 100) put_zero(buf, r);
    if (n < 10) put_zero(buf, r);
    cat_number(abs_n);
}

// A row's icons, one `step` apart from `ir` (a box a step less one wide): with a surplus (also with none, for the energy row:
// `zero_up`), the costs' icons, empty boxes up to where the surplus starts, then the surplus' icons; without, the costs' icons
// then one red icon per unit lost. Empty boxes fill the rest up to `fit`.
static void row_icons(struct game_basewin *bw, struct ui_rect ir, int step, int fit, int cost, struct game_sprite *cost_icon,
                      int surplus, struct game_sprite *plus_icon, int zero_up) {
    struct game_buffer *buf = &bw->buf;
    int count = 0;
#define TILE(s) (buffer_tile_2(buf, (s), ir.left, ir.top, ir.left, ir.top, ir.right - ir.left, ir.bottom - ir.top), ir.left += step, ir.right += step)
#define GAP() (game_graphic_win_fill_rect(&bw->win, &ir.left, COLOR_ICON_GAP), ir.left += step, ir.right += step)
    if (zero_up ? surplus >= 0 : surplus > 0) {
        if (cost > 0) {
            for (int i = 0; i < cost; i++) TILE(cost_icon);
            count = cost;
        }
        int gap = fit - surplus - cost;
        if (gap > 0) {
            count += gap;
            for (int i = 0; i < gap; i++) GAP();
        }
        if (surplus > 0) {
            count += surplus;
            for (int i = 0; i < surplus; i++) TILE(plus_icon);
        }
    } else {
        if (cost > 0) {
            for (int i = 0; i < cost; i++) TILE(cost_icon);
            count = cost;
        }
        for (int i = 0; i < -surplus; i++, count++) TILE(&bw->sprite_e);
    }
    for (int i = count; i < fit; i++) GAP();
#undef TILE
#undef GAP
}

// The icons' box after a row's numbers: from x, a step less one wide (at least 1), the font's height, centred in the row.
static struct ui_rect icons_box(const struct ui_rect *n, int x, int step, int fh) {
    int w = step - 1 < 1 ? 1 : step - 1;
    int top = (n->bottom - n->top - fh) / 2 + n->top;
    return (struct ui_rect){x, top, x + w, top + fh};
}

// A row's label in its box (shrunk by 3), centred, in capitals.
static void row_label(struct game_buffer *buf, struct ui_rect r, uint32_t colors, int label) {
    buffer_box_sprite(buf, &r.left, game_at(FRAME_HEADING));
    shrink(&r, 3);
    colors_at(buf, colors);
    label_upper(label);
    buffer_write_cent_l_7(buf, game_str_buffer, &r.left, (int)strlen(game_str_buffer));
}

// The resource panel's lower part: on a wide screen the energy allocation (draw_energy_alloc) and below it the expenses; on an
// 800-pixel one the expenses, or the allocation in their place while 0x1a1e4 is set (and `flag` is below 2). The expenses: three
// rows (nutrients, minerals, energy, their places kept in words_40ccc, rect_tut_support and rects[BW_RECT_INEFFIC]), each its
// label, the intake (padded to three digits, a zero at a time), " - " the costs and inefficiency, a row of icons (costs, empty
// boxes, surplus; red ones for a loss; all rows scaled alike to the largest), and " = " the surplus with its sign; then a line
// with the shortage warning or "surplus", and the inefficiency below the minerals' numbers. Some colours carry over from a
// row's first number to its second (the nutrients' and energy's costs are red when their intake is negative), as in the original.
static void UI_THIS basewin_draw_expenses(struct game_basewin *bw, int flag) {
    struct font font;
    font_ctor(&font);
    int wide = word(SCREEN_W) != 800;
    if (wide) {
        basewin_draw_energy_alloc(bw, flag);
    } else if (*(int32_t *)((uint8_t *)bw + EXP_ALLOC_SHOWN) != 0 && flag < 2) {
        basewin_draw_energy_alloc(bw, flag);
        font_dtor(&font);
        return;
    }
    font_init(&font, *game_font_face, 0xc, 1);
    struct ui_rect *place = &bw->rects[BW_RECT_EXPENSES];
    struct game_buffer *buf = &bw->buf;
    struct ui_rect clip_to = *place, saved;
    memcpy(&saved, buf->clip, sizeof saved);
    buffer_set_clip(buf, &clip_to.left);
    struct ui_rect r = {0x17, 0, 0x2bf, 0x194};
    buffer_box_sprite(buf, &r.left, game_at(FRAME_WINDOW));
    buffer_box_sprite(buf, &place->left, game_at(FRAME_PANEL));
    r = (struct ui_rect){0x12a, 0x107, 0x2b9, 0x145};
    buffer_box_sprite(buf, &r.left, game_at(FRAME_INNER));

    struct base *base = *game_current_base;
    int n_cost = base->consumption[RESOURCE_NUTRIENT], n_costs = n_cost + base->inefficiency[RESOURCE_NUTRIENT];
    int m_cost = base->consumption[RESOURCE_MINERAL], m_costs = m_cost + base->inefficiency[RESOURCE_MINERAL];
    int e_ineff = base->inefficiency[RESOURCE_ENERGY], e_costs = base->consumption[RESOURCE_ENERGY] + e_ineff;
    int n_surplus = base->surplus[RESOURCE_NUTRIENT], m_surplus = base->surplus[RESOURCE_MINERAL];
    int e_surplus = base->surplus[RESOURCE_ENERGY];
    int n_all = abs(n_surplus) + n_costs, m_all = abs(m_surplus) + m_costs, e_all = abs(e_surplus) + e_costs;
    int most = m_all > n_all ? m_all : n_all;
    if (e_all > most) most = e_all;
    int fit;
    int step = basewin_icon_step(most, real_at(ICON_STEP_SCALE), real_at(ICON_STEP_MIN), real_at(ICON_STEP_MAX), &fit);
    int icons_w = step * fit;
    buffer_set_font(buf, &font, NULL, NULL, NULL);
    int fh = font.height;
    int negative = 0;

    // Nutrients.
    struct ui_rect row = {0xa9, 0x107, 0x2b8, 0x11b};
    struct ui_rect *places = (struct ui_rect *)bw->words_40ccc;
    places[0] = row;
    struct ui_rect label = row;
    label.right = EXP_LABEL_RIGHT;
    label.left = wide ? place->left + 3 : 0xbf;
    row_label(buf, label, COLORS_EXP_NUTRIENTS, L_NUTRIENTS);
    base = *game_current_base;
    int intake = base->intake_2[RESOURCE_NUTRIENT];
    struct ui_rect n = row;
    shrink(&n, 3);
    n.left = EXP_NUMBERS_LEFT;
    game_str_buffer[0] = 0;
    colors_at(buf, intake >= 0 ? COLORS_EXP_NUTRIENTS : COLORS_WARNING);
    put_signed(buf, &n, intake, STR_EXP_N_MINUS);
    cat(str_at(STR_EXP_N_LESS));
    put(buf, &n);
    put_padding(buf, &n, n_costs, abs(n_costs));
    cat(str_at(STR_SPACE_2));
    cat(str_at(STR_SPACE_2));
    put(buf, &n);
    row_icons(bw, icons_box(&n, n.left, step, fh), step, fit, n_cost, &bw->sprite_c[0], n_surplus, &bw->sprite_c[1], 0);
    n.left += icons_w;
    cat(str_at(STR_EXP_N_EQUALS));
    colors_at(buf, n_surplus < 0 ? COLORS_WARNING : COLORS_EXP_NUTRIENT_SURPLUS);
    if (n_surplus >= 0) {
        cat(str_at(STR_EXP_N_PLUS));
    } else {
        cat(str_at(STR_EXP_N_NEGATIVE));
        negative = 1;
    }
    put(buf, &n);
    put_padding(buf, &n, abs(n_surplus), abs(n_surplus));
    put(buf, &n);

    // Minerals.
    row.top += 0x15, row.bottom += 0x15;
    bw->rect_tut_support = row;
    label = row;
    label.right = EXP_LABEL_RIGHT;
    row_label(buf, label, COLORS_EXP_MINERALS, L_MINERALS);
    base = *game_current_base;
    intake = base->intake_2[RESOURCE_MINERAL];
    n = row;
    shrink(&n, 3);
    n.left = EXP_NUMBERS_LEFT;
    game_str_buffer[0] = 0;
    colors_at(buf, intake >= 0 ? COLORS_EXP_MINERALS : COLORS_WARNING);
    put_signed(buf, &n, intake, STR_EXP_M_MINUS);
    int mineral_x = n.left;
    cat(str_at(STR_EXP_M_LESS));
    put(buf, &n);
    put_padding(buf, &n, m_costs, abs(m_costs));
    cat(str_at(STR_SPACE_2));
    cat(str_at(STR_SPACE_2));
    colors_at(buf, COLORS_EXP_MINERALS);
    put(buf, &n);
    if (m_surplus < 0) negative = 1;
    row_icons(bw, icons_box(&n, n.left, step, fh), step, fit, m_cost, &bw->sprite_b[0], m_surplus, &bw->sprite_b[1], 0);
    n.left += icons_w;
    cat(str_at(STR_EXP_M_EQUALS));
    int stockpile = (*game_current_base)->queue[0] == QUEUE_STOCKPILE_ENERGY;
    colors_at(buf, m_surplus < 0 ? COLORS_WARNING : stockpile ? COLORS_ALLOC_ECONOMY : COLORS_EXP_MINERAL_SURPLUS);
    cat(str_at(m_surplus >= 0 ? STR_EXP_M_PLUS : STR_EXP_M_NEGATIVE));
    put(buf, &n);
    put_padding(buf, &n, abs(m_surplus), abs(m_surplus));
    if (m_surplus >= 0 && (*game_current_base)->queue[0] == QUEUE_STOCKPILE_ENERGY) cat(str_at(STR_EXP_M_STOCKPILE));
    put(buf, &n);

    // Energy.
    row.top += 0x15, row.bottom += 0x15;
    bw->rects[BW_RECT_INEFFIC] = row;
    label = row;
    label.right = EXP_LABEL_RIGHT;
    label.left = place->left + 3;
    row_label(buf, label, COLORS_ALLOC_HEADING, L_ENERGY);
    base = *game_current_base;
    intake = base->intake_2[RESOURCE_ENERGY];
    n = row;
    shrink(&n, 3);
    n.left = EXP_NUMBERS_LEFT;
    game_str_buffer[0] = 0;
    colors_at(buf, intake >= 0 ? COLORS_ALLOC_HEADING : COLORS_WARNING);
    put_signed(buf, &n, intake, STR_EXP_E_MINUS);
    cat(str_at(STR_EXP_E_LESS));
    put(buf, &n);
    put_padding(buf, &n, e_costs, abs(e_costs));
    cat(str_at(STR_SPACE_2));
    cat(str_at(STR_SPACE_2));
    put(buf, &n);
    if (e_surplus < 0) negative = 1;
    row_icons(bw, icons_box(&n, n.left, step, fh), step, fit, e_ineff, &bw->sprite_e, e_surplus, &bw->sprite_a[1], 1);
    n.left += icons_w;
    int energy_x = n.left;
    cat(str_at(STR_EXP_E_EQUALS));
    colors_at(buf, e_surplus < 0 ? COLORS_WARNING : COLORS_EXP_ENERGY_SURPLUS);
    cat(str_at(e_surplus >= 0 ? STR_EXP_E_PLUS : STR_EXP_E_NEGATIVE));
    put(buf, &n);
    put_padding(buf, &n, abs(e_surplus), abs(e_surplus));
    put(buf, &n);
    colors_at(buf, COLORS_ALLOC_TEXT);

    // The line below: a shortage's warning or the surplus' note from where the energy's surplus is written, then the
    // inefficiency, right-aligned at and then after where the minerals' first number ended.
    struct ui_rect foot = {0xa9, row.top + 0x15, 0x2b8, row.bottom + 0x15};
    buffer_box_sprite(buf, &foot.left, game_at(FRAME_HEADING));
    foot.left = energy_x;
    cat(str_at(STR_EXP_FOOT));
    if (negative) {
        colors_at(buf, COLORS_WARNING);
        cat(lab(L_SHORTAGE));
    } else {
        cat(lab(L_SURPLUS_OK));
        (*game_char_upper)(game_str_buffer);
    }
    buffer_write_l_4(buf, game_str_buffer, &foot.left, (int)strlen(game_str_buffer));
    colors_at(buf, COLORS_ALLOC_TEXT);
    foot.left = foot.right = mineral_x;
    label_upper(L_COMMERCE_LABEL);
    buffer_write_right_l_6(buf, game_str_buffer, &foot.left, (int)strlen(game_str_buffer));
    game_str_buffer[0] = 0;
    cat(str_at(STR_EXP_FOOT_GAP));
    foot.left = buffer_write_l_4(buf, game_str_buffer, &foot.left, (int)strlen(game_str_buffer)) + 5;
    game_str_buffer[0] = 0;
    if (e_ineff) cat(str_at(STR_EXP_INEFF_OPEN));
    cat(lab(L_INEFFICIENCY));
    if (e_ineff) cat(str_at(STR_EXP_INEFF_CLOSE));
    (*game_char_upper)(game_str_buffer);
    int x = buffer_write_l_4(buf, game_str_buffer, &foot.left, (int)strlen(game_str_buffer));
    if (e_ineff) {
        colors_at(buf, COLORS_WARNING);
        label_upper(L_INEFF_WARN);
        foot.left = x;
        foot.left = buffer_write_l_4(buf, game_str_buffer, &foot.left, (int)strlen(game_str_buffer));
        colors_at(buf, COLORS_ALLOC_TEXT);
        buffer_write_l_4(buf, str_at(STR_EXP_INEFF_END), &foot.left, (int)strlen(str_at(STR_EXP_INEFF_END)));
    }
    panel_done(bw, flag, place);
    buffer_set_clip(buf, &saved.left);
    font_dtor(&font);
}

enum {
    COLORS_FLASH = 0x8c6b94,  // two words: the unit's lines
    COLORS_FLASH_HURT_A = 0x68a5a4, COLORS_FLASH_HURT_B = 0x68a5b0,  // a word each: put back after the damage line
    STR_FLASH_OPEN = 0x682e9c, STR_FLASH_COMMA = 0x682e90, STR_FLASH_CLOSE = 0x682e98, STR_COLON = 0x682e94,
    STR_FLASH_SPACE = 0x682820, STR_FLASH_FRACTION = 0x682aec, STR_FLASH_RANGE_OF = 0x682af0, STR_FLASH_CARGO_OF = 0x682af4,
    STR_FLASH_PERCENT = 0x682af8, STR_FLASH_TERRAFORM_OPEN = 0x682afc, STR_FLASH_TERRAFORM_CLOSE = 0x682b00,
    STATE_SEE_ALL = 0x80,  // the game's state bit that shows every faction's units as the player's
};
enum { L_NO_HOME = 0x308, L_NO_MOVES = 0x9e4, L_MOVES = 0x1c, L_RANGE = 0x30c, L_CARGO = 0x360, L_DAMAGE = 0x628, L_TERRAFORM = 0x71c };
enum {
    COLOR_FLASH_RED = 0xf9, COLOR_FLASH_PLAIN = 0xfa, COLOR_FLASH_WARN = 0xfb, FLASH_ABILITIES = 29, PLAN_ALIEN_ART = 0xb,
    ORDER_TERRAFORM_FIRST = 4, ORDER_TERRAFORM_END = 0x18,
};

static void flash_color(struct game_buffer *b, int c) { buffer_set_text_color(b, c, -1, 1, 1); }
static int flash_write(struct game_buffer *b, int x, int y) { return buffer_write_l_3(b, game_str_buffer, x, y, (int)strlen(game_str_buffer)); }
static int moves_left(int veh) {
    int left = veh_speed(veh, 0) - game_vehs[veh].moves_spent;
    if (left < 0) return 0;
    return left > 999 ? 999 : left;
}

// The unit under the mouse (hover_tile_id, from the garrison's strip), drawn over the production panel on the main screen: the
// panel's frames as draw_production draws them, the unit's picture, its prototype's name, then lines as StatusWin shows a unit
// (its stats and abilities' abbreviations, its morale, and for the player's own: its home, moves, range in the air, cargo; its
// damage; its orders and a terraforming's turns). The clip put back at the end is the main Buffer's, but it is put on the window's
// own Buffer (as draw_production does).
static void UI_THIS basewin_draw_flash(struct game_basewin *bw, int flag) {
    struct game_sprite blank;
    struct font font, bold;
    sprite_ctor(&blank);
    font_ctor(&font);
    font_ctor(&bold);
    int veh = bw->hover_tile_id;
    if (veh < 0) {
        font_dtor(&bold);
        font_dtor(&font);
        sprite_close(&blank);
        return;
    }
    struct game_buffer *mb = main_buffer();
    struct ui_rect *place = &bw->rects[BW_RECT_PRODUCTION];
    struct ui_rect clip_to = *place, saved;
    memcpy(&saved, mb->clip, sizeof saved);
    buffer_set_clip(mb, &clip_to.left);
    struct game_box_frame frame;
    memcpy(&frame, game_at(FRAME_PANEL), sizeof frame);
    frame.right = NULL;
    frame.bottom_right = NULL;
    struct ui_rect r = *place;
    buffer_box_sprite(mb, &r.left, &frame);
    const struct ui_rect *q = &bw->rects[BW_RECT_QUEUE_PANEL];
    r = (struct ui_rect){q->left - 5, q->top + 5, q->right - 5, q->bottom + 5};
    frame.top_left = NULL;
    frame.top = NULL;
    frame.top_right = NULL;
    buffer_box_sprite(mb, &r.left, &frame);
    game_union_rect(&r.left, &bw->button_rect[12].left, &bw->button_rect[13].left);
    shrink(&r, -3);
    sprite_create_blank(&blank, 6, 6, *game_flat_fill);
    memcpy(&frame, game_at(FRAME_PANEL), sizeof frame);
    frame.top_left = &blank;
    frame.left = NULL;
    frame.bottom_left = NULL;
    buffer_box_sprite(mb, &r.left, &frame);
    buffer_set_clip(mb, &clip_to.left);
    r = *place;
    shrink(&r, 3);
    buffer_box_sprite(mb, &r.left, game_at(FRAME_INNER));
    shrink(&r, 3);
    font_init(&font, *game_font_face, word(SCREEN_W) == 800 ? 0xa : 0xc, 0);
    font_init(&bold, *game_font_face, 0xc, 1);

    int cx = (r.left + r.right) / 2, ytop = r.top + 0x28;
    int w4 = (r.right - r.left) * 3 / 4;
    *(int32_t *)game_at(ICON_SCALE_DIV) = 100;
    *(int32_t *)game_at(ICON_SCALE) = w4;
    game_veh_draw(mb, veh, cx - w4 / 2, ytop - w4 * 75 / 100 / 2, 1, 8, 0);
    *(int32_t *)game_at(ICON_SCALE) = -1;
    *(int32_t *)game_at(ICON_SCALE_DIV) = -1;
    r.top += 0x41;
    const struct veh *v = &game_vehs[veh];
    const struct unit_proto *proto = &game_protos[v->proto];
    game_str_buffer[0] = 0;
    cat(proto->name);
    (*game_char_upper)(game_str_buffer);
    colors_at(mb, COLORS_HEADING);
    buffer_set_font(mb, &bold, NULL, NULL, NULL);
    int y = buffer_wrap_cent_6(mb, game_str_buffer, &r.left);
    r.left += 2, r.top = y + 2, r.right -= 2, r.bottom -= 2;
    r.bottom -= font_line_height(&font);
    buffer_set_font(mb, &font, NULL, NULL, NULL);
    colors_at(mb, COLORS_FLASH);
    int x = r.left, w = r.right - r.left;
    y = r.top;
    int lh = font_line_height(&font);

    // The stats, with the abilities' abbreviations after them.
    game_str_buffer[0] = 0;
    cat(str_at(STR_FLASH_OPEN));
    game_say_stats_3(game_str_buffer, v->proto);
    for (int i = 0; i < FLASH_ABILITIES; i++) {
        if (!has_abil(v->proto, 1u << i)) continue;
        if (strlen(game_strings_get(game_strings, game_abilities[i].abbreviation)) == 0) continue;
        cat(str_at(STR_FLASH_COMMA));
        cat(game_strings_get(game_strings, game_abilities[i].abbreviation));
    }
    cat(str_at(STR_FLASH_CLOSE));
    y = buffer_wrap_cent_4(mb, game_str_buffer, x, y, w);

    int mine = *game_current_faction, see_all = *(uint8_t *)game_state & STATE_SEE_ALL;
    int show_morale;
    if (v->faction != 0 && proto->plan < 8) show_morale = 1;
    else show_morale = proto->plan == PLAN_ALIEN_ART && morale_veh(veh, 1, 0) > 1;
    if (show_morale) {
        game_str_buffer[0] = 0;
        game_say_morale_2(veh, 0);
        if (v->faction != mine && !see_all) y = buffer_wrap_cent_4(mb, game_str_buffer, x, y, w);
        else y = buffer_wrap_3(mb, game_str_buffer, x, y, w);
    }

    if (v->faction == mine || see_all) {
        game_str_buffer[0] = 0;
        if (v->home_base < 0) cat(lab(L_NO_HOME));
        else cat(game_bases[v->home_base].name);
        y = buffer_wrap_3(mb, game_str_buffer, x, y, w);
        if (v->faction == mine) {
            int left = veh_speed(veh, 0) - v->moves_spent;
            if (left <= 0) {
                label_text(L_NO_MOVES);
                flash_color(mb, COLOR_FLASH_RED);
                y = buffer_wrap_3(mb, game_str_buffer, x, y, w);
            } else {
                label_text(L_MOVES);
                cat(str_at(STR_COLON));
                int rate = game_rules_basic->move_rate_roads;
                int moves = moves_left(veh);
                cat_number(moves / rate);
                if (moves % rate) {
                    cat(str_at(STR_FLASH_SPACE));
                    cat_number(moves % rate);
                    cat(str_at(STR_FLASH_FRACTION));
                    cat_number(game_rules_basic->move_rate_roads);
                }
                y = buffer_wrap_3(mb, game_str_buffer, x, y, w);
            }
        }
        int range = game_chassis[proto->chassis].range;
        if (range != 0) {
            label_text(L_RANGE);
            cat(str_at(STR_COLON));
            int after = flash_write(mb, x, y);
            game_str_buffer[0] = 0;
            int turns = range + (moves_left(veh) == 0) - v->movement_turns;
            cat_number((veh_speed(veh, 0) * turns - v->moves_spent) / game_rules_basic->move_rate_roads);
            cat(str_at(STR_FLASH_RANGE_OF));
            cat_number(veh_speed(veh, 0) * range / game_rules_basic->move_rate_roads);
            flash_color(mb, COLOR_FLASH_PLAIN);
            if (v->movement_turns != 0 && v->movement_turns >= (range >> 1)) flash_color(mb, COLOR_FLASH_WARN);
            if (range == 1 && moves_left(veh) <= veh_speed(veh, 0) / 2) flash_color(mb, COLOR_FLASH_WARN);
            if (action_home(veh, -1)) flash_color(mb, COLOR_FLASH_RED);
            flash_write(mb, after, y);
            y += lh;
        }
        colors_at(mb, COLORS_FLASH);
        if (veh_cargo(veh)) {
            label_text(L_CARGO);
            cat(str_at(STR_COLON));
            int carried = stack_veh(veh, 0);
            cat_number(veh_cargo(veh) - carried);
            cat(str_at(STR_FLASH_CARGO_OF));
            cat_number(veh_cargo(veh));
            flash_write(mb, x, y);
            y += lh;
        }
    }
    if (v->damage) {
        label_text(L_DAMAGE);
        cat(str_at(STR_COLON));
        int after = flash_write(mb, x, y);
        flash_color(mb, COLOR_FLASH_PLAIN);
        int hp = proto->plan == 12 ? 1 : (proto->reactor < 1 ? 1 : proto->reactor > 100 ? 100 : proto->reactor) * 10;
        if (v->damage >= hp / 3) flash_color(mb, COLOR_FLASH_WARN);
        if (v->damage >= hp * 2 / 3) flash_color(mb, COLOR_FLASH_RED);
        int remaining = hp - v->damage;
        if (remaining < 0) remaining = 0;
        else if (remaining > 9999) remaining = 9999;
        game_str_buffer[0] = 0;
        cat_number((hp - remaining) * 100 / hp);
        cat(str_at(STR_FLASH_PERCENT));
        flash_write(mb, after, y);
        buffer_set_text_color(mb, word(COLORS_FLASH_HURT_A), word(COLORS_FLASH_HURT_B), 1, 1);
        y += lh;
    }
    colors_at(mb, COLORS_FLASH);
    if (v->faction == mine || see_all || (game_factions[mine].diplo_status[v->faction] & 1)) {
        game_str_buffer[0] = 0;
        game_say_orders_2(veh);
        int after = buffer_wrap_3(mb, game_str_buffer, x, y, w);
        if (v->order >= ORDER_TERRAFORM_FIRST && v->order < ORDER_TERRAFORM_END) {
            int turns = game_action_terraform(veh, v->order - ORDER_TERRAFORM_FIRST, 0);
            game_str_buffer[0] = 0;
            cat(str_at(STR_FLASH_TERRAFORM_OPEN));
            cat(lab(L_TERRAFORM));
            cat(str_at(STR_COLON));
            cat_number(turns + 1);
            cat(str_at(STR_FLASH_TERRAFORM_CLOSE));
            flash_color(mb, COLOR_FLASH_WARN);
            flash_write(mb, x, after);
        }
    }
    win_done(main_win(), flag, place);
    buffer_set_clip(&bw->buf, &saved.left);
    font_dtor(&bold);
    font_dtor(&font);
    sprite_close(&blank);
}

// ---- The input: clicks, drags and buttons --------------------------------------------------------------------------------------

// The game's functions the input reaches that are not rebuilt yet, at their addresses (so they reach whichever code is there).
enum {
    FN_FARM_CLICK = 0x40a1d0, FN_POP_CLICK = 0x40a880, FN_GARRISON_CLICK = 0x40b140, FN_FACILITIES_CLICK = 0x40c070,
    FN_QUEUE_CLICK = 0x409200, 
    FN_BASE_EDITOR = 0x41c7a0,
    FN_SET_CURSOR = 0x5ec7c0, FN_SET_CURSOR_SPRITE = 0x5ec740, FN_BUTTON_SOUND = 0x445650, FN_IN_VIEW = 0x4216f0,
    FN_CENTER = 0x515400,
};
enum {
    TUTWIN = 0x8c6e68,       // the tutorial's note, taken down by every click
    NET_PAUSED = 0x93e8c8,   // in a network game, while set the screen takes no input
    CONSOLE_OBJ = 0x9156b0,  // the console (the main map), centred on its unit when the screen closes
    IDC_ARROW = 0x7f00,
    BUTTON_17 = 17, BUTTON_DOWN = 0xa18,  // the 800-pixel screen's expenses / allocation switch, and a button's state
    L_EXPENSES_ON = 0xa4c, L_EXPENSES_OFF = 0xa50,
};
// What the drag's words hold (words_40b18): the point pressed, and the kind and id of the spot it was pressed on.
enum { W_CLOSING = 4, W_QUEUE_ADD = 5, W_QUEUE_HOVER = 6, W_PRESS_X = 11, W_PRESS_Y = 12, W_PRESS_KIND = 13, W_PRESS_ID = 14 };
// The spots' kinds: a square of the resource map, a citizen, a facility, production, a unit of the garrison or supported, a queue line.
enum { KIND_SQUARE = 0, KIND_CITIZEN = 1, KIND_FACILITY = 2, KIND_PRODUCTION = 5, KIND_GARRISON = 6, KIND_SUPPORTED = 7, KIND_QUEUE = 8 };
// The buttons' ids (on_button_clicked).
enum {
    ID_CLOSE_KEY = -2, ID_OK = 0, ID_RENAME = 1, ID_PREV = 2, ID_NEXT = 3, ID_GOV_FIRST = 4, ID_GOV_LAST = 7, ID_GOVERNOR = 8,
    ID_TAB_2 = 9, ID_TAB_0 = 10, ID_TAB_1 = 11, ID_CHANGE = 12, ID_HURRY = 13, ID_NERVE_STAPLE = 16, ID_EXPENSES = 17,
    ID_GOV_SET_A = 18, ID_GOV_SET_B = 19, ID_QUEUE = 20, ID_EDITOR = 21, ID_PROMOTE = 0x3f1, ID_DEMOTE = 0x3f2,
};

typedef void(UI_THIS *click_fn)(struct game_basewin *bw, int x, int y, int right);
typedef void(UI_THIS *spot_click_fn)(struct game_basewin *bw, int id, int x, int y, int right);
typedef void(UI_THIS *bw_fn)(struct game_basewin *bw);
typedef void(UI_THIS *bw_int_fn)(struct game_basewin *bw, int a);
typedef void(UI_THIS *win_int_fn)(void *w, int a);
typedef void(UI_THIS *win_cursor_fn)(void *w, void *sprite, int hot_x, int hot_y);
typedef int(UI_THIS *in_view_fn)(void *c, int x, int y, int margin);

static int32_t *drag(struct game_basewin *bw) { return bw->words_40b18; }
static void set_cursor(void *w, int id) { ((win_int_fn)game_at(FN_SET_CURSOR))(w, id); }
static void cursor_sprite(void *w, uint32_t sprite, int hx, int hy) { ((win_cursor_fn)game_at(FN_SET_CURSOR_SPRITE))(w, game_at(sprite), hx, hy); }
static void arrows(struct game_basewin *bw) {
    set_cursor(bw, IDC_ARROW);
    set_cursor(main_win(), IDC_ARROW);
}
enum { FARM_DX = 0x66ef24, FARM_DY = 0x66ef38 };  // the steps to a neighbouring square, by the mask's colour band (1 to 4)
// The square of the base's radius under a point of the resource map (its offset from the base as radius_move_offset numbers it),
// or -1 off the map's squares: the point's cell of the diamond grid, then the cell's mask (the Buffer at 0x40ecc) for which
// corner of the cell, if any, holds a neighbouring square.
static int UI_THIS basewin_farm_get(struct game_basewin *bw, int x, int y) {
    int dx, dy, px, py;
    if (!basewin_farm_cell(x, y, &bw->rects[BW_RECT_RES_WINDOW], &dx, &dy, &px, &py)) return -1;
    int band = (buffer_get_pixel(&bw->buffer_b, px, py) - 10) / 16;
    if (band) {
        dx += ((int32_t *)game_at(FARM_DX))[band];
        dy += ((int32_t *)game_at(FARM_DY))[band];
    }
    return radius_move_offset(dx, dy, 0x15);
}
static int farm_get(struct game_basewin *bw, int x, int y) { return basewin_farm_get(bw, x, y); }

// The window let go of the mouse, if it had it, and no longer the one under it.
static void release_capture(struct game_basewin *bw) {
    if (*game_win_capture == &bw->win) {
        *game_win_capture = NULL;
        UI_VCALL(void(UI_THIS *)(void *), bw, 0x10);
    }
    if (*game_win_hover == &bw->win) *game_win_hover = NULL;
}

// A help bubble from the labels at a point of window `w` (in its own coordinates).
static void bubble_at(void *w, const char *s, int x, int y) {
    int32_t px = x, py = y;
    ((void(UI_THIS *)(void *, int32_t *, int32_t *))game_at(0x5ed240))(w, &px, &py);
    int32_t r[4] = {px, py, px, py};
    game_win_set_bubble_text(w, s, r);
}
static void UI_THIS basewin_bubble_me_elmo2(struct game_basewin *bw, const char *s, int x, int y) { bubble_at(bw, s, x, y); }
static void UI_THIS basewin_bubble_me_elmo2_2(struct game_basewin *bw, const char *s, int x, int y) {
    (void)bw;
    bubble_at(main_win(), s, x, y);
}

// Whether the player may change the base: their own, every base while the game shows all, one of a pact partner's, or (`kind`
// 6) for any base a garrison unit.
static int may_touch(int kind) {
    int faction = (*game_current_base)->faction, me = *game_current_faction;
    return faction == me || (*game_state & STATE_SEE_ALL) || (game_factions[me].diplo_status[faction] & 1) || kind == KIND_GARRISON;
}
static int may_order(void) { return (*game_current_base)->faction == *game_current_faction || (*game_state & STATE_SEE_ALL); }
// The screen takes no input while hidden, or in a network game while paused.
static int deaf(struct game_basewin *bw) { return !win_is_visible(&bw->win) || (*game_net_multiplayer && word(NET_PAUSED)); }
// The start of every click: the tutorial's note down, a drag's cursors put back, the drag over, the mouse let go.
static void click_start(struct game_basewin *bw) {
    game_tutwin_reset(game_at(TUTWIN));
    if (bw->hover > 0) arrows(bw);
    bw->hover = -1;
    release_capture(bw);
}

// A click on the window (`right` for the right button, `twice` for the second click of a double one). A right click on a panel's
// frame shows its help bubble (the resource panel's by its tab, the governor's for alien and human factions apart, the panels of
// the allocation's and the expenses' as the screen shows them: all on a 1024-pixel one); otherwise a click on a square of the resource map or on a
// facility goes to its handler, once the base's numbers are worked out again, if the player may touch the base.
static void UI_THIS basewin_click(struct game_basewin *bw, int x, int y, int right, int twice) {
    click_start(bw);
    if (deaf(bw)) return;
    if (right) {
        struct ui_rect *r = bw->rects;
        int full = word(SCREEN_W) == 0x400, alloc = *(int32_t *)((uint8_t *)bw + EXP_ALLOC_SHOWN) != 0;
        int bubble = -1;
        if (in_box_2(x, y, &r[BW_RECT_RES_WINDOW].left)) {
            if (bw->res_tab == 0) bubble = 0xc98;
            else if (bw->res_tab == 2) bubble = 0xc20;
            else if (bw->res_tab == 1) bubble = 0xc24;
            else return;
        } else if (in_box_2(x, y, &r[BW_RECT_GOVERNOR].left)) {
            bubble = game_faction_defs[game_bases[bw->base_id].faction].rule_flags & RULE_ALIEN ? 0x1190 : 0xc74;
        } else if (in_box_2(x, y, &r[BW_RECT_FACILITY_3].left)) bubble = 0xc78;
        else if (in_box_2(x, y, &r[BW_RECT_NUTRIENT_3].left)) bubble = 0xc7c;
        else if (in_box_2(x, y, &r[BW_RECT_INEFFIC].left) && (full || !alloc)) bubble = 0xc80;
        else if (in_box_2(x, y, &bw->rect_tut_support.left) && (full || !alloc)) bubble = 0xc84;
        else if (in_box_2(x, y, bw->words_40ccc) && (full || !alloc)) bubble = 0xc88;
        else if (in_box_2(x, y, &bw->words_40cec[0]) && (full || alloc)) bubble = 0xc8c;
        else if (in_box_2(x, y, &bw->words_40cec[4]) && (full || alloc)) bubble = 0xc90;
        else if (in_box_2(x, y, &bw->words_40cec[8]) && (full || alloc)) bubble = 0xc94;
        if (bubble >= 0) {
            bubble_at(bw, lab(bubble), x, y);
            return;
        }
    }
    int id, kind;
    if (spot_check(&bw->spot_b, x, y, &id, &kind) < 0) return;
    recompute(bw);
    if (!may_touch(kind) || twice) return;
    if (kind == KIND_SQUARE) ((click_fn)game_at(FN_FARM_CLICK))(bw, x, y, right);
    else if (kind == KIND_FACILITY) ((spot_click_fn)game_at(FN_FACILITIES_CLICK))(bw, id, x, y, right);
}

// A click on the base screen's part of the main screen's panel (the citizens, the units supported, the garrison, production, the
// queue; x and y in the panel's coordinates). Right clicks on the citizens', units', garrison's and production's frames show
// their help bubbles (production's then goes on as a click). A click on the citizens' frame outside a citizen counts as one on
// a citizen; while the production picker is open only the queue takes clicks.
static void UI_THIS basewin_iface_click(struct game_basewin *bw, int x, int y, int right, int twice) {
    click_start(bw);
    if (deaf(bw)) return;
    struct ui_rect *r = bw->rects;
    // The original reads the id of a click outside every spot from its stack, unset; here it is -1 (see the header).
    int id = -1, kind;
    if (spot_check(&bw->spot_a, x, y, &id, &kind) < 0) {
        if (right) {
            if (in_box_2(x, y, &r[BW_RECT_POP].left)) return bubble_at(main_win(), lab(0xca4), x, y);
            if (in_box_2(x, y, &r[BW_RECT_SUPPORT_TAB].left)) return bubble_at(main_win(), lab(0xc9c), x, y);
            if (in_box_2(x, y, &r[BW_RECT_GARRISON].left)) return bubble_at(main_win(), lab(0xca0), x, y);
            if (in_box_2(x, y, &r[BW_RECT_PRODUCTION].left)) bubble_at(main_win(), lab(0xcd0), x, y);
        }
        if (!in_box_2(x, y, &r[BW_RECT_POP].left)) return;
        kind = KIND_CITIZEN;
    }
    if (win_is_visible((struct game_win *)bw->prodpicker) && kind != KIND_QUEUE) return;
    recompute(bw);
    if (!may_touch(kind) || twice) return;
    if (drag(bw)[W_PRESS_KIND] == KIND_SQUARE && kind == KIND_CITIZEN) id = -1;
    switch (kind) {
    case KIND_CITIZEN: ((spot_click_fn)game_at(FN_POP_CLICK))(bw, id, x, y, right); break;
    case KIND_PRODUCTION: basewin_production(bw, 0, 0); break;
    case KIND_GARRISON:
    case KIND_SUPPORTED: ((spot_click_fn)game_at(FN_GARRISON_CLICK))(bw, id, x, y, right); break;
    case KIND_QUEUE: ((spot_click_fn)game_at(FN_QUEUE_CLICK))(bw, id, x, y, right); break;
    }
}

// The press of a drag: the point kept, and if it is on a spot (a square or a citizen can be dragged), the spot's kind and id,
// with hover 0 (pressed, not moved yet). The window takes the mouse if no window has it.
static void press(struct game_basewin *bw, struct game_spot *spots, int x, int y) {
    if (bw->hover > 0) arrows(bw);
    int32_t *d = drag(bw);
    bw->hover = d[W_PRESS_KIND] = d[W_PRESS_ID] = -1;
    d[W_PRESS_X] = x;
    d[W_PRESS_Y] = y;
    if (deaf(bw)) return;
    if (!*game_win_capture) {
        *game_win_capture = &bw->win;
        *game_win_hover = NULL;
    }
    int id, kind;
    if (spot_check(spots, x, y, &id, &kind) >= 0) {
        d[W_PRESS_KIND] = kind;
        d[W_PRESS_ID] = id;
        bw->hover = 0;
    }
}
static void UI_THIS basewin_on_left_down(struct game_basewin *bw, int x, int y) { press(bw, &bw->spot_b, x, y); }
static void UI_THIS basewin_iface_left_down(void *iface, int x, int y) {
    struct game_basewin *bw = from_iface(iface);
    press(bw, &bw->spot_a, x, y);
}

// The client rectangle of a window (the Win's at 0x474).
static int32_t *client_rect(void *w) { return (int32_t *)((uint8_t *)w + 0x474); }
static void drag_cancel(struct game_basewin *bw) {
    arrows(bw);
    int32_t *d = drag(bw);
    bw->hover = d[W_PRESS_KIND] = d[W_PRESS_ID] = -1;
}

// The release: a drag (hover above 0) dropped inside the window is a click there, dropped on the main screen's panel a click
// on the panel, elsewhere nothing (the drag cancelled). The mouse is let go.
static void UI_THIS basewin_on_left_up(struct game_basewin *bw, int x, int y) {
    int32_t r[4];
    memcpy(r, client_rect(bw), sizeof r);
    if (bw->hover > 0) {
        if (in_box_2(x, y, r)) {
            UI_VCALL(void(UI_THIS *)(void *, int, int), bw, 0x4c, x, y);
        } else {
            int32_t px = x, py = y;
            win_client_to_screen_2(&bw->win, &px, &py);
            win_screen_to_client_2(main_win(), &px, &py);
            memcpy(r, client_rect(main_win()), sizeof r);
            if (in_box_2(px, py, r)) UI_VCALL(void(UI_THIS *)(void *, int, int), &bw->iface_vtable, 0xc, px, py);
            else drag_cancel(bw);
        }
    }
    release_capture(bw);
}

// The same for a press on the main screen's panel. The first test is against the window's client rectangle, with the point in
// the panel's coordinates, as the original does.
// Nothing in the game reaches it (a drop on the panel is passed to the window's own handler), so its callees are called by their
// game addresses for uirec.c's recorder; as the original, the second half converts the point into the global base screen's
// coordinates and tests that window's client rectangle, whichever window the panel belongs to.
static void UI_THIS basewin_iface_left_up(void *iface, int x, int y) {
    typedef int(UI_CDECL * in_box_fn)(int, int, const int32_t *);
    typedef void(UI_THIS * convert_fn)(void *, int32_t *, int32_t *);
    struct game_basewin *bw = from_iface(iface);
    int32_t r[4];
    memcpy(r, client_rect(bw), sizeof r);
    if (bw->hover > 0) {
        if (((in_box_fn)game_at(0x5fa7e0))(x, y, r)) {
            UI_VCALL(void(UI_THIS *)(void *, int, int), iface, 0xc, x, y);
        } else {
            int32_t px = x, py = y;
            ((convert_fn)game_at(0x5ed240))(main_win(), &px, &py);
            ((convert_fn)game_at(0x5ed2d0))(game_at(BASEWIN_BASE), &px, &py);
            memcpy(r, client_rect(game_at(BASEWIN_BASE)), sizeof r);
            if (((in_box_fn)game_at(0x5fa7e0))(px, py, r)) {
                UI_VCALL(void(UI_THIS *)(void *, int, int), bw, 0x4c, px, py);
            } else {
                ((void(UI_THIS *)(void *, int))game_at(0x5ec7c0))(bw, IDC_ARROW);
                ((void(UI_THIS *)(void *, int))game_at(0x5ec7c0))(main_win(), IDC_ARROW);
                int32_t *d = drag(bw);
                bw->hover = d[W_PRESS_KIND] = d[W_PRESS_ID] = -1;
            }
        }
    }
    release_capture(bw);
}

// The unit under the mouse no longer shown over the production panel.
static void unflash(struct game_basewin *bw) {
    bw->hover_tile_id = -1;
    bw->hover_tile_state = 0;
    recompute(bw);
    basewin_draw_production(bw, 1);
}

// A drag's move over a spot: hover 2 once it is over another spot than the one pressed (another kind, another square of the
// resource map by farm_get, another citizen), 1 while still over the same. Returns whether the drag just started (hover was 0).
static int drag_move(struct game_basewin *bw, int x, int y, int id, int kind) {
    int32_t *d = drag(bw);
    int was = bw->hover, same = 0, known = 1;
    if (d[W_PRESS_KIND] == kind && kind == KIND_SQUARE) {
        known = farm_get(bw, d[W_PRESS_X], d[W_PRESS_Y]) >= 0;
        if (known) {
            int now = farm_get(bw, x, y);
            same = farm_get(bw, d[W_PRESS_X], d[W_PRESS_Y]) == now;
        }
    } else same = id == d[W_PRESS_ID];
    bw->hover = basewin_drag_hover(was, d[W_PRESS_KIND], kind, same, known);
    return bw->hover > 0 && was == 0;
}

// The type of the specialist pressed (the base's for one of its first 16, the best one for the others).
static int pressed_specialist(struct game_basewin *bw) {
    int id = drag(bw)[W_PRESS_ID];
    if (id >= 16) return game_best_specialist();
    return (int)(((*game_current_base)->specialist_types[id >> 3] >> ((id & 7) * 4)) & 0xf);
}
static int alien_look(void) { return *game_expansion && (game_faction_defs[(*game_current_base)->faction].rule_flags & RULE_ALIEN); }

// The mouse moved over the window: the bubble taken away, the unit shown over the production panel taken away, and during a drag
// of a square or a citizen, once it leaves the spot pressed, the drag's cursor.
static void UI_THIS basewin_on_mouse_move(struct game_basewin *bw, int x, int y) {
    if (deaf(bw)) return;
    game_win_clear_bubble();
    game_win_clear_bubble();
    if (bw->hover_tile_id >= 0) unflash(bw);
    int32_t *d = drag(bw);
    if (d[W_PRESS_KIND] != KIND_SQUARE && d[W_PRESS_KIND] != KIND_CITIZEN) return;
    if (bw->hover < 0) return;
    int id, kind;
    if (spot_check(&bw->spot_b, x, y, &id, &kind) < 0) return;
    if (!drag_move(bw, x, y, id, kind)) return;
    int type = 1;
    if (d[W_PRESS_KIND] == KIND_CITIZEN && d[W_PRESS_ID] >= 0) type = pressed_specialist(bw) + 4;
    uint32_t s = basewin_drag_cursor(type, alien_look(), 0);
    cursor_sprite(bw, s, 7, 9);
    cursor_sprite(main_win(), s, 7, 9);
}

// The mouse moved over the main screen's panel: the bubble taken away; the queue's line under it marked; the unit of the
// garrison or supported under it shown over the production panel (or taken away off them); and a drag as over the window, with
// the panel's larger cursors. While the production picker is open only the queue's mark follows the mouse.
static void UI_THIS basewin_iface_mouse_move(void *iface, int x, int y) {
    struct game_basewin *bw = from_iface(iface);
    if (deaf(bw)) return;
    game_win_clear_bubble();
    game_win_clear_bubble();
    int32_t *d = drag(bw);
    int id, kind;
    int hit = spot_check(&bw->spot_a, x, y, &id, &kind);
    if (hit != -1 && kind == KIND_QUEUE) {
        d[W_QUEUE_HOVER] = id - 2;
        basewin_draw_queue(bw, 1);
    } else if (d[W_QUEUE_HOVER]) {
        d[W_QUEUE_HOVER] = 0;
        basewin_draw_queue(bw, 1);
    }
    if (win_is_visible((struct game_win *)bw->prodpicker)) return;
    if (hit == -1) {
        if (bw->hover_tile_id >= 0) unflash(bw);
        return;
    }
    if (bw->hover < 0) {
        if (kind != KIND_GARRISON && kind != KIND_SUPPORTED) {
            if (bw->hover_tile_id >= 0) unflash(bw);
            return;
        }
        if (bw->hover_tile_id == id) return;
        bw->hover_tile_id = id;
        bw->hover_tile_state = kind == KIND_SUPPORTED;
        recompute(bw);
        basewin_draw_flash(bw, 1);
        return;
    }
    if (d[W_PRESS_KIND] != KIND_SQUARE && d[W_PRESS_KIND] != KIND_CITIZEN) return;
    if (!drag_move(bw, x, y, id, kind)) return;
    int type = 1;
    if (d[W_PRESS_KIND] == KIND_CITIZEN && d[W_PRESS_ID] >= 0) {
        type = pressed_specialist(bw) + 4;
        if (type < 4) type = 1;
    }
    uint32_t s = basewin_drag_cursor(type, alien_look(), 1);
    cursor_sprite(bw, s, 0x13, 0x18);
    cursor_sprite(main_win(), s, 0x13, 0x18);
}

// The mouse left the main screen's panel: the bubble, the queue's mark and the unit shown over production taken away.
static void UI_THIS basewin_iface_mouse_leave(void *iface, int x, int y) {
    (void)x, (void)y;
    struct game_basewin *bw = from_iface(iface);
    game_win_clear_bubble();
    game_win_clear_bubble();
    if (drag(bw)[W_QUEUE_HOVER]) {
        drag(bw)[W_QUEUE_HOVER] = 0;
        basewin_draw_queue(bw, 0);
    }
    if (bw->hover_tile_id < 0) return;
    unflash(bw);
}

enum {
    GOV_ON = 0x80000000u, GOV_NEW = 0x40000000u, GOV_KEEP_FLAGS = 0x200000, GOV_PRIORITIES = 0xf000000, GOV_DEFAULTS = 0x41,
    GOV_PRODUCTION = 0x1, GOV_CITIZENS = 0x40,
};
// A base whose governor is on: if it manages production, the base's production taken as new and its queue emptied, and the
// governor's choice made; if it manages the citizens, all of them taken off their squares and set out again. The current base
// is read again after each call, as the original does.
static void gov_apply(void) {
    if (!((*game_current_base)->governor & GOV_ON)) return;
    if ((*game_current_base)->governor & GOV_PRODUCTION) {
        (*game_current_base)->state &= 0x7fffffff;
        (*game_current_base)->queue_size = 0;
        base_reset(*game_current_base_id, 1);
    }
    if ((*game_current_base)->governor & GOV_CITIZENS) {
        (*game_current_base)->worked_tiles = 0;
        (*game_current_base)->specialist_total = 0;
        (*game_current_base)->specialist_adjust = 0;
        base_compute(1);
        base_doctors();
    }
}
static void UI_CDECL basewin_gov_activate(void) { gov_apply(); }

// The screen given the focus (the tutorial's base and drone tours call it once they have the screen up): the base's numbers worked
// out again, as recompute does.
static void UI_THIS basewin_focus(struct game_basewin *bw) { recompute(bw); }

// A governor's button: `flag` one of its priorities (0x1000000 << k), or 0 for the governor itself. Unless the base is locked
// in a network game: a priority is toggled (with the base's own flags kept, 0x200000) or made the only one, and the governor is
// on with its defaults while any priority is set, off when none is; 0 turns it on. Only a human faction's base keeps it on.
// The base is let go, the screen and the main screen drawn again, and with the governor off the base's squares on the map.
static void UI_THIS basewin_gov_on(struct game_basewin *bw, uint32_t flag) {
    if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) return;
    if (flag) {
        if ((*game_current_base)->governor & GOV_KEEP_FLAGS) (*game_current_base)->governor ^= flag;
        else {
            (*game_current_base)->governor &= ~GOV_PRIORITIES;
            (*game_current_base)->governor |= flag;
        }
        if ((*game_current_base)->governor & GOV_PRIORITIES) (*game_current_base)->governor |= GOV_ON | GOV_DEFAULTS;
        else (*game_current_base)->governor &= ~GOV_ON;
    } else (*game_current_base)->governor |= GOV_ON;
    if (!(*game_human_factions & (uint8_t)(1u << (*game_current_base)->faction))) (*game_current_base)->governor &= ~GOV_ON;
    (*game_current_base)->governor &= ~GOV_NEW;
    gov_apply();
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
    vredraw(bw);
    game_graphic_win_redraw(main_win());
    if (!((*game_current_base)->governor & GOV_ON)) game_draw_radius((*game_current_base)->x, (*game_current_base)->y, 2, 2);
}

enum { POP_CHECKS = 0x9bc06c, FN_POP_CHECKS = 0x5bf3f0, STR_GOVERNOR = 0x682c4c, GOV_POP_FLAGS = 0x41, BASES_WIN = 0x7ae820 };
// The governor's flags in the order of the settings popup's boxes.
static const uint32_t gov_boxes[19] = {
    0x80000000, 0x200000, 0x80, 0x40, 0x1, 0x400000, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x80000, 0x800000, 0x100000,
    0x8000, 0x20000, 0x10000, 0x40000, 0x20,
};
// The governor's settings (the arrows beside GOVERNOR): for a base the player may order (else 1), the governor's flags shown as
// the popup's boxes; once the base is locked, the boxes chosen (cancelled: 1) become its flags, its priorities kept, and the
// faction's flags for new bases. Unless `quiet`, a governor that is on applies them at once (gov_apply), and the base's squares
// are drawn again on the map unless it manages production. The base let go, the screen and the bases' list drawn again; 0.
static int UI_THIS basewin_governor(struct game_basewin *bw, int quiet) {
    recompute(bw);
    if (game_bases[bw->base_id].faction != *game_current_faction && !(*game_state & STATE_SEE_ALL)) return 1;
    int faction = (*game_current_base)->faction;
    uint32_t boxes = 0, gov = (*game_current_base)->governor;
    for (int k = 0; k < 19; k++)
        if (gov & gov_boxes[k]) boxes |= 1u << k;
    *(uint32_t *)game_at(POP_CHECKS) = boxes;
    game_parse_says(0, (*game_current_base)->name, -1, -1);
    if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) return 1;
    if (((int (*)(char *, int, int))game_at(FN_POP_CHECKS))(text(STR_GOVERNOR), GOV_POP_FLAGS, 0) < 0) {
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
        return 1;
    }
    (*game_current_base)->governor &= GOV_PRIORITIES;
    boxes = *(uint32_t *)game_at(POP_CHECKS);
    for (int k = 0; k < 19; k++)
        if (boxes & (1u << k)) (*game_current_base)->governor |= gov_boxes[k];
    game_factions[faction].base_governor_adv = (*game_current_base)->governor;
    if (!quiet) {
        gov_apply();
        gov = (*game_current_base)->governor;
        if (!(gov & GOV_ON) || !(gov & GOV_PRODUCTION))
            game_draw_radius((*game_current_base)->x, (*game_current_base)->y, 2, 2);
    }
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
    vredraw(bw);
    game_graphic_win_redraw(game_at(BASES_WIN));
    return 0;
}

// The tutorial's notes the screen can bring up, and what they need (TutWin's functions, at their addresses).
enum {
    FN_TUT_CHECK = 0x4ba5f0, FN_TUT_CHECK2 = 0x4ba650, FN_TUT_RECT = 0x4bc5f0, FN_TUT_WIN = 0x4bdfe0, FN_TUT_NOTE = 0x4ba870,
    FN_PUMP = 0x51f2c0, FX = 0x749cf8, FX_OPEN = 0xf, AMBIENCE_BASE = 0x1e, TUT_TOUR = 0x8cc228, BASE_STATE_SEEN = 0x10,
    FACTION_TUTORIAL_BASE = 0x105c, MAP_WINS = 0x7d3c3c, QUITTING = 0x9b2068,
    STR_TUT_FIRST = 0x682c78, STR_TUT_RIOT = 0x682c84, STR_TUT_STARVING = 0x682c90, STR_TUT_MINERALS = 0x682c9c,
    STR_TUT_FORMER_SEA = 0x682ca4, STR_TUT_FORMER_LAND = 0x682cb4, STR_TUT_INEFFIC = 0x682cc0, STR_TUT_INEFFIC_HQ = 0x682cd0,
    TUT_FIRST = 2, TUT_RIOT = 0x10, TUT_STARVING = 0x20, TUT_MINERALS = 0x200, TUT_FORMER = 0x40, TUT_INEFFIC = 0x400,
    TUT_INEFFIC_HQ = 0x80, FAC_HQ = 1,
};
typedef int(UI_CDECL *tut_check_fn)(int bit);
typedef void(UI_THIS *tut_rect_fn)(void *tw, const int32_t *rect, int32_t *x, int32_t *y);
typedef int(UI_THIS *tut_win_fn)(void *tw, void *win, const char *label, int x, int y, void *sprite, int mode, int rx, int ry);
typedef int(UI_THIS *tut_note_fn)(void *tw, const int32_t *rect, const char *label, int mode);

static int tut_check(uint32_t fn, int bit) { return ((tut_check_fn)game_at(fn))(bit); }
static void tut_name(void) { game_parse_says(0, (*game_current_base)->name, -1, -1); }
static void tut_note(const struct ui_rect *r, uint32_t label) { ((tut_note_fn)game_at(FN_TUT_NOTE))(game_at(TUTWIN), &r->left, text(label), 0); }
// A note pointing at the governor's button in the first map window.
static void tut_win(struct game_basewin *bw, uint32_t label) {
    int32_t x, y;
    ((tut_rect_fn)game_at(FN_TUT_RECT))(game_at(TUTWIN), &bw->button_rect[BW_BUTTON_GOVERNOR].left, &x, &y);
    uint8_t *w = *(uint8_t **)game_at(MAP_WINS);
    void *parent = w ? w + ((int32_t *)*(void **)w)[1] : NULL;
    ((tut_win_fn)game_at(FN_TUT_WIN))(game_at(TUTWIN), parent, text(label), x, y, NULL, 0x100, -1, -1);
}

// The tutorial's note for the base just opened, the first due of: the first base, a drone riot, starving with specialists,
// too few minerals for the units, too few formers, and inefficiency (with or without a headquarters).
static void zoom_notes(struct game_basewin *bw) {
    int me = *game_current_faction;
    if ((*game_current_base)->faction == me && ((int32_t *)&game_factions[me])[FACTION_TUTORIAL_BASE / 4] == 1) {
        if (tut_check(FN_TUT_CHECK, TUT_FIRST)) {
            *(int32_t *)game_at(TUT_TOUR) = 1;
            tut_name();
            tut_win(bw, STR_TUT_FIRST);
            return;
        }
    }
    struct base *b = *game_current_base;
    if ((b->state & BASE_STATE_DRONE_RIOT) && tut_check(FN_TUT_CHECK2, TUT_RIOT) &&
        ((*game_current_base)->governor & 0x80000040u) != 0x80000040u) {
        *(int32_t *)game_at(TUT_TOUR) = 6;
        tut_name();
        tut_win(bw, STR_TUT_RIOT);
        return;
    }
    if ((*game_current_base)->surplus[0] < 0 && tut_check(FN_TUT_CHECK2, TUT_STARVING) && (*game_current_base)->specialist_total &&
        ((*game_current_base)->governor & 0x80000040u) != 0x80000040u) {
        tut_name();
        tut_note(&bw->rects[BW_RECT_RES_WINDOW], STR_TUT_STARVING);
        return;
    }
    b = *game_current_base;
    int pop = b->pop_size, minerals = b->surplus[1];
    if (minerals < (pop + 1) / 2 && *game_base_forces_upkeep >= 1 && (pop >= 4 || minerals <= 0)) {
        if (tut_check(FN_TUT_CHECK2, TUT_MINERALS)) {
            tut_name();
            tut_note(&bw->rect_tut_support, STR_TUT_MINERALS);
            return;
        }
    }
    b = *game_current_base;
    if (b->surplus[1] <= 1 && *game_base_forces_upkeep < b->pop_size / 2 && b->pop_size >= 3) {
        if (tut_check(FN_TUT_CHECK2, TUT_FORMER)) {
            tut_name();
            b = *game_current_base;
            int land = ((*game_map)[b->y * *game_map_half_width + b->x / 2].climate & 0xe0) >= 0x60;
            tut_note(&bw->rect_tut_support, land ? STR_TUT_FORMER_LAND : STR_TUT_FORMER_SEA);
            return;
        }
    }
    b = *game_current_base;
    if (b->inefficiency[2] <= b->surplus[2] || (b->governor & GOV_ON)) return;
    int hq = 0;
    for (int i = 0; i < *game_base_count; i++) {
        if (game_bases[i].faction != (*game_current_base)->faction) continue;
        int offset;
        uint32_t mask;
        bitmask(FAC_HQ, &offset, &mask);
        if (game_bases[i].facilities_built[offset] & (uint8_t)mask) {
            hq = 1;
            break;
        }
    }
    if (!hq && tut_check(FN_TUT_CHECK2, TUT_INEFFIC)) {
        tut_name();
        basewin_draw_expenses(bw, 2);
        tut_note(&bw->rects[BW_RECT_INEFFIC], STR_TUT_INEFFIC);
        return;
    }
    if (tut_check(FN_TUT_CHECK2, TUT_INEFFIC_HQ)) {
        tut_name();
        basewin_draw_expenses(bw, 2);
        tut_note(&bw->rects[BW_RECT_INEFFIC], STR_TUT_INEFFIC_HQ);
    }
}

// The screen opened on base `id` (or shown again for it): the base's numbers worked out, its "seen" flag cleared, the lists at
// their tops, what it builds kept, the opening sound and the base's ambience, the window shown (or drawn again) and the main
// screen drawn, a tutorial's note if one is due; with `modal`, the game's messages pumped until the screen closes.
static void UI_THIS basewin_zoom(struct game_basewin *bw, int id, int modal) {
    bw->hover_tile_id = -1;
    game_tutwin_reset(game_at(TUTWIN));
    bw->base_id = id;
    *(int32_t *)game_at(0x689374) = -1;
    recompute(bw);
    (*game_current_base)->state &= ~BASE_STATE_SEEN;
    int32_t *d = drag(bw);
    d[W_CLOSING] = 1;
    bw->facility_scroll = 0;
    bw->support_scroll = 0;
    d[0] = 1;
    d[7] = (*game_current_base)->queue[0];
    game_fx_play(game_at(FX), FX_OPEN);
    game_ambience(AMBIENCE_BASE);
    if (!win_is_visible(&bw->win)) vshow(bw, 0);
    else vredraw(bw);
    game_graphic_win_redraw(main_win());
    bw->f1e670 = 0;
    zoom_notes(bw);
    if (!modal || !d[W_CLOSING]) return;
    while (win_is_visible(&bw->win) && !word(QUITTING)) {
        ((void (*)(void))game_at(FN_PUMP))();
        if (!d[W_CLOSING]) break;
    }
}

// The screen pointed at base `id` without being opened (the main screen's base keys and menus, before production, hurry or the
// governor): while it is shown, as zoom; otherwise only the base made current, its numbers worked out and what it builds kept.
static void UI_THIS basewin_soft_zoom(struct game_basewin *bw, int id) {
    if (win_is_visible(&bw->win)) {
        basewin_zoom(bw, id, 0);
        return;
    }
    bw->base_id = id;
    *(int32_t *)game_at(0x689374) = -1;
    recompute(bw);
    drag(bw)[7] = game_bases[id].queue[0];
}

enum {
    MSG_STAPLE = 0x2414,
    STR_STAPLE_POLICE_ALIEN = 0x682cec, PIC_STAPLE_POLICE_ALIEN = 0x682ce0, STR_STAPLE_POLICE = 0x682d10, PIC_STAPLE_POLICE = 0x682d00,
    STR_STAPLE_AGAIN_ALIEN = 0x682d34, PIC_STAPLE_AGAIN_ALIEN = 0x682d24, STR_STAPLE_AGAIN = 0x682d54, PIC_STAPLE_AGAIN = 0x682d44,
    STR_STAPLE_ASK_ALIEN = 0x682d74, PIC_STAPLE_ASK_ALIEN = 0x682d64, STR_STAPLE_ASK = 0x682d90, PIC_STAPLE_ASK = 0x682d80,
};
static int staple_pop(int alien, uint32_t label_alien, uint32_t pic_alien, uint32_t label, uint32_t pic) {
    return game_popp(*game_script_file, text(alien ? label_alien : label), 0, text(alien ? pic_alien : pic), 0);
}
// The nerve stapling button: for a base the player may order, refused (a message) when the faction's police rating (2 more with
// a Brood Pit) is below 0 or the base is stapled already; otherwise, once the base is locked, asked, and if the player
// agrees the base stapled (in a network game, the order sent instead). The alien factions have messages of their own.
static void UI_THIS basewin_nerve_staple(struct game_basewin *bw) {
    recompute(bw);
    if (game_bases[bw->base_id].faction != *game_current_faction && !(*game_state & STATE_SEE_ALL)) return;
    int faction = (*game_current_base)->faction;
    game_parse_says(0, (*game_current_base)->name, -1, -1);
    int alien = (game_faction_defs[faction].rule_flags & RULE_ALIEN) != 0;
    if (game_factions[faction].se[SE_POLICE] + has_fac(FAC_BROOD_PIT, *game_current_base_id, 0) * 2 < 0) {
        staple_pop(alien, STR_STAPLE_POLICE_ALIEN, PIC_STAPLE_POLICE_ALIEN, STR_STAPLE_POLICE, PIC_STAPLE_POLICE);
        return;
    }
    if ((*game_current_base)->nerve_staple_turns) {
        staple_pop(alien, STR_STAPLE_AGAIN_ALIEN, PIC_STAPLE_AGAIN_ALIEN, STR_STAPLE_AGAIN, PIC_STAPLE_AGAIN);
        return;
    }
    if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) return;
    if (staple_pop(alien, STR_STAPLE_ASK_ALIEN, PIC_STAPLE_ASK_ALIEN, STR_STAPLE_ASK, PIC_STAPLE_ASK)) {
        if (*game_net_multiplayer) {
            game_message_data(MSG_STAPLE, 0, *game_current_base_id, 0, 0, 0);
            game_net_await_exec(game_net_daemon, 1);
        } else action_staple(*game_current_base_id);
    }
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
}

enum { STR_RENAME = 0x682c70, NAME_LEN = 0x18, TREATY_ANY = 0x7 };
// RENAME: for a base the player may order and can lock, its new name asked; a base the player took from another faction (not
// human, in a game not played over the network) renamed angers that faction, and if it is in a treaty or pact with the player and
// wants revenge, one time in two it resolves to betray the player. The base let go, its name drawn again and its squares
// on the map.
static void UI_THIS basewin_rename(struct game_basewin *bw) {
    recompute(bw);
    if (!may_order()) return;
    int locked = game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1);
    if (locked) return;
    game_parse_says(locked, (*game_current_base)->name, -1, -1);
    if (game_x_pop_ask(text(STR_RENAME), NAME_LEN, (*game_current_base)->name, 0, 0)) {
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
        return;
    }
    strcpy((*game_current_base)->name, game_parse_text);
    struct base *b = *game_current_base;
    int me = *game_current_faction, former = b->faction_former;
    if (b->faction == me && former != me && !(*game_human_factions & (uint8_t)(1u << former)) && !*game_net_multiplayer) {
        cause_friction(former, me, 3);
        former = (*game_current_base)->faction_former;
        uint32_t st = game_factions[former].diplo_status[*game_current_faction];
        if ((st & TREATY_ANY) && (st & TREATY_WANT_REVENGE) && !game_random(0, 2))
            game_set_treaty((*game_current_base)->faction_former, *game_current_faction, TREATY_SHALL_BETRAY, 1);
    }
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
    basewin_draw_info(bw, 1);
    game_draw_radius((*game_current_base)->x, (*game_current_base)->y, 3, 2);
}

enum { STR_NO_PREV = 0x682c58, STR_NO_NEXT = 0x682c64 };
// The arrows at the ends of the base's name: the faction's base before (`dir` -1) or after (1) this one by name (compared
// without case, as the game does), wrapping round to the last or the first; the screen then shown for it. Only for a base the
// player may order, and not while a network game's turn is being run (a message instead).
static void step_base(struct game_basewin *bw, int dir) {
    set_base(bw->base_id);
    if (!may_order()) return;
    if (*game_control_turn) {
        game_x_pop(text(dir < 0 ? STR_NO_PREV : STR_NO_NEXT), 0);
        return;
    }
    int best = -1, wrap = bw->base_id;
    const char *best_name = NULL, *wrap_name = game_bases[bw->base_id].name;
    for (int i = 0; i < *game_base_count; i++) {
        if (i == bw->base_id || game_bases[i].faction != game_bases[bw->base_id].faction) continue;
        const char *name = game_bases[i].name, *here = game_bases[bw->base_id].name;
        if (game_stricmp(name, here) * dir > 0 && (best < 0 || game_stricmp(name, best_name) * dir < 0)) best = i, best_name = name;
        if (game_stricmp(name, wrap_name) * dir < 0) wrap = i, wrap_name = name;
    }
    int id = best >= 0 ? best : wrap;
    bw->base_id = id;
    basewin_zoom(bw, id, 0);
}
static void UI_THIS basewin_prev(struct game_basewin *bw) { step_base(bw, -1); }
static void UI_THIS basewin_next(struct game_basewin *bw) { step_base(bw, 1); }

// The screen closed (OK, or the console's keys): its timer stopped, the main screen's panel given back, everything drawn; and if
// the screen was up while the console moves a unit, the main map centred on the unit unless it is 2 squares or more inside the
// view. (The original inlines the view's test, MapWin's 0x4216f0, here and calls it from on_button_clicked's copy.)
static void UI_THIS basewin_exit(struct game_basewin *bw) {
    int shown = win_is_visible((struct game_win *)game_at(BASEWIN_BASE));
    drag(bw)[W_CLOSING] = 0;
    time_stop(&bw->timer);
    if (win_is_visible((struct game_win *)game_at(BASEWIN_BASE))) game_release_iface_mode(game_at(BASEWIN_BASE + 0xa14));
    game_do_all_draws();
    if (!shown || !*game_console_veh_mode) return;
    int v = *game_veh_ref_map_1;
    if (v < 0) return;
    if (!((in_view_fn)game_at(FN_IN_VIEW))(game_at(CONSOLE_OBJ), game_vehs[v].x, game_vehs[v].y, 2))
        ((bw_fn)game_at(FN_CENTER))(game_at(CONSOLE_OBJ));
}

// The rest of the game's calls on the screen, made while it may be up: each does nothing unless it is.

// The base's numbers worked out again (for the main screen's view) and the screen and the main interface drawn again. The
// argument is not used.
static void UI_THIS basewin_recompute(struct game_basewin *bw, int unused) {
    (void)unused;
    if (!win_is_visible(&bw->win)) return;
    set_base(bw->base_id);
    base_compute(1);
    vredraw(bw);
    game_graphic_win_redraw(game_main_interface);
}

// A base is gone: the screen's base number is moved down if it was after it; if it was the screen's own, the screen is closed
// as by its OK (the timer stopped, the panel given back, everything drawn and the main map centred on the console's unit).
static void UI_THIS basewin_base_killed(struct game_basewin *bw, int id) {
    if (!win_is_visible(&bw->win)) return;
    int after = basewin_after_kill(bw->base_id, id);
    if (after >= 0) bw->base_id = after;
    else basewin_exit(bw);
}

// Something changed at a base: when it is the screen's, its numbers are worked out again and it is drawn again.
static void UI_THIS basewin_check_base(struct game_basewin *bw, int id) {
    if (!win_is_visible(&bw->win) || id != bw->base_id) return;
    base_compute(1);
    vredraw(bw);
    game_graphic_win_redraw(game_main_interface);
}

// Something changed at square (x, y): the same, when the screen's base is no more than `range` squares away.
static void UI_THIS basewin_check_loc(struct game_basewin *bw, int x, int y, int range) {
    if (!win_is_visible(&bw->win)) return;
    struct base *b = &game_bases[bw->base_id];
    if (vector_dist(x, y, b->x, b->y) > range) return;
    base_compute(1);
    vredraw(bw);
    game_graphic_win_redraw(game_main_interface);
}

// A unit changed: when it stands on the screen's base or is supported by it, the base's numbers are worked out again and the
// screen is drawn again (not the main interface).
static void UI_THIS basewin_check_veh(struct game_basewin *bw, int veh) {
    if (!win_is_visible(&bw->win)) return;
    struct base *b = &game_bases[bw->base_id];
    struct veh *v = &game_vehs[veh];
    if (!basewin_veh_concerns(v->x, v->y, v->home_base, b->x, b->y, bw->base_id)) return;
    base_compute(1);
    vredraw(bw);
}

// A button of the screen (or of the panel): the base's numbers worked out again and the tutorial's note taken down; then, while
// the base screen is the screen shown, the click's sound and the button's action. The governor's buttons, nerve stapling and
// the base editor are only for a base the player may order.
static void UI_THIS basewin_on_button_clicked(struct game_basewin *bw, int id) {
    recompute(bw);
    game_tutwin_reset(game_at(TUTWIN));
    if (((int32_t *)game_at(MODE_TABLE))[word(MODE_INDEX)] != MODE_BASE) return;
    ((void (*)(void))game_at(FN_BUTTON_SOUND))();
    struct base *b = *game_current_base;
    switch (id) {
    case ID_PROMOTE: {
        int v = veh_at(b->x, b->y);
        if (v < 0) return;
        while (game_vehs[v].next_in_stack >= 0) v = game_vehs[v].next_in_stack;
        veh_promote(v);
        vredraw(bw);
        return;
    }
    case ID_DEMOTE: {
        int v = veh_at(b->x, b->y);
        if (v < 0) return;
        veh_demote(v);
        vredraw(bw);
        return;
    }
    case ID_CLOSE_KEY:
    case ID_OK: basewin_exit(bw); return;
    case ID_RENAME: basewin_rename(bw); return;
    case ID_PREV: basewin_prev(bw); return;
    case ID_NEXT: basewin_next(bw); return;
    case ID_GOV_FIRST:
    case ID_GOV_FIRST + 1:
    case ID_GOV_FIRST + 2:
    case ID_GOV_LAST:
        if (may_order()) basewin_gov_on(bw, 0x1000000u << (id - ID_GOV_FIRST));
        return;
    case ID_GOVERNOR:
        if (!may_order()) return;
        if (b->governor & 0x80000000u) {
            b->governor &= 0x7fffffffu;
            vredraw(bw);
            game_graphic_win_redraw(main_win());
        } else basewin_gov_on(bw, 0);
        return;
    case ID_TAB_2:
    case ID_TAB_0:
    case ID_TAB_1: {
        int tab = id == ID_TAB_2 ? 2 : id == ID_TAB_0 ? 0 : 1;
        if (bw->res_tab == tab) return;
        bw->res_tab = tab;
        vredraw(bw);
        return;
    }
    case ID_CHANGE: basewin_production(bw, 0, 0); return;
    case ID_HURRY: basewin_hurry(bw); return;
    case ID_NERVE_STAPLE:
        if (may_order()) basewin_nerve_staple(bw);
        return;
    case ID_EXPENSES: {
        struct game_flat_button *sw = &bw->button[BUTTON_17];
        int on = *(int32_t *)((uint8_t *)bw + EXP_ALLOC_SHOWN) != 0;
        game_str_buffer[0] = 0;
        strcat(game_str_buffer, lab(on ? L_EXPENSES_ON : L_EXPENSES_OFF));
        (*game_char_upper)(game_str_buffer);
        base_button_set_name(&sw->base, game_str_buffer);
        button_set(&sw->base, !on);
        basewin_draw_expenses(bw, 1);
        return;
    }
    case ID_GOV_SET_A:
    case ID_GOV_SET_B:
        if (may_order()) basewin_governor(bw, 0);
        return;
    case ID_QUEUE: {
        int32_t *d = drag(bw);
        d[W_QUEUE_ADD] = b->queue_size + 1;
        if (d[W_QUEUE_ADD] >= 10) d[W_QUEUE_ADD] = 9;
        basewin_draw_queue(bw, 1);
        if (!win_is_visible((struct game_win *)bw->prodpicker)) basewin_production(bw, d[W_QUEUE_ADD], 0);
        return;
    }
    case ID_EDITOR:
        if (may_order()) ((bw_fn)game_at(FN_BASE_EDITOR))(bw);
        return;
    }
}

// ---- The window's input ------------------------------------------------------------------------------------------------------

// The screen's keys are the console's.
static int UI_THIS basewin_on_key_click(struct game_basewin *bw, int key, int aux) {
    (void)bw;
    return ((int(UI_THIS *)(void *, int, int))game_console_on_key_click)(game_at(CONSOLE), key, aux);
}

static void UI_THIS basewin_on_left_click(struct game_basewin *bw, int x, int y) { basewin_click(bw, x, y, 0, 0); }
static void UI_THIS basewin_on_right_click(struct game_basewin *bw, int x, int y) { basewin_click(bw, x, y, 1, 0); }
// (The handlers below that uirec.c's sweep checks call their callees by the game's addresses, as the originals do, so
// that its recorders see the calls; the hooks there lead to the same functions.)
static void UI_THIS basewin_on_left_double_click(struct game_basewin *bw, int x, int y) {
    ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x4165d0))(bw, x, y, 0, 1);
}

// The mouse left the window: the help bubble taken away (twice, as the original does).
static void UI_THIS basewin_on_mouse_leave(struct game_basewin *bw, int x, int y) {
    (void)bw, (void)x, (void)y;
    game_win_clear_bubble();
    game_win_clear_bubble();
}

// The facility list's Scroll (id 1) moved: the list's first line kept and the list drawn again.
static void UI_THIS basewin_on_scrolled(struct game_basewin *bw, int id, int pos) {
    if (id != 1) return;
    bw->facility_scroll = pos;
    ((void(UI_THIS *)(void *, int))game_at(0x40fcc0))(bw, 1);
}

static void UI_THIS basewin_on_scrolling(struct game_basewin *bw, int id, int pos) {
    UI_VCALL(void(UI_THIS *)(void *, int, int), bw, VT_SCROLLED, id, pos);
}

static void UI_THIS basewin_on_button_toggled(struct game_basewin *bw, int a, int b) { (void)bw, (void)a, (void)b; }

// ---- The sub interface's input (this is the sub interface, 0xa14 into the window) ----------------------------------------------

// The supported units' Scroll (id 2) moved: their first kept and the panel drawn again.
static void UI_THIS basewin_iface_scrolled(void *iface, int id, int pos) {
    if (id != 2) return;
    struct game_basewin *bw = from_iface(iface);
    bw->support_scroll = pos;
    ((void(UI_THIS *)(void *, int))game_at(0x40c850))(bw, 1);
}

// Passed to the sub interface's own scrolled (its slot 4).
static void UI_THIS basewin_iface_scrolling(void *iface, int id, int pos) { UI_VCALL(void(UI_THIS *)(void *, int, int), iface, 0x4, id, pos); }

static void UI_THIS basewin_iface_left_click(void *iface, int x, int y) { basewin_iface_click(from_iface(iface), x, y, 0, 0); }
static void UI_THIS basewin_iface_right_click(void *iface, int x, int y) { basewin_iface_click(from_iface(iface), x, y, 1, 0); }
static void UI_THIS basewin_iface_left_double_click(void *iface, int x, int y) {
    ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x4160f0))(from_iface(iface), x, y, 0, 1);
}
static void UI_THIS basewin_iface_right_double_click(void *iface, int x, int y) {
    ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x4160f0))(from_iface(iface), x, y, 1, 1);
}
static void UI_THIS basewin_iface_nothing_2(void *iface, int a, int b) { (void)iface, (void)a, (void)b; }

// A button on the main screen's panel was clicked or toggled: the window's own handlers take it.
static void UI_THIS basewin_iface_button_clicked(void *iface, int id) {
    struct game_basewin *bw = from_iface(iface);
    UI_VCALL(void(UI_THIS *)(void *, int), bw, VT_BUTTON_CLICKED, id);
}

static void UI_THIS basewin_iface_button_toggled(void *iface, int a, int b) {
    struct game_basewin *bw = from_iface(iface);
    UI_VCALL(void(UI_THIS *)(void *, int, int), bw, VT_BUTTON_TOGGLED, a, b);
}

// ---- The panels' click handlers ------------------------------------------------------------------------------------------------

// The screen drawn again over the base's numbers worked out afresh (with the citizens put to work), if it is shown, and the main
// screen's panel with it.
static void redraw_worked(struct game_basewin *bw) {
    if (!win_is_visible(&bw->win)) return;
    set_base(bw->base_id);
    base_compute(1);
    vredraw(bw);
    game_graphic_win_redraw(main_win());
}

// The type of the base's specialist `i` (its first 16 are kept four bits each; the original reads and writes them by a signed
// shift, so an index of -1 reaches the top four bits of the word before).
static int32_t *specialist_word(struct base *b, int i) { return (int32_t *)b->specialist_types + (i >> 3); }
static int nibble_type(struct base *b, int i) { return (*specialist_word(b, i) >> ((i & 7) * 4)) & 0xf; }
static void set_specialist(struct base *b, int i, int type) {
    int shift = (i & 7) * 4;
    *specialist_word(b, i) &= ~(0xf << shift);
    *specialist_word(b, i) |= type << shift;
}

enum {
    STR_FARM_CLICK = 0x682870, STR_FARM_LOG = 0x68287c,
    GOV_MANAGE_CITIZENS = 0x40,  // the governor's own choice of the worked squares, given up by a change by hand
    GOV_EXPLORE = 0x1000000, GOV_DISCOVER = 0x2000000, GOV_BUILD = 0x4000000, GOV_CONQUER = 0x8000000,
    BEST_NONE = 999,
};
static int clamp99(int v) { return v < 1 ? 1 : v > 99 ? 99 : v; }

// The worked square a citizen is taken from when a square is clicked and the base has no specialist: the one whose yields count
// least by the base's needs (nutrients against the surplus over what the citizens eat, minerals against the surplus over the
// units' upkeep, energy against its intake), weighted by the faction's priorities (a human's governor's, or the AI's), or 0.
static int least_square(int faction) {
    struct base *b = *game_current_base;
    int fight, growth, tech, wealth, power;
    uint32_t gov = b->governor;
    if ((*game_human_factions & (uint8_t)(1u << faction)) && (gov & GOV_ON)) {
        growth = (gov & GOV_EXPLORE) != 0, tech = (gov & GOV_DISCOVER) != 0;
        wealth = (gov & GOV_BUILD) != 0, power = (gov & GOV_CONQUER) != 0;
        if (power) fight = 1;
        else if (growth) fight = 0;
        else if (!tech && !wealth) fight = game_factions[faction].ai_fight;
        else fight = -1;
    } else {
        struct faction_data *f = &game_factions[faction];
        growth = f->ai_growth, tech = f->ai_tech, wealth = f->ai_wealth, power = f->ai_power, fight = f->ai_fight;
    }
    int best = BEST_NONE, best_i = 0;
    for (int i = 1; i < 21; i++) {
        b = *game_current_base;
        int x = game_radius_x[i] + b->x, w = *game_map_width;
        if (!(*game_map_flat & 1)) {
            if (x < 0) x += w;
            else if (x >= w) x -= w;
        }
        int y = game_radius_y[i] + b->y;
        if (y < 0 || y >= *game_map_height || x < 0 || x >= w || !(b->worked_tiles & (1u << i))) continue;
        int d = clamp99(b->intake_2[RESOURCE_NUTRIENT] - b->pop_size * game_rules_basic->nutrient_intake_citizen);
        int score = resource_yield(RESOURCE_NUTRIENT, faction, *game_current_base_id, x, y) * (growth + 3) * 4 / d;
        d = clamp99((*game_current_base)->intake_2[RESOURCE_MINERAL] - *game_base_forces_upkeep);
        score += resource_yield(RESOURCE_MINERAL, faction, *game_current_base_id, x, y) * (fight + power + 4) *
                 (*game_current_base)->pop_size / d;
        d = clamp99((*game_current_base)->intake_2[RESOURCE_ENERGY]);
        score += resource_yield(RESOURCE_ENERGY, faction, *game_current_base_id, x, y) * (*game_current_base)->pop_size *
                 (wealth + tech + 2) / d;
        if (score < best) best = score, best_i = i;
    }
    return best_i;
}

// farm_click (0x40a1d0): a click on the resource map's square under (x, y) (either button), or a drag dropped there, on the
// RESOURCE tab, for the player's base (or any while the game shows all). A square dragged onto another moves its worker; a
// citizen dragged onto a free square goes to work there (the specialists after it moved up a place); a click on the base's own
// square takes every citizen off (the base puts them back to work); on a worked square makes its worker a specialist (the best
// type); on a free square that can be worked puts a specialist to work there or, with none, the citizen of the worked square
// that counts least (least_square). The governor stops managing the citizens. Afterwards the screen is drawn again; a change
// is logged. The base is locked meanwhile. A drag from the base's own square does nothing.
static void UI_THIS basewin_farm_click(struct game_basewin *bw, int x, int y, int right) {
    (void)right;  // the original pops it but never reads it
    recompute(bw);
    int faction = (*game_current_base)->faction;
    if (faction != *game_current_faction && !(*game_state & STATE_SEE_ALL)) return;
    if (bw->res_tab) return;
    int32_t *d = drag(bw);
    int from = -1;
    if (!d[W_PRESS_KIND]) from = farm_get(bw, d[W_PRESS_X], d[W_PRESS_Y]);
    int to = farm_get(bw, x, y);
    if (from == to) from = -1;
    else if (from == 0) return;
    if (to < 0) return;
    if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) return;
    game_log_say5(text(STR_FARM_CLICK), (*game_current_base)->name, to, 0, 0);
    struct base *b = *game_current_base;
    if (b->governor & GOV_MANAGE_CITIZENS) b->governor &= ~GOV_MANAGE_CITIZENS;
    uint32_t mask = 1u << to;
    if (d[W_PRESS_KIND] == KIND_CITIZEN) {
        if (b->worked_tiles & mask) goto unchanged;
        b->worked_tiles |= mask;
        for (int i = d[W_PRESS_ID]; i < (*game_current_base)->specialist_total; i++) {
            int type = i + 1 < 16 ? nibble_type(*game_current_base, i + 1) : game_best_specialist();
            if (i + 1 < 17) set_specialist(*game_current_base, i, type);
        }
        b = *game_current_base;
        if (b->specialist_total) b->specialist_total--;
    } else if (from > 0) {
        uint32_t was = 1u << from;
        if (!(b->worked_tiles & was) || (b->worked_tiles & mask)) goto unchanged;
        b->worked_tiles &= ~was;
        (*game_current_base)->worked_tiles |= mask;
    } else if (!to) {
        b->worked_tiles = 0;
        (*game_current_base)->specialist_total = 0;
        (*game_current_base)->specialist_adjust = 0;
    } else if (b->worked_tiles & mask) {
        b->worked_tiles &= ~mask;
        int type = game_best_specialist();
        b = *game_current_base;
        if (b->specialist_total < 16) set_specialist(b, b->specialist_total, type);
        b->specialist_total++;
    } else {
        if (game_base_square_flags[to]) goto unchanged;
        if (b->specialist_total) b->specialist_total--;
        else {
            int least = least_square(faction);
            if (!least) goto unchanged;
            b = *game_current_base;
            b->worked_tiles &= ~(1u << least);
        }
        (*game_current_base)->worked_tiles |= mask;
    }
    redraw_worked(bw);
    game_log_say(text(STR_FARM_LOG), *game_current_base_id, 0, 0);
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
    return;
unchanged:
    redraw_worked(bw);
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
}

enum {
    PIC_FAC_ALIEN = 0x682904, STR_FACMENU = 0x682914, PIC_FAC = 0x68291c,  // the facility's menu (both factions' labels alike)
    PIC_PROJECT = 0x682934, STR_NOT_PROJECT = 0x682944,
    STR_DONT_HAVE = 0x682960, STR_DURING_UPKEEP = 0x682988, STR_ONE_RECYCLE = 0x6829a8, STR_HQ_RECYCLE = 0x6829e0,
    STR_PRESSURE_RECYCLE = 0x682a18, STR_FREE_RECYCLE = 0x682a58, STR_RECYCLE = 0x682a80, STR_RECYCLE_ALL = 0x682a8c,
    STR_RECYCLE_NOTHING = 0x682a90, STR_RECYCLE_ALL_LOG = 0x682ab4, STR_RECYCLE_LOG = 0x682ad4,
    FAC_SKY_HYDRO = 0x41,
    FAC_ANSWER_HELP = 1, FAC_ANSWER_ALL = 3, LOCK_FACTION = 2,
    BASE_STATE_RECYCLED = 0x200,    // a facility recycled at the base this turn
    BASE_STATE_ARTIFACT_LINKED = 0x400,  // an Alien Artifact linked to the base's Network Node (which then brings nothing back)
    INFO_SUSPENDED = 0x7ad330,      // the info panel's flag cleared before its redraw (0x458910, a lone ret)
    ALT_LAND = 0x60,
};
// A popup about a facility from the script, with the alien factions' picture or the humans'; the answer.
static int fac_pop(int alien, uint32_t label_alien, uint32_t pic_alien, uint32_t label, uint32_t pic) {
    return game_popp(*game_script_file, text(alien ? label_alien : label), 0, text(alien ? pic_alien : pic), 0);
}
// Whether the base `b`'s square is under the sea (a Pressure Dome there cannot go).
static int base_at_sea(const struct base *b) {
    return ((*game_map)[b->y * *game_map_half_width + b->x / 2].climate & 0xe0) < ALT_LAND;
}

// facilities_click (0x40c070): a click on a facility of the list (either button), for the player's base (or any while the game
// shows all): its menu, with the base's name and the facility's. The first answer opens its Datalinks page; the others recycle
// it, at this base or (3) at every base of the faction. Recycling is refused, each with its message (the alien factions'
// pictures differ): a secret project, a facility the base doesn't have (the satellites' range included), during a network game's
// turn processing, a second one this turn, the Headquarters, a Pressure Dome under the sea, and a facility the faction gets free.
// Then, the base locked (for all the faction's bases with 3), the player is asked (with the credits it brings back: five times the
// cost for each base that has it, all of them if this base hasn't recycled yet this turn and none if it has, a quirk; nothing
// for a Network Node an Alien Artifact was linked to, with a message of its own) and, agreed,
// the facility goes (from every base of the faction with 3, the ones under the sea kept for a Pressure Dome, and each marked as
// having recycled whether it had it or not; the others told), the credits are paid, the deed logged, and the screen, the main
// screen and the info panel drawn again.
static void UI_THIS basewin_facilities_click(struct game_basewin *bw, int id, int x, int y, int right) {
    (void)x, (void)y, (void)right;
    int faction = (*game_current_base)->faction;
    if (faction != *game_current_faction && !(*game_state & STATE_SEE_ALL)) return;
    game_parse_says(0, (*game_current_base)->name, -1, -1);
    game_parse_say(1, (int)(uintptr_t)game_facilities[id].name, -1, -1);
    int alien = (game_faction_defs[faction].rule_flags & RULE_ALIEN) != 0;
    int answer = fac_pop(alien, STR_FACMENU, PIC_FAC_ALIEN, STR_FACMENU, PIC_FAC);
    if (!answer) return;
    if (answer == FAC_ANSWER_HELP) {
        help_on(id);
        return;
    }
    if (id >= PROJECT_FIRST) {
        game_popp(*game_script_file, text(STR_NOT_PROJECT), 0, text(PIC_PROJECT), 0);
        return;
    }
    int have = 0;
    if (id < FAC_SKY_HYDRO) {
        int offset;
        uint32_t bit;
        bitmask(id, &offset, &bit);
        have = (game_bases[*game_current_base_id].facilities_built[offset] & (uint8_t)bit) != 0;
    }
    if (!have) {
        fac_pop(alien, STR_DONT_HAVE, PIC_FAC_ALIEN, STR_DONT_HAVE, PIC_FAC);
        return;
    }
    if (*game_control_turn && *game_net_multiplayer) {
        game_x_pop(text(STR_DURING_UPKEEP), 0);
        return;
    }
    if (((*game_current_base)->state & BASE_STATE_RECYCLED) && !(*game_state & STATE_SEE_ALL)) {
        game_parse_says(0, (*game_current_base)->name, -1, -1);
        fac_pop(alien, STR_ONE_RECYCLE, PIC_FAC_ALIEN, STR_ONE_RECYCLE, PIC_FAC);
        return;
    }
    if (id == FAC_HQ) {
        fac_pop(alien, STR_HQ_RECYCLE, PIC_FAC_ALIEN, STR_HQ_RECYCLE, PIC_FAC);
        return;
    }
    if (id == FAC_PRESSURE_DOME && base_at_sea(*game_current_base)) {
        fac_pop(alien, STR_PRESSURE_RECYCLE, PIC_FAC_ALIEN, STR_PRESSURE_RECYCLE, PIC_FAC);
        return;
    }
    struct faction_def *def = &game_faction_defs[faction];
    for (int i = 0; i < def->bonus_count; i++) {
        int kind = def->bonus_id[i];
        if (kind != BONUS_FACILITY && (kind != BONUS_FREEFAC || !has_tech(game_facilities[def->bonus_val1[i]].preq_tech, faction)))
            continue;
        if (id != def->bonus_val1[i]) continue;
        game_parse_say(1, (int)(uintptr_t)game_facilities[id].name, -1, -1);
        fac_pop(alien, STR_FREE_RECYCLE, PIC_FAC_ALIEN, STR_FREE_RECYCLE, PIC_FAC);
        return;
    }
    if (game_net_lock_base(game_net_daemon, *game_current_base_id, answer == FAC_ANSWER_ALL ? LOCK_FACTION : 0, -1, -1)) return;
    int value;
    if (answer == FAC_ANSWER_ALL) {
        int paying = 0, having = 0;
        for (int i = 0; i < *game_base_count; i++) {
            struct base *b = &game_bases[i];
            if (b->faction != faction || (id == FAC_PRESSURE_DOME && base_at_sea(b))) continue;
            int offset;
            uint32_t bit;
            bitmask(id, &offset, &bit);
            if (!(b->facilities_built[offset] & (uint8_t)bit)) continue;
            having++;
            if (!((*game_current_base)->state & BASE_STATE_RECYCLED) || (*game_state & STATE_SEE_ALL)) paying++;
        }
        value = game_facilities[id].cost * paying * 5;
        game_parse_num(0, value);
        game_parse_num(1, having);
        game_parse_say(0, (int)(uintptr_t)game_facilities[id].name, -1, -1);
    } else {
        value = game_facilities[id].cost * 5;
        game_parse_say(0, (int)(uintptr_t)game_facilities[id].name, -1, -1);
        game_parse_num(0, value);
    }
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, text(STR_RECYCLE));
    if (answer == FAC_ANSWER_ALL) strcat(game_str_buffer, text(STR_RECYCLE_ALL));
    else if (id == FAC_NETWORK_NODE && ((*game_current_base)->state & BASE_STATE_ARTIFACT_LINKED)) {
        value = 0;
        strcat(game_str_buffer, text(STR_RECYCLE_NOTHING));
    }
    if (!game_popp(*game_script_file, game_str_buffer, 0, text(alien ? PIC_FAC_ALIEN : PIC_FAC), 0)) {
        *game_computed_base_id = -1;
        base_compute(0);
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
        return;
    }
    if (answer == FAC_ANSWER_ALL) {
        for (int i = 0; i < *game_base_count; i++) {
            struct base *b = &game_bases[i];
            if (b->faction != faction || (id == FAC_PRESSURE_DOME && base_at_sea(b))) continue;
            b->state |= BASE_STATE_RECYCLED;
            game_set_fac(id, i, 0);
            if (i != *game_current_base_id) game_synch_base(i);
        }
        game_factions[faction].energy_credits += value;
        game_log_say(text(STR_RECYCLE_ALL_LOG), *game_current_base_id, 0, 0);
    } else {
        (*game_current_base)->state |= BASE_STATE_RECYCLED;
        game_set_fac(id, *game_current_base_id, 0);
        game_factions[faction].energy_credits += value;
        game_log_say(text(STR_RECYCLE_LOG), *game_current_base_id, 0, 0);
    }
    *game_computed_base_id = -1;
    base_compute(0);
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
    *(int32_t *)game_at(INFO_SUSPENDED) = 0;
    vredraw(bw);
    game_graphic_win_redraw(main_win());
}

enum {
    STR_CITIZEN = 0x68289c, STR_CITIZEN_TOO_SMALL = 0x6828ac, STR_BAR = 0x6828a4, STR_PLUS = 0x6828a8,
    STR_COMMA = 0x682e90, STR_CITIZEN_LOG = 0x6828b8,
    L_WORKER = 0x2c8,           // the popup's first line, a worker (its id BEST_NONE)
    ENERGY_NAMES = 0x94a318,    // the economy's, psych's and labs' names (string handles, 8 bytes apart)
    POP_SELECTED = 0xa44,       // the popup's line chosen when it opens
    CITIZEN_POP_FLAGS = 0x40, CITIZEN_TOO_SMALL_FLAGS = 0x80,
};
static char *strings(int handle) { return game_strings_get(game_strings, (char *)(intptr_t)handle); }

// pop_click (0x40a880): a click on a citizen (either button) of the player's base (or any while the game shows all); `id` is
// the specialist's place, or below 0 a worker. A popup lists a worker and the kinds of specialist the faction has (an obsolete
// one only if it is the citizen's own), each with what it adds; at a base below the size for specialists only those adding at
// least two psych, and then the popup's text says so with that size. The citizen's own kind is chosen to begin with. Another
// choice, once the base is locked: the governor stops managing the citizens; a worker chosen takes a specialist off (the base
// puts it to work); a specialist chosen for a worker takes the worker off the square a drag was pressed on (or, for a click,
// the last worked square) and adds the specialist; for a specialist it changes its kind. The change is logged and the screen
// and the main screen drawn again.
static void UI_THIS basewin_pop_click(struct game_basewin *bw, int id, int x, int y, int right) {
    (void)x, (void)y, (void)right;
    uint8_t pop[POP_SIZE];
    game_popup_ctor(pop);
    recompute(bw);
    if ((*game_current_base)->faction != *game_current_faction && !(*game_state & STATE_SEE_ALL)) {
        pop_end(pop);
        return;
    }
    int type = BEST_NONE;
    if (id >= 0) type = id < 16 ? nibble_type(*game_current_base, id) : game_best_specialist();
    if (type < 0) type = 1;
    int selected = BEST_NONE, too_small = 0;
    game_popup_start(pop, game_pop_file, text(STR_CITIZEN), -1, 0, CITIZEN_POP_FLAGS, 0);
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, lab(L_WORKER));
    game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, BEST_NONE);
    for (int k = 0; k < CITIZEN_KINDS; k++) {
        struct citizen *c = &game_citizens[k];
        int faction = (*game_current_base)->faction;
        if (!has_tech(c->preq_tech, faction)) continue;
        if (has_tech(c->obsol_tech, (*game_current_base)->faction) && k != type) continue;
        if ((*game_current_base)->pop_size < game_rules_basic->min_base_size_specialists && c->psych < 2) {
            too_small = 1;
            continue;
        }
        game_str_buffer[0] = 0;
        strcat(game_str_buffer, strings((int)(intptr_t)c->name));
        strcat(game_str_buffer, text(STR_BAR));
        char adds[256], num[80];
        adds[0] = 0;
        const int32_t *value = &c->econ;
        for (int r = 0; r < 3; r++) {
            if (!value[r]) continue;
            if (strlen(adds)) strcat(adds, text(STR_COMMA));
            strcat(adds, text(STR_PLUS));
            snprintf(num, sizeof num, "%d", value[r]);
            strcat(adds, num);
            strcat(adds, text(STR_SPACE_2));
            strcat(adds, strings(((int32_t *)game_at(ENERGY_NAMES))[2 * r]));
        }
        strcat(game_str_buffer, adds);
        game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, k);
        if (k == type) selected = k;
    }
    if (too_small) {
        game_parse_num(0, game_rules_basic->min_base_size_specialists);
        game_popup_start(pop, game_pop_file, text(STR_CITIZEN_TOO_SMALL), -1, 0, CITIZEN_TOO_SMALL_FLAGS, 0);
    }
    *(int32_t *)(pop + POP_SELECTED) = selected;
    int choice = game_base_pop_exec_3(pop, 0, 0);
    if (choice < 0 || choice == type || game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) {
        pop_end(pop);
        return;
    }
    struct base *b = *game_current_base;
    if (b->governor & GOV_MANAGE_CITIZENS) b->governor &= ~GOV_MANAGE_CITIZENS;
    b = *game_current_base;
    if (choice == BEST_NONE) {
        if (b->specialist_total) b->specialist_total--;
    } else {
        int place = id;
        if (type == BEST_NONE) {
            int32_t *d = drag(bw);
            int square = 0;
            if (!d[W_PRESS_KIND]) square = farm_get(bw, d[W_PRESS_X], d[W_PRESS_Y]);
            else
                for (square = 20; square > 0 && !(b->worked_tiles & (1u << square)); square--)
                    ;
            b = *game_current_base;
            if (square > 0) {
                b->worked_tiles &= ~(1u << square);
                b = *game_current_base;
            }
            place = b->specialist_total++;
            b = *game_current_base;
        }
        if (place < 16) set_specialist(b, place, choice);
    }
    game_log_say(text(STR_CITIZEN_LOG), *game_current_base_id, 0, 0);
    redraw_worked(bw);
    game_net_unlock_base(game_net_daemon, *game_current_base_id);
    pop_end(pop);
}

enum {
    STR_QUEUE_MENU = 0x68283c,  // "QUEUE", then 1 (a line of the queue) or 2 (past its end)
    STR_DELETE_QUEUE = 0x682844, STR_TEMPLATE_NAME = 0x682850, STR_OVERWRITE_TEMPLATE = 0x68285c,
    FN_POP_MENU = 0x59d690,     // a menu from the script at a point of the screen: the line chosen, or -1
    FN_SYNCH_FACTION = 0x5934b0,  // tells the other players of a faction's record (a no-op outside network games)
    POPMENU_SIZE = 0x62d4, POPMENU_PULLDOWN = 0x537c, POPMENU_DIALOGS = 0x21d0,
    VTABLE_POPMENU = 0x66a8a8, VTABLE_POPMENU_BUF = 0x66a8a0, VTABLE_PULLDOWN = 0x66a738, VTABLE_PULLDOWN_BUF = 0x66a730,
    PICKER_LOCKED = 0x1584,     // set while the production picker opened from the queue may not take another line
    TEMPLATES = 8, TEMPLATE_NAME_LEN = 0x17,
    TEMPLATE_NAMES = 0x470, TEMPLATE_SIZES = 0x530, TEMPLATE_ITEMS = 0x550,  // in the faction's record: 8 names of 0x18 bytes,
                                                                            // their queues' sizes, and 8 queues of 10
    QUEUE_ITEMS = 10, PROTOS_PER_FACTION = 64,
};
typedef int (*pop_menu_fn)(char *label, int x, int y, int flags);
typedef void (*synch_faction_fn)(int faction);

// The menu the template lines are listed in, built on the stack as the original builds it (a Popup with a pull-down), and taken
// down: the pull-down first, then the popup as pop_end does.
static void popmenu_make(uint8_t *menu) {
    game_popup_ctor(menu);
    pulldown_ctor((struct game_pulldown *)(menu + POPMENU_PULLDOWN));
    *(uint32_t *)menu = game_va(VTABLE_POPMENU);
    *(uint32_t *)(menu + 0x444) = game_va(VTABLE_POPMENU_BUF);
    *(uint32_t *)(menu + POPMENU_PULLDOWN) = game_va(VTABLE_PULLDOWN);
    *(uint32_t *)(menu + POPMENU_PULLDOWN + 0x444) = game_va(VTABLE_PULLDOWN_BUF);
}
static void popmenu_end(uint8_t *menu) {
    pulldown_dtor((struct game_pulldown *)(menu + POPMENU_PULLDOWN));
    pop_end(menu);
}
static uint8_t *faction_record(int faction) { return (uint8_t *)&game_factions[faction]; }
static char *template_name(int faction, int t) { return (char *)faction_record(faction) + TEMPLATE_NAMES + 0x18 * t; }
static int32_t *template_size(int faction, int t) { return (int32_t *)(faction_record(faction) + TEMPLATE_SIZES) + t; }
static int32_t *template_items(int faction, int t) { return (int32_t *)(faction_record(faction) + TEMPLATE_ITEMS) + QUEUE_ITEMS * t; }

// The faction's templates listed at (x, y) of the screen; the one chosen, or below 0. The base's numbers are worked out again.
static int pick_template(struct game_basewin *bw, uint8_t *menu, int faction, int x, int y) {
    game_popmenu_init(menu);
    for (int t = 0; t < TEMPLATES; t++) game_dialogs_item(menu + POPMENU_DIALOGS, template_name(faction, t), t);
    int t = game_popmenu_exec(menu, x, y, (int)game_va(POP_EXEC_CALLBACK));
    recompute(bw);
    return t;
}

// queue_click (0x409200): a click on a line of the queue (`id` 2 on; 0 and 1 are production's). The line where the queue's next
// item would go (words_40b18[5]) takes no click. A left click makes that line the place for the next item (at most just past
// the queue's end), marks no line, and, unless the production picker is open and may not take another line, opens the picker
// for that line with the base locked (production). A right click (not while the picker is open) brings up the queue's menu
// (the item's name in its text; past the queue's end a shorter one without "remove"): choose the line as with a left click
// (the picker in any case); remove the line (past the end: the next item's place moved up instead); clear the queue (asked); save
// the queue as one of the faction's eight templates (named, and asked before one is overwritten; each design kept with its
// group); or load a template (each design replaced, if its faction has a better one, by an active design of the same group not
// obsolete for it), the faction's counts of units being built kept. The base is locked meanwhile, except where the picker is open.
// Quirks kept: saving lets go of a base it never locked; loading leaves the base locked when no template is chosen; loading
// counts one line past the queue's end, both of the old queue and of the template, on the way.
static void UI_THIS basewin_queue_click(struct game_basewin *bw, int id, int x, int y, int right) {
    uint8_t menu[POPMENU_SIZE] __attribute__((aligned(4)));
    popmenu_make(menu);
    int faction = (*game_current_base)->faction;
    int32_t *d = drag(bw);
    struct game_win *picker = (struct game_win *)bw->prodpicker;
    if (id <= 1) goto end;
    int slot = id - 2;
    if (slot == d[W_QUEUE_ADD]) goto end;
    if (!right) {
        int next = (*game_current_base)->queue_size + 1;
        d[W_QUEUE_ADD] = next < slot ? next : slot;
        d[W_QUEUE_HOVER] = 0;
        basewin_draw_queue(bw, 1);
        if (win_is_visible(picker) && *(int32_t *)((uint8_t *)bw + PICKER_LOCKED)) goto end;
        if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) goto end;
        basewin_production(bw, slot, 1);
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
        goto end;
    }
    if (win_is_visible(picker)) goto end;
    int beyond = slot > (*game_current_base)->queue_size;
    if (!beyond) {
        int item = (*game_current_base)->queue[slot];
        if (item >= 0) game_parse_says(0, game_protos[item].name, -1, -1);
        else game_parse_say(0, (int)(uintptr_t)game_facilities[-item].name, -1, -1);
    }
    win_client_to_screen_2(main_win(), &x, &y);
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, text(STR_QUEUE_MENU));
    char num[16];
    snprintf(num, sizeof num, "%d", beyond + 1);
    strcat(game_str_buffer, num);
    int choice = ((pop_menu_fn)game_at(FN_POP_MENU))(game_str_buffer, x + 2, y, 0) + 1;
    if (beyond && choice > 1) choice++;
    switch (choice - 1) {
    case 0: {  // this line for the next item
        int next = (*game_current_base)->queue_size + 1;
        d[W_QUEUE_ADD] = next < slot ? next : slot;
        d[W_QUEUE_HOVER] = 0;
        basewin_draw_queue(bw, 1);
        if (win_is_visible(picker)) goto end;
        if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) goto end;
        basewin_production(bw, slot, 1);
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
        break;
    }
    case 1:  // remove the line
        if (!win_is_visible(picker) && game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) goto end;
        if (slot > (*game_current_base)->queue_size) {
            d[W_QUEUE_ADD]--;
            if (d[W_QUEUE_ADD] <= 1) d[W_QUEUE_ADD] = 1;
        } else {
            if (slot < 9)
                for (int k = slot; k < 9; k++) (*game_current_base)->queue[k] = (*game_current_base)->queue[k + 1];
            int size = --(*game_current_base)->queue_size;
            if (d[W_QUEUE_ADD] > size) d[W_QUEUE_ADD] = size > 1 ? size : 1;
            basewin_draw_queue(bw, 1);
        }
        if (!win_is_visible(picker)) game_net_unlock_base(game_net_daemon, *game_current_base_id);
        break;
    case 2:  // clear the queue
        if (!win_is_visible(picker) && game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) goto end;
        if (game_x_pop(text(STR_DELETE_QUEUE), 0)) {
            (*game_current_base)->queue_size = 0;
            basewin_draw_queue(bw, 1);
        }
        if (!win_is_visible(picker)) game_net_unlock_base(game_net_daemon, *game_current_base_id);
        break;
    case 3: {  // save as a template
        int t = pick_template(bw, menu, faction, x, y);
        if (t < 0 || (*game_state & STATE_SCENARIO_EDIT)) break;
        char *name = template_name(faction, t);
        if (game_x_pop_ask(text(STR_TEMPLATE_NAME), TEMPLATE_NAME_LEN, name, 0, 0)) break;
        if (!game_x_pop(text(STR_OVERWRITE_TEMPLATE), 0)) break;
        strcpy(name, game_parse_text);
        *template_size(faction, t) = (*game_current_base)->queue_size;
        int32_t *items = template_items(faction, t);
        for (int k = 0; k < QUEUE_ITEMS; k++) {
            int item = (*game_current_base)->queue[k];
            if (item >= 0) item += game_protos[item].group << 16;
            items[k] = item;
        }
        ((synch_faction_fn)game_at(FN_SYNCH_FACTION))(faction);
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
        basewin_draw_queue(bw, 1);
        popmenu_end(menu);
        return;
    }
    case 4: {  // load a template
        if (game_net_lock_base(game_net_daemon, *game_current_base_id, 0, -1, -1)) {
            popmenu_end(menu);
            return;
        }
        int t = pick_template(bw, menu, faction, x, y);
        if (t < 0 || (*game_state & STATE_SCENARIO_EDIT)) break;
        uint8_t *queued = game_factions[faction].units_queue;
        struct base *b = *game_current_base;
        for (int k = 0; k <= b->queue_size; k++)
            if (b->queue[k] >= 0) queued[b->queue[k]]--;
        b->queue_size = *template_size(faction, t);
        int32_t *items = template_items(faction, t);
        for (int k = 0; k <= (*game_current_base)->queue_size; k++) {
            int item = items[k];
            if (item >= 0) {
                int proto = item & 0xffff, group = item >> 16;
                item = proto;
                if (game_protos[proto].group != group || (game_protos[proto].obsolete_factions & (1u << faction))) {
                    for (int j = 0; j < PROTOS_PER_FACTION; j++) {
                        struct unit_proto *p = &game_protos[faction * PROTOS_PER_FACTION + j];
                        if ((p->flags & PROTO_FLAG_ACTIVE) && !(p->obsolete_factions & (1u << faction)) && p->group == group)
                            item = faction * PROTOS_PER_FACTION + j;
                    }
                }
            }
            (*game_current_base)->queue[k] = item;
            if (item >= 0) queued[item]++;
        }
        game_net_unlock_base(game_net_daemon, *game_current_base_id);
        basewin_draw_queue(bw, 1);
        popmenu_end(menu);
        return;
    }
    }
end:
    popmenu_end(menu);
}

enum {
    PREF_CLICK_ACTIVATES = 0x40000,  // the game's option that a left click on a unit in a base activates it
    GAME_OPTIONS = 0x9a6494,
    NET_BUSY_A = 0x93e93c, NET_BUSY_B = 0x93e944,  // in a network game, set while units can't be ordered
    CONSOLE_PICKED = 0x93929c,  // set when a unit is picked from a screen for the console to move
    MENU_VEH = 0x93e908,        // the unit the menu is about (its callback may change it)
    REPORT_WIN = 0x876478, REPORT_IF = 0x885f38, FN_REPORT_DONE = 0x4a3930,
    FN_SET_MOVE = 0x511520, FN_CONSOLE_DISBAND = 0x4d2ac0, FN_CONSOLE_UNSET = 0x511480,
    VEH_STATE_ORDERS = 0x8004200,   // a unit with these doesn't activate on a click
    VEH_STATE_CLEAR = 0x3004200,    // cleared when a unit is activated
    VEH_STATE_ON_HOLD = 0x4200, VEH_STATE_PATROL = 0x1000200, VEH_STATE_WAYPOINTS = 0x2000200,
    ORDER_HOLD = 2, ORDER_GO_HOME = 0x18,
    L_ACTIVATE = 0xb6c, L_ACTIVATE_GO = 0x958, L_EDIT = 0xdfc, L_SENTRY = 0xb70, L_HOLD = 0xb74, L_DISBAND = 0xb78,
    L_REHOME = 0xb7c, L_HOME_BASE = 0xb80, L_GO_HOME = 0xb84, L_LOCATE = 0x910,
    ID_U_ACTIVATE = 1, ID_U_GO = 2, ID_U_SENTRY = 10, ID_U_HOLD = 11, ID_U_DISBAND = 12, ID_U_REHOME = 20,
    ID_U_HOME_BASE = 21, ID_U_GO_HOME = 30, ID_U_LOCATE = 31, ID_U_EDIT = 90,
    MENU_SEPARATOR = 0x63, MENU_ITEMS = 0xa20, MAIN_MAP_PTR = 0x7d3c3c,
};
// The JAIL message (each of the five refusals has its own copy of the label).
enum { STR_JAIL_A = 0x6828dc, STR_JAIL_B = 0x6828e4, STR_JAIL_C = 0x6828ec, STR_JAIL_D = 0x6828f4, STR_JAIL_E = 0x6828fc };
typedef void(UI_THIS *console_int_fn)(void *console, int a);
typedef void(UI_THIS *win_void_fn)(void *w);

static void console_call(uint32_t fn, int a) { ((console_int_fn)game_at(fn))(game_at(CONSOLE_OBJ), a); }
// The unit handed to the console to move: picked, the console in move mode; then the base screen closes (the main map centred on
// the unit unless it is well in view), or from the bases' report that report closes.
// (The original inlines basewin_exit here, with MapWin's in-view test.)
static void close_for_console(struct game_basewin *bw) {
    if (win_is_visible((struct game_win *)game_at(BASEWIN_BASE))) basewin_exit(bw);
    else if (win_is_visible((struct game_win *)game_at(REPORT_WIN))) ((win_void_fn)game_at(FN_REPORT_DONE))(game_at(REPORT_IF));
}
static void hand_to_console(struct game_basewin *bw, int veh) {
    *game_veh_ref_map_1 = veh;
    console_call(FN_SET_MOVE, 1);
    *(int32_t *)game_at(CONSOLE_PICKED) = 1;
    close_for_console(bw);
}
// The screens drawn again after an order: the base screen (its numbers worked out again and its garrison), or the bases' report.
static void after_order(void) {
    struct game_basewin *g = game_at(BASEWIN_BASE);
    game_net_unlock_veh(game_net_daemon);
    if (!win_is_visible(&g->win)) {
        if (win_is_visible((struct game_win *)game_at(REPORT_WIN))) game_graphic_win_redraw(game_at(REPORT_WIN));
        return;
    }
    if (win_is_visible(&g->win)) {
        set_base(g->base_id);
        base_compute(1);
        vredraw(g);
        game_graphic_win_redraw(main_win());
    }
    basewin_draw_garrison(g, 1);
}
// An order told to the other players.
static void told(int veh) {
    game_synch_veh(veh);
    game_net_await_synch(game_net_daemon);
}

// garrison_click (0x40b140): a click on a unit of the garrison or of those the base supports (also reached from the bases'
// report, through 0x40b120), only for the player's unit and, in a network game, while units may be ordered. With the option that
// a click activates a unit, a left click on a unit that can move and has no orders (an alien's unit, one with orders, is woken
// first: its orders taken off once it is locked) hands it to the console. Otherwise a menu at the mouse: activate (for a unit with
// orders, on hold, or on a patrol or waypoints it hasn't finished), activate and move, the scenario editor's edit, sentry, hold,
// disband; for a unit from another base, make this its home (the player's base) and open its home base; for one of this base's
// own off its square, go home (on the same landmass, or not a land unit) and show it on the map. Once the unit is locked (and still
// the player's): the orders a jailed unit can't take bring the JAIL message; the others are carried out, told to the other
// players, and the screens drawn again.
static void UI_THIS basewin_garrison_click(struct game_basewin *bw, int veh, int x, int y, int right) {
    struct game_pulldown menu;
    pulldown_ctor(&menu);
    struct veh *v = &game_vehs[veh];
    if (v->faction != *game_current_faction) goto end;
    if (*game_net_multiplayer && (word(NET_BUSY_A) || word(NET_BUSY_B) || *game_control_turn)) goto end;
    if (!right && (word(GAME_OPTIONS) & PREF_CLICK_ACTIVATES)) {
        if (v->faction && veh_selectable(veh) && !v->order && !(v->state & VEH_STATE_ORDERS)) {
            hand_to_console(bw, veh);
            goto end;
        }
        if (!veh_selectable(veh)) goto end;
        if (game_net_lock_veh(game_net_daemon, &veh, 0, -1, -1, 0)) goto end;
        *game_veh_ref_map_1 = veh;
        game_vehs[veh].order = 0;
        game_vehs[veh].state &= ~VEH_STATE_CLEAR;
        told(veh);
        game_net_unlock_veh(game_net_daemon);
        hand_to_console(bw, veh);
        goto end;
    }
    if (win_is_visible((struct game_win *)game_at(BASEWIN_BASE))) win_client_to_screen_2(main_win(), &x, &y);
    else if (win_is_visible((struct game_win *)game_at(REPORT_WIN))) win_client_to_screen_2(game_at(REPORT_WIN), &x, &y);
    if (game_vehs[veh].faction != *game_current_faction) goto end;
    pulldown_init(&menu.win, 0);
    v = &game_vehs[veh];
    if (v->order || (v->state & VEH_STATE_ON_HOLD) || (v->state & VEH_STATE_PATROL) == VEH_STATE_PATROL ||
        ((v->state & VEH_STATE_WAYPOINTS) == VEH_STATE_WAYPOINTS && v->patrol_point < v->waypoint_count))
        game_pulldown_add_item(&menu, ID_U_ACTIVATE, lab(L_ACTIVATE));
    game_pulldown_add_item(&menu, ID_U_GO, lab(L_ACTIVATE_GO));
    if (*game_state & STATE_EDITOR) game_pulldown_add_item(&menu, ID_U_EDIT, lab(L_EDIT));
    pulldown_add_separator(&menu, MENU_SEPARATOR);
    game_pulldown_add_item(&menu, ID_U_SENTRY, lab(L_SENTRY));
    game_pulldown_add_item(&menu, ID_U_HOLD, lab(L_HOLD));
    game_pulldown_add_item(&menu, ID_U_DISBAND, lab(L_DISBAND));
    int home = game_vehs[veh].home_base;
    if (home >= 0 && home != *game_current_base_id) {
        pulldown_add_separator(&menu, MENU_SEPARATOR);
        if (game_bases[*game_current_base_id].faction == game_vehs[veh].faction)
            game_pulldown_add_item(&menu, ID_U_REHOME, lab(L_REHOME));
        game_pulldown_add_item(&menu, ID_U_HOME_BASE, lab(L_HOME_BASE));
    }
    v = &game_vehs[veh];
    if (v->home_base == *game_current_base_id) {
        struct base *b = *game_current_base;
        if (v->x != b->x || v->y != b->y) {
            const struct map_tile *at = &(*game_map)[v->y * *game_map_half_width + v->x / 2];
            const struct map_tile *home_at = &(*game_map)[b->y * *game_map_half_width + b->x / 2];
            if (at->region == home_at->region || game_chassis[game_protos[v->proto].chassis].triad) {
                pulldown_add_separator(&menu, MENU_SEPARATOR);
                game_pulldown_add_item(&menu, ID_U_GO_HOME, lab(L_GO_HOME));
            }
            game_pulldown_add_item(&menu, ID_U_LOCATE, lab(L_LOCATE));
        }
    }
    int asked = veh;
    *(int32_t **)game_at(MENU_VEH) = &veh;
    game_pulldown_show(&menu, x, y, (void *)(uintptr_t)game_va(POP_EXEC_CALLBACK));
    if (*game_state & STATE_SCENARIO_EDIT) goto end;
    int sel = pulldown_get_selected(&menu);
    int choice = sel < 0x40 ? *(int32_t *)((uint8_t *)&menu + MENU_ITEMS + sel * 0x14) : -1;
    if (veh != asked) goto end;
    if (game_net_lock_veh(game_net_daemon, &veh, 0, -1, -1, 0)) goto end;
    v = &game_vehs[veh];
    if (v->faction != *game_current_faction) {
        game_net_unlock_veh(game_net_daemon);
        goto end;
    }
    switch (choice) {
    case ID_U_ACTIVATE:
        if (veh_jail(veh)) game_x_pop(text(STR_JAIL_A), 0);
        else {
            v->order = 0;
            told(veh);
        }
        break;
    case ID_U_GO:
        if (veh_jail(veh)) {
            game_x_pop(text(STR_JAIL_B), 0);
            break;
        }
        v->order = 0;
        v->state &= ~VEH_STATE_CLEAR;
        told(veh);
        hand_to_console(bw, veh);
        game_net_unlock_veh(game_net_daemon);
        goto end;
    case ID_U_SENTRY:
        if (veh_jail(veh)) game_x_pop(text(STR_JAIL_C), 0);
        else {
            game_veh_sleep(veh);
            told(veh);
        }
        break;
    case ID_U_HOLD:
        if (veh_jail(veh)) game_x_pop(text(STR_JAIL_D), 0);
        else {
            v->order = ORDER_HOLD;
            told(veh);
        }
        break;
    case ID_U_DISBAND:
        game_net_unlock_veh(game_net_daemon);
        console_call(FN_CONSOLE_DISBAND, veh);
        if (win_is_visible((struct game_win *)game_at(BASEWIN_BASE))) {
            vredraw(bw);
            game_graphic_win_redraw(main_win());
        } else if (win_is_visible((struct game_win *)game_at(REPORT_WIN))) {
            game_graphic_win_redraw(game_at(REPORT_WIN));
        }
        goto end;
    case ID_U_REHOME:
        if (game_bases[bw->base_id].faction == v->faction) {
            v->home_base = (int16_t)bw->base_id;
            told(veh);
        }
        break;
    case ID_U_HOME_BASE:
        game_net_unlock_veh(game_net_daemon);
        basewin_zoom(bw, game_vehs[veh].home_base, 0);
        goto end;
    case ID_U_GO_HOME:
        if (veh_jail(veh)) {
            game_x_pop(text(STR_JAIL_E), 0);
            break;
        }
        v->state &= ~VEH_STATE_CLEAR;
        v->order = ORDER_GO_HOME;
        v->waypoint_x[0] = game_bases[v->home_base].x;
        v->waypoint_y[0] = game_bases[v->home_base].y;
        told(veh);
        break;
    case ID_U_LOCATE:
        game_net_unlock_veh(game_net_daemon);
        console_call(FN_CONSOLE_UNSET, 0);
        game_map_win_set_center(*(void **)game_at(MAIN_MAP_PTR), game_vehs[veh].x, game_vehs[veh].y, 1);
        game_console_set_cursor(game_at(CONSOLE_OBJ), game_vehs[veh].x, game_vehs[veh].y);
        close_for_console(bw);
        goto end;
    case ID_U_EDIT:
        game_editor_edit_veh(game_at(CONSOLE_OBJ), veh);
        break;
    default:
        break;
    }
    after_order();
end:
    pulldown_dtor(&menu);
}

// ---- Hooks -------------------------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec              // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff, 0x68  // ...; push -1; push the handler
#define LONE_RET 0xc3, 0x90, 0x90, 0x90, 0x90
#define RET4 0xc2, 0x04, 0x00, 0x90, 0x90
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90
// The four thin click handlers: x and y loaded, then the flags pushed (0x6a 0x00 or 0x6a 0x01).
#define CLICK_ARGS 0x8b, 0x45, 0x0c, 0x8b, 0x55, 0x08

// The functions written but not hooked yet (commented out in the table: no plant in them was caught by a scene, see STATUS at
// the top), kept referenced so that they compile.
static void *const basewin_unhooked[] __attribute__((unused)) = {
    (void *)basewin_delete_queue,
    (void *)basewin_bubble_me_elmo2,
    (void *)basewin_bubble_me_elmo2_2,
    (void *)basewin_iface_left_up,
    (void *)basewin_close,
    (void *)basewin_unk5,
    (void *)basewin_timer_callback,
    (void *)basewin_on_key_click,
    (void *)basewin_on_left_double_click,
    (void *)basewin_on_mouse_leave,
    (void *)basewin_on_scrolled,
    (void *)basewin_on_scrolling,
    (void *)basewin_on_button_toggled,
    (void *)basewin_iface_scrolled,
    (void *)basewin_iface_scrolling,
    (void *)basewin_iface_nothing_2,
    (void *)basewin_iface_left_double_click,
    (void *)basewin_iface_right_double_click,
    (void *)basewin_iface_button_clicked,
    (void *)basewin_iface_button_toggled,
    (void *)basewin_hide,
    (void *)basewin_dtor,
    (void *)basewin_scalar_dtor,
    (void *)basewin_operator_delete,
};

// The entries commented out are written but not verified yet (see STATUS at the top).
static const struct hook basewin_hooks[] = {
    UI_HOOK(0x408490, basewin_ctor, SEH_PROLOGUE, 0x5d, 0x15, 0x65, 0x00),
    // UI_HOOK(0x408710, basewin_close, LONE_RET),
    // UI_HOOK(0x41a610, basewin_unk5, RET4),
    // UI_HOOK(0x41af40, basewin_timer_callback, LONE_RET),
    UI_HOOK(0x41af50, basewin_on_key_click, PROLOGUE, 0x8b, 0x45, 0x0c, 0x8b, 0x4d, 0x08),
    UI_HOOK(0x41af70, basewin_on_left_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x00),
    UI_HOOK(0x41af90, basewin_on_right_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x01),
    UI_HOOK(0x41afb0, basewin_on_left_double_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x01, 0x6a, 0x00),
    UI_HOOK_CALL(0x41b1e0, basewin_on_mouse_leave, 0xe8, 0x1b, 0xd3, 0x1d, 0x00),  // call Win_clear_bubble_text
    UI_HOOK(0x41b4a0, basewin_on_scrolled, PROLOGUE, 0x8b, 0x45, 0x08, 0x48),  // (not the jne after: a trampoline cannot move it)
    UI_HOOK(0x41b4c0, basewin_on_scrolling, PROLOGUE, 0x8b, 0x55, 0x0c, 0x8b, 0x01),
    // UI_HOOK(0x41b4e0, basewin_on_button_toggled, RET8),
    UI_HOOK(0x40a1d0, basewin_farm_click, PROLOGUE, 0x83, 0xec, 0x30),  // ...; sub esp, 0x30
    UI_HOOK(0x40c070, basewin_facilities_click, PROLOGUE, 0x83, 0xec, 0x28),  // ...; sub esp, 0x28
    UI_HOOK(0x40a880, basewin_pop_click, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // push ebp; mov ebp, esp; mov eax, fs:[0]
    UI_HOOK(0x409200, basewin_queue_click, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // push ebp; mov ebp, esp; mov eax, fs:[0]
    UI_HOOK(0x40b140, basewin_garrison_click, PROLOGUE, 0x6a, 0xff, 0x68, 0x83, 0x1a, 0x65, 0x00),  // ...; push -1; push the handler
    UI_HOOK(0x409100, basewin_farm_get, PROLOGUE, 0x8b, 0x81, 0x94, 0x0b, 0x04, 0x00),  // ...; mov eax, [ecx+0x40b94]
    UI_HOOK(0x41a4c0, basewin_exit, 0x53, 0x56, 0x8b, 0xf1, 0x57),  // push ebx; push esi; mov esi, ecx; push edi
    UI_HOOK(0x415f70, basewin_gov_on, PROLOGUE, 0xa1, 0x70, 0x93, 0x68, 0x00),  // ...; mov eax, [0x689370]
    UI_HOOK_CALL(0x416d90, basewin_recompute, 0x56, 0x8b, 0xf1, 0xe8, 0xf8, 0x10, 0x1e, 0x00),  // push esi; mov esi, ecx; call Win_is_visible
    UI_HOOK(0x41a620, basewin_base_killed, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x57, 0x8b, 0xf1),
    UI_HOOK(0x41a7a0, basewin_check_base, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x41a7e0, basewin_check_loc, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0xd9),
    UI_HOOK(0x41a8b0, basewin_check_veh, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0xf1),
    UI_HOOK(0x415dd0, basewin_focus, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x86, 0x0c, 0x0b, 0x04, 0x00),  // push esi; mov esi, ecx; ...
    UI_HOOK(0x415f00, basewin_gov_activate, 0xa1, 0x30, 0xea, 0x90, 0x00),    // mov eax, [0x90ea30]
    UI_HOOK(0x41a920, basewin_zoom, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x41a010, basewin_prev, PROLOGUE, 0x83, 0xec, 0x14),
    UI_HOOK(0x41a160, basewin_next, PROLOGUE, 0x83, 0xec, 0x14),
    UI_HOOK(0x41a2b0, basewin_rename, 0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x87, 0x0c, 0x0b, 0x04, 0x00),  // push esi; push edi; mov edi, ecx; mov eax, [edi+0x40b0c]
    UI_HOOK(0x41b4f0, basewin_nerve_staple, 0x53, 0x56, 0x8b, 0xf1, 0x57),  // push ebx; push esi; mov esi, ecx; push edi
    UI_HOOK(0x419a90, basewin_governor, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x41ae40, basewin_soft_zoom, PROLOGUE, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x4165d0, basewin_click, PROLOGUE, 0x83, 0xec, 0x18),  // ...; sub esp, 0x18
    UI_HOOK(0x4160f0, basewin_iface_click, PROLOGUE, 0x83, 0xec, 0x1c),
    UI_HOOK(0x41b110, basewin_on_left_down, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x41afd0, basewin_on_left_up, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x41b1f0, basewin_on_mouse_move, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x41de60, basewin_iface_left_down, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x41dd10, basewin_iface_left_up, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x41df50, basewin_iface_mouse_move, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK_CALL(0x41e3e0, basewin_iface_mouse_leave, 0x56, 0x8b, 0xf1, 0xe8, 0x18, 0xa1, 0x1d, 0x00),  // push esi; mov esi, ecx; call Win_clear_bubble_text
    UI_HOOK(0x41d500, basewin_on_button_clicked, PROLOGUE, 0x53, 0x56, 0x8b, 0xf1),  // ...; push ebx; push esi; mov esi, ecx
    UI_HOOK(0x416540, basewin_bubble_me_elmo2, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x416580, basewin_bubble_me_elmo2_2, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x41dad0, basewin_on_status, PROLOGUE, 0x8b, 0x45, 0x08, 0x56, 0x57),
    UI_HOOK(0x41dc80, basewin_iface_scrolled, PROLOGUE, 0x8b, 0x45, 0x08, 0x83, 0xe8, 0x02),
    UI_HOOK(0x41dcb0, basewin_iface_scrolling, PROLOGUE, 0x8b, 0x55, 0x0c, 0x8b, 0x01),
    UI_HOOK(0x41dcd0, basewin_iface_left_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x00),
    UI_HOOK(0x41dcf0, basewin_iface_right_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x00, 0x6a, 0x01),
    // UI_HOOK(0x41df40, basewin_iface_nothing_2, RET8),  // right down
    // UI_HOOK(0x41e4c0, basewin_iface_nothing_2, RET8),  // selected
    UI_HOOK(0x41e4d0, basewin_iface_left_double_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x01, 0x6a, 0x00),
    UI_HOOK(0x41e4f0, basewin_iface_right_double_click, PROLOGUE, CLICK_ARGS, 0x6a, 0x01, 0x6a, 0x01),
    UI_HOOK(0x41e510, basewin_iface_button_clicked, PROLOGUE, 0x8b, 0x55, 0x08, 0x8b, 0x81, 0xec, 0xf5, 0xff, 0xff),
    UI_HOOK(0x41e530, basewin_iface_button_toggled, PROLOGUE, 0x8b, 0x55, 0x0c, 0x8b, 0x81, 0xec, 0xf5, 0xff, 0xff),
    UI_HOOK(0x41e560, basewin_update_gov_buttons, PROLOGUE, 0x51, 0xa1, 0x30, 0xea, 0x90, 0x00),  // ...; push ecx; mov eax, [base]
    UI_HOOK(0x41e8d0, basewin_init, SEH_PROLOGUE, 0x9f, 0x2a, 0x65, 0x00),
    UI_HOOK(0x420a40, basewin_on_nc_hittest, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x411240, basewin_draw_nutrients, SEH_PROLOGUE, 0x42, 0x1b, 0x65, 0x00),
    UI_HOOK(0x411980, basewin_draw_energy_alloc, SEH_PROLOGUE, 0x57, 0x1b, 0x65, 0x00),
    UI_HOOK(0x412aa0, basewin_draw_expenses, SEH_PROLOGUE, 0x6c, 0x1b, 0x65, 0x00),
    UI_HOOK(0x40d250, basewin_draw_flash, SEH_PROLOGUE, 0xc3, 0x1a, 0x65, 0x00),
    UI_HOOK(0x416de0, basewin_add_queue, PROLOGUE, 0x53, 0x56, 0x8b, 0xf1),  // ...; push ebx; push esi; mov esi, ecx
    UI_HOOK(0x418df0, basewin_hurry, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // push ebp; mov ebp, esp; mov eax, fs:[0]
    UI_HOOK(0x417040, basewin_production, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // the same prologue as hurry's
    UI_HOOK(0x416fb0, basewin_delete_queue, PROLOGUE, 0x8b, 0x15, 0x30, 0xea, 0x90, 0x00),  // checked by uirec.c (see STATUS)
    UI_HOOK(0x40f0f0, basewin_draw_farm, PROLOGUE, 0x83, 0xec, 0x6c),  // ...; sub esp, 0x6c
    UI_HOOK(0x408eb0, basewin_draw_view, PROLOGUE, 0x83, 0xec, 0x3c),  // ...; sub esp, 0x3c
    UI_HOOK(0x408720, basewin_psych_row, SEH_PROLOGUE, 0x6f, 0x15, 0x65, 0x00),
    UI_HOOK(0x408b20, basewin_draw_psych, SEH_PROLOGUE, 0x81, 0x15, 0x65, 0x00),
    UI_HOOK(0x40c850, basewin_draw_supported, SEH_PROLOGUE, 0x98, 0x1a, 0x65, 0x00),
    UI_HOOK(0x40e360, basewin_draw_production, SEH_PROLOGUE, 0xee, 0x1a, 0x65, 0x00),
    UI_HOOK(0x414b40, basewin_draw_pop, SEH_PROLOGUE, 0x89, 0x1b, 0x65, 0x00),
    UI_HOOK(0x415080, basewin_draw_queue, SEH_PROLOGUE, 0xa6, 0x1b, 0x65, 0x00),
    UI_HOOK(0x40fcc0, basewin_draw_facilities, SEH_PROLOGUE, 0x03, 0x1b, 0x65, 0x00),
    UI_HOOK(0x410870, basewin_draw_commerce, SEH_PROLOGUE, 0x2d, 0x1b, 0x65, 0x00),
    UI_HOOK(0x4103b0, basewin_draw_garrison, SEH_PROLOGUE, 0x18, 0x1b, 0x65, 0x00),
    UI_HOOK(0x415730, basewin_draw_misc, PROLOGUE, 0x83, 0xec, 0x6c),  // ...; sub esp, 0x6c
    UI_HOOK(0x415b20, basewin_draw_info, PROLOGUE, 0x83, 0xec, 0x30),
    UI_HOOK(0x41e790, basewin_on_redraw, 0xa1, 0x2c, 0x39, 0x7d, 0x00, 0x56, 0x8b, 0xf1),  // mov eax, [0x7d392c]; push esi; mov esi, ecx
    UI_HOOK_CALL(0x41e890, basewin_show, 0x56, 0x8b, 0xf1, 0xe8, 0xf8, 0x95, 0x1d, 0x00),  // push esi; mov esi, ecx; call Win_is_visible
    UI_HOOK_CALL(0x41e8b0, basewin_hide, 0x56, 0x8b, 0xf1, 0xe8, 0xd8, 0x95, 0x1d, 0x00),
    // The destructor (0x420a70), the deleting destructor (0x4213d0) and the Buffer's thunk (0x421810) are hooked in uilife.c,
    // which checks them on twins.
};

struct hook_module basewin_module = {"basewin", basewin_hooks, UI_HOOK_COUNT(basewin_hooks), NULL, NULL, -1};
