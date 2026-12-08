// The map window class, the game's MapWin (phase M1: the life cycle's small parts, the virtual-table entries and the tiny
// helpers; phase M2: the view's geometry, the squares' corner heights and the lighting). A MapWin is the base of the main screen's Console (0x9156b0, which is also game_map_wins[0]), of the seven spare map
// windows (game_map_wins[1..7], 0x22480 bytes each on the heap), of PlanWin, of the map inside BaseWin (0x6c5c9c) and of a static
// dummy (0x7d4060). Its GraphicWin is a virtual base at +0x21a6c, so the functions reached through the Win part's virtual table get
// that part as `this` and step back to the object's start; the methods the game calls by name get the object's start.
//
// Rebuilt from the original (see "Rebuilding a screen" in CLAUDE.md); CHIRON_SKIP=mapwin gives every function here back.
// STATUS (M1). Hooked, with the plant that changed a snap: clear (0x462870; the view centred four rows lower changed the "back"
// snap of tests/scenes/planwin.scene, where PlanWin_init clears the plan window, at the main panel's right).
// Written but NOT hooked: on_redraw (0x46b1d0) and main_caption (0x46fb10). Planted wrong values (the map not drawn again; the
// caption one character short) changed no snap of tests/scenes/first_turn.scene or basewin_hurry.scene (which path draws the
// main map there and where the caption shows, if at all, is not yet known). They stay with the original.
// Hooked by their bytes, as tiny helpers that no plant can show: is_console (0x462960, the object compared with the Console's
// address), unk2 (0x462970, returns 0), the empty handlers on_left_double_click (0x46ebd0) and on_left_up (0x46eff0), both
// `ret 8`, do_image_buttons (0x46fb80) and 0x467960, each a lone `ret`, and on_resize (0x46fa00), which calls only
// do_image_buttons.
// Not hooked (still the original's): on_sys_close and on_lose_mouse_capture (no scene resizes, closes or loses the
// capture of a map window), the rest of the life cycle (ctor 0x4626e0, dtor, init, init_2, init_dummy, close, the system set-up and
// shut-down, terrain_fixup: run before a scene's first step or after its last, so no plant can show), clear_terrain and
// clear_alt (quiet.c holds them in shadow mode), get_relative_alt, and the virtual-table thunks at 0x421820..0x421950 (they only
// step `this` back by the word before it, which is 0, and jump; they stay as the original's bytes).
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
// Written but NOT hooked (no plant changed a snap of these scenes): the cdecl draw_tile (0x46af40), draw_tiles (0x46b140),
// draw_tile_fixup (0x46af90) and draw_tile_fixup_2 (0x46b040) (a scout's move, the turn's end and the other factions' moves
// draw through the cdecl draw_radius here; the fixups are the battle's), the method draw_tile (0x46a4a0, called only by the
// battle animation) and the method draw_cursor (0x46ad60; leaving it out changed no snap of input.scene or a scene in the view
// mode). The cursor frame that draw_radius draws over the cursor square (the Texture call at the game words
// 0x939288..0x9392b0) was planted out with no snap changing: written from the disassembly but not yet shown.
// Still the original's: draw_base_names (0x467de0, M3b), the destination lines
// (M3b), gen_terrain_poly (M5), draw_radius_2 (unreferenced).
// In shadow mode quiet.c keeps its hooks on the cdecl wrappers, set_center and focus: hooks_apply puts them in front of the
// functions here, so drawing stays idle (and the centring held) inside a check as it did for the original's.
// Differences from OpenSMACX/Thinker: none of these bodies is in either; the names are theirs where they have one.
#include "mapwin.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/hooks.h"
#include "../engine/menu.h"
#include "../engine/text.h"
#include "../engine/texture.h"
#include "../engine/win.h"
#include "tutwin.h"
#include "ui.h"

enum {
    MAPWIN_ON = 0x1dd74, MAPWIN_TOGGLE_B = 0x1dd78, MAPWIN_ZOOM = 0x1dd98, MAPWIN_CENTER_X = 0x1dd9c, MAPWIN_CENTER_Y = 0x1dda0,
    MAPWIN_CURSOR = 0x1ef4c, MAPWIN_CURSOR_SHAPE = 0x1ef50, SCREEN_WIDTH = 0x939e5c, PLAYER = 0x9392b8, START_X = 0x9392c0,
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

// Whether square (x, y) is in the window's view at least `margin` squares in from its edges (0x4216f0, with the column taken
// across the map's edge when it wraps). With a margin, a land square on the map above the shore must also be lifted no
// higher than the top's margin allows (its row less its height, plus 3).
static int in_view_margin(uint8_t *mw, int x, int y, int margin) {
    int top = *(int32_t *)(mw + MAPWIN_TILE_TOP), left = *(int32_t *)(mw + MAPWIN_TILE_LEFT);
    if (margin && y >= 0 && y < *game_map_height && x >= 0 && x < *game_map_width) {
        int height = *(uint8_t *)((uint8_t *)*game_map + (y * *game_map_half_width + (x >> 1)) * 44);
        if ((height & 0xe0) > 0x60 && y - (height >> 5) + 3 < top + margin) return 0;
    }
    if (y < top + margin) return 0;
    if (y >= top + *(int32_t *)(mw + MAPWIN_ROWS_A) + *(int32_t *)(mw + MAPWIN_ROWS_B) - margin) return 0;
    int cols = *(int32_t *)(mw + MAPWIN_COLS_A) + *(int32_t *)(mw + MAPWIN_COLS_B), xx = x;
    if (!(*game_map_flat & 1)) {
        if (x < left + margin) xx = *game_map_width + x;
        if (xx >= left + cols - margin) xx -= *game_map_width;
    }
    return xx >= left + margin && xx < left + cols - margin;
}

static int in_view(uint8_t *mw, int x, int y) { return in_view_margin(mw, x, y, 0); }

// Where square (x, y) lies on the window: its column counted from the view's left (across the map's edge when the map wraps,
// the nearer way round for a square outside the view), the height of the ground there (the mean of the four corners' offsets,
// halved twice with the sign kept) taken off its row's place.
static void UI_THIS mapwin_tile_to_pixel(uint8_t *mw, int x, int y, int *px, int *py) {
    struct mapwin_view v = {
        .left = *(int32_t *)(mw + MAPWIN_TILE_LEFT), .top = *(int32_t *)(mw + MAPWIN_TILE_TOP),
        .cols = *(int32_t *)(mw + MAPWIN_COLS_A) + *(int32_t *)(mw + MAPWIN_COLS_B),
        .rows = *(int32_t *)(mw + MAPWIN_ROWS_A) + *(int32_t *)(mw + MAPWIN_ROWS_B),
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
    int win_w = *(int32_t *)(win + 0x4c4), win_h = -*(int32_t *)(win + 0x4c8);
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

// The ground of square (x, y) drawn into the window's Buffer at its place on the window (gen_terrain_poly, still the
// original's).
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
    for (int r = 0; r < *(int32_t *)(mw + MAPWIN_ROWS_A) + *(int32_t *)(mw + MAPWIN_ROWS_B) + 1; r++) {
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
    for (int r = 0; r < *(int32_t *)(mw + MAPWIN_ROWS_A) + *(int32_t *)(mw + MAPWIN_ROWS_B) + 1; r++) {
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
    int rows = *(int32_t *)(mw + MAPWIN_ROWS_B) + *(int32_t *)(mw + MAPWIN_ROWS_A);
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
    if (cy < top || cy >= top + *(int32_t *)(mw + MAPWIN_ROWS_A) + *(int32_t *)(mw + MAPWIN_ROWS_B)) return 0;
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

// The main screen's caption set to the text in the game's string buffer.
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

// ---- Hooks ----------------------------------------------------------------------------------------------------

#define LONE_RET 0xc3, 0x90, 0x90, 0x90, 0x90
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

static const struct hook mapwin_hooks[] = {
    UI_HOOK(0x46a2a0, mapwin_draw_radius, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // push ebp; mov ebp, esp; sub esp, 0x10
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46ad60, mapwin_draw_cursor, 0xa1, 0xb8, 0x92, 0x93, 0x00),  // mov eax, [player]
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
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46b1d0, mapwin_on_redraw, 0x8b, 0x81, 0x98, 0xe5, 0xfd, 0xff),  // mov eax, [ecx-0x21a68]
    UI_HOOK(0x46ebd0, mapwin_nothing_2, RET8),                                // on_left_double_click
    UI_HOOK(0x46eff0, mapwin_nothing_2, RET8),                                // on_left_up
    UI_HOOK(0x46fa00, mapwin_on_resize, 0xf7, 0x81, 0x04, 0xc3, 0xff, 0xff, 0x00, 0x00, 0x00, 0x80),  // test [ecx-0x3cfc], ...
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46fb10, mapwin_main_caption, 0x68, 0xa0, 0x86, 0x9b, 0x00),     // push the string buffer
    UI_HOOK(0x46fb80, mapwin_nothing, LONE_RET),                              // do_image_buttons
    UI_HOOK(0x46aef0, mapwin_draw_radius_all, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x10),  // push ebp; mov ebp, esp; push ebx; mov ebx, [ebp+16]
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46af40, mapwin_draw_tile_all, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),    // ...; mov ebx, [ebp+12]
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46b140, mapwin_draw_tiles_all, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46af90, mapwin_draw_tile_fixup, 0x55, 0x8b, 0xec, 0xa0, 0x94, 0x64, 0x9a, 0x00),  // ...; mov al, [0x9a6494]
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46b040, mapwin_draw_tile_fixup_2, 0x55, 0x8b, 0xec, 0xa0, 0x94, 0x64, 0x9a, 0x00),
    UI_HOOK(0x46b190, mapwin_draw_map_all, 0x55, 0x8b, 0xec, 0x56, 0x57),                   // ...; push esi; push edi
    // NOT HOOKED (no plant showed, see the header): UI_HOOK(0x46a4a0, mapwin_draw_tile, 0x55, 0x8b, 0xec, 0x8b, 0x91, 0xa8, 0xdd, 0x01, 0x00),  // ...; mov edx, [ecx+0x1dda8]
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
    UI_HOOK(0x469190, mapwin_gen_radius, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x3c),             // ...; sub esp, 0x3c
};

// Written but not hooked (kept compiled).
void *mapwin_unhooked[] = {(void *)mapwin_on_redraw,         (void *)mapwin_main_caption,      (void *)mapwin_draw_cursor,
                           (void *)mapwin_draw_tile_all,     (void *)mapwin_draw_tiles_all,    (void *)mapwin_draw_tile_fixup,
                           (void *)mapwin_draw_tile_fixup_2, (void *)mapwin_draw_tile};

struct hook_module mapwin_module = {"mapwin", mapwin_hooks, UI_HOOK_COUNT(mapwin_hooks), NULL, NULL, -1};
