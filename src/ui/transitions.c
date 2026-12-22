// The window transitions: the slide that brings a window up over the main interface from its bottom edge and takes it
// back down, the slide of a list window's scroll bar out from under its right edge and back, and the interface's mode
// stack that a window pushes while it is up. Every screen calls them (BaseWin, the Datalink, Social Engineering, the
// preferences, the design workshop, the Council, the battle window and the reports; the rebuilt screens through the
// game_* pointers, which reach the code here through the hooks).
//
// They are not a class: four animations and four small functions on globals, kept as one hook module so that
// CHIRON_SKIP=transitions gives them all back. The toolkit is called directly, and what they draw, in what order, and
// what they write are the original's.
//
// The animations run a fixed number of frames whose pictures depend only on the window and the interface; the clock
// (timeGetTime, which runs in test runs too: CHIRON_FIXED_TIME only holds the calendar) sets how long each frame stays
// up, in a busy wait on the game's thread. A scene's steps run from the message pump, so no snap can fall inside an
// animation; the scenes (transitions.scene, transitions_battle.scene) check the frames by the scene host's flip hash
// (scene.c's `flips` step: a hash of what each copy to the window writes while the busy word 0x9b7ad8 is set), and the
// final pictures by the snaps.
//
// In shadow mode quiet.c's held hook on set_iface_mode (0x45d310) stays in front: it is chained to the entry here.
//
// Differences from the original that can't be seen: the exception frames are not reproduced, and the call of 0x5fd2b0
// (a function that does nothing) in each frame's wait is left out.
//
// Left with the original: the two one-byte `ret` functions at 0x45eb60 and 0x45eb70 (nothing to plant, so nothing a
// scene could check).
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "transitions.h"

#include <stddef.h>
#include <stdint.h>

#include "../engine/buffer.h"
#include "../engine/bufdraw.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/screen.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/win.h"

// ---- Pure parts ---------------------------------------------------------------------------------------------

int transitions_mode_push(int32_t *depth, int32_t *stack, int32_t mode, int32_t *old) {
    int32_t top = stack[*depth];
    if (top == mode) return 0;
    if (mode == 10 && top != 0) return 0;
    *old = top;
    stack[++*depth] = mode;
    return 1;
}

int transitions_mode_release(int32_t *depth, int32_t *stack, int32_t mode) {
    int32_t d = *depth;
    if (!d) return 0;
    if (stack[d] == mode) {
        *depth = d - 1;
        return 1;
    }
    // Below the top: each entry from the one under the top down to entry 1 that holds the mode is taken out.
    for (int32_t i = d - 1; i >= 1; i--)
        if (stack[i] == mode) {
            for (int32_t j = i; j < d; j++) stack[j] = stack[j + 1];
            *depth = --d;
        }
    return 0;
}

int transitions_min_top(int screen_w) { return screen_w != 800 ? 0xee : 0x5e; }
int transitions_show_frames(int net) { return net ? 3 : 5; }

int transitions_show_step(int top, int bottom, int frames) {
    int step = (bottom - top) / frames;
    if (bottom - step * frames > top) step++;
    return step;
}

int transitions_hide_frames(int net, int word_a, int word_b) { return !net && !word_a && !word_b ? 5 : 3; }

uint32_t transitions_hide_delay(uint32_t delay, int word_a, int word_b) {
    if (!word_a && !word_b) return delay;
    return (uint32_t)((int32_t)delay / 2);
}

int transitions_scroll_frames(int net) { return net ? 3 : 6; }
int transitions_scroll_side_step(int net) { return net ? 8 : 4; }
int transitions_scroll_side_frames(int net) { return net ? 4 : 8; }

// ---- The game's data they use (by address) -----------------------------------------------------------------

enum {
    IFACE_DEPTH = 0x7d392c,   // how deep the mode stack is
    IFACE_STACK = 0x7ae778,   // the stack of modes (30 words)
    IFACE_PANELS = 0x7ae7f0,  // per mode, the object shown in the interface for it, or NULL (12)
    IFACE_PANELS_END = 0x7ae820,
    MAIN_IFACE = 0x7ae820,    // the main interface (a GraphicWin), its Buffer at +0x444
    IFACE_SPOT = 0x7af55c,    // two words: where the interface's slide marker is drawn
    IFACE_PANEL = 0x7af5c0,   // the panel's rectangle in the interface
    IFACE_PANEL_B = 0x7af5e0, // the rectangle restore_back draws again after a slide in
    IFACE_SLID = 0x7d3930,    // set while a window with a marker (the Datalink's) is up
    WIN_BACK_FULL = 0x9b74c0, // the screen's back Buffer's whole rectangle
    BUSY = 0x9b7ad8,          // set while a transition runs
    PREFS = 0x9a6490,         // 0x400: sound effects; 0x8000000: sliding windows
    PREFS_2 = 0x9a6494,       // 0x80000: the scroll bar's sideways slide
    WORD_A = 0x93a934,        // either set: the slide out is quick
    WORD_B = 0x93a938,
    FRAME_DELAY = 0x691af8,   // how long a frame stays up, in milliseconds
    WHOOSH = 0x7d38b8,        // the slide's sound
    SCROLL_STEP = 0x7d3924,   // how far the scroll bar comes down each frame, kept for the slide back up
    SCROLL_SIDE = 0x7d38b0,   // how far it slides sideways each frame
};
// The pictures of the window's frame pieces the slides draw, and the scroll bar's.
enum {
    SPR_LEFT = 0x7cffc4,      // the top left corner
    SPR_TOP = 0x7cfff0,       // the top edge piece beside it
    SPR_TOP_RIGHT = 0x7d001c, // the top edge piece before the right corner
    SPR_RIGHT = 0x7d0048,     // the top right corner
    SPR_MARK_IN = 0x7d177c,   // the interface's marker, as a window with one slides in
    SPR_MARK_OUT = 0x7d1750,  // and out
    SPR_BAR_TOP = 0x7cff14,   // the scroll bar's top, middle, bottom and lower part
    SPR_BAR_MID = 0x7cff40,
    SPR_BAR_BOTTOM = 0x7cff6c,
    SPR_BAR_LOW = 0x7cff98,
};
enum { MODE_ON = 1, MODE_OFF = 0, PREF_SOUND = 0x400, PREF_SLIDE = 0x8000000, PREF_SCROLL_SLIDE = 0x80000 };
enum { STRIP_H = 0x39, EDGE = 0x17, KEY = 9, FADE_MS = 0x32 };

static int32_t *wordp(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *wordp(addr); }
static struct game_sprite *sprite(uint32_t addr) { return game_at(addr); }
static struct game_buffer *buf_of(void *w) { return (struct game_buffer *)((uint8_t *)w + 0x444); }
static struct game_win *iface(void) { return game_at(MAIN_IFACE); }
static int sliding(void) { return (word(PREFS) & PREF_SLIDE) && !*game_net_multiplayer; }

// The console's window: the console reaches its Win through the offset its first word points at.
static struct game_win *console_win(void) {
    uint8_t *c = game_console;
    return (struct game_win *)(c + (*(int32_t **)c)[1]);
}

// A piece drawn with its own transparent colour, at full size.
static void piece(uint32_t spr, struct game_buffer *b, int x, int y) {
    struct game_sprite *s = sprite(spr);
    sprite_draw_2(s, b, s->key, x, y, 1, 1);
}

// The interface's top strip drawn over a frame, then the frame copied to the window.
static void frame_out(struct game_buffer *iface_pic, const int32_t *strip, const int32_t *rect) {
    buffer_set_clip(game_win_back, strip);
    buffer_draw_2(iface_pic, game_win_back, KEY, iface()->inner[0], iface()->inner[1], 1, 1);
    win_flip(rect);
}

static void wait_from(uint32_t t0, uint32_t delay) {
    while (game_time_get_time() - t0 < delay) {}
}

static int imax(int a, int b) { return a > b ? a : b; }

// ---- The interface's alert and mode -------------------------------------------------------------------------

// Sets the interface's alert word and, when it is turned on, starts its timer.
static void UI_THIS iface_set_alert(void *self, int on) {
    uint8_t *p = self;
    if (on) {
        *(int32_t *)(p + 0x216f0) = 0;
        time_start_3((struct game_time *)(p + 0x25068));
    } else {
        *(int32_t *)(p + 0x216f0) = -1;
    }
}

// Takes a panel out of the per-mode panel table (the first entry that holds it).
static void UI_THIS iface_unregister(void *panel) {
    void **table = game_at(IFACE_PANELS);
    for (int i = 0; i < (IFACE_PANELS_END - IFACE_PANELS) / 4; i++)
        if (table[i] == panel) {
            table[i] = NULL;
            return;
        }
}

// What a window that takes the interface over passes: an object whose second word is its mode.
struct iface_part {
    void **vtable;
    int32_t mode;
};

static void panel_show(int32_t mode, int on) {
    void *panel = ((void **)game_at(IFACE_PANELS))[mode];
    if (panel) UI_VCALL(void(UI_THIS *)(void *, int), panel, 0, on);
}

// The interface's Buffer clipped to its whole rectangle again.
static void iface_unclip(void) { buffer_set_clip(buf_of(iface()), buf_of(iface())->full); }

// Pushes the window's mode: the panel of the mode that was on top is put away and the window's own shown.
static void UI_THIS set_iface_mode(struct iface_part *self) {
    int32_t old;
    if (!transitions_mode_push(wordp(IFACE_DEPTH), wordp(IFACE_STACK), self->mode, &old)) return;
    panel_show(old, MODE_OFF);
    iface_unclip();
    panel_show(self->mode, MODE_ON);
}

// Takes the window's mode off: on top, its panel is put away (unless the mode under it is the same) and the new top's
// shown; below the top, it is only taken out of the stack.
static void UI_THIS release_iface_mode(struct iface_part *self) {
    if (!transitions_mode_release(wordp(IFACE_DEPTH), wordp(IFACE_STACK), self->mode)) return;
    int32_t top = ((int32_t *)game_at(IFACE_STACK))[word(IFACE_DEPTH)];
    if (self->mode != top) panel_show(self->mode, MODE_OFF);
    iface_unclip();
    panel_show(top, MODE_ON);
}

// ---- The slides -----------------------------------------------------------------------------------------------

// The window slides up from its bottom edge, with the frame's top pieces riding on it and the interface's top strip kept
// over it; then the pieces are drawn into the window's own Buffer where the slide left them. Flag 2 also draws the
// interface's marker (the Datalink's and the battle window's) and draws the interface's panel again. Nothing happens
// for a window already up.
static void UI_CDECL slide_show(struct game_win *w, int flags) {
    struct game_buffer win_pic, iface_pic;
    buffer_ctor(&win_pic);
    buffer_ctor(&iface_pic);
    if (w) {
        if (win_is_visible(w)) goto out;
        if (word(PREFS) & PREF_SOUND) game_wave_play(game_at(WHOOSH));
        int min_top = transitions_min_top(*game_win_screen_w);
        int frames = transitions_show_frames(*game_net_multiplayer);
        struct game_buffer *wb = buf_of(w), *ib = buf_of(iface());
        int32_t r[4] = {wb->full[0], wb->full[1], wb->full[2], wb->full[3]};
        win_client_to_screen(w, r);
        buffer_init(&iface_pic, ib->width, -ib->neg_height, 0, 0);
        buffer_fill_all(&iface_pic, *game_default_key);
        win_update_window_to_buffer(iface(), &iface_pic);
        buffer_resize(&win_pic, wb->width, -wb->neg_height);
        buffer_fill_all(&win_pic, *game_default_key);
        win_update_window_to_buffer(w, &win_pic);
        int step = transitions_show_step(r[1], r[3], frames);
        int y = r[3];
        buffer_set_clip(game_win_back, r);
        int32_t strip[4] = {r[0], 0, r[0] + (r[2] - r[0]), STRIP_H};
        win_client_to_screen(iface(), strip);
        int x_left = r[0];
        int x_top = sprite(SPR_LEFT)->full_w + r[0];
        int x_top_right = win_pic.width - sprite(SPR_RIGHT)->full_w - sprite(SPR_TOP_RIGHT)->full_w + r[0] - 0x20;
        int x_right = win_pic.width - sprite(SPR_RIGHT)->full_w + r[0] - 0x20;
        int32_t shown[4] = {r[0], r[1], r[2], r[3]};
        if (sliding()) {
            *wordp(BUSY) = 1;
            y = r[3] - step;
            for (int n = frames; n > 0; n--) {
                uint32_t t0 = game_time_get_time();
                buffer_draw_2(&win_pic, game_win_back, KEY, r[0], y, 1, 1);
                piece(SPR_LEFT, game_win_back, x_left, imax(y, min_top));
                piece(SPR_TOP, game_win_back, x_top, y);
                piece(SPR_TOP_RIGHT, game_win_back, x_top_right, y);
                piece(SPR_RIGHT, game_win_back, x_right, imax(y, min_top));
                frame_out(&iface_pic, strip, shown);
                y -= step;
                if (y <= r[1]) y = r[1];
                buffer_set_clip(game_win_back, r);
                wait_from(t0, (uint32_t)word(FRAME_DELAY));
            }
            buffer_set_clip(game_win_back, game_at(WIN_BACK_FULL));
        }
        if (word(PREFS) & PREF_SOUND) game_sound_fade(game_at(WHOOSH), FADE_MS);
        // Where the slide stopped (the bottom edge when it didn't slide), in the window's own coordinates.
        buffer_set_clip(wb, wb->full);
        piece(SPR_LEFT, wb, x_left - r[0], imax(y, min_top) - r[1]);
        piece(SPR_TOP, wb, x_top - r[0], 0);
        piece(SPR_TOP_RIGHT, wb, x_top_right - r[0], 0);
        piece(SPR_RIGHT, wb, x_right - r[0], imax(y, min_top) - r[1]);
    }
    if (flags & 2) {
        struct game_buffer *ib = buf_of(iface());
        piece(SPR_MARK_IN, ib, word(IFACE_SPOT), word(IFACE_SPOT + 4));
        *wordp(IFACE_SLID) = 1;
        buffer_set_clip(ib, game_at(IFACE_PANEL_B));
        game_main_interface_restore_back(iface(), 0);
        iface_unclip();
        graphic_win_soft_update_2(iface());
    }
    *wordp(BUSY) = 0;
out:
    buffer_dtor(&iface_pic);
    buffer_dtor(&win_pic);
}

// The window slides back down over what was under it (the window's own back copy), sliding windows on and not in a
// network game; then, for flag 2, the interface's marker is drawn as off and its panel drawn again.
static void UI_CDECL slide_hide(struct game_win *w, int flags) {
    struct game_buffer win_pic, iface_pic, under;
    buffer_ctor(&win_pic);
    buffer_ctor(&iface_pic);
    buffer_ctor(&under);
    if (w && win_is_visible(w) && sliding()) {
        if (word(PREFS) & PREF_SOUND) game_wave_play(game_at(WHOOSH));
        int min_top = transitions_min_top(*game_win_screen_w);
        int frames = transitions_hide_frames(*game_net_multiplayer, word(WORD_A), word(WORD_B));
        struct game_buffer *wb = buf_of(w), *ib = buf_of(iface());
        int32_t r[4] = {wb->full[0], wb->full[1], wb->full[2], wb->full[3]};
        win_client_to_screen(w, r);
        buffer_init(&iface_pic, ib->width, -ib->neg_height, 0, 0);
        buffer_fill_all(&iface_pic, *game_default_key);
        win_update_window_to_buffer(iface(), &iface_pic);
        buffer_init(&under, wb->width, -wb->neg_height, 0, 0);
        buffer_init(&win_pic, wb->width, -wb->neg_height, 0, 0);
        buffer_fill_all(&win_pic, *game_default_key);
        // The window's side edges are painted out before it is copied.
        buffer_fill(wb, 0, 0, EDGE, -wb->neg_height, KEY);
        buffer_fill(wb, wb->width - EDGE, 0, EDGE, -wb->neg_height, KEY);
        win_update_window_to_buffer(w, &win_pic);
        win_update_back_to_window(w, &under);
        int32_t strip[4] = {r[0], 0, r[0] + (r[2] - r[0]), STRIP_H};
        win_client_to_screen(iface(), strip);
        int step = (r[3] - r[1]) / frames;
        buffer_set_clip(game_win_back, r);
        int x_top = sprite(SPR_LEFT)->full_w + r[0];
        int x_left = r[0];
        int x_top_right = win_pic.width - sprite(SPR_RIGHT)->full_w - sprite(SPR_TOP_RIGHT)->full_w + r[0] - 0x20;
        *wordp(BUSY) = 1;
        int x_right = win_pic.width - sprite(SPR_RIGHT)->full_w + r[0] - 0x20;
        int32_t shown[4] = {r[0], r[1], r[2], r[3]};
        int y = r[1] + step;
        for (int n = frames; n > 0; n--) {
            uint32_t t0 = game_time_get_time();
            buffer_copy_full(&under, game_win_back, 0, 0, r[0], r[1], wb->width, -wb->neg_height);
            buffer_draw_2(&win_pic, game_win_back, KEY, r[0], y, 1, 1);
            piece(SPR_LEFT, game_win_back, x_left, imax(y, min_top));
            piece(SPR_TOP, game_win_back, x_top, y);
            piece(SPR_TOP_RIGHT, game_win_back, x_top_right, y);
            piece(SPR_RIGHT, game_win_back, x_right, imax(y, min_top));
            frame_out(&iface_pic, strip, shown);
            y += step;
            buffer_set_clip(game_win_back, r);
            while (game_time_get_time() - t0 < transitions_hide_delay((uint32_t)word(FRAME_DELAY), word(WORD_A), word(WORD_B))) {}
        }
        if (word(PREFS) & PREF_SOUND) game_sound_fade(game_at(WHOOSH), FADE_MS);
        buffer_set_clip(game_win_back, game_at(WIN_BACK_FULL));
    }
    if (flags & 2) {
        struct game_buffer *ib = buf_of(iface());
        piece(SPR_MARK_OUT, ib, word(IFACE_SPOT), word(IFACE_SPOT + 4));
        int32_t panel[4] = {word(IFACE_PANEL), word(IFACE_PANEL + 4), word(IFACE_PANEL + 8), word(IFACE_PANEL + 12) + 0x64};
        *wordp(IFACE_SLID) = 0;
        buffer_set_clip(ib, panel);
        game_main_interface_restore_back(iface(), 0);
        iface_unclip();
        graphic_win_soft_update_2(iface());
    }
    *wordp(BUSY) = 0;
    buffer_dtor(&under);
    buffer_dtor(&iface_pic);
    buffer_dtor(&win_pic);
}

// ---- The scroll bar's slides ----------------------------------------------------------------------------------

// The scroll bar's column: the window's right part, from the right edge back past the top right piece.
static int bar_left(const int32_t *r) { return r[2] - sprite(SPR_RIGHT)->full_w - 0x20; }

// What the column covers on the console's map, copied into `under` (sized for it).
static void copy_map_under(struct game_buffer *under, const int32_t *r) {
    buffer_init(under, r[2] - r[0], r[3] - r[1], 0, 0);
    int32_t t[4] = {r[0], r[1], r[2], r[3]};
    struct game_win *cw = console_win();
    win_screen_to_client(cw, t);
    buffer_copy_full(buf_of(cw), under, t[0], t[1], 0, 0, under->width, -under->neg_height);
}

// The scroll bar of a list window comes out: the window's top right piece first comes down the column (the scroll
// slide preference, 0x9a6494's 0x80000), the bar's picture is built, and it slides out sideways from under the window
// (sliding windows); then the bar is drawn into the window, and the scroll bar is sized, placed and shown. Nothing
// happens for a bar already up.
static void UI_CDECL scroll_show(struct game_win *w, struct game_win *sc) {
    struct game_buffer bar, iface_pic, under;
    buffer_ctor(&bar);
    buffer_ctor(&iface_pic);
    buffer_ctor(&under);
    if (win_is_visible(sc)) goto out;
    int lim = transitions_min_top(*game_win_screen_w);
    int frames = transitions_scroll_frames(*game_net_multiplayer);
    struct game_buffer *wb = buf_of(w), *ib = buf_of(iface());
    int32_t r[4] = {wb->full[0], wb->full[1], wb->full[2], wb->full[3]};
    win_client_to_screen(w, r);
    int32_t r0[4] = {r[0], r[1], r[2], r[3]};
    buffer_init(&iface_pic, ib->width, -ib->neg_height, 0, 0);
    buffer_fill_all(&iface_pic, *game_default_key);
    win_update_window_to_buffer(iface(), &iface_pic);
    r[0] = bar_left(r);
    int32_t strip[4] = {r[0], 0, r[0] + (r[2] - r[0]), STRIP_H};
    win_client_to_screen(iface(), strip);
    copy_map_under(&under, r);
    if (lim <= r[1]) lim = r[1];
    int top = r[1] + 0xd;
    if (top >= lim) top = lim;
    r[1] = top;
    *wordp(SCROLL_STEP) = (lim - top) / frames;
    if (word(SCROLL_STEP) > 1) {
        buffer_set_clip(game_win_back, r);
        lim -= word(SCROLL_STEP);
        int x = r[2] - sprite(SPR_RIGHT)->full_w - 0x20;
        if ((word(PREFS_2) & PREF_SCROLL_SLIDE) && !*game_net_multiplayer) {
            *wordp(BUSY) = 1;
            for (int n = frames; n > 0; n--) {
                uint32_t t0 = game_time_get_time();
                piece(SPR_RIGHT, game_win_back, x, lim > r[1] ? lim : r[1]);
                frame_out(&iface_pic, strip, r);
                lim -= word(SCROLL_STEP);
                buffer_set_clip(game_win_back, r);
                wait_from(t0, (uint32_t)word(FRAME_DELAY) >> 1);
            }
            buffer_set_clip(game_win_back, game_at(WIN_BACK_FULL));
            *wordp(BUSY) = 0;
        }
        buffer_set_clip(wb, wb->full);
    }
    // The bar's picture: its middle tiled down to a whole number of tiles, the lower part under it, the top and bottom
    // pieces, and the window's top right piece.
    buffer_init(&bar, r[2] - r[0], r[3] - r[1], 0, 0);
    buffer_fill_all(&bar, KEY);
    struct game_sprite *top_s = sprite(SPR_BAR_TOP), *mid = sprite(SPR_BAR_MID), *bottom = sprite(SPR_BAR_BOTTOM);
    int tiles = (bar.neg_height + bottom->full_h + top_s->full_h + 0x2c) / mid->full_h * mid->full_h;
    int len = top_s->full_h - tiles + bottom->full_h;
    buffer_tile_2(&bar, mid, 0, 0, 0, 3, mid->full_w, len);
    buffer_tile_2(&bar, sprite(SPR_BAR_LOW), 0, len + 3, 0, len, sprite(SPR_BAR_LOW)->full_w, -(bar.neg_height + len));
    piece(SPR_BAR_TOP, &bar, 0, 3);
    piece(SPR_BAR_BOTTOM, &bar, 0, len - bottom->full_h + 3);
    piece(SPR_RIGHT, &bar, bar.width - sprite(SPR_RIGHT)->full_w, 0);
    buffer_set_clip(game_win_back, r);
    int side = transitions_scroll_side_step(*game_net_multiplayer);
    int sides = transitions_scroll_side_frames(*game_net_multiplayer);
    *wordp(SCROLL_SIDE) = side;
    int x = side + r[0] - 0x20;
    if (sliding()) {
        *wordp(BUSY) = 1;
        for (int n = sides; n > 0; n--) {
            uint32_t t0 = game_time_get_time();
            buffer_copy_full(&under, game_win_back, 0, 0, r[0], r[1], under.width, -under.neg_height);
            buffer_draw_2(&bar, game_win_back, KEY, x, r[1], 1, 1);
            frame_out(&iface_pic, strip, r);
            x += word(SCROLL_SIDE);
            buffer_set_clip(game_win_back, r);
            wait_from(t0, (uint32_t)word(FRAME_DELAY) >> 1);
        }
        buffer_set_clip(game_win_back, game_at(WIN_BACK_FULL));
        *wordp(BUSY) = 0;
    }
    buffer_draw_2(&bar, w ? wb : NULL, KEY, wb->width - bar.width, r[1] - r0[1], 1, 1);
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), sc, 0xc, 0x18, len - 10, 0);
    win_move(sc, wb->width - 0x2b, 0x15);
    UI_VCALL(void(UI_THIS *)(void *, int), sc, 4, 0);
out:
    buffer_dtor(&under);
    buffer_dtor(&iface_pic);
    buffer_dtor(&bar);
}

// The scroll bar goes back: it slides in sideways under the window (the scroll slide preference), then the window's
// top right piece goes back up the column (sliding windows, by the step scroll_show kept); then the column is painted
// out in the window, the bar's picture drawn where it stopped, and the scroll bar hidden. Nothing happens for a bar
// not up.
static void UI_CDECL scroll_hide(struct game_win *w, struct game_win *sc) {
    struct game_buffer bar, iface_pic, under;
    buffer_ctor(&bar);
    buffer_ctor(&iface_pic);
    buffer_ctor(&under);
    if (!win_is_visible(sc)) goto out;
    int min_top = transitions_min_top(*game_win_screen_w);
    struct game_buffer *wb = buf_of(w), *ib = buf_of(iface());
    int32_t r[4] = {wb->full[0], wb->full[1], wb->full[2], wb->full[3]};
    win_client_to_screen(w, r);
    int32_t r0[4] = {r[0], r[1], r[2], r[3]};
    buffer_init(&iface_pic, ib->width, -ib->neg_height, 0, 0);
    buffer_fill_all(&iface_pic, *game_default_key);
    win_update_window_to_buffer(iface(), &iface_pic);
    r[0] = bar_left(r);
    int32_t strip[4] = {r[0], 0, r[0] + (r[2] - r[0]), STRIP_H};
    win_client_to_screen(iface(), strip);
    copy_map_under(&under, r);
    // The bar as the window shows it.
    buffer_init(&bar, r[2] - r[0], r[3] - r[1], 0, 0);
    buffer_copy_full(wb, &bar, r[0] - r0[0], r[1] - r0[1], 0, 0, bar.width, -bar.neg_height);
    buffer_set_clip(game_win_back, r);
    int side = transitions_scroll_side_step(*game_net_multiplayer);
    int sides = transitions_scroll_side_frames(*game_net_multiplayer);
    int x = r[0] - side;
    *wordp(SCROLL_SIDE) = side;
    if ((word(PREFS_2) & PREF_SCROLL_SLIDE) && !*game_net_multiplayer) {
        *wordp(BUSY) = 1;
        for (int n = sides; n > 0; n--) {
            uint32_t t0 = game_time_get_time();
            buffer_copy_full(&under, game_win_back, 0, 0, r[0], r[1], under.width, -under.neg_height);
            buffer_draw_2(&bar, game_win_back, KEY, x, r[1], 1, 1);
            frame_out(&iface_pic, strip, r);
            x -= word(SCROLL_SIDE);
            buffer_set_clip(game_win_back, r);
            wait_from(t0, (uint32_t)word(FRAME_DELAY) >> 1);
        }
        buffer_set_clip(game_win_back, game_at(WIN_BACK_FULL));
        *wordp(BUSY) = 0;
    }
    x += word(SCROLL_SIDE);
    int ups = transitions_scroll_frames(*game_net_multiplayer);
    int y = word(SCROLL_STEP) + r[1];
    if (word(SCROLL_STEP) > 1) {
        buffer_set_clip(game_win_back, r);
        if (sliding()) {
            *wordp(BUSY) = 1;
            int lim = min_top - 13;
            for (int n = ups + 1; n > 0; n--) {
                uint32_t t0 = game_time_get_time();
                buffer_copy_full(&under, game_win_back, 0, 0, r[0], r[1], under.width, -under.neg_height);
                buffer_draw_2(&bar, game_win_back, KEY, x, y < lim ? y : lim, 1, 1);
                frame_out(&iface_pic, strip, r);
                y += word(SCROLL_STEP);
                buffer_set_clip(game_win_back, r);
                wait_from(t0, (uint32_t)word(FRAME_DELAY) >> 1);
            }
            buffer_set_clip(game_win_back, game_at(WIN_BACK_FULL));
            *wordp(BUSY) = 0;
        }
        buffer_set_clip(wb, wb->full);
    }
    for (int i = 0; i < 4; i++) r[i] -= r0[i & 1];
    buffer_set_clip(wb, r);
    graphic_win_fill(w, KEY);
    buffer_draw_2(&bar, w ? wb : NULL, KEY, x - r0[0], imax(y, r[1]) - r0[1], 1, 1);
    buffer_set_clip(wb, wb->full);
    UI_VCALL(void(UI_THIS *)(void *), sc, 8);
out:
    buffer_dtor(&under);
    buffer_dtor(&iface_pic);
    buffer_dtor(&bar);
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook transitions_hooks[] = {
    // mov ebp, esp; mov eax, [ebp+8]; test eax, eax; je
    UI_HOOK(0x45d2a0, iface_set_alert, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x85, 0xc0),
    UI_HOOK(0x45d2e0, iface_unregister, 0x33, 0xd2, 0xb8, 0xf0, 0xe7, 0x7a, 0x00),  // xor edx, edx; mov eax, 0x7ae7f0
    UI_HOOK(0x45d310, set_iface_mode, 0x56, 0x8b, 0xf1, 0x8b, 0x0d, 0x2c, 0x39, 0x7d, 0x00),  // push esi; mov esi, ecx; mov ecx, [0x7d392c]
    UI_HOOK(0x45d380, release_iface_mode, 0x55, 0x8b, 0xec, 0x51, 0x56, 0x57, 0x8b, 0x3d, 0x2c, 0x39, 0x7d, 0x00),
    UI_HOOK(0x45d440, slide_show, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x6d, 0x57, 0x65, 0x00),  // push -1; push handler
    UI_HOOK(0x45d970, slide_hide, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),        // mov eax, fs:0
    UI_HOOK(0x45dea0, scroll_show, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x45e540, scroll_hide, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
};

struct hook_module transitions_module = {"transitions", transitions_hooks, UI_HOOK_COUNT(transitions_hooks), NULL, NULL, -1};
