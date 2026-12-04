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
// STATUS (M3a, begun). Hooked, with the plant that changed a snap: draw_radius (0x46a2a0; the screen copy left out:
// input.scene's snaps from "note-tab" on) and the cdecl draw_cursor (0x46ae00; no cursor drawn again in the map windows:
// "map-dblclick" and later). The cursor frame that draw_radius draws over the cursor square (the Texture call at the
// game words 0x939288..0x9392b0) was planted out with no snap changing, in input.scene and in a scene in the view mode
// (key v): the branch is written from the disassembly but no scene has shown it yet. Written but NOT hooked: the method
// draw_cursor (0x46ad60); leaving it out changed no snap of either scene. The rest of M3a (the wrappers draw_tile,
// draw_tiles, draw_radius, draw_map and the draw_tile_fixups are quiet.c hooks in shadow mode and need sharing first;
// draw_tile 0x46a4a0, reached only from battles; draw_radius_2, unreferenced; gen_radius and the drawing helpers) is not
// started.
// Differences from OpenSMACX/Thinker: none of these bodies is in either; the names are theirs where they have one.
#include "mapwin.h"

#include <stdint.h>

#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/hooks.h"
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
    GAME_OPTIONS = 0x9a6494, VIEW_FLAGS = 0x9a64c0, VIEW_FACTION = 0x939284, GEN_RADIUS = 0x469190, WORD_93F660 = 0x93f660,
    WORD_93A938 = 0x93a938, WORD_939288 = 0x939288, WORD_9392A8 = 0x9392a8, WORD_9392B0 = 0x9392b0, WORD_939294 = 0x939294,
    CURSOR_SMALL = 0x75b858, CURSOR_BIG = 0x787fb8, CURSOR_POINTS = 0x7d3be8, MAP_WINS = 0x7d3c3c, TUTWIN = 0x8c6e68,
    LIGHTING = 0x7f6688, LIGHT_1 = 0x685a24, LIGHT_2 = 0x685b60, LIGHT_200 = 0x7f6750,
};
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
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

static int mapwin_corner(uint8_t *mw, int x, int y, int corner);

// ---- Geometry -------------------------------------------------------------------------------------------------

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
    ((void(UI_THIS *)(void *, int, int, int, int, int))game_at(GEN_RADIUS))(mw, x, y, radius, faction, flag < 0);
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
};

// Written but not hooked (kept compiled).
void *mapwin_unhooked[] = {(void *)mapwin_on_redraw, (void *)mapwin_main_caption, (void *)mapwin_draw_cursor};

struct hook_module mapwin_module = {"mapwin", mapwin_hooks, UI_HOOK_COUNT(mapwin_hooks), NULL, NULL, -1};
