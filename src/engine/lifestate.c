// Scene host steps that run toolkit objects the game reaches only at start, at exit or not at all through their lives on
// scratch objects, by the game's addresses, and put what they leave in a state region (as mfile, pal_cycle and model_life
// in scene.c do). Both snapcheck modes run the same step, so the original's functions run in one and Chiron's in the other.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "code.h"
#include "game.h"

#define STD __attribute__((stdcall))
#define THIS __attribute__((thiscall))

void scene_live_state(const char *name, const void *p, size_t size);  // scene.c

static uint32_t fnv(uint32_t h, const void *p, size_t n) {
    for (size_t i = 0; p && i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 16777619u;
    return h;
}

// Each slot of a state region also goes to the log, to tell which step of a host step differs.
static void log_slots(const char *name, const uint32_t *v, int n) {
    for (int i = 0; i < n; i++) fprintf(stderr, "chiron: %s slot %d %08x\n", name, i, v[i]);
}

// A word of the import table swapped for a recorder, and put back.
static uint32_t *import_slot(uint32_t addr) { return (uint32_t *)game_at(addr); }

// ---- `mci_life 0`: the MCI movie device (src/ui/movie.c, 0x5ffd80..0x600390) ----------------------------------------
//
// Chiron's winmm has no MCI, so the device's opens fail and nothing past them runs. This step swaps mciSendCommandA,
// GetPaletteEntries, SetWindowLongA, MoveWindow, DefWindowProcA, CallWindowProcA, GetDC, ReleaseDC and BitBlt in the import
// table for recorders that answer as a working MCI would (or fail at a chosen call), and runs a scratch device through its
// constructor, opens (no name, no Win, a refused open, a good one), play (refused at the window and at the play, then good),
// the playing test, the position query, the window procedure with each message it handles, the two mouse forwarders, the
// paint, stop and close. Each call's arguments (only the parameter-block fields the original sets) and the device's fields
// after each step are hashed into a state region `mci`, one slot a step, so a plant shows in its step's slot. The game's
// palette is set again afterwards, since the play sets the movie's.

enum {
    IMP_MCI_SEND = 0x66937c, IMP_GET_PAL_ENTRIES = 0x6690a0, IMP_SET_WINDOW_LONG = 0x6692d8, IMP_MOVE_WINDOW = 0x669324,
    IMP_DEF_WINDOW_PROC = 0x6692b0, IMP_CALL_WINDOW_PROC = 0x6692ac, IMP_GET_DC = 0x66927c, IMP_RELEASE_DC = 0x669280,
    IMP_BIT_BLT = 0x669054,
    MCI_CURRENT = 0x9b8190, MCI_HWND = 0x9b8194, GAME_HWND = 0x9b7b28, GAME_DC = 0x9b7b2c, GAME_PALETTE = 0x94c590,
    MCI_WNDPROC = 0x5ffec0,
    FAKE_HWND = 0x4d430000, FAKE_HPAL = 0x4d438000, FAKE_DC = 0x4d43c000, OLD_PROC = 0x4d43e000,
};

static uint32_t mci_state[48];
static int mci_slot;
static uint32_t mci_h;      // the running hash of the calls made in the current step
static int mci_fail_at;     // the mciSendCommand call (counted from 1 in the step) that fails, 0 none
static int mci_calls;
static int mci_no_dc;       // GetDC answers 0

// A window handle as a token: the game's own window, the movie's made-up window, or something else.
static uint32_t tok(uint32_t v) {
    if (v == 0) return 0;
    if (v == *(uint32_t *)game_at(GAME_HWND)) return 1;
    if (v == *(uint32_t *)game_at(GAME_DC)) return 2;
    if ((v & 0xffff0000u) == 0x4d430000u) return v;
    return 3;
}
static void note(uint32_t v) { mci_h = (mci_h ^ v) * 16777619u; }
static void note_str(const char *s) { mci_h = fnv(mci_h, s, s ? strlen(s) : 0); }

static uint32_t STD rec_mci(unsigned id, unsigned msg, uint32_t flags, uint32_t *p) {
    mci_calls++;
    note(0x1000 + msg), note(id), note(flags);
    switch (msg) {
    case 0x803:  // open: type, element, style and parent are set
        note_str((const char *)(uintptr_t)p[2]), note_str((const char *)(uintptr_t)p[3]), note(p[5]), note(tok(p[6]));
        break;
    case 0x841: note(p[2]); break;           // window: show
    case 0x806: note(p[0]), note(p[1]), note(p[2]); break;  // play: callback, from, to
    case 0x814: note(p[2]); break;           // status: item
    case 0x842: note(p[1]), note(p[2]), note(p[3]), note(p[4]); break;  // put: the rectangle
    }
    if (mci_calls == mci_fail_at) return 0x113;
    switch (msg) {
    case 0x803: p[1] = 0x2a; break;
    case 0x814: p[1] = p[2] == 0x4001 ? FAKE_HWND : p[2] == 0x4004 ? FAKE_HPAL : p[2] == 2 ? 1234 : 7; break;
    case 0x843: p[1] = 0, p[2] = 0, p[3] = 160, p[4] = 120; break;
    }
    return 0;
}
static unsigned STD rec_get_pal_entries(uint32_t hpal, unsigned start, unsigned n, uint8_t *out) {
    note(0x2000), note(tok(hpal)), note(start), note(n);
    for (unsigned i = 0; i < n * 4; i++) out[i] = (uint8_t)(i * 37 + 11);
    return n;
}
static long STD rec_set_window_long(uint32_t hwnd, int idx, long v) {
    note(0x2100), note(tok(hwnd)), note((uint32_t)idx), note((uint32_t)v == (uint32_t)game_va(MCI_WNDPROC) ? 1 : (uint32_t)v);
    return OLD_PROC;
}
static int STD rec_move_window(uint32_t hwnd, int x, int y, int w, int h, int repaint) {
    note(0x2200), note(tok(hwnd)), note(x), note(y), note(w), note(h), note(repaint);
    return 1;
}
static long STD rec_def_window_proc(uint32_t hwnd, unsigned msg, uint32_t wp, long lp) {
    note(0x2300), note(tok(hwnd)), note(msg), note(wp), note((uint32_t)lp);
    return 0x55;
}
static long STD rec_call_window_proc(uint32_t proc, uint32_t hwnd, unsigned msg, uint32_t wp, long lp) {
    note(0x2400), note(proc), note(tok(hwnd)), note(msg), note(wp), note((uint32_t)lp);
    return 0x66;
}
// The game window's own DC is passed on to Windows unrecorded: the Win class's DC helpers (0x5ec690, 0x5ec6f0) ask for
// it through the import table in the original's run and through the pointer Chiron bound at start in Chiron's.
static uint32_t real_get_dc, real_release_dc;
static uint32_t STD rec_get_dc(uint32_t hwnd) {
    if (tok(hwnd) == 1) return ((uint32_t(STD *)(uint32_t))(uintptr_t)real_get_dc)(hwnd);
    note(0x2500), note(tok(hwnd));
    return mci_no_dc ? 0 : FAKE_DC;
}
static int STD rec_release_dc(uint32_t hwnd, uint32_t dc) {
    if (tok(hwnd) == 1) return ((int(STD *)(uint32_t, uint32_t))(uintptr_t)real_release_dc)(hwnd, dc);
    note(0x2600), note(tok(hwnd)), note(tok(dc));
    return 1;
}
static int STD rec_bit_blt(uint32_t dc, int x, int y, int w, int h, uint32_t src, int sx, int sy, uint32_t rop) {
    note(0x2700), note(tok(dc)), note(x), note(y), note(w), note(h), note(tok(src)), note(sx), note(sy), note(rop);
    return 1;
}

// The step's slot: the calls' hash, the answer and the device's fields (the Palette's colours only: its serial counts).
static void mci_end(const uint8_t *m, uint32_t answer) {
    uint32_t h = mci_h;
    h = fnv(h, &answer, 4);
    h = fnv(h, m, 0x10);                     // flags, id, window, palette handle
    h = fnv(h, m + 0x10, 0x400);             // the Palette's colours
    h = fnv(h, m + 0x464, 0x47c - 0x464);    // old procedure, Win, place and size
    uint32_t cur = *(uint32_t *)game_at(MCI_CURRENT);
    uint32_t cur_tok = cur == (uint32_t)(uintptr_t)m ? 1 : cur ? 2 : 0;
    h = fnv(h, &cur_tok, 4);
    h = fnv(h, &mci_calls, 4);
    if (mci_slot < 48) mci_state[mci_slot++] = h;
    mci_h = 2166136261u, mci_calls = 0, mci_fail_at = 0, mci_no_dc = 0;
}

int scene_mci_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static uint8_t dev[0x480] __attribute__((aligned(16)));
    static uint8_t win[0x40];  // a stand-in Win: the open only stores it
    typedef void *(THIS * ctor_fn)(void *);
    typedef void(THIS * void_fn)(void *);
    typedef int(THIS * int_fn)(void *);
    typedef int(THIS * open_fn)(void *, const char *, void *, int, int);
    typedef long(STD * proc_fn)(uint32_t, unsigned, uint32_t, long);
    typedef long(__attribute__((cdecl)) * fwd_fn)(int, int, int, int, int);
    static const uint32_t slots[] = {IMP_MCI_SEND,     IMP_GET_PAL_ENTRIES, IMP_SET_WINDOW_LONG,
                                     IMP_MOVE_WINDOW,  IMP_DEF_WINDOW_PROC, IMP_CALL_WINDOW_PROC,
                                     IMP_GET_DC,       IMP_RELEASE_DC,      IMP_BIT_BLT};
    const uint32_t recs[] = {(uint32_t)(uintptr_t)rec_mci,          (uint32_t)(uintptr_t)rec_get_pal_entries,
                             (uint32_t)(uintptr_t)rec_set_window_long, (uint32_t)(uintptr_t)rec_move_window,
                             (uint32_t)(uintptr_t)rec_def_window_proc, (uint32_t)(uintptr_t)rec_call_window_proc,
                             (uint32_t)(uintptr_t)rec_get_dc,       (uint32_t)(uintptr_t)rec_release_dc,
                             (uint32_t)(uintptr_t)rec_bit_blt};
    uint32_t saved[9];
    real_get_dc = *import_slot(IMP_GET_DC), real_release_dc = *import_slot(IMP_RELEASE_DC);
    for (int i = 0; i < 9; i++) saved[i] = *import_slot(slots[i]), *import_slot(slots[i]) = recs[i];
    uint32_t saved_cur = *(uint32_t *)game_at(MCI_CURRENT), saved_hwnd = *(uint32_t *)game_at(MCI_HWND);

    memset(mci_state, 0, sizeof mci_state);
    mci_slot = 0, mci_h = 2166136261u, mci_calls = 0, mci_fail_at = 0, mci_no_dc = 0;
    memset(dev, 0x5a, sizeof dev);
    void *m = dev;
    open_fn open = (open_fn)game_at(0x5fff90);
    int_fn play = (int_fn)game_at(0x6001e0), playing = (int_fn)game_at(0x600320), position = (int_fn)game_at(0x6002f0);
    void_fn close = (void_fn)game_at(0x5ffdb0), stop = (void_fn)game_at(0x600270), paint = (void_fn)game_at(0x600330);
    proc_fn proc = (proc_fn)game_at(MCI_WNDPROC);
    fwd_fn fwd_key = (fwd_fn)game_at(0x5ffe40), fwd_click = (fwd_fn)game_at(0x5ffe80);
    const char *path = "movies\\scene.avi";

    ((ctor_fn)game_at(0x5ffd80))(m);
    mci_end(dev, 0);
    mci_end(dev, (uint32_t)open(m, NULL, win, 10, 20));
    mci_end(dev, (uint32_t)open(m, path, NULL, 10, 20));
    mci_fail_at = 1;
    mci_end(dev, (uint32_t)open(m, path, win, 30, 40));
    mci_end(dev, (uint32_t)open(m, path, win, 50, 60));
    mci_end(dev, (uint32_t)playing(m));
    mci_fail_at = 1;
    mci_end(dev, (uint32_t)play(m));
    mci_fail_at = 2;
    mci_end(dev, (uint32_t)play(m));
    mci_end(dev, (uint32_t)play(m));
    mci_end(dev, (uint32_t)playing(m));
    mci_end(dev, (uint32_t)position(m));
    mci_end(dev, (uint32_t)proc(FAKE_HWND, 0x100, 0x41, 0x10002));
    mci_end(dev, (uint32_t)proc(FAKE_HWND, 0x201, 1, 0x50006));
    mci_end(dev, (uint32_t)proc(FAKE_HWND, 0x20, 2, 3));
    mci_end(dev, (uint32_t)proc(FAKE_HWND, 0x3b9, 1, 0x2a));
    mci_end(dev, (uint32_t)playing(m));
    mci_end(dev, (uint32_t)fwd_key(0, 0x41, 0, 5, 6));
    mci_end(dev, (uint32_t)fwd_key(0, 0x42, 1, 0x12345, 0x6789a));
    mci_end(dev, (uint32_t)fwd_click(0, 0, 0x10007, 0x20008, 3));
    mci_end(dev, (uint32_t)fwd_click(0, 1, 9, 10, 4));
    paint(m);
    mci_end(dev, 0);
    mci_no_dc = 1;
    paint(m);
    mci_end(dev, 0);
    stop(m);
    mci_end(dev, 0);
    stop(m);
    mci_end(dev, 0);
    mci_end(dev, (uint32_t)proc(FAKE_HWND, 0x3b9, 1, 0x2a));
    mci_end(dev, (uint32_t)proc(FAKE_HWND, 0x20, 2, 3));
    mci_end(dev, (uint32_t)open(m, path, win, 70, 80));
    mci_end(dev, (uint32_t)play(m));
    close(m);
    mci_end(dev, 0);
    close(m);
    mci_end(dev, 0);
    *(uint32_t *)(dev + 0x468) = 0;  // a paint with no Win does nothing
    paint(m);
    mci_end(dev, 0);

    for (int i = 0; i < 9; i++) *import_slot(slots[i]) = saved[i];
    *(uint32_t *)game_at(MCI_CURRENT) = saved_cur, *(uint32_t *)game_at(MCI_HWND) = saved_hwnd;
    ((int_fn)game_at(0x5fe460))(game_at(GAME_PALETTE));
    log_slots("mci", mci_state, (int)(sizeof mci_state / 4));
    scene_live_state("mci", mci_state, sizeof mci_state);
    return mci_slot;
}

// ---- `text_life 0`: the Text closes (src/engine/textfile.c) -------------------------------------------------------------
//
// text_close (0x5fd530), Text's shutdown (0x5fd970) and close (0x5fd9d0): in a game the reader's next open writes over
// what they leave, so this step runs them on a scratch Text (made by the game's init, 0x5fd880, opened on alphax.txt's
// #RULES by 0x5fda00 and read a line by 0x5fdc10) and on the global Text (text_open 0x5fd550), and hashes the answers and
// the fields after each call (the name and found path, the cursor as an offset in the line, which pointers are set, the
// line) into a state region `text_life`, one slot a step.
static uint32_t text_state[16];
static int text_slot;
static void text_note(const uint8_t *t, uint32_t answer) {
    uint32_t h = fnv(2166136261u, &answer, 4);
    h = fnv(h, t, 0x150);  // name and path
    uint32_t cursor = *(uint32_t *)(t + 0x150), file = *(uint32_t *)(t + 0x154);
    uint32_t line = *(uint32_t *)(t + 0x158), item = *(uint32_t *)(t + 0x15c);
    uint32_t v[4] = {cursor && line ? cursor - line + 1 : cursor ? 0xffffffffu : 0, file ? 1 : 0, line ? 1 : 0, item ? 1 : 0};
    h = fnv(h, v, sizeof v);
    if (line) h = fnv(h, (const void *)(uintptr_t)line, strlen((const char *)(uintptr_t)line));
    if (text_slot < 16) text_state[text_slot++] = h;
}
int scene_text_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static uint8_t t[0x170] __attribute__((aligned(16)));
    typedef void *(THIS * init_fn)(void *, int);
    typedef int(THIS * open_fn)(void *, const char *, const char *);
    typedef char *(THIS * get_fn)(void *);
    typedef int(THIS * obj_fn)(void *);
    typedef int (*gopen_fn)(const char *, const char *);
    typedef int (*gclose_fn)(void);
    open_fn open = (open_fn)game_at(0x5fda00);
    get_fn get = (get_fn)game_at(0x5fdc10);
    obj_fn shutdown = (obj_fn)game_at(0x5fd970), close = (obj_fn)game_at(0x5fd9d0);
    uint8_t *g = game_at(0x9b7ba0);
    memset(text_state, 0, sizeof text_state);
    text_slot = 0;
    memset(t, 0, sizeof t);
    ((init_fn)game_at(0x5fd880))(t, 0x200);
    text_note(t, (uint32_t)open(t, "alphax", "RULES"));
    text_note(t, get(t) ? 1 : 0);
    text_note(t, (uint32_t)close(t));
    text_note(t, (uint32_t)close(t));
    text_note(t, (uint32_t)open(t, NULL, "RULES"));
    shutdown(t);  // its answer is what the last free left in eax: not compared
    text_note(t, 0);
    shutdown(t);
    text_note(t, 0);
    text_note(g, (uint32_t)((gopen_fn)game_at(0x5fd550))("alphax", "RULES"));
    text_note(g, (uint32_t)((gclose_fn)game_at(0x5fd530))());
    text_note(g, (uint32_t)((gclose_fn)game_at(0x5fd530))());
    // The start's static set-ups: the reader's buffer pointers copied from the global Text's (0x5fd4c0, 0x5fd4d0, over a
    // poisoned copy), and the seed's init (0x625700, which registers 0x625720 for exit once more: it only clears the
    // seed) and its exit handler, each with the seed set first; the words are put back afterwards.
    uint32_t *w = game_at(0x9b7d00), w0 = w[0], w1 = w[1], *seed = game_at(0x9bb568), s0 = *seed;
    w[0] = w[1] = 0x5a5a5a5a;
    ((void (*)(void))game_at(0x5fd4c0))();
    ((void (*)(void))game_at(0x5fd4d0))();
    uint32_t a_ok = w[0] == *(uint32_t *)game_at(0x9b7cf8), b_ok = w[1] == *(uint32_t *)game_at(0x9b7cfc);
    w[0] = w0, w[1] = w1;
    text_note(g, a_ok);
    text_note(g, b_ok);
    *seed = 0x1234;
    ((void (*)(void))game_at(0x625720))();
    text_note(g, *seed);
    *seed = 0x5678;
    uint32_t r = (uint32_t)(((gclose_fn)game_at(0x625700))() != 0);
    text_note(g, r | *seed << 4);
    *seed = s0;
    log_slots("text_life", text_state, (int)(sizeof text_state / 4));
    scene_live_state("text_life", text_state, sizeof text_state);
    return text_slot;
}

// ---- `widget_life 0`: small toolkit entries nothing in a game reaches ---------------------------------------------------
//
// BaseButton's empty key handlers (0x6077f0 key click, 0x607800 key down, 0x607810 key up: vtable slots of four classes
// that no scene's button gets a key through) on a stand-in button, and the popups' default heap factory (0x604e40: a new
// BasePop, the factory word 0x696ecc's value until WinMain sets the game's own), whose popup is then deleted through its
// vtable. The answers (the factory's as whether it made one, and the popup's vtable and first fields) go into a state region
// `widget_life`.
static uint32_t widget_state[8];
int scene_widget_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static uint8_t button[0x40];
    typedef int(THIS * key2_fn)(void *, int, int);
    typedef int(THIS * key1_fn)(void *, int);
    typedef void *(*factory_fn)(void);
    typedef void(THIS * del_fn)(void *, int);
    memset(widget_state, 0, sizeof widget_state);
    memset(button, 0x5a, sizeof button);
    widget_state[0] = (uint32_t)((key2_fn)game_at(0x6077f0))(button, 0x41, 1);
    widget_state[1] = (uint32_t)((key1_fn)game_at(0x607800))(button, 0x42);
    widget_state[2] = (uint32_t)((key1_fn)game_at(0x607810))(button, 0x43);
    widget_state[3] = fnv(2166136261u, button, sizeof button);
    uint8_t *pop = ((factory_fn)game_at(0x604e40))();
    widget_state[4] = pop ? 1 : 0;
    if (pop) {
        uint32_t vt = *(uint32_t *)pop;
        widget_state[5] = vt == (uint32_t)game_va(0x6698d4) ? 1 : vt;
        widget_state[6] = fnv(2166136261u, pop + 0x30a0, 0x20);
        ((del_fn)(uintptr_t)(*(uint32_t **)pop)[0])(pop, 1);
    }
    log_slots("widget_life", widget_state, (int)(sizeof widget_state / 4));
    scene_live_state("widget_life", widget_state, sizeof widget_state);
    return 0;
}

// ---- `class_life 0`: the toolkit classes' start-up and exit functions ---------------------------------------------------
//
// What the classes set up once at start (the RadioButton's and CheckBox's pictures 0x60e4d0/0x60fc60, BasePop's
// init_class 0x604590, the file widget's class text 0x614d90, the Jackal start's flags word 0x9bc4b0) is hashed as it
// stands; then each class is closed (0x60e5d0, 0x60fd60, BasePop's close_class 0x604680, the file widget's 0x614e30) and
// hashed, set up again and hashed, and set_language (0x627100) and the pops place setter (0x627110, which nothing calls)
// are called with the values the words hold, so nothing changes for the rest of the run. Heap pointers count as set or
// not; the pictures by their pixels, the texts by their characters. One slot a step in the state region `class_life`.
static uint32_t class_state[16];
static int class_slot;
static uint32_t hash_sprite(uint32_t h, uint32_t addr) {
    const struct game_sprite *s = game_at(addr);
    h = fnv(h, &s->key, 1);
    h = fnv(h, &s->stride, 0x2c - 0xc);
    uint32_t set = s->data != NULL;
    h = fnv(h, &set, 4);
    if (s->data && s->stride > 0 && s->height > 0 && s->stride * s->height < (1 << 20))
        h = fnv(h, s->data, (size_t)s->stride * (size_t)s->height);
    return h;
}
static uint32_t hash_text(uint32_t h, uint32_t addr) {
    const char *t = *(const char **)game_at(addr);
    uint32_t set = t != NULL;
    h = fnv(h, &set, 4);
    return t ? fnv(h, t, strlen(t) + 1) : h;
}
static uint32_t token_word(uint32_t h, uint32_t addr, uint32_t same_as) {
    uint32_t v = *(uint32_t *)game_at(addr), t = !v ? 0 : v == *(uint32_t *)game_at(same_as) ? 1 : 2;
    return fnv(h, &t, 4);
}
static void class_note(uint32_t answer) {
    uint32_t h = fnv(2166136261u, &answer, 4);
    h = hash_sprite(h, 0x9b8ef8), h = hash_sprite(h, 0x9b8f28), h = hash_sprite(h, 0x9b8f60), h = hash_sprite(h, 0x9b8f90);
    h = token_word(h, 0x9b8d98, 0x9bb484), h = token_word(h, 0x9b8da8, 0x9bb484);
    h = hash_text(h, 0x9b8d80), h = hash_text(h, 0x9b8d84);
    uint32_t pops = (*(uint32_t *)game_at(0x9bc074) ? 1 : 0) | (*(uint32_t *)game_at(0x9bc078) ? 2 : 0);
    h = fnv(h, &pops, 4);
    h = hash_text(h, 0x9b90a8);
    h = fnv(h, game_at(0x9bc054), 4);   // the language word
    h = fnv(h, game_at(0x6973dc), 8);   // pops_18's place
    h = fnv(h, game_at(0x9bc4b0), 4);   // the Jackal start's flags
    if (class_slot < 16) class_state[class_slot++] = h;
}
int scene_class_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    typedef int (*int_fn)(void);
    typedef void (*void_fn)(void);
    memset(class_state, 0, sizeof class_state);
    class_slot = 0;
    class_note(0);
    ((void_fn)game_at(0x60e5d0))();
    class_note(1);
    ((void_fn)game_at(0x60fd60))();
    class_note(2);
    class_note((uint32_t)((int_fn)game_at(0x60e4d0))());
    class_note((uint32_t)((int_fn)game_at(0x60fc60))());
    ((void_fn)game_at(0x604680))();
    class_note(3);
    class_note((uint32_t)((int_fn)game_at(0x604590))());
    ((void_fn)game_at(0x614e30))();
    class_note(4);
    ((void_fn)game_at(0x614e30))();
    class_note(5);
    class_note((uint32_t)((int_fn)game_at(0x614d90))());
    ((void (*)(int))game_at(0x627100))(*(int *)game_at(0x9bc054));
    ((void (*)(int, int))game_at(0x627110))(*(int *)game_at(0x6973dc), *(int *)game_at(0x6973e0));
    class_note(6);
    log_slots("class_life", class_state, (int)(sizeof class_state / 4));
    scene_live_state("class_life", class_state, sizeof class_state);
    return class_slot;
}

// ---- `menu_life 0`: a Menu bar's set-up and layout (src/engine/menuevt.c) -----------------------------------------------
//
// The game's one Menu, the AlphaMenu, has its own init and layout, so Menu_init (0x5fadd0), Menu_compute (0x5fb9c0, the
// vtable's layout slot) and Menu_set_def_font (0x5faee0) are reached by no game path. This step builds a scratch Menu with
// the game's constructor (0x5fac60), inits it without a parent and then over the Console's map window, adds three titles
// (0x5faef0: each lays the bar out again), lays it out once more, sets the Menus' Font to what it is, and takes it down
// with the destructor (0x5fad00). The answers, the bar's flags, rectangles and Buffer size, its titles' flags and the Spot
// rectangles go into a state region `menu_life`, one slot a step.
static uint32_t menu_state_[8];
static int menu_slot;
static void menu_note(const uint8_t *m, uint32_t answer) {
    uint32_t h = fnv(2166136261u, &answer, 4);
    h = fnv(h, m + 0x8, 0x40);                           // the Win's rectangles
    h = fnv(h, m + 0x444 + 0x20, 0x20);                  // the Buffer's clip and full rectangles
    h = fnv(h, m + 0xa18, 0x14);                         // count, the two words after it, open, flags
    const struct game_spot *sp = (const struct game_spot *)(m + 0xa2c);
    h = fnv(h, &sp->count, 4);
    if (sp->rects && sp->count > 0 && sp->count <= 16) h = fnv(h, sp->rects, (size_t)sp->count * 0x18);
    for (int i = 0; i < 15; i++) {
        const uint8_t *e = m + 0xa38 + i * 0x14;
        h = fnv(h, e, 4);         // id
        h = fnv(h, e + 8, 1);     // flags
        const char *t = *(const char **)(e + 4), *k = *(const char **)(e + 0xc);
        if (t) h = fnv(h, t, strlen(t));
        if (k) h = fnv(h, k, strlen(k) + 1);   // the key text (a heap pointer: its characters only)
        uint32_t pd = *(const uint32_t *)(e + 0x10) != 0;
        h = fnv(h, &pd, 4);
    }
    uint32_t font = *(uint32_t *)game_at(0x9b7b94), tok = !font ? 0 : font == *(uint32_t *)game_at(0x9bb484) ? 1 : 2;
    h = fnv(h, &tok, 4);
    if (menu_slot < 8) menu_state_[menu_slot++] = h;
}
int scene_menu_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static uint8_t m[0xb70] __attribute__((aligned(16)));
    typedef void *(THIS * ctor_fn)(void *);
    typedef int(THIS * init_fn)(void *, void *);
    typedef int(THIS * add_fn)(void *, int, char *, int);
    typedef void(THIS * void_fn)(void *);
    static char t1[] = "&Alpha", t2[] = "&Beta", t3[] = "Gamma";
    memset(menu_state_, 0, sizeof menu_state_);
    menu_slot = 0;
    memset(m, 0, sizeof m);
    ((ctor_fn)game_at(0x5fac60))(m);
    init_fn init = (init_fn)game_at(0x5fadd0);
    add_fn add = (add_fn)game_at(0x5faef0);
    menu_note(m, (uint32_t)init(m, NULL));
    menu_note(m, (uint32_t)init(m, game_at(0x9156b0)));
    add(m, 0x10, t1, 0);
    add(m, 0x11, t2, 1);
    menu_note(m, (uint32_t)add(m, 0x12, t3, 0));
    ((void_fn)game_at(0x5fb9c0))(m);
    menu_note(m, 0);
    ((void (*)(void *))game_at(0x5faee0))(*(void **)game_at(0x9b7b94));
    menu_note(m, 0);
    ((void_fn)game_at(0x5fad00))(m);
    log_slots("menu_life", menu_state_, (int)(sizeof menu_state_ / 4));
    scene_live_state("menu_life", menu_state_, sizeof menu_state_);
    return menu_slot;
}

// ---- `pump_life 0`: the task loop's pumps (src/engine/tasks.c) -----------------------------------------------------------
//
// The pumps do_task, do_all_tasks, do_all_tasks_2, do_draw and time_flush are reached by no scene's path (or only where a
// mistake shows nothing). This step swaps PeekMessageA, TranslateMessage and DispatchMessageA in the import table for a
// made-up queue and a recorder, so that each pump (and the hooked ones beside them) takes a known set of messages: every
// PeekMessage call (filter, remove flag, answer and the message found), every translate and dispatch (the message and the
// task flag 0x9b7b9c at that moment) and the press words after the call are hashed, one slot a call, into a state region
// `pump`. The real queue is not touched; the network and key recorder ticks between messages run as they are.
enum { IMP_DISPATCH_MSG = 0x669340, IMP_PEEK_MSG = 0x669358, IMP_TRANSLATE_MSG = 0x66935c, PUMP_HWND = 0x50550000 };
struct pump_msg {
    uint32_t hwnd, message, wparam, lparam, time, x, y;
};
static struct pump_msg pump_q[16];
static int pump_n;
static uint32_t pump_h, pump_state[24];
static int pump_slot;
static void pump_note(uint32_t v) { pump_h = (pump_h ^ v) * 16777619u; }
static int STD rec_peek(struct pump_msg *m, uint32_t hwnd, unsigned lo, unsigned hi, unsigned remove) {
    pump_note(0x5045), pump_note(hwnd), pump_note(lo), pump_note(hi), pump_note(remove);
    for (int i = 0; i < pump_n; i++) {
        struct pump_msg *q = &pump_q[i];
        if (hwnd && q->hwnd != hwnd) continue;
        if ((lo || hi) && (q->message < lo || q->message > hi)) continue;
        *m = *q;
        if (remove & 1) memmove(q, q + 1, (size_t)(--pump_n - i) * sizeof *q);
        pump_note(1), pump_note(m->message), pump_note(m->wparam);
        return 1;
    }
    pump_note(0);
    return 0;
}
static int STD rec_translate(const struct pump_msg *m) {
    pump_note(0x5452), pump_note(m->message), pump_note(m->wparam);
    return 0;
}
static intptr_t STD rec_dispatch(const struct pump_msg *m) {
    pump_note(0x4453), pump_note(m->hwnd), pump_note(m->message), pump_note(m->wparam), pump_note(m->lparam);
    pump_note(*(uint32_t *)game_at(0x9b7b9c));
    return 0;
}
// The queue for one call: a paint, a key, a mouse move, a character, the game's timer message, a user message and a
// WM_TIMER, in an order where the times do not follow the order in the queue.
static void pump_fill(int which) {
    static const uint32_t msgs[][3] = {{0x113, 7, 50}, {0x200, 0, 20}, {0xf, 0, 40}, {0x401, 3, 10}, {0x100, 0x41, 30},
                                       {0x102, 'a', 60}, {0x401, 4, 70}, {0x405, 9, 5},  {0xf, 0, 80}, {0x201, 1, 15}};
    pump_n = 0;
    for (int i = 0; i < 10; i++) {
        int k = (i + which) % 10;
        pump_q[pump_n++] = (struct pump_msg){PUMP_HWND + (uint32_t)k, msgs[k][0], msgs[k][1], 0x10001u * (uint32_t)k, msgs[k][2], 0, 0};
    }
}
static void pump_done(uint32_t answer) {
    pump_note(answer);
    pump_note(*(uint32_t *)game_at(0x9b7b9c));
    pump_note(*(uint32_t *)game_at(0x9b7acc)), pump_note(*(uint32_t *)game_at(0x9b7ad0));
    pump_note((uint32_t)pump_n);
    if (pump_slot < 24) pump_state[pump_slot++] = pump_h;
    pump_h = 2166136261u;
}
int scene_pump_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    typedef int (*int_fn)(void);
    typedef void (*void_fn)(void);
    uint32_t *peek = import_slot(IMP_PEEK_MSG), *tr = import_slot(IMP_TRANSLATE_MSG), *disp = import_slot(IMP_DISPATCH_MSG);
    uint32_t old_peek = *peek, old_tr = *tr, old_disp = *disp;
    uint32_t old_flag = *(uint32_t *)game_at(0x9b7b9c), old_p1 = *(uint32_t *)game_at(0x9b7acc), old_p2 = *(uint32_t *)game_at(0x9b7ad0);
    *peek = (uint32_t)(uintptr_t)rec_peek, *tr = (uint32_t)(uintptr_t)rec_translate, *disp = (uint32_t)(uintptr_t)rec_dispatch;
    memset(pump_state, 0, sizeof pump_state);
    pump_slot = 0;
    pump_h = 2166136261u;
    static const uint32_t ints[] = {0x5fc7f0, 0x5fcb60, 0x5fca30};             // do_task, do_draw, do_non_input
    static const uint32_t voids[] = {0x5fc8f0, 0x5fd370, 0x5fc700, 0x5fcb20,  // do_all_tasks, time_flush, wait_task, do_all_non_input
                                     0x5fcbb0, 0x5fcfe0, 0x5fd120};            // do_all_draws, do_all_chars, flush_input
    for (int w = 0; w < 2; w++) {
        for (unsigned i = 0; i < sizeof ints / sizeof *ints; i++) {
            pump_fill(w * 3 + (int)i);
            int r = ((int_fn)game_at(ints[i]))();
            r = (r << 4) | ((int_fn)game_at(ints[i]))();
            pump_done((uint32_t)r);
        }
        for (unsigned i = 0; i < sizeof voids / sizeof *voids; i++) {
            pump_fill(w * 5 + (int)i);
            *(uint32_t *)game_at(0x9b7b9c) = 0x40;
            *(uint32_t *)game_at(0x9b7acc) = 0x1234, *(uint32_t *)game_at(0x9b7ad0) = 0x5678;
            ((void_fn)game_at(voids[i]))();
            pump_done(0);
        }
    }
    // do_all_tasks_2: the window named by the first press word, by the second (the first clear), by neither, and none.
    static const uint32_t press[][3] = {{0x1234, 0x5678, 0x1234}, {0, 0x5678, 0x5678}, {0x1234, 0x5678, 0x9999}, {0x1234, 0, 0}};
    for (int i = 0; i < 4; i++) {
        *(uint32_t *)game_at(0x9b7b9c) = 0x40;
        *(uint32_t *)game_at(0x9b7acc) = press[i][0], *(uint32_t *)game_at(0x9b7ad0) = press[i][1];
        ((void (*)(void *))game_at(0x5fc9f0))((void *)(uintptr_t)press[i][2]);
        pump_done(0);
    }
    *peek = old_peek, *tr = old_tr, *disp = old_disp;
    *(uint32_t *)game_at(0x9b7b9c) = old_flag, *(uint32_t *)game_at(0x9b7acc) = old_p1, *(uint32_t *)game_at(0x9b7ad0) = old_p2;
    log_slots("pump", pump_state, (int)(sizeof pump_state / 4));
    scene_live_state("pump", pump_state, sizeof pump_state);
    return pump_slot;
}

// ---- `dd_life V`: the Jackal library's DirectDraw set-up (src/ui/ddsetup.c) --------------------------------------------
//
// Nothing in the game calls the driver chooser or the full-screen open, so this step swaps DirectDrawCreate and
// DirectDrawEnumerateA in the import table for made-up objects whose methods record their calls (the arguments the
// original sets, pointers as tokens) and answer as a working DirectDraw would, or fail at a chosen call, and runs variant
// V by the game's addresses. The chooser lists three made-up drivers (two with GUIDs); its list is answered by the
// scene's clicks. The open never reaches its last step (closing the main Buffer), since every variant fails a call at
// the clipper's creation or before. Each variant's calls, answer and the set-up's words go into slot V of a state region
// `dd`; the words are put back afterwards (the GUID copies the chooser makes are left, as small leaks).
enum { DD_FAIL = (int)0x80004005u };
struct dd_mock {
    void **vt;
    uint32_t kind;
};
static struct dd_mock dd_dd1 = {0, 1}, dd_dd2 = {0, 2}, dd_surf = {0, 3}, dd_back = {0, 4}, dd_s2p = {0, 5},
                      dd_s2b = {0, 6}, dd_pal = {0, 7}, dd_clip = {0, 8};
static uint32_t dd_state[32], dd_h;
static int dd_fail_at, dd_calls, dd_tiny;
static void dd_note(uint32_t v) { dd_h = (dd_h ^ v) * 16777619u; }
static uint32_t dd_tok(const void *p) {
    static const uint32_t known[] = {0x9bc494, 0x9bc498, 0x9bc49c, 0x9bc4a0, 0x9bc4a4, 0x9bc308, 0x9bc160, 0x9bc48c,
                                     0x66fc38, 0x66fc28};
    if (!p) return 0;
    struct dd_mock *const mocks[] = {&dd_dd1, &dd_dd2, &dd_surf, &dd_back, &dd_s2p, &dd_s2b, &dd_pal, &dd_clip};
    for (int i = 0; i < 8; i++)
        if (p == mocks[i]) return 0x100 * mocks[i]->kind;
    for (int i = 0; i < 10; i++)
        if (p == game_at(known[i])) return known[i];
    if (p == (void *)(uintptr_t)*(uint32_t *)game_at(0x9b7b28)) return 1;  // the game's window
    return 0xff;
}
static int dd_call(uint32_t kind, uint32_t slot) {
    dd_note(kind << 8 | slot);
    return ++dd_calls == dd_fail_at;
}
static void dd_guid(const void *g) {
    dd_note(g != NULL);
    if (g) dd_h = fnv(dd_h, g, 16);
}
static uint32_t STD dd_create(const void *guid, void **out, void *outer) {
    dd_guid(guid), dd_note(dd_tok(outer));
    if (dd_call(0x10, 0)) return (uint32_t)DD_FAIL;
    *out = &dd_dd1;
    return 0;
}
static const uint8_t dd_guid_a[16] = "MockDriverAGuid", dd_guid_b[16] = "MockDriverBGuid";
static uint32_t STD dd_enumerate(int(STD *cb)(const void *, const char *, const char *, void *), void *ctx) {
    dd_note(0x11);
    int r = cb(dd_guid_a, "Mock Driver A", "mock_a", ctx);
    r = r << 1 | cb(NULL, "Primary Display Driver", "display", ctx);
    r = r << 1 | cb(dd_guid_b, "Mock Driver B", "mock_b", ctx);
    dd_note((uint32_t)r);
    return 0;
}
static uint32_t STD dd_qi(struct dd_mock *o, const void *iid, void **out) {
    dd_h = fnv(dd_h, iid, 16), dd_note(dd_tok(out));
    if (dd_call(o->kind, 0)) return (uint32_t)DD_FAIL;
    *out = o->kind == 1 ? (void *)&dd_dd2 : o->kind == 3 ? (void *)&dd_s2p : (void *)&dd_s2b;
    return 0;
}
static uint32_t STD dd_release_m(struct dd_mock *o) { return (uint32_t)dd_call(o->kind, 2); }
static uint32_t STD dd_create_clipper(struct dd_mock *o, uint32_t flags, void **out, void *outer) {
    dd_note(flags), dd_note(dd_tok(out)), dd_note(dd_tok(outer));
    if (dd_call(o->kind, 4)) return (uint32_t)DD_FAIL;
    *out = &dd_clip;
    return 0;
}
static uint32_t STD dd_create_palette(struct dd_mock *o, uint32_t flags, uint32_t entries, void **out, void *outer) {
    dd_note(flags), dd_note(entries == *(uint32_t *)game_at(0x9b8180)), dd_note(dd_tok(out)), dd_note(dd_tok(outer));
    if (dd_call(o->kind, 5)) return (uint32_t)DD_FAIL;
    *out = &dd_pal;
    return 0;
}
static uint32_t STD dd_create_surface(struct dd_mock *o, const uint32_t *desc, void **out, void *outer) {
    dd_note(desc[0]), dd_note(desc[1]), dd_note(desc[5]), dd_note(desc[0x68 / 4]), dd_note(dd_tok(outer));
    if (dd_call(o->kind, 6)) return (uint32_t)DD_FAIL;
    *out = &dd_surf;
    return 0;
}
static uint32_t STD dd_enum_modes(struct dd_mock *o, uint32_t flags, const uint32_t *desc, uint32_t *ctx,
                                  int(STD *cb)(const uint32_t *, uint32_t *)) {
    dd_note(flags), dd_note(desc[0]), dd_note(desc[1]), dd_note(desc[0x48 / 4]), dd_note(desc[0x4c / 4]);
    dd_note(desc[0x54 / 4]);
    if (dd_call(o->kind, 8)) return (uint32_t)DD_FAIL;
    // (height, width, pitch, back buffers): wider than 1024, too big for the memory, and ones that fit.
    static const uint32_t modes[][4] = {{480, 640, 1280, 0},  {600, 800, 1600, 0},    {768, 1024, 2048, 1},
                                        {1024, 1280, 2560, 0}, {1200, 1600, 3200, 1}, {768, 1024, 4096, 3},
                                        {384, 512, 1024, 0}};
    for (unsigned i = 0; i < sizeof modes / sizeof *modes; i++) {
        uint32_t d[0x6c / 4] = {0x6c, 0x100f};
        d[2] = modes[i][0], d[3] = modes[i][1], d[4] = modes[i][2], d[5] = modes[i][3];
        dd_note((uint32_t)cb(d, ctx)), dd_note(*ctx);
    }
    return 0;
}
static uint32_t STD dd_get_caps(struct dd_mock *o, uint32_t *caps, uint32_t *hel) {
    dd_note(caps[0]), dd_note(hel[0]);
    if (dd_call(o->kind, 11)) return (uint32_t)DD_FAIL;
    caps[0x40 / 4] = dd_tiny ? 0x1000 : 0x300000;  // the free video memory
    return 0;
}
static uint32_t STD dd_get_mode(struct dd_mock *o, uint32_t *desc) {
    dd_note(desc[0]);
    if (dd_call(o->kind, 12)) return (uint32_t)DD_FAIL;
    desc[2] = dd_tiny ? 2 : 600, desc[3] = 800, desc[4] = dd_tiny ? 2 : 1600, desc[5] = 0;
    return 0;
}
static uint32_t STD dd_set_coop(struct dd_mock *o, void *hwnd, uint32_t flags) {
    dd_note(dd_tok(hwnd)), dd_note(flags);
    return dd_call(o->kind, 20) ? (uint32_t)DD_FAIL : 0;
}
static uint32_t STD dd_set_mode(struct dd_mock *o, int w, int h, int bpp, int rate, int flags) {
    dd_note((uint32_t)w), dd_note((uint32_t)h), dd_note((uint32_t)bpp), dd_note((uint32_t)rate), dd_note((uint32_t)flags);
    return dd_call(o->kind, 21) ? (uint32_t)DD_FAIL : 0;
}
static uint32_t STD dd_get_attached(struct dd_mock *o, const uint32_t *caps, void **out) {
    dd_note(caps[0]), dd_note(dd_tok(out));
    if (dd_call(o->kind, 12)) return (uint32_t)DD_FAIL;
    *out = &dd_back;
    return 0;
}
static uint32_t STD dd_get_dc_m(struct dd_mock *o, uint32_t *out) {
    dd_note(dd_tok(out));
    if (dd_call(o->kind, 17)) return (uint32_t)DD_FAIL;
    *out = 0x4d44d000;
    return 0;
}
static uint32_t STD dd_release_dc_m(struct dd_mock *o, uint32_t dc) {
    dd_note(dc);
    return dd_call(o->kind, 26) ? (uint32_t)DD_FAIL : 0;
}
static uint32_t STD dd_set_clipper(struct dd_mock *o, void *clip) {
    dd_note(dd_tok(clip));
    return dd_call(o->kind, 28) ? (uint32_t)DD_FAIL : 0;
}
static uint32_t STD dd_set_palette(struct dd_mock *o, void *pal) {
    dd_note(dd_tok(pal));
    return dd_call(o->kind, 31) ? (uint32_t)DD_FAIL : 0;
}
static uint32_t STD dd_set_clip_list(struct dd_mock *o, const uint32_t *rgn, uint32_t flags) {
    dd_h = fnv(dd_h, rgn, 48), dd_note(flags);
    return dd_call(o->kind, 7) ? (uint32_t)DD_FAIL : 0;
}
static void *dd_vt_dd[24], *dd_vt_surf[34], *dd_vt_clip[8], *dd_vt_pal[4];
static void dd_mocks_init(void) {
    dd_vt_dd[0] = dd_vt_surf[0] = (void *)dd_qi;
    dd_vt_dd[2] = dd_vt_surf[2] = dd_vt_clip[2] = dd_vt_pal[2] = (void *)dd_release_m;
    dd_vt_dd[4] = (void *)dd_create_clipper, dd_vt_dd[5] = (void *)dd_create_palette;
    dd_vt_dd[6] = (void *)dd_create_surface, dd_vt_dd[8] = (void *)dd_enum_modes, dd_vt_dd[11] = (void *)dd_get_caps;
    dd_vt_dd[12] = (void *)dd_get_mode, dd_vt_dd[20] = (void *)dd_set_coop, dd_vt_dd[21] = (void *)dd_set_mode;
    dd_vt_surf[12] = (void *)dd_get_attached, dd_vt_surf[17] = (void *)dd_get_dc_m;
    dd_vt_surf[26] = (void *)dd_release_dc_m, dd_vt_surf[28] = (void *)dd_set_clipper;
    dd_vt_surf[31] = (void *)dd_set_palette, dd_vt_clip[7] = (void *)dd_set_clip_list;
    dd_dd1.vt = dd_dd2.vt = dd_vt_dd;
    dd_surf.vt = dd_back.vt = dd_s2p.vt = dd_s2b.vt = dd_vt_surf;
    dd_clip.vt = dd_vt_clip, dd_pal.vt = dd_vt_pal;
}
int scene_dd_life(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (v < 0 || v >= 32) return -1;
    dd_mocks_init();
    uint32_t *create = import_slot(0x669018), *enumerate = import_slot(0x66901c);
    uint32_t old_create = *create, old_enumerate = *enumerate;
    static uint8_t saved[0x350], saved_buf[0x18];
    memcpy(saved, game_at(0x9bc160), sizeof saved);
    memcpy(saved_buf, game_at(0x9b74e0), sizeof saved_buf);
    uint32_t saved_depth = *(uint32_t *)game_at(0x9b3ab0);
    *create = (uint32_t)(uintptr_t)dd_create, *enumerate = (uint32_t)(uintptr_t)dd_enumerate;
    dd_h = 2166136261u, dd_calls = 0, dd_fail_at = 0, dd_tiny = 0;
    uint32_t *w = game_at(0x9bc000);
#define DDW(a) w[((a)-0x9bc000) / 4]
    typedef int (*int_fn)(void);
    typedef void *(*ptr_fn)(void);
    uint32_t answer = 0;
    // The open's variants: bits a pixel and the call that fails, counted from the release of the interface left open
    // (the chooser's answer comes between it and DirectDrawCreate, the second): DirectDrawCreate, the QueryInterface,
    // the mode, the caps, the enumeration, too little memory for any mode (-1), the cooperative level, the display
    // mode, the surface, the back buffer, the clipper (16 bits), the palette and the clipper (8 bits). The first variant
    // is answered by the chooser's Cancel; should a click miss, DirectDrawCreate fails, so no open ever gets through.
    static const int opens[][2] = {{16, 2}, {16, 2},  {16, 3},  {16, 5},  {16, 6},  {16, 7},  {16, -1},
                                   {16, 8}, {16, 9}, {16, 10}, {16, 11}, {16, 16}, {8, 14}, {8, 17}};
    if (v == 0) {
        uint8_t *g = ((ptr_fn)game_at(0x62c8e0))();  // a pick: the GUID copy
        dd_guid(g);
    } else if (v == 1) {
        answer = (uint32_t)((int_fn)game_at(0x62d0f0))();  // a cancel
    } else if (v >= 2 && v < 16) {
        dd_fail_at = opens[v - 2][1] > 0 ? opens[v - 2][1] : 0;
        dd_tiny = opens[v - 2][1] < 0;
        DDW(0x9bc494) = (uint32_t)(uintptr_t)&dd_dd2;  // an interface left open, released first
        answer = (uint32_t)((int (*)(int))game_at(0x62cd50))(opens[v - 2][0]);
    } else if (v == 16) {
        DDW(0x9bc494) = (uint32_t)(uintptr_t)&dd_dd2, DDW(0x9bc498) = DDW(0x9bc49c) = 0x1234, DDW(0x9bc478) = 1;
        answer = (uint32_t)((int_fn)game_at(0x62d100))();
        answer = answer << 4 | (uint32_t)((int_fn)game_at(0x62d100))();
    } else if (v == 17) {
        DDW(0x9bc498) = (uint32_t)(uintptr_t)&dd_s2p, DDW(0x9bc48c) = 0;
        answer = (uint32_t)((int_fn)game_at(0x62d160))();
        answer = answer ^ (uint32_t)((int_fn)game_at(0x62d160))() << 1;
        ((void (*)(void))game_at(0x62d1a0))();
        dd_note(DDW(0x9bc48c)), dd_note(*(uint32_t *)game_at(0x9b3ab0));
        ((void (*)(void))game_at(0x62d1a0))();
        DDW(0x9bc498) = 0;
        answer ^= (uint32_t)((int_fn)game_at(0x62d160))() << 2;
        ((void (*)(void))game_at(0x62d1a0))();
    } else if (v >= 18 && v < 24) {
        // The clip list: a rectangle across the screen's edge, the whole screen, one outside it, none, the screen's own,
        // and no back buffer.
        static const int32_t rects[][4] = {{-10, 20, 300, 900}, {0, 0, 800, 600}, {900, 0, 1000, 50}};
        DDW(0x9bc2d0) = 0, DDW(0x9bc2d4) = 0, DDW(0x9bc2d8) = 800, DDW(0x9bc2dc) = 600;
        DDW(0x9bc49c) = v == 23 ? 0 : (uint32_t)(uintptr_t)&dd_s2b, DDW(0x9bc4a4) = (uint32_t)(uintptr_t)&dd_clip;
        if (v <= 20) ((void (*)(const int32_t *))game_at(0x62d1e0))(rects[v - 18]);
        else if (v == 21) ((void (*)(const int32_t *))game_at(0x62d1e0))(NULL);
        else ((void (*)(void))game_at(0x62d2c0))();
        if (v == 23) ((void (*)(const int32_t *))game_at(0x62d1e0))(rects[0]);
    }
    dd_note(answer);
    // The set-up's words: the interfaces as tokens, the rest as they are (the GUID table's copies by their contents).
    static const uint32_t ptrs[] = {0x9bc494, 0x9bc498, 0x9bc49c, 0x9bc4a0, 0x9bc4a4};
    for (unsigned i = 0; i < 5; i++) dd_note(dd_tok((void *)(uintptr_t)DDW(ptrs[i])));
    static const uint32_t words[] = {0x9bc478, 0x9bc484, 0x9bc48c, 0x9bc4a8, 0x9bc2cc, 0x9bc2d0, 0x9bc2d4, 0x9bc2d8,
                                     0x9bc2dc, 0x9bc308, 0x9bc160, 0x9b3ab0};
    for (unsigned i = 0; i < 12; i++) dd_note(*(uint32_t *)game_at(words[i]));
    for (uint32_t i = 0; i < DDW(0x9bc2cc) && i < 8; i++) dd_guid((void *)(uintptr_t)w[(0x9bc2e0 - 0x9bc000) / 4 + i]);
    for (int i = 0; i < 5; i++) dd_note(dd_tok((void *)(uintptr_t)((uint32_t *)game_at(0x9b74e0))[i]));
    dd_state[v] = dd_h;
#undef DDW
    *create = old_create, *enumerate = old_enumerate;
    memcpy(game_at(0x9bc160), saved, sizeof saved);
    memcpy(game_at(0x9b74e0), saved_buf, sizeof saved_buf);
    *(uint32_t *)game_at(0x9b3ab0) = saved_depth;
    log_slots("dd", dd_state, 32);
    scene_live_state("dd", dd_state, sizeof dd_state);
    return (int)answer;
}

// ---- `caviar_life`: the Caviar engine's class tear-down and set-up (model.c, 0x618d20 and 0x6185a0) ---------------------
//
// Both run once (at exit and at start), so this step runs the tear-down and the set-up again by the game's addresses on
// the live engine, which the game then goes on drawing with (a later model draw in the scene shows the new context at
// work). Slot 0 is what the start left, slot 1 what the tear-down leaves, slot 2 the set-up's (its answer, the work
// Buffers' rectangles and pixels, the depth rows, the draw description and the context's fields and row tables, heap
// pointers compared by what they point at), slot 3 the "no MMX" profile switch and the string buffer.
static uint32_t caviar_state[8];
static uint32_t caviar_note(uint32_t answer) {
    uint32_t h = fnv(2166136261u, &answer, 4);
    uint8_t *depth = *(uint8_t **)game_at(0x9b9100);
    uint32_t set = (depth != NULL) | (*(uint32_t *)game_at(0x9bb478) ? 2 : 0);
    h = fnv(h, &set, 4);
    static const uint32_t bufs[] = {0x9b9108, 0x9b96b0};
    for (int i = 0; i < 2; i++) {
        uint8_t *b = game_at(bufs[i]);
        h = fnv(h, b + 0x20, 0x20);
        uint8_t *bits = *(uint8_t **)(b + 0x54);
        if (bits && depth) h = fnv(h, bits, 0x10000);
    }
    if (depth) h = fnv(h, depth, 0x20000);
    h = fnv(h, game_at(0x9b9690), 0x10);
    h = fnv(h, game_at(0x9bb438), 0x10);
    uint32_t *d = game_at(0x9bb448);
    uint32_t desc[9] = {d[0] == *(uint32_t *)game_at(0x9b915c), d[1] == (uint32_t)(uintptr_t)depth,
                        d[2] == *(uint32_t *)game_at(0x9b9704), d[3], d[4], d[5] == *(uint32_t *)game_at(0x9b95b0),
                        d[6], d[7] == *(uint32_t *)game_at(0x9b9b58), d[8] & 0xff};
    h = fnv(h, desc, sizeof desc);
    uint8_t *ctx = *(uint8_t **)game_at(0x9bb478);
    if (ctx) {
        h = fnv(h, ctx + 0x38, 0x18);
        h = fnv(h, ctx + 0x58, 4);
        int32_t *rows = *(int32_t **)(ctx + 0x60), *offs = *(int32_t **)(ctx + 0x64);
        for (int i = 0; i < 0x100; i++) {
            int32_t v[2] = {rows ? rows[i] - (int32_t)(uintptr_t)depth : -1, offs ? offs[i] : -1};
            h = fnv(h, v, 8);
        }
    }
    return h;
}
int scene_caviar_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    caviar_state[0] = caviar_note(0);
    ((void (*)(void))game_at(0x618d20))();
    caviar_state[1] = caviar_note(0);
    int r = ((int (*)(void))game_at(0x6185a0))();
    caviar_state[2] = caviar_note((uint32_t)r);
    caviar_state[3] = fnv(fnv(2166136261u, game_at(0x9c0830), 1), game_at(0x9b86a0), strlen(game_at(0x9b86a0)));
    log_slots("caviar_life", caviar_state, 8);
    scene_live_state("caviar_life", caviar_state, sizeof caviar_state);
    return r;
}

// ---- `net_open V`: the Jackal session open on a scratch network object (netopen.c, 0x62d9e0) ---------------------------
//
// The game opens the session once, at start, with no command line and no lobby, so it always takes the first failure.
// This step builds a scratch network object with the game's constructor (0x62d6a0), swaps DirectPlayLobbyCreateA in the
// import table for a made-up lobby whose methods record their calls (the connection settings by their contents) and
// fail at a chosen call, replaces the session join (0x62e540) by a recorder for the step, and runs variant V of the open
// by its game address: command lines with /h, /j, /n and an address, the lobby's settings missing, too short, refused,
// without a session, the connect or the interface refused, and a host's and a joiner's success. The calls, the answer
// and the object's words (handles and heap pointers by whether they are set) go into slot V of a state region
// `net_open`. The object is reset by the game's reset afterwards (its events, critical section and block freed) and
// the globals the constructor and the open write are put back.
struct no_mock {
    void **vt;
    uint32_t kind;
};
static struct no_mock no_lobby = {0, 1}, no_dp = {0, 2};
static uint32_t no_state[24], no_h;
static int no_calls, no_fail_at, no_settings_mode, no_settings_flags;
static uint8_t no_obj[0x800] __attribute__((aligned(16)));
static void no_note(uint32_t v) { no_h = (no_h ^ v) * 16777619u; }
static void no_str(const char *s) {
    no_note(s != NULL);
    if (s) no_h = fnv(no_h, s, strlen(s));
}
static uint32_t no_tok(const void *p) {
    if (!p) return 0;
    if (p == &no_lobby) return 0x100;
    if (p == &no_dp) return 0x200;
    if (p == no_obj) return 0x300;
    if (p == game_at(0x9be600)) return 0x9be600;
    return 0xff;
}
static int no_call(uint32_t kind, uint32_t slot) {
    no_note(kind << 8 | slot);
    return ++no_calls == no_fail_at;
}
// A connection's contents: its flags, the session, the player's names, the service GUID and the address.
static void no_conn(const uint32_t *c) {
    no_note(c[0]), no_note(c[1]);
    const uint32_t *s = (const uint32_t *)(uintptr_t)c[2];
    no_note(s != NULL);
    if (s) no_h = fnv(no_h, s, 0x50);
    const uint32_t *pl = (const uint32_t *)(uintptr_t)c[3];
    no_note(pl != NULL);
    if (pl) no_note(pl[0]), no_note(pl[1]), no_str((const char *)(uintptr_t)pl[2]), no_str((const char *)(uintptr_t)pl[3]);
    no_h = fnv(no_h, c + 4, 16);
    no_note(c[9]);
    if (c[8]) no_h = fnv(no_h, (const void *)(uintptr_t)c[8], c[9]);
}
static uint32_t STD no_lobby_create(const void *guid, void **out, void *unk, void *data, uint32_t size) {
    no_note(0x11), no_note(guid != NULL), no_note(unk != NULL), no_note(data != NULL), no_note(size);
    if (no_call(0x10, 0)) return 0x80004005u;
    *out = &no_lobby;
    return 0;
}
static uint32_t STD no_release(struct no_mock *o) { return (uint32_t)no_call(o->kind, 2); }
static uint32_t STD no_connect(struct no_mock *o, uint32_t flags, void **out, void *outer) {
    no_note(flags), no_note(outer != NULL);
    if (no_call(o->kind, 3)) return 0x80004005u;
    *out = &no_dp;
    return 0;
}
static uint32_t STD no_create_address(struct no_mock *o, const void *sp, const void *type, const char *data,
                                      uint32_t n, void *addr, uint32_t *size) {
    no_h = fnv(no_h, sp, 16), no_h = fnv(no_h, type, 16), no_str(data), no_note(n), no_note(addr != NULL);
    no_note(*size);
    if (no_call(o->kind, 4)) return 0x80004005u;
    if (!addr) {
        *size = 24;
        return 0x8877001eu;
    }
    memset(addr, 0x41, 24);
    return 0;
}
static uint32_t STD no_get_settings(struct no_mock *o, uint32_t app, void *buf, uint32_t *size) {
    no_note(app), no_note(buf != NULL);
    if (no_call(o->kind, 8)) return 0x80004005u;
    if (!buf) {
        *size = 0xc0;
        return no_settings_mode == 1 ? 0 : 0x8877001eu;
    }
    uint32_t *c = buf;
    memset(c, 0, 0xc0);
    uint32_t *s = c + 10, *pl = c + 30;
    char *name = (char *)(c + 34);
    strcpy(name, "Lobby Player");
    c[0] = 0x28, c[1] = (uint32_t)no_settings_flags, c[2] = no_settings_mode == 2 ? 0 : (uint32_t)(uintptr_t)s;
    c[3] = (uint32_t)(uintptr_t)pl;
    s[0] = 0x50, s[1] = 0x40, s[10] = 3;
    pl[0] = 0x10, pl[2] = (uint32_t)(uintptr_t)name, pl[3] = (uint32_t)(uintptr_t)name;
    return 0;
}
static uint32_t STD no_set_settings(struct no_mock *o, uint32_t flags, uint32_t app, const uint32_t *conn) {
    no_note(flags), no_note(app), no_conn(conn);
    return no_call(o->kind, 12) ? 0x80004005u : 0;
}
static uint32_t STD no_qi(struct no_mock *o, const void *iid, void **out) {
    no_h = fnv(no_h, iid, 16), no_note(no_tok(out));
    if (no_call(o->kind, 0)) return 0x80004005u;
    *out = &no_dp;
    return 0;
}
static int __attribute__((thiscall)) no_join(void *o, int a, const char *name, int b) {
    no_note(0x540), no_note(no_tok(o)), no_note((uint32_t)a), no_str(name), no_note((uint32_t)b);
    return 0;
}
static void *no_vt_lobby[14], *no_vt_dp[4];
int scene_net_open(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (v < 0 || v >= 24) return -1;
    no_vt_lobby[2] = no_vt_dp[2] = (void *)no_release;
    no_vt_lobby[3] = (void *)no_connect, no_vt_lobby[4] = (void *)no_create_address;
    no_vt_lobby[8] = (void *)no_get_settings, no_vt_lobby[12] = (void *)no_set_settings;
    no_vt_dp[0] = (void *)no_qi;
    no_lobby.vt = no_vt_lobby, no_dp.vt = no_vt_dp;
    static uint8_t saved_g[0x20];
    memcpy(saved_g, game_at(0x9be5f0), sizeof saved_g);
    uint32_t saved_head = *(uint32_t *)game_at(0x9b3374);
    uint32_t *create = import_slot(0x669024), old_create = *create;
    uint8_t *join = game_at(0x62e540), saved_join[5];
    memcpy(saved_join, join, 5);
    memset(no_obj, 0, sizeof no_obj);
    ((void *(__attribute__((thiscall)) *)(void *))game_at(0x62d6a0))(no_obj);
    *create = (uint32_t)(uintptr_t)no_lobby_create;
    code_put_rel32(join, 0xe9, (uint32_t)(uintptr_t)no_join);
    no_h = 2166136261u, no_calls = 0, no_fail_at = 0, no_settings_mode = 0, no_settings_flags = 2;
    // The command lines: none, none with a '/', a host's, a joiner's with an address, a joiner's without.
    static char line[0x200];
    const char *addr_text = game_at(0x697568);
    snprintf(line, sizeof line, "terranx.exe");
    char *cmd = line;
    // Variant: command line kind, the call that fails, the settings' mode (1 missing, 2 no session) and flags.
    static const int vs[][4] = {
        {0, 1, 0, 2},  {1, 0, 1, 2},  {0, 3, 0, 2},  {0, 0, 2, 2},  {0, 4, 0, 2},  {0, 5, 0, 2},  {0, 6, 0, 2},
        {0, 0, 0, 2},  {0, 0, 0, 1},  {2, 0, 0, 2},  {3, 0, 0, 1},  {4, 0, 0, 2},  {3, 2, 0, 2},  {3, 3, 0, 2},
        {2, 2, 0, 2},  {5, 0, 0, 2},  {0, 7, 0, 2},  {6, 0, 0, 2},
    };
    int n = (int)(sizeof vs / sizeof vs[0]);
    uint32_t answer = 0;
    if (v < n) {
        switch (vs[v][0]) {
        case 0: cmd = NULL; break;
        case 1: break;
        case 2: snprintf(line, sizeof line, "terranx.exe /h /nScene Host"); break;
        case 3: snprintf(line, sizeof line, "terranx.exe /j /nJoiner %s 10.0.0.7 /x", addr_text); break;
        case 4: snprintf(line, sizeof line, "terranx.exe /j /nJoiner"); break;
        case 5: snprintf(line, sizeof line, "terranx.exe /nAlone /h /j %s1.2.3.4", addr_text); break;
        case 6: snprintf(line, sizeof line, "/q/h/n"); break;
        }
        no_fail_at = vs[v][1], no_settings_mode = vs[v][2], no_settings_flags = vs[v][3];
        answer = (uint32_t)((int(__attribute__((thiscall)) *)(void *, char *, const void *, uint32_t, uint32_t))game_at(
            0x62d9e0))(no_obj, cmd, game_at(0x689218), 3, 9);
        no_str(cmd);
    }
    no_note(answer);
    static const int words[] = {0x44, 0xd8, 0xdc, 0xe0, 0xe4, 0x6d4, 0x6d8, 0x6dc, 0x6e4, 0x6fc, 0x760, 0x764, 0x28};
    for (unsigned i = 0; i < sizeof words / sizeof *words; i++) no_note(*(uint32_t *)(no_obj + words[i]));
    static const int ptrs[] = {4, 8, 0xc, 0x10, 0x14, 0x18, 0x1c, 0x20, 0x24, 0x6e0, 0x6e8};
    for (unsigned i = 0; i < sizeof ptrs / sizeof *ptrs; i++) no_note(*(uint32_t *)(no_obj + ptrs[i]) != 0);
    no_note(no_tok((void *)(uintptr_t)*(uint32_t *)(no_obj + 0x1c)));
    no_note(no_tok((void *)(uintptr_t)*(uint32_t *)game_at(0x9be600)));
    no_note(*(uint32_t *)(no_obj + 0x6e8) == (uint32_t)(uintptr_t)game_at(0x689218));
    no_state[v] = no_h;
    // Clean up: the globals back (no DirectPlay object), then the object reset (handles, critical section, block).
    *create = old_create;
    memcpy(join, saved_join, 5);
    memcpy(game_at(0x9be5f0), saved_g, sizeof saved_g);
    *(uint32_t *)game_at(0x9be600) = 0;
    ((void(__attribute__((thiscall)) *)(void *))game_at(0x62e010))(no_obj);
    memcpy(game_at(0x9be5f0), saved_g, sizeof saved_g);
    *(uint32_t *)game_at(0x9b3374) = saved_head;
    log_slots("net_open", no_state, 24);
    scene_live_state("net_open", no_state, sizeof no_state);
    return (int)answer;
}
