// The GraphicWin class's methods that win.c left: a Win with a Buffer of its own (at 0x444) that it draws into and
// copies to the screen. Here are the init from a rectangle, the rectangle fill (which for a transparent child
// copies its parent's pixels instead), the Buffer pass-throughs (fill, PCX load), the resize, the redraw (the
// window's own drawing, then its frame, then an invalidate of its screen area), the WM_SIZE handler, the mouse-move
// and set-cursor pass-throughs, the frame drawn from sprites (overlay_nonclient), the frame sprites' defaults, and
// the scalar deleter. They call Windows and run vtables a check cannot put back, so they are hooked the way the
// rebuilt screens are (src/ui/ui.h): the same code in on and shadow mode, no check, checked by the scenes
// (first_turn, menubar_popup, mapwin_mouse, artload, menuevt). The module is its own (`graphicwin`), so
// CHIRON_SKIP=graphicwin gives them all back to the original. quiet.c's hold on the redraw stays chained in front
// (hooks_apply puts the quiet hook ahead of a module's entry at the same address).
//
// Reimplemented from terranx.exe 2.0's disassembly; the names are the inventory's. Quirks kept: the frame's
// top and bottom strips are as wide as the default corner sprites leave (the subclass's own corners at 0x9f8
// to 0xa04 are not looked at), and the right strip's height takes the top-right corner's height while its
// top takes the top-left's; the fill of a transparent child adds the window's inner and outer origins.
//
// Left with the original, with the reason:
//   The two static initializers (0x5d7170, 0x5d71d0): they construct the globals of other classes (ten
//   objects at 0x9b37e0 and one at 0x9b3a50) and register their atexit handlers; not GraphicWin's.
// Hooked in uilife2.c instead and checked by its sweep against spies, recorder vtables and import recorders: the
//   functions between these that nothing calls (0x5d50f0, 0x5d5470..0x5d54d0, 0x5d5590, 0x5d5b70..0x5d5c47,
//   0x5d6350..0x5d63b0, 0x5d68c0, 0x5d6ec0, 0x5d7f20, 0x5d8360) and the child window procedure 0x5d5c50 (a pointer
//   stored by code Chiron's host never runs: it makes no child HWNDs).
//   load_pcx (0x5d5500), on_size (0x5d6210), on_set_cursor (0x5d6330), set_rects (0x5d63e0), overlay_nonclient
//   (0x5d6ac0) and load_all_nc_sprites_from_defs (0x5d6f50) are hooked, though no game scene shows them (no caller
//   of load_pcx runs, Chiron's user32 sends no WM_SIZE or WM_SETCURSOR, no window of the scenes has a sprite frame,
//   and set_rects' plant changed only flaky slides): graphicwin_frame.scene drives each of them on the network debug
//   window with scene.c's `host gw_call` (a sprite frame given and laid over, WM_SIZE, WM_SETCURSOR, the rectangles
//   spoilt and set again, a PCX loaded) and hashes its Buffer and fields. The redraw calls overlay_nonclient by its
//   game address, so the hook is what draws the frame. The Win method 0x5ec680 (nine arguments, answers 0; in no
//   vtable that the game builds) and the Buffer part's deleter 0x5d7160 are hooked here too, checked by scene.c's
//   `host life_cw`.
//   fill_3 (0x5d5440) is hooked: console_view.scene's centred snap shows its plant (the colour one more) over the
//   whole main map.
//   init_2 (0x5d50a0) is hooked: first_turn and menubar_popup show its plant (the window two rows lower). It was
//   left unhooked for a while because the labs report's slide in menubar_popup (F2) then copied other rows to the
//   window on some first attempts (its `flips` state, at lab and lab-closed), and an unused environment variable did
//   the same with it unhooked, which looked like a read of memory never set. It was the unit cursor at the map's
//   middle, under the slide: it blinks on the Console's 150 ms timer, and which phase the back buffer holds when F2
//   comes depends on wall time, so the frames differed in the original's runs as well (a diamond of 53 rows at
//   (480..573, 283..335), present in one run, not in the other). The scene now masks it in `flips`, as
//   transitions.scene does.
#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "bufimg.h"
#include "buffer.h"
#include "bufobj.h"
#include "game.h"
#include "sprite.h"
#include "win.h"

#define STD __attribute__((stdcall))

enum {
    GW_BUF = 0x444,
    GW_DEF = 0x9cc,      // the frame's sprites (11 words: corners, strips, the narrow corners)
    GW_OVR = 0x9f8,      // a subclass's own corners (top-left, bottom-left, top-right, bottom-right) or NULL
    GW_PIC = 0xa08,      // the picture behind a window with flag 0x40000000
    GW_PRE_DRAW = 0xa10, // called (cdecl) before the window draws itself
    F_DRAWING = 0x1a0,   // bit 0: in the redraw
    F_BUF_1C = 0x460,    // the Buffer's flags word
    // The frame sprite pieces, as offsets.
    TL = 0x9cc, BL = 0x9d0, TR = 0x9d4, BR = 0x9d8, LEFT = 0x9dc, RIGHT = 0x9e0, BOTTOM = 0x9e4, TOP = 0x9e8,
    // Globals.
    HWND_WORD = 0x9b7b28, REDRAWING = 0x9b7ab8, COLOR_MAP = 0x9b3390, WIN_COUNT = 0x9b7b30, WIN_LIST = 0x9b6630,
    SET_CURSOR = 0x5f2670, OP_DELETE = 0x64557f, OVERLAY_NC = 0x5d6ac0,
    IMP_GET_WINDOW_RECT = 0x6692a8, IMP_INVALIDATE_RECT = 0x669304, IMP_INTERSECT_RECT = 0x669338,
    // Vtable slots.
    VT_DRAW = 0x30, VT_HAS_NC = 0xf4, VT_REDRAW = 0xf8, VT_POS_CHANGED = 0x108, VT_SCROLLS = 0x128,
    // Flags.
    F_CAPTION = 0x10, F_NO_CAPTION = 0x400000, F_SPRITE_FRAME = 0x60000000, F_PIC = 0x40000000, F_OWN_SPRITES = 0x30000000,
    F_TRANSPARENT = 0x80000, F_NO_PCX = 0x800000, F_MARGIN_W = 8, F_MARGIN_H = 4,
};

static void *import(uint32_t addr) { return *(void **)game_at(addr); }
static struct game_buffer *gbuf(struct game_win *w) { return (struct game_buffer *)((uint8_t *)w + GW_BUF); }
static void *pfield(void *o, int off) { return *(void **)((uint8_t *)o + off); }
static int32_t *field(void *o, int off) { return (int32_t *)((uint8_t *)o + off); }
static struct game_sprite *piece(struct game_win *w, int off) { return (struct game_sprite *)pfield(w, off); }
static int vcall0(void *o, int slot) { return UI_VCALL(int(UI_THIS *)(void *), o, slot); }
static int vcall2(void *o, int slot, int a, int b) { return UI_VCALL(int(UI_THIS *)(void *, int, int), o, slot, a, b); }

// Where the frame sprites' defaults are (0x9b3394 on): each window field's global.
static const uint32_t def_global[11] = {0x9b3394, 0x9b3398, 0x9b339c, 0x9b33a0, 0x9b33ac, 0x9b33b0,
                                        0x9b33a8, 0x9b33a4, 0x9b33b8, 0x9b33b4, 0x9b33bc};
// (in field order: TL 0x9cc, BL 0x9d0, TR 0x9d4, BR 0x9d8, LEFT 0x9dc, RIGHT 0x9e0, BOTTOM 0x9e4, TOP 0x9e8,
// and 0x9ec, 0x9f0, 0x9f4.)

void UI_THIS graphic_win_overlay_nonclient(struct game_win *w, const int32_t *rect);

// ---- Set-up and the Buffer's pass-throughs ----------------------------------------------------------------

// GraphicWin_init with the window's place as a rectangle (0x10 without one).
int UI_THIS graphic_win_init_2(struct game_win *w, const int32_t *rect, const char *title, uint32_t flags, struct game_win *parent,
                               struct game_win *owner, const int32_t *caption) {
    if (!rect) return 0x10;
    return graphic_win_init(w, rect[0], rect[1], rect[2] - rect[0], rect[3] - rect[1], title, flags, parent, owner, caption);
}

// Fill a rectangle of the window's Buffer with a colour; a transparent child (flag 0x80000) whose parent has a
// frame copies the parent's pixels there instead, mapped through the colour table if there is one.
int UI_THIS graphic_win_fill_rect(struct game_win *w, const int32_t *rect, int color) {
    struct game_win *p = w->parent;
    if ((w->flags & F_TRANSPARENT) && p && vcall0(p, VT_HAS_NC)) {
        int ox = w->outer[0] + w->inner[0], oy = w->outer[1] + w->inner[1];
        struct game_buffer *own = w ? gbuf(w) : NULL;
        buffer_copy_full(gbuf(p), own, rect[0] + ox, rect[1] + oy, rect[0], rect[1], rect[2] - rect[0], rect[3] - rect[1]);
        const uint8_t *map = *(const uint8_t **)game_at(COLOR_MAP);
        if (map) buffer_map_colors(gbuf(w), rect[0], rect[1], rect[2] - 1, rect[3] - 1, map);
        return 0;
    }
    return buffer_fill_rect(gbuf(w), rect, color);
}

int UI_THIS graphic_win_fill_3(struct game_win *w, int x, int y, int cw, int ch, int color) {
    return buffer_fill(gbuf(w), x, y, cw, ch, color);
}

// Load a PCX into the Buffer, unless the window keeps its own picture (flag 0x800000: answers 1).
int UI_THIS graphic_win_load_pcx(struct game_win *w, const char *name, struct palette *pal, int first, int count) {
    if (w->flags & F_NO_PCX) return 1;
    return buffer_load_pcx(gbuf(w), name, pal, first, count);
}

// Resize the window (the size of its client area, or of the whole window when `client` is 0): the Buffer
// first, then the Win.
int UI_THIS graphic_win_resize(struct game_win *w, int cw, int ch, int client) {
    int32_t x = cw, y = ch;
    if (!client) win_nonclient_to_client(w, &x, &y);
    int r = buffer_init(gbuf(w), x, y, 0, NULL);
    if (r) return r;
    return win_resize(w, x, y, 1);
}

// ---- Drawing ------------------------------------------------------------------------------------------------

// The window draws itself (slot 0x30, after its pre-draw function), its frame is laid over, and its area of
// the screen is invalidated if it is shown. Nothing before the game's HWND exists, or while it is already in
// its redraw.
void UI_THIS graphic_win_redraw(struct game_win *w) {
    if (!*(int32_t *)game_at(HWND_WORD)) return;
    int32_t *state = field(w, F_DRAWING);
    if (*state & 1) return;
    *state |= 1;
    *(void **)game_at(REDRAWING) = w;
    void (*pre)(void) = pfield(w, GW_PRE_DRAW);
    if (pre) pre();
    vcall0(w, VT_DRAW);
    // By the game's address, as the original calls it, so that its hook (or, skipped, the original) runs.
    ((void(UI_THIS *)(struct game_win *, const int32_t *))game_at(OVERLAY_NC))(w, NULL);
    *field(w, F_DRAWING) &= ~1;
    if (!win_is_visible(w)) return;
    int32_t ox = 0, oy = 0, r[4];
    memcpy(r, gbuf(w)->full, sizeof r);
    win_client_to_screen_2(w, &ox, &oy);
    r[0] += ox, r[2] += ox, r[1] += oy, r[3] += oy;
    ((int(STD *)(uint32_t, const int32_t *, int))import(IMP_INVALIDATE_RECT))((uint32_t)*(int32_t *)game_at(HWND_WORD), r, 0);
}

// Draw the frame from sprites into the window's own Buffer (for windows with flag 0x20000000 or 0x40000000),
// clipped to `rect` (screen coordinates) if given: the four corners, then, without a picture behind it, the
// four strips tiled between them; with one (flag 0x40000000) the window's pixels are copied into the picture
// instead, keyed on colour 0x108. The Buffer's clip is put back after.
void UI_THIS graphic_win_overlay_nonclient(struct game_win *w, const int32_t *rect) {
    struct game_buffer *b = gbuf(w);
    int32_t saved[4];
    memcpy(saved, b->clip, sizeof saved);
    if (rect) {
        int32_t wr[4], r[4];
        ((int(STD *)(uint32_t, int32_t *))import(IMP_GET_WINDOW_RECT))((uint32_t)*(int32_t *)game_at(HWND_WORD), wr);
        if (!((int(STD *)(int32_t *, const int32_t *, const int32_t *))import(IMP_INTERSECT_RECT))(r, wr, rect)) return;
        r[0] -= wr[0], r[2] -= wr[0], r[1] -= wr[1], r[3] -= wr[1];
        buffer_set_clip(b, r);
    } else {
        buffer_set_clip(b, b->full);
    }
    uint32_t f = w->flags;
    int cap = (f & F_CAPTION) && !(f & F_NO_CAPTION) ? w->caption_h : w->border;
    int bot = w->bottom == -1 ? w->border : w->bottom;
    struct game_sprite *tl, *tr, *bl, *br;
    if (f & F_SPRITE_FRAME) {
        tl = piece(w, GW_OVR) ? piece(w, GW_OVR) : piece(w, TL);
        tr = piece(w, GW_OVR + 8) ? piece(w, GW_OVR + 8) : piece(w, TR);
        bl = piece(w, GW_OVR + 4) ? piece(w, GW_OVR + 4) : piece(w, BL);
        br = piece(w, GW_OVR + 12) ? piece(w, GW_OVR + 12) : piece(w, BR);
    } else {
        goto done;
    }
    struct game_buffer *dst = w ? b : NULL;
    int width = b->width, height = -b->neg_height, border = w->border;
    if (tl) sprite_draw_2(tl, dst, tl->key, -border, -cap, 1, 1);
    if (tr) sprite_draw_2(tr, dst, tr->key, width - tr->full_w + border, -cap, 1, 1);
    if (bl) sprite_draw_2(bl, dst, bl->key, -border, bot + height - bl->full_h, 1, 1);
    if (br) sprite_draw_2(br, dst, br->key, width - br->full_w + border, bot + height - br->full_h, 1, 1);
    if (!(w->flags & F_PIC)) {
        struct game_sprite *s;
        int ow = w->outer[2] - w->outer[0], oh = w->outer[3] - w->outer[1];
        if ((s = piece(w, TOP)))
            buffer_tile_2(b, s, 0, 0, piece(w, TL)->full_w - border, -cap, ow - piece(w, TR)->full_w - piece(w, TL)->full_w, s->full_h);
        if ((s = piece(w, BOTTOM)))
            buffer_tile_2(b, s, 0, 0, piece(w, BL)->full_w - border, bot + height - s->full_h,
                          ow - piece(w, BR)->full_w - piece(w, BL)->full_w, s->full_h);
        if ((s = piece(w, LEFT)))
            buffer_tile_2(b, s, 0, 0, -border, piece(w, TL)->full_h - cap, s->full_w, oh - piece(w, BL)->full_h - piece(w, TL)->full_h);
        if ((s = piece(w, RIGHT)))
            buffer_tile_2(b, s, 0, 0, width + border - s->full_w, piece(w, TL)->full_h - cap, s->full_w,
                          oh - piece(w, BR)->full_h - piece(w, TR)->full_h);
    } else {
        struct game_buffer *pic = pfield(w, GW_PIC);
        if (pic) buffer_copy_mask(pic, dst, 0, 0, 0, 0, width, height, 0x108);
    }
done:
    buffer_set_clip(b, saved);
}

// WM_SIZE: unless minimised, the Buffer (and the picture behind) takes the new client size (the Buffer's own
// size when none is given), less the scroll margins; the window is told of its new position and size, its
// scroll ranges set, and it is redrawn if shown.
void UI_THIS graphic_win_on_size(struct game_win *w, int type, int cx, int cy) {
    if (type == 1) return;
    struct game_buffer *b = gbuf(w);
    if (!cx || !cy) {
        cy = -b->neg_height;
        cx = b->width;
    }
    int margin = *game_win_nc_margin;
    if (w->flags & F_MARGIN_W) cx -= margin;
    if (w->flags & F_MARGIN_H) cy -= margin;
    buffer_init(b, cx, cy, *field(w, F_BUF_1C), NULL);
    buffer_sync_to_palette(b, *game_palette_copy);
    struct game_buffer *pic = pfield(w, GW_PIC);
    if ((w->flags & F_PIC) && pic) {
        buffer_resize(pic, cx, cy);
        buffer_sync_to_palette(pfield(w, GW_PIC), *game_palette_copy);
    }
    vcall0(w, VT_POS_CHANGED);
    vcall2(w, VT_SCROLLS, 0, -1);
    win_resize_event(w, b->full[2] - b->full[0], b->full[3] - b->full[1]);
    if (win_is_visible(w)) vcall0(w, VT_REDRAW);
}

void UI_THIS graphic_win_on_mouse_move(struct game_win *w, int x, int y, int keys, int nc) { win_on_mouse_move(w, x, y, keys, nc); }

// WM_SETCURSOR, answered by the game's default (0x5f2670) for the game's window.
int UI_THIS graphic_win_on_set_cursor(struct game_win *w, int a, int b, int c) {
    (void)w;
    return ((int (*)(int32_t, int, int, int))game_at(SET_CURSOR))(*(int32_t *)game_at(HWND_WORD), a, b, c);
}

void UI_THIS graphic_win_set_rects(struct game_win *w) { win_set_rects(w); }

// ---- The frame sprites' defaults ------------------------------------------------------------------------------

// Set the defaults from a list of eleven sprites (load_iface's order: TL, TR, BL, BR, TOP, LEFT, RIGHT, BOTTOM,
// then the three narrow pieces in the order 0x9f4, 0x9ec, 0x9f0).
void graphic_win_set_def_nc_sprites(void **s) {
    if (!s) return;
    static const uint32_t to[11] = {0x9b3394, 0x9b339c, 0x9b3398, 0x9b33a0, 0x9b33a4, 0x9b33ac,
                                    0x9b33b0, 0x9b33a8, 0x9b33bc, 0x9b33b8, 0x9b33b4};
    static const int order[11] = {0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 8};  // the original's order of the stores
    for (int k = 0; k < 11; k++) *(void **)game_at(to[order[k]]) = s[order[k]];
}

// Give every window with a frame and room for its own sprites (flag 0x30000000) the defaults.
void graphic_win_load_all_nc_sprites_from_defs(void) {
    for (int i = 0; i < *(int32_t *)game_at(WIN_COUNT); i++) {
        struct game_win *w = ((struct game_win **)game_at(WIN_LIST))[i];
        if (!vcall0(w, VT_HAS_NC) || !(w->flags & F_OWN_SPRITES)) continue;
        for (int k = 0; k < 11; k++) *(void **)((uint8_t *)w + GW_DEF + 4 * k) = *(void **)game_at(def_global[k]);
    }
}

void *UI_THIS graphic_win_scalar_dtor(struct game_win *w, int flag) {
    graphic_win_dtor(w);
    if (flag & 1) ((void (*)(void *))game_at(OP_DELETE))(w);
    return w;
}

// 0x5d7160: the Buffer part's deleting destructor (in the Buffer part's vtable), `this` moved back from the Buffer (0x444)
// to the window and handed to the scalar deleter by its game address. No game code deletes a GraphicWin through its
// Buffer; checked by scene.c's `host life_cw` on a scratch GraphicWin.
static void *UI_THIS graphic_win_delete_buf(uint8_t *buf, int flags) {
    return ((void *(UI_THIS *)(void *, int))game_at(0x5d7140))(buf - GW_BUF, flags);
}

// 0x5ec680: a Win method of nine arguments that answers 0, called only by the uncalled GraphicWin init 0x5d50f0 (where a
// real init would make the window). Checked by scene.c's `host life_cw`, which records its answer.
static int UI_THIS win_init_none(struct game_win *w, int a, int b, int c, int d, int e, int f, int g, int h, int i) {
    (void)w, (void)a, (void)b, (void)c, (void)d, (void)e, (void)f, (void)g, (void)h, (void)i;
    return 0;
}

static const struct hook graphicwin_hooks[] = {
    UI_HOOK(0x5d50a0, graphic_win_init_2, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    UI_HOOK(0x5d5350, graphic_win_fill_rect, 0x57, 0x8b, 0xf9, 0xf7, 0x87, 0x98, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00),
    UI_HOOK(0x5d5440, graphic_win_fill_3, 0x8b, 0x44, 0x24, 0x14, 0x8b, 0x54, 0x24, 0x10),
    UI_HOOK(0x5d5540, graphic_win_resize, 0x8b, 0x44, 0x24, 0x0c, 0x56, 0x85, 0xc0),
    UI_HOOK(0x5d5a70, graphic_win_redraw, 0xa1, 0x28, 0x7b, 0x9b, 0x00),
    UI_HOOK(0x5d6310, graphic_win_on_mouse_move, 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x54, 0x24, 0x0c),
    UI_HOOK(0x5d6a50, graphic_win_set_def_nc_sprites, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    UI_HOOK_CALL(0x5d7140, graphic_win_scalar_dtor, 0x56, 0x8b, 0xf1, 0xe8, 0x88, 0xdc, 0xff, 0xff),
    UI_HOOK(0x5d5500, graphic_win_load_pcx, 0xf7, 0x81, 0x98, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00),
    UI_HOOK(0x5d6210, graphic_win_on_size, 0x8b, 0x44, 0x24, 0x04, 0x56, 0x83, 0xf8, 0x01),
    UI_HOOK(0x5d6330, graphic_win_on_set_cursor, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),
    UI_HOOK_CALL(0x5d63e0, graphic_win_set_rects, 0xe9, 0x5b, 0xc5, 0x01, 0x00),
    UI_HOOK(0x5d6ac0, graphic_win_overlay_nonclient, 0x83, 0xec, 0x38, 0x53, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x5d6f50, graphic_win_load_all_nc_sprites_from_defs, 0xa1, 0x30, 0x7b, 0x9b, 0x00),
    UI_HOOK(0x5d7160, graphic_win_delete_buf, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444
    UI_HOOK(0x5ec680, win_init_none, 0x33, 0xc0, 0xc2, 0x24, 0x00),  // xor eax, eax; ret 0x24
};

struct hook_module graphicwin_module = {"graphicwin", graphicwin_hooks, UI_HOOK_COUNT(graphicwin_hooks), NULL, NULL, -1};
