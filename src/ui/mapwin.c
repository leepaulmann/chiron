// The map window class, the game's MapWin (phase M1: the life cycle's small parts, the virtual-table entries and the tiny
// helpers; phase M2: the view's geometry, the squares' corner heights and the lighting). A MapWin is the base of the main screen's Console (0x9156b0, which is also game_map_wins[0]), of the seven spare map
// windows (game_map_wins[1..7], 0x22480 bytes each on the heap), of PlanWin, of the map inside BaseWin (0x6c5c9c) and of a static
// dummy (0x7d4060). Its GraphicWin is a virtual base at +0x21a6c, so the functions reached through the Win part's virtual table get
// that part as `this` and step back to the object's start; the methods the game calls by name get the object's start.
//
// Rebuilt from the original (see "Rebuilding a screen" in CLAUDE.md); CHIRON_SKIP=mapwin gives every function here back.
// STATUS (M1). Hooked, with the plant that changed a snap: clear (0x462870; the view centred four rows lower changed the "back"
// snap of tests/scenes/planwin.scene, where PlanWin_init clears the plan window, at the main panel's right).
// on_redraw (0x46b1d0) and main_caption (0x46fb10) are hooked since tests/scenes/mapwin_tiles.scene calls them by hand (host
// step `draw_tile 7` and `draw_tile 6`): on_redraw left out kept the squares the scene had turned unexplored ("on-redraw"), and
// main_caption without its call of MainInterface's set_date (which ignores the text it is given and draws the date box from
// the turn) changed the date box in every snap from "start" on (the game's own calls after the load reach it; first_turn and
// basewin_hurry had shown nothing for a planted text, which set_date never reads).
// Hooked by their bytes, as tiny helpers that no plant can show: is_console (0x462960, the object compared with the Console's
// address), unk2 (0x462970, returns 0), the empty handlers on_left_double_click (0x46ebd0) and on_left_up (0x46eff0), both
// `ret 8`, do_image_buttons (0x46fb80) and 0x467960, each a lone `ret`, and on_resize (0x46fa00), which calls only
// do_image_buttons.
// Not hooked (still the original's): on_sys_close and on_lose_mouse_capture (no scene resizes, closes or loses the
// capture of a map window), and the virtual-table thunks at 0x421870..0x421950 (they only step `this` back by the word
// before it, which is 0, and jump; they stay as the original's bytes). The constructor (0x4626e0), the destructors
// (0x420f90, 0x4210d0, 0x421830) and the deleting destructor's thunk 0x421820 are hooked in uilife.c, checked on twins
// (static: they run before a scene's first step or after its last, so no plant can show in a scene). The rest of the life cycle: STATUS (M8).
// clear_terrain, clear_alt and get_relative_alt: see STATUS (M7).
// STATUS (M2). All eight hooked, each with the plant that changed a snap. On a scene loading the first-turn save and snapping
// the map (first_turn.scene's start, with the mouse wheel turned, which does not zoom): calculate_dimensions (0x462980; the
// square unit one larger: the whole map), tile_to_pixel (0x462f00; one pixel right: every map snap of first_turn),
// compute_lighting_table (0x470420; one entry changed) and get_point_light (0x470790; 8 lighter): the land near the first
// base. On input.scene: pixel_to_tile (0x463040, reached from a click on the map; reporting the pixel off the map:
// "map-dblclick"), the corner offset (0x46fe70; corners 4 pixels higher) and get_brighting (0x470550; 30 lighter): every
// map snap; compute_clip (0x468cd0; the rectangle cut to 4 pixels wide): the snaps from "note-tab" on, around the active
// unit. quick_root (0x6290e0) is rewritten here (mapwin_quick_root) for the lighting table; the game's own copy is not hooked.
// STATUS (M3a, M4). Hooked, with the plant that changed a snap (Chiron with the plant against Chiron with CHIRON_SKIP=mapwin,
// since against the original's code these scenes show the map's two terrain looks): draw_radius (0x46a2a0; the screen copy
// left out: input.scene's snaps from "note-tab" on), the cdecl draw_cursor (0x46ae00; no cursor drawn again: input.scene's
// "map-dblclick" and later), gen_radius (0x469190; no ground drawn) and draw_vehicles_2 (0x468f90; nothing drawn): the cursor's
// moves in tests/scenes/mapwin_move.scene; draw_vehicles (0x466ca0) and draw_bases (0x467190), each left out: the base and
// units there; gen_bases_only (0x469b40; nothing drawn: the world map's corner at (965,640)); in mapwin_turn.scene the cdecl
// draw_radius (0x46aef0; not drawn: the squares the scout uncovers on turn 2), the cdecl draw_map (0x46b190; not drawn: after
// the scout's moves), set_center (0x46b1f0; the centre two rows lower), focus (0x46b310; answering 0 at once: the view does
// not follow the cursor), gen_map (0x469ca0; quick, no ground) and draw_map (0x46a550; the window not put on screen; and the
// scrolling copy 8 pixels off).
// In tests/scenes/mapwin_legend.scene (drawing flags 0x22000 poked into the Console's map): draw_legend (0x469720; left out:
// the numbers round the cursor), gen_overlays (0x4688e0; left out: the AI goal label "f1" by the base) and, with flag
// 0x100000 and the view scrolled, draw_wars (0x4698d0; left out: the table of factions and treaties at the top left).
// The square redraws are hooked since tests/scenes/mapwin_tiles.scene calls them by hand (host step `draw_tile WHICH dx dy arg`,
// scene.c) after the map is drawn with every square shown and the view flag cleared, so that what they draw again turns
// unexplored: the cdecl draw_tile (0x46af40; radius 1 for 0: "tile"), draw_tiles (0x46b140; radius 0 for 1: "tiles"),
// draw_tile_fixup (0x46af90; without option bit 0 the flag 0: "fixup-off"; with it the radius one less: "fixup-wide"),
// draw_tile_fixup_2 (0x46b040; without option bit 0 nothing drawn: "fixup2-off"; with it the second square left out:
// "fixup2-on"), the method draw_tile (0x46a4a0; radius 1 for 0: "method", pixels and the map state) and the method
// draw_cursor (0x46ad60, with the cursor's blink held by its word 0x9392b0; nothing drawn: "cursor", the map state, whose
// squares' drawn bits it leaves). quiet.c's holds of draw_tile, draw_tiles and the fixups stay chained in front. MapWin's
// in-view test (0x4216f0, mapwin_in_view_method) is hooked too: answering 0 kept the base screen's exit from centring the
// map (tests/scenes/basewin_calls.scene, "killed-own"). The cursor frame that draw_radius draws over the cursor square (the Texture call at the game words
// 0x939288..0x9392b0) was planted out with no snap changing: written from the disassembly but not yet shown.
// Still the original's: draw_radius_2 (unreferenced).
// STATUS (M5). gen_terrain_poly (0x4632d0, mapwin_terrain_poly) is hooked; checked by mapwin_terrain.scene (9 snaps, all
// matching the original). Plants that changed snaps: the texture variant flipped, the ground's lights, the masks, the sea,
// the landmarks, the grid, growth, borders, coast, rivers, improvements, the landmark sprites, in-sight, the flat colours,
// influence, resources, temperature, the lift, the shading limits, the sprite scale, goodies, site values, the cursor's
// points (the plain snap). Roads, tp_number and the outline of unexplored squares are shown by mapwin_roads.scene (roads and
// a magtube written into the map with `status_tile`, the square byte 5's bits 0x38 with drawing flag 0x80000, the view
// scrolled past the explored land): plants that changed snaps there: the road's direction one off, the tube's texture, the
// lone crossing's texture, the outline's colour, the number one higher. Planted out with no snap changing (written from
// the disassembly, not yet shown): the world map's early return, the sea farm. The texture variant is a draw of the game's little generator seeded with the map square's ADDRESS, so the
// map's place on the heap picks the look (the two terrain looks of the scenes); Chiron's HeapAlloc aligns large blocks to
// 64 KB in test runs (CHIRON_FIXED_TIME) so that it is the same in every run. Called with drawing flag 0x10000000 the
// original skips the ground and draws roads and the rest with points and lights it never set (its stack's leftovers, which
// make large stray polygons); here the lights are 0, so that path differs and is not in the scene.
// STATUS (M3b). draw_base_names (0x467de0, mapwin_draw_base_names) is hooked; checked by mapwin_names.scene (7 snaps, all
// matching). Plants that changed snaps: the name's suffix, the debugging line, the governor's mode, the landmark names,
// their size, the second line's place. The OBJECTIVE word (a base's event bit 0x8000) is shown by mapwin_roads.scene's
// "objective" and "objective-plain" (with and without the second-line option 0x1000): each strcat's label one off changed
// its snap.
// STATUS (M6, M3c). The mouse handlers and the destination lines are hooked, checked by tests/scenes/mapwin_mouse.scene
// (17 snaps, all matching the original), each with the plant (Chiron with it against Chiron without) that changed snaps:
// on_left_click (0x46eba0; told it was a right click: the go-to's release, "goto-done" on), on_right_click (0x46ebe0;
// told it was a left one: the popup menu's, "rmenu" on), on_right_down (0x46ec10; the press word set, so click ignores
// it: no popup menu, "rmenu" on), on_left_down (0x46ed30; no go-to timer started: "goto-drag" on), on_mouse_move
// (0x46f000; the box's text left out: the drag snaps), on_nc_hittest (0x46f660; 2 on the strip: "nc-hit-strip"'s
// answer), on_nc_left_down (0x46f700; the buttons swapped: "nc-zoom-in"), on_button_clicked (0x46f8c0; zoom in and out
// swapped: "zoom-in" on), direct_dest_line (0x4672c0; another colour) and dest_line (0x467430; the path's steps left out):
// the drag snaps; draw_base_dest (0x467970; both loops left out: "routes", through the moves the last line sets, 0x7d3b70,
// since the route lines' dashes move with a counter and count as animation). The Console's map reaches the nc handlers
// only through its own (0x50f680, 0x50fb10), so the scene calls MapWin's directly (scene.c's mw_* entries).
// STATUS (M7). click (0x46d5d0) and right_menu (0x46c0d0) are hooked, checked by tests/scenes/mapwin_click.scene and
// mapwin_rmenu.scene (all snaps matching the original) and mapwin_mouse.scene's go-to and patrol releases. Plants
// (Chiron with it against Chiron without, and against a second plain run, so that a snap counts only when it differs
// from both): click: the magtube instead of the road for a road-to pick ("road-to": the unit's waypoint), the base
// window not opened ("base-open"), the unit not activated ("unit-own"), the view flag inverted for a left click
// ("rmenu-land"), the status panel one square off for Ctrl+Shift+right ("ctrl-shift-r"), no centring for Shift+right
// ("shift-r"), the editor's pending mode and its Ctrl click one square off ("editor-mode", "editor-ctrl"), the
// artillery target one row off ("arty"), no centring at the end ("zin", "zout"), the go-to's order 3 for 0x18
// (mapwin_mouse.scene's "goto-done"). right_menu: the base lines' label ("rmenu-base"), no zoom to the base ("r-zoom"),
// no production ("r-prod"), no hurry ("r-hurry"), the governor's mode one off ("r-explore"), no activation
// ("r-activate"), info one square off ("r-info"), centre on the unit one square off ("r-centre"), the action menu's
// title id ("r-action"), no disband ("r-disband"), no destroy ("r-destroy"), move here one square off ("r-move"), the
// disband and road labels ("rmenu-unit"). Planted but changing no snap: the view flag and set_move of "move the cursor
// here" (already in those states), a forced set_move after a go-to (0x939288 is clear). mapwin_roads.scene shows the
// magtube (3), patrol (8), bombing (11) and drop (4) picks (the Console's pick kind 0x9393c0 poked, then a click): each
// pick's call left out or its order changed snaps from its own on (the unit's orders, the bombing refusal); click's
// delivery-route pick (click_base_dest), reached by MAP's "Show autoforward routes" (drawing flag 0x40000) and a press
// held on a base in the view mode, dragged onto another and let go (its popup's line text one character short changed
// "dest-popup" and "dest-air"); and spare window 1 (a Shift click on the world map, `worldwin 6 120 60 1`, puts it in the
// bottom right panel) with right_menu's world-map menu (its zoom-in label: "spare-menu"; zoom in by 4: "spare-zoom",
// "spare-click"). Not reached by any scene (untested): click_base_dest's port and region refusals; the network-wait
// (0x93a938) and network-lock (0x93f660) paths; the console's edit lock; a right click while the press word +0x1dd7c is
// over 1; Shift+right with option 0x100 off; right_menu's End turn, find unit, help, DISCOVER and CONQUER, name and erase landmark, the editor's unit
// lines, the air unit's home, the bombing run, network go-to and artillery lines and the terraform menu (0x66..0x6a).
// The editor's UNK4 (0x46c020) is uirec.c's (see below).
// clear_terrain (0x46fd90) and get_relative_alt (0x46fe00) are hooked: the cells left zero changed "editor-ctrl" and
// "editor-mode" of mapwin_click.scene (the map editor's climate pass calls clear_terrain); the corner heights 3 higher
// changed the snaps that draw the cursor's square from "road-to" on. clear_alt (0x46fb90) is hooked: it is called only by
// delete_landmark (which alt_set calls whenever a square's altitude changes in a game under way) and by 0x46fd20, a MapWin
// method nothing references. tests/scenes/mapwin_alt.scene changes two squares' altitude through alt_set (the host's
// `alt_set` step); nothing cleared changed "raised", "lowered" and "back" (the squares drawn at their old heights). Clearing
// the square alone (radius 0) changed nothing: its corners, worked out again, are written to its neighbours' cells too.
// quiet.c holds clear_alt and clear_terrain in shadow mode either way.
// STATUS (M8, the M1 tail: the life cycle's set-up and tear-down). All hooked, each with the plant (Chiron with it against
// Chiron without and against a second plain run) that changed a snap or a soak: MapWin_init (0x470920; the new cache freed
// again: every snap of tests/scenes/mapwin_reload.scene, the main map drawn unlit), init_2 (0x470a90; the Console's zoom -3:
// every snap of first_turn.scene), close (0x470f70; the GraphicWin left open: planwin.scene's "closed"), the system set-up
// (0x471030; the lighting table not worked out: first_turn's map snaps; with its reset, the Console cleared as spare window
// 1: mapwin_reload's "rebuilt", after the scene's `open interface_rebuild`, the game's 0x58f450 with 1), the system shut-down
// (0x4710e0; the Console closed with the spare windows: "rebuilt"), init_dummy (0x470ed0; its cache 16 bytes long: the base
// screen's resource panel clears the dummy's cache, which then writes past it, and basewin_farm.scene's snaps from "tile" on
// changed). terrain_fixup (0x4711a0) and mapwin_terrain_fixup (0x471240, from map_init): on a load from the title or the
// game's own Load Game every cache they make is replaced (init, init_dummy) before anything draws with it, so no scene shows
// them; the crosswise loads of CHIRON_SAVE_CHECK=1 CHIRON_SAVE_CHECK_LOAD=1 are not followed by the set-up, and a
// normal-mode soak with them showed the main map flat and unlit (CHIRON_SNAPSHOT) with either plant: terrain_fixup leaving
// the window without a cache, or mapwin_terrain_fixup dropping the Console's. Plants that changed nothing: init_2's flag
// bits (0x40000000 for the Console, 0x80 of the last 0x8c0), modes 1-3's zoom and the base screen's rectangle (draw_view sets
// its own), the world map's and the plan window's GraphicWin flags, the table at 0x7d3c60, the dummy's height unit and
// zeroed cache, the shut-down leaving the dummy or the spare windows open, the reset leaving spare window 1 off, and the
// light bytes of a new cache (forgotten when the zoom changes). Shut-down is reached only through 0x58f450 (a change of
// screen size, a new game from the main loop) and 0x58db30/0x58eff0 (the main loop): Load Game calls it only when 0x9b2074 is
// set, which the load itself overwrites.
// uirec.c writes and checks against recorders the methods nothing references: 0x4712d0 (the cdecl gen_terrain_poly
// wrapper: only the original's gen_radius calls it, and gen_radius is hooked here), the editor's UNK4 0x46c020, 0x468c20,
// the cache clearers 0x46fc30, 0x46fc80, 0x46fce0 and 0x46fd20, and the spare windows' rectangles 0x46fa20 (MAPWIN_UNK5,
// which init_2 calls by its game address).
// 0x470fa0 (a spare window opened again: nothing in the executable references it; wintrack.scene's `map_win_open`) is
// uirec.c's too. Not hooked: the `ret 8` slots at
// 0x471160..0x471190 (empty virtual-table entries) and the static initializer thunks (CRT; skipped as planwin.c did).
// In shadow mode quiet.c keeps its hooks on the cdecl wrappers, set_center and focus: hooks_apply puts them in front of the
// functions here, so drawing stays idle (and the centring held) inside a check as it did for the original's.
// Differences from OpenSMACX/Thinker: none of these bodies is in either; the names are theirs where they have one.
#include "mapwin.h"

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/hooks.h"
// From map.c (its header's on_map would clash with the one here).
int bonus_at(int x, int y, int unused);
int goody_at(int x, int y);
int world_site(int x, int y, int sea);
int whose_territory(int faction, int x, int y, int *base, int ignore_comm);
int is_sensor(int x, int y);
void site_set(int x, int y, int site);
#include "../engine/base.h"
#include "../engine/veh.h"
#include "../engine/menu.h"
#include "../engine/score.h"
#include "../engine/sprite.h"
#include "../engine/text.h"
#include "../engine/texture.h"
#include "../engine/win.h"
#include "tutwin.h"
#include "ui.h"

enum {
    MAPWIN_ON = 0x1dd74, MAPWIN_TOGGLE_B = 0x1dd78, MAPWIN_ZOOM = 0x1dd98, MAPWIN_CENTER_X = 0x1dd9c, MAPWIN_CENTER_Y = 0x1dda0,
    MAPWIN_CURSOR = 0x1ef4c, MAPWIN_CURSOR_SHAPE = 0x1ef50, SCREEN_WIDTH = 0x939e5c, SCREEN_HEIGHT = 0x9b7b20, PANEL_HEIGHT = 0x7af59c, PLAYER = 0x9392b8, START_X = 0x9392c0,
    START_Y = 0x939340, MAPWIN_TILE_LEFT = 0x1dda4, MAPWIN_TILE_TOP = 0x1dda8, MAPWIN_PIXEL_LEFT = 0x1ddac, MAPWIN_PIXEL_TOP = 0x1ddb0,
    MAPWIN_TILE_W = 0x1ddb4, MAPWIN_TILE_H = 0x1ddb8, MAPWIN_STEP_X = 0x1ddbc, MAPWIN_STEP_Y = 0x1ddc0, MAPWIN_COLS_A = 0x1ddcc, MAPWIN_ROWS_A = 0x1ddd0, MAPWIN_COLS_B = 0x1ddd4,
    MAPWIN_ROWS_B = 0x1ddd8,
    MAPWIN_HEIGHT_UNIT = 0x1dd6c, LIFT_SCALE = 0x691e6c, LIFT_SCALE_DIV = 0x691e70, CORNER_ART = 0x685684, BUMP_LANDMARK = 0x7d3b74,
    BUMP_1 = 0x7f65d0, BUMP_200 = 0x7f655c, BUMP_100 = 0x7d3a78, BUMP_800 = 0x7f64e8, CORNER_DX = 0x685ea0, CORNER_DY = 0x685ee0,
    MAPWIN_UNIT = 0x1ddc8, MAPWIN_UNIT_2 = 0x1ddc4, MAPWIN_LIFT_A = 0x1dddc, MAPWIN_LIFT_B = 0x1dde0, MAPWIN_CACHED_UNIT = 0x1eec4,
    MAPWIN_CACHED_ZOOM = 0x1eec0, MAPWIN_FONT_A = 0x1eec8, MAPWIN_FONT_A_SIZE = 0x1eef0, MAPWIN_FONT_B = 0x1eef4,
    MAPWIN_FONT_B_SIZE = 0x1ef1c, MAPWIN_FONT_C = 0x1ef20, MAPWIN_FONT_C_SIZE = 0x1ef48, SCROLL_BOX = 0x7d3c28, TILE_COUNT = 0x949884,
    GAME_OPTIONS = 0x9a6494, VIEW_FLAGS = 0x9a64c0, VIEW_FACTION = 0x939284, WORD_93F660 = 0x93f660,
    WORD_93A938 = 0x93a938, WORD_939288 = 0x939288, WORD_9392A8 = 0x9392a8, WORD_9392B0 = 0x9392b0, WORD_939294 = 0x939294,
    CURSOR_SMALL = 0x75b858, CURSOR_BIG = 0x787fb8, CURSOR_POINTS = 0x7d3be8, MAP_WINS = 0x7d3c3c, TUTWIN = 0x8c6e68,
    LIGHTING = 0x7f6688, LIGHT_1 = 0x685a24, LIGHT_2 = 0x685b60, LIGHT_200 = 0x7f6750,
};
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
enum {
    TITLE_WIN = 0x937118, TITLE_DEST = 0x6874c4, VEH_FACTION = 0x952836, VEH_SIZE = 0x34, WORLD_WIN = 0x8e9f60,
    WORLD_FOLLOW = 0x4c3ea0, WORD_9392AC = 0x9392ac, MAPWIN_SCROLLING = 0x21a44,
    DRAW_BASE_NAMES = 0x467de0, WARS_COLORS = 0x68f9f4, WARS_SPACE = 0x68637c, WARS_AFTER = 0x682e94, GRAPHIC_WIN_FILL_3 = 0x5d5440,
    MAPWIN_COLS_BOX = 0x21a48, MAPWIN_ROWS_BOX = 0x21a58, MAPWIN_TRACKS_MOUSE = 0x1dd80, FACTION_NOUN = 0x9472d0, FACTION_NOUN_STEP = 0x59c, NOUN_GENDER = 0x9bbfec,
    NOUN_PLURAL = 0x9bbff0, LEGEND_DX = 0x66ef50, LEGEND_DY = 0x66ef74, LEGEND_NUMBER = 0x66ef98, FONT_FACE = 0x691b2c, WORD_93A940 = 0x93a940, WORD_9B2070 = 0x9b2070,
    WORD_9A649C = 0x9a649c, WORD_6E8134 = 0x6e8134, VEH_MOVING = 0x689f30, VEH_BATTLE = 0x689f28, VEH_THIRD = 0x689f2c,
    ACTIVE_VEH = 0x93928c, WORD_9A64E8 = 0x9a64e8, VEH_TEST_A = 0x5c1a20, VEH_TEST_B = 0x5c1b70,
};
enum { MAPWIN_WIN = 0x21a6c, MAPWIN_CACHE = 0x4, MAPWIN_FLAGS = 0x1dd70, FLAGS_NO_BUTTONS = 0x80000000, CONSOLE = 0x9156b0, STR_BUFFER = 0x9b86a0 };

// ---- Pure parts -------------------------------------------------------------------------------------------------

// The distance a straight destination line counts (dest_line, 0x467430): the columns apart (the shorter way round a map
// that wraps, when they are more than half its width apart) and the rows apart, added.
int mapwin_square_span(int x1, int y1, int x2, int y2, int width, int half_width, int flat) {
    int dx = abs(x1 - x2);
    if (!flat && dx > half_width) dx = width - dx;
    return abs(y1 - y2) + dx;
}

// A destination line's colour by the move's kind (direct_dest_line, 0x4672c0): land 0xfa, sea 0xfe, air 0xf9; any other kind
// takes the first square's row as its colour (the original reads the wrong argument). Off the go-to's box a sea line is put
// one pixel lower and right and an air line one higher (*dx, *dy), for a shadow.
int mapwin_line_color(int kind, int y1, int boxed, int *dx, int *dy) {
    *dx = *dy = 0;
    switch (kind) {
    case 0: return 0xfa;
    case 1:
        if (!boxed) *dx = *dy = 1;
        return 0xfe;
    case 2:
        if (!boxed) *dy = -1;
        return 0xf9;
    default: return y1;
    }
}

// The button of a map window's frame under (x, y) (on_nc_left_down, 0x46f700): four buttons 0x11 wide, every 0x15 pixels
// from the strip's left, on rows 14 to 30, are buttons 3, 2, 1 and 0; -1 for none.
int mapwin_frame_button(int x, int y, int left) {
    for (int id = 3; id >= 0; id--, left += 0x15)
        if (x >= left && x < left + 0x11 && y >= 0xe && y < 0x1f) return id;
    return -1;
}

// The GraphicWin flags mapwin_init_2 (0x470a90) gives MapWin_init: 0x20000430, the plan window's (mode 3) 0x400020, a spare
// window's (mode 0, its number not 0) 0x20010430; the world map's without bit 0x10 and with 0x40400001.
uint32_t mapwin_window_flags(int mode, int number, int world_map) {
    uint32_t flags = 0x20000430;
    if (mode == 3) flags = 0x400020;
    else if (!mode && number) flags = 0x20010430;
    if (world_map) flags = (flags & ~0x10u) | 0x40400001;
    return flags;
}

// The rectangle of a spare map window past those whose rectangles are kept (mapwin_init_2): a 400-pixel square, 40 pixels
// down and right for each number.
void mapwin_spare_rect(int number, int32_t rect[4]) {
    rect[0] = rect[1] = number * 40;
    rect[2] = rect[3] = number * 40 + 400;
}

void mapwin_middle(int width, int height, int *x, int *y) {
    int cy = height / 2, cx = width / 2;
    *y = cy;
    *x = cx ^ ((cx ^ cy) & 1);
}

int mapwin_tile_column(int x, int y, const struct mapwin_view *v, int width, int flat) {
    if (y >= v->top && y < v->top + v->rows) {
        int xx = x;
        if (!flat) {
            if (xx < v->left) xx = width + x;
            if (xx >= v->left + v->cols) xx -= width;
        }
        if (xx >= v->left && xx < v->left + v->cols) {
            int dx = x - v->left;
            if (!flat) {
                if (dx < 0) dx += width;
                else if (dx >= width) dx -= width;
            }
            return dx;
        }
    }
    int dx = x - v->left;
    if (dx > width / 2) dx -= width;
    if (dx < -(width / 2)) dx += width;
    return dx;
}

// Wraps column x round a map `width` wide once either way, unless the map is flat.
static int wrap(int x, int width, int flat) {
    if (flat) return x;
    if (x < 0) return x + width;
    return x >= width ? x - width : x;
}

int mapwin_pixel_column(int px, int py, const struct mapwin_grid *g, int *x, int *y) {
    if (px >= g->win_w || py >= g->win_h) return 1;
    px -= g->pixel_left;
    py -= g->pixel_top;
    if (px < 0 || py < 0) return 1;
    // A first guess from the rectangles of whole squares and of squares offset by half a square: the row is the one above
    // the guess's, and the column one of the two either side of where the guesses meet.
    int a = wrap(g->left + px / g->tile_w * 2 + 1, g->width, g->flat);
    int row = g->top + py / g->tile_h * 2 + 1;
    int c = wrap(g->left + (px - g->half_w) / g->tile_w * 2 + 1, g->width, g->flat);
    int col, odd;
    if (c == a) col = a + 1, odd = 1;
    else col = a - 1, odd = 0;
    row--;
    int e = (odd ? col : a) - g->left;  // the column right of the guess when they agree, the guess itself when not
    int d1 = g->half_w * wrap(e - 1, g->width, g->flat);
    int span = g->half_w * wrap(e, g->width, g->flat) - d1;
    px -= d1;
    // Down the zigzag of square edges between the two columns, until the point lies above the edge (the corners' heights
    // lift each edge).
    for (;;) {
        int top, bottom;
        if (odd) {
            odd = 0;
            top = (row - g->top) * g->half_h - g->corner(g->ctx, col, row, 1);
            bottom = (row - g->top - 1) * g->half_h - g->corner(g->ctx, col, row, 2);
            col--;
        } else {
            odd = 1;
            top = (row - g->top - 1) * g->half_h - g->corner(g->ctx, col, row, 2);
            bottom = (row - g->top) * g->half_h - g->corner(g->ctx, col, row, 3);
            col++;
        }
        row++;
        if ((bottom - top) * px > (py - top) * span) break;
    }
    *x = wrap(col, g->width, g->flat);
    *y = row - 2;
    return *y < 0 || *y >= g->height || *x < 0 || *x >= g->width;
}

int mapwin_quick_root(int n) {
    if (n <= 1) return n;
    int c = n >> 1, prev;
    do {
        prev = c;
        c = (n / c + c) >> 1;
    } while (c < prev);
    return prev;
}

void mapwin_lighting_table(int8_t table[4][7][7]) {
    for (int side = 0; side < 4; side++)
        for (int i = -3; i <= 3; i++)
            for (int k = -3; k <= 3; k++) {
                // The slope's two components, turned to face each side in turn.
                int a = 0, b = 0;
                switch (side) {
                case 0: a = i, b = k; break;
                case 1: a = -k, b = i; break;
                case 2: a = -i, b = -k; break;
                case 3: a = k, b = -i; break;
                }
                a *= 100, b *= 100;
                int root = mapwin_quick_root(a * a + b * b), v = -(3 * (a + b));
                if (root) v /= root;
                table[side][i + 3][k + 3] = (int8_t)v;
            }
}

int mapwin_focus_target(const struct mapwin_focus_view *v, int x, int y, int *cx, int *cy) {
    int moved = 0, m = v->margin, w = v->width;
    int right = wrap(v->left + v->cols_b * 2 - 2, w, v->flat), bottom = v->top + v->rows_b * 2 - 2;
    int col = x;
    if (!v->flat && x <= v->cols_a * 2 && v->left >= w - v->cols_a * 2) col = x + w;
    if (!v->pixel_left) {
        if (v->flat) {
            int hi = w - m - 1;
            if (col < m || hi < m) col = m;
            else if (col > hi) col = hi;
            if (col & 1) col--;
            if (y & 1) col++;
        }
        if (col <= v->left + m || col >= right - m) moved = 1;
    }
    int row = y;
    if (!v->pixel_top) {
        int hi = v->height - m - 1;
        if (y < m || hi < m) row = m;
        else if (y > hi) row = hi;
        if (col & 1) col--;
        if (row & 1) col++;
        if (row <= v->top + m || row >= bottom - m) moved = 1;
    }
    if (moved) *cx = col, *cy = row;
    return moved;
}

int mapwin_center_column(int x, int y, int width, int flat, int *px) {
    if ((x ^ y) & 1) {
        if (x & 1) x--;
        if (y & 1) x++;
    }
    *px = x;
    return wrap(x, width, flat);
}

static int mapwin_corner(uint8_t *mw, int x, int y, int corner);

// ---- Geometry -------------------------------------------------------------------------------------------------

// How much of the window's foot lies behind the main screen's panel. The original's main map ends where the panel starts, and
// so does Chiron's on a screen up to 1024 wide; on a wider one the panel does not reach the sides, and the Console's window
// goes on to the foot of the screen (console_desktop_rect), so the map fills the corners the original leaves black. The view's
// rows (MAPWIN_ROWS_A and _B), its centre, the scroll box and the scrolling's limits stay those of the part above the panel, as
// everything outside this file takes them; only the drawing goes on below.
int mapwin_behind_panel(int win_h, int screen_h, int panel_h) {
    int behind = win_h - (screen_h - panel_h);
    return behind > 0 ? behind : 0;
}

static int behind_panel(const uint8_t *mw) {
    if (mw != game_at(CONSOLE)) return 0;
    const uint8_t *win = mw + *(const int32_t *)(*(uint8_t *const *)mw + 4);
    return mapwin_behind_panel(-*(const int32_t *)(win + 0x4c8), word(SCREEN_HEIGHT), word(PANEL_HEIGHT));
}

// The rows of squares the window draws: the view's two halves, and the rows behind the panel's height.
static int drawn_rows(const uint8_t *mw) {
    int rows = *(const int32_t *)(mw + MAPWIN_ROWS_A) + *(const int32_t *)(mw + MAPWIN_ROWS_B), behind = behind_panel(mw);
    int step = *(const int32_t *)(mw + MAPWIN_STEP_Y);
    return behind && step > 0 ? rows + (behind + step - 1) / step : rows;
}

// Whether square (x, y) is in the window's view at least `margin` squares in from its edges (0x4216f0, with the column taken
// across the map's edge when it wraps). With a margin, a land square on the map above the shore must also be lifted no
// higher than the top's margin allows (its row less its height, plus 3).
static int in_view_margin(uint8_t *mw, int x, int y, int margin, int rows) {
    int top = *(int32_t *)(mw + MAPWIN_TILE_TOP), left = *(int32_t *)(mw + MAPWIN_TILE_LEFT);
    if (margin && y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width) {
        int height = *(uint8_t *)((uint8_t *)*game_map + (y * *game_map_half_width + (x >> 1)) * 44);
        if ((height & 0xe0) > 0x60 && y - (height >> 5) + 3 < top + margin) return 0;
    }
    if (y < top + margin) return 0;
    if (y >= top + rows - margin) return 0;
    int cols = *(int32_t *)(mw + MAPWIN_COLS_A) + *(int32_t *)(mw + MAPWIN_COLS_B), xx = x;
    if (!(*game_map_flat & 1)) {
        if (x < left + margin) xx = *game_map_width + x;
        if (xx >= left + cols - margin) xx -= *game_map_width;
    }
    return xx >= left + margin && xx < left + cols - margin;
}

// Whether the window draws the square.
static int in_view(uint8_t *mw, int x, int y) { return in_view_margin(mw, x, y, 0, drawn_rows(mw)); }

// The method itself (0x4216f0), which the base screen's exit and the scenario editor call by address.
static int UI_THIS mapwin_in_view_method(uint8_t *mw, int x, int y, int margin) {
    return in_view_margin(mw, x, y, margin, *(int32_t *)(mw + MAPWIN_ROWS_A) + *(int32_t *)(mw + MAPWIN_ROWS_B));
}

// Where square (x, y) lies on the window: its column counted from the view's left (across the map's edge when the map wraps,
// the nearer way round for a square outside the view), the height of the ground there (the mean of the four corners' offsets,
// halved twice with the sign kept) taken off its row's place.
static void UI_THIS mapwin_tile_to_pixel(uint8_t *mw, int x, int y, int *px, int *py) {
    struct mapwin_view v = {
        .left = *(int32_t *)(mw + MAPWIN_TILE_LEFT), .top = *(int32_t *)(mw + MAPWIN_TILE_TOP),
        .cols = *(int32_t *)(mw + MAPWIN_COLS_A) + *(int32_t *)(mw + MAPWIN_COLS_B),
        .rows = drawn_rows(mw),
    };
    int dx = mapwin_tile_column(x, y, &v, *game_map_width, *game_map_flat & 1);
    *px = *(int32_t *)(mw + MAPWIN_STEP_X) * (dx - 1) + *(int32_t *)(mw + MAPWIN_PIXEL_LEFT);
    int alt = mapwin_corner(mw, x, y, 4);
    alt += mapwin_corner(mw, x, y, 3);
    alt += mapwin_corner(mw, x, y, 2);
    alt += mapwin_corner(mw, x, y, 1);
    *py = (y - *(int32_t *)(mw + MAPWIN_TILE_TOP) - 1) * *(int32_t *)(mw + MAPWIN_STEP_Y) + *(int32_t *)(mw + MAPWIN_PIXEL_TOP) - (alt >> 2);
}

// The map square (x, y) and its first byte, whose top three bits are its height (3 and up for land).
static uint8_t *square(int x, int y) { return (uint8_t *)*game_map + (y * *game_map_half_width + (x >> 1)) * 44; }

// How far a square's height lifts it on screen per height step: the zoomed scale (0x691e6c / 0x691e70) when set, else the
// window's height unit times (zoom + 16) / 16.
static int lift_unit(uint8_t *mw) {
    int scale = word(LIFT_SCALE), unit = *(int32_t *)(mw + MAPWIN_HEIGHT_UNIT);
    if (scale > 0) return scale * unit / word(LIFT_SCALE_DIV);
    return (*(int32_t *)(mw + MAPWIN_ZOOM) + 16) * unit / 16;
}

// The landmark (bit 1) or terrain feature (bits 0, 9, 8, 11 in that order) bump at corner `corner` of a square whose third
// word is `w`: a byte of the bump table for that art, looked up through the per-art corner table (the first unsigned).
static int corner_bump(uint32_t w, int corner) {
    int art = (int32_t)w >> 24;
    uint8_t i = *(uint8_t *)game_at(CORNER_ART + art * 5 + corner);
    if (w & 0x2) return *(uint8_t *)game_at(BUMP_LANDMARK + i);
    if (w & 0x1) return *(int8_t *)game_at(BUMP_1 + i);
    if (w & 0x200) return *(int8_t *)game_at(BUMP_200 + i);
    if (w & 0x100) return *(int8_t *)game_at(BUMP_100 + i);
    if (w & 0x800) return *(int8_t *)game_at(BUMP_800 + i);
    return 0;
}

// Adds a square's bump to its lift, capped at 127 up or -127 down.
static int bumped(uint8_t *mw, int v, int bump) {
    if (bump > 0) {
        v += lift_unit(mw) * bump / 100;
        if (v >= 127) v = 127;
    } else if (bump < 0) {
        v += lift_unit(mw) * bump / 100;
        if (v <= -127) v = -127;
    }
    return v;
}

// How far square (x, y)'s centre (corner 0) or corner 1-4 is lifted on screen, from the window's cache (a byte per corner,
// 0xff for not worked out yet) when it has one. A centre is its height above the shore times the lift unit, plus its bump; a
// corner is the mean of the centres of the four squares that meet there (0 if any is off the map or sea), plus its bump. A
// corner's value is written to all four squares' cache entries, with the four squares' summed heights, against each one's
// own, as a 4-bit shading code in their word at +0xa (4 when a square was off the map or sea).
static int mapwin_corner(uint8_t *mw, int x, int y, int corner) {
    int width = *game_map_width;
    if (y < 0 || y >= *game_map_height || x < 0 || x >= width) return 0;
    uint8_t *sq = square(x, y);
    if ((sq[0] & 0xe0) < 0x60) return 0;
    uint8_t *cache = *(uint8_t **)(mw + MAPWIN_CACHE);
    if (!cache) return 0;
    uint8_t *entry = cache + ((width >> 1) * y + (x >> 1)) * 12;
    if (entry[4 + corner] != 0xff) return (int8_t)entry[4 + corner];
    int bump = corner_bump(*(uint32_t *)(sq + 0xc), corner);
    if (!corner) {
        int v = bumped(mw, ((sq[0] >> 5) - 3) * lift_unit(mw), bump);
        entry[4] = v >= 127 ? 127 : v;
        return v;
    }
    const int32_t *dx = (const int32_t *)game_at(CORNER_DX) + (corner - 1) * 4, *dy = (const int32_t *)game_at(CORNER_DY) + (corner - 1) * 4;
    int flat = *game_map_flat & 1, sum = 0, heights = 0, off_map = 0;
    for (int i = 0; i < 4; i++) {
        int nx = wrap(x + dx[i], width, flat), ny = y + dy[i];
        if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= width || (square(nx, ny)[0] & 0xe0) < 0x60) {
            sum = 0, heights = 12, off_map = 1;
            break;
        }
        sum += mapwin_corner(mw, nx, ny, 0);
        heights += square(nx, ny)[0] >> 5;
    }
    int v = bumped(mw, sum >> 2, bump);
    for (int k = -2, i = 0; k < 2; k++, i++) {
        int nx = wrap(x + dx[i], width, flat), ny = y + dy[i];
        if (ny < 0 || ny >= *game_map_height || nx < 0 || nx >= width) continue;
        cache = *(uint8_t **)(mw + MAPWIN_CACHE);
        if (!cache) continue;
        uint8_t *e = cache + ((width >> 1) * ny + (nx >> 1)) * 12;
        e[5 + (k & 3)] = v >= 127 ? 127 : v;
        int shift = (k & 3) * 4, code = off_map ? 4 : (heights - (square(nx, ny)[0] >> 5) * 4 + 4) & 0xf;
        *(uint16_t *)(e + 0xa) = (*(uint16_t *)(e + 0xa) & ~(0xf << shift)) | code << shift;
    }
    return v;
}

static int corner_of(void *mw, int x, int y, int corner) { return mapwin_corner(mw, x, y, corner); }
static int UI_THIS mapwin_corner_hook(uint8_t *mw, int x, int y, int corner) { return mapwin_corner(mw, x, y, corner); }

// The square under window pixel (px, py): 0 and the square in (*x, *y), or 1 if the pixel is off the map (the square is
// still written when the pixel is on the window).
static int UI_THIS mapwin_pixel_to_tile(uint8_t *mw, int px, int py, int *x, int *y) {
    uint8_t *win = mw + *(int32_t *)(*(uint8_t **)mw + 4);
    struct mapwin_grid g = {
        .win_w = *(int32_t *)(win + 0x4c4), .win_h = -*(int32_t *)(win + 0x4c8),
        .left = *(int32_t *)(mw + MAPWIN_TILE_LEFT), .top = *(int32_t *)(mw + MAPWIN_TILE_TOP),
        .pixel_left = *(int32_t *)(mw + MAPWIN_PIXEL_LEFT), .pixel_top = *(int32_t *)(mw + MAPWIN_PIXEL_TOP),
        .tile_w = *(int32_t *)(mw + MAPWIN_TILE_W), .tile_h = *(int32_t *)(mw + MAPWIN_TILE_H),
        .half_w = *(int32_t *)(mw + MAPWIN_STEP_X), .half_h = *(int32_t *)(mw + MAPWIN_STEP_Y),
        .width = *game_map_width, .height = *game_map_height, .flat = *game_map_flat & 1, .corner = corner_of, .ctx = mw,
    };
    return mapwin_pixel_column(px, py, &g, x, y);
}

// The game's lighting table (0x470420): for each of a square's four sides, the light on a slope of each pair of shading codes.
static void UI_CDECL mapwin_compute_lighting_table(void) {
    mapwin_lighting_table((int8_t(*)[7][7])game_at(LIGHTING));
}

// The light on side `side` (0-3) of square (x, y), from the cache when worked out: 0 off the map, -128 with no cache, 0 on
// sea (cached as 0x80). Otherwise the corners are worked out (which writes the shading codes), and the side's entry of the
// lighting table for its two corners' codes is cached (plus 128) and returned. A side above 3 reads no table and gives 255.
static int mapwin_brightness(uint8_t *mw, int x, int y, int side) {
    int width = *game_map_width;
    if (y < 0 || y >= *game_map_height || x < 0 || x >= width) return 0;
    uint8_t *cache = *(uint8_t **)(mw + MAPWIN_CACHE);
    if (!cache) return -128;
    int index = (width >> 1) * y + (x >> 1);
    uint8_t *entry = cache + index * 12 + side;
    int cached = *entry;
    if (cached != 0xff) return cached - 128;
    if ((square(x, y)[0] & 0xe0) < 0x60) {
        *entry = 0x80;
        return 0;
    }
    int codes[4];
    for (int c = 0; c < 4; c++) {
        mapwin_corner(mw, x, y, c + 1);
        cache = *(uint8_t **)(mw + MAPWIN_CACHE);
        codes[c] = cache ? *(uint16_t *)(cache + ((*game_map_width >> 1) * y + (x >> 1)) * 12 + 0xa) >> (c * 4) & 0xf : 0;
    }
    int v = cached;
    if (side >= 0 && side <= 3) v = *(int8_t *)game_at(LIGHTING - 8 + side * 49 + codes[side] * 7 + codes[(side + 1) & 3]);
    cache[((*game_map_width >> 1) * y + (x >> 1)) * 12 + side] = (uint8_t)(v + 0x80);
    return v;
}

static int UI_THIS mapwin_get_brighting(uint8_t *mw, int x, int y, int side) { return mapwin_brightness(mw, x, y, side); }

// The light at square (x, y)'s centre (corner 0: the mean of its four sides) or at corner 1-4 (the mean of the two sides of
// each of the four squares meeting there that face the corner), plus the brightness of a terrain feature (bit 0), landmark
// (bit 1) or feature bit 9 drawn there.
static int UI_THIS mapwin_get_point_light(uint8_t *mw, int x, int y, int corner) {
    uint32_t w = *(uint32_t *)(square(x, y) + 0xc);
    int art = (int32_t)w >> 24, bonus = 0;
    uint32_t table = w & 0x1 ? LIGHT_1 : w & 0x2 ? LIGHT_2 : w & 0x200 ? LIGHT_200 : 0;
    if (table && art >= 0) bonus = *(int8_t *)game_at(table + *(uint8_t *)game_at(CORNER_ART + art * 5 + corner));
    int sum = 0;
    if (!corner) {
        for (int side = 0; side < 4; side++) sum += mapwin_brightness(mw, x, y, side);
        return (sum >> 2) + bonus;
    }
    const int32_t *dx = (const int32_t *)game_at(CORNER_DX) + (corner - 1) * 4, *dy = (const int32_t *)game_at(CORNER_DY) + (corner - 1) * 4;
    for (int k = -2, i = 0; k < 2; k++, i++) {
        sum += mapwin_brightness(mw, wrap(x + dx[i], *game_map_width, *game_map_flat & 1), y + dy[i], (k - 1) & 3);
        sum += mapwin_brightness(mw, wrap(x + dx[i], *game_map_width, *game_map_flat & 1), y + dy[i], k & 3);
    }
    return (sum >> 3) + bonus;
}

// What the Windows call IntersectRect does (the original calls it): the overlap of two rectangles into `out`, all zeros when
// they do not overlap.
static int intersect(int32_t *out, const int32_t *a, const int32_t *b) {
    int32_t r[4] = {a[0] > b[0] ? a[0] : b[0], a[1] > b[1] ? a[1] : b[1], a[2] < b[2] ? a[2] : b[2], a[3] < b[3] ? a[3] : b[3]};
    if (r[0] >= r[2] || r[1] >= r[3]) {
        out[0] = out[1] = out[2] = out[3] = 0;
        return 0;
    }
    for (int i = 0; i < 4; i++) out[i] = r[i];
    return 1;
}

static int on_map(int x, int y) { return y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width; }

// The rectangle of the window that the squares within `radius` of (x, y) cover, cut to the window's drawing area, in `out`;
// 1 if it is not empty. Its left is the least left of the column 2 * radius to the west's squares, its right the greatest of
// the column past the east edge, its top the least top of the row to the north (0 when that row is off the map) less half a
// square, its bottom the greatest of the row past the south edge (the window's foot when off the map); the edge rows' squares
// are taken without wrapping or a check. A single square's rectangle is widened by a quarter each way and cut again.
static int UI_THIS mapwin_compute_clip(uint8_t *mw, int x, int y, int radius, int32_t *out) {
    int width = *game_map_width, flat = *game_map_flat & 1, px, py;
    int32_t rect[4] = {100000, 0, 0, 0};
    int col = wrap(x - 2 * radius, width, flat);
    for (int j = -radius; j <= radius; j++) {
        int ty = y + 2 * j;
        if (!on_map(col, ty)) continue;
        mapwin_tile_to_pixel(mw, col, ty, &px, &py);
        if (px < rect[0]) rect[0] = px;
    }
    col = wrap(x + 2 * radius + 2, width, flat);
    for (int j = -radius; j <= radius; j++) {
        int ty = y + 2 * j;
        if (!on_map(col, ty)) continue;
        mapwin_tile_to_pixel(mw, col, ty, &px, &py);
        if (px > rect[2]) rect[2] = px;
    }
    int ty = y - 2 * radius;
    rect[1] = 100000;
    if (!on_map(x, ty)) rect[1] = 0;
    else
        for (int j = -radius; j <= radius; j++) {
            mapwin_tile_to_pixel(mw, x + 2 * j, ty, &px, &py);
            if (py < rect[1]) rect[1] = py;
        }
    uint8_t *win = mw + *(int32_t *)(*(uint8_t **)mw + 4);
    ty = y + 2 * radius + 2;
    if (!on_map(x, ty)) rect[3] = -*(int32_t *)(win + 0x4c8);
    else
        for (int j = -radius; j <= radius; j++) {
            mapwin_tile_to_pixel(mw, x + 2 * j, ty, &px, &py);
            if (py > rect[3]) rect[3] = py;
        }
    rect[1] -= *(int32_t *)(mw + MAPWIN_STEP_Y);
    const int32_t *area = (const int32_t *)(win + 0x474);
    if (intersect(out, rect, area)) {
        if (!radius) {
            int dy = (rect[3] - rect[1]) / 4, dx = (rect[2] - rect[0]) / 4;
            rect[0] -= dx, rect[2] += dx, rect[1] -= dy, rect[3] += dy;
        }
        intersect(out, rect, area);
    }
    return out[2] - out[0] > 0 && out[3] - out[1] > 0;
}

// Sets every byte of each cached square's entry from `from` to `to` (excluded) to 0xff: not worked out yet.
static void forget(uint8_t *mw, int from, int to) {
    for (int i = 0; i < word(TILE_COUNT); i++)
        for (int j = from; j < to; j++) (*(uint8_t **)(mw + MAPWIN_CACHE))[i * 12 + j] = 0xff;
}

// The view's sizes for the window's zoom: the square unit (a quarter of the zoomed 50, at least 1) and the squares' sizes
// from it, how many columns and rows fill the window (no more than half the map's; a smaller map is centred), the top-left
// square kept on the map's edge rows and on the centre's parity, the Console's scroll box, the heights' lift (one third of
// it, and a smaller height unit, with the 0x10000 option), and, when the zoom changed, the cache's corners and lights
// forgotten and the three label fonts sized from the square height.
static void UI_THIS mapwin_calculate_dimensions(uint8_t *mw) {
    int32_t *f = (int32_t *)mw;  // fields by byte offset / 4
#define F(off) f[(off) / 4]
    F(MAPWIN_PIXEL_LEFT) = F(MAPWIN_PIXEL_TOP) = 0;
    int zoom = F(MAPWIN_ZOOM), scaled = word(LIFT_SCALE) > 0 ? word(LIFT_SCALE) * 50 / word(LIFT_SCALE_DIV) : (zoom + 16) * 50 / 16;
    F(MAPWIN_UNIT) = (scaled + 1) / 4;
    if (F(MAPWIN_UNIT) < 1) F(MAPWIN_UNIT) = 1;
    int u = F(MAPWIN_UNIT);
    F(MAPWIN_UNIT_2) = 2 * u;
    F(MAPWIN_STEP_X) = 4 * u;
    F(MAPWIN_STEP_Y) = 2 * u;
    F(MAPWIN_TILE_W) = 8 * u;
    F(MAPWIN_TILE_H) = 4 * u;
    uint8_t *win = mw + *(int32_t *)(*(uint8_t **)mw + 4);
    int win_w = *(int32_t *)(win + 0x4c4), win_h = -*(int32_t *)(win + 0x4c8) - behind_panel(mw);
    F(MAPWIN_COLS_A) = (win_w + 8 * u - 1) / (8 * u);
    F(MAPWIN_ROWS_A) = (4 * u + win_h + 2 * u - 1) / (4 * u);
    F(MAPWIN_COLS_B) = (win_w + 4 * u + 8 * u - 1) / (8 * u);
    F(MAPWIN_ROWS_B) = (4 * u + win_h + 2 * u - 1) / (4 * u);
    int cx = F(MAPWIN_CENTER_X), cy = F(MAPWIN_CENTER_Y);
    if (mw == game_at(CONSOLE)) {
        *(int32_t *)game_at(SCROLL_BOX) = cx - F(MAPWIN_COLS_A) + 4;
        *(int32_t *)game_at(SCROLL_BOX + 4) = cy - F(MAPWIN_ROWS_A) + 4;
        *(int32_t *)game_at(SCROLL_BOX + 8) = F(MAPWIN_COLS_A) + cx - 4;
        *(int32_t *)game_at(SCROLL_BOX + 12) = cy + F(MAPWIN_ROWS_A) - 6;
    }
    int width = *game_map_width, height = *game_map_height;
    if (F(MAPWIN_COLS_A) > width / 2) {
        F(MAPWIN_COLS_A) = width / 2;
        F(MAPWIN_COLS_B) = width / 2 + 1;
        F(MAPWIN_PIXEL_LEFT) = (win_w - F(MAPWIN_COLS_A) * F(MAPWIN_TILE_W)) / 2;
    }
    if (F(MAPWIN_ROWS_A) > height / 2) {
        F(MAPWIN_ROWS_A) = height / 2;
        F(MAPWIN_ROWS_B) = height / 2 + 1;
        F(MAPWIN_PIXEL_TOP) = -((-win_h + F(MAPWIN_ROWS_A) * F(MAPWIN_TILE_H)) / 2);
    }
    if (F(MAPWIN_COLS_A) > width / 2) F(MAPWIN_COLS_A) = width / 2;
    if (F(MAPWIN_COLS_B) > width / 2) F(MAPWIN_COLS_B) = width / 2;
    int top = cy - F(MAPWIN_ROWS_A), limit = height + 2 * (2 - F(MAPWIN_ROWS_A));
    if (top < -2 || limit < -2) top = -2;
    else if (top > limit) top = limit;
    F(MAPWIN_TILE_TOP) = top;
    int flat = *game_map_flat & 1, left = wrap(cx - F(MAPWIN_COLS_A), width, flat);
    if (flat) {
        limit = width + 2 * (2 - F(MAPWIN_COLS_A));
        if (left < -4 || limit < -4) left = -4;
        else if (left > limit) left = limit;
    }
    F(MAPWIN_TILE_LEFT) = left ^ ((left ^ top) & 1);
    int lifted = (F(MAPWIN_FLAGS) & 2) && zoom > -11, scale = word(LIFT_SCALE);
    int lift_a = !lifted ? 0 : scale > 0 ? scale * 12 / word(LIFT_SCALE_DIV) : (zoom * 3 + 48) * 4 / 16;
    int lift_b = !lifted ? 0 : scale > 0 ? scale * 4 / word(LIFT_SCALE_DIV) : (zoom * 4 + 64) / 16;
    F(MAPWIN_LIFT_A) = lift_a;
    F(MAPWIN_LIFT_B) = lift_b;
    F(MAPWIN_HEIGHT_UNIT) = 25;
    if (word(GAME_OPTIONS) & 0x10000) {
        F(MAPWIN_HEIGHT_UNIT) = 8;
        F(MAPWIN_LIFT_A) = lift_a / 3;
        F(MAPWIN_LIFT_B) = lift_b / 3;
    }
    if (F(MAPWIN_HEIGHT_UNIT) != F(MAPWIN_CACHED_UNIT)) {
        F(MAPWIN_CACHED_UNIT) = F(MAPWIN_HEIGHT_UNIT);
        if (F(MAPWIN_CACHE)) forget(mw, 4, 9);
    }
    if (F(MAPWIN_ZOOM) == F(MAPWIN_CACHED_ZOOM)) return;
    if (F(MAPWIN_CACHE)) forget(mw, 0, 4);
    if (F(MAPWIN_CACHE)) forget(mw, 4, 9);
    F(MAPWIN_CACHED_ZOOM) = F(MAPWIN_ZOOM);
    int size = F(MAPWIN_TILE_H) * 5 / 16;
    if (size > 12) size = 12;
    if (F(MAPWIN_FONT_A_SIZE) != size) {
        F(MAPWIN_FONT_A_SIZE) = size;
        font_init((struct font *)(mw + MAPWIN_FONT_A), *game_font_face, size, 0);
    }
    size = F(MAPWIN_TILE_H) * 5 / 16;
    if (size > 12) size = 12;
    if (F(MAPWIN_FONT_C_SIZE) != size) {
        F(MAPWIN_FONT_C_SIZE) = size;
        font_init((struct font *)(mw + MAPWIN_FONT_C), *game_font_face, size, 2);
    }
    size = F(MAPWIN_TILE_H) * 2 / 5;
    if (size > 12) size = 12;
    if (F(MAPWIN_FONT_B_SIZE) != size) {
        F(MAPWIN_FONT_B_SIZE) = size;
        font_init((struct font *)(mw + MAPWIN_FONT_B), *game_font_face, size, 1);
    }
#undef F
}

// ---- Drawing the squares ---------------------------------------------------------------------------------------

static uint8_t *win_of(uint8_t *mw) { return mw + *(int32_t *)(*(uint8_t **)mw + 4); }
static struct game_buffer *buffer_of(uint8_t *mw) { return (struct game_buffer *)(win_of(mw) + 0x444); }

// The half-width of row j (from -R to R + 1) of the diamond of squares a redraw goes over: the rows above the centre narrow
// by one square a row, the rows below alternate between R and R - 1 (as the original has it).
static int row_reach(int j, int big) { return big - (j > 0 ? j & 1 : j < 0 ? -j : 0); }

// ---- gen_terrain_poly (0x4632d0) ----------------------------------------------------------------------------------
//
// One square's ground, drawn into a Buffer at window pixel (px, py) (its top-left corner before the lift): its four triangles
// textured by rainfall (or farm, or the 0x40 art), rocks over them, the sea's depth and the coast's quads, landmarks, the grid,
// jungle, forest, fungus, territory borders, rivers, the influence lines, roads and mag tubes, the improvement and landmark
// sprites, and the square values a window can print over it. A square no faction sees, or one asked for as kind 22 and up, gets
// an outline only. The squares' corner and centre points are left in the game's globals (0x7d3c08, 0x7d3af0, 0x7f6644) for the
// callers that draw over the square.
enum {
    TP_SHADE_LO = 0x6972cc, TP_SHADE_HI = 0x6972d0, TP_CENTRES = 0x7d3c08, TP_CORNERS = 0x7d3af0, TP_DEPTHS = 0x7f6644,
    TP_SPRITE_NUM = 0x696d18, TP_SPRITE_DEN = 0x696d1c, TP_TEX_9 = 0x9bb548, TP_WORLD_MAPWIN = 0x8eb48c,
    TP_DX8 = 0x66ef50, TP_DY8 = 0x66ef74, TP_DX4 = 0x66ef28, TP_DY4 = 0x66ef3c, TP_DX81 = 0x66efbc, TP_DY81 = 0x66f440,
    TP_TRI_X = 0x685f20, TP_TRI_Y = 0x685f50, TP_TRI_CORNER = 0x685f80, TP_UV_TRI = 0x686090, TP_UV_SEA = 0x685ca8,
    TP_UV_COAST = 0x6860f0, TP_DEPTH_OF = 0x6861f0, TP_RAIN_ART = 0x685484, TP_DIM_LIGHT = 0x686354, TP_COLORS = 0x68f9f0,
    TP_FACTIONS = 0x96c9e0, TP_FACTION_SIZE = 0x20cc, TP_DIPLO = 0x18, TP_MOVING_X = 0x68e564, TP_MOVING_Y = 0x68e568,
    TP_MOVING_VEH = 0x68e56c, TP_VEH_PROTO = 0x952832, TP_VEH_FACTION = 0x952836, TP_VEH_NEXT = 0x952858,
    TP_VEH_PREV = 0x95285a, TP_PROTO_CHASSIS = 0x9ab88c, TP_CHASSIS_TRIAD = 0x94a379, TP_BASE_FACTION = 0x97d044,
    TP_BASE_SEEN = 0x97d04a, TP_BASE_FACILITIES = 0x97d0cc, TP_BASE_SIZE = 0x134, TP_FLAGS_49C = 0x9a649c,
    TP_OPTIONS_494 = 0x9a6494, TP_OPTIONS_490 = 0x9a6490, TP_WORD_488 = 0x9a6488, TP_HOME_X = 0x685478, TP_HOME_Y = 0x68547c,
    TP_SITE_VALUES = 0x945b00, TP_TEXT_TABLE = 0x6f077c, TP_SPRITE_TABLE = 0x6f107c,
};

// Sprite and texture objects of the game's art, by address and index.
static struct game_texture *tex(uint32_t addr, int i) { return game_at(addr + 0x70 * (uint32_t)i); }
static void tp_sprite(struct game_buffer *b, uint32_t addr, int px, int py) {
    sprite_draw_3(game_at(addr), b, *(uint8_t *)game_at(addr + 8), px, py);
}
static void tp_sprite_dest(struct game_buffer *b, uint32_t addr, int px, int py) {
    sprite_draw_dest(game_at(addr), b, *(uint8_t *)game_at(addr + 8), px, py, game_at(TP_SPRITE_TABLE));
}

int mapwin_terrain_unit(int zoom, int scale, int div) {
    int s = scale > 0 ? scale * 50 / div : (zoom * 50 + 800) / 16;
    return (s + 1) / 4;
}

void mapwin_terrain_points(const int32_t *tx, const int32_t *ty, int n, int unit2, int unit, int px, int py, int32_t (*out)[2]) {
    for (int i = 0; i < n; i++) out[i][0] = tx[i] * unit2 + px, out[i][1] = ty[i] * unit + py;
}

void mapwin_terrain_quads(const int32_t p[12][2], int32_t r[4][4][2]) {
    for (int t = 0; t < 4; t++) {
        int q = (t + 1) & 3;
        const int32_t *a = p[3 * t], *b = p[3 * t + 1], *c = p[3 * t + 2], *d = p[3 * q + 1], *e = p[3 * q + 2];
        r[q][0][0] = a[0], r[q][0][1] = a[1];
        r[q][1][0] = (b[0] + c[0]) >> 1, r[q][1][1] = (b[1] + c[1]) >> 1;
        r[q][2][0] = c[0], r[q][2][1] = c[1];
        r[q][3][0] = (d[0] + e[0]) >> 1, r[q][3][1] = (d[1] + e[1]) >> 1;
    }
}

void mapwin_terrain_coast(int sea, int32_t coast[4]) {
    for (int k = 0; k < 8; k++) {
        if (!(sea >> k & 1)) continue;
        if (k & 1) coast[((k >> 1) - 2) & 3] |= 2;
        else coast[((k >> 1) + 1) & 3] |= 4, coast[((k >> 1) - 2) & 3] |= 1;
    }
}

int mapwin_terrain_distance(int dx, int dy) {
    int far = dx > dy ? dx : dy, near = dx < dy ? dx : dy;
    return far - ((((dx + dy) >> 1) - near + 1) >> 1);
}

void mapwin_terrain_borders(int differ, int owner, uint8_t marks[10]) {
    memset(marks, 0, 10);
    uint8_t v = (uint8_t)(owner + 1);
    for (int k = 0; k < 8; k++) {
        if (!(differ >> k & 1)) continue;
        if (k & 1) marks[k + 1] = v;
        else if (!k) marks[8] = marks[2] = marks[1] = v;
        else marks[k] = marks[k + 2] = marks[k + 1] = v;
    }
}

static const int32_t *table(uint32_t addr) { return game_at(addr); }
static int32_t fac_word(int f, int off) { return word(TP_FACTIONS + (uint32_t)(f * TP_FACTION_SIZE + off)); }
static int veh_faction(int v) { return *(uint8_t *)game_at(TP_VEH_FACTION + 0x34 * (uint32_t)v); }
static int veh_proto(int v) { return *(int16_t *)game_at(TP_VEH_PROTO + 0x34 * (uint32_t)v); }
static int veh_next(int v) { return *(int16_t *)game_at(TP_VEH_NEXT + 0x34 * (uint32_t)v); }
static int veh_prev(int v) { return *(int16_t *)game_at(TP_VEH_PREV + 0x34 * (uint32_t)v); }
static int proto_triad(int proto) {
    int chassis = *(uint8_t *)game_at(TP_PROTO_CHASSIS + 0x34 * (uint32_t)proto);
    return *(uint8_t *)game_at(TP_CHASSIS_TRIAD + 0x90 * (uint32_t)chassis);
}
static int land(const uint8_t *sq) { return (sq[0] & 0xe0) >= 0x60; }
// The faction with a unit (bits & 1) or base (bits & 2) on a square, as `which` asks, or -1.
static int holder(const uint8_t *sq, int which) {
    if (*(uint32_t *)(sq + 8) & which && (sq[2] & 0xf) < 8) return sq[2] & 0xf;
    return -1;
}
// Neighbour (x + dx, y + dy) with the column wrapped, or NULL off the map.
static uint8_t *tp_near(int x, int y, int dx, int dy, int *nx, int *ny) {
    *nx = wrap(x + dx, *game_map_width, *game_map_flat & 1), *ny = y + dy;
    return on_map(*nx, *ny) ? square(*nx, *ny) : NULL;
}
// Whether a unit of `faction` carries the deep radar (ability 2) and can see the square from where it is (air, or sea on sea
// and land on land).
static int radar_sees(int v, int faction, int sea) {
    if (veh_faction(v) != faction || !has_abil(veh_proto(v), 2)) return 0;
    int triad = proto_triad(veh_proto(v));
    return triad == 2 || (triad == 1) == sea;
}

// Whether `faction` has the square in sight now (option 0x9a6494 & 1: what no unit, base or sensor of it sees is drawn dim):
// one of its units or bases within one square (or a pact partner's square holding one of its units), the unit that is moving
// (0x68e564..), a sensor of its territory within two, a radar unit, or (when 0x9a6488 is set) a base with the Geosynchronous
// Survey Pod (facility 41) within the radius of 25.
static int tp_in_sight(int x, int y, int faction, int sea) {
    int moving = word(TP_MOVING_VEH), found = 0;
    for (int k = 0; k < 25; k++) {
        int nx, ny;
        uint8_t *n = tp_near(x, y, table(TP_DX81)[k], table(TP_DY81)[k], &nx, &ny);
        if (!n) continue;
        if (k < 9) {
            int o = holder(n, 3);
            if (o == faction) return 1;
            if (word(TP_MOVING_X) >= 0 && veh_faction(moving) == faction && word(TP_MOVING_X) == nx && word(TP_MOVING_Y) == ny) return 1;
            if (fac_word(faction, TP_DIPLO + 4 * o) & 1) {
                for (int v = veh_at(nx, ny); v >= 0; v = veh_next(v))
                    if (veh_faction(v) == faction) return 1;
                if (found) return 1;
            }
        }
        if (is_sensor(nx, ny) && (int8_t)n[7] == faction) return 1;
        if (holder(n, 1) == faction) return 1;
        if (word(TP_MOVING_X) == nx && word(TP_MOVING_Y) == ny && veh_faction(moving) == faction && has_abil(veh_proto(moving), 2)) {
            int triad = proto_triad(veh_proto(moving));
            if (triad == 2 || (triad == 1) == sea) return 1;
        }
        int o = holder(n, 2);
        if (o != faction && !(fac_word(faction, TP_DIPLO + 4 * o) & 1)) continue;
        int v = veh_at(nx, ny);
        if (v < 0) continue;
        while (veh_prev(v) >= 0) v = veh_prev(v);
        for (; v >= 0; v = veh_next(v))
            if (radar_sees(v, faction, sea)) {
                found = 1;
                break;
            }
    }
    if (found) return 1;
    if (!word(TP_WORD_488)) return 0;
    for (int k = 0; k < 81; k++) {
        int dx = table(TP_DX81)[k], dy = table(TP_DY81)[k], a = (dy - dx) >> 1, b = (dx + dy) >> 1;
        if (a * a + b * b >= 25) continue;
        int nx, ny;
        uint8_t *n = tp_near(x, y, dx, dy, &nx, &ny);
        if (!n || holder(n, 1) != faction) continue;
        int base = base_at(nx, ny), off;
        uint32_t mask;
        bitmask(41, &off, &mask);
        if (*(uint8_t *)game_at(TP_BASE_FACILITIES + TP_BASE_SIZE * (uint32_t)base + (uint32_t)off) & (uint8_t)mask) return 1;
    }
    return 0;
}

// What one call works with (the original's locals).
struct tp {
    struct game_buffer *buf;
    uint8_t *mw, *sq;
    int zoom, faction, flags, x, y, px, py;
    int sea, rain, height, rock, art, unit, unit2, lift, owner, small, bare, lit, flat_view, rnd, rain_art, territory;
    uint32_t items, art_bits;
    int32_t coast[4], fungus, jungle_near, rain_near, jungle;
    int32_t p[12][2], uv[12][2], uv_rock[12][2], light[3], lights[4], quads[4][4][2], uv_corner[16][2];
};

static int dim_color(const struct tp *t) { return t->lit ? -1 : 0x41; }
static int32_t (*centres(void))[2] { return game_at(TP_CENTRES); }
static int32_t (*corners(int s))[2] { return game_at(TP_CORNERS + 32 * (uint32_t)s); }
static int32_t *depths(int s) { return game_at(TP_DEPTHS + 16 * (uint32_t)s); }

// Which squares around (x, y) of the eight (bit k for neighbour (k - 1) & 7) have fungus on land of height 2 and up, jungle,
// or (for a square with rainfall) sea or at least as much rain.
static void tp_masks(struct tp *t) {
    int x = t->x, y = t->y;
    if (t->sea) {
        if (!(t->items & MAP_FUNGUS)) return;
        for (int k = 0; k < 8; k++) {
            int nx, ny;
            uint8_t *n = tp_near(x, y, table(TP_DX8)[(k - 1) & 7], table(TP_DY8)[(k - 1) & 7], &nx, &ny);
            if (n && *(uint32_t *)(n + 8) & MAP_FUNGUS && (n[0] & 0xe0) >= 0x40) t->fungus |= 1 << k;
        }
        return;
    }
    int sea = 0;
    for (int k = 0; k < 8; k++) {
        int nx, ny;
        uint8_t *n = tp_near(x, y, table(TP_DX8)[k], table(TP_DY8)[k], &nx, &ny);
        if (n && !land(n)) sea |= 1 << k;
    }
    mapwin_terrain_coast(sea, t->coast);
    t->jungle = (t->art_bits & 0x80000004) == 4;
    if (!t->rain && !(t->items & MAP_FUNGUS) && !t->jungle) return;
    for (int k = 0; k < 8; k++) {
        int nx, ny;
        uint8_t *n = tp_near(x, y, table(TP_DX8)[(k - 1) & 7], table(TP_DY8)[(k - 1) & 7], &nx, &ny);
        if (!n) continue;
        if (*(uint32_t *)(n + 8) & MAP_FUNGUS && (n[0] & 0xe0) >= 0x40) t->fungus |= 1 << k;
        if (t->jungle && (*(uint32_t *)(n + 0xc) & 0x80000004) == 4 && land(n)) t->jungle_near |= 1 << k;
        if (t->rain && (!land(n) || (n[0] >> 3 & 3) >= t->rain)) t->rain_near |= 1 << k;
    }
}

// The four triangles' points, texture pairs and lights; the centre points and lights kept; the land's textures drawn (farm,
// the 0x40 art, or by rainfall; rocks over them). A square in a territory shown by colour, or one drawn flat, is drawn later
// as one colour.
static void tp_ground(struct tp *t) {
    const int32_t *uvt = table(TP_UV_TRI);
    const uint8_t *rain_art = game_at(TP_RAIN_ART);
    mapwin_terrain_points(table(TP_TRI_X), table(TP_TRI_Y), 12, t->unit2, t->unit, t->px, t->py, t->p);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 3; i++) {
            int e = 3 * j + i, f = e;
            if (!t->sea && !(t->items & MAP_FARM) && t->rain && !t->flat_view) f = 3 * ((rain_art[2 * t->rain_near + 1] + j) & 3) + i;
            t->uv[e][0] = uvt[2 * f], t->uv[e][1] = uvt[2 * f + 1];
            if (t->rock) t->uv_rock[e][0] = uvt[2 * e], t->uv_rock[e][1] = uvt[2 * e + 1];
            if (t->height >= 3 && t->rain) t->rain_art = rain_art[2 * t->rain_near];
        }
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < 3; i++) {
            int e = 3 * j + i, corner = table(TP_TRI_CORNER)[e];
            if (t->height < 3) t->light[i] = j;
            else if (!t->mw) t->light[i] = 0;
            else {
                t->p[e][1] -= mapwin_corner(t->mw, t->x, t->y, corner);
                t->light[i] = t->lit ? mapwin_get_point_light(t->mw, t->x, t->y, corner) : word(TP_DIM_LIGHT);
            }
        }
        centres()[j][0] = t->p[3 * j + 1][0], centres()[j][1] = t->p[3 * j + 1][1];
        t->lights[j] = t->light[1];
        if (t->sea || (t->territory && t->owner > 0) || t->flat_view) continue;
        int32_t (*p)[2] = t->p + 3 * j, color = dim_color(t);
        if (t->items & MAP_FARM && t->flags & 1)
            texture_draw_3(tex(0x799238, 3 * t->rnd + t->rain), t->buf, &p[0][0], t->light, 3, &t->uv[3 * j][0], color);
        else if (t->art_bits & 0x40)
            texture_draw_3(tex(0x7ac220, 0), t->buf, &p[0][0], t->light, 3, uvt + 6 * j, color);
        else if (t->rain == 0)
            texture_draw_3(tex(0x799e48, 0), t->buf, &p[0][0], t->light, 3, &t->uv[3 * j][0], color);
        else if (t->rain == 1)
            texture_draw_3(tex(0x799eb8, t->rain_art), t->buf, &p[0][0], t->light, 3, &t->uv[3 * j][0], color);
        else if (t->rain == 2)
            texture_draw_3(tex(0x799738, t->rain_art), t->buf, &p[0][0], t->light, 3, &t->uv[3 * j][0], color);
        if (t->rock)
            texture_draw_trans_5(tex(0x76e9e0, t->rnd + 2 * t->rock - 2), t->buf, &p[0][0], t->light, 3, &t->uv_rock[3 * j][0], color);
    }
}

// The colour a square is filled with instead of its textures, in *color (1), or 0 for none: with flag 0x1000000 the sea's, no-one's or the owner's
// colour; a land square in a territory shown by colour (flag 0x10000 with 0x80000000) the owner's; a land square drawn flat
// (0x80000000) by rainfall (flag 0x10) or height.
static int tp_flat_color(const struct tp *t, int *color) {
    if (t->flags & 0x1000000) *color = t->sea ? 0xa1 : t->owner == -1 ? 0x11 : word(TP_COLORS + 4 * (uint32_t)t->owner);
    else if (t->sea) return 0;
    else if (t->territory && t->owner > 0) *color = word(TP_COLORS + 4 * (uint32_t)t->owner);
    else if (!t->flat_view) return 0;
    else *color = t->flags & 0x10 ? 0x95 + 2 * t->rain : 2 * (14 - t->height);
    return 1;
}

// The sea's four corner quads (and a coast side's on land): corners and depths into the globals, then on the sea the deep
// water (depths past 16) and the shallows drawn.
static void tp_sea(struct tp *t) {
    for (int s = 0; s < 4; s++) {
        if (!t->sea && !t->coast[s]) continue;
        int32_t *depth = depths(s), (*corner)[2] = corners(s);
        for (int k = 0; k < 4; k++) {
            depth[k] = 0;
            int c = ((s + k - 2) & 3) + 4 * s;
            corner[k][0] = table(CORNER_DX)[c] * t->unit2 + t->px, corner[k][1] = table(CORNER_DY)[c] * t->unit + t->py;
            depth[k] = word(TP_DEPTH_OF + 4 * (uint32_t)game_alt_ocean_detail(t->x, t->y, s, k));
            t->uv_corner[4 * s + k][0] = table(TP_UV_SEA)[8 * s + 2 * k], t->uv_corner[4 * s + k][1] = table(TP_UV_SEA)[8 * s + 2 * k + 1];
        }
        if (!t->sea || t->flat_view) continue;
        if (depth[0] >= 16 || depth[1] >= 16 || depth[2] >= 16 || depth[3] >= 16) {
            int32_t z[4] = {depth[0] - 16, depth[1] - 16, depth[2] - 16, depth[3] - 16};
            if (t->lit) texture_draw_2(tex(0x7a7890, 0), t->buf, &corner[0][0], z, 4, &t->uv_corner[4 * s][0]);
            else texture_draw_3(tex(0x7a7890, 0), t->buf, &corner[0][0], z, 4, &t->uv_corner[4 * s][0], 0x41);
        }
        texture_draw_4(tex(0x7a7820, 0), t->buf, &corner[0][0], depth, 4, &t->uv_corner[4 * s][0], 0x10, dim_color(t));
    }
}

// A landmark's picture over the square's centre points, turned by its table's second byte (the first is the picture, -1
// for none): `with_light` false draws it unlit.
static void tp_landmark(struct tp *t, uint32_t tab, uint32_t art_addr, const int32_t *uv, int with_light) {
    int pic = *(int8_t *)game_at(tab + 2 * (uint32_t)t->art);
    if (pic == -1) return;
    int r = *(int8_t *)game_at(tab + 2 * (uint32_t)t->art + 1), at[4] = {r & 3, (r + 1) & 3, (r - 2) & 3, (r - 1) & 3};
    int32_t pts[4][2], z[4];
    for (int i = 0; i < 4; i++) pts[i][0] = centres()[at[i]][0], pts[i][1] = centres()[at[i]][1], z[i] = t->lights[at[i]];
    int32_t uvs[8];
    memcpy(uvs, uv, sizeof uvs);
    if (with_light) texture_draw_trans_4(tex(art_addr, pic), t->buf, &pts[0][0], z, 4, uvs);
    else texture_draw_upper_threshold_trans(tex(art_addr, pic), t->buf, &pts[0][0], 4, uvs);
}

static const int32_t UV_SQUARE[8] = {0, 0, 55, 0, 55, 55, 0, 55}, UV_TURNED[8] = {0, 55, 0, 0, 55, 0, 55, 55};

// The square's grid lines to its two north neighbours (View's grid, 0x9a6490 & 0x100, or flag 0x4000000): over land in 0x25,
// towards the sea in 0xbe; a sea square only drawn flat or with option 0x800000.
static void tp_grid(struct tp *t) {
    if (!(word(TP_OPTIONS_490) & 0x100 && !t->flat_view) && !(t->flags & 0x4000000)) return;
    int own = land(t->sq), wide = word(TP_OPTIONS_494) & 0x800000;
    if (!own && !t->flat_view && !wide) return;
    int nx = wrap(t->x - 1, *game_map_width, *game_map_flat & 1);
    for (int i = 1; i <= 2; i++) {
        int ny = t->y - 1;
        if (on_map(nx, ny)) {
            int nl = land(square(nx, ny));
            if (nl || t->flat_view || wide) {
                int color = !nl ? 0xbe : own ? 0x25 : 0xbe;
                buffer_line(t->buf, centres()[i - 1][0], centres()[i - 1][1], centres()[i & 3][0], centres()[i & 3][1], color);
            }
        }
        nx = wrap(nx + 2, *game_map_width, *game_map_flat & 1);
    }
}

// The four neighbours (the 4-neighbour table) whose `bits` word (at byte offset `off`) has `mask` set, as bits 0-3.
static int tp_near4(const struct tp *t, int off, uint32_t mask, uint32_t want) {
    int m = 0;
    for (int k = 0; k < 4; k++) {
        int nx, ny;
        uint8_t *n = tp_near(t->x, t->y, table(TP_DX4)[k], table(TP_DY4)[k], &nx, &ny);
        if (n && (*(uint32_t *)(n + off) & mask) == want) m |= 1 << k;
    }
    return m;
}

// The four texture pairs of an edge picture turned to fit the eight-neighbour mask `near` (the rain art table's second byte).
static void tp_turned_uv(int near, int32_t uv[8]) {
    int b = *(uint8_t *)game_at(TP_RAIN_ART + 2 * (uint32_t)near + 1);
    for (int k = 0; k < 4; k++) {
        const int32_t *pair = table(TP_UV_TRI + 24 * (uint32_t)((b + k) & 3) + 8);
        uv[2 * k] = pair[0], uv[2 * k + 1] = pair[1];
    }
}

// Jungle, forest and fungus over the square.
static void tp_growth(struct tp *t) {
    const uint8_t *rain_art = game_at(TP_RAIN_ART);
    if (t->jungle && !t->sea && !t->bare) {
        int32_t uv[8];
        *(int32_t *)game_at(TP_TEX_9) = 9;
        tp_turned_uv(t->jungle_near, uv);
        texture_draw_upper_threshold_trans(tex(0x789c28, rain_art[2 * t->jungle_near]), t->buf, &centres()[0][0], 4, uv);
    }
    if (t->flat_view) return;
    if (t->items & MAP_FOREST && t->height >= 3 && t->flags & 1 && !t->bare) {
        int m = tp_near4(t, 8, MAP_FOREST, MAP_FOREST);
        int32_t uv[8];
        memcpy(uv, UV_SQUARE, sizeof uv);
        *(int32_t *)game_at(TP_TEX_9) = 9;
        texture_draw_trans_4(tex(0x78a758, m), t->buf, &centres()[0][0], t->lights, 4, uv);
    }
    if (t->items & MAP_FUNGUS && t->height >= 2 && !t->bare && t->zoom > -10) {
        int32_t uv[8];
        *(int32_t *)game_at(TP_TEX_9) = 9;
        tp_turned_uv(t->fungus, uv);
        texture_draw_upper_threshold_trans_2(tex(0x776a80, rain_art[2 * t->fungus] + 15 * (t->sea != 0)), t->buf, &centres()[0][0], 4, uv,
                                             dim_color(t));
    }
}

// The viewing faction's territory borders (flag 0x10000): the edges towards neighbours of the same kind (land or sea) and
// region that are not the owner's, marked through the border picture's mask.
static void tp_borders(struct tp *t) {
    if (!(t->flags & 0x10000)) return;
    int vf = word(VIEW_FACTION);
    if (!(fac_word(vf, 0) & 0x200) && !(t->sq[4] & 1u << (vf & 31)) && !(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80)) return;
    if (t->flat_view) return;
    t->owner = whose_territory(vf, t->x, t->y, NULL, 0);
    if (t->owner < 0) return;
    int differ = 0, region = t->sq[3];
    for (int k = 0; k < 8; k++) {
        int nx, ny;
        uint8_t *n = tp_near(t->x, t->y, table(TP_DX8)[k], table(TP_DY8)[k], &nx, &ny);
        if (!n || !land(n) != !land(t->sq) || n[3] != region) continue;
        if (whose_territory(word(VIEW_FACTION), nx, ny, NULL, 0) != t->owner) differ |= 1 << k;
    }
    if (!differ) return;
    uint8_t marks[10];
    mapwin_terrain_borders(differ, t->owner, marks);
    int32_t uv[8] = {0, 0, 59, 0, 59, 59, 0, 59};
    texture_draw_mask_dest(tex(0x78dd80, 0), t->buf, &centres()[0][0], marks, game_at(TP_TEXT_TABLE), 4, uv);
}

// A land square's coast: each side that meets the sea, its quad drawn with the shore picture through the coast table built
// for that side (side 7 on alternate squares drawn with the second shore pattern).
static void tp_coast(struct tp *t) {
    if (t->zoom <= -8 || t->sea) return;
    for (int s = 0; s < 4; s++) {
        int e = t->coast[s];
        if (!e) continue;
        uint8_t m[53];
        for (int i = 0; i < 53; i++) {
            m[i] = *(uint8_t *)game_at(0x684730 + (uint32_t)e + 8 * (uint32_t)i);
            if (m[i] > 1) m[i] = *(uint8_t *)game_at(0x787e56 + m[i]);
        }
        if (e == 7 && (t->y - t->x) & 2) {
            m[5] = 0;
            memset(m + 14, 0, 4);
            for (int base = 18; base <= 26; base += 4)
                for (int i = 0; i < 4; i++) m[base + i] = *(uint8_t *)game_at(0x787e5b - (uint32_t)i);
        }
        for (int k = 0; k < 4; k++)
            t->uv_corner[4 * s + k][0] = table(TP_UV_COAST)[8 * s + 2 * k], t->uv_corner[4 * s + k][1] = table(TP_UV_COAST)[8 * s + 2 * k + 1];
        texture_draw_coast_2(tex(0x7a7820, 0), t->buf, &t->quads[s][0][0], depths(s), tex(0x76e8a0, 0), m, 4, &t->uv_corner[4 * s][0],
                             dim_color(t));
    }
}

// A river's picture by its four neighbours with rivers (flag 0x400), and the lake picture over it with bit 0x200.
static void tp_river(struct tp *t) {
    if (!(t->flags & 0x400) || !(*(uint32_t *)(t->sq + 8) & MAP_RIVER) || t->sea) return;
    int m = tp_near4(t, 8, MAP_RIVER, MAP_RIVER);
    int32_t uv[8];
    memcpy(uv, UV_SQUARE, sizeof uv);
    *(int32_t *)game_at(TP_TEX_9) = 9;
    texture_draw_trans_5(tex(0x7a7aa0, m), t->buf, &centres()[0][0], t->lights, 4, uv, dim_color(t));
    if (*(uint32_t *)(t->sq + 8) & MAP_RIVER_LAKE)
        texture_draw_trans_5(tex(0x7a7aa0, 0), t->buf, &centres()[0][0], t->lights, 4, uv, dim_color(t));
}

// Whether square (x, y) counts as inside the influence the lines show (0x9a6490 & 0x200): its using faction (unless not ours
// and without a treaty bit 8) plus one for being within distance 2 of the home square (0x685478), taken as a sign.
static int tp_influence(const struct tp *t, int x, int y) {
    int o = square(x, y)[5] & 7;
    if (t->faction >= 0 && o != t->faction && !(fac_word(t->faction, TP_DIPLO + 4 * o) & 8)) o = 0;
    int dx = x - word(TP_HOME_X);
    dx = dx < 0 ? -dx : dx;
    if (!(*game_map_flat & 1) && dx > *game_map_half_width) dx = *game_map_width - dx;
    int dy = y - word(TP_HOME_Y);
    dx = dx < 0 ? -dx : dx, dy = dy < 0 ? -dy : dy;
    int v = o + (mapwin_terrain_distance(dx, dy) <= 2);
    return v > 0 ? 1 : v < 0 ? -1 : 0;
}

// The base on square (x, y) if `faction` may see it (its own, or seen), else -1.
static int tp_base_seen(int faction, int x, int y) {
    int b = base_at(x, y);
    if (b >= 0 && faction >= 0) {
        uint32_t at = TP_BASE_SIZE * (uint32_t)b;
        if (*(uint8_t *)game_at(TP_BASE_FACTION + at) != faction && !(*(uint8_t *)game_at(TP_BASE_SEEN + at) & 1u << (faction & 31))) b = -1;
    }
    return b;
}

// Roads and mag tubes (flag 0x20) towards each neighbour with one (or with a base), and the lone crossing when none leads
// anywhere.
static void tp_roads(struct tp *t) {
    int base = tp_base_seen(t->faction, t->x, t->y);
    if (t->sea || (!(t->items & MAP_ROAD) && base < 0)) return;
    int tube = t->items & 8 || base >= 0, any = 0, any_tube = 0;
    int32_t uv[8];
    for (int k = 0; k < 8; k++) {
        int nx, ny;
        uint8_t *n = tp_near(t->x, t->y, table(TP_DX8)[k], table(TP_DY8)[k], &nx, &ny);
        if (!n || !land(n)) continue;
        int dir = (k + 2) & 7;
        uint32_t bits = t->faction >= 0 ? *(uint32_t *)(n + 0xc + 4 * t->faction) : *(uint32_t *)(n + 8);
        int nb = tp_base_seen(t->faction, nx, ny);
        if (!(bits & MAP_ROAD) && nb < 0) continue;
        any = 1;
        memcpy(uv, UV_SQUARE, sizeof uv);
        if (tube && (bits & 8 || nb >= 0)) {
            texture_draw_trans_4(tex(0x798e78, dir), t->buf, &centres()[0][0], t->lights, 4, uv);
            any_tube = 1;
        } else
            texture_draw_trans_4(tex(0x792288, dir), t->buf, &centres()[0][0], t->lights, 4, uv);
    }
    if (base >= 0 || !((tube && !any_tube) || !any)) return;
    memcpy(uv, UV_SQUARE, sizeof uv);
    texture_draw_trans_4(tex(tube && !any_tube ? 0x798e08 : 0x792218, 0), t->buf, &centres()[0][0], t->lights, 4, uv);
}

// The landmark sprites of bits2's 0x2000, 0x4000 and 0x8000 landmarks, by the square's place in its landmark (the top byte).
static void tp_landmark_sprites(struct tp *t, int px, int py) {
    struct game_buffer *b = t->buf;
    uint32_t w = *(uint32_t *)(t->sq + 0xc);
    int32_t c = (int32_t)(w & 0xff000000);
    if ((w & 0x80002000) == 0x2000) {
        if (c < 0x2000000) tp_sprite(b, 0x7ac098 + 0x2c * (uint32_t)((int32_t)w >> 24), px, py);
        else if (c > 0x4000000) tp_sprite(b, 0x7ac098 + 0x2c * (uint32_t)(((int32_t)w >> 24) - 3), px, py);
    }
    w = *(uint32_t *)(t->sq + 0xc);
    c = (int32_t)(w & 0xff000000);
    if ((w & 0x80004000) == 0x4000 && word(TP_WORD_488)) {
        if (c == 0) tp_sprite(b, goody_at(t->x, t->y) ? 0x776758 : 0x799658, px, py);
        else if (c < 0x8000000) tp_sprite(b, 0x776758 + 0x2c * (uint32_t)((int32_t)w >> 24), px, py);
        else if (c == 0x8000000) tp_sprite(b, goody_at(t->x, t->y) ? 0x7768b8 : 0x799684, px, py);
        else if (c == 0xa000000) tp_sprite(b, goody_at(t->x, t->y) ? 0x7768e4 : 0x7996b0, px, py);
        else if (c == 0xc000000) tp_sprite(b, 0x776910, px, py);
        else if (c == 0xf000000) tp_sprite(b, 0x77693c, px, py);
        else if (c == 0x10000000) tp_sprite(b, 0x776968, px, py);
        else if (c == 0x13000000) tp_sprite(b, goody_at(t->x, t->y) ? 0x776994 : 0x7996dc, px, py);
        else if (c == 0x14000000) tp_sprite(b, 0x7769c0, px, py);
    }
    w = *(uint32_t *)(t->sq + 0xc);
    c = (int32_t)(w & 0xff000000);
    if ((w & 0x80008000) == 0x8000 && word(TP_WORD_488) && c < 0x6000000) tp_sprite(b, 0x7acd70 + 0x2c * (uint32_t)((int32_t)w >> 24), px, py);
}

// The improvements' sprites (flag 0x20): bunker, airbase, sensor, farm (by the yield, or enricher), mine, solar collector,
// condenser, echelon mirror, borehole, the enricher's full farm, and the landmark sprites.
static void tp_improvements(struct tp *t, int px, int py, int crop) {
    struct game_buffer *b = t->buf;
    uint32_t items = t->items;
    int near = t->zoom > -8;
    if (items & 0x800 && near && !t->sea) tp_sprite(b, 0x7ad010, px, py);
    if (items & 0x40000 && near && !t->sea) tp_sprite(b, 0x7acc60, px, py);
    if (items & MAP_SENSOR && near) tp_sprite_dest(b, 0x7a6830, px, py);
    int farm = items & MAP_FARM;
    if (farm && near && !t->sea) {
        int n = crop - 1 < 0 ? 0 : crop - 1 > 3 ? 3 : crop - 1;
        tp_sprite(b, (items & MAP_SOIL_ENRICHER ? 0x79a710 : 0x791fc8) + 0x2c * (uint32_t)n, px, py);
    }
    if (items & MAP_MINE && near) {
        if (!t->sea) tp_sprite(b, 0x776a50, px, py);
        else if (word(TP_WORD_488) || t->height == 2) tp_sprite(b, 0x789b68, px, py);
    }
    if (items & MAP_SOLAR && near) {
        if (!t->sea) tp_sprite(b, 0x7991f8, px, py);
        else if (word(TP_WORD_488) || t->height == 2) tp_sprite(b, 0x78a5b0, px, py);
    }
    if (items & MAP_CONDENSER && near) tp_sprite(b, 0x779390, px, py);
    if (items & MAP_ECHELON_MIRROR && near) tp_sprite(b, 0x7abf60, px, py);
    if (items & MAP_THERMAL_BORE && near) tp_sprite(b, (*(uint32_t *)(t->sq + 0xc) & 0x80001000) == 0x1000 ? 0x7acb88 : 0x78dd20, px, py);
    if (farm && near && !t->sea && crop >= 5 && items & MAP_SOIL_ENRICHER) tp_sprite(b, 0x79a710, px, py);
    tp_landmark_sprites(t, px, py);
}

// A number printed in the middle of the square on the window's own Buffer, in `color` with the window's second label font.
static void tp_number(struct tp *t, int v, int color, int px, int py) {
    struct game_buffer *b = buffer_of(t->mw);
    char *s = game_at(STR_BUFFER);
    snprintf(s, 32, "%d", v);
    buffer_set_text_color(b, color, 0, 1, 1);
    buffer_set_font(b, (struct font *)(t->mw + MAPWIN_FONT_B), NULL, NULL, NULL);
    int32_t rect[4] = {px, py, px + 4 * t->unit2, py + 2 * t->unit2};
    buffer_write_cent_l_7(b, s, rect, (int)strlen(s));
}

// The square's outline only (unseen squares, or kind 22 and up): the centre points lifted by the corners' cached heights.
static void tp_outline(struct tp *t) {
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < 3; i++) {
            int e = 3 * j + i;
            t->p[e][0] = table(TP_TRI_X)[e] * t->unit2 + t->px, t->p[e][1] = table(TP_TRI_Y)[e] * t->unit + t->py;
            if (!t->mw) continue;
            int corner = table(TP_TRI_CORNER)[e], d = 0;
            if (t->y < *game_map_height && t->x < *game_map_width) {
                mapwin_corner(t->mw, t->x, t->y, corner);
                uint8_t *cache = *(uint8_t **)(t->mw + MAPWIN_CACHE);
                d = cache ? (int8_t)cache[((*game_map_width >> 1) * t->y + (t->x >> 1)) * 12 + corner + 4] : 0;
            }
            t->p[e][1] -= d;
        }
        centres()[j][0] = t->p[3 * j + 1][0], centres()[j][1] = t->p[3 * j + 1][1];
    }
    for (int i = 1; i <= 4; i++)
        buffer_line(t->buf, centres()[i - 1][0], centres()[i - 1][1], centres()[i & 3][0], centres()[i & 3][1], 0xc2);
}

static void tp_cursor(const struct tp *t) {
    int pl = word(PLAYER);
    if (word(START_X + 4 * (uint32_t)pl) == t->x && word(START_Y + 4 * (uint32_t)pl) == t->y) memcpy(game_at(CURSOR_POINTS), centres(), 32);
}

static void tp_sprite_scale(int zoom) {
    if (word(LIFT_SCALE) > 0) {
        *(int32_t *)game_at(TP_SPRITE_NUM) = word(LIFT_SCALE);
        *(int32_t *)game_at(TP_SPRITE_DEN) = word(LIFT_SCALE_DIV);
    } else {
        *(int32_t *)game_at(TP_SPRITE_DEN) = 16;
        *(int32_t *)game_at(TP_SPRITE_NUM) = zoom + 16;
    }
}

static void tp_shade_reset(void) {
    *(int32_t *)game_at(TP_SHADE_LO) = -256;
    *(int32_t *)game_at(TP_SHADE_HI) = 256;
}

// Whether `faction` (none if negative) has seen the square.
static int tp_seen(int faction, const uint8_t *sq) {
    return faction < 0 || fac_word(faction, 0) & 0x200 || sq[4] & 1u << (faction & 31);
}

static int UI_CDECL mapwin_terrain_poly(struct game_buffer *buf, uint8_t *mw, int zoom, int faction, int kind, int flags, int x, int y,
                                        int px, int py) {
    if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) return 0;
    struct tp t = {.buf = buf, .mw = mw, .zoom = zoom, .faction = faction, .flags = flags, .x = x, .y = y, .px = px, .py = py};
    uint8_t *sq = t.sq = square(x, y);
    uint32_t *bits2 = (uint32_t *)(sq + 0xc);
    t.art_bits = *bits2;
    if (mw && mw == game_at(TP_WORLD_MAPWIN) && !(flags & 0x80000000) && !(t.art_bits & 0x400000)) return 1;
    // The ground's texture variant: one draw of the game's little generator, seeded with the square's address.
    uint32_t random = (uint32_t)(uintptr_t)sq;
    t.sea = !land(sq);
    if (!t.sea) *(int32_t *)game_at(TP_SHADE_LO) = -4, *(int32_t *)game_at(TP_SHADE_HI) = 4;
    if (t.art_bits & 0x103) t.art = (int32_t)*bits2 >> 24;
    t.unit = mapwin_terrain_unit(zoom, word(LIFT_SCALE), word(LIFT_SCALE_DIV));
    t.unit2 = 2 * t.unit;
    if (mw) {
        int sum = mapwin_corner(mw, x, y, 4);
        sum += mapwin_corner(mw, x, y, 3);
        sum += mapwin_corner(mw, x, y, 2);
        sum += mapwin_corner(mw, x, y, 1);
        t.lift = sum >> 2;
    }
    t.py += t.lift;
    t.owner = faction;
    if (faction < 0) {
        t.owner = sq[5] & 7;
        if (t.owner <= 0) t.owner = word(VIEW_FACTION);
    }
    t.rain = sq[0] >> 3 & 3, t.height = sq[0] >> 5, t.rock = sq[5] >> 6;
    t.items = faction >= 0 && !(fac_word(faction, 0) & 0x200) ? *(uint32_t *)(sq + 0xc + 4 * faction) : *(uint32_t *)(sq + 8);
    t.small = zoom < -6 || flags & 0x80000000;
    // What the faction sees of it: everything (flag 0x1000000 draws plain ground), a square it has never seen as unexplored
    // (no fungus, rain or rocks), or with option 0x9a6494 & 1 dim unless something of its own has it in sight. Bits2's
    // 0x200000 records a square drawn as not in sight.
    if (flags & 0x1000000) {
        t.rain = t.rock = 0, t.items = 0, t.bare = 1, t.lit = 1;
        *bits2 &= ~0x200000u;
    } else if (word(TP_FLAGS_49C) & 0x100 && !(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80) && !(fac_word(faction, 0) & 0x200) &&
               !(sq[4] & (uint8_t)(1u << (faction & 31)))) {
        t.items &= ~(uint32_t)MAP_FUNGUS, t.rain = t.rock = 0, t.bare = 1, t.lit = 0;
        *bits2 |= 0x200000;
    } else if (*(uint8_t *)game_at(VIEW_FLAGS) & 0x80 || faction < 1 || !(word(TP_OPTIONS_494) & 1) || zoom <= -8) {
        t.lit = 1;
        *bits2 &= ~0x200000u;
    } else if (tp_in_sight(x, y, faction, t.sea)) {
        t.lit = 1;
        *bits2 &= ~0x200000u;
    } else
        *bits2 |= 0x200000;
    t.flat_view = flags & 0x80000000;
    if (!t.flat_view) tp_masks(&t);
    t.px += 2 * t.unit2;
    t.py += t.unit2;
    int result = 0, crop = 0;
    if (kind > 21 || (!(word(TP_FLAGS_49C) & 0x100) && !tp_seen(faction, sq))) {
        if (!t.flat_view) {
            tp_outline(&t);
            tp_cursor(&t);
        }
        goto end;
    }
    random = random * 0x19660d + 0x3c6ef35f;
    t.rnd = (int)((2 * (random & 0xffff)) >> 16);
    if (!(flags & 0x10000000)) {
        if (flags & 0x10000) {
            int vf = word(VIEW_FACTION);
            if ((fac_word(vf, 0) & 0x200 || sq[4] & 1u << (vf & 31) || *(uint8_t *)game_at(VIEW_FLAGS) & 0x80) && t.flat_view) {
                t.territory = 1;
                t.owner = whose_territory(vf, x, y, NULL, 0);
            }
        }
        tp_ground(&t);
        int color;
        if (tp_flat_color(&t, &color)) {
            buffer_poly(buf, &centres()[0][0], 4, color);
            tp_shade_reset();
            return 1;
        }
        mapwin_terrain_quads(t.p, t.quads);
        if (!(flags & 0x2000000)) tp_sea(&t);
        if (t.sea && t.flat_view) {
            buffer_poly(buf, &centres()[0][0], 4, 0xbe);
            tp_shade_reset();
            return 1;
        }
        if (!t.bare && t.art_bits & 2 && t.art >= 0) tp_landmark(&t, 0x685a98, 0x78a340, UV_SQUARE, t.art != 0);
        if (t.art_bits & 0x100 && !t.bare && t.art >= 0) tp_landmark(&t, 0x685afc, 0x7797f8, UV_TURNED, 1);
        if (t.art_bits & 1 && !t.bare && t.art >= 0) tp_landmark(&t, 0x685bd4, 0x788100, UV_TURNED, 1);
        tp_grid(&t);
        tp_cursor(&t);
        t.px -= 2 * t.unit2;
        t.py -= t.lift + t.unit2;
        tp_sprite_scale(zoom);
        if (flags & 0x200 && !t.bare) {
            if ((*bits2 & 0x80000008) == 8) tp_sprite(buf, 0x78a700, t.px, t.py);
            else if ((*bits2 & 0x80000400) == 0x400) tp_sprite(buf, 0x78a72c, t.px, t.py);
        }
        tp_growth(&t);
        tp_borders(&t);
        tp_coast(&t);
        tp_river(&t);
    }
    tp_sprite_scale(zoom);
    if (t.flat_view && !(flags & 0x10000000)) goto end;
    if (faction >= 0 && !(fac_word(faction, 0) & 0x200) && !(sq[4] & 1u << (faction & 31))) goto end;
    px = t.px, py = t.py;
    if (word(TP_OPTIONS_490) & 0x200 && !t.flat_view) {
        int inside = tp_influence(&t, x, y);
        for (int k = 0; k < 4; k++) {
            int nx, ny;
            if (!tp_near(x, y, table(TP_DX4)[k], table(TP_DY4)[k], &nx, &ny)) continue;
            if (tp_influence(&t, nx, ny) != inside)
                buffer_line(buf, centres()[(k + 1) & 3][0], centres()[(k + 1) & 3][1], centres()[(k + 2) & 3][0], centres()[(k + 2) & 3][1],
                            0xf9);
        }
    }
    if (flags & 1 && t.items & MAP_FARM && t.sea) tp_sprite(buf, 0x7a6860, px, py);
    int roads = flags & 0x20;
    if (roads) tp_roads(&t);
    if ((roads && t.items & MAP_FARM && zoom > -8) || flags & 0x1000) crop = crop_yield(t.owner, -1, x, y, 0);
    int resources = flags & 0x200;
    if (resources) {
        int r = bonus_at(x, y, 0);
        if (r && zoom > -8) {
            if (r == 4) tp_sprite(buf, 0x78a700 + 0x2c * (uint32_t)(t.sea != 0), px, py);
            else {
                int e = (((x >> 1) + y) & 1) + 2 * (t.sea != 0) + 4 * r - 4;
                sprite_draw_dest(game_at(0x75b230 + 0x2c * (uint32_t)e), buf, *(uint8_t *)game_at(0x75b238 + 0x2c * (uint32_t)e), px, py,
                                 game_at(TP_SPRITE_TABLE));
            }
        }
    }
    if (roads) tp_improvements(&t, px, py, crop);
    if (resources && zoom > -8) {
        if (goody_at(x, y)) {
            uint32_t w = *bits2, c = w & 0xff000000;
            if ((w & 0x80004000) != 0x4000 || (c != 0 && c != 0x8000000 && c != 0xa000000 && c != 0x13000000))
                tp_sprite(buf, 0x77aff8 + 0x2c * (uint32_t)(t.sea + 2 * ((7 * x + 5 * y) % 3)), px, py);
        }
        if (*(uint32_t *)(sq + 8) & MAP_MONOLITH) tp_sprite_dest(buf, 0x75b098, px, py);
    }
    if (!t.sea) {
        int temperature = flags & 8;
        if (temperature) tp_sprite(buf, 0x791c58 + 0x2c * (uint32_t)(t.small + 2 * (sq[0] & 7)), px, py);
        if (!t.flat_view && flags & 0x10) {
            if (t.small && temperature) t.small++;
            tp_sprite(buf, 0x7a99a0 + 0x2c * (uint32_t)(t.small + 3 * t.rain), px, py);
        }
    }
    if (mw) {
        if (flags & 4) {
            int v;
            if (*(uint32_t *)(sq + 8) & MAP_BASE_RADIUS) v = 0;
            else if (!(v = sq[2] >> 4)) {
                v = world_site(x, y, 0);
                site_set(x, y, v);
            }
            *(char *)game_at(STR_BUFFER) = 0;
            // set_text_color and set_font are called whether or not the number is printed.
            struct game_buffer *b = buffer_of(mw);
            char *s = game_at(STR_BUFFER);
            snprintf(s, 32, "%d", v);
            buffer_set_text_color(b, land(square(x, y)) ? 0xff : 0xfc, 0, 1, 1);
            buffer_set_font(b, (struct font *)(mw + MAPWIN_FONT_B), NULL, NULL, NULL);
            if (v && !t.sea) {
                int32_t rect[4] = {px, py, px + 4 * t.unit2, py + 2 * t.unit2};
                buffer_write_cent_l_7(b, s, rect, (int)strlen(s));
            }
        }
        if (flags & 0x4000)
            tp_number(&t, *(int32_t *)((uint8_t *)*(void **)game_at(TP_SITE_VALUES) + 4 * ((*game_map_width >> 1) * y + (x >> 1))), 0xff, px, py);
        // Twice, as the original does.
        for (int twice = 0; twice < 2; twice++)
            if (flags & 0x80000 && sq[5] & 0x38) tp_number(&t, sq[5] >> 3 & 7, word(TP_COLORS + 4 * (uint32_t)(sq[5] >> 3 & 7)), px, py);
    }
    result = 1;
end:
    if (word(LIFT_SCALE) > 0 && mw) *(int32_t *)(mw + 8) = 99999;
    *(int32_t *)game_at(TP_SPRITE_NUM) = 1;
    *(int32_t *)game_at(TP_SPRITE_DEN) = 1;
    tp_shade_reset();
    return result;
}

// The ground of square (x, y) drawn into the window's Buffer at its place on the window (gen_terrain_poly, through the
// game's pointer, so that CHIRON_SKIP of 0x4632d0 gives it back alone).
static void terrain_at(uint8_t *mw, int x, int y, int faction) {
    int px, py;
    mapwin_tile_to_pixel(mw, x, y, &px, &py);
    game_terrain_poly(mw ? buffer_of(mw) : NULL, (int)(intptr_t)mw, *(int32_t *)(mw + MAPWIN_ZOOM), faction, -1,
                      *(int32_t *)(mw + MAPWIN_FLAGS), x, y, px, py);
}

// How many rows up from `y` a redraw must reach, from 2 * radius + 2, so that the top of `rect` is covered (two rows at a
// time while the top square under the rectangle's top corner is above; `cap` stops it, 0 for none).
static int reach_up(uint8_t *mw, const int32_t *rect, int right, int y, int reach, int cap) {
    int tx, ty = 0x7d00, ty2 = 0x7d00;
    mapwin_pixel_to_tile(mw, rect[0], rect[1], &tx, &ty);
    if (right) {
        mapwin_pixel_to_tile(mw, rect[2], rect[1], &tx, &ty2);
        if (ty2 < ty) ty = ty2;
    }
    for (int lim = y - reach; ty < lim && (!cap || reach < cap); lim -= 2) reach += 2;
    return reach;
}

// Whether anything is to be drawn on the map at all: words 0x93a940 or 0x9b2070 set, or bit 0x80 of 0x9a649c.
static int drawing_on(void) {
    return word(WORD_93A940) || word(WORD_9B2070) || *(uint8_t *)game_at(WORD_9A649C) & 0x80;
}

// Whether `faction` sees square (x, y): it sees the whole map (its flag 0x200), or the square's bit for it is set (byte 4).
static int faction_sees(int faction, int x, int y) {
    return game_factions[faction].flags & 0x200 || square(x, y)[4] & 1 << faction;
}

// The base on square (x, y) drawn at window pixel (px, py) (base_draw), when the drawing flags show bases (0x200080) and
// something is drawn at all: with the whole map shown (0x80 of 0x9a64c0) always, else only if `faction` sees the square and
// the base is the viewing faction's or seen by it; with flag 0x200000 only the base 0x6e8134. Flag 0x200000 also asks for the
// small picture (8).
static void UI_THIS mapwin_draw_bases(uint8_t *mw, int x, int y, int px, int py, int faction) {
    if (!(*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x200080) || !drawing_on()) return;
    int b = game_base_at(x, y);
    if (b < 0) return;
    if (!(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80)) {
        if (!faction_sees(faction, x, y)) return;
        int viewer = word(VIEW_FACTION);
        if (game_bases[b].faction != viewer && !(game_bases[b].visibility & 1 << viewer)) return;
    }
    uint32_t flags = *(uint32_t *)(mw + MAPWIN_FLAGS);
    if (flags & 0x200000 && b != word(WORD_6E8134)) return;
    game_base_draw(mw ? buffer_of(mw) : NULL, b, px, py, *(int32_t *)(mw + MAPWIN_ZOOM), flags >> 18 & 8);
}

static int veh_on(int veh, int x, int y) { return game_vehs[veh].x == x && game_vehs[veh].y == y; }

// The units on square (x, y) drawn at window pixel (px, py) for `faction`, when something is drawn at all and the drawing flags
// allow (none of 0x1000000 and 0x1000, one of 0x802000c0). First the base (draw_bases) unless the map is drawn bare (top bit
// without 0x80), if the whole map is shown or `faction` sees the square; nothing more for a bare map. Then the one unit drawn:
// a unit being moved (0x689f30, as shape 3), the unit of the battle (0x689f28; a missile's next in stack, if any), a third
// (0x689f2c); otherwise, if the square is seen, the active unit (0x93928c) when it is there, its faction among the bits of
// 0x9a64e8, two tests (0x5c1a20) pass and its state has neither 0x4000 nor 0x200 set, blinking off (shape 0x403, or not drawn
// with option 0x200) when the cursor's words say so and the mouse is not within a square of it; else, with flags 0x200040, the
// top unit there. With flag 0x200000 the first unit of the stack whose home is base 0x6e8134. A unit the viewing faction
// neither owns (or owns hidden, flags 0x440) nor sees is not drawn, and in a base square only the active unit, and only
// when the cursor words and 0x5c1b70 allow.
static void UI_THIS mapwin_draw_vehicles(uint8_t *mw, int x, int y, int px, int py, int faction) {
    int shape = 2, veh;
    if (!drawing_on()) return;
    uint32_t flags = *(uint32_t *)(mw + MAPWIN_FLAGS);
    if (flags & 0x1000000 || !(flags & 0x802000c0) || flags & 0x1000) return;
    if (!(flags & 0x80000000) || flags & 0x80)
        if (*(uint8_t *)game_at(VIEW_FLAGS) & 0x80 || faction_sees(faction, x, y)) mapwin_draw_bases(mw, x, y, px, py, faction);
    if (*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x80000000) return;
    int moving = word(VEH_MOVING), battle = word(VEH_BATTLE), third = word(VEH_THIRD);
    if (moving != -1 && veh_on(moving, x, y)) {
        veh = moving;
        shape = 3;
        goto draw;
    }
    if (battle >= 0 && veh_on(battle, x, y)) {
        veh = battle;
        if (game_protos[game_vehs[veh].proto].chassis == 8) {
            veh = game_vehs[veh].next_in_stack;
            if (veh < 0) return;
        }
        goto draw;
    }
    if (third >= 0 && veh_on(third, x, y)) {
        veh = third;
        goto draw;
    }
    if (!(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80) && !faction_sees(faction, x, y)) return;
    shape = 3;
    int active = word(ACTIVE_VEH);
    if (veh_on(active, x, y) && *(uint8_t *)game_at(WORD_9A64E8) & 1 << game_vehs[active].faction &&
        ((int (*)(int))game_at(VEH_TEST_A))(active) && !(game_vehs[word(ACTIVE_VEH)].state & 0x4200)) {
        veh = word(ACTIVE_VEH);
        if (word(WORD_939288) && word(WORD_9392A8) && word(WORD_939294) && !game_vehs[veh].order && !word(WORD_9392B0) &&
            !(word(WORD_93F660) && word(WORD_93A938))) {
            if (word(GAME_OPTIONS) & 0x200) return;
            int32_t mx, my;
            int tx = 0, ty = 0;  // left as they are by pixel_to_tile off the window (the original's are unset)
            win_get_mouse_pos((struct game_win *)win_of(mw), &mx, &my);
            mapwin_pixel_to_tile(mw, mx, my, &tx, &ty);
            int dx = tx - game_vehs[word(ACTIVE_VEH)].x, dy = ty - game_vehs[word(ACTIVE_VEH)].y;
            dx = dx < 0 ? -dx : dx;
            if (!(*game_map_flat & 1) && dx > *game_map_half_width) dx = *game_map_width - dx;
            dy = dy < 0 ? -dy : dy;
            if (((dx + dy) & ~1) <= 2) return;
            shape = 0x403;
        }
    } else {
        if (!(*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x200040)) return;
        veh = game_veh_at(x, y);
    }
    if (*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x200000) {
        for (veh = game_veh_at(x, y);; veh = game_vehs[veh].next_in_stack) {
            if (veh < 0) return;
            if (game_vehs[veh].home_base == word(WORD_6E8134)) break;
        }
    }
    if (veh < 0) return;
    if (!(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80)) {
        int viewer = word(VIEW_FACTION);
        if ((game_vehs[veh].faction != viewer || (game_vehs[veh].flags & 0x440) == 0x440) &&
            !(game_vehs[veh].visibility & 1 << viewer))
            return;
    }
    uint8_t *sq = square(x, y);
    if (sq[8] & 1 && (sq[2] & 0xf) < 8) {
        if (!word(WORD_939288) || veh != word(ACTIVE_VEH) || !((int (*)(int))game_at(VEH_TEST_B))(veh) ||
            game_vehs[veh].state & 0x4200 || !word(WORD_939294))
            return;
    }
draw:
    game_veh_draw(mw ? buffer_of(mw) : NULL, veh, px, py, *(int32_t *)(mw + MAPWIN_ZOOM), shape, 1);
}

// The units of the squares within `radius` of (x, y) drawn (draw_vehicles, with the square's place on the window raised by
// half a square), over the diamond of rows around it that reaches up, at most to 10 rows, as far as the top of the Buffer's
// clip rectangle needs; only squares on the map and in view.
static void UI_THIS mapwin_draw_vehicles_2(uint8_t *mw, int x, int y, int radius, int faction) {
    const int32_t *clip = (const int32_t *)(win_of(mw) + 0x464);
    int big = reach_up(mw, clip, 0, y, 2 * radius + 2, 10) + 2;
    if (big < 0) return;
    for (int j = -big; j <= big + 1; j++) {
        int w = row_reach(j, big) + (radius ? 0 : 2), row = y + j;
        for (int k = -w; k <= w; k += 2) {
            int col = wrap(x + k, *game_map_width, *game_map_flat & 1), px, py;
            if (row < 0 || row >= *game_map_height || col < 0 || col >= *game_map_width || !in_view(mw, col, row)) continue;
            mapwin_tile_to_pixel(mw, col, row, &px, &py);
            mapwin_draw_vehicles(mw, col, row, px, py - *(int32_t *)(mw + MAPWIN_STEP_Y), faction);
        }
    }
}

// Only the bases of the view drawn (for the world map, 0x469b40): over each row of the view (one more than its two halves'
// rows), the squares of that row's columns (the second half's count on even rows, the first's on odd ones, every other
// column), those on the map with a base (bit 0 of byte 8, an owner below 8 in byte 2) drawn as draw_bases does, for the
// viewing faction (or -1 with the whole map shown), half a square higher.
static void UI_THIS mapwin_gen_bases_only(uint8_t *mw) {
    for (int r = 0, rows = drawn_rows(mw); r < rows + 1; r++) {
        int row = *(int32_t *)(mw + MAPWIN_TILE_TOP) + r, col = *(int32_t *)(mw + MAPWIN_TILE_LEFT) + (r & 1);
        int n = r & 1 ? *(int32_t *)(mw + MAPWIN_COLS_A) : *(int32_t *)(mw + MAPWIN_COLS_B);
        for (; n > 0; n--, col += 2) {
            int c = wrap(col, *game_map_width, *game_map_flat & 1);
            if (row < 0 || row >= *game_map_height || c < 0 || c >= *game_map_width) continue;
            uint8_t *sq = square(c, row);
            if (!(sq[8] & 1) || (sq[2] & 0xf) >= 8) continue;
            int px, py;
            mapwin_tile_to_pixel(mw, c, row, &px, &py);
            int faction = *(uint8_t *)game_at(VIEW_FLAGS) & 0x80 ? -1 : word(VIEW_FACTION);
            mapwin_draw_bases(mw, c, row, px, py - *(int32_t *)(mw + MAPWIN_STEP_Y), faction);
        }
    }
}

// The AI's goals on square (x, y), written over it (drawing flag 0x2000, a debugging view): for each faction 1-7 (only the
// viewing one unless the whole map is shown), its first goal there of a type 0 or more with a nonzero priority, a goal of
// negative priority counting only if no other goal of the faction there has the same type (else it is marked type -1 and
// passed over). The text is the faction's initial (with the whole map shown), a letter for the type in its colour (the
// game's strings 0x686360.., colours 0xf9..0xfe; none and white for the other types) and the priority's size, in the
// window's second font, centred on the square.
static void UI_THIS mapwin_gen_overlays(uint8_t *mw, int x, int y) {
    if (!(*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x2000)) return;
    int px, py;
    mapwin_tile_to_pixel(mw, x, y, &px, &py);
    for (int f = 1; f < 8; f++) {
        int all = *(uint8_t *)game_at(VIEW_FLAGS) & 0x80;
        if (!all && f != word(VIEW_FACTION)) continue;
        struct goal *goals = game_factions[f].goals;
        int i;
        for (i = 0; i < GOAL_COUNT; i++) {
            struct goal *g = &goals[i];
            if (g->x != x || g->y != y || g->type < 0 || !g->priority) continue;
            if (g->priority > 0) break;
            for (int k = 0; k < GOAL_COUNT; k++)
                if (k != i && goals[k].x == x && goals[k].y == y && goals[k].type == g->type) {
                    g->type = -1;
                    break;
                }
            if (g->type >= 0) break;
        }
        if (i == GOAL_COUNT) continue;
        int32_t rect[4] = {px, py, px + *(int32_t *)(mw + MAPWIN_TILE_W), py + *(int32_t *)(mw + MAPWIN_TILE_H)};
        char *text = game_at(STR_BUFFER);
        text[0] = 0;
        if (all) {
            uint8_t *noun = game_at(FACTION_NOUN + (f - 1) * FACTION_NOUN_STEP);
            *(int32_t *)game_at(NOUN_GENDER) = *(int32_t *)(noun + 0x18);
            *(int32_t *)game_at(NOUN_PLURAL) = *(int32_t *)(noun + 0x1c);
            strcat(text, (char *)noun);
            text[1] = 0;
        }
        static const struct { uint32_t label; int color; } kinds[] = {
            {0x686360, 0xf9}, {0x686364, 0xfb}, {0x686378, 0xfd}, {0x686370, 0xfc},
            {0x68636c, 0xfe}, {0x686368, 0xfa}, {0x686374, 0xff}, {0, 0xff},
        };
        int type = goals[i].type, kind;
        switch (type) {
        case 0: kind = 0; break;
        case 2: kind = 1; break;
        case 3: kind = 2; break;
        case 6: kind = 3; break;
        case 8: kind = 4; break;
        case 9: kind = 5; break;
        case 0x29: kind = 6; break;
        default: kind = 7; break;
        }
        if (kinds[kind].label) strcat(text, (char *)game_at(kinds[kind].label));
        int pr = goals[i].priority < 0 ? -goals[i].priority : goals[i].priority;
        snprintf(text + strlen(text), 32, "%d", pr);
        buffer_set_text_color(buffer_of(mw), kinds[kind].color, 0, 1, 1);
        buffer_set_font(buffer_of(mw), (struct font *)(mw + MAPWIN_FONT_B), 0, 0, 0);
        buffer_write_cent_l_7(buffer_of(mw), text, rect, (int)strlen(text));
    }
}

// A font's line height as draw_wars measures it: the first character's code plus the height while a font is set, else the
// ascent (the original's arithmetic, kept as it is).
static int wars_line(const struct font *f) { return f->first >= 0 ? f->first + f->height : f->ascent; }

// The table of wars (drawing flag 0x100000, a debugging view) at the window's top left, in its second font: the names of
// factions 1-7 (the noun, after the game's word 0x682e94), each in its colour, one per line, starting one string-0x68637c
// width in; then, from the widest name's end, for each faction a row of one letter per other faction for their treaty:
// '-' without a commlink, 'W' war, 'P' pact, 'T' treaty, 't' truce, and the previous letter for a commlink alone.
static void UI_THIS mapwin_draw_wars(uint8_t *mw) {
    struct font *font = (struct font *)(mw + MAPWIN_FONT_B);
    const int32_t *colors = game_at(WARS_COLORS);
    char *text = game_at(STR_BUFFER);
    int w = font_width(font, game_at(WARS_SPACE));
    int widest = w;
    int y = wars_line(font);
    buffer_set_font(buffer_of(mw), font, 0, 0, 0);
    for (int f = 1; f < 8; f++) {
        uint8_t *noun = game_at(FACTION_NOUN + (f - 1) * FACTION_NOUN_STEP);
        text[0] = 0;
        *(int32_t *)game_at(NOUN_GENDER) = *(int32_t *)(noun + 0x18);
        *(int32_t *)game_at(NOUN_PLURAL) = *(int32_t *)(noun + 0x1c);
        strcat(text, (char *)noun);
        strcat(text, (char *)game_at(WARS_AFTER));
        buffer_set_text_color(buffer_of(mw), colors[f - 1], 0, 1, 1);
        int end = buffer_write_l_3(buffer_of(mw), text, w, y, (int)strlen(text));
        if (widest <= end) widest = end;
        y += wars_line(font);
    }
    y = wars_line(font);
    char letter = '-';
    for (int f = 1; f < 8; f++) {
        int x = widest;
        for (int g = 1; g < 8; g++) {
            buffer_set_text_color(buffer_of(mw), colors[g - 1], 0, 1, 1);
            uint32_t st = game_factions[f].diplo_status[g];
            if (!(st & 8)) letter = '-';
            else if (st & 0x10) letter = 'W';
            else if (st & 1) letter = 'P';
            else if (st & 2) letter = 'T';
            else if (st & 4) letter = 't';
            text[0] = letter, text[1] = 0;
            buffer_write_l_3(buffer_of(mw), text, x, y, (int)strlen(text));
            x += w;
        }
        y += wars_line(font);
    }
}

enum {
    BN_SUFFIX = 0x686358, BN_COLOR_A = 0x68fa30, BN_COLOR_B = 0x68fa50, BN_TARGET_X = 0x96cdd0, BN_TARGET_Y = 0x96cdd4,
    BN_FACTION_SIZE = 0x20cc, BN_BEFORE = 0x682e9c, BN_AFTER = 0x682e94, BN_CLOSE = 0x682e98, BN_REGION_PLAN = 0x96e35c,
    BN_PLAN_NAMES = 0x945fe0, BN_PROTO_NAMES = 0x9ab868, BN_FACILITY_NAMES = 0x9a4b68, BN_OBJECTIVE_LABEL = 0x382,
    BN_GOVERNOR_LABEL = 0x289, BN_LANDMARK_COUNT = 0x949890, BN_LANDMARKS = 0x949894, BN_LANDMARK_SIZE = 0x28,
    BN_FACTIONS = 0x96c9e0, BN_DRAW_BASE_DEST = 0x467970,
};

// A name's place below a square at pixel (px, py) (tile_to_pixel): moved right by the column step and down by 3.5 square
// units (halved towards zero), plus `lines` lines of the window's first font.
void mapwin_name_place(int unit, int step, int line, int px, int py, int *tx, int *ty) {
    *ty = 7 * unit / 2 + line + py;
    *tx = px + step;
}

static void bn_place(uint8_t *mw, int px, int py, int lines, int *tx, int *ty) {
    int line = lines ? wars_line((struct font *)(mw + MAPWIN_FONT_A)) : 0;
    mapwin_name_place(*(int32_t *)(mw + MAPWIN_UNIT), *(int32_t *)(mw + MAPWIN_STEP_X), line, px, py, tx, ty);
}

// What a base builds first: a unit's name, or (a negative item) a facility's, through the game's strings.
static const char *bn_item(int q) {
    if (q >= 0) return (const char *)game_at(BN_PROTO_NAMES + (uint32_t)(q * 0x34));
    return game_strings_get(game_strings, *(char **)game_at((uint32_t)(BN_FACILITY_NAMES - q * 0x30)));
}

// The base names (0x467de0), drawn when the game is under way (the words 0x93a940 or 0x9b2070, or bit 0x80 of 0x9a649c), each
// line centred in the window's Buffer, clipped to the whole Buffer meanwhile. The bases' destination lines first
// (draw_base_dest(0)); then, with drawing flag 0x800 and option 0x2000 of 0x9a6494 and the zoom above -11, every base the
// faction in view sees (all of them with bit 0x80 of 0x9a64c0) that is in view: its name (and the string 0x686358 when it is
// the faction's and state bit 0x10 is set) in its faction's two colours (white for an attacked target with view bit 0x1000,
// when that view is in debugging mode or the faction's bit of 0x9a64e8 is clear), in the first font, below the square. A
// second line, one line lower: in the debugging view (bits 0x1000 and 0x80, zoom above -4) the faction's plan for the
// square's region and the first item built, in brackets; otherwise, unless option 0x1000 or drawing flag 0x8000000 shows
// more, the word OBJECTIVE (upper case, when the base is one and the 0x20000000 option allows it); with them, for a base of the
// faction in view or one it spies on, the objective word or the governor's mode, then the first item. Then the landmarks'
// names, white, in the third font at a size of one (two and more when zoomed in), for each one the faction has seen in view,
// unless its square holds a base's territory mark (items bit 1, owner below 8). The clip is put back.
static void UI_THIS mapwin_draw_base_names(uint8_t *mw) {
    if (!word(WORD_93A940) && !word(WORD_9B2070) && !(*(uint8_t *)game_at(WORD_9A649C) & 0x80)) return;
    struct game_buffer *buf = buffer_of(mw);
    int32_t saved[4];
    memcpy(saved, (uint8_t *)buf + 0x20, sizeof saved);
    buffer_set_clip(buf, (const int32_t *)((uint8_t *)buf + 0x30));
    ((void(UI_THIS *)(void *, int))game_at(BN_DRAW_BASE_DEST))(mw, 0);
    if (!(*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x800) || !(word(GAME_OPTIONS) & 0x2000)) {
        buffer_set_clip(buf, saved);
        return;
    }
    if (*(int32_t *)(mw + MAPWIN_ZOOM) <= -11) {
        buffer_set_clip(buf, saved);
        return;
    }
    char text[256];
    int player = word(VIEW_FACTION);
    for (int i = 0; i < *game_base_count; i++) {
        struct base *b = &game_bases[i];
        if (!(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80) && b->faction != player && !(b->visibility & (uint8_t)(1u << player))) continue;
        if (!in_view(mw, b->x, b->y)) continue;
        int px, py, tx, ty;
        mapwin_tile_to_pixel(mw, b->x, b->y, &px, &py);
        buffer_set_font(buf, (struct font *)(mw + MAPWIN_FONT_A), NULL, NULL, NULL);
        text[0] = 0;
        strcat(text, b->name);
        if (b->state & 0x10 && b->faction == player) strcat(text, (char *)game_at(BN_SUFFIX));
        buffer_set_text_color(buf, ((int32_t *)game_at(BN_COLOR_A))[b->faction], ((int32_t *)game_at(BN_COLOR_B))[b->faction], 1, 1);
        uint32_t view = (uint32_t)word(VIEW_FLAGS);
        if (view & 0x1000 && (view & 0x80 || !(*(uint8_t *)game_at(WORD_9A64E8) & (uint8_t)(1u << player)))) {
            int32_t tgt_x = word(BN_TARGET_X + (uint32_t)(b->faction * BN_FACTION_SIZE));
            if (tgt_x >= 0 && b->x == tgt_x && b->y == word(BN_TARGET_Y + (uint32_t)(b->faction * BN_FACTION_SIZE)))
                buffer_set_text_color(buf, 0xff, 0, 1, 1);
        }
        bn_place(mw, px, py, 0, &tx, &ty);
        buffer_write_cent_l_8(buf, text, tx, ty, (int)strlen(text));
        view = (uint32_t)word(VIEW_FLAGS);
        if (view & 0x1000 && view & 0x80 && *(int32_t *)(mw + MAPWIN_ZOOM) > -4) {
            int region = square(b->x, b->y)[3];
            text[0] = 0;
            strcat(text, (char *)game_at(BN_BEFORE));
            int plan = *(uint8_t *)game_at(BN_REGION_PLAN + (uint32_t)(b->faction * BN_FACTION_SIZE + region));
            strcat(text, game_strings_get(game_strings, (char *)(uintptr_t)word(BN_PLAN_NAMES + 4 * (uint32_t)plan)));
            strcat(text, (char *)game_at(BN_AFTER));
            strcat(text, bn_item(b->queue[0]));
            strcat(text, (char *)game_at(BN_CLOSE));
        } else if ((!(word(GAME_OPTIONS) & 0x1000) && !(*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x8000000)) ||
                   (b->faction != player && !game_spying(b->faction))) {
            if (!is_objective(i) || word(WORD_9A649C) & 0x20000000) continue;
            text[0] = 0;
            strcat(text, game_label(BN_OBJECTIVE_LABEL));
            (*game_char_upper)(text);
        } else {
            text[0] = 0;
            strcat(text, (char *)game_at(BN_BEFORE));
            if (is_objective(i) && !(word(WORD_9A649C) & 0x20000000)) {
                strcat(text, game_label(BN_OBJECTIVE_LABEL));
                strcat(text, (char *)game_at(BN_AFTER));
                (*game_char_upper)(text);
            } else if (b->governor & 0x80000000 && b->governor & 1) {
                int mode = b->governor & 0x1000000 ? 1 : b->governor & 0x2000000 ? 2 : b->governor & 0x4000000 ? 3
                         : b->governor & 0x8000000 ? 4 : 0;
                strcat(text, game_label(BN_GOVERNOR_LABEL + mode));
                strcat(text, (char *)game_at(BN_AFTER));
            }
            strcat(text, bn_item(b->queue[0]));
            strcat(text, (char *)game_at(BN_CLOSE));
        }
        bn_place(mw, px, py, 1, &tx, &ty);
        buffer_write_cent_l_8(buf, text, tx, ty, (int)strlen(text));
    }
    int zoom = *(int32_t *)(mw + MAPWIN_ZOOM), size;
    if (zoom <= 0) size = 1;
    else if (word(LIFT_SCALE) > 0) size = word(LIFT_SCALE) / word(LIFT_SCALE_DIV);
    else size = (zoom + 16) / 16;
    buffer_set_text_color(buf, 0xff, 0, size, size);
    buffer_set_font(buf, (struct font *)(mw + MAPWIN_FONT_C), NULL, NULL, NULL);
    for (int j = 0; j < word(BN_LANDMARK_COUNT); j++) {
        uint8_t *mark = game_at(BN_LANDMARKS + (uint32_t)(j * BN_LANDMARK_SIZE));
        int x = *(int32_t *)mark, y = *(int32_t *)(mark + 4);
        char *name = (char *)(mark + 8);
        if (!(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80) && !(word(BN_FACTIONS + (uint32_t)(player * BN_FACTION_SIZE)) & 0x200) &&
            !(square(x, y)[4] & (uint8_t)(1u << player)))
            continue;
        if (!in_view(mw, x, y)) continue;
        uint8_t *sq = square(x, y);
        if (sq[8] & 1 && (sq[2] & 0xf) < 8) continue;
        int px, py, tx, ty;
        mapwin_tile_to_pixel(mw, x, y, &px, &py);
        bn_place(mw, px, py, 0, &tx, &ty);
        buffer_write_cent_l_8(buf, name, tx, ty, (int)strlen(name));
    }
    buffer_set_clip(buf, saved);
}

// The legend (drawing flag 0x20000): the numbers of the eight squares round the player's cursor (offsets and numbers from the
// game's tables at 0x66ef50, 0x66ef74 and 0x66ef98), each written in white, centred on its square, in a font two thirds of a
// square high made for the call.
static void UI_THIS mapwin_draw_legend(uint8_t *mw) {
    struct font f;
    font_ctor(&f);
    font_init(&f, *(const char **)game_at(FONT_FACE), *(int32_t *)(mw + MAPWIN_TILE_H) * 2 / 3, 1);
    for (int i = 0; i < 8; i++) {
        int player = word(PLAYER);
        int x = wrap(((int32_t *)game_at(LEGEND_DX))[i] + word(START_X + player * 4), *game_map_width, *game_map_flat & 1);
        int y = ((int32_t *)game_at(LEGEND_DY))[i] + word(START_Y + player * 4);
        if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) continue;
        int px, py;
        mapwin_tile_to_pixel(mw, x, y, &px, &py);
        char *text = game_at(STR_BUFFER);
        snprintf(text, 256, "%d", ((int32_t *)game_at(LEGEND_NUMBER))[i]);
        buffer_set_text_color(buffer_of(mw), 0xff, 0, 1, 1);
        buffer_write_cent_l_3(buffer_of(mw), &f, text, px, py, *(int32_t *)(mw + MAPWIN_TILE_W), *(int32_t *)(mw + MAPWIN_TILE_H),
                              (int)strlen(text));
    }
    font_dtor(&f);
}

// Draws the squares within `radius` of (x, y) again into the window's Buffer, clipped to their rectangle (compute_clip): for
// one square, the rectangle filled with colour 0x41 first (unless drawing flag 0x10000000) and the two squares above
// (x -/+ 1, y - 3) drawn; then, unless `quick`, the ground of every square of the diamond around it in view (reaching up as
// far as the rectangle's top needs); the units (draw_vehicles_2) and the base names; with drawing flag 0x2000 the squares'
// overlays (the two above for one square, then those of the diamond that are in view); with flag 0x20000 the legend. The
// Buffer's clip is put back to the whole Buffer at the end.
static void UI_THIS mapwin_gen_radius(uint8_t *mw, int x, int y, int radius, int faction, int quick) {
    int32_t clip[4];
    if (!mapwin_compute_clip(mw, x, y, radius, clip)) return;
    uint8_t *win = win_of(mw);
    buffer_set_clip(buffer_of(mw), clip);
    int width = *game_map_width, flat = *game_map_flat & 1, flags = *(int32_t *)(mw + MAPWIN_FLAGS);
    if (!radius && !quick) {
        if (!(flags & 0x10000000)) game_graphic_win_fill_rect(win, clip, 0x41);
        for (int dx = -1; dx <= 1; dx += 2) {
            int cx = wrap(x + dx, width, flat), cy = y - 3;
            if (cy < 0 || cy >= *game_map_height || cx < 0 || cx >= *game_map_width) continue;
            terrain_at(mw, cx, cy, faction);
        }
    }
    if (!quick) {
        int big = reach_up(mw, clip, 1, y, 2 * radius + 2, 0) + 2;
        for (int j = -big; j <= big + 1; j++) {
            int w = row_reach(j, big) + (radius ? 0 : 2), row = y + j;
            for (int k = -w; k <= w; k += 2) {
                int col = wrap(x + k, width, flat);
                if (row < 0 || row >= *game_map_height || col < 0 || col >= *game_map_width || !in_view(mw, col, row)) continue;
                terrain_at(mw, col, row, faction);
            }
        }
    }
    mapwin_draw_vehicles_2(mw, x, y, radius, faction);
    ((void(UI_THIS *)(void *))game_at(DRAW_BASE_NAMES))(mw);
    if (*(int32_t *)(mw + MAPWIN_FLAGS) & 0x2000) {
        if (!radius)
            for (int dx = -1; dx <= 1; dx += 2) {
                int cx = wrap(x + dx, *game_map_width, flat), cy = y - 3;
                if (cy < 0 || cy >= *game_map_height || cx < 0 || cx >= *game_map_width) continue;
                mapwin_gen_overlays(mw, cx, cy);
            }
        int big = reach_up(mw, clip, 0, y, 2 * radius + 2, 0) + 2;
        for (int j = -big; j <= big + 1; j++) {
            int w = row_reach(j, big), row = y + j;
            for (int k = -w; k <= w; k += 2) {
                int col = wrap(x + k, *game_map_width, *game_map_flat & 1);
                if (row < 0 || row >= *game_map_height || col < 0 || col >= *game_map_width) continue;
                if (in_view(mw, col, row)) mapwin_gen_overlays(mw, col, row);
            }
        }
    }
    if (*(int32_t *)(mw + MAPWIN_FLAGS) & 0x20000) mapwin_draw_legend(mw);
    buffer_set_clip(buffer_of(mw), (const int32_t *)((uint8_t *)buffer_of(mw) + 0x30));
}

// ---- The whole map ----------------------------------------------------------------------------------------------

// Whether square (x, y) is inside the box of squares `b` (left, top, right, bottom; the right excluded): a box whose left is
// past its right goes round the map's edge, unless the map is flat. `grow` widens it by that many squares each way.
static int in_squares(const int32_t *b, int x, int y, int grow, int flat) {
    int x0 = b[0] - grow, y0 = b[1] - grow, x1 = b[2] + grow, y1 = b[3] + grow;
    if (y < y0 || y > y1) return 0;
    if (x0 > x1 && !flat) return x >= x0 || x < x1;
    return x >= x0 && x < x1;
}

// While the view scrolls, only the squares the move uncovered are drawn: those in the rows box (+0x21a58) or the columns box
// (+0x21a48), widened by `grow`.
static int uncovered(uint8_t *mw, int x, int y, int grow) {
    int flat = *game_map_flat & 1;
    if (!*(int32_t *)(mw + MAPWIN_SCROLLING)) return 1;
    return in_squares((int32_t *)(mw + MAPWIN_ROWS_BOX), x, y, grow, flat) ||
           in_squares((int32_t *)(mw + MAPWIN_COLS_BOX), x, y, grow, flat);
}

// Calls `fn` for each square of the view on the map (over each row of the view, one more than its two halves' rows, the
// second half's columns on even rows and the first's on odd ones, every other column, wrapped round the map).
static void each_square(uint8_t *mw, void (*fn)(uint8_t *mw, int x, int y, int arg), int arg) {
    for (int r = 0, rows = drawn_rows(mw); r < rows + 1; r++) {
        int row = *(int32_t *)(mw + MAPWIN_TILE_TOP) + r, col = *(int32_t *)(mw + MAPWIN_TILE_LEFT) + (r & 1);
        int n = r & 1 ? *(int32_t *)(mw + MAPWIN_COLS_A) : *(int32_t *)(mw + MAPWIN_COLS_B);
        for (; n > 0; n--, col += 2) {
            int c = wrap(col, *game_map_width, *game_map_flat & 1);
            if (row < 0 || row >= *game_map_height || c < 0 || c >= *game_map_width) continue;
            fn(mw, c, row, arg);
        }
    }
}

static void ground_of(uint8_t *mw, int x, int y, int faction) {
    if (uncovered(mw, x, y, 0)) terrain_at(mw, x, y, faction);
}

static void units_of(uint8_t *mw, int x, int y, int faction) {
    if (!uncovered(mw, x, y, 2)) return;
    int px, py;
    mapwin_tile_to_pixel(mw, x, y, &px, &py);
    mapwin_draw_vehicles(mw, x, y, px, py - *(int32_t *)(mw + MAPWIN_STEP_Y), faction);
}

static void overlays_of(uint8_t *mw, int x, int y, int unused) {
    (void)unused;
    if (!uncovered(mw, x, y, 2)) return;
    int px, py;
    mapwin_tile_to_pixel(mw, x, y, &px, &py);
    mapwin_gen_overlays(mw, x, y);
}

// Draws the view into the window's Buffer (pfncDrawMap, 0x469ca0): unless `quick`, the window filled with colour 0x41 (not with
// drawing flags 0x82000000 or while scrolling) and the ground of every square of the view (only the uncovered ones while
// scrolling); then the units of each square, the base names, with flag 0x2000 the overlays, with 0x20000 the legend and with
// 0x100000 the table of wars (draw_wars).
static void UI_THIS mapwin_gen_map(uint8_t *mw, int faction, int quick) {
    if (!quick) {
        if (!(*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x82000000) && !*(int32_t *)(mw + MAPWIN_SCROLLING))
            graphic_win_fill((struct game_win *)win_of(mw), 0x41);
        each_square(mw, ground_of, faction);
    }
    each_square(mw, units_of, faction);
    ((void(UI_THIS *)(void *))game_at(DRAW_BASE_NAMES))(mw);
    if (*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x2000) each_square(mw, overlays_of, 0);
    if (*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x20000) mapwin_draw_legend(mw);
    if (*(uint32_t *)(mw + MAPWIN_FLAGS) & 0x100000) mapwin_draw_wars(mw);
}

static int rect_empty(const int32_t *r) { return r[2] <= r[0] || r[3] <= r[1]; }

// The window's pixel offset of square (x, y): its place less the height of its ground (the four corners' mean).
static void ground_pixel(uint8_t *mw, int x, int y, int *px, int *py) {
    mapwin_tile_to_pixel(mw, x, y, px, py);
    int alt = mapwin_corner(mw, x, y, 4);
    alt += mapwin_corner(mw, x, y, 3);
    alt += mapwin_corner(mw, x, y, 2);
    alt += mapwin_corner(mw, x, y, 1);
    *py += alt >> 2;
}

static int current_faction(void) { return *(uint8_t *)game_at(VIEW_FLAGS) & 0x80 ? -1 : word(VIEW_FACTION); }

static void fill_3(uint8_t *mw, int x, int y, int w, int h) {
    ((void(UI_THIS *)(void *, int, int, int, int, int))game_at(GRAPHIC_WIN_FILL_3))(win_of(mw), x, y, w, h, 0);
}

// Draws the view again (pfncRedrawMap, 0x46a550) after its sizes are worked out again (calculate_dimensions). Unless the
// window is scrolling (+0x21a44, set by focus; cleared when the view is smaller than the window), the whole view is drawn
// (gen_map, quick for a negative `flag`). While scrolling, nothing happens if the top-left square did not move; otherwise the
// squares uncovered are worked out as two boxes, the columns (+0x21a48) and the rows (+0x21a58), the Buffer's picture is
// moved by the ground's offset between the old and new top-left squares (the cursor's points with it), the strips it left
// are filled with colour 0 and only they are drawn, each strip clipped (the rows' strip reaching 10 pixels higher), then the
// mouse's move is made again if the window tracks it (+0x1dd80) and the clip put back. With a nonzero `flag` the window is
// then put on screen (its virtual slot 0xfc).
static void UI_THIS mapwin_draw_map(uint8_t *mw, int flag) {
    int32_t rows_rect[4] = {0}, cols_rect[4] = {0};
    int32_t *scrolling = (int32_t *)(mw + MAPWIN_SCROLLING);
    if (*(int32_t *)(mw + MAPWIN_PIXEL_LEFT) || *(int32_t *)(mw + MAPWIN_PIXEL_TOP)) *scrolling = 0;
    int old_left = 0, old_top = 0;
    if (*scrolling) old_left = *(int32_t *)(mw + MAPWIN_TILE_LEFT), old_top = *(int32_t *)(mw + MAPWIN_TILE_TOP);
    mapwin_calculate_dimensions(mw);
    uint8_t *win = win_of(mw);
    if (!*scrolling) {
        mapwin_gen_map(mw, current_faction(), flag < 0);
        goto done;
    }
    int left = *(int32_t *)(mw + MAPWIN_TILE_LEFT), top = *(int32_t *)(mw + MAPWIN_TILE_TOP);
    if (old_left == left && old_top == top) return;
    int width = *game_map_width, flat = *game_map_flat & 1;
    int cols = *(int32_t *)(mw + MAPWIN_COLS_B) + *(int32_t *)(mw + MAPWIN_COLS_A);
    int rows = drawn_rows(mw);
    int32_t *cb = (int32_t *)(mw + MAPWIN_COLS_BOX), *rb = (int32_t *)(mw + MAPWIN_ROWS_BOX);
    // The columns the move uncovered (as the original works them out, quirks kept: a move further than the view puts the
    // box's far edge a map's width away).
    if (old_left == left) {
        cb[0] = cb[1] = cb[2] = cb[3] = 0;
    } else {
        int x0, x1;
        if (old_left < left) {
            if (left - old_left <= cols) x0 = cols + old_left - 2, x1 = left + cols;
            else x0 = left - 1, x1 = width + old_left + 1;
        } else {
            if (old_left - left > cols) x0 = cols + old_left - 1, x1 = width + left + cols - 1;
            else x0 = left, x1 = old_left + 1;
        }
        cb[0] = wrap(x0, width, flat) - 1;
        cb[1] = top;
        cb[2] = wrap(x1, width, flat) + 1;
        cb[3] = rows + top;
    }
    // The rows it uncovered.
    if (old_top == top) {
        rb[0] = rb[1] = rb[2] = rb[3] = 0;
    } else {
        int y0, y1;
        if (old_top < top) y0 = rows + old_top - 1, y1 = rows + top - 1;
        else y0 = top, y1 = old_top;
        rb[0] = wrap(left, width, flat);
        rb[1] = y0 - 4;
        rb[2] = wrap(cols + left, width, flat);
        rb[3] = y1 + 4;
    }
    // How far the picture moves: the ground's pixel offset of the old top-left square against the new one's.
    int nx, ny, ox, oy;
    ground_pixel(mw, left, top, &nx, &ny);
    ground_pixel(mw, old_left, old_top, &ox, &oy);
    int dy = oy - ny, dx = ox - nx;
    struct game_buffer *buf = buffer_of(mw);
    int win_w = *(int32_t *)(win + 0x4c4), win_h = -*(int32_t *)(win + 0x4c8);
    buffer_copy_full(buf, buf, dx < 0 ? -dx : 0, dy < 0 ? -dy : 0, dx > 0 ? dx : 0, dy > 0 ? dy : 0, win_w, win_h);
    for (int i = 0; i < 4; i++) {
        int32_t *pt = (int32_t *)game_at(CURSOR_POINTS) + 2 * i;
        pt[0] -= dx;
        pt[1] -= dy;
    }
    // The strips the picture left: a column strip at the right or the left, and a row strip at the bottom or the top.
    int adx = dx < 0 ? -dx : dx, moved = left - old_left;
    if (moved < 0) moved = -moved;
    int right_side = moved > cols ? left < old_left : dx < 0;
    if (right_side) {
        cols_rect[0] = win_w - adx, cols_rect[1] = 0, cols_rect[2] = win_w, cols_rect[3] = win_h;
        fill_3(mw, win_w - adx, 0, adx, win_h);
    } else {
        cols_rect[0] = 0, cols_rect[1] = 0, cols_rect[2] = adx, cols_rect[3] = win_h;
        fill_3(mw, 0, 0, adx, win_h);
    }
    if (dy < 0) {
        rows_rect[0] = 0, rows_rect[1] = win_h - -dy, rows_rect[2] = win_w, rows_rect[3] = win_h;
        fill_3(mw, 0, win_h - -dy, win_w, -dy);
    } else {
        rows_rect[0] = 0, rows_rect[1] = 0, rows_rect[2] = win_w, rows_rect[3] = dy;
        fill_3(mw, 0, 0, win_w, dy);
    }
    if (rect_empty(rows_rect) || rect_empty(cols_rect)) {
        int32_t *clip = cols_rect;
        if (!rect_empty(rows_rect)) {
            rows_rect[1] -= 10;
            clip = rows_rect;
        }
        buffer_set_clip(buf, clip);
        mapwin_gen_map(mw, current_faction(), flag < 0);
    } else {
        // Both strips: each drawn on its own, with the other box's squares left out (its left edge moved onto its right).
        rows_rect[1] -= 10;
        int32_t saved[4];
        memcpy(saved, rb, sizeof(saved));
        rb[0] = cb[2];
        buffer_set_clip(buf, cols_rect);
        mapwin_gen_map(mw, current_faction(), flag < 0);
        memcpy(rb, saved, sizeof(saved));
        memcpy(saved, cb, sizeof(saved));
        cb[0] = cb[2];
        buffer_set_clip(buf, rows_rect);
        mapwin_gen_map(mw, current_faction(), flag < 0);
        memcpy(cb, saved, sizeof(saved));
    }
    if (*(int32_t *)(mw + MAPWIN_TRACKS_MOUSE)) {
        int32_t mx, my;
        uint8_t *console = game_at(CONSOLE);
        win_get_mouse_pos((struct game_win *)(console + *(int32_t *)(*(uint8_t **)console + 4)), &mx, &my);
        UI_VCALL(void(UI_THIS *)(void *, int, int), win, 0x44, mx, my);
    }
    buffer_set_clip(buf, (const int32_t *)((uint8_t *)buf + 0x30));
done:
    if (flag) UI_VCALL(void(UI_THIS *)(void *), win, 0xfc);
}

// ---- Cursor and radius ----------------------------------------------------------------------------------------

// The player's cursor square, in (*x, *y), and whether the view shows it (its row in the view's rows, its column, taken across
// the map's edge when it wraps, in the view's columns).
static int cursor_in_view(uint8_t *mw, int *x, int *y) {
    int player = word(PLAYER), cx = word(START_X + player * 4), cy = word(START_Y + player * 4);
    *x = cx, *y = cy;
    int top = *(int32_t *)(mw + MAPWIN_TILE_TOP), left = *(int32_t *)(mw + MAPWIN_TILE_LEFT);
    if (cy < top || cy >= top + drawn_rows(mw)) return 0;
    int cols = *(int32_t *)(mw + MAPWIN_COLS_A) + *(int32_t *)(mw + MAPWIN_COLS_B), xx = cx;
    if (!(*game_map_flat & 1)) {
        if (cx < left) xx = *game_map_width + cx;
        if (xx >= left + cols) xx -= *game_map_width;
    }
    return xx >= left && xx < left + cols;
}

// Draws the squares within `radius` of (x, y) again (gen_radius, for the player's view, or everyone's when the map is shown
// whole, bit 0x80 of 0x9a64c0; a negative `flag` passed on as 1), then, unless the flag is negative or the game words named
// below by address keep it away (their meaning is not yet known), the cursor's frame over the player's cursor square when
// the view shows it (the small frame at zoom -8 and below). With a nonzero flag the squares' rectangle is copied to the screen, and
// with a flag of 2 or more everything pending is drawn.
static void UI_THIS mapwin_draw_radius(uint8_t *mw, int x, int y, int radius, int flag) {
    int faction = *(uint8_t *)game_at(VIEW_FLAGS) & 0x80 ? -1 : word(VIEW_FACTION);
    mapwin_gen_radius(mw, x, y, radius, faction, flag < 0);
    uint8_t *win = mw + *(int32_t *)(*(uint8_t **)mw + 4);
    int at_end = word(WORD_93F660), cx, cy;
    if (!word(WORD_939288) && !(at_end && word(WORD_93A938)) && flag >= 0 && (word(WORD_9392A8) || word(WORD_9392B0)) &&
        (word(WORD_939294) || (at_end && *(uint8_t *)game_at(VIEW_FLAGS) & 2)) &&
        (!*(int32_t *)(mw + MAPWIN_TOGGLE_B) || *(uint32_t *)(mw + MAPWIN_FLAGS) & FLAGS_NO_BUTTONS) && cursor_in_view(mw, &cx, &cy)) {
        uint32_t frame = *(int32_t *)(mw + MAPWIN_ZOOM) <= -8 ? CURSOR_SMALL : CURSOR_BIG;
        texture_draw_trans_3(game_at(frame), (struct game_buffer *)(win + 0x444), game_at(CURSOR_POINTS), 0);
    }
    if (!flag) return;
    int32_t rect[4];
    if (!mapwin_compute_clip(mw, x, y, radius, rect)) return;
    graphic_win_soft_update_3((struct game_win *)win, rect);
    if (flag >= 2) game_do_all_draws();
}

// The cursor of the map window drawn again where the view shows it.
static void UI_THIS mapwin_draw_cursor(uint8_t *mw) {
    int x, y;
    if (cursor_in_view(mw, &x, &y)) mapwin_draw_radius(mw, x, y, 0, 2);
}

// The cursor drawn again in the Console and each shown spare map window (unless 0x9392b0 is set), then the tutorial's
// arrows.
static void UI_CDECL mapwin_draw_cursor_all(void) {
    if (!word(WORD_9392B0))
        for (int i = 0; i < 8; i++) {
            uint8_t *mw = ((uint8_t **)game_at(MAP_WINS))[i];
            if (!mw || (i && !*(int32_t *)(mw + MAPWIN_ON))) continue;
            int x, y;
            if (cursor_in_view(mw, &x, &y)) mapwin_draw_radius(mw, x, y, 0, 2);
        }
    tutwin_draw_arrow(game_at(TUTWIN));
}

// The map window `i` of the game's eight (0 the Console's) if it is to be drawn: the Console's when it is set up, a spare one
// when it is on.
static uint8_t *shown_win(int i) {
    uint8_t *mw = ((uint8_t **)game_at(MAP_WINS))[i];
    if (!mw || (i && !*(int32_t *)(mw + MAPWIN_ON))) return NULL;
    return mw;
}

// draw_radius (0x46aef0) for every map window that is drawn.
static void UI_CDECL mapwin_draw_radius_all(int x, int y, int radius, int flag) {
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = shown_win(i);
        if (mw) mapwin_draw_radius(mw, x, y, radius, flag);
    }
}

// One square (0x46af40) or the square and its neighbours (draw_tiles, 0x46b140) drawn again in every map window.
static void UI_CDECL mapwin_draw_tile_all(int x, int y, int flag) {
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = shown_win(i);
        if (mw) mapwin_draw_radius(mw, x, y, 0, flag);
    }
}

static void UI_CDECL mapwin_draw_tiles_all(int x, int y, int flag) {
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = shown_win(i);
        if (mw) mapwin_draw_radius(mw, x, y, 1, flag);
    }
}

// A square drawn again after a unit or base on it changed (0x46af90): with game option bit 0 the squares within 1, or 2 when
// `wide`, with the viewing faction's word (0x939284) as the flag; else the square alone with `flag`.
static void UI_CDECL mapwin_draw_tile_fixup(int x, int y, int wide, int flag) {
    if (word(GAME_OPTIONS) & 1) {
        int faction = word(VIEW_FACTION);
        for (int i = 0; i < 8; i++) {
            uint8_t *mw = shown_win(i);
            if (mw) mapwin_draw_radius(mw, x, y, (wide != 0) + 1, faction);
        }
        return;
    }
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = shown_win(i);
        if (mw) mapwin_draw_radius(mw, x, y, 0, flag);
    }
}

// The same for the two squares of a battle (0x46b040): the second (x2 -1 for none) only with option bit 0, the viewing
// faction's word read again for it.
static void UI_CDECL mapwin_draw_tile_fixup_2(int x1, int y1, int x2, int y2, int wide, int flag) {
    if (word(GAME_OPTIONS) & 1) {
        int faction = word(VIEW_FACTION);
        for (int i = 0; i < 8; i++) {
            uint8_t *mw = shown_win(i);
            if (mw) mapwin_draw_radius(mw, x1, y1, (wide != 0) + 1, faction);
        }
        if (x2 == -1) return;
        faction = word(VIEW_FACTION);
        for (int i = 0; i < 8; i++) {
            uint8_t *mw = shown_win(i);
            if (mw) mapwin_draw_radius(mw, x2, y2, (wide != 0) + 1, faction);
        }
        return;
    }
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = shown_win(i);
        if (mw) mapwin_draw_radius(mw, x1, y1, 0, flag);
    }
}

// The whole map drawn again in every map window (0x46b190).
static void UI_CDECL mapwin_draw_map_all(int flag) {
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = shown_win(i);
        if (mw) mapwin_draw_map(mw, flag);
    }
}


// The method draw_tile (0x46a4a0, called by the battle animation): square (x, y) drawn again if the view shows it.
static void UI_THIS mapwin_draw_tile(uint8_t *mw, int x, int y, int flag) {
    if (in_view(mw, x, y)) mapwin_draw_radius(mw, x, y, 0, flag);
}

// Centres the view on square (x, y) (moved onto the row's parity and wrapped round the map): the tutorial's note taken down
// first; for the Console, the box over the map that names a unit's destination (0x937118) filled with colour 9 when that unit
// (0x6874c4) is the viewing faction's or the whole map is shown, unless game option 0x2000000 is set, and its destination
// line drawn again at the end; when the centre moved, the map drawn again with `flag` and, unless the window is a spare one,
// the world map made to follow.
static void UI_THIS mapwin_set_center(uint8_t *mw, int x, int y, int flag) {
    tutwin_reset_note(game_at(TUTWIN));
    int px, cx = mapwin_center_column(x, y, *game_map_width, *game_map_flat & 1, &px);
    int old_x = *(int32_t *)(mw + MAPWIN_CENTER_X), old_y = *(int32_t *)(mw + MAPWIN_CENTER_Y);
    *(int32_t *)(mw + MAPWIN_CENTER_X) = cx;
    *(int32_t *)(mw + MAPWIN_CENTER_Y) = y;
    int veh = -1;
    if (mw == game_at(CONSOLE)) {
        veh = word(TITLE_DEST);
        if (veh >= 0 &&
            (*(uint8_t *)game_at(VEH_FACTION + veh * VEH_SIZE) == word(VIEW_FACTION) || *(uint8_t *)game_at(VIEW_FLAGS) & 0x80) &&
            !(word(GAME_OPTIONS) & 0x2000000))
            graphic_win_fill(game_at(TITLE_WIN), 9);
    }
    if (old_x != *(int32_t *)(mw + MAPWIN_CENTER_X) || old_y != *(int32_t *)(mw + MAPWIN_CENTER_Y)) {
        mapwin_draw_map(mw, flag);
        if (!*(int32_t *)(mw + MAPWIN_TOGGLE_B))
            ((void(UI_THIS *)(void *, int, int))game_at(WORLD_FOLLOW))(game_at(WORLD_WIN), px, y);
    }
    if (veh >= 0) game_draw_my_dest(veh);
}

// Marks the cursor as due (0x9392ac set, 0x9392a8 set unless 0x939288 is) before a move of a main view.
static void cursor_due(uint8_t *mw) {
    if (*(int32_t *)(mw + MAPWIN_TOGGLE_B)) return;
    *(int32_t *)game_at(WORD_9392AC) = 1;
    *(int32_t *)game_at(WORD_9392A8) = word(WORD_939288) == 0;
}

// Brings square (x, y) into view, answering whether the view moved. The Console centres on it unless it is inside the scroll
// box (0x7d3c28), with its scrolling word (+0x21a44) set around the move; another window moves when the square is near its
// view's edge (mapwin_focus_target).
static int UI_THIS mapwin_focus(uint8_t *mw, int x, int y) {
    if (mw == game_at(CONSOLE)) {
        if (in_box_2(x, y, game_at(SCROLL_BOX))) return 0;
        cursor_due(mw);
        *(int32_t *)(mw + MAPWIN_SCROLLING) = 1;
        mapwin_set_center(mw, x, y, 1);
        *(int32_t *)(mw + MAPWIN_SCROLLING) = 0;
        return 1;
    }
    struct mapwin_focus_view v = {
        .left = *(int32_t *)(mw + MAPWIN_TILE_LEFT), .top = *(int32_t *)(mw + MAPWIN_TILE_TOP),
        .cols_a = *(int32_t *)(mw + MAPWIN_COLS_A), .cols_b = *(int32_t *)(mw + MAPWIN_COLS_B),
        .rows_b = *(int32_t *)(mw + MAPWIN_ROWS_B), .pixel_left = *(int32_t *)(mw + MAPWIN_PIXEL_LEFT),
        .pixel_top = *(int32_t *)(mw + MAPWIN_PIXEL_TOP), .width = *game_map_width, .height = *game_map_height,
        .flat = *game_map_flat & 1, .margin = *(uint32_t *)(mw + MAPWIN_FLAGS) & FLAGS_NO_BUTTONS ? 4 : 2,
    };
    int cx, cy;
    if (!mapwin_focus_target(&v, x, y, &cx, &cy)) return 0;
    cursor_due(mw);
    mapwin_set_center(mw, cx, cy, 1);
    return 1;
}

// ---- Virtual-table entries (this = the Win part) ------------------------------------------------------------

// Draws the whole map again if the window has its cache (the squares' corner heights) set up.
static void UI_THIS mapwin_on_redraw(uint8_t *win) {
    uint8_t *mw = win - MAPWIN_WIN;
    if (*(uint32_t *)(mw + MAPWIN_CACHE)) game_map_win_draw_map(mw, 1);
}

static void UI_THIS mapwin_nothing(void *mw);

// The window's size changed: its image buttons are placed again (an empty function in this version) unless the map is drawn
// without them (the drawing flags' top bit).
static void UI_THIS mapwin_on_resize(uint8_t *win, int a, int b) {
    (void)a;
    (void)b;
    if (!(*(uint32_t *)(win - MAPWIN_WIN + MAPWIN_FLAGS) & FLAGS_NO_BUTTONS)) mapwin_nothing(win - MAPWIN_WIN);
}

static void UI_THIS mapwin_nothing_2(void *win, int a, int b) {
    (void)win;
    (void)a;
    (void)b;
}

// ---- Methods (this = the object) ----------------------------------------------------------------------------

// The main screen's caption set to the text in the game's string buffer: MainInterface's set_date, which ignores the text it is
// given and draws the date box from the turn.
static void UI_THIS mapwin_main_caption(void *mw) {
    (void)mw;
    game_main_interface_set_date(game_main_interface, (int)(intptr_t)game_at(STR_BUFFER));
}

// Puts the window back as a new one: off when `spare` (a spare window), its flags none, the zoom -6 on a screen narrower than 1000
// pixels and 0 on a wider one, the view centred on the map (on a square of the centre row's parity) or, for the main window, on
// the player's start, the cursor none, and its cache freed.
static void UI_THIS mapwin_clear(uint8_t *mw, int spare) {
    *(int32_t *)(mw + MAPWIN_TOGGLE_B) = spare;
    *(uint32_t *)(mw + MAPWIN_FLAGS) = 0;
    *(int32_t *)(mw + MAPWIN_ZOOM) = word(SCREEN_WIDTH) < 1000 ? -6 : 0;
    *(int32_t *)(mw + MAPWIN_ON) = spare == 0;
    int cx, cy;
    mapwin_middle(*game_map_width, *game_map_height, &cx, &cy);
    *(int32_t *)(mw + MAPWIN_CENTER_Y) = cy;
    *(int32_t *)(mw + MAPWIN_CENTER_X) = cx;
    if (!spare) {
        int p = word(PLAYER);
        int y = ((int32_t *)game_at(START_Y))[p], x = ((int32_t *)game_at(START_X))[p];
        if (y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width) {
            *(int32_t *)(mw + MAPWIN_CENTER_X) = x;
            *(int32_t *)(mw + MAPWIN_CENTER_Y) = ((int32_t *)game_at(START_Y))[word(PLAYER)];
        }
    }
    *(int32_t *)(mw + MAPWIN_CURSOR_SHAPE) = 0x7f00;
    *(uint32_t *)(mw + MAPWIN_CURSOR) = 0;
    void **cache = (void **)(mw + MAPWIN_CACHE);
    if (*cache) {
        game_free(*cache);
        *cache = NULL;
    }
}

static int UI_THIS mapwin_is_console(void *mw) { return mw == game_at(CONSOLE); }

static int UI_THIS mapwin_unk2(void *mw) {
    (void)mw;
    return 0;
}

static void UI_THIS mapwin_nothing(void *mw) { (void)mw; }

// The words and game addresses of the destination lines and the mouse handlers.

enum {
    MAP_READY = 0x90d938, MAP_BUSY = 0x7f67c4, WORD_93A934 = 0x93a934, PICK_TYPE = 0x9393c0, EDIT_PRESS_2 = 0x9b7ac0,
    GO_WINDOW = 0x68a5cc, GO_TIME = 0x939e60, GO_TIMER = 0x50f170, GO_RESET = 0x50ef50, EDITOR_UNDO = 0x5abf20,
    EDITOR_KEYS = 0x4e1f40, STATUSWIN = 0x8c5568, INFOWIN = 0x7ad2a0, STATUS_TITLE = 0x4b4a20, STATUS_RESET = 0x4b8970,
    INFO_RESET = 0x459280, PROC_ZOOM_KEY = 0x5150d0, UPDATE_CURSOR = 0x5f1820, SET_CURSOR_3 = 0x5ec7c0, SELECTING = 0x5105c0,
    MAPWIN_EDITOR = 0x46b510, PATH_MOVES = 0x7d3b70, MOVE_RATE = 0x949738, TITLE_BUFFER = 0x93755c,
    VEH_X = 0x952828, VEH_Y = 0x95282a, VEH_STATE = 0x95282c, VEH_PROTO = 0x952832, VEH_WAYPOINTS = 0x95283a,
    VEH_WAYPOINT_X = 0x95283c, VEH_WAYPOINT_Y = 0x952844, PROTO_CHASSIS = 0x9ab88c, CHASSIS_TRIAD = 0x94a379,
    BASE_X = 0x97d040, BASE_Y = 0x97d042, BASE_SIZE = 0x134, TEXT_SEP = 0x682820, TEXT_AFTER_LOC = 0x682e94,
    TEXT_AFTER_TURNS = 0x6863a0, TEXT_SLASH = 0x6863a4, IDC_ARROW = 0x7f00, VK_SHIFT = 0x10, VK_CONTROL = 0x11,
    VK_SCROLL = 0x91,
    // The window's own words for the mouse (from the object's start).
    MAPWIN_PRESS_7C = 0x1dd7c, MAPWIN_PRESS_84 = 0x1dd84, MAPWIN_PRESS_88 = 0x1dd88, MAPWIN_EDIT_MODE = 0x1dd8c,
    MAPWIN_EDIT_X = 0x1dd90, MAPWIN_EDIT_Y = 0x1dd94, MAPWIN_LINE_X = 0x1dde4, MAPWIN_LINE_Y = 0x1ddf8,
    MAPWIN_HOVER_X = 0x1de0c, MAPWIN_HOVER_Y = 0x1de10, MAPWIN_LINE_PROTO = 0x1de14, MAPWIN_LINE_TRIAD = 0x1de18,
    MAPWIN_LINE_PATROL = 0x1de1c, MAPWIN_LINE_COUNT = 0x1de20, MAPWIN_GO_BASE = 0x1de24,
};
#define MW(off) (*(int32_t *)(mw + (off)))

// ---- Destination lines (M3) -------------------------------------------------------------------------------------

enum {
    PATH = 0x945b00, PATH_FIND = 0x59a530, STEP_DIR = 0x5a6630, PORT_TO_PORT = 0x50e160, PORT_TO_REGION = 0x50de50,
    PROTO_SPEED = 0x5c13b0, HEX_COST = 0x593510, PROTO_WEAPON = 0x9ab88d, WEAPON_OFFENSE = 0x94ae68, CURSOR_BASE = 0x9a6534,
    BASE_FACTION = 0x97d044, FACTION_FLAGS = 0x96c9e0, FACTION_SIZE = 0x20cc, PEN_MASK = 0x939fd4, WORD_9A649C_ = 0x9a649c,
    BASES_MADE = 0x9a64cc, VEHS_MADE = 0x9a64c8, BASE_DESTS = 0x97d150,
};

// The square's byte at `off` (3: the region, 4: the factions that have seen it).
static uint8_t square_byte(int x, int y, int off) {
    return *((uint8_t *)*game_map + (y * *game_map_half_width + (x >> 1)) * 44 + off);
}

// A straight line between the middles of two squares, in a colour by the kind of the move (land 0xfa, sea 0xfe, air 0xf9;
// for any other kind the original takes the first square's row as the colour; 0xfb while +0x1dd84 is set). On the box over
// the map (`boxed`, the go-to's preview) the points are put into the box's own place and the line drawn plainly in its
// Buffer; otherwise into the window's Buffer as a pattern line (`dash` and `gap`), sea lines one pixel lower and right and
// air lines one higher, for a shadow.
static void UI_THIS mapwin_direct_dest_line(uint8_t *mw, int x1, int y1, int x2, int y2, int kind, int dash, int gap, int boxed) {
    ((void (*)(int, int))game_at(UPDATE_CURSOR))(0, 1);
    int32_t ax, ay, bx, by;
    mapwin_tile_to_pixel(mw, x1, y1, &ax, &ay);
    mapwin_tile_to_pixel(mw, x2, y2, &bx, &by);
    ax += *(int32_t *)(mw + MAPWIN_STEP_X), bx += *(int32_t *)(mw + MAPWIN_STEP_X);
    ay += *(int32_t *)(mw + MAPWIN_STEP_Y), by += *(int32_t *)(mw + MAPWIN_STEP_Y);
    int sx, sy, color = mapwin_line_color(kind, y1, boxed, &sx, &sy);
    ax += sx, bx += sx, ay += sy, by += sy;
    if (*(int32_t *)(mw + 0x1dd84)) color = 0xfb;
    if (boxed) {
        win_screen_to_client_2((struct game_win *)win_of(mw), &ax, &ay);
        win_screen_to_client_2((struct game_win *)win_of(mw), &bx, &by);
        buffer_line(game_at(TITLE_BUFFER), ax, ay, bx, by, color);
        return;
    }
    buffer_pat_line(buffer_of(mw), ax, ay, bx, by, 0, color, dash, gap, (dash + gap - 1) & word(PEN_MASK));
}

static int square_span(int x1, int y1, int x2, int y2) {
    return mapwin_square_span(x1, y1, x2, y2, *game_map_width, *game_map_half_width, *game_map_flat & 1);
}

// The line of a unit's move (or a base's, with proto -1) from square 1 to square 2, as the path finder would take it, and
// the turns it takes (0x7d3b70, in moves). A move that cannot follow a path (a land move between two regions, a sea move
// whose ports or regions do not join, any air move) is one straight line; so is a path that fails, runs over twice the
// map's width, or enters a square the faction has not seen (unless it sees everything). The path is walked twice: once to
// check it, then again drawing each step that touches the view (direct_dest_line) and adding up the steps' costs.
static void UI_THIS mapwin_dest_line(uint8_t *mw, int x1, int y1, int x2, int y2, int proto, int faction, int triad, int patrol,
                                     int dash, int gap, int boxed) {
    int direct = 0;
    if (triad == 0) {
        direct = square_byte(x1, y1, 3) != square_byte(x2, y2, 3);
    } else if (triad == 1) {
        int b1 = game_base_at(x1, y1), b2 = game_base_at(x2, y2), joined;
        if (b1 >= 0 && b2 >= 0) joined = ((int (*)(int, int))game_at(PORT_TO_PORT))(b1, b2);
        else if (b1 >= 0) joined = ((int (*)(int, int))game_at(PORT_TO_REGION))(b1, square_byte(x2, y2, 3));
        else if (b2 >= 0) joined = ((int (*)(int, int))game_at(PORT_TO_REGION))(b2, square_byte(x1, y1, 3));
        else joined = square_byte(x1, y1, 3) == square_byte(x2, y2, 3);
        direct = !joined;
    } else if (triad == 2) {
        direct = 1;
    }
    for (int pass = 0; !direct && pass < 2; pass++) {
        ((void (*)(int, int))game_at(UPDATE_CURSOR))(0, 1);
        int x = x1, y = y1, steps = 0, dir = -1;
        *(int32_t *)game_at(PATH_MOVES) = 0;
        for (;;) {
            ((void (*)(int, int))game_at(UPDATE_CURSOR))(0, 1);
            int flags = patrol ? 0x80 : 0xc0;
            if (!*(uint8_t *)game_at(WEAPON_OFFENSE + *(uint8_t *)game_at(PROTO_WEAPON + proto * 0x34) * 0x10)) {
                int b = word(CURSOR_BASE);
                if (b < 0 || *(uint8_t *)game_at(BASE_FACTION + b * BASE_SIZE) != faction) flags |= 0x10;
            }
            if ((square_span(x, y, x2, y2) & ~1) <= 2) {
                dir = ((int (*)(int, int, int, int))game_at(STEP_DIR))(x, y, x2, y2);
            } else {
                dir = ((int(UI_THIS *)(void *, int, int, int, int, int, int, int, int))game_at(PATH_FIND))(
                    game_at(PATH), x, y, x2, y2, proto, faction, flags, dir);
                if (dir < 0) {
                    direct = 1;
                    break;
                }
            }
            int ox = x, oy = y;
            x += ((int32_t *)game_at(LEGEND_DX))[dir];
            if (!(*game_map_flat & 1)) {
                if (x < 0) x += *game_map_width;
                else if (x >= *game_map_width) x -= *game_map_width;
            }
            y += ((int32_t *)game_at(LEGEND_DY))[dir];
            if (pass) {
                if (proto >= 0) {
                    int speed = ((int (*)(int))game_at(PROTO_SPEED))(proto);
                    *(int32_t *)game_at(PATH_MOVES) += ((int (*)(int, int, int, int, int, int, int))game_at(HEX_COST))(
                        proto, faction, ox, oy, x, y, speed == word(MOVE_RATE));
                }
                if (in_view(mw, ox, oy) || in_view(mw, x, y)) mapwin_direct_dest_line(mw, ox, oy, x, y, triad, dash, gap, boxed);
            }
            if (x == x2 && y == y2) break;
            if (!(*(uint32_t *)game_at(FACTION_FLAGS + faction * FACTION_SIZE) & 0x200) && !(square_byte(x, y, 4) & (1 << faction)) &&
                !(*(uint8_t *)game_at(VIEW_FLAGS) & 0x80) && !(word(WORD_9A649C_) & 0x100))
                direct = 1;
            if (++steps > 2 * *game_map_width) {
                direct = 1;
                break;
            }
            if (direct) break;
        }
    }
    if (!direct) return;
    *(int32_t *)game_at(PATH_MOVES) = (square_span(x1, y1, x2, y2) >> 1) * word(MOVE_RATE);
    mapwin_direct_dest_line(mw, x1, y1, x2, y2, triad, dash, gap, boxed);
}


// The standing lines of the viewing faction: with drawing flag 0x40000, each base's three delivery routes (the bases kept at
// +0x110, a land, a sea and an air line in turn) where either end is in view; with flag 0x400000, the convoy and patrol routes
// of its units on a standing route (state 0x1000200: round their waypoints), and with 0x800000 those on a go-to (order
// 0x18: from the unit to its first waypoint, then on through the rest when state bit 0x2000000 is set). When `redraw` is set
// and a line was drawn, the window is redrawn.
static void UI_THIS mapwin_draw_base_dest(uint8_t *mw, int redraw) {
    uint32_t flags = *(uint32_t *)(mw + MAPWIN_FLAGS);
    int drew = 0, player = word(VIEW_FACTION);
    if (flags & 0x40000) {
        for (int b = 0; b < word(BASES_MADE); b++) {
            uint8_t *base = game_at(BASE_X + b * BASE_SIZE);
            if (base[4] != player) continue;
            for (int k = 0; k < 3; k++) {
                int d = ((int16_t *)(base + 0x110))[k];
                if (d < 0) continue;
                int x = *(int16_t *)base, y = *(int16_t *)(base + 2);
                int dx = *(int16_t *)game_at(BASE_X + d * BASE_SIZE), dy = *(int16_t *)game_at(BASE_Y + d * BASE_SIZE);
                if (!in_view(mw, x, y) && !in_view(mw, dx, dy)) continue;
                mapwin_dest_line(mw, x, y, dx, dy, 10, word(VIEW_FACTION), k, 0, 3, 5, 0);
                drew = 1;
            }
        }
    }
    if (flags & 0xc00000) {
        for (int v = 0; v < word(VEHS_MADE); v++) {
            uint8_t *veh = game_at(VEH_X + v * VEH_SIZE);
            int faction = veh[0xe];
            if (faction != word(VIEW_FACTION)) continue;
            uint32_t route = *(uint32_t *)(veh + 4) & 0x1000200;
            int standing = route == 0x1000200 && *(uint32_t *)(mw + MAPWIN_FLAGS) & 0x400000;
            if (!standing && !(veh[0x11] == 0x18 && *(uint32_t *)(mw + MAPWIN_FLAGS) & 0x800000)) continue;
            int proto = *(int16_t *)(veh + 0xa);
            int triad = *(uint8_t *)game_at(CHASSIS_TRIAD + *(uint8_t *)game_at(PROTO_CHASSIS + proto * 0x34) * 0x90);
            const int16_t *wx = (const int16_t *)(veh + 0x14), *wy = (const int16_t *)(veh + 0x1c);
            if (standing) {
                for (int i = 0; i < veh[0x12] + (veh[0x12] > 1); i++) {
                    int n = veh[0x12] + 1, a = i % n, c = (i + 1) % n;
                    mapwin_dest_line(mw, wx[a], wy[a], wx[c], wy[c], proto, veh[0xe], triad,
                                     (*(uint32_t *)(veh + 4) & 0x1000200) == 0x1000200, 3, 5, 0);
                }
            } else {
                mapwin_dest_line(mw, *(int16_t *)veh, *(int16_t *)(veh + 2), wx[0], wy[0], *(int16_t *)(veh + 0xa), faction, triad,
                                 route == 0x1000200, 2, 2, 0);
                if (*(uint32_t *)(veh + 4) & 0x2000000)
                    for (int k = 0; k < veh[0x12]; k++)
                        mapwin_dest_line(mw, wx[k], wy[k], wx[k + 1], wy[k + 1], *(int16_t *)(veh + 0xa), veh[0xe], triad,
                                         (*(uint32_t *)(veh + 4) & 0x1000200) == 0x1000200, 2, 2, 0);
            }
            drew = 1;
        }
    }
    if (redraw && drew) UI_VCALL(void(UI_THIS *)(void *), win_of(mw), 0xfc);
}

// ---- The corner cache's small helpers (M1) ----------------------------------------------------------------------

// The cache cell of square (x, y): 12 bytes, the first four the corners' offsets, then five more cached words' bytes.
static uint8_t *cache_cell(uint8_t *mw, int x, int y) {
    return *(uint8_t **)(mw + MAPWIN_CACHE) + 12 * ((*game_map_width >> 1) * y + (x >> 1));
}

// The squares within `radius` of (x, y) (the game's radius tables; the original reads the count one entry on, at 0x66f8c8),
// on the map (wrapped round a map that wraps), have their cache cells' bytes 4 to 8 cleared to 0xff, to be worked out again.
static void UI_THIS mapwin_clear_alt(uint8_t *mw, int x, int y, int radius) {
    if (!*(uint8_t **)(mw + MAPWIN_CACHE)) return;
    int n = game_radius_count[radius + 1];
    for (int i = 0; i < n; i++) {
        int sx = x + game_radius_x[i];
        if (!(*game_map_flat & 1)) {
            if (sx < 0) sx += *game_map_width;
            else if (sx >= *game_map_width) sx -= *game_map_width;
        }
        int sy = y + game_radius_y[i];
        if (sy < 0 || sy >= *game_map_height || sx < 0 || sx >= *game_map_width) continue;
        memset(cache_cell(mw, sx, sy) + 4, 0xff, 5);
    }
}

// The whole cache cleared to 0xff (bytes 0 to 3 of every cell, then 4 to 8), to be worked out again.
static void UI_THIS mapwin_clear_terrain(uint8_t *mw) {
    uint8_t **cache = (uint8_t **)(mw + MAPWIN_CACHE);
    if (!*cache) return;
    for (int i = 0; i < word(TILE_COUNT); i++) memset(*cache + 12 * i, 0xff, 4);
    if (!*cache) return;
    for (int i = 0; i < word(TILE_COUNT); i++) memset(*cache + 12 * i + 4, 0xff, 5);
}

// The relative height of a corner of square (x, y), 0 to 15, as the unit animation uses it: the corner's offset worked out
// first (into the cache; its answer is not used), then 0 without a cache, 4 for corner 0, else nibble corner - 1 of the
// cell's word at byte 10.
static int UI_THIS mapwin_get_relative_alt(uint8_t *mw, int x, int y, int corner) {
    mapwin_corner(mw, x, y, corner);
    if (!*(uint8_t **)(mw + MAPWIN_CACHE)) return 0;
    if (!corner) return 4;
    uint16_t w = *(uint16_t *)(cache_cell(mw, x, y) + 10);
    return (w >> (((corner - 1) * 4) & 0x1f)) & 0xf;
}

// ---- The life cycle's set-up and tear-down (M1 tail) ------------------------------------------------------------

enum {
    MAP_DUMMY = 0x7d4060, WORLD_MAP = 0x8eb48c, BASE_MAP = 0x6c5c9c, PLAN_MAP = 0x834d70,
    DIPLO_POP = 0x733990, MAIN_IFACE = 0x7ae820, MAP_TILES = 0x94a30c, RECT_MAIN = 0x939f08, RECT_BASE = 0x6e81b4,
    RECT_SPARE = 0x939f48, RECT_SET = 0x939edc, SPARE_WIN_WORD = 0x945778, NO_INFO_FLAGS = 0x68f21c,
    SHADE_TABLE = 0x7d3c60, MAPWIN_SPARE_BUFFER = 0x1e938, MAPWIN_UNK5 = 0x46fa20, GRAPHIC_WIN_INIT_2 = 0x5d50a0,
    FACTION_ADJ = 0x946dd4, FACTION_GENDER = 0x946d4c, FACTION_PLURAL = 0x946d50, TEXT_SPACE = 0x682820,
    TEXT_NUMBER = 0x6863a8,
};
typedef int(UI_THIS *graphic_win_init_2_fn)(void *win, const void *rect, const char *caption, uint32_t flags, void *parent,
                                            void *owner, void *extra);
#define MAPW(mw, off) (*(int32_t *)((uint8_t *)(mw) + (off)))
static uint8_t *map_win(int i) { return ((uint8_t **)game_at(MAP_WINS))[i]; }

// A new cache for the window (any old one freed): 12 bytes a square, the lights (0-3) and corner offsets (4-8) not worked
// out yet (0xff), byte 9 the bits 0xd0 of the FIRST square's first byte (the original reads square 0 for every cell), and
// bytes 10 and 11 as the allocator left them.
static void cache_new(uint8_t *mw) {
    void **cache = (void **)(mw + MAPWIN_CACHE);
    if (*cache) {
        game_free(*cache);
        *cache = NULL;
    }
    *cache = game_mem_get(12 * word(TILE_COUNT));
    for (int i = 0; i < word(TILE_COUNT); i++) {
        uint8_t *cell = (uint8_t *)*cache + 12 * i;
        memset(cell, 0xff, 9);
        cell[9] = 0;
        cell[9] |= **(uint8_t **)game_at(MAP_TILES) & 0xd0;
    }
}

// MapWin_init (0x470920): the window cleared (as spare window `+0x1dd78`, its number), the height unit 25, a new cache, the
// window on; then, unless the Console (or a window whose flag 0x1000000 is set, which clear has just cleared), the
// GraphicWin set up on `rect`: the plan window (after asking whether the comm window shows, with either answer alike) and the
// first spare window under the main interface (the spare with no caption and flags 0x20), the world map's with nothing, any
// other with the caption and the flags plus 0x30000000.
static void UI_THIS mapwin_init(uint8_t *mw, const int32_t *rect, const char *caption, uint32_t flags) {
    mapwin_clear(mw, MAPW(mw, MAPWIN_TOGGLE_B));
    MAPW(mw, MAPWIN_HEIGHT_UNIT) = 25;
    cache_new(mw);
    MAPW(mw, MAPWIN_ON) = 1;
    if ((MAPW(mw, MAPWIN_FLAGS) & 0x1000000) || mw == game_at(CONSOLE)) return;
    graphic_win_init_2_fn init_2 = (graphic_win_init_2_fn)game_at(GRAPHIC_WIN_INIT_2);
    void *win = win_of(mw);
    if (mw == game_at(PLAN_MAP)) {
        win_is_visible((struct game_win *)game_at(DIPLO_POP));
        init_2(win, rect, caption, flags, game_at(MAIN_IFACE), NULL, NULL);
    } else if (mw == map_win(1)) {
        init_2(win, rect, NULL, 0x20, game_at(MAIN_IFACE), NULL, NULL);
    } else if (mw == game_at(WORLD_MAP)) {
        init_2(win, rect, NULL, 0, NULL, NULL, NULL);
    } else {
        init_2(win, rect, caption, flags | 0x30000000, NULL, NULL, NULL);
    }
}

// mapwin_init_2 (0x470a90): the window set up by kind. `mode` 0 is a map window of its own (the Console or a spare window),
// 2 the base screen's, 3 the plan window's, 1 (WorldWin's) any other. The window's small Buffer (100 by 50) is made, the
// window is on, and its rectangle chosen: the first spare window's and modes 1 and 3 the main screen's, mode 2 the base
// screen's map area; in mode 0 a window under the number of windows kept (two when the network lock is set, else one) has
// its kept rectangle (worked out first when its bit in 0x939edc is clear) and a later one a 400-pixel square 40 pixels on
// for each number. The caption: label 30 (516 for the plan window) in modes 1-3; label 29, then for a spare window " #" and
// its number, or for the Console (the buffer emptied again) the viewing faction's adjective, label 0 and the year. Then
// MapWin_init, the window's flags and zoom by kind, a spare window's word +0xf8 of its Win part from 0x945778, and in mode 0
// the flags' bits 0x60000000 (the Console: 0x20000000 with the network lock set, else both; spare window 1: 0x40000000, which
// picks its caption, label 256 or 257) and, unless `keep`, the window shown (its slot 0xf8) with flags 0x8c0 (the info
// flags 0x8c0 cleared first when 0x68f21c is set, before the call, and set again after).
static void UI_THIS mapwin_init_2(uint8_t *mw, int mode, int keep) {
    buffer_init((struct game_buffer *)(mw + MAPWIN_SPARE_BUFFER), 100, 50, 0, NULL);
    MAPW(mw, MAPWIN_ON) = 1;
    int32_t rect[4];
    int number = MAPW(mw, MAPWIN_TOGGLE_B);
    if (mw == map_win(1)) {
        memcpy(rect, game_at(RECT_MAIN), sizeof rect);
        MAPW(mw, MAPWIN_ZOOM) = -8;
    } else if (mode) {
        memcpy(rect, game_at(mode == 2 ? RECT_BASE : RECT_MAIN), sizeof rect);
    } else if (number < (word(WORD_93F660) != 0) + 1) {
        if (!(word(RECT_SET) & (1 << number))) ((void(UI_THIS *)(void *, int))game_at(MAPWIN_UNK5))(mw, number);
        memcpy(rect, (int32_t *)game_at(RECT_SPARE) + 4 * MAPW(mw, MAPWIN_TOGGLE_B), sizeof rect);
        if (MAPW(mw, MAPWIN_TOGGLE_B)) MAPW(mw, MAPWIN_ZOOM) = -8;
    } else {
        mapwin_spare_rect(number, rect);
    }
    char *s = game_at(STR_BUFFER);
    s[0] = 0;
    if (mode) {
        strcat(s, game_label(mode == 3 ? 516 : 30));
    } else {
        strcat(s, game_label(29));
        if (MAPW(mw, MAPWIN_TOGGLE_B)) {
            strcat(s, game_at(TEXT_SPACE));
            strcat(s, game_at(TEXT_NUMBER));
            char n[16];
            snprintf(n, sizeof n, "%d", MAPW(mw, MAPWIN_TOGGLE_B) + 1);
            strcat(s, n);
        } else {
            s[0] = 0;
            int f = word(VIEW_FACTION);
            *(int32_t *)game_at(NOUN_GENDER) = word(FACTION_GENDER + f * FACTION_NOUN_STEP);
            *(int32_t *)game_at(NOUN_PLURAL) = word(FACTION_PLURAL + f * FACTION_NOUN_STEP);
            strcat(s, game_at(FACTION_ADJ + f * FACTION_NOUN_STEP));
            strcat(s, game_at(WARS_AFTER));
            strcat(s, game_label(0));
            strcat(s, game_at(TEXT_SPACE));
            say_year(s);
        }
    }
    mapwin_init(mw, rect, s, mapwin_window_flags(mode, MAPW(mw, MAPWIN_TOGGLE_B), mw == game_at(WORLD_MAP)));
    if (mode) {
        MAPW(mw, MAPWIN_FLAGS) = (int32_t)0x80000082;
        MAPW(mw, MAPWIN_ZOOM) = -7;
    } else {
        MAPW(mw, MAPWIN_FLAGS) = 0x10ee3;
        MAPW(mw, MAPWIN_ZOOM) = MAPW(mw, MAPWIN_TOGGLE_B) ? -8 : 0;
    }
    if (MAPW(mw, MAPWIN_TOGGLE_B)) *(int32_t *)(win_of(mw) + 0xf8) = word(SPARE_WIN_WORD);
    if (mode) return;
    mapwin_nothing(mw);  // do_image_buttons
    uint32_t f = (uint32_t)MAPW(mw, MAPWIN_FLAGS) & 0x9fffffff;
    MAPW(mw, MAPWIN_FLAGS) = (int32_t)f;
    if (!MAPW(mw, MAPWIN_TOGGLE_B)) {
        MAPW(mw, MAPWIN_FLAGS) = (int32_t)(f | (word(WORD_93F660) ? 0x20000000 : 0x60000000));
    } else {
        if (MAPW(mw, MAPWIN_TOGGLE_B) == 1) MAPW(mw, MAPWIN_FLAGS) = (int32_t)(f | 0x40000000);
        s[0] = 0;
        strcat(s, game_label(MAPW(mw, MAPWIN_FLAGS) & 0x40000000 ? 256 : 257));
        win_set_caption((struct game_win *)win_of(mw), s);
    }
    if (keep) return;
    if (word(NO_INFO_FLAGS)) MAPW(mw, MAPWIN_FLAGS) &= (int32_t)0xfffff73f;
    UI_VCALL(void(UI_THIS *)(void *), win_of(mw), 0xf8);
    MAPW(mw, MAPWIN_FLAGS) |= 0x8c0;
}

// MapWin_init_dummy (0x470ed0): the static dummy's height unit 25 and a new cache.
static void UI_THIS mapwin_init_dummy(uint8_t *mw) {
    MAPW(mw, MAPWIN_HEIGHT_UNIT) = 25;
    cache_new(mw);
}

// MapWin_close (0x470f70): the cache freed and the GraphicWin closed.
static void UI_THIS mapwin_close(uint8_t *mw) {
    void **cache = (void **)(mw + MAPWIN_CACHE);
    if (*cache) {
        game_free(*cache);
        *cache = NULL;
    }
    graphic_win_close((struct game_win *)win_of(mw));
}

// mapwin_system_init (0x471030): the lighting table, the shading table at 0x7d3c60 (256 words, 1 for entries 10 to 65), and
// each of the eight map windows that exists set up (mode 0; with `reset`, first cleared as window number i, the Console on,
// spare window 1 on and the rest off): the Console always, a spare window when on. Then the dummy's cache.
static void UI_CDECL mapwin_system_init(int reset) {
    mapwin_compute_lighting_table();
    int32_t *shade = game_at(SHADE_TABLE);
    for (int i = 0; i < 256; i++) shade[i] = i >= 10 && i <= 65;
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw) continue;
        if (reset) {
            mapwin_clear(mw, i);
            MAPW(map_win(i), MAPWIN_ON) = i == 0;
            if (i == 1) MAPW(map_win(1), MAPWIN_ON) = 1;
        }
        if (i == 0 || MAPW(map_win(i), MAPWIN_ON)) mapwin_init_2(map_win(i), 0, 0);
    }
    mapwin_init_dummy(game_at(MAP_DUMMY));
}

// mapwin_system_shutdown (0x4710e0): each spare window that is on has its cache freed and its GraphicWin closed (the Console
// is left alone), then the dummy the same.
static void UI_CDECL mapwin_system_shutdown(void) {
    for (int i = 0; i < 8; i++) {
        uint8_t *mw = map_win(i);
        if (!mw || i == 0 || !MAPW(mw, MAPWIN_ON)) continue;
        mapwin_close(mw);
    }
    mapwin_close(game_at(MAP_DUMMY));
}

// terrain_fixup (0x4711a0): a window's new cache, as for a new map (nothing for a null window).
static void UI_CDECL mapwin_terrain_fixup(uint8_t *mw) {
    if (mw) cache_new(mw);
}

// mapwin_terrain_fixup (0x471240, from map_init): new caches for the Console, each spare window that is on (the original
// reads a spare window's word without checking it exists), the world map's, the base screen's and the dummy.
static void UI_CDECL mapwin_terrain_fixup_all(void) {
    for (int i = 0; i < 8; i++)
        if (i == 0 || MAPW(map_win(i), MAPWIN_ON)) mapwin_terrain_fixup(map_win(i));
    mapwin_terrain_fixup(game_at(WORLD_MAP));
    mapwin_terrain_fixup(game_at(BASE_MAP));
    mapwin_terrain_fixup(game_at(MAP_DUMMY));
}
#undef MAPW

// ---- The mouse (M6; this = the Win part, as the virtual table calls them) --------------------------------------

typedef int16_t(__attribute__((stdcall)) * key_state_fn)(int key);
// The key's state through the game's import table (the journal's wrapper in shadow mode): GetAsyncKeyState (0x669330) or
// GetKeyState (0x66932c). "Held" is any bit of the answer's high byte, as the original tests the byte.
static int async_key(int key) { return (*(key_state_fn *)game_at(0x669330))(key); }
static int key_state(int key) { return (*(key_state_fn *)game_at(0x66932c))(key); }
static int high_byte(int v) { return (v >> 8) & 0xff; }

// The scenario editor's keys at a press on the map: shift and control held, or scroll lock on and control up, in the editor
// (0x9a64c0 bit 0x40). The original reads control a second time, unused, when the test fails at the scroll-lock step or later.
static int editor_keys(void) {
    if (!(high_byte(async_key(VK_SHIFT)) && high_byte(async_key(VK_CONTROL)))) {
        if (!(key_state(VK_SCROLL) & 1) || high_byte(async_key(VK_CONTROL))) return 0;
    }
    return *(uint8_t *)game_at(VIEW_FLAGS) & 0x40;
}

// The window takes the mouse's presses (the edit-press pair at 0x9b7abc, if no window has it) and is sent a move to (x, y).
static void take_mouse(uint8_t *mw, int x, int y) {
    if (!*game_edit_press) {
        *(int32_t *)game_at(EDIT_PRESS_2) = 0;
        *game_edit_press = (struct game_win *)win_of(mw);
    }
    UI_VCALL(void(UI_THIS *)(void *, int, int), win_of(mw), 0x44, x, y);
}

// ---- click and right_menu (M7) ------------------------------------------------------------------------------------

static int16_t veh_word(uint32_t field, int veh) { return *(int16_t *)game_at(field + veh * VEH_SIZE); }
static uint8_t veh_byte(uint32_t field, int veh) { return *(uint8_t *)game_at(field + veh * VEH_SIZE); }

enum {
    NET_DAEMON = 0x93cd90, BASEWIN = 0x6a7628, MAIN_MENU = 0x9380dc, MAIN_MENU_PULLDOWNS = 0x938b24, NETMSG = 0x805338,
    BUTTON_GROUP = 0x7cd12c, PICK_DESTS = 0x94f1a8, WORD_945AE0 = 0x945ae0, WORD_6E8150 = 0x6e8150, WORD_939298 = 0x939298,
    WORD_93E944 = 0x93e944, WORD_93E8C8 = 0x93e8c8, WORD_93E8EC = 0x93e8ec, ARTY_RANGE = 0x949744, BASE_LOCKED = 0x689370,
    CURSOR_GOTO = 0x93aa9c, CURSOR_BASE_DEST = 0x93abfc, CURSOR_PATROL = 0x93ab4c, BASE_NAME = 0x97d053, BASE_VISIBLE = 0x97d04a,
    BASE_QUEUE = 0x97d090, FACTION_DIPLO = 0x96c9f8, VEH_ORDER = 0x952839, VEH_WAYPOINTS_2 = 0x95283b, PROTO_PLAN = 0x9ab892,
    PROTO_NAME = 0x9ab868, FACILITY_NAME = 0x9a4b68, MAP_ROWS = 0x949874, MAP_COLUMNS = 0x949870,
    SET_VIEW = 0x511480, ACTIVATE = 0x4d2f00, SET_ROAD_TO = 0x4d8dc0, GROUP = 0x4d92d0, BOMBING_RUN = 0x4d8cd0, GO_TO = 0x4d61a0,
    GO_HOME = 0x4d7de0, DISBAND = 0x4d2ac0, DESTROY = 0x4d52a0, NAME_LANDMARK = 0x5162a0, ERASE_LANDMARK = 0x516490,
    KILL_VEH = 0x4de960, NET_DROP = 0x532140, ACTION_PATROL = 0x4cda30, ACTION_ARTY = 0x4cd090, WORLD_CLIMATE = 0x5c5a30,
    WORLD_LOOK = 0x4c45f0, WORLD_SHOW = 0x4c3990, STATUS_SET_LOC = 0x4b9f90, SET_MOVE = 0x511520, VEH_FAKE = 0x5c1d50,
};

typedef void(UI_THIS *console_xy_fn)(void *, int, int);
typedef void(UI_THIS *console_n_fn)(void *, int);
static uint8_t *mw_console(void) { return game_at(CONSOLE); }
static void console_set_view(int flag) { ((console_n_fn)game_at(SET_VIEW))(mw_console(), flag); }
static void console_cursor(int x, int y) { game_console_set_cursor(mw_console(), x, y); }
static int console_edit_lock(void) { return ((int(UI_THIS *)(void *))game_at(EDITOR_KEYS))(mw_console()); }
static void console_activate(int x, int y, int flag) {
    ((void(UI_THIS *)(void *, int, int, int))game_at(ACTIVATE))(mw_console(), x, y, flag);
}
static void console_veh_xy(uint32_t fn, int veh, int x, int y) {
    ((void(UI_THIS *)(void *, int, int, int))game_at(fn))(mw_console(), veh, x, y);
}
static void console_veh(uint32_t fn, int veh) { ((console_n_fn)game_at(fn))(mw_console(), veh); }
static uint8_t *base_rec(int base) { return game_at(BASE_X + (uint32_t)(base * BASE_SIZE)); }
static uint8_t *veh_rec(int veh) { return game_at(VEH_X + (uint32_t)(veh * VEH_SIZE)); }
static int veh_triad(int veh) {
    int proto = veh_word(VEH_PROTO, veh);
    return *(uint8_t *)game_at(CHASSIS_TRIAD + *(uint8_t *)game_at(PROTO_CHASSIS + proto * 0x34) * 0x90);
}
// The label at byte offset `off` of the game's label table (0x9b90f8), as the originals index it.
static char *lbl(int off) { return game_label(off / 4); }
// The viewing faction may see into a base of `faction`: in the omniscient view, its own, by spying, or by pact.
static int base_open_to_view(int faction) {
    int player = word(VIEW_FACTION);
    return (*(uint8_t *)game_at(VIEW_FLAGS) & 0x80) || faction == player || game_spying(faction) ||
           (*(uint8_t *)game_at(FACTION_DIPLO + (uint32_t)(player * FACTION_SIZE + faction * 4)) & 1);
}

// The popup click keeps on its stack (built at its start, taken apart on every way out; see console.c's popup_end).
enum { MW_POPUP_SIZE = 0x5400, MW_POPUP_DIALOGS = 0x21d0 };
static void mw_popup_end(uint8_t *pop) {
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

static int UI_THIS mapwin_right_menu(uint8_t *mw, int x, int y, int px, int py);

// A base's delivery pick (cursor 0x93abfc on the base kept at +0x1de24, one of the viewing faction's): the base locked
// (network), the base nearest the click found, and a popup asks which of the three routes (land, sea, air; each line
// with the route's present end) goes there. A land route needs both in one region, a sea route joined ports, else the
// message (0x686398) says it cannot; a pick of the base itself clears the route (-1). The original reads base -1's
// record when no base is found.
static void click_base_dest(uint8_t *pop, int base, int x, int y) {
    int player = word(VIEW_FACTION);
    ((void (*)(int))game_at(0x4e39d0))(base);
    if (game_net_lock_base(game_at(NET_DAEMON), word(BASE_LOCKED), 0, -1, -1)) return;
    int other = game_base_find3(x, y, player, -1, -2, -1);
    game_parse_says(0, (char *)base_rec(base) + 0x13, -1, -1);
    game_parse_says(1, (char *)base_rec(other) + 0x13, -1, -1);
    game_popup_start(pop, (char *)game_at(0x9b8aa8), (char *)game_at(0x68638c), -1, 0, 0x40, 0);
    char *buf = (char *)game_at(STR_BUFFER);
    for (int i = 0; i < 3; i++) {
        buf[0] = 0;
        strcat(buf, game_strings_get(game_strings, ((char **)game_at(PICK_DESTS))[i]));
        strcat(buf, (char *)game_at(TEXT_SEP));
        strcat(buf, (char *)game_at(0x682e9c));
        ((void (*)(char *, int))game_at(0x4e3a00))(buf, ((int16_t *)(base_rec(base) + 0x110))[i]);
        strcat(buf, (char *)game_at(0x682e98));
        game_dialogs_item(pop + MW_POPUP_DIALOGS, buf, i);
    }
    int choice = game_base_pop_exec_3(pop, 0, 0);
    if (choice >= 0) {
        uint8_t *b1 = base_rec(base), *b2 = base_rec(other);
        int r1 = square_byte(*(int16_t *)b1, *(int16_t *)(b1 + 2), 3), r2 = square_byte(*(int16_t *)b2, *(int16_t *)(b2 + 2), 3);
        int dest = other, ok;
        if (base == other) {
            dest = -1, ok = 1;
        } else if (choice == 1) {
            ok = ((int (*)(int, int))game_at(PORT_TO_PORT))(base, other) != 0;
        } else {
            ok = choice != 0 || r1 == r2;
        }
        if (ok) {
            ((int16_t *)(base_rec(base) + 0x110))[choice] = (int16_t)dest;
        } else {
            game_parse_say(2, ((int32_t *)game_at(PICK_DESTS))[choice], -1, -1);
            game_netmsg_pop(game_at(NETMSG), (char *)game_at(0x686398), 5000, 0, 0);
        }
    }
    game_net_unlock_base(game_at(NET_DAEMON), word(BASE_LOCKED));
}

// A go-to pick's click (cursor 0x93aa9c) on square (x, y). With no unit moving, a pick of the console's own (0x9393cc) puts
// the cursor there and makes a stand-in unit of the viewing faction on a go-to to the square, grouped. Otherwise the active
// unit is locked (network; with +0x1dd84, the kind 4) and sent: its next waypoint added when it has waypoints (state bit
// 0x2000000), else its only one; grouped with +0x1dd84 (read at the click's start), and the move resumed if none was on.
static void click_goto(int x, int y, int press84) {
    int veh = word(ACTIVE_VEH);
    if (!word(WORD_939288) || veh < 0) {
        if (word(0x9393cc)) {
            console_cursor(x, y);
            int v = ((int (*)(int, int))game_at(VEH_FAKE))(0, word(VIEW_FACTION));
            uint8_t *r = veh_rec(v);
            *(int16_t *)r = (int16_t)x, *(int16_t *)(r + 2) = (int16_t)y;
            r[0x11] = 0x18;
            *(int16_t *)(r + 0x14) = (int16_t)x, *(int16_t *)(r + 0x1c) = (int16_t)y;
            *(uint32_t *)(r + 4) = 0;
            console_veh(GROUP, v);
            return;
        }
        if (veh < 0) return;
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, press84 ? 4 : 0, -1, -1, 0)) return;
    uint8_t *r = veh_rec(veh);
    r[0x11] = 0x18;
    if (*(uint32_t *)(r + 4) & 0x2000000) {
        *(uint32_t *)(r + 4) |= 0x2000200;
        ((int16_t *)(r + 0x14))[r[0x12]] = (int16_t)x;
        ((int16_t *)(r + 0x1c))[r[0x12]] = (int16_t)y;
        *(uint32_t *)(r + 4) &= ~0x10000u;
    } else {
        *(int16_t *)(r + 0x14) = (int16_t)x, *(int16_t *)(r + 0x1c) = (int16_t)y;
        *(uint32_t *)(r + 4) &= 0xfdfeffffu;
        r[0x12] = 0, r[0x13] = 0;
    }
    if (press84) console_veh(GROUP, veh);
    game_synch_veh(veh);
    game_net_unlock_veh(game_at(NET_DAEMON));
    if (!word(WORD_939288)) game_console_set_move(mw_console(), 1);
}

// The map window centred on (x, y) with the scrolling word set for the main map's (an animated scroll).
static void center_scrolling(uint8_t *mw, int x, int y) {
    if (mw == *(uint8_t **)game_at(MAP_WINS)) MW(MAPWIN_SCROLLING) = 1;
    game_map_win_set_center(mw, x, y, 1);
    MW(MAPWIN_SCROLLING) = 0;
}

// click (0x46d5d0): a left (right = 0) or right click at pixel (px, py) of the map. A click the right press marked to be
// ignored (+0x1dd88) only clears the mark. Otherwise the menus and panels are reset, the go-to box hidden, and the
// click goes, in order: nowhere while a patrol pick is on with the console selecting; nowhere for a right click (or in a
// network wait, 0x93a938) on a go-to or delivery pick or with a pick on; nowhere off the map; to the editor's pending
// mode; to the delivery pick; to the go-to pick; to the console's pick (the kinds 2 and 3 roads, 4 the network go-to, 8
// patrol, 10 artillery, 11 bombing run); to the editor with control (scroll lock and no shift swaps control, in the
// editor); then a right click with shift: with control, the status panel to the square, else the menu (game option
// 0x100 off, no network wait) or the centring; a right click without shift: the menu (option 0x100 or the world map) or
// on as a left click. A left or right click on the main map (window 0) moves the console's cursor there (a left one
// only when no unit is moving, or with the console's edit lock, or in a network wait). A right click while the press
// word +0x1dd7c is over 1 ends there. Then a left click on a base the view may see opens it (the map centred on it, and
// the main map too from a spare window with drawing flag 0x40000000); anything else centres the map (scrolling) and a
// left click on a unit of the viewing faction activates it.
static void UI_THIS mapwin_click(uint8_t *mw, int px, int py, int right) {
    uint8_t pop[MW_POPUP_SIZE] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    if (MW(MAPWIN_PRESS_88)) {
        MW(MAPWIN_PRESS_88) = 0;
        mw_popup_end(pop);
        return;
    }
    game_window_opening(game_at(MAIN_MENU));
    ((void(UI_THIS *)(void *))game_at(INFO_RESET))(game_at(INFOWIN));
    game_status_win_reset(game_at(STATUSWIN));
    game_tutwin_reset(game_at(TUTWIN));
    *(int32_t *)game_at(WORD_9392B0) = 0;
    *(int32_t *)game_at(WORD_6E8150) = 0;
    uint32_t cursor = (uint32_t)MW(MAPWIN_CURSOR);
    int go_base = MW(MAPWIN_GO_BASE);
    int is_goto = cursor == game_va(CURSOR_GOTO), is_dest = cursor == game_va(CURSOR_BASE_DEST);
    int press84 = MW(MAPWIN_PRESS_84);
    ((void (*)(void))game_at(GO_RESET))();
    int ctrl = high_byte(async_key(VK_CONTROL));
    if ((*(uint8_t *)game_at(VIEW_FLAGS) & 0x40) && (key_state(VK_SCROLL) & 1) && !high_byte(async_key(VK_SHIFT))) ctrl = !ctrl;
    int is_patrol = (uint32_t)MW(MAPWIN_CURSOR) == game_va(CURSOR_PATROL);
    int sel = ((int(UI_THIS *)(void *))game_at(0x5107e0))(mw_console());
    int x, y;
    if ((sel && is_patrol) || ((right || word(WORD_93A938)) && (is_goto || is_dest || sel)) ||
        mapwin_pixel_to_tile(mw, px, py, &x, &y) || y < 0 || y >= word(MAP_ROWS) || x < 0 || x >= word(MAP_COLUMNS)) {
        mw_popup_end(pop);
        return;
    }
    if (MW(MAPWIN_EDIT_MODE)) {
        ((void(UI_THIS *)(void *, int, int, int))game_at(MAPWIN_EDITOR))(mw, x, y, MW(MAPWIN_EDIT_MODE) & 2);
        MW(MAPWIN_EDIT_MODE) = 0;
        int state = word(WORD_945AE0);
        if (state && state != 2 && state != 0x12) {
            game_draw_map(1);
        } else {
            ((void (*)(void))game_at(WORLD_CLIMATE))();
            for (int i = 0; i < 8; i++) {
                uint8_t *w = ((uint8_t **)game_at(MAP_WINS))[i];
                if (w && (!i || *(int32_t *)(w + MAPWIN_ON))) game_map_win_draw_map(w, 1);
            }
        }
        mw_popup_end(pop);
        return;
    }
    if (is_dest && go_base >= 0 && base_rec(go_base)[4] == word(VIEW_FACTION)) {
        click_base_dest(pop, go_base, x, y);
        mw_popup_end(pop);
        return;
    }
    if (is_goto) {
        click_goto(x, y, press84);
        mw_popup_end(pop);
        return;
    }
    if (sel) {
        int veh = word(ACTIVE_VEH);
        if (veh >= 0) {
            switch (sel) {
            case 2: ((void(UI_THIS *)(void *, int, int, int, int))game_at(SET_ROAD_TO))(mw_console(), veh, x, y, 0x1b); break;
            case 3: ((void(UI_THIS *)(void *, int, int, int, int))game_at(SET_ROAD_TO))(mw_console(), veh, x, y, 0x1c); break;
            case 4: ((void(UI_THIS *)(void *, int, int, int))game_at(NET_DROP))(game_at(NET_DAEMON), veh, x, y); break;
            case 8: ((void (*)(int, int, int))game_at(ACTION_PATROL))(veh, x, y); break;
            case 10: ((void (*)(int, int, int))game_at(ACTION_ARTY))(veh, x, y); break;
            case 11: console_veh_xy(BOMBING_RUN, veh, x, y); break;
            default: break;
            }
            *(int32_t *)game_at(WORD_939294) = 0;
        }
        mw_popup_end(pop);
        return;
    }
    if ((*(uint8_t *)game_at(VIEW_FLAGS) & 0x40) && ctrl && !word(WORD_93A938)) {
        console_set_view(1);
        console_cursor(x, y);
        ((void (*)(void))game_at(EDITOR_UNDO))();
        ((void(UI_THIS *)(void *, int, int, int))game_at(MAPWIN_EDITOR))(mw, x, y, right);
        mw_popup_end(pop);
        return;
    }
    if (right) {
        if (high_byte(async_key(VK_SHIFT))) {
            if (ctrl) {
                ((console_xy_fn)game_at(STATUS_SET_LOC))(game_at(STATUSWIN), x, y);
                game_status_win_redraw(game_at(STATUSWIN));
                game_info_win_set_state(game_at(INFOWIN), -1, 0);
            } else if (!(word(GAME_OPTIONS) & 0x100) && !word(WORD_93A938)) {
                mapwin_right_menu(mw, x, y, px, py);
            } else {
                console_set_view(right);
                console_cursor(x, y);
                center_scrolling(mw, x, y);
            }
            mw_popup_end(pop);
            return;
        }
        if (((word(GAME_OPTIONS) & 0x100) || MW(MAPWIN_TOGGLE_B) == 1) && !word(WORD_93A938)) {
            mapwin_right_menu(mw, x, y, px, py);
            mw_popup_end(pop);
            return;
        }
    }
    if (!MW(MAPWIN_TOGGLE_B)) {
        if (!word(WORD_939288) || right || word(WORD_93A938) || console_edit_lock()) {
            console_set_view(right);
            console_cursor(x, y);
        }
    }
    if (right && MW(MAPWIN_PRESS_7C) > 1) {
        mw_popup_end(pop);
        return;
    }
    int base = game_base_at(x, y);
    if (MW(MAPWIN_TOGGLE_B) != 1 && base >= 0 && !right && !word(WORD_93A938)) {
        int faction = base_rec(base)[4], player = word(VIEW_FACTION);
        if ((faction == player || (base_rec(base)[0xa] & (1 << player)) || (*(uint8_t *)game_at(VIEW_FLAGS) & 0x80)) &&
            base_open_to_view(faction)) {
            game_map_win_set_center(mw, x, y, 0);
            if (MW(MAPWIN_TOGGLE_B) && MW(MAPWIN_FLAGS) & 0x40000000) game_map_win_set_center(*(void **)game_at(MAP_WINS), x, y, 0);
            game_base_win_zoom(game_at(BASEWIN), base, 0);
        }
        mw_popup_end(pop);
        return;
    }
    center_scrolling(mw, x, y);
    int veh = game_veh_at(x, y);
    if (MW(MAPWIN_TOGGLE_B) != 1 && veh >= 0 && veh_byte(VEH_FACTION, veh) == word(VIEW_FACTION) && !right && !word(WORD_93A938) &&
        !console_edit_lock())
        console_activate(x, y, 0);
    mw_popup_end(pop);
}

// The line chosen in a right-click menu just shown: the id of the line, or -1.
static int menu_choice(struct game_pulldown *pd) {
    int sel = pulldown_get_selected(pd);
    return sel < 0x40 ? pd->items[sel].id : -1;
}
static void menu_item(struct game_pulldown *pd, int id, char *text) { game_pulldown_add_item(pd, id, text); }
static void menu_sep(struct game_pulldown *pd) { pulldown_add_separator(pd, 0x63); }
// A line of a base's group: the separator text, the label and (`tail`) more.
static void menu_base_item(struct game_pulldown *pd, int id, int off, const char *tail) {
    char *buf = (char *)game_at(STR_BUFFER);
    buf[0] = 0;
    strcat(buf, (char *)game_at(TEXT_SEP));
    strcat(buf, lbl(off));
    if (tail) {
        strcat(buf, (char *)game_at(TEXT_SEP));
        strcat(buf, tail);
    }
    menu_item(pd, id, buf);
}
// "Activate" or "Activate all" for a stack the viewing faction may order (stack_check kind 10), unless the console's
// edit lock is on.
static void menu_activate(struct game_pulldown *pd, int veh) {
    if (!game_stack_check(veh, 10, word(VIEW_FACTION), -1, -1) || console_edit_lock()) return;
    menu_item(pd, 6, lbl(game_stack_check(veh, 1, -1, -1, -1) == 1 ? 0x8e0 : 0x8e4));
}
static void basewin_open_soft(int base) { game_base_win_soft_zoom(game_at(BASEWIN), base); }
// The main menu bar's PullDown with the title id `menu` shown at (px, py).
static void main_menu_show(int menu, int px, int py) {
    int i = menu_id_to_index((struct game_menu *)game_at(MAIN_MENU), menu);
    game_pulldown_show(*(void **)game_at(MAIN_MENU_PULLDOWNS + (uint32_t)(i * 0x14)), px, py, NULL);
}

// The world map's own menu (window 1): centre here, on the main map or this one, and the zooms.
static void right_menu_world(uint8_t *mw, struct game_pulldown *pd, int x, int y, int px, int py, int base, int veh, int active) {
    menu_item(pd, 0x320, lbl(0xc04));
    menu_sep(pd);
    menu_item(pd, 0x323, lbl(0xc68));
    menu_item(pd, 0x324, lbl(0xc6c));
    menu_item(pd, 0x325, lbl(0xc70));
    menu_sep(pd);
    menu_item(pd, 0x321, lbl(0x910));
    menu_item(pd, 0x322, lbl(0x914));
    game_pulldown_show(pd, px, py, game_at(0x539920));
    if (word(VIEW_FLAGS) & 0x800) return;
    int id = menu_choice(pd);
    if (game_base_at(x, y) != base || game_veh_at(x, y) != veh || active != word(ACTIVE_VEH)) return;
    if (word(WORD_93F660)) {
        game_base_at(x, y);
        game_veh_at(x, y);
    }
    struct game_win *win = (struct game_win *)win_of(mw);
    int32_t mx = px, my = py;
    win_get_mouse_pos(win, &mx, &my);
    win_client_to_screen_2(win, &mx, &my);
    int zoom = MW(MAPWIN_ZOOM);
    switch (id) {
    case 0x320:
        ((console_xy_fn)game_at(WORLD_LOOK))(game_at(WORLD_WIN), x, y);
        ((void(UI_THIS *)(void *))game_at(WORLD_SHOW))(game_at(WORLD_WIN));
        ((int(UI_THIS *)(void *, int, int))game_at(0x62b870))(game_at(BUTTON_GROUP), 0x3ee, 1);
        return;
    case 0x321: game_map_win_set_center(*(void **)game_at(MAP_WINS), x, y, 1); return;
    case 0x322: game_map_win_set_center(mw, x, y, 1); return;
    case 0x323:
        if (zoom >= 0) return;
        zoom += 2;
        break;
    case 0x324:
        if (zoom <= -14) return;
        zoom -= 2;
        break;
    case 0x325:
        if (zoom == -8) return;
        zoom = -8;
        break;
    default: return;
    }
    MW(MAPWIN_ZOOM) = zoom;
    UI_VCALL(void(UI_THIS *)(void *), win_of(mw), 0xf8);
}

// right_menu (0x46c0d0): the right-click menu for square (x, y) at screen pixel (px, py) of the window (made screen
// coordinates first). The world map (window 1) has its own (right_menu_world). Elsewhere the lines are: the air unit's
// home (a moving air unit); the square's look; the editor's unit lines; "activate" for a stack in a base; with a base, its
// screen (when the view may see into it) and, for the viewing faction's own (or the omniscient view), production, hurry,
// the governor's four modes and (game option 0x400) its go-to; with a unit moving: move here, (option 0x400) patrol and,
// for an armed air unit, the bombing run, the network go-to (ability 0x10), artillery (in range), and next to the unit
// the road and terraform menus; the unit's disband and destroy; the cursor's "wait"/"centre" line; "activate" outside a
// base; the info line; (option 0x400) the landmark lines; help and the status line. In a network wait (0x93a938) the
// orders are greyed. The choice counts only when the square's base, top unit and the active unit are as they were; in
// a network game's turn (0x93f660) the network's state may lock the orders out (0x93a938, 0x93e944, 0x93e8c8, or the
// viewing faction's bit of 0x93e8ec). The mouse position is read again before the choice is carried out: the road and
// terraform lines show those menus of the menu bar there.
static int UI_THIS mapwin_right_menu(uint8_t *mw, int x, int y, int px, int py) {
    struct game_pulldown menu;
    struct game_pulldown *pd = &menu;
    pulldown_ctor(pd);
    struct game_win *win = (struct game_win *)win_of(mw);
    win_client_to_screen_2(win, &px, &py);
    int base = game_base_at(x, y);
    int veh = game_veh_at(x, y);
    int active = word(ACTIVE_VEH);
    pulldown_init(&pd->win, 0);
    if (MW(MAPWIN_TOGGLE_B) == 1) {
        right_menu_world(mw, pd, x, y, px, py, base, veh, active);
        pulldown_dtor(pd);
        return 0;
    }
    uint8_t view = *(uint8_t *)game_at(VIEW_FLAGS);
    if (word(WORD_939288) && veh_triad(active) == 2) menu_item(pd, 0x6e, lbl(0xb18));
    menu_item(pd, 2, lbl(0x8d4));
    if ((view & 0x40) && veh >= 0) {
        menu_item(pd, 0x29a, lbl(0xdfc));
        menu_item(pd, 0x29b, lbl(0x104c));
    }
    if (base >= 0 && veh >= 0) menu_activate(pd, veh);
    menu_sep(pd);
    if (base >= 0) {
        int faction = base_rec(base)[4];
        if (base_open_to_view(faction)) menu_item(pd, 5, lbl(0x894));
        if (base_rec(base)[4] == word(VIEW_FACTION) || (*(uint8_t *)game_at(VIEW_FLAGS) & 0x80)) {
            menu_base_item(pd, 0x33, 0x898, NULL);
            int q = *(int32_t *)(base_rec(base) + 0x50);
            char *name = q < 0 ? game_strings_get(game_strings, *(char **)game_at(FACILITY_NAME + (uint32_t)(-q * 0x30)))
                               : (char *)game_at(PROTO_NAME + (uint32_t)(q * 0x34));
            menu_base_item(pd, 0x34, 0x89c, name);
            menu_base_item(pd, 0x35, 0x8a0, NULL);
            menu_base_item(pd, 0x36, 0x8a4, NULL);
            menu_base_item(pd, 0x37, 0x8a8, NULL);
            menu_base_item(pd, 0x38, 0x8ac, NULL);
            if (word(GAME_OPTIONS) & 0x400) menu_base_item(pd, 0x39, 0x8b0, NULL);
            menu_sep(pd);
        }
    }
    if (word(WORD_939288)) {
        menu_item(pd, 1, lbl(0x8b4));
        int vx = veh_word(VEH_X, active), vy = veh_word(VEH_Y, active);
        if (x != vx || y != vy) {
            if (word(GAME_OPTIONS) & 0x400) {
                menu_item(pd, 0x69, lbl(0x8b8));
                int proto = veh_word(VEH_PROTO, active);
                if (veh_triad(active) == 2 && *(uint8_t *)game_at(WEAPON_OFFENSE + *(uint8_t *)game_at(PROTO_WEAPON + proto * 0x34) * 0x10))
                    menu_item(pd, 0x6a, lbl(0x8bc));
            }
            if (game_has_abil(veh_word(VEH_PROTO, active), 0x10)) menu_item(pd, 0x67, lbl(0x8c0));
            if (((int (*)(int, int))game_at(0x5c0db0))(veh_word(VEH_PROTO, active), 1) &&
                square_span(x, y, veh_word(VEH_X, active), veh_word(VEH_Y, active)) >> 1 <= word(ARTY_RANGE))
                menu_item(pd, 0x68, lbl(0x8c8));
        }
        if ((square_span(x, y, veh_word(VEH_X, active), veh_word(VEH_Y, active)) & ~1) <= 2) {
            menu_item(pd, 0x65, lbl(0x8cc));
            if (*(uint8_t *)game_at(PROTO_PLAN + veh_word(VEH_PROTO, active) * 0x34) == 9) menu_item(pd, 0x66, lbl(0x8d0));
        }
        menu_item(pd, 0xc7, lbl(0xe1c));
        menu_item(pd, 0xc8, lbl(0x1098));
        menu_sep(pd);
    }
    if (word(WORD_939288)) menu_item(pd, 4, lbl(0x8d8));
    else if (!console_edit_lock()) menu_item(pd, 3, lbl(0x8dc));
    if (base < 0 && veh >= 0) menu_activate(pd, veh);
    menu_item(pd, 8, lbl(0x8e8));
    if (word(GAME_OPTIONS) & 0x400) {
        menu_sep(pd);
        if (((int (*)(int, int, int))game_at(0x592550))(x, y, 1) >= 0) {
            menu_item(pd, 9, lbl(0x8ec));
            menu_item(pd, 0xb, lbl(0x8f0));
        } else {
            menu_item(pd, 9, lbl(0x8f4));
        }
    }
    menu_sep(pd);
    menu_item(pd, 7, lbl(0x8f8));
    menu_item(pd, 0xa, lbl(0x8fc));
    if (word(WORD_93A938)) {
        static const int greyed[] = {1, 3, 4, 5, 8, 9, 0xb};
        for (unsigned i = 0; i < sizeof greyed / sizeof *greyed; i++) pulldown_disable_item(pd, greyed[i]);
        for (int id = 0x33; id <= 0x39; id++) pulldown_disable_item(pd, id);
        for (int id = 0x64; id <= 0x6e; id++) pulldown_disable_item(pd, id);
    }
    game_pulldown_show(pd, px, py, game_at(0x539920));
    if (word(VIEW_FLAGS) & 0x800) {
        pulldown_dtor(pd);
        return 0;
    }
    int id = menu_choice(pd);
    if (game_base_at(x, y) != base || game_veh_at(x, y) != veh || active != word(ACTIVE_VEH)) {
        pulldown_dtor(pd);
        return 0;
    }
    int locked = 0, other = 0;
    if (word(WORD_93F660)) {
        locked = word(WORD_93A938) || word(WORD_93E944) || word(WORD_93E8C8);
        other = (1 << word(VIEW_FACTION)) & word(WORD_93E8EC);
        base = game_base_at(x, y);
        veh = game_veh_at(x, y);
        active = word(ACTIVE_VEH);
    }
    int32_t mx = px, my = py;
    win_get_mouse_pos(win, &mx, &my);
    win_client_to_screen_2(win, &mx, &my);
    int free = !locked && !other;
    switch (id) {
    case 1:
        if (!free || game_net_lock_veh(game_at(NET_DAEMON), &active, 0, -1, -1, 0)) break;
        {
            uint8_t *r = veh_rec(active);
            r[0x11] = 0x18;
            *(int16_t *)(r + 0x14) = (int16_t)x;
            *(int16_t *)(r + 0x1c) = (int16_t)y;
            *(uint32_t *)(r + 4) &= ~0x10000u;
            game_synch_veh(active);
            game_net_unlock_veh(game_at(NET_DAEMON));
        }
        break;
    case 2:
        console_set_view(0);
        console_cursor(x, y);
        game_map_win_set_center(mw, x, y, 1);
        break;
    case 3:
        if (!free) break;
        game_console_set_move(mw_console(), 0);
        if (active >= 0) break;
        *(int32_t *)game_at(WORD_939294) = 0;
        *(int32_t *)game_at(VIEW_FLAGS) |= 2;
        break;
    case 4: game_map_win_set_center(mw_console(), veh_word(VEH_X, active), veh_word(VEH_Y, active), 1); break;
    case 5: game_base_win_zoom(game_at(BASEWIN), base, 0); break;
    case 6:
        if (veh >= 0 && game_stack_check(veh, 10, word(VIEW_FACTION), -1, -1)) console_activate(x, y, 0);
        break;
    case 7:
        ((console_xy_fn)game_at(STATUS_SET_LOC))(game_at(STATUSWIN), x, y);
        game_status_win_redraw(game_at(STATUSWIN));
        game_info_win_set_state(game_at(INFOWIN), -1, 0);
        break;
    case 8:
        if (!free) break;
        if (!(word(VIEW_FLAGS) & 2)) {
            game_console_set_move(mw_console(), 1);
            if (word(WORD_939288) && word(ACTIVE_VEH) >= 0 && !game_x_pop((char *)game_at(0x686380), 0)) break;
        }
        *(int32_t *)game_at(VIEW_FLAGS) |= 2;
        *(int32_t *)game_at(WORD_939294) = 0;
        *(int32_t *)game_at(WORD_939298) = 0;
        break;
    case 9:
        if (free) ((console_xy_fn)game_at(NAME_LANDMARK))(mw_console(), x, y);
        break;
    case 0xa: game_open_help(); break;
    case 0xb:
        if (free) ((console_xy_fn)game_at(ERASE_LANDMARK))(mw_console(), x, y);
        break;
    case 0x33:
        if (!free) break;
        basewin_open_soft(base);
        game_base_win_production(game_at(BASEWIN), 0, 0);
        break;
    case 0x34:
        if (!free) break;
        basewin_open_soft(base);
        game_base_win_hurry(game_at(BASEWIN));
        break;
    case 0x35:
    case 0x36:
    case 0x37:
    case 0x38:
        if (!free) break;
        basewin_open_soft(base);
        game_base_win_gov_on(game_at(BASEWIN), 0x1000000 << (id - 0x35));
        break;
    case 0x39:
        if (free) ((void(UI_THIS *)(void *, int, int, int))game_at(GO_TO))(mw_console(), base, -1, 0);
        break;
    case 0x65: main_menu_show(3, mx, my); break;
    case 0x66: main_menu_show(9, mx, my); break;
    case 0x67:
        if (free) ((void(UI_THIS *)(void *, int, int, int))game_at(NET_DROP))(game_at(NET_DAEMON), active, x, y);
        break;
    case 0x68:
        if (free) ((void (*)(int, int, int))game_at(ACTION_ARTY))(active, x, y);
        break;
    case 0x69:
        if (free) ((void (*)(int, int, int))game_at(ACTION_PATROL))(active, x, y);
        break;
    case 0x6a:
        if (free) console_veh_xy(BOMBING_RUN, active, x, y);
        break;
    case 0x6e:
        if (free) console_veh(GO_HOME, active);
        break;
    case 0xc7:
        if (free) console_veh(DISBAND, active);
        break;
    case 0xc8:
        if (free) console_veh(DESTROY, active);
        break;
    case 0x29a:
        if (free) game_editor_edit_veh(mw_console(), veh);
        break;
    case 0x29b:
        if (free) console_veh(KILL_VEH, veh);
        break;
    default: break;
    }
    pulldown_dtor(pd);
    return 0;
}

// A left or right click on the map (once the map is ready, 0x90d938): click with the button.
static void UI_THIS mapwin_on_left_click(uint8_t *win, int x, int y) {
    if (word(MAP_READY)) mapwin_click(win - MAPWIN_WIN, x, y, 0);
}
static void UI_THIS mapwin_on_right_click(uint8_t *win, int x, int y) {
    if (word(MAP_READY)) mapwin_click(win - MAPWIN_WIN, x, y, 1);
}

// The right button went down: a destination being shown is ended (the status panel's title put back), the press words
// cleared; with no pick on and the editor's keys, the editor's second mode (2) starts at the press.
static void UI_THIS mapwin_on_right_down(uint8_t *win, int x, int y) {
    uint8_t *mw = win - MAPWIN_WIN;
    if (!word(MAP_READY)) return;
    if (MW(MAPWIN_TRACKS_MOUSE)) ((void(UI_THIS *)(void *, int))game_at(STATUS_TITLE))(game_at(STATUSWIN), 0);
    MW(MAPWIN_PRESS_7C) = 0;
    MW(MAPWIN_TRACKS_MOUSE) = 0;
    MW(MAPWIN_EDIT_MODE) = 0;
    MW(MAPWIN_PRESS_84) = 0;
    MW(MAPWIN_HOVER_X) = -1;
    MW(MAPWIN_PRESS_88) = 0;
    if (word(PICK_TYPE)) return;
    if (!editor_keys()) {
        async_key(VK_CONTROL);
        return;
    }
    MW(MAPWIN_EDIT_MODE) = 2;
    MW(MAPWIN_EDIT_Y) = -1;
    MW(MAPWIN_EDIT_X) = -1;
    take_mouse(mw, x, y);
}

// The left button went down. Any go-to in progress is reset and the press words cleared. Nothing more in a network game's
// wait (0x93a938) or on a spare window. A patrol pick (kind 8) starts following the mouse at once: the box over the map that
// names the destination (0x937118) cleared to colour 9 and shown, and a move sent. With no pick, the editor's keys start
// the editor's first mode (after its undo step); otherwise, unless control is held or the editor's own keys are down, a press
// on a square of the map (any press, when 0x939288 is set and the drawing flag 0x40000 is not) arms the go-to timer: at once
// with shift held outside the editor, else after a second (a third of one when 0x939288 is set). With the drawing flag
// 0x40000 the press must be near one of the viewing faction's bases (kept at +0x1de24).
static void UI_THIS mapwin_on_left_down(uint8_t *win, int px, int py) {
    uint8_t *mw = win - MAPWIN_WIN;
    if (!word(MAP_READY)) return;
    ((void (*)(void))game_at(GO_RESET))();
    MW(MAPWIN_PRESS_7C) = 0;
    MW(MAPWIN_TRACKS_MOUSE) = 0;
    MW(MAPWIN_EDIT_MODE) = 0;
    MW(MAPWIN_HOVER_X) = -1;
    MW(MAPWIN_PRESS_88) = 0;
    MW(MAPWIN_PRESS_84) = 0;
    if (word(WORD_93A938) || MW(MAPWIN_TOGGLE_B)) return;
    int pick = word(PICK_TYPE);
    if (pick) {
        if (pick != 8) return;
        MW(MAPWIN_TRACKS_MOUSE) = 1;
        if (!*game_edit_press) {
            *(int32_t *)game_at(EDIT_PRESS_2) = 0;
            *game_edit_press = (struct game_win *)win_of(mw);
        }
        graphic_win_fill(game_at(TITLE_WIN), 9);
        game_win_show(game_at(TITLE_WIN), 0);
        UI_VCALL(void(UI_THIS *)(void *, int, int), win_of(mw), 0x44, px, py);
        return;
    }
    if (editor_keys()) {
        ((void (*)(void))game_at(EDITOR_UNDO))();
        MW(MAPWIN_EDIT_MODE) = 1;
        MW(MAPWIN_EDIT_Y) = -1;
        MW(MAPWIN_EDIT_X) = -1;
        take_mouse(mw, px, py);
        return;
    }
    if (high_byte(async_key(VK_CONTROL))) return;
    if (((int(UI_THIS *)(void *))game_at(EDITOR_KEYS))(game_at(CONSOLE))) return;
    uint32_t flags = (uint32_t)MW(MAPWIN_FLAGS);
    int x = 0, y = 0;
    if (!word(WORD_939288) || flags & 0x40000) {
        if (mapwin_pixel_to_tile(mw, px, py, &x, &y)) return;
        if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) return;
    }
    if (flags & 0x40000) {
        int base = game_base_find2(x, y, word(VIEW_FACTION));
        MW(MAPWIN_GO_BASE) = base;
        if (base < 0) return;
    }
    *(int32_t *)game_at(GO_WINDOW) = MW(MAPWIN_TOGGLE_B);
    if (high_byte(async_key(VK_SHIFT)) && !(*(uint8_t *)game_at(VIEW_FLAGS) & 0x40)) {
        ((void (*)(int))game_at(GO_TIMER))(3);
        return;
    }
    ((void(UI_THIS *)(void *, void *, int, int, int))game_at(0x616350))(game_at(GO_TIME), game_at(GO_TIMER), 3,
                                                                       word(WORD_939288) ? 333 : 1000, 5);
}


// The square a destination line goes from or to: waypoint i - 1 of the unit, or (i == 0) its own square.
static int line_x(int veh, int i) { return i ? veh_word(VEH_WAYPOINT_X - 2 + 2 * i, veh) : veh_word(VEH_X, veh); }
static int line_y(int veh, int i) { return i ? veh_word(VEH_WAYPOINT_Y - 2 + 2 * i, veh) : veh_word(VEH_Y, veh); }

// The mouse is over square (x, y) while the window follows it: the selected unit's next waypoint (a patrol pick, or a go-to
// of a unit already given waypoints, state bit 0x2000000) or its only one (a go-to) is set to the square, and the
// destination line drawn leg by leg from the unit through its waypoints (and back to it, for a patrol with waypoints),
// each leg kept in the window's line words. With no unit, a line from the base pressed on (+0x1de24) is drawn; the
// original puts the square's ROW in the line's second x and leaves its second y as it was.
static void follow_lines(uint8_t *mw, int x, int y) {
    int veh = word(ACTIVE_VEH);
    if (veh < 0) {
        ((void (*)(int, int))game_at(UPDATE_CURSOR))(0, 1);
        MW(MAPWIN_LINE_PROTO) = 10;
        int base = MW(MAPWIN_GO_BASE);
        MW(MAPWIN_LINE_X) = *(int16_t *)game_at(BASE_X + base * BASE_SIZE);
        MW(MAPWIN_LINE_Y) = *(int16_t *)game_at(BASE_Y + base * BASE_SIZE);
        MW(MAPWIN_LINE_X + 4) = y;
        MW(MAPWIN_LINE_TRIAD) = 2;
        MW(MAPWIN_LINE_PATROL) = 0;
        MW(MAPWIN_LINE_COUNT) = 1;
        mapwin_dest_line(mw, MW(MAPWIN_LINE_X), MW(MAPWIN_LINE_Y), MW(MAPWIN_LINE_X + 4), MW(MAPWIN_LINE_Y + 4), MW(MAPWIN_LINE_PROTO),
                  word(VIEW_FACTION), MW(MAPWIN_LINE_TRIAD), MW(MAPWIN_LINE_PATROL), 3, 5, 1);
        return;
    }
    MW(MAPWIN_LINE_PROTO) = veh_word(VEH_PROTO, veh);
    int patrol = word(PICK_TYPE) == 8;
    MW(MAPWIN_LINE_PATROL) = patrol;
    int n = veh_byte(VEH_WAYPOINTS, veh);
    if (patrol || (word(PICK_TYPE) == 1 && *(uint32_t *)game_at(VEH_STATE + veh * VEH_SIZE) & 0x2000000)) {
        *(int16_t *)game_at(VEH_WAYPOINT_X + 2 * n + veh * VEH_SIZE) = (int16_t)x;
        *(int16_t *)game_at(VEH_WAYPOINT_Y + 2 * veh_byte(VEH_WAYPOINTS, veh) + veh * VEH_SIZE) = (int16_t)y;
    } else if (word(PICK_TYPE) == 1) {
        *(int16_t *)game_at(VEH_WAYPOINT_X + veh * VEH_SIZE) = (int16_t)x;
        *(int16_t *)game_at(VEH_WAYPOINT_Y + veh * VEH_SIZE) = (int16_t)y;
        *(uint8_t *)game_at(VEH_WAYPOINTS + veh * VEH_SIZE) = 0;
    }
    int chassis = *(uint8_t *)game_at(PROTO_CHASSIS + veh_word(VEH_PROTO, veh) * 0x34);
    MW(MAPWIN_LINE_TRIAD) = *(uint8_t *)game_at(CHASSIS_TRIAD + chassis * 0x90);
    for (int i = 0;; i++) {
        int n = veh_byte(VEH_WAYPOINTS, veh);
        if (i >= n + (MW(MAPWIN_LINE_PATROL) && n ? 1 : 0) + 1) break;
        ((void (*)(int, int))game_at(UPDATE_CURSOR))(0, 1);
        int x1 = line_x(veh, i), y1 = line_y(veh, i);
        int j = (i + 1) % (n + 2);
        int x2 = line_x(veh, j), y2 = line_y(veh, j);
        MW(MAPWIN_LINE_X + 4 * i) = x1;
        MW(MAPWIN_LINE_Y + 4 * i) = y1;
        MW(MAPWIN_LINE_X + 4 * i + 4) = x2;
        MW(MAPWIN_LINE_Y + 4 * i + 4) = y2;
        MW(MAPWIN_LINE_COUNT) = i + 1;
        mapwin_dest_line(mw, x1, y1, x2, y2, MW(MAPWIN_LINE_PROTO), word(VIEW_FACTION), MW(MAPWIN_LINE_TRIAD), MW(MAPWIN_LINE_PATROL), 3,
                  5, 1);
    }
}

static void cat_label(int i) { strcat(game_at(STR_BUFFER), game_label(i)); }
static void cat_text_at(uint32_t addr) { strcat(game_at(STR_BUFFER), game_at(addr)); }
static void cat_number(int v) {  // the original's itoa in base 10
    char num[16];
    snprintf(num, sizeof(num), "%d", v);
    strcat(game_at(STR_BUFFER), num);
}

// The text of the box over the map while the window follows the mouse: what is being picked (a patrol, label 410; label 433
// when +0x1dd84 is set; else a go-to, 411), the square's place, and the turns the path takes (label 412) as a whole number
// and a fraction of the move rate. Written in the box's Buffer at the mouse's height below the map's square height, moved
// left by the text's share of the mouse's place across the main window.
static void follow_text(uint8_t *mw, int px, int py, int x, int y) {
    char *buf = game_at(STR_BUFFER);
    buf[0] = 0;
    cat_label(word(PICK_TYPE) == 8 ? 410 : MW(MAPWIN_PRESS_84) ? 433 : 411);
    cat_text_at(TEXT_SEP);
    game_say_loc(buf, x, y, 0, 2, 0);
    cat_text_at(TEXT_AFTER_LOC);
    cat_label(412);
    cat_text_at(TEXT_AFTER_TURNS);
    int moves = word(PATH_MOVES), rate = word(MOVE_RATE);
    cat_number(moves / rate);
    if (moves % rate) {
        cat_text_at(TEXT_SEP);
        cat_number(moves % rate);
        cat_text_at(TEXT_SLASH);
        cat_number(rate);
    }
    struct game_buffer *b = game_at(TITLE_BUFFER);
    buffer_set_text_color(b, 0x9f, 0x41, 1, 1);
    buffer_set_font(b, game_find_font(0xc, 1), 0, 0, 0);
    uint8_t *console = game_at(CONSOLE);
    int span = *(int32_t *)(win_of(console) + 0x4c4);
    int w = buffer_text_width(b, buf);
    buffer_write_l_3(b, buf, px - w * px / span, word(CONSOLE + MAPWIN_TILE_H) + py, (int)strlen(buf));
}

// The mouse moved over the map (not while the map is busy, 0x7f67c4, or a network game waits, or on a spare window). Off
// the map nothing happens. In an editor mode the editor paints the square. With no pick the mouse cursor is put back to the
// arrow. While the window follows the mouse (a go-to or patrol pick armed by a press), the input is let through once and,
// when the mouse is on a new square, the box over the map cleared, the destination lines drawn and the text written; the box
// is then put on screen.
static void UI_THIS mapwin_on_mouse_move(uint8_t *win, int px, int py) {
    uint8_t *mw = win - MAPWIN_WIN;
    if (word(MAP_BUSY) || word(WORD_93A934) || word(WORD_93A938) || !word(MAP_READY) || MW(MAPWIN_TOGGLE_B)) return;
    int x, y;
    if (mapwin_pixel_to_tile(mw, px, py, &x, &y)) return;
    if (y < 0 || y >= *game_map_height || x < 0 || x >= *game_map_width) return;
    int mode = MW(MAPWIN_EDIT_MODE);
    if (mode) {
        ((void(UI_THIS *)(void *, int, int, int))game_at(MAPWIN_EDITOR))(mw, x, y, mode == 2);
        return;
    }
    if (!((int(UI_THIS *)(void *, int, int))game_at(SELECTING))(game_at(CONSOLE), x, y)) {
        if (MW(MAPWIN_CURSOR) || MW(MAPWIN_CURSOR_SHAPE) != IDC_ARROW) {
            ((void(UI_THIS *)(void *, int))game_at(SET_CURSOR_3))(win_of(mw), IDC_ARROW);
            MW(MAPWIN_CURSOR_SHAPE) = IDC_ARROW;
            MW(MAPWIN_CURSOR) = 0;
        }
        return;
    }
    if (MW(MAPWIN_TRACKS_MOUSE)) {
        *(int32_t *)game_at(MAP_BUSY) = 1;
        game_do_all_non_input();
        *(int32_t *)game_at(MAP_BUSY) = 0;
        if (MW(MAPWIN_HOVER_X) != x || MW(MAPWIN_HOVER_Y) != y) {
            graphic_win_fill(game_at(TITLE_WIN), 9);
            MW(MAPWIN_HOVER_X) = x;
            MW(MAPWIN_HOVER_Y) = y;
            follow_lines(mw, x, y);
            follow_text(mw, px, py, x, y);
        }
    }
    graphic_win_soft_update_2(game_at(TITLE_WIN));
}

// ---- The frame's buttons (for a spare window; the Console has hit tests of its own) ------------------------------

// The frame's button strip: 0x5b pixels left of the window's right edge, rows 14 to 31.
static void button_strip(uint8_t *mw, int32_t r[4], int width) {
    uint8_t *win = win_of(mw);
    r[0] = *(int32_t *)(win + 0x154) - *(int32_t *)(win + 0x14c) - 0x5b;
    r[1] = 0xe;
    r[2] = r[0] + width;
    r[3] = 0x1f;
}

// A hit test on the frame: the button strip (0x50 wide) answers 1 (the client area), anything else the Win's own test.
static int UI_THIS mapwin_on_nc_hittest(uint8_t *win, int x, int y) {
    uint8_t *mw = win - MAPWIN_WIN;
    int32_t r[4];
    button_strip(mw, r, 0x50);
    if (in_box_2(x, y, r)) return 1;
    return win_on_nc_hittest((struct game_win *)win_of(mw), x, y);
}

// A press on the frame: a button of the strip (mapwin_frame_button) is told to the window through slot 0xb0.
static void UI_THIS mapwin_on_nc_left_down(uint8_t *win, int x, int y) {
    uint8_t *mw = win - MAPWIN_WIN;
    int32_t r[4];
    button_strip(mw, r, 0x11);
    int id = mapwin_frame_button(x, y, r[0]);
    if (id >= 0) UI_VCALL(void(UI_THIS *)(void *, int), win_of(mw), 0xb0, id);
}

// A button of the window (or Return, -1, and Escape, -2, through the Win's key handling): the info and status panels reset
// first. 0 closes a spare window (off, its cache freed); 1 and 2 zoom in and out (the Console's zoom command, with the
// window's number); 3 flips a spare window's drawing flag 0x40000000 and captions the window with label 256 or 257.
static void UI_THIS mapwin_on_button_clicked(uint8_t *win, int id) {
    uint8_t *mw = win - MAPWIN_WIN;
    ((void(UI_THIS *)(void *))game_at(INFO_RESET))(game_at(INFOWIN));
    ((void(UI_THIS *)(void *))game_at(STATUS_RESET))(game_at(STATUSWIN));
    switch (id) {
    case 0:
        if (!MW(MAPWIN_TOGGLE_B)) break;
        MW(MAPWIN_ON) = 0;
        if (MW(MAPWIN_CACHE)) {
            game_free(*(void **)(mw + MAPWIN_CACHE));
            MW(MAPWIN_CACHE) = 0;
        }
        graphic_win_close((struct game_win *)win_of(mw));
        break;
    case 1:
    case 2:
        ((void(UI_THIS *)(void *, int, int))game_at(PROC_ZOOM_KEY))(game_at(CONSOLE), id == 1 ? 0x203 : 0x204, MW(MAPWIN_TOGGLE_B));
        break;
    case 3:
        if (!MW(MAPWIN_TOGGLE_B)) break;
        MW(MAPWIN_FLAGS) ^= 0x40000000;
        *(char *)game_at(STR_BUFFER) = 0;
        cat_label(MW(MAPWIN_FLAGS) & 0x40000000 ? 0x100 : 0x101);
        win_set_caption((struct game_win *)win_of(mw), game_at(STR_BUFFER));
        break;
    }
}
#undef MW

// ---- Hooks ----------------------------------------------------------------------------------------------------

#define LONE_RET 0xc3, 0x90, 0x90, 0x90, 0x90
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

static const struct hook mapwin_hooks[] = {
    UI_HOOK(0x46a2a0, mapwin_draw_radius, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // push ebp; mov ebp, esp; sub esp, 0x10
    UI_HOOK(0x4216f0, mapwin_in_view_method, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x10),  // push ebp; mov ebp, esp; mov edx, [ebp+16]
    UI_HOOK(0x46ad60, mapwin_draw_cursor, 0xa1, 0xb8, 0x92, 0x93, 0x00),  // mov eax, [player]
    UI_HOOK(0x46ae00, mapwin_draw_cursor_all, 0x55, 0x8b, 0xec, 0x51, 0xa1, 0xb0, 0x92, 0x93, 0x00),  // ...; mov eax, [0x9392b0]
    UI_HOOK(0x462870, mapwin_clear, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8b, 0x7d, 0x08),  // push ebp; mov ebp, esp; push esi; push edi; mov edi, [ebp+8]
    UI_HOOK(0x462f00, mapwin_tile_to_pixel, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x45, 0x08),  // push ebp; mov ebp, esp; push ebx; mov eax, [ebp+8]
    UI_HOOK(0x463040, mapwin_pixel_to_tile, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x18),  // push ebp; mov ebp, esp; sub esp, 0x18
    UI_HOOK(0x46fe70, mapwin_corner_hook, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),  // push ebp; mov ebp, esp; sub esp, 0x1c
    UI_HOOK(0x470420, mapwin_compute_lighting_table, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x18),  // push ebp; mov ebp, esp; sub esp, 0x18
    UI_HOOK(0x470550, mapwin_get_brighting, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // push ebp; mov ebp, esp; sub esp, 0x10
    UI_HOOK(0x470790, mapwin_get_point_light, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // push ebp; mov ebp, esp; sub esp, 8
    UI_HOOK(0x468cd0, mapwin_compute_clip, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x20),  // push ebp; mov ebp, esp; sub esp, 0x20
    UI_HOOK(0x462980, mapwin_calculate_dimensions, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xc9),  // push ebx; push esi; mov esi, ecx; push edi; xor ecx, ecx
    UI_HOOK(0x462960, mapwin_is_console, 0x33, 0xc0, 0x81, 0xf9, 0xb0, 0x56, 0x91, 0x00),  // xor eax, eax; cmp ecx, the Console
    UI_HOOK(0x462970, mapwin_unk2, 0x33, 0xc0, 0xc3, 0x90, 0x90),                         // xor eax, eax; ret
    UI_HOOK(0x467960, mapwin_nothing, LONE_RET),
    UI_HOOK(0x46b1d0, mapwin_on_redraw, 0x8b, 0x81, 0x98, 0xe5, 0xfd, 0xff),  // mov eax, [ecx-0x21a68]
    UI_HOOK(0x46ebd0, mapwin_nothing_2, RET8),                                // on_left_double_click
    UI_HOOK(0x46eff0, mapwin_nothing_2, RET8),                                // on_left_up
    UI_HOOK(0x46fa00, mapwin_on_resize, 0xf7, 0x81, 0x04, 0xc3, 0xff, 0xff, 0x00, 0x00, 0x00, 0x80),  // test [ecx-0x3cfc], ...
    UI_HOOK(0x46fb10, mapwin_main_caption, 0x68, 0xa0, 0x86, 0x9b, 0x00),     // push the string buffer
    UI_HOOK(0x46fb80, mapwin_nothing, LONE_RET),                              // do_image_buttons
    UI_HOOK(0x46aef0, mapwin_draw_radius_all, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x10),  // push ebp; mov ebp, esp; push ebx; mov ebx, [ebp+16]
    UI_HOOK(0x46af40, mapwin_draw_tile_all, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),    // ...; mov ebx, [ebp+12]
    UI_HOOK(0x46b140, mapwin_draw_tiles_all, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),
    UI_HOOK(0x46af90, mapwin_draw_tile_fixup, 0x55, 0x8b, 0xec, 0xa0, 0x94, 0x64, 0x9a, 0x00),  // ...; mov al, [0x9a6494]
    UI_HOOK(0x46b040, mapwin_draw_tile_fixup_2, 0x55, 0x8b, 0xec, 0xa0, 0x94, 0x64, 0x9a, 0x00),
    UI_HOOK(0x46b190, mapwin_draw_map_all, 0x55, 0x8b, 0xec, 0x56, 0x57),                   // ...; push esi; push edi
    UI_HOOK(0x46a4a0, mapwin_draw_tile, 0x55, 0x8b, 0xec, 0x8b, 0x91, 0xa8, 0xdd, 0x01, 0x00),  // ...; mov edx, [ecx+0x1dda8]
    UI_HOOK(0x46b1f0, mapwin_set_center, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x8b, 0xf1),  // ...; push ecx, ebx, esi; mov esi, ecx
    UI_HOOK(0x46b310, mapwin_focus, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),                  // ...; sub esp, 0x14
    UI_HOOK(0x466ca0, mapwin_draw_vehicles, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),          // ...; sub esp, 0x14
    UI_HOOK(0x467190, mapwin_draw_bases, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x57),       // ...; push ecx, ebx, esi, edi
    UI_HOOK(0x468f90, mapwin_draw_vehicles_2, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x38),        // ...; sub esp, 0x38
    UI_HOOK(0x469720, mapwin_draw_legend, 0x55, 0x8b, 0xec, 0x6a, 0xff),                   // ...; push -1 (then the handler)
    UI_HOOK(0x469b40, mapwin_gen_bases_only, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),         // ...; sub esp, 0x14
    UI_HOOK(0x469ca0, mapwin_gen_map, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x38),                // ...; sub esp, 0x38
    UI_HOOK(0x46a550, mapwin_draw_map, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),               // ...; sub esp, 0x60
    UI_HOOK(0x4688e0, mapwin_gen_overlays, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x7c),           // ...; sub esp, 0x7c
    UI_HOOK(0x4698d0, mapwin_draw_wars, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),             // ...; sub esp, 0x1c
    UI_HOOK(0x467de0, mapwin_draw_base_names, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x28, 0x01, 0x00, 0x00),  // ...; sub esp, 0x128
    UI_HOOK(0x469190, mapwin_gen_radius, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x3c),             // ...; sub esp, 0x3c
    UI_HOOK(0x4632d0, mapwin_terrain_poly, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x28, 0x59, 0x65, 0x00),  // ...; push -1; push the handler
    UI_HOOK(0x4672c0, mapwin_direct_dest_line, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),          // ...; sub esp, 0x10
    UI_HOOK(0x467430, mapwin_dest_line, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x20),                 // ...; sub esp, 0x20
    UI_HOOK(0x467970, mapwin_draw_base_dest, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x20),            // ...; sub esp, 0x20
    UI_HOOK(0x46fb90, mapwin_clear_alt, 0x55, 0x8b, 0xec, 0x8b, 0x41, 0x04),                 // ...; mov eax, [ecx+4]
    UI_HOOK(0x46fd90, mapwin_clear_terrain, 0x8b, 0x41, 0x04, 0x53, 0x56, 0x57),             // mov eax, [ecx+4]; push ebx, esi, edi
    UI_HOOK(0x46fe00, mapwin_get_relative_alt, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),          // ...; mov eax, [ebp+12]
    UI_HOOK(0x46d5d0, mapwin_click, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),       // ...; mov eax, fs:[0]
    UI_HOOK(0x46c0d0, mapwin_right_menu, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x4f, 0x59, 0x65, 0x00),  // ...; push -1; push the handler
    UI_HOOK(0x46eba0, mapwin_on_left_click, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),   // ...; mov eax, [0x90d938]
    UI_HOOK(0x46ebe0, mapwin_on_right_click, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    UI_HOOK(0x46ec10, mapwin_on_right_down, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    UI_HOOK(0x46ed30, mapwin_on_left_down, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),                 // ...; sub esp, 8
    UI_HOOK(0x46f000, mapwin_on_mouse_move, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x68),               // ...; sub esp, 0x68
    UI_HOOK(0x46f660, mapwin_on_nc_hittest, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),               // ...; sub esp, 0x10
    UI_HOOK(0x46f700, mapwin_on_nc_left_down, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    UI_HOOK(0x46f8c0, mapwin_on_button_clicked, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),            // ...; push esi; mov esi, ecx
    UI_HOOK(0x470920, mapwin_init, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0x57),                     // ...; push esi; mov esi, ecx; push edi
    UI_HOOK(0x470a90, mapwin_init_2, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x60),                        // ...; sub esp, 0x60
    UI_HOOK(0x470ed0, mapwin_init_dummy, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),                   // push esi; mov esi, ecx; push edi; xor edi, edi
    UI_HOOK(0x470f70, mapwin_close, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x04),                        // push esi; mov esi, ecx; mov eax, [esi+4]
    UI_HOOK_CALL(0x471030, mapwin_system_init, 0x55, 0x8b, 0xec, 0xe8, 0xe8, 0xf3, 0xff, 0xff),  // ...; call the lighting table
    UI_HOOK(0x4710e0, mapwin_system_shutdown, 0x56, 0x57, 0xbf, 0x3c, 0x3c, 0x7d, 0x00),         // push esi; push edi; mov edi, the windows
    UI_HOOK(0x4711a0, mapwin_terrain_fixup, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),           // ...; push esi; mov esi, [ebp+8]
    UI_HOOK(0x471240, mapwin_terrain_fixup_all, 0x56, 0xbe, 0x3c, 0x3c, 0x7d, 0x00),            // push esi; mov esi, the windows
};


struct hook_module mapwin_module = {"mapwin", mapwin_hooks, UI_HOOK_COUNT(mapwin_hooks), NULL, NULL, -1};
