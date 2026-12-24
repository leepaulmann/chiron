// The map's animations of units: veh_scoot (0x55a150), a unit sliding from its square to the next, and boom (0x504aa0), an
// explosion on a square. Reimplemented from terranx.exe 2.0's disassembly (0x504aa0..0x505d1a and 0x55a150..0x55af10).
//
// veh_scoot(veh, x, y, dir, flags): the unit at (x, y) shown moving towards the square in direction `dir` (a direction of 8 or
// more is taken modulo 8 and leaves the moving unit's square at the start one when done). It marks the unit as the one drawn
// away from its square (0x68e564..0x68e56c), plays the "scoot" sound, redraws both squares in every map window and, in each
// window that shows either square, keeps a copy of the map under the pair of squares (widened by a quarter each way) in a
// Buffer of its own. Then the unit turns on its square (vehdraw_turn, a frame of it drawn with veh_draw's 0x10 flag at every
// step, half the step time apart) and, unless flags has bit 1 (an attacker's lunge, which only turns), slides over the steps
// the FastUnitAnim setting gives (vehdraw_view's camera, veh_draw's 0x20 flag, its position a float vector stepped from one
// square's corner towards the other's), the copied map put back over the frame after each draw. Last it draws the unit on
// the new square in each window and flushes input. With flags bit 0x4000 it only redraws the squares and sets the unit's
// facing. In a network game a move of another faction's unit closes the world window first, the steps are 4 and the
// player's own units move without a pause.
//
// boom(x, y, flags): an explosion on (x, y) in every map window that shows it. Flags 1: a unit destroyed in combat (the
// sprites of the weapon's explosion, 0x7a9b30, with the weapon's sound and colours; the attacker's unit, 0x689f28, and the
// defender's, 0x689f2c, swapped unless the battle was psionic or flags has 8), 2 the map redrawn under it half way, 0x10..0x40
// the planet buster's flic (buster.flc, loaded by the 0x20 call, which only copies the map, as the 0x40 call does after the
// map is redrawn; 0x11 plays it, 0x12 plays it again and closes it), 0x80 and 0x100 rows of the other explosion sprites
// (0x7ab460). Each frame is drawn over the map, copied to the window, held 25 or 50 milliseconds (less with Shift down or
// the fast-battle preference), and the map under it put back. Its Buffers (two sets of eight and the flic's) and the flic
// player are static objects of the original's (0x90f7e0, 0x912428, 0x915068, 0x90ea68), set up on the first call behind
// its guard byte (0x90f7d8) with the original's atexit handlers.
//
// Both animate over time and draw, allocating Buffers, so neither has a shadow check: the same code runs in on and shadow
// mode, and in a shadow-mode check the call is held (as quiet.c held the originals) and made once the check is over, or
// dropped for an attacker's lunge while combat.c sets quiet_drop_scoot. They are compared by tests/scenes/vehanim.scene,
// whose `flips_when` steps hash every frame they copy to the window.
//
// Where the original differs from what one might expect, kept here: each window's rectangle for a move is first worked out
// from the two squares' pixels and then replaced by the union of the map's own clip rectangles of the squares; the move's
// last position step is taken back once the move is drawn (on the stack only); a flic explosion's frame advances once per
// window drawn, and its Buffer clip is set to the first window's rectangle whether or not that window showed it; a weapon's
// explosion sound is chosen from the victim's weapon, but a psionic attacker's sound is added after it; a network game draws
// only the first window that shows the square and skips every other frame of a unit's explosion.
// Things that cannot be seen and differ: the original leaves a move's per-window flag unset for a missing map window (every
// window is there) and reads an uninitialised slot for a planet buster of reactor 0 (there is none); here they are 0.
#include "vehanim.h"

#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "bufdraw.h"
#include "buffer.h"
#include "bufobj.h"
#include "game.h"
#include "hooks.h"
#include "sprite.h"
#include "vehdraw.h"
#include "win.h"

enum {
    // The map window (MapWin) fields read here.
    MW_ON = 0x1dd74, MW_ZOOM = 0x1dd98, MW_TILE_LEFT = 0x1dda4, MW_TILE_TOP = 0x1dda8, MW_TILE_W = 0x1ddb4,
    MW_TILE_H = 0x1ddb8, MW_STEP_Y = 0x1ddc0, MW_COLS_A = 0x1ddcc, MW_ROWS_A = 0x1ddd0, MW_COLS_B = 0x1ddd4,
    MW_ROWS_B = 0x1ddd8,
    ZOOM_NUM = 0x691e6c, ZOOM_DEN = 0x691e70,    // the map's zoom as a fraction (num 0: by the window's zoom)
    OFFSET_X = 0x66ef50, OFFSET_Y = 0x66ef74,    // the squares around a square, by direction
    MOVING_X = 0x68e564, MOVING_Y = 0x68e568, MOVING_VEH = 0x68e56c,  // the unit drawn away from its square (x -1: none)
    FAST_ANIM = 0x94581c,                        // the FastUnitAnim setting (-1 SmoothUnitAnim, 0, or above)
    SCOOT_WAVE = 0x749c18,                       // the "scoot" sound
    WORLD_WIN = 0x8e9f60, WORLD_CLOSED = 0x90d930,
    STEP_ONE = 0x66aa34,                         // float: 1, over the steps
    IMPORT_INTERSECT_RECT = 0x669338,
    FN_DRAW_TILE_ALL = 0x46af40,                 // a square drawn again in every map window (cdecl x, y, 0)
    FN_COMPUTE_CLIP = 0x468cd0,                  // MapWin's clip rectangle of a square (x, y, radius, rect)
    FN_DRAW_TILE = 0x46a4a0,                     // MapWin's own redraw of a square (x, y, 0)
    FN_CURSOR_REFRESH = 0x5fca30, FN_FLUSH_INPUT = 0x5fd120,
    BUFFER_SIZE = 0x588,
    // boom's static objects and state.
    BOOM_GUARD = 0x90f7d8, BOOM_BEFORE = 0x912428, BOOM_AFTER = 0x90f7e0, BOOM_FLIC = 0x90ea68, BOOM_FLIC_BUF = 0x915068,
    BOOM_AT_BEFORE = 0x505d60, BOOM_AT_AFTER = 0x505d40, BOOM_AT_FLIC = 0x505d30, BOOM_AT_FLIC_BUF = 0x505d20,
    BOOM_FLIC_NAME = 0x68a084, BOOM_FLIC_A = 0x90f014, BOOM_FLIC_B = 0x90f018, BOOM_FLIC_FRAMES = 0x90f482,
    PB_REACTOR = 0x90f7d4,       // the planet buster's reactor, its reach
    BOOMING = 0x915620,          // set while an explosion's frames run
    DRAWN_VEH = 0x689f30,        // the unit the map draws over a stack for the redraw under an explosion (-1 none)
    WEAPON_FRAMES = 0x66eb40, WEAPON_TINT = 0x66eba8,  // per weapon: its explosion's sprite row and colour table
    UNIT_BOOM = 0x7a9b30, OTHER_BOOM = 0x7ab460,       // the explosion sprites, rows of 16
    UNIT_BOOM_W = 0x7a9b48, UNIT_BOOM_H = 0x7a9b4c, OTHER_BOOM_W = 0x7ab478, OTHER_BOOM_H = 0x7ab47c,
    REMAP = 0x6f1b7c, REMAP_SIZE = 0x1000,             // colour tables
    WEAPON_PSI = 0xf, CHASSIS_MISSILE = 8,
    SND_MISSILE = 0x52, SND_BIG = 0x3d, SND_PSI = 0x5a, SND_HIT = 0x3e,
};

static int32_t gword(uint32_t addr) { return *(int32_t *)game_at(addr); }
static int32_t *g32(uint32_t addr) { return (int32_t *)game_at(addr); }
static int32_t mword(const uint8_t *mw, int off) { return *(const int32_t *)(mw + off); }
// The Win part of a window object (through its virtual base), and its Buffer.
static struct game_win *win_of(uint8_t *w) { return (struct game_win *)(w + *(int32_t *)(*(uint8_t **)w + 4)); }
static struct game_buffer *buffer_of(uint8_t *w) { return w ? (struct game_buffer *)((uint8_t *)win_of(w) + 0x444) : NULL; }
static struct game_buffer *static_buffer(uint32_t base, int i) { return game_at(base + (uint32_t)i * BUFFER_SIZE); }
static int weapon_of(int veh) { return game_protos[game_vehs[veh].proto].weapon; }
static void cursor_refresh(void) { ((void (*)(void))game_at(FN_CURSOR_REFRESH))(); }
static void draw_tile_all(int x, int y) { ((void (*)(int, int, int))game_at(FN_DRAW_TILE_ALL))(x, y, 0); }
static void compute_clip(uint8_t *mw, int x, int y, int32_t *r) {
    ((int(__attribute__((thiscall)) *)(void *, int, int, int, int32_t *))game_at(FN_COMPUTE_CLIP))(mw, x, y, 0, r);
}
static int intersect_rect(int32_t *out, const int32_t *a, const int32_t *b) {
    return (*(int(__attribute__((stdcall)) **)(int32_t *, const int32_t *, const int32_t *))game_at(IMPORT_INTERSECT_RECT))(
        out, a, b);
}
static void union_rect(int32_t *out, const int32_t *a, const int32_t *b) { game_union_rect((int *)out, (const int *)a, (const int *)b); }
static const uint8_t *remap(int k) { return game_at(REMAP + (uint32_t)k * REMAP_SIZE); }

// Whether map window mw shows square (x, y): its rows from the top row, its columns from the left column (x taken round the
// map unless it is flat).
static int in_view(const uint8_t *mw, int x, int y) {
    int top = mword(mw, MW_TILE_TOP), left = mword(mw, MW_TILE_LEFT);
    if (y < top || y >= mword(mw, MW_ROWS_B) + mword(mw, MW_ROWS_A) + top) return 0;
    int right = mword(mw, MW_COLS_B) + mword(mw, MW_COLS_A) + left;
    if (!(*game_map_flat & 1)) {
        if (x < left) x += *game_map_width;
        if (x >= right) x -= *game_map_width;
    }
    return x >= left && x < right;
}

// ---- The pure parts ---------------------------------------------------------------------------------------

void vehanim_scoot_pace(int net, int own, int triad, int fast, int *delay, int *steps) {
    int d = net ? 10 : 16;
    if (triad == 1) d = d * 2 / 3;
    if (triad == 2) d = d / 3;
    int s = fast < 0 ? 9 : fast ? 3 : 6;
    if (net) {
        if (own) d = 0;
        s = 4;
    }
    *delay = d, *steps = s;
}

int vehanim_turn_speed(int fast) { return fast < 0 ? 0x19 : fast ? 8 : 0x10; }

void boom_flic_rect(int px, int py, int n, int d, int zoom, int num, int den, int32_t r[4]) {
    int w = n * 300 / d, h = n * 248 / d;
    int left = px - vehdraw_zoom_scale(w, zoom, num, den) / 2;
    int top = py - vehdraw_zoom_scale(h, zoom, num, den) + vehdraw_zoom_scale(n * 60 / d, zoom, num, den);
    r[0] = left, r[1] = top;
    r[2] = left + vehdraw_zoom_scale(w, zoom, num, den), r[3] = top + vehdraw_zoom_scale(h, zoom, num, den);
}

void boom_sprite_rect(int px, int py, int w, int h, int zoom, int num, int den, int32_t r[4]) {
    int left = px - vehdraw_zoom_scale(w / 2, zoom, num, den);
    int top = py - vehdraw_zoom_scale(h, zoom, num, den);
    r[0] = left, r[1] = top;
    r[2] = left + vehdraw_zoom_scale(w, zoom, num, den), r[3] = top + vehdraw_zoom_scale(h, zoom, num, den);
}

int boom_frame_wait(int flags, int shift, int fast_pref, int net) {
    int fast = shift || (fast_pref && !(flags & 0x12)) || net;
    if (fast || net) return 0;
    return flags & 0x12 ? 50 : 25;
}

int boom_kind(int flags, int reactor) { return flags & 0x100 ? 3 : flags & 0x80 ? 2 : reactor >= 2; }

// ---- veh_scoot ------------------------------------------------------------------------------------------

typedef struct {
    float x, y, z;
} vec3;

void veh_scoot(int veh, int x, int y, int dir, int flags) {
    struct game_buffer under[8];  // the map under each window's pair of squares
    for (int i = 0; i < 8; i++) buffer_ctor(&under[i]);
    vec3 pos[8], step[8];
    memset(pos, 0, sizeof pos), memset(step, 0, sizeof step);
    int shown[8] = {0}, fx[8], fy[8], tx_px[8], ty_px[8], qx[8], qy[8];
    int32_t rect[8][4];
    int keep = 0;  // a direction of 8 or more: the moving square stays the start one

    *g32(MOVING_Y) = y, *g32(MOVING_X) = x, *g32(MOVING_VEH) = veh;
    if (dir >= 8) {
        dir %= 8;
        keep = 1;
    }
    game_wave_play(game_at(SCOOT_WAVE));
    int tx = x + gword(OFFSET_X + (uint32_t)dir * 4);
    if (!(*game_map_flat & 1)) {
        if (tx < 0) tx += *game_map_width;
        else if (tx >= *game_map_width) tx -= *game_map_width;
    }
    int ty = y + gword(OFFSET_Y + (uint32_t)dir * 4);
    struct veh *vp = &game_vehs[veh];

    if (flags & 0x4000) {
        draw_tile_all(x, y);
        draw_tile_all(tx, ty);
        for (int i = 0; i < 8; i++) {
            uint8_t *mw = game_map_wins[i];
            if (!mw) continue;
            shown[i] = 0;
            if (i && !mword(mw, MW_ON)) continue;
            if (!in_view(mw, x, y) && !in_view(mw, tx, ty)) continue;
            shown[i] = 1;
            game_map_win_tile_to_pixel(mw, x, y, &fx[i], &fy[i]);
            game_map_win_tile_to_pixel(mw, tx, ty, &tx_px[i], &ty_px[i]);
            fy[i] -= mword(mw, MW_STEP_Y), ty_px[i] -= mword(mw, MW_STEP_Y);
            int tw = mword(mw, MW_TILE_W), th = mword(mw, MW_TILE_H) + mword(mw, MW_STEP_Y);
            int32_t from[4] = {fx[i], fy[i], fx[i] + tw, fy[i] + th}, a[4], b[4];
            rect[i][0] = fx[i] < tx_px[i] ? fx[i] : tx_px[i];
            rect[i][1] = fy[i] < ty_px[i] ? fy[i] : ty_px[i];
            rect[i][2] = (fx[i] > tx_px[i] ? fx[i] : tx_px[i]) + tw;
            rect[i][3] = (fy[i] > ty_px[i] ? fy[i] : ty_px[i]) + th;
            union_rect(rect[i], from, rect[i]);
            compute_clip(mw, tx, ty, a);
            compute_clip(mw, x, y, b);
            union_rect(rect[i], a, b);
        }
        vp->unk_29 = (uint8_t)dir;
        goto end;
    }

    if (*game_net_multiplayer && vp->faction != *game_current_faction) {
        ((void(__attribute__((thiscall)) *)(void *))game_at(0x4c3950))(game_at(WORLD_WIN));
        *g32(WORLD_CLOSED) = 1;
    }
    draw_tile_all(x, y);
    draw_tile_all(tx, ty);
    int delay, steps;
    vehanim_scoot_pace(*game_net_multiplayer, vp->faction == *game_current_faction, game_veh_triad(veh), gword(FAST_ANIM),
                       &delay, &steps);
    if (*game_net_multiplayer) vp->unk_29 = (uint8_t)dir;

    for (int i = 0; i < 8; i++) {
        uint8_t *mw = game_map_wins[i];
        if (!mw) continue;
        shown[i] = 0;
        if (i && !mword(mw, MW_ON)) continue;
        if (!in_view(mw, x, y) && !in_view(mw, tx, ty)) continue;
        shown[i] = 1;
        game_map_win_tile_to_pixel(mw, x, y, &fx[i], &fy[i]);
        game_map_win_tile_to_pixel(mw, tx, ty, &tx_px[i], &ty_px[i]);
        fy[i] -= mword(mw, MW_STEP_Y), ty_px[i] -= mword(mw, MW_STEP_Y);
        // The position steps from one square's corner to the other's in `steps` steps, the first already taken.
        pos[i].x = (float)fx[i], pos[i].y = (float)fy[i];
        vec3 to = {(float)tx_px[i], (float)ty_px[i], 0};
        step[i].x = (float)((long double)to.x - pos[i].x);
        step[i].y = (float)((long double)to.y - pos[i].y);
        step[i].z = (float)((long double)to.z - pos[i].z);
        float k = (float)((long double)*(float *)game_at(STEP_ONE) / steps);
        step[i].x = (float)((long double)k * step[i].x);
        step[i].y = (float)((long double)k * step[i].y);
        step[i].z = (float)((long double)k * step[i].z);
        pos[i].x = (float)((long double)step[i].x + pos[i].x);
        pos[i].y = (float)((long double)step[i].y + pos[i].y);
        pos[i].z = (float)((long double)step[i].z + pos[i].z);
        int tw = mword(mw, MW_TILE_W), th = mword(mw, MW_TILE_H) + mword(mw, MW_STEP_Y);
        rect[i][0] = fx[i] < tx_px[i] ? fx[i] : tx_px[i];
        rect[i][1] = fy[i] < ty_px[i] ? fy[i] : ty_px[i];
        rect[i][2] = (fx[i] > tx_px[i] ? fx[i] : tx_px[i]) + tw;
        rect[i][3] = (fy[i] > ty_px[i] ? fy[i] : ty_px[i]) + th;
        int32_t a[4], b[4];
        compute_clip(mw, tx, ty, a);
        compute_clip(mw, x, y, b);
        union_rect(rect[i], a, b);
        // Widened by a quarter each way, and the map under it kept.
        qx[i] = (rect[i][2] - rect[i][0]) / 4, qy[i] = (rect[i][3] - rect[i][1]) / 4;
        rect[i][0] -= qx[i], rect[i][2] += qx[i];
        rect[i][1] -= qy[i], rect[i][3] += qy[i];
        int w = rect[i][2] - rect[i][0], h = rect[i][3] - rect[i][1];
        buffer_init(&under[i], w, h, 0, NULL);
        buffer_copy_full(buffer_of(mw), &under[i], rect[i][0], rect[i][1], 0, 0, w, h);
    }

    // The turn on the square, each frame half a step's time.
    int frames = vehdraw_turn(veh, dir, vehanim_turn_speed(gword(FAST_ANIM)), 2);
    uint32_t t0 = game_time_get_time();
    for (int f = 0; f < frames; f++) {
        for (int i = 0; i < 8; i++) {
            if (!shown[i]) continue;
            uint8_t *mw = game_map_wins[i];
            int w = rect[i][2] - rect[i][0], h = rect[i][3] - rect[i][1];
            int32_t at[4] = {fx[i], fy[i], fx[i] + w, fy[i] + h}, cut[4];
            if (!intersect_rect(cut, at, rect[i])) continue;
            veh_draw(buffer_of(mw), veh, fx[i], fy[i], mword(mw, MW_ZOOM), 0x12, f);
            graphic_win_update_2(win_of(mw), rect[i], 0);
            buffer_copy_full(&under[i], buffer_of(mw), fx[i] - qx[i] - rect[i][0], fy[i] - rect[i][1] - qy[i], fx[i] - qx[i],
                             fy[i] - qy[i], w, h);
        }
        uint32_t now;
        do {
            cursor_refresh();
            now = game_time_get_time();
        } while ((int)(now - t0) < delay / 2);
        t0 = now;
    }
    if (flags & 1) goto done;

    // The move.
    vehdraw_view(veh, dir, steps, 2);
    for (int f = 0; f < steps; f++) {
        for (int i = 0; i < 8; i++) {
            if (!shown[i]) continue;
            uint8_t *mw = game_map_wins[i];
            int w = rect[i][2] - rect[i][0], h = rect[i][3] - rect[i][1];
            int py = (int)pos[i].y, px = (int)pos[i].x;
            int32_t at[4] = {px, py, px + w, py + h}, cut[4];
            if (intersect_rect(cut, at, rect[i])) {
                veh_draw(buffer_of(mw), veh, (int)pos[i].x, (int)pos[i].y, mword(mw, MW_ZOOM), 0x22, f);
                graphic_win_update_2(win_of(mw), rect[i], 0);
                py = (int)pos[i].y, px = (int)pos[i].x;
                buffer_copy_full(&under[i], buffer_of(mw), px - qx[i] - rect[i][0], py - qy[i] - rect[i][1], px - qx[i],
                                 py - qy[i], w, h);
            }
            pos[i].x = (float)((long double)step[i].x + pos[i].x);
            pos[i].y = (float)((long double)step[i].y + pos[i].y);
            pos[i].z = (float)((long double)step[i].z + pos[i].z);
        }
        uint32_t now;
        do {
            cursor_refresh();
            now = game_time_get_time();
        } while ((int)(now - t0) < delay);
        t0 = now;
    }
    for (int i = 0; i < 8; i++) {
        pos[i].x = (float)((long double)pos[i].x - step[i].x);
        pos[i].y = (float)((long double)pos[i].y - step[i].y);
        pos[i].z = (float)((long double)pos[i].z - step[i].z);
    }

end:
    if (!keep) *g32(MOVING_X) = tx, *g32(MOVING_Y) = ty;
    for (int i = 0; i < 8; i++) {
        if (!shown[i]) continue;
        uint8_t *mw = game_map_wins[i];
        veh_draw(buffer_of(mw), veh, tx_px[i], ty_px[i], mword(mw, MW_ZOOM), 2, 1);
        graphic_win_soft_update_3(win_of(mw), rect[i]);
        game_do_all_draws();
    }
done:
    *g32(MOVING_X) = -1, *g32(MOVING_Y) = -1;
    ((void (*)(void))game_at(FN_FLUSH_INPUT))();
    for (int i = 7; i >= 0; i--) buffer_dtor(&under[i]);  // last to first, as the original's array destructor
}

// ---- boom -----------------------------------------------------------------------------------------------

int boom(int x, int y, int flags) {
    uint8_t *guard = game_at(BOOM_GUARD);
    void *flic = game_at(BOOM_FLIC);
    struct game_buffer *fbuf = game_at(BOOM_FLIC_BUF);
    int drew = 0;
    if (!(*guard & 1)) {
        *guard |= 1;
        for (int i = 0; i < 8; i++) buffer_ctor(static_buffer(BOOM_BEFORE, i));
        game_crt_atexit(game_at(BOOM_AT_BEFORE));
    }
    if (!(*guard & 2)) {
        *guard |= 2;
        for (int i = 0; i < 8; i++) buffer_ctor(static_buffer(BOOM_AFTER, i));
        game_crt_atexit(game_at(BOOM_AT_AFTER));
    }
    if (!(*guard & 4)) {
        *guard |= 4;
        game_flic_ctor(flic);
        game_crt_atexit(game_at(BOOM_AT_FLIC));
    }
    if (!(*guard & 8)) {
        *guard |= 8;
        buffer_ctor(fbuf);
        game_crt_atexit(game_at(BOOM_AT_FLIC_BUF));
    }

    static const int reach_den[5] = {0, 2, 2, 2, 2}, reach_num[5] = {2, 3, 4, 5, 5};
    static const int colour[8] = {0, 5, 2, 10, 9, 11, 0, 2};
    int other = *game_veh_draw_att, victim = *game_veh_draw_def;
    int use_flic = flags & 0x70;
    int n = 0, d = 0, tint = 0;  // the flic's reach (n over d), or (n) a psionic battle and the weapon's row and colours
    if (use_flic) {
        if (flags & 0x20 && !buffer_init(fbuf, 300, 248, 0, NULL) && !game_flic_load(flic, fbuf, game_at(BOOM_FLIC_NAME), 0, 0, 0))
            use_flic = 1;
        int r = gword(PB_REACTOR);
        n = reach_num[r], d = reach_den[r];
    } else {
        if (game_protos[game_vehs[other].proto].chassis == CHASSIS_MISSILE && flags & 1) {
            game_fx_play_loc(game_fx, SND_MISSILE, game_vehs[other].x, game_vehs[other].y);
            return 0;
        }
        if (flags & 1) {
            if (weapon_of(other) == WEAPON_PSI || weapon_of(victim) == WEAPON_PSI) n = 1;
            if (game_vehs[victim].proto == 1) game_fx_play(game_fx, 1);
        }
        // The unit that blows up is the attacker unless the battle was psionic or flags has 8.
        if (!n && !(flags & 8)) victim = *game_veh_draw_att, other = *game_veh_draw_def;
        if (flags & 2 && victim >= 0) {
            int p = game_vehs[victim].proto;
            if (p == 8 || p == 9 || p == 10) flags |= 0x100;
            if (p == 0xe || p == 0xf || p == 0x13) flags |= 0x100;
        }
        if (flags & 1) {
            if (n) d = gword(WEAPON_FRAMES + 12 * 4), tint = gword(WEAPON_TINT + 12 * 4);
            else if (other != -1) {
                int w = weapon_of(victim);
                d = gword(WEAPON_FRAMES + (uint32_t)w * 4), tint = gword(WEAPON_TINT + (uint32_t)w * 4);
            } else
                d = tint = 0;
        }
    }

    int shown[8], px[8], py[8];
    int32_t rect[8][4];
    memset(rect, 0, sizeof rect);
    for (int i = 0; i < 8; i++) {
        shown[i] = 0;
        uint8_t *mw = game_map_wins[i];
        if (!mw) continue;
        if (i && !mword(mw, MW_ON)) continue;
        if (!in_view(mw, x, y)) continue;
        drew = 1, shown[i] = 1;
        game_map_win_tile_to_pixel(mw, x, y, &px[i], &py[i]);
        px[i] += mword(mw, MW_TILE_W) / 2;
        py[i] += mword(mw, MW_TILE_H);
        int zoom = mword(mw, MW_ZOOM), num = gword(ZOOM_NUM), den = gword(ZOOM_DEN);
        if (use_flic) boom_flic_rect(px[i], py[i], n, d, zoom, num, den, rect[i]);
        else if (flags & 1) boom_sprite_rect(px[i], py[i], gword(UNIT_BOOM_W), gword(UNIT_BOOM_H), zoom, num, den, rect[i]);
        else {
            boom_sprite_rect(px[i], py[i], gword(OTHER_BOOM_W), gword(OTHER_BOOM_H), zoom, num, den, rect[i]);
            if (flags & 0x100) game_fx_play_loc(game_fx, SND_BIG, x, y);
            else if (game_vehs[victim].proto == 0xf) game_fx_play_loc(game_fx, SND_PSI, game_vehs[victim].x, game_vehs[victim].y);
            else if (game_protos[game_vehs[other].proto].chassis != CHASSIS_MISSILE) game_fx_play_loc(game_fx, SND_HIT, x, y);
        }
        px[i] = rect[i][0], py[i] = rect[i][1];
        // A flic is drawn only by the planet buster's later calls; the 0x20 and 0x40 calls, and every sprite explosion,
        // keep the map under it (the one before), and (0x40, or 2 with the square redrawn here first) the map after, with the
        // one before put back.
        if (use_flic && !(flags & 0x60)) continue;
        struct game_buffer *before = static_buffer(BOOM_BEFORE, i), *after = static_buffer(BOOM_AFTER, i), *wb = buffer_of(mw);
        int w = rect[i][2] - rect[i][0], h = rect[i][3] - rect[i][1];
        if (!(flags & 0x40)) {
            buffer_init(before, w, h, 0, NULL);
            buffer_copy_full(wb, before, px[i], py[i], 0, 0, before->width, -before->neg_height);
            if (!(flags & 2) || flags & 0x20) continue;
            *g32(DRAWN_VEH) = flags & 8 ? *game_veh_draw_def : *game_veh_draw_att;
            ((void(__attribute__((thiscall)) *)(void *, int, int, int))game_at(FN_DRAW_TILE))(mw, x, y, 0);
            *g32(DRAWN_VEH) = -1;
        }
        buffer_init(after, w, h, 0, NULL);
        buffer_copy_full(wb, after, px[i], py[i], 0, 0, after->width, -after->neg_height);
        buffer_copy_full(before, wb, 0, 0, px[i], py[i], before->width, -before->neg_height);
    }
    if (flags & 0x60 || !drew) return 0;

    int unit = flags & 1;
    *g32(BOOMING) = 1;
    if (unit) {
        if (n) game_fx_play(game_fx, 0);
        else {
            // The victim's weapon's sound, and a psionic attacker's.
            static const uint8_t sounds[15] = {0, 4, 0x49, 0x4a, 0x59, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51, 0x58, 0x55, 0x56, 0x57};
            int w = weapon_of(victim);
            if (w == 0) game_fx_play(game_fx, 1);
            else if (w < 15) game_fx_play_loc(game_fx, sounds[w], game_vehs[victim].x, game_vehs[victim].y);
            if (game_vehs[other].proto == 0xf) game_fx_play_loc(game_fx, SND_PSI, game_vehs[victim].x, game_vehs[victim].y);
        }
    }
    uint32_t t0 = game_time_get_time();
    for (int f = 0; f < (use_flic ? *(uint16_t *)game_at(BOOM_FLIC_FRAMES) >> 1 : 16); f++) {
        if (*game_net_multiplayer && unit && f & 1) continue;
        for (int i = 0; i < 8; i++) {
            if (!shown[i]) continue;
            uint8_t *mw = game_map_wins[i];
            if (gword(ZOOM_NUM) > 0) game_sprite_scale[0] = gword(ZOOM_NUM), game_sprite_scale[1] = gword(ZOOM_DEN);
            else game_sprite_scale[0] = mword(mw, MW_ZOOM) + 16, game_sprite_scale[1] = 16;
            if (use_flic) {
                game_flic_frame(flic, gword(BOOM_FLIC_A), gword(BOOM_FLIC_B));
                buffer_draw_multi_table_dest(fbuf, buffer_of(mw), 0xff, px[i], py[i], (mword(mw, MW_ZOOM) + 16) * n, d * 16,
                                             remap(colour[game_vehs[other].faction]));
            } else if (unit) {
                struct game_sprite *s = game_at(UNIT_BOOM + (uint32_t)(d * 16 + f) * sizeof(struct game_sprite));
                sprite_draw_multi_table_dest_2(s, buffer_of(mw), s->key, px[i], py[i], remap(tint));
            } else {
                int kind = boom_kind(flags, game_protos[game_vehs[victim].proto].reactor);
                struct game_sprite *s = game_at(OTHER_BOOM + (uint32_t)(kind * 16 + f) * sizeof(struct game_sprite));
                sprite_draw_multi_table_dest_2(s, buffer_of(mw), s->key, px[i], py[i], remap(kind == 3 ? 6 : 0));
            }
            graphic_win_update_2(win_of(mw), rect[i], 0);
            if (*game_net_multiplayer) break;
        }
        int shift = (uint16_t)game_get_async_key_state(0x10) >> 8 & 0xff;
        int wait = boom_frame_wait(flags, shift, *game_preferences & 8, *game_net_multiplayer);
        uint32_t now;
        do {
            now = game_time_get_time();
            cursor_refresh();
        } while ((int)(now - t0) < wait);
        t0 = now;
        // The map put back: the one after for the flic's second play and halfway through a redrawn explosion.
        for (int i = 0; i < 8; i++) {
            if (!shown[i]) continue;
            int after = use_flic ? !unit : (flags & 2 && f >= 8);
            struct game_buffer *src = static_buffer(after ? BOOM_AFTER : BOOM_BEFORE, i);
            buffer_copy_full(src, buffer_of(game_map_wins[i]), 0, 0, px[i], py[i], src->width, -src->neg_height);
            if (*game_net_multiplayer) break;
        }
    }
    if (flags != 0x11)
        for (int i = 0; i < 8; i++) {
            if (!shown[i]) continue;
            graphic_win_update_2(win_of(game_map_wins[i]), rect[i], 0);
            if (*game_net_multiplayer) break;
        }
    int close = 1;
    if (use_flic) {
        struct game_buffer *cb = buffer_of(game_console);
        if (flags & 2) {
            buffer_close(fbuf);
            game_flic_dtor(flic);
            buffer_set_clip(cb, (const int32_t *)((uint8_t *)cb + 0x30));
        }
        if (unit) buffer_set_clip(buffer_of(game_console), rect[0]);
        close = flags & 2;
    }
    if (close)
        for (int i = 0; i < 8; i++) {
            buffer_close(static_buffer(BOOM_BEFORE, i));
            buffer_close(static_buffer(BOOM_AFTER, i));
        }
    if (!((uint16_t)game_get_async_key_state(0x10) >> 8 & 0xff) && !(*game_preferences & 8) && !*game_net_multiplayer)
        game_clock_wait(50);
    *g32(BOOMING) = 0;
    game_sprite_scale[0] = game_sprite_scale[1] = 1;
    return 1;
}

// ---- Hooks ----------------------------------------------------------------------------------------------

// In a shadow-mode check the calls are held, as for a message, and made after it; an attacker's lunge is dropped while
// combat.c sets quiet_drop_scoot (the battle takes the unit out of its stack for it, which the lunge expects, so shown
// afterwards it would fail).
int quiet_drop_scoot;
static void replay_veh_scoot(const struct hook_ui_call *c) { veh_scoot(c->arg[0], c->arg[1], c->arg[2], c->arg[3], c->arg[5]); }
static void shadow_veh_scoot(int veh, int x, int y, int dir, int flags) {
    if (!hooks_protecting()) {
        veh_scoot(veh, x, y, dir, flags);
        return;
    }
    if (quiet_drop_scoot) return;
    struct hook_ui_call c = {.name = "veh_scoot", .replay = replay_veh_scoot, .arg = {veh, x, y, dir, 0, flags}};
    hooks_ui_hold(&c);
}
static void replay_boom(const struct hook_ui_call *c) { boom(c->arg[0], c->arg[1], c->arg[2]); }
static int shadow_boom(int x, int y, int flags) {
    if (!hooks_protecting()) return boom(x, y, flags);
    struct hook_ui_call c = {.name = "boom", .replay = replay_boom, .arg = {x, y, flags}};
    hooks_ui_hold(&c);
    return 0;
}

static struct hook_stats stats_veh_scoot = {"veh_scoot"}, stats_boom = {"boom"};
static void *orig_veh_scoot, *orig_boom;
static const struct hook vehanim_hooks[] = {
    // push ebp; mov ebp, esp; mov eax, fs:0
    {0x55a150, (const uint8_t[]){0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00}, 9, (void *)veh_scoot,
     (void *)shadow_veh_scoot, &orig_veh_scoot, &stats_veh_scoot},
    // push ebp; mov ebp, esp; sub esp, 0x144
    {0x504aa0, (const uint8_t[]){0x55, 0x8b, 0xec, 0x81, 0xec, 0x44, 0x01, 0x00, 0x00}, 9, (void *)boom, (void *)shadow_boom,
     &orig_boom, &stats_boom},
};
struct hook_module vehanim_module = {"vehanim", vehanim_hooks, UI_HOOK_COUNT(vehanim_hooks), NULL, NULL, -1};
