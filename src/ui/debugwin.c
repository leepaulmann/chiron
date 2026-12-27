// The network debug window: a small GraphicWin (0x9b22f0, 150 by 300 at the Console window's top left) that lists the NetDaemon's
// (0x93cd90) host and local player ids and, for each of its 16 player records that is in use, the slot number and name, the
// guaranteed-message count, the sending count, the average and last reply times and the record's flags byte, in black Times New
// Roman 10 on white. Typing the game's word "mdebug" (the cheat ring in winplumb.c's on_char) shows it or hides it; while it exists
// a Time redraws it every second, so the numbers follow the daemon's.
//
// The object (0xa68 bytes): the Win, its Buffer at 0x444, the Font at 0xa14, the daemon at 0xa3c and the Time at 0xa40. The window's
// vtable is 0x66fa88 (slot 0 the deleting destructor, slot 0x30 the draw) and the Buffer part's 0x66fa80.
//
// Rebuilt from terranx.exe 2.0's disassembly as one class (see "Rebuilding a screen" in CLAUDE.md): the constructor 0x5c97f0 (run by
// the static initializer 0x5c97c0, statinit.c's, inside the entry point, after hooks_apply), init 0x5c9860 (system_init, frontend.c), the Time's
// callback 0x5c9900 and the draw 0x5c9920. CHIRON_SKIP=debugwin gives them back. Checked by tests/scenes/debugwin.scene, which
// shows the window with an `open` entry, pokes the daemon's ids and records, and snaps after the Time's redraw.
//
// The class's close 0x5c98e0 (it only clears the daemon pointer), the destructor 0x5c9e00, the deleting destructor 0x5c9e80 and the
// Buffer part's thunk 0x5c9eb0 run only at exit; they are hooked too and checked by scene.c's `host life_cw`, which runs them on a
// scratch window built by the constructor and records its fields. The redraw forwarder 0x5c98f0, which nothing
// references, is hooked in uilife2.c and checked there against a recorder vtable.
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the names are our own.
#include "debugwin.h"

#include <stdio.h>
#include <string.h>

#include "../engine/button.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"
#include "ui.h"

// ---- The object -------------------------------------------------------------------------------------------

struct game_debugwin {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    struct font font;        // 0xa14
    uint8_t *daemon;         // 0xa3c: the NetDaemon whose words are shown (0 before init and after the close)
    struct game_time time;   // 0xa40: the redraw every second
};
GAME_AT(struct game_debugwin, buf, 0x444);
GAME_AT(struct game_debugwin, font, 0xa14);
GAME_AT(struct game_debugwin, daemon, 0xa3c);
GAME_AT(struct game_debugwin, time, 0xa40);
_Static_assert(sizeof(struct game_debugwin) == 0xa68, "layout of the game's debug window");

enum {
    VTABLE = 0x66fa88,
    VTABLE_BUF = 0x66fa80,
    VT_REDRAW = 0xf8,
    F_SHADOW = 0xa0,  // the Win's word init sets to its third argument (system_init gives the shadow colour table)
    TICK = 0x5c9900,  // the Time's callback, by its game address as the original stores it
    DTOR = 0x5c9e00, DELETE = 0x5c9e80, TIME_DTOR = 0x616200, FONT_DTOR = 0x618ee0, GW_DTOR = 0x5d4dd0, OP_DELETE = 0x64557f,
    FACE = 0x691e80,  // "Times New Roman"
    L_HOST = 0x691e90, L_LOCAL = 0x691e9c, L_GUARANTEED = 0x691ea8, L_SENDING = 0x691ebc, L_REPLY = 0x691ec8,
    L_LAST = 0x691ee0, L_FLAGS = 0x691eec,
    DOT = 0x6867e0,    // ". "
    SPACE = 0x682820,  // " "
    // The daemon's words.
    D_LOCAL = 0x760, D_HOST = 0x764,
    D_RECORDS = 0x154, RECORDS = 16, RECORD_SIZE = 0x58,
    R_GUARANTEED = 0x4, R_SENDING = 0x8, R_REPLY = 0xc, R_LAST = 0x10, R_FLAGS = 0x14, R_NAME = 0x15,
};

static const char *str(uint32_t addr) { return game_at(addr); }
static int32_t word_at(const uint8_t *p, int off) {
    int32_t v;
    memcpy(&v, p + off, 4);
    return v;
}

// ---- Pure parts --------------------------------------------------------------------------------------------

void debugwin_line(char *out, const char *label, int32_t value) {
    char num[0x50];
    snprintf(num, sizeof num, "%d", (int)value);
    out[0] = 0;
    strcat(out, label);
    strcat(out, num);
}

void debugwin_heading(char *out, int slot, const char *dot, const char *space) {
    snprintf(out, 0x50, "%d", slot);
    strcat(out, dot);
    strcat(out, space);
}

int debugwin_first_row(int line_height) { return 3 + line_height + line_height * 3 / 2; }

// ---- The class ---------------------------------------------------------------------------------------------

// 0x5c97f0: the members built (the GraphicWin, the Font, the Time), the vtables set and no daemon.
static struct game_debugwin *UI_THIS debugwin_ctor(struct game_debugwin *d) {
    graphic_win_ctor(&d->win);
    font_ctor(&d->font);
    time_ctor(&d->time);
    *(uint32_t *)d = VTABLE;
    *(uint32_t *)&d->buf = VTABLE_BUF;
    d->daemon = NULL;
    return d;
}

// 0x5c9860: the window made (150 by 300 at the parent's top left, flags 0x1000002) for the daemon; then its shadow word, the font and
// a white fill, and the Time started (every 1000 ms, resolution 5). The answer is GraphicWin_init's, 0 when it worked.
static int UI_THIS debugwin_init(struct game_debugwin *d, uint8_t *daemon, struct game_win *parent, void *shadow) {
    d->daemon = daemon;
    int r = graphic_win_init(&d->win, 0, 0, 0x96, 0x12c, NULL, 0x1000002, parent, NULL, NULL);
    if (r) return r;
    *(void **)((uint8_t *)d + F_SHADOW) = shadow;
    font_init(&d->font, str(FACE), 10, 0);
    graphic_win_fill(&d->win, 0);
    time_start(&d->time, game_at(TICK), d, 1000, 5);
    return 0;
}

// 0x5c9900: the Time's callback, the window redrawn (slot 0xf8) when there is one.
static void UI_CDECL debugwin_tick(struct game_debugwin *d) {
    if (d) UI_VCALL(void(UI_THIS *)(void *), d, VT_REDRAW);
}

static int write_line(struct game_buffer *b, const char *s, int x, int y) {
    return buffer_write_l_3(b, s, x, y, (int)strlen(s));
}

// 0x5c9920 (slot 0x30): the window drawn. The font set, the colours (0xff on -1, both flags 1), a fill with 0; Host ID at (3, 3),
// Local ID a line lower, then a line and a half lower each player record in use (its first word non-zero): the heading at x 3, the
// name where the heading ended, then five lines indented to where the heading ended, each a line lower than the last.
static void UI_THIS debugwin_draw(struct game_debugwin *d) {
    struct game_buffer *b = &d->buf;
    char line[0x100];
    buffer_set_font(b, &d->font, NULL, NULL, NULL);
    buffer_set_text_color(b, 0xff, -1, 1, 1);
    graphic_win_fill(&d->win, 0);
    debugwin_line(line, str(L_HOST), word_at(d->daemon, D_HOST));
    write_line(b, line, 3, 3);
    int h = buffer_text_line_height(b);
    debugwin_line(line, str(L_LOCAL), word_at(d->daemon, D_LOCAL));
    write_line(b, line, 3, 3 + h);
    int y = debugwin_first_row(h);
    for (int i = 0; i < RECORDS; i++) {
        const uint8_t *r = d->daemon + D_RECORDS + i * RECORD_SIZE;
        if (!word_at(r, 0)) continue;
        debugwin_heading(line, i, str(DOT), str(SPACE));
        int x = write_line(b, line, 3, y);
        write_line(b, (const char *)r + R_NAME, x, y);
        y += buffer_text_line_height(b);
        static const struct { uint32_t label; int off; } rows[] = {
            {L_GUARANTEED, R_GUARANTEED}, {L_SENDING, R_SENDING}, {L_REPLY, R_REPLY}, {L_LAST, R_LAST}};
        for (int k = 0; k < 4; k++) {
            debugwin_line(line, str(rows[k].label), word_at(r, rows[k].off));
            write_line(b, line, x, y);
            y += buffer_text_line_height(b);
        }
        debugwin_line(line, str(L_FLAGS), r[R_FLAGS]);
        write_line(b, line, x, y);
        y += buffer_text_line_height(b);
    }
}

// 0x5c98e0: the close (system_close's, at exit): the daemon let go. The window itself is put away by the destructor.
static void UI_THIS debugwin_close(struct game_debugwin *d) { d->daemon = NULL; }

// 0x5c9e00: the destructor: the vtables set back, no daemon, then the Time, the Font and the GraphicWin taken apart, by
// their game addresses as the original calls them.
static void UI_THIS debugwin_dtor(struct game_debugwin *d) {
    typedef void(UI_THIS * dtor_fn)(void *);
    *(uint32_t *)d = VTABLE;
    *(uint32_t *)&d->buf = VTABLE_BUF;
    d->daemon = NULL;
    ((dtor_fn)game_at(TIME_DTOR))(&d->time);
    ((dtor_fn)game_at(FONT_DTOR))(&d->font);
    ((dtor_fn)game_at(GW_DTOR))(&d->win);
}

// 0x5c9e80: the deleting destructor (vtable slot 0): the destructor, then operator delete when bit 0 of the flags is set.
static struct game_debugwin *UI_THIS debugwin_delete(struct game_debugwin *d, int flags) {
    ((void(UI_THIS *)(void *))game_at(DTOR))(d);
    if (flags & 1) ((void(UI_CDECL *)(void *))game_at(OP_DELETE))(d);
    return d;
}

// 0x5c9eb0: the Buffer part's deleting destructor, `this` moved back from the Buffer (0x444) to the window.
static struct game_debugwin *UI_THIS debugwin_delete_buf(uint8_t *buf, int flags) {
    return ((struct game_debugwin * (UI_THIS *)(void *, int)) game_at(DELETE))(buf - 0x444, flags);
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook debugwin_hooks[] = {
    UI_HOOK(0x5c97f0, debugwin_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x06, 0x2b, 0x66, 0x00),  // ...; push -1; push 0x662b06
    UI_HOOK(0x5c9860, debugwin_init, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),                        // ...; push esi; mov esi, ecx
    UI_HOOK(0x5c9900, debugwin_tick, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),                        // ...; mov ecx, [ebp+8]
    UI_HOOK(0x5c9920, debugwin_draw, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xf0, 0x02, 0x00, 0x00),      // ...; sub esp, 0x2f0
    UI_HOOK(0x5c98e0, debugwin_close, 0xc7, 0x81, 0x3c, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00),  // mov dword [ecx+0xa3c], 0
    UI_HOOK(0x5c9e00, debugwin_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xe6, 0x2a, 0x66, 0x00),  // ...; push -1; push 0x662ae6
    UI_HOOK(0x5c9e80, debugwin_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),                        // ...; push esi; mov esi, ecx
    UI_HOOK(0x5c9eb0, debugwin_delete_buf, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),                  // sub ecx, 0x444
};

struct hook_module debugwin_module = {"debugwin", debugwin_hooks, UI_HOOK_COUNT(debugwin_hooks), NULL, NULL, -1};
