// The replay (ReplayWin, our name; neither reference has the class): the window show_replay (0x5adbf0, the menu's 0x60d and
// the game's end) opens over the whole screen to replay the bases' history on a small map of the planet. The game keeps that
// history as 8-byte records (replay_base, 0x5ade80: the kind, the faction, the turn, the square), written when a base is
// founded (0), changes hands (1) or is destroyed (2). The window steps through the turns on a timer (a tenth of a second a
// step, skipping turns with nothing in them), keeps a table of the bases standing (up to 512 markers: the square and the
// faction), and draws them by writing them into the game's own base table and letting a MapWin draw the planet. Since that
// overwrites the game, show_replay first saves it (as "Alpha Centauri Autosave 1" in the game's folder) and loads it back after.
// The replay stops at the current turn and waits for a key or a click (its input handlers, 0x5ad3b0..0x5ad440, end the window).
//
// The window is a GraphicWin (its Buffer at 0x444) with: a word at 0xa14 the run clears, the turn shown at 0xa18, the place in the
// records at 0xa1c, the markers at 0xa20, the caption ("Replay: 2150") at 0x2220, a MapWin at 0x2320 (its Win a virtual base), a
// FlatButton at 0x247a0 under the map (the label 0xdb), and the Time at 0x252ec. Vtable 0x66f8f0 (byte offsets): 0x00 the
// scalar destructor (0x5ae0b0), 0x30 on_redraw (draw, 0x5ad610), the input handlers; the Buffer's vtable 0x66f8e8 has the
// deleting destructor's thunk (0x5ae0e0) in slot 0.
//
// Rebuilt as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=replay gives it back. Checked with
// tests/scenes/replay.scene; each hooked function's plant is listed in the hook table.
//
// What stays with the original, and why (each is written below but not hooked):
// - the marker's faction set by square (0x5ad4c0), with its neighbours 0x5ad470 (a marker added) and 0x5ad500 (one removed):
//   nothing calls them (the timer's step inlines all three).
// - the destructor (0x5adf10) and the scalar destructor (0x5ae0b0) with its thunk: show_replay inlines the destructor's body, so
//   these are reached only when an exception unwinds its frame or through the vtable's slot 0 (nothing deletes the window on
//   the stack). show_replay calls the game's out-of-line destructor (0x5adf10), which does the inlined body's steps.
// - the input slots that are a lone `ret 8` (0x5ad3d0..0x5ad420): too short to hook, and nothing to plant.
// - the left click (0x5ad3b0, slot 0x4c), right click (0x5ad3c0, 0x58) and key (0x5ad440, 0x64) handlers, each the stop
//   (slot 0xe8): a scene's click, right click and Space over the replay end it without reaching them (a plant that left
//   them doing nothing changed no snap), so they stay the original's.
//
// Differences from the original that can't be seen: the exception frames are not reproduced. The window is made on this
// function's stack, as the original makes it on its own.
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/map.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"
#include "ui.h"

// ---- The object --------------------------------------------------------------------------------------------

enum { MARKERS = 0x200, MAPWIN_SIZE = 0x247a0 - 0x2320 };

struct replay_marker {
    int32_t x, y, faction;  // x below 0: the slot is free
};

struct game_replaywin {
    struct game_win win;                    // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;                 // 0x444
    GAME_PAD(0x9cc, 0xa14);
    int32_t started;                        // 0xa14: cleared by the run, read by nothing here
    int32_t turn;                           // 0xa18: the turn shown
    int32_t pos;                            // 0xa1c: the next record's offset in the game's replay records
    struct replay_marker markers[MARKERS];  // 0xa20
    char caption[0x100];                    // 0x2220
    uint8_t mapwin[MAPWIN_SIZE];            // 0x2320: a MapWin (its Win a virtual base)
    struct game_flat_button button;         // 0x247a0
    struct game_time time;                  // 0x252ec
};
GAME_AT(struct game_replaywin, buf, 0x444);
GAME_AT(struct game_replaywin, started, 0xa14);
GAME_AT(struct game_replaywin, markers, 0xa20);
GAME_AT(struct game_replaywin, caption, 0x2220);
GAME_AT(struct game_replaywin, mapwin, 0x2320);
GAME_AT(struct game_replaywin, button, 0x247a0);
GAME_AT(struct game_replaywin, time, 0x252ec);
_Static_assert(sizeof(struct game_replaywin) == 0x25314, "layout of the game's replay window");

// A replay record, as replay_base writes it.
struct replay_record {
    int8_t kind;     // 0 founded, 1 changed hands, 2 destroyed
    int8_t faction;
    int16_t turn, x, y;
};
_Static_assert(sizeof(struct replay_record) == 8, "a replay record");

enum { VTABLE_WIN = 0x66f8f0, VTABLE_BUF = 0x66f8e8 };
enum { VT_SHOW = 0x4, VT_REDRAW_WIN = 0x30, VT_RUN = 0xe4, VT_STOP = 0xe8, VT_REDRAW = 0xf8 };
// MapWin's fields the run sets (offsets in the MapWin).
enum { MW_FLAGS = 0x1dd70, MW_ZOOM = 0x1dd98, MW_CENTER_X = 0x1dd9c, MW_CENTER_Y = 0x1dda0, MW_CACHE = 0x4 };

enum {
    REPLAY_SIZE = 0x9469f8, REPLAY = 0x950324,
    TURN = 0x9a64d4, GAME_STATE = 0x9a64c0, UI_MODE = 0x68f21c,
    MAP_TILES = 0x94a30c, MAP_SIZE = 0x949884, MAP_W = 0x949870, MAP_H = 0x949874,
    BASES = 0x97d040, BASE_SIZE = 0x134, NUM_BASES = 0x9a64cc,
    NET_LANG = 0x9bc054,      // set: the captions are the network's own strings
    VIEW_SLOT = 0x9392b8, VIEW_X = 0x9392c0, VIEW_Y = 0x939340,
    TIME_CURRENT = 0x9b90d0,  // the Time whose callback is running
    FONT_BUTTONS = 0x7cfe8c, FRAME_OUTER = 0x78d690, FRAME_TITLE = 0x78d618,
    CAPTION_COLOR_A = 0x8c6e2c, CAPTION_COLOR_B = 0x8c6e30,
    TICK_CB = 0x5adbd0,       // the timer's callback, as the Time is given it
};

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret(*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static void *mapwin_win(struct game_replaywin *w) { return w->mapwin + (*(int32_t **)w->mapwin)[1]; }
static int32_t *mw_field(struct game_replaywin *w, uint32_t off) { return (int32_t *)(w->mapwin + off); }
// GraphicWin's set-up from a rectangle (0x5d50a0): the rectangle, a title, the flags, the parent and two more.
static void win_init_rect(void *win, struct ui_rect *r, int a, int flags, void *parent, int b, int c) {
    THIS_FN(int, 0x5d50a0, void *, struct ui_rect *, int, int, void *, int, int)(win, r, a, flags, parent, b, c);
}

// ---- The markers -------------------------------------------------------------------------------------------

static struct replay_marker *marker_at(struct game_replaywin *w, int x, int y) {
    for (int i = 0; i < MARKERS; i++)
        if (w->markers[i].x == x && w->markers[i].y == y) return &w->markers[i];
    return NULL;
}

// The faction of the marker on the square changed (0x5ad4c0; not hooked, see the header).
__attribute__((unused)) static void UI_THIS replay_marker_faction(struct game_replaywin *w, int x, int y, int faction) {
    struct replay_marker *m = marker_at(w, x, y);
    if (m) m->faction = faction;
}

// The markers written into the game's base table, the first free one's slot at a time: each a base of size 1 of its faction on
// its square, with the square's base flag set and its owner made the faction; first every square loses its flag bit 0, and
// after them the territory is worked out again.
static void UI_THIS replay_bases(struct game_replaywin *w) {
    *word(NUM_BASES) = 0;
    uint8_t *tile = *(uint8_t **)game_at(MAP_TILES);
    for (int i = 0; i < *word(MAP_SIZE); i++) *(uint32_t *)(tile + 8 + 0x2c * i) &= ~1u;
    uint8_t *base = game_at(BASES);
    for (int i = 0; i < MARKERS; i++) {
        struct replay_marker *m = &w->markers[i];
        if (m->x < 0) continue;
        *(int16_t *)base = (int16_t)m->x;
        *(int16_t *)(base + 2) = (int16_t)m->y;
        base[6] = 1;
        base[4] = (uint8_t)m->faction;
        game_bit_set(*(int16_t *)base, *(int16_t *)(base + 2), 1, 1);
        CDECL_FN(void, 0x591b10, int, int, int)(*(int16_t *)base, *(int16_t *)(base + 2), base[4]);
        base += BASE_SIZE;
        ++*word(NUM_BASES);
    }
    game_reset_territory();
}

// ---- Drawing -----------------------------------------------------------------------------------------------

// The window drawn: filled, framed, the caption's box and the caption, the markers put in the base table, then the map drawn.
static void UI_THIS replay_draw(struct game_replaywin *w) {
    graphic_win_fill(&w->win, 9);
    struct ui_rect r = {w->buf.full[0], w->buf.full[1], w->buf.full[2], w->buf.full[3]};
    buffer_box_sprite(&w->buf, &r.left, game_at(FRAME_OUTER));
    r.left += 4, r.top += 4, r.right -= 4;
    r.bottom = r.top + 0x14;
    buffer_box_sprite(&w->buf, &r.left, game_at(FRAME_TITLE));
    r.left += 3, r.top += 3, r.right -= 3, r.bottom -= 3;
    buffer_set_font(&w->buf, game_at(FONT_BUTTONS), NULL, NULL, NULL);
    buffer_set_text_color(&w->buf, *word(CAPTION_COLOR_A), *word(CAPTION_COLOR_B), 1, 1);
    buffer_write_cent_l_7(&w->buf, w->caption, &r.left, (int)strlen(w->caption));
    replay_bases(w);
    UI_VCALL(void(UI_THIS *)(void *), mapwin_win(w), VT_REDRAW_WIN);
}

// ---- Running -----------------------------------------------------------------------------------------------

// One step of the replay (the timer's): at the current turn it waits (and would end the window 50 steps past it); otherwise the
// records of the turn shown are applied to the markers, the caption shows the turn's year, the window is drawn, and the turn
// moves on to the next one with records (or the next turn when none are left).
static void UI_THIS replay_tick(struct game_replaywin *w) {
    int turn = *word(TURN);
    if (w->turn >= turn) {
        if (w->turn >= turn + 50) UI_VCALL(void(UI_THIS *)(void *), w, VT_STOP);
        return;
    }
    int next = w->turn + 1;
    while (w->pos < *word(REPLAY_SIZE)) {
        struct replay_record rec;
        memcpy(&rec, (uint8_t *)game_at(REPLAY) + w->pos, sizeof rec);
        if (rec.turn > w->turn) {
            next = rec.turn;
            break;
        }
        w->pos += 8;
        if (rec.turn != w->turn) continue;
        struct replay_marker *m;
        switch (rec.kind) {
        case 0:
            for (int i = 0; i < MARKERS; i++)
                if (w->markers[i].x < 0) {
                    w->markers[i] = (struct replay_marker){rec.x, rec.y, rec.faction};
                    break;
                }
            break;
        case 1:
            if ((m = marker_at(w, rec.x, rec.y))) m->faction = rec.faction;
            break;
        case 2:
            if ((m = marker_at(w, rec.x, rec.y))) *m = (struct replay_marker){-1, -1, -1};
            break;
        }
    }
    w->caption[0] = 0;
    strcat(w->caption, *word(NET_LANG) ? (char *)game_at(0x945e00) : "Replay: ");
    char year[0x50];
    snprintf(year, sizeof year, "%d", CDECL_FN(int, 0x5c89a0, int)(w->turn));
    strcat(w->caption, year);
    replay_bases(w);
    UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW);
    w->turn = next;
}

static void UI_CDECL replay_timer(struct game_replaywin *w) {
    if (w) replay_tick(w);
}

// The window run: the markers cleared, the window made the size of an 800 by 600 screen and centred, the map's zoom chosen so
// that the planet fits (the smaller of the two sides' fits), the caption "Replay", the MapWin set up between the caption and the
// button (flags 0x85010080, centred on the view's square), the button under it, the map shown, the turn and place reset, the
// timer started, and the window's modal run until it ends.
static void UI_THIS replay_run(struct game_replaywin *w) {
    w->started = 0;
    for (int i = 0; i < MARKERS; i++) w->markers[i] = (struct replay_marker){-1, -1, -1};
    struct ui_rect r = {0, 0, 800, 600};
    win_init_rect(&w->win, &r, 0, 0x1000000, NULL, 0, 0);
    win_center(&w->win);
    int zoom_w = (((r.right - r.left) * 2 / *word(MAP_W)) << 4) / 100 - 0x10;
    int zoom_h = (((r.bottom - r.top) * 2 / *word(MAP_H)) << 4) / 50 - 0x10;
    int zoom = zoom_w < zoom_h ? zoom_w : zoom_h;
    w->caption[0] = 0;
    strcat(w->caption, *word(NET_LANG) ? (char *)game_at(0x945dfc) : "Replay");
    r.left += 3, r.right -= 3;
    r.top += 0x17 + 3, r.bottom -= 0x17 + 3;
    THIS_FN(void, 0x470920, void *, struct ui_rect *, int, int)(w->mapwin, &r, 0, 0x20);
    win_init_rect(mapwin_win(w), &r, 0, 0x200020, w, 0, 0);
    *mw_field(w, MW_ZOOM) = zoom;
    *mw_field(w, MW_FLAGS) = (int32_t)0x85010080u;
    int slot = *word(VIEW_SLOT);
    *mw_field(w, MW_CENTER_X) = *word(VIEW_X + 4 * (uint32_t)slot);
    *mw_field(w, MW_CENTER_Y) = *word(VIEW_Y + 4 * (uint32_t)*word(VIEW_SLOT));
    r.top = r.bottom + 3;
    r.bottom = r.top + 0x14;
    THIS_FN(void, 0x607210, void *, char *, int, int, int, int, int, void *, int)(&w->button, game_label(0xdb), -1, r.left, r.top,
                                                                                    r.right - r.left, r.bottom - r.top, w, 0);
    button_set_text_color((struct game_button *)&w->button, 0x41, -1, 1, 1);
    uint8_t *b = (uint8_t *)&w->button;
    *(uint32_t *)(b + 0xac8) = game_va(0x78d960);
    *(uint32_t *)(b + 0xacc) = game_va(0x78d9b0);
    *(uint32_t *)(b + 0xad0) = game_va(0x78d9b0);
    buffer_set_font((struct game_buffer *)(b + 0x444), game_at(FONT_BUTTONS), NULL, NULL, NULL);
    UI_VCALL(void(UI_THIS *)(void *), &w->button, VT_REDRAW);
    UI_VCALL(void(UI_THIS *)(void *, int), mapwin_win(w), VT_SHOW, 0);
    *mw_field(w, MW_FLAGS) |= 0x2000000;
    w->turn = 0;
    w->pos = 0;
    *(void **)game_at(TIME_CURRENT) = &w->time;
    time_start(&w->time, (void *)(uintptr_t)game_va(TICK_CB), w, 100, 5);
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), w, VT_RUN, 0, 0, 0);
    *word(TIME_CURRENT) = 0;
}

// show_replay (0x5adbf0): the window built on the stack, the game saved (the replay overwrites its bases), the editor's view
// flag set, the replay run; then the window and its map closed (the map's cache freed), the screen drawn, the game loaded back,
// the input flushed, and the window taken apart.
static void UI_CDECL replay_show(void) {
    _Alignas(16) uint8_t store[sizeof(struct game_replaywin)];
    struct game_replaywin *w = (struct game_replaywin *)store;
    graphic_win_ctor(&w->win);
    THIS_FN(void *, 0x4626e0, void *, int)(w->mapwin, 1);
    flat_button_ctor(&w->button);
    time_ctor(&w->time);
    *(uint32_t *)w = game_va(VTABLE_WIN);
    *(uint32_t *)&w->buf = game_va(VTABLE_BUF);
    *word(UI_MODE) = 2;
    CDECL_FN(int, 0x5a94f0, const char *)("Alpha Centauri Autosave 1");
    *word(GAME_STATE) |= 0x80;
    replay_run(w);
    graphic_win_close(&w->win);
    game_map_win_close(w->mapwin);
    if (*mw_field(w, MW_CACHE)) {
        game_free(*(void **)mw_field(w, MW_CACHE));
        *mw_field(w, MW_CACHE) = 0;
    }
    game_do_all_draws();
    CDECL_FN(int, 0x5a9760, const char *, int)("Alpha Centauri Autosave 1.SAV", 0);
    game_flush_input();
    *word(UI_MODE) = 0;
    THIS_FN(void, 0x5adf10, void *)(w);
}

// A replay record added (0x5ade80, replay_base): the event logged ("Replay Base" with the square and faction, "Replay Base Info"
// with the turn, the kind and the records' size), then the record written after the last.
static void UI_CDECL replay_base(int kind, int x, int y, int faction) {
    game_log_say("Replay Base", x, y, faction);
    game_log_say("Replay Base Info", *word(TURN), kind, *word(REPLAY_SIZE));
    struct replay_record rec = {(int8_t)kind, (int8_t)faction, (int16_t)*word(TURN), (int16_t)x, (int16_t)y};
    memcpy((uint8_t *)game_at(REPLAY) + *word(REPLAY_SIZE), &rec, sizeof rec);
    *word(REPLAY_SIZE) += 8;
}

// ---- The input handlers -----------------------------------------------------------------------------------

// The Close button under the map (0x5ad430, on_button_clicked, slot 0xb0) ends the window by its stop (slot 0xe8).
static void UI_THIS replay_on_button(struct game_replaywin *w, int id) {
    (void)id;
    UI_VCALL(void(UI_THIS *)(void *), w, VT_STOP);
}

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec

// Each hooked function with the plant (a wrong value) that changed snaps of tests/scenes/replay.scene.
static const struct hook replay_hooks[] = {
    // The window not stopped (closed: the replay still up, the game not loaded back).
    UI_HOOK(0x5ad430, replay_on_button, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),  // mov eax, [ecx]; call [eax+0xe8]
    // Not hooked (see the header): nothing calls it.
    // UI_HOOK(0x5ad4c0, replay_marker_faction, PROLOGUE, 0x56, 0x8b, 0x75, 0x0c),
    // The markers written with the next faction (replay and on: the map's colours, the base table).
    UI_HOOK(0x5ad560, replay_bases, 0xa1, 0x0c, 0xa3, 0x94, 0x00),  // mov eax, [0x94a30c]
    // The caption not drawn (replay).
    UI_HOOK(0x5ad610, replay_draw, PROLOGUE, 0x83, 0xec, 0x10),
    // The zoom one step larger (replay: the planet drawn bigger).
    UI_HOOK(0x5ad720, replay_run, PROLOGUE, 0x83, 0xec, 0x10),
    // The turn set one past the next record's (replay and on: a record skipped, the markers and caption).
    UI_HOOK(0x5ad9e0, replay_tick, PROLOGUE, 0x83, 0xec, 0x5c),
    // The steps stopped after turn 3 (replay and on).
    UI_HOOK(0x5adbd0, replay_timer, PROLOGUE, 0x8b, 0x4d, 0x08),
    // The saved game not loaded back (closed: the replay's bases and factions left in the game).
    UI_HOOK(0x5adbf0, replay_show, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    // The record's x two squares off (replay and on: a marker moved).
    UI_HOOK(0x5ade80, replay_base, PROLOGUE, 0x83, 0xec, 0x08),
    // Not hooked (see the header): reached only by an exception's unwinding or a delete through slot 0.
    // UI_HOOK(0x5adf10, replay_dtor, PROLOGUE, 0x6a, 0xff, 0x68, 0x42, 0x24, 0x66, 0x00),
    // UI_HOOK(0x5ae0b0, replay_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1),
};

struct hook_module replay_module = {"replay", replay_hooks, UI_HOOK_COUNT(replay_hooks), NULL, NULL, -1};
