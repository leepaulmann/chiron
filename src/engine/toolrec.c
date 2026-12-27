// Chiron: the toolkit's remaining small functions in 0x5f0000-0x62ffff that only the padding before them shows (no
// code reaches most of them any more): the window helpers (the user-data refresh 0x5f0540, the key ring match
// 0x5f5f60, the PullDown reset 0x5f8970), the Menu's line table (its clear 0x5fae70 and rename 0x5fb5a0), the message
// pumps 0x5fcc20..0x5fd220, the Text reader's buffers and line readers (0x5fd8d0, 0x5fdc80, 0x5fdd80) and its
// constructor and destructor, the Palette's cycle lookups (0x5fe900, 0x5fe950) and its two fades (0x5ff930 to a
// palette, 0x5ffb10 to one colour); BasePop's text (0x601a40); the edit box's window procedure (0x609bf0); the
// StringBox's scroll copy (0x60c1e0) and id list removals (0x6298b0, 0x629980); the RadioButton's forwarders
// (0x60cee0, 0x60cf20); the combined widget's dispatch slots and set-ups (0x612ef0..0x613260, 0x613400, 0x613530,
// 0x613610); the file widget's pattern, names and cancel (0x6142d0, 0x614320, 0x614b60); EditBox_init_font (0x615180);
// CaviarData's list, palette and block helpers (0x616b40, 0x616c80, 0x616d40) and its loader's C runtime wrappers
// (0x618e10..0x618e90); the Model's extent, flagged draw, four part adders, words, target and the Caviar box
// (0x617080..0x618560); the button set-ups with an owner (0x625340, 0x625380); the two [0, 1) random generators
// (0x6257b0, 0x625850); the log line (0x626190); the three number popups (0x6279c0, 0x627a90, 0x627b60); two
// constructors (0x6283a0, 0x6283c0) and the byte swap (0x628a80); and the FLIC player's frame, skip, seek, clear and
// background copies (0x62a120, 0x62a210, 0x62a2c0, 0x62ab10, 0x62b600, 0x62b780). The stubs left in this range
// (lone `ret`s and two- or three-byte answers, too short for a jump) are listed in smallfn.c's header.
// Copyright (C) 2026 Chiron contributors. GPL-3.0-or-later.
//
// None has a shadow check: the game's calls run ours in every mode, as a screen's do. This module's sweep (chained
// from smallfn's) checks them on scratch memory as smallfn.c does: each function runs once as the original (through
// its trampoline) and once as ours from the same bytes and game words, with every game function it calls patched over
// for the run with a recorder (a jmp to a stub that logs `this` and the arguments, answers a made-up value, or what a
// per-callee action works out, and pops what the callee pops), the C runtime's heap, file and string-to-number calls
// mocked by shadow-only hooks for calls on the sweep's thread, and the imports it uses swapped in the import table.
// Pointers into the sweep thread's stack are logged as one constant, since the two runs' frames differ; what such a
// pointer points at is logged by the callee's action where it matters. The two runs' call logs, answers, popped
// bytes, scratch bytes and the game words listed in `words` are compared.
//
// Quirks kept: the Palette's cycle removal (0x5fe950) moves only the next entry down, (4 - k) times over the same
// slot, so the entry after it is left twice; both fades divide by their step count, so a step count of 0 with colours
// to fade divides by zero (the sweep never asks for it); the Text line reader (0x5fdc80) hands a null pointer to the
// arena's copy at the end of the file; the key ring match (0x5f5f60) reads the ring backwards from the ring pointer
// without moving it.
//
// The combined widget's SpriteBox slots (0x612ef0, 0x612f40, 0x612f60) answer whatever eax held when the kind is not
// 8, so the sweep doesn't compare their answers; ours answers the kind. The FLIC seek (0x62a2c0) with nothing to skim
// seeks to a word of its frame it never set (see there); the sweep asks only for frames it skims. The number popups
// hand atoi the popup's answer text (0x9bb5e8) as it stands.

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code.h"
#include "game.h"
#include "hooks.h"
#include "shadow.h"

#define STD __attribute__((stdcall))
#define R32(a) (*(volatile int32_t *)(a))
#define W32(a, v) (*(volatile int32_t *)(a) = (int32_t)(v))
#define R8(a) (*(volatile uint8_t *)(a))
#define G32(addr) (*(volatile int32_t *)game_at(addr))
#define P(v) ((uint8_t *)(intptr_t)(v))
#define I(p) ((int32_t)(intptr_t)(p))

typedef int(THISCALL *vfn0)(void *);
typedef int(THISCALL *vfn1)(void *, int);
#define VSLOT(obj, off) ((void *)(intptr_t)R32(R32(obj) + (off)))
static int vcall0(void *o, int off) { return ((vfn0)VSLOT(o, off))(o); }
static int vcall1(void *o, int off, int a) { return ((vfn1)VSLOT(o, off))(o, a); }

static int THISCALL call_t0(uint32_t fn, void *self) { return ((int(THISCALL *)(void *))game_at(fn))(self); }
static int THISCALL call_t1(uint32_t fn, void *self, int a) { return ((int(THISCALL *)(void *, int))game_at(fn))(self, a); }
static int call_c0(uint32_t fn) { return ((int (*)(void))game_at(fn))(); }
static int call_c1(uint32_t fn, int a) { return ((int (*)(int))game_at(fn))(a); }
static int call_c2(uint32_t fn, int a, int b) { return ((int (*)(int, int))game_at(fn))(a, b); }
static int call_c3(uint32_t fn, int a, int b, int c) { return ((int (*)(int, int, int))game_at(fn))(a, b, c); }

static void crt_free(void *p) { call_c1(0x644ef2, I(p)); }
static void *mem_get(int n) { return P(call_c1(0x5d4510, n)); }
static void op_delete(void *p) { call_c1(0x64557f, I(p)); }

// The imports, called through the import table so that the sweep's swaps see them.
#define IMP(slot, type) ((type)(intptr_t)G32(slot))
typedef int(STD *peek_fn)(int32_t *, int32_t, int, int, int);
typedef int(STD *msg_fn)(int32_t *);
static int peek(int32_t *m, int32_t h, int lo, int hi, int rm) { return IMP(0x669358, peek_fn)(m, h, lo, hi, rm); }
static void translate(int32_t *m) { IMP(0x66935c, msg_fn)(m); }
static void dispatch(int32_t *m) { IMP(0x669340, msg_fn)(m); }
static uint32_t time_now(void) { return (uint32_t)IMP(0x669368, int(STD *)(void))(); }
static int animate_palette(int32_t pal, int first, int count, void *entries) {
    return IMP(0x6690a8, int(STD *)(int32_t, int, int, void *))(pal, first, count, entries);
}

// ---- The window helpers ----

// 0x5f0540, a callback (hwnd, lparam): the window kept in the HWND's user data refreshes (slot 0x108), and so does
// the part at +0xf0 (its slot 0x174) if there is one.
int STD tr_win_user_refresh(int32_t hwnd, int32_t lparam) {
    (void)lparam;
    uint8_t *w = P(IMP(0x66934c, int(STD *)(int32_t, int))(hwnd, -21));
    if (w) {
        vcall0(w, 0x108);
        uint8_t *part = P(R32(w + 0xf0));
        if (part) vcall0(part, 0x174);
    }
    return 1;
}

// 0x5f5f60: whether the last n typed keys differ from text: the key ring (0x9b7b48..0x9b7b51) is read backwards from
// its pointer 0x696d5c, wrapping from below the ring's start to 0x9b7b51; 0 when they match.
int tr_key_ring_differs(const uint8_t *text, int n) {
    const uint8_t *p = text + n - 1;
    uint8_t *r = P(G32(0x696d5c));
    uint8_t *ring = game_at(0x9b7b48);
    for (int i = n; i > 0; i--) {
        if (*r != *p) return 1;
        r--, p--;
        if (r < ring) r = game_at(0x9b7b51);
    }
    return 0;
}

// 0x5f8970: a PullDown back to empty: its lines cleared (0x5f9100), the window closed (0x5d4e40), the selection
// -1, the line words cleared and the default colours (0x9b7b58, 0x9b7b5c) copied in.
int THISCALL tr_pulldown_reset(uint8_t *s) {
    call_t0(0x5f9100, s);
    call_t0(0x5d4e40, s);
    W32(s + 0xf28, -1);
    W32(s + 0xf18, 0), W32(s + 0xf1c, 0), W32(s + 0xf20, 0), W32(s + 0xf24, 0);
    W32(s + 0xf30, 0), W32(s + 0xf2c, 0);
    int32_t c = G32(0x9b7b58);
    W32(s + 0xf38, c);
    W32(s + 0xf3c, G32(0x9b7b5c));
    return c;
}

// ---- The Menu's line table: 15 entries of 0x14 bytes at 0xa38 (id, text, byte flag, hot-key pointer, PullDown) ----

// 0x5fae70: every entry emptied (its text freed, its PullDown deleted), then the counts cleared.
void THISCALL tr_menu_clear(uint8_t *s) {
    for (int k = 0; k < 15; k++) {
        uint8_t *e = s + 0xa38 + 0x14 * k;
        if (R32(e + 4)) {
            crt_free(P(R32(e + 4)));
            W32(e + 4, 0);
        }
        W32(e, -1);
        R8(e + 8) = 0;
        W32(e + 0xc, 0);
        uint8_t *pd = P(R32(e + 0x10));
        if (pd) {
            vcall1(pd, 0, 1);
            W32(e + 0x10, 0);
        }
    }
    W32(s + 0xa14, 0), W32(s + 0xa18, 0), W32(s + 0xa20, 0), W32(s + 0xa24, -1);
}

// 0x5fb5a0: the title of entry `id` set to text (3 without a text, 0xb for an unknown id, 4 when the copy can't be
// had, which also takes one off the count at 0xa18). An '&' not followed by a space marks the hot key: it is left
// out of the copy unless doubled, and the entry's hot-key pointer is set to the character after it (none for "&&").
// The text ends with the string at 0x696e44, and the menu redraws (slot 0x170).
int THISCALL tr_menu_rename(uint8_t *s, int id, char *text) {
    if (!text) return 3;
    int k;
    for (k = 0; k < 15; k++) {
        int32_t v = R32(s + 0xa38 + 0x14 * k);
        if (v == -1) return 0xb;
        if (v == id) break;
    }
    if (k == 15) return 0xb;
    uint8_t *e = s + 0xa38 + 0x14 * k;
    if (R32(e + 4)) crt_free(P(R32(e + 4)));
    char *buf = mem_get((int)strlen(text) + 3);
    W32(e + 4, I(buf));
    if (!buf) {
        W32(s + 0xa18, R32(s + 0xa18) - 1);
        return 4;
    }
    buf[0] = 0;
    W32(e + 0xc, 0);
    char *amp = strchr(text, '&');
    if (amp && amp[1] != ' ') {
        buf[0] = 0;
        *amp = 0;
        strcat(buf, text);
        char next = amp[1];
        *amp = '&';
        if (next != '&') W32(e + 0xc, I(buf + strlen(buf)));
        strcat(buf, amp + 1);
    } else {
        strcat(buf, text);
    }
    strcat(buf, (const char *)game_at(0x696e44));
    vcall0(s, 0x170);
    return 0;
}

// ---- The message pumps ----
//
// Each pump steps the video player (0x636300) and the network's tick (0x62d5d0), then takes one message of its
// range (or every one, the loops, which end with the network's other tick 0x62d5b0) and translates and dispatches it.

static int pump_one(int lo, int hi) {
    int32_t m[7];
    call_c0(0x636300);
    call_c0(0x62d5d0);
    int r = peek(m, 0, lo, hi, 1);
    if (!r) return r;
    translate(m);
    dispatch(m);
    return 1;
}
int tr_pump_keys_one(void) { return pump_one(0x100, 0x108); }     // 0x5fcc20
int tr_pump_keys_one_b(void) { return pump_one(0x100, 0x108); }   // 0x5fccf0
int tr_pump_char_one(void) { return pump_one(0x102, 0x102); }     // 0x5fcf90
int tr_pump_mouse_one_b(void) { return pump_one(0x200, 0x209); }  // 0x5fd050

static int pump_all(int lo, int hi, int flag) {
    int32_t m[7];
    if (flag) G32(0x9b7b9c) = flag;
    for (;;) {
        call_c0(0x636300);
        call_c0(0x62d5d0);
        if (!peek(m, 0, lo, hi, 1)) break;
        translate(m);
        dispatch(m);
        if (flag) G32(0x9b7b9c) = flag;
    }
    if (flag) G32(0x9b7b9c) = 0;
    return call_c0(0x62d5b0);
}
int tr_pump_keys_all_flag(void) { return pump_all(0x100, 0x108, 2); }  // 0x5fcc70
int tr_pump_keys_all(void) { return pump_all(0x100, 0x108, 0); }       // 0x5fcd40

// 0x5fcda0: one mouse move, with no video or network step.
int tr_pump_move_one(void) {
    int32_t m[7];
    if (!peek(m, 0, 0x200, 0x200, 1)) return 0;
    translate(m);
    dispatch(m);
    return 1;
}

// A mouse message, and for a left or right press the release that follows it on the same window, if it is there.
static void mouse_follow(int32_t *m, int msg, int up) {
    if (m[1] == msg && peek(m, m[0], up, up, 1)) {
        translate(m);
        dispatch(m);
    }
}
// 0x5fcdf0: one mouse message (with its release).
int tr_pump_mouse_one(void) {
    int32_t m[7];
    call_c0(0x636300);
    call_c0(0x62d5d0);
    int r = peek(m, 0, 0x200, 0x209, 1);
    if (!r) return r;
    translate(m);
    dispatch(m);
    if (m[1] == 0x201) {
        if (peek(m, m[0], 0x202, 0x202, 1)) {
            translate(m);
            dispatch(m);
            return 1;
        }
    }
    mouse_follow(m, 0x204, 0x205);
    return 1;
}
// 0x5fcec0: every mouse message (each press with its release).
int tr_pump_mouse_all(void) {
    int32_t m[7];
    for (;;) {
        call_c0(0x636300);
        call_c0(0x62d5d0);
        if (!peek(m, 0, 0x200, 0x209, 1)) break;
        translate(m);
        dispatch(m);
        if (m[1] == 0x201 && peek(m, m[0], 0x202, 0x202, 1)) {
            translate(m);
            dispatch(m);
            continue;
        }
        mouse_follow(m, 0x204, 0x205);
    }
    return call_c0(0x62d5b0);
}
// 0x5fd0a0: every mouse message, with the task flag 8 set meanwhile.
int tr_pump_mouse_all_flag(void) { return pump_all(0x200, 0x209, 8); }

// 0x5fd1c0 and 0x5fd220: every message of a range thrown away, the press words cleared, then the network's tick.
static int pump_drop(int lo, int hi) {
    int32_t m[7];
    while (peek(m, 0, lo, hi, 1)) {
    }
    G32(0x9b7acc) = 0;
    G32(0x9b7ad0) = 0;
    return call_c0(0x62d5d0);
}
int tr_pump_drop_keys(void) { return pump_drop(0x100, 0x108); }   // 0x5fd1c0
int tr_pump_drop_mouse(void) { return pump_drop(0x200, 0x209); }  // 0x5fd220

// ---- The Text reader (the file at 0x154, the line buffer at 0x158, the field buffer at 0x15c, the cursor 0x150) ----

// 0x5fd8d0: the file closed and both buffers made again, n bytes each; 4 when either can't be had.
int THISCALL tr_text_buffers(uint8_t *s, int n) {
    if (R32(s + 0x154)) {
        call_c1(0x645598, R32(s + 0x154));
        W32(s + 0x154, 0);
    }
    if (R32(s + 0x158)) {
        crt_free(P(R32(s + 0x158)));
        W32(s + 0x158, 0);
    }
    if (R32(s + 0x15c)) {
        crt_free(P(R32(s + 0x15c)));
        W32(s + 0x15c, 0);
    }
    W32(s + 0x158, I(mem_get(n)));
    if (!R32(s + 0x158)) return 4;
    W32(s + 0x15c, I(mem_get(n)));
    return R32(s + 0x15c) ? 0 : 4;
}

static int arena_copy(int32_t text) { return call_t1(0x616970, game_at(0x9b90d8), text); }

// 0x5fdc80: the next line read (up to 0x1ff bytes, its line feed and spaces trimmed, the cursor set to it) and a copy
// of it made in the strings' arena 0x9b90d8; at the end of the file the buffer is emptied and the copy is of a null
// pointer, and a failed read copies the emptied buffer.
int THISCALL tr_text_read_line(uint8_t *s) {
    uint8_t *f = P(R32(s + 0x154));
    if (R8(f + 0xc) & 0x10) {
        R8(R32(s + 0x158)) = 0;
        return arena_copy(0);
    }
    if (!call_c3(0x64726a, R32(s + 0x158), 0x1ff, I(f))) {
        R8(R32(s + 0x158)) = 0;
        return arena_copy(R32(s + 0x158));
    }
    call_c1(0x600820, R32(s + 0x158));
    call_c1(0x6007b0, R32(s + 0x158));
    W32(s + 0x150, R32(s + 0x158));
    return arena_copy(R32(s + 0x150));
}

// 0x5fdd80: the next comma-separated field copied into the field buffer (the cursor moved past its comma), its spaces
// trimmed, and a copy made in the arena.
int THISCALL tr_text_field_copy(uint8_t *s) {
    uint8_t *out = P(R32(s + 0x15c));
    while (R8(R32(s + 0x150)) && R8(R32(s + 0x150)) != ',') {
        *out++ = R8(R32(s + 0x150));
        W32(s + 0x150, R32(s + 0x150) + 1);
    }
    *out = 0;
    if (R8(R32(s + 0x150))) W32(s + 0x150, R32(s + 0x150) + 1);
    call_c1(0x6007b0, R32(s + 0x15c));
    return arena_copy(R32(s + 0x15c));
}

// 0x5fdf40 and 0x5fdf60: a reader's constructor (its arena at +0x104 built) and destructor.
uint8_t *THISCALL tr_text_ctor(uint8_t *s) {
    call_t0(0x5d4560, s + 0x104);
    W32(s + 0x100, 0);
    s[0] = 0;
    return s;
}
int THISCALL tr_text_dtor(uint8_t *s) {
    W32(s + 0x100, 0);
    s[0] = 0;
    return call_t0(0x5d45b0, s + 0x104);
}

// ---- The Palette: 256 colours, the cycles' table at 0x404 (5 entries of 0x10 bytes: id, Time, first and count
// bytes, two spare bytes, the saved colours) and the change counter at 0x400 ----

// 0x5fe900: the cycle `id` restarted (its Time's 0x616730); the answer is the Time's, or the entry's address.
int THISCALL tr_pal_cycle_restart(uint8_t *s, int id) {
    int k;
    for (k = 0; k < 5; k++) {
        int32_t v = R32(s + 0x404 + 16 * k);
        if (id == v || v == -1) break;
    }
    uint8_t *e = s + 16 * k;
    if (R32(e + 0x404) != id) return I(e);
    return call_t0(0x616730, P(R32(e + 0x408)));
}

// The palette put on the screen: through DirectDraw's palette when 0x9bc494 is set, else the GDI palette's colours
// 10..245 (the class's 0x5de8f0 first, and AnimatePalette when the palette changed since).
static void pal_show(uint8_t *s) {
    if (G32(0x9bc494)) {
        uint8_t *dd = P(G32(0x9bc4a0));
        if (dd) ((int(STD *)(void *, int, int, int, void *))VSLOT(dd, 0x18))(dd, 0, 0, 0x100, s);
        return;
    }
    if (!G32(0x9b8178)) return;
    G32(0x9b8180) = I(s);
    call_t1(0x5de8f0, game_at(0x9b7490), I(s));
    if (G32(0x9b8188)) return;
    if (G32(0x9b8184) == R32(s + 0x400)) return;
    animate_palette(G32(0x9b8178), 10, 0xec, s + 0x28);
    G32(0x9b8184) = R32(s + 0x400);
}

// 0x5fe950: the cycle `id` removed: its Time deleted, its colours put back from the saved copy and shown, the copy
// freed, and the next entry moved down.
void THISCALL tr_pal_cycle_remove(uint8_t *s, int id) {
    int k;
    for (k = 0; k < 5; k++) {
        int32_t v = R32(s + 0x404 + 16 * k);
        if (id == v || v == -1) break;
    }
    uint8_t *e = s + 16 * k;
    if (R32(e + 0x404) != id) return;
    uint8_t *t = P(R32(e + 0x408));
    if (t) {
        call_t0(0x616200, t);
        op_delete(t);
        W32(e + 0x408, 0);
    }
    uint8_t *saved = s + 0x410 + 16 * k;
    memcpy(s + 4 * R8(e + 0x40c), P(R32(saved)), 4u * R8(e + 0x40d));
    pal_show(s);
    if (R32(saved)) {
        crt_free(P(R32(saved)));
        W32(saved, 0);
    }
    if (k < 4)
        for (int n = 4 - k; n > 0; n--) {
            W32(e + 0x404, R32(e + 0x414));
            R8(e + 0x40c) = R8(e + 0x41c);
            R8(e + 0x40d) = R8(e + 0x41d);
            W32(e + 0x408, R32(e + 0x418));
            W32(saved, R32(s + 0x420 + 16 * k));
        }
}

// The end of a fade: the change counter set to a random number other than 0 (the game's range 0x625810), called
// through the original's own call at `site` (0x5ffaec, 0x5ffd61), which patches.c points at a generator of its own
// under CHIRON_FIXED_TIME.
static void pal_new_stamp(uint8_t *s, uint32_t site) {
    uint8_t *call = game_at(site);
    int (*random)(int, int) = (int (*)(int, int))(call + 5 + *(int32_t *)(call + 1));
    W32(s + 0x400, 0);
    do W32(s + 0x400, random(0, 0xffff));
    while (!R32(s + 0x400));
}

// 0x5ff930: colours first..first+count-1 faded from the palette as it is to `target` in `steps` steps, each shown
// with AnimatePalette and held for `delay` ms of timeGetTime; 7 without a GDI palette, 0x10 without a target, and
// nothing at all while 0x9b8188 is set.
int THISCALL tr_pal_fade_to(uint8_t *s, const uint8_t *target, int first, int count, int steps, uint32_t delay) {
    uint8_t from[0x400], to[0x400];
    if (G32(0x9b8188)) return 0;
    if (!G32(0x9b8178)) return 7;
    if (!target) return 0x10;
    memcpy(from, s, 0x400);
    memcpy(to, target, 0x400);
    for (int j = 0, left = steps; j < steps + 1; j++, left--) {
        uint32_t t0 = time_now();
        for (int i = first; i < first + count; i++)
            for (int c = 0; c < 3; c++) s[4 * i + c] = (uint8_t)((from[4 * i + c] * left + to[4 * i + c] * j) / steps);
        animate_palette(G32(0x9b8178), first, count, s + 4 * first);
        while (time_now() - t0 < delay) {
        }
    }
    pal_new_stamp(s, 0x5ffaec);
    return 0;
}

// 0x5ffb10: colours first..first+count-1 faded to colour `index` (as it was at the start) in `steps` steps, after
// the palette is shown once as it is.
int THISCALL tr_pal_fade_to_colour(uint8_t *s, int index, int first, int count, int steps, uint32_t delay) {
    uint8_t from[0x400];
    if (!G32(0x9b8178)) return 7;
    if (G32(0x9b8188)) return 0;
    uint32_t colour = (uint32_t)R32(s + 4 * index);
    memcpy(from, s, 0x400);
    pal_show(s);
    for (int j = 0, left = steps; j < steps + 1; j++, left--) {
        uint32_t t0 = time_now();
        for (int i = first; i < first + count; i++)
            for (int c = 0; c < 3; c++)
                s[4 * i + c] = (uint8_t)((from[4 * i + c] * left + (int)((colour >> (8 * c)) & 0xff) * j) / steps);
        animate_palette(G32(0x9b8178), first, count, s + 4 * first);
        while (time_now() - t0 < delay) {
        }
    }
    pal_new_stamp(s, 0x5ffd61);
    return 0;
}

// ---- The toolkit's widgets ----

// 0x601a40: a BasePop's text at 0xa48 set to a copy of text (3 without one, 4 when the copy can't be had).
int THISCALL tr_pop_set_text(uint8_t *s, const char *text) {
    if (!text) return 3;
    if (R32(s + 0xa48)) {
        crt_free(P(R32(s + 0xa48)));
        W32(s + 0xa48, 0);
    }
    char *buf = mem_get((int)strlen(text) + 1);
    W32(s + 0xa48, I(buf));
    if (!buf) return 4;
    buf[0] = 0;
    strcat((char *)P(R32(s + 0xa48)), text);
    return 0;
}

// 0x609bf0, a subclassed edit box's window procedure: WM_SETFOCUS and WM_KILLFOCUS (7, 8) from outside the window
// (0x6692dc says the other window is not its child) tell the window (slot 0xf8) unless its flag 0x1000 is set or no
// window is up (0x9b7b28); a window with no Win in its user data answers 0 to them; the rest goes to the game's
// window procedure 0x5d5c50 through CallWindowProcA.
int STD tr_edit_proc(int32_t hwnd, int msg, int32_t wparam, int32_t lparam) {
    if ((unsigned)msg >= 7 && (unsigned)msg <= 8 && !IMP(0x6692dc, int(STD *)(int32_t, int32_t))(hwnd, wparam)) {
        uint8_t *w = P(IMP(0x66934c, int(STD *)(int32_t, int))(hwnd, -21));
        if (!w) return 0;
        if (!(R32(w + 0x98) & 0x1000) && G32(0x9b7b28)) vcall0(w, 0xf8);
    }
    return IMP(0x6692ac, int(STD *)(void *, int32_t, int, int32_t, int32_t))(game_at(0x5d5c50), hwnd, msg, wparam, lparam);
}

// 0x60c1e0: a StringBox scrolls its Buffer by one line height (the Win part's 0x40) in direction dir (0 up, 1 down,
// 2 left, 3 right) with the Buffer copy 0x5dff00, after 0x5d8000 on the Buffer part; the answer is the copy's, or for
// another dir the end offset it worked out.
typedef int(THISCALL *copy7_fn)(void *, int32_t, int, int, int, int, int, int);
static int buffer_copy(void *dst, int32_t src, int a, int b, int c, int d, int e, int f) {
    return ((copy7_fn)game_at(0x5dff00))(dst, src, a, b, c, d, e, f);
}
int THISCALL tr_sb_scroll_copy(uint8_t *s, int dir) {
    uint8_t *part = s + R32(R32(s) + 4) + 0x444;
    call_t1(0x5d8000, part, I(part + 0x30));
    int32_t vbt = R32(s);
    uint8_t *w = s + R32(vbt + 8);
    int m = R32(w + 0x40), pitch = R32(w + 0x64), h = R32(w + 0x68), len, k;
    if (dir == 0 || dir == 2) len = (R32(w + 0x58) - 1) * h, k = R32(w + 0x54) - 1;
    else len = R32(w + 0x58) * h, k = R32(w + 0x54) - 2;
    int end = pitch - m + k * pitch;
    int32_t src = s ? I(s + R32(vbt + 4) + 0x444) : 0;
    uint8_t *dst = s + R32(vbt + 4) + 0x444;
    switch ((unsigned)dir) {
    case 0: return buffer_copy(dst, src, m, h, m, 0, end - m, len);
    case 1: return buffer_copy(dst, src, pitch + m, 0, m, 0, end - m, len);
    case 2: return buffer_copy(dst, src, m, 0, m, h, end - m, len);
    case 3: return buffer_copy(dst, src, m, 0, pitch + m, 0, end - m, len);
    }
    return end;
}

// 0x60cee0 and 0x60cf20, the RadioButton's forwarders from its part at -0x48: with the button's flag 0x40 and a
// group (+0x7c), the group's slot 0x20 (no argument; else 0) or 0x24 (the argument; else the argument back).
int THISCALL tr_radio_fwd_20(uint8_t *p) {
    uint8_t *o = p + R32(R32(p - 0x48) + 4);
    if ((R8(o + 0x50) & 0x40) && R32(o + 0x7c)) return vcall0(P(R32(o + 0x7c)), 0x20);
    return 0;
}
int THISCALL tr_radio_fwd_24(uint8_t *p, int a) {
    uint8_t *o = p + R32(R32(p - 0x48) + 4);
    if ((R8(o + 0x50) & 0x40) && R32(o + 0x7c)) return vcall1(P(R32(o + 0x7c)), 0x24, a);
    return a;
}

// The combined widget at 0x21d0 of a BasePop (its kind at -8 from the part these are called on): the slots that pass
// an event on to the SpriteBox part (kind 8, at -0x8c). When they don't, the answer is what eax held, so the sweep
// doesn't compare it.
typedef int(THISCALL *vfn2)(void *, int, int);
int THISCALL tr_widget_sb_330(uint8_t *p, int a, int b) {
    if (R32(p - 8) == 8) return ((vfn2)game_at(0x611330))(p - 0x8c, a, b);
    return R32(p - 8);
}
int THISCALL tr_widget_sb_1a0(uint8_t *p, int a, int b) {
    int kind = R32(p - 8);
    if (kind == 4 || kind != 8) return kind;
    return ((vfn2)game_at(0x6111a0))(p - 0x8c, a, b);
}
int THISCALL tr_widget_sb_290(uint8_t *p, int a, int b) {
    if (R32(p - 8) == 8) return ((vfn2)game_at(0x611290))(p - 0x8c, a, b);
    return R32(p - 8);
}
int THISCALL tr_widget_sb_1f0(uint8_t *p, int a, int b) {
    if (R32(p - 8) == 8) return ((vfn2)game_at(0x6111f0))(p - 0x8c, a, b);
    return R32(p - 8);
}

// 0x612fe0, 0x6130e0 and 0x613180: the dispatches by the kind (at -0xa20 for the first, else at -8): 1 CheckBox
// (-0x114), 2 RadioButton (-0x140), 4 EditGroup (-4), 8 SpriteBox (-0x8c), 16 the edit box (-0x12c).
typedef int(THISCALL *vfn4)(void *, int, int, int, int);
int THISCALL tr_widget_event4(uint8_t *p, int a, int b, int c, int d) {
    switch (R32(p - 0xa20)) {
    case 1: return ((vfn4)game_at(0x60e800))(p - 0x114, a, b, c, d);
    case 2: return ((vfn4)game_at(0x60a670))(p - 0x140, a, b, c, d);
    case 4: return ((vfn4)game_at(0x611af0))(p - 4, a, b, c, d);
    case 8: return ((vfn4)game_at(0x610540))(p - 0x8c, a, b, c, d);
    case 16: return ((vfn4)game_at(0x60d1f0))(p - 0x12c, a, b, c, d);
    }
    return 7;
}
int THISCALL tr_widget_event1(uint8_t *p, int a) {
    int kind = R32(p - 8);
    switch (kind) {
    case 1: return call_t1(0x60fb90, p - 0x114, a);
    case 2: return call_t1(0x60c7c0, p - 0x140, a);
    case 4: return call_t1(0x612670, p - 4, a);
    case 8: return call_t1(0x6115e0, p - 0x8c, a);
    case 16: return call_t1(0x60e300, p - 0x12c, a);
    }
    return kind - 1;
}
int THISCALL tr_widget_event0(uint8_t *p) {
    int kind = R32(p - 8);
    switch (kind) {
    case 1:
    case 2:
    case 8:
    case 16: return call_t0(0x5ecd20, p + R32(R32(p - 0x188) + 4) - 0x188);
    case 4: return call_t0(0x6126c0, p - 4);
    }
    return kind - 1;
}
// 0x613260: for a RadioButton (kind 2), as tr_radio_fwd_24 from the widget's side.
int THISCALL tr_widget_radio_24(uint8_t *p, int a) {
    if (R32(p - 8) != 2) return a;
    int off = R32(R32(p - 0x188) + 4);
    uint8_t *o = p + off - 0x140;
    if ((R8(p + off - 0xf0) & 0x40) && R32(o + 0x7c)) return vcall1(P(R32(o + 0x7c)), 0x24, a);
    return a;
}

// 0x613400, 0x613530 and 0x613610: the combined widget's set-ups (as 0x6136b0 with an arena): each part is cleared
// and its Dialog part (at the part's vbtable +8) attached with the same arguments: the edit box (+0x44, 0x60d1b0),
// the widget itself (0x609f20), the CheckBox (+0x58, 0x60e7c0), the SpriteBox's own init (+0x70) and the EditGroup
// (+0xf8, 0x611a90); the first that fails ends it with its answer.
typedef int(THISCALL *init5_fn)(void *, int, int, int, int, int);
static int part_init(uint8_t *part, uint32_t fn, int n, const int *a) {
    uint8_t *d = part + R32(R32(part) + 8);
    if (n == 2) return ((vfn2)game_at(fn))(d, a[0], a[1]);
    return ((init5_fn)game_at(fn))(d, a[0], a[1], a[2], a[3], a[4]);
}
static int widget_init(uint8_t *s, uint32_t fn, uint32_t sb_fn, int n, const int *a) {
    int r;
    call_t0(0x60d1b0, s + 0x44);
    if ((r = part_init(s + 0x44, fn, n, a))) return r;
    call_t0(0x609f20, s);
    if ((r = part_init(s, fn, n, a))) return r;
    call_t0(0x60e7c0, s + 0x58);
    if ((r = part_init(s + 0x58, fn, n, a))) return r;
    if (n == 2) r = ((vfn2)game_at(sb_fn))(s + 0x70, a[0], a[1]);
    else r = ((init5_fn)game_at(sb_fn))(s + 0x70, a[0], a[1], a[2], a[3], a[4]);
    if (r) return r;
    call_t0(0x611a90, s + 0xf8);
    return part_init(s + 0xf8, fn, n, a);
}
int THISCALL tr_widget_init_2(uint8_t *s, int a, int b) {
    int v[2] = {a, b};
    return widget_init(s, 0x609470, 0x610480, 2, v);
}
int THISCALL tr_widget_init_5(uint8_t *s, int a, int b, int c, int d, int e) {
    int v[5] = {a, b, c, d, e};
    return widget_init(s, 0x609730, 0x6104d0, 5, v);
}
int THISCALL tr_widget_init_3(uint8_t *s, int a, int b) {
    int v[2] = {a, b};
    return widget_init(s, 0x6097f0, 0x610510, 2, v);
}

// ---- The file widget ----

// 0x6142d0: the pattern at 0x531 set (up to 0x104 characters, else 3; emptied for none).
int THISCALL tr_fw_set_pattern(uint8_t *s, const char *pattern) {
    if (!pattern) {
        R8(s + 0x531) = 0;
        return 0;
    }
    if (strlen(pattern) > 0x104) return 3;
    R8(s + 0x531) = 0;
    strcat((char *)s + 0x531, pattern);
    return 0;
}
// 0x614320: the name, folder, file and pattern texts emptied and the word at 0x514 cleared.
int THISCALL tr_fw_clear_names(uint8_t *s) {
    R8(s + 0x208) = 0, R8(s + 0x30c) = 0, R8(s + 0x410) = 0, R8(s + 0x531) = 0;
    W32(s + 0x514, 0);
    return 0;
}
// 0x614b60: the delay at 0x638 set to 300 and the list (0x63c) told (its slot 0xe8).
int THISCALL tr_fw_delay(uint8_t *s) {
    W32(s + 0x638, 300);
    return vcall0(P(R32(s + 0x63c)), 0xe8);
}
// 0x615180, EditBox_init_font: the edit box's Buffer part given the font (0x5dac70) and the box set up (EditBox_init,
// 0x614fe0) with the font's line height (0x5dcab0) + 2; 3 without a font. The sixth argument is not used.
int THISCALL tr_edit_init_font(uint8_t *s, int32_t font, int x, int y, int w, int parent, int unused) {
    if (!font) return 3;
    uint8_t *part = s + 0x444;
    ((vfn4)game_at(0x5dac70))(part, font, 0, 0, 0);
    int h = call_t0(0x5dcab0, part);
    return ((int(THISCALL *)(void *, int, int, int, int, int, int))game_at(0x614fe0))(s, x, y, w, h + 2, parent, 0);
}

// ---- Lists and the Model ----

// 0x616b40: a list of 12-byte entries of three heap blocks (the array at 0, its count at 4) freed and cleared.
void THISCALL tr_triple_list_free(int32_t *s) {
    if (s[0]) {
        for (int i = 0; i < s[1]; i++) {
            if (R32(s[0] + 12 * i)) crt_free(P(R32(s[0] + 12 * i)));
            if (R32(s[0] + 12 * i + 4)) crt_free(P(R32(s[0] + 12 * i + 4)));
            if (R32(s[0] + 12 * i + 8)) crt_free(P(R32(s[0] + 12 * i + 8)));
        }
        if (s[0]) crt_free(P(s[0]));
        s[0] = 0;
    }
    s[1] = 0, s[2] = 0;
}

// 0x616c80: a CaviarData's colours (the RGB triples after its table's first and last index bytes) put into the
// palette (0x5fe5c0) as entries of blue, green, red and a byte left as it was; 7 without data, 0x10 without a
// palette or a table.
int THISCALL tr_cvr_palette(uint8_t *s, int32_t palette, int unused) {
    uint8_t entries[0x400];
    uint8_t *d = P(R32(s + 8));
    if (!d) return 7;
    if (!palette) return 0x10;
    uint8_t *t = P(R32(d + 0x14));
    if (!t) return 0x10;
    int first = t[0], n = t[1] - t[0];
    for (int i = 0; i < n; i++) {
        uint8_t *rgb = P(R32(d + 0x14)) + 3 * (first + i) + 2;
        entries[4 * i + 2] = rgb[0];
        entries[4 * i + 1] = P(R32(d + 0x14))[3 * (first + i) + 3];
        entries[4 * i + 0] = P(R32(d + 0x14))[3 * (first + i) + 4];
    }
    return ((int(THISCALL *)(int32_t, void *, int, int))game_at(0x5fe5c0))(palette, entries, first, n);
}
// 0x616d40: the CaviarData's block at +0x18 freed.
void THISCALL tr_cvr_free_18(uint8_t *s) {
    uint8_t *d = P(R32(s + 8));
    if (d && R32(d + 0x18)) {
        crt_free(P(R32(d + 0x18)));
        W32(P(R32(s + 8)) + 0x18, 0);
    }
}

// 0x617080: the Model drawn for its extent: with its parts (0x13cc) set up, Caviar's render (0x639e60) runs with the
// Model as the current one (0x9bb470), the context's box (0x9bb478 +8..+0x14) is added to the dirty rectangle
// 0x9b9690, and 0x618470 finishes with flags bit 0. 7 when the Model isn't ready, 0x10 without a target, 0 with no
// parts.
int THISCALL tr_model_extent(uint8_t *s, int32_t target, int flags) {
    if (!(R8(s + 4) & 1)) return 7;
    if (!target) return 0x10;
    int32_t parts = R32(s + 0x13cc);
    if (!parts) return 0;
    W32(s + 0xf5, 0xff), W32(s + 0xf9, 0xff);
    W32(s + 0xed, 0), W32(s + 0xf1, 0);
    W32(s + 0xfd, 0x100), W32(s + 0x101, 0x100);
    W32(s + 0x14, target);
    W32(s + 0x1c, parts);
    W32(s + 0x20, 1);
    W32(s + 0x7c, 0), W32(s + 0x80, 0), W32(s + 0x84, 0);
    R8(s + 0xa4) = (flags & 2) ? 0 : 1;
    G32(0x9bb470) = I(s);
    ((int (*)(int32_t, int32_t, int32_t, int32_t))game_at(0x639e60))(G32(0x9bb478), I(s + 0x18), I(s + 0xa5), 0);
    G32(0x9bb470) = 0;
    uint8_t *ctx = P(G32(0x9bb478));
    int32_t r[4] = {R32(ctx + 8), R32(ctx + 0xc), R32(ctx + 0x10) + 1, R32(ctx + 0x14) + 1};
    IMP(0x669328, int(STD *)(void *, void *, void *))(game_at(0x9b9690), r, game_at(0x9b9690));
    call_t1(0x618470, s, flags & 1);
    return 0;
}
// 0x617670: 0x617230 with the Model's flag 0x10 set for the call and 0x9bb474 set to d; 0x10 without d.
int THISCALL tr_model_draw_flag(uint8_t *s, int a, int b, int c, int32_t d, int e) {
    if (!d) return 0x10;
    G32(0x9bb474) = d;
    W32(s + 4, R32(s + 4) | 0x10);
    int r = ((vfn4)game_at(0x617230))(s, a, b, c, e);
    W32(s + 4, R32(s + 4) & ~0x10);
    return r;
}

// The part adders: each of a CaviarData's sub-parts (part +8: count +0x24, colour +0x14, pairs +0x2c) becomes one of
// the Model's parts (up to 200, else 1): the frame `frame % frames` (the model +8: frames +0x20, frame tables +0x30)
// is transformed (0x628150, by `mat` with the part's matrix at 0x750) or copied, the part's colour (0x10ac), and its
// pair of words (0x10c). 0x10 without a part or a model, 7 without their data.
static int add_check(int32_t part, int32_t model) {
    if (!part || !model) return 0x10;
    if (!R32(part + 8) || !R32(model + 8)) return 7;
    return 0;
}
static int add_transformed(uint8_t *s, int32_t part, int32_t model, int32_t mat, int frame, int use_colour, int32_t colour) {
    int r = add_check(part, model);
    if (r) return r;
    int n = R32(R32(part + 8) + 0x24);
    int rem = frame % R32(R32(model + 8) + 0x20);
    for (int i = 0; i < n; i++) {
        int c = R32(s + 0x13cc);
        if (c == 200) return 1;
        call_c3(0x628150, R32(R32(R32(model + 8) + 0x30) + 12 * i + 4) + 12 * rem, mat, R32(s + 0x750 + 12 * c));
        W32(s + 0x10ac + 4 * R32(s + 0x13cc), use_colour ? colour : R32(R32(part + 8) + 0x14) + 0x302);
        int32_t pairs = R32(R32(part + 8) + 0x2c);
        c = R32(s + 0x13cc);
        W32(s + 0x10c + 8 * c, R32(pairs + 8 * i));
        W32(s + 0x110 + 8 * c, R32(pairs + 8 * i + 4));
        W32(s + 0x13cc, R32(s + 0x13cc) + 1);
    }
    return 0;
}
// 0x6176e0 and 0x617800 (with a colour of its own).
int THISCALL tr_model_add_mat(uint8_t *s, int32_t part, int32_t model, int32_t mat, int frame) {
    return add_transformed(s, part, model, mat, frame, 0, 0);
}
int THISCALL tr_model_add_mat_colour(uint8_t *s, int32_t part, int32_t colour, int32_t model, int32_t mat, int frame) {
    return add_transformed(s, part, model, mat, frame, 1, colour);
}
static int add_copied(uint8_t *s, int32_t part, int32_t model, int frame, int use_colour, int32_t colour) {
    int r = add_check(part, model);
    if (r) return r;
    int n = R32(R32(part + 8) + 0x24);
    int rem = frame % R32(R32(model + 8) + 0x20);
    for (int i = 0; i < n; i++) {
        int c = R32(s + 0x13cc);
        if (c == 200) return 1;
        R8(R32(s + 0x74c + 12 * c)) = R8(R32(R32(R32(model + 8) + 0x30) + 12 * i) + rem);
        int32_t v = R32(R32(R32(model + 8) + 0x30) + 12 * i + 4) + 12 * rem;
        int32_t dst = R32(s + 0x750 + 12 * R32(s + 0x13cc));
        W32(dst, R32(v)), W32(dst + 4, R32(v + 4)), W32(dst + 8, R32(v + 8));
        int32_t m = R32(R32(R32(model + 8) + 0x30) + 12 * i + 8) + 36 * rem;
        int32_t mdst = R32(s + 0x754 + 12 * R32(s + 0x13cc));
        for (int j = 0; j < 9; j++) W32(mdst + 4 * j, R32(m + 4 * j));
        W32(s + 0x10ac + 4 * R32(s + 0x13cc), use_colour ? colour : R32(R32(part + 8) + 0x14) + 0x302);
        int32_t pairs = R32(R32(part + 8) + 0x2c);
        c = R32(s + 0x13cc);
        W32(s + 0x10c + 8 * c, R32(pairs + 8 * i));
        W32(s + 0x110 + 8 * c, R32(pairs + 8 * i + 4));
        W32(s + 0x13cc, R32(s + 0x13cc) + 1);
    }
    return 0;
}
// 0x617c30 and 0x617db0 (with a colour of its own): the frame's bytes, vector and matrix copied as they are.
int THISCALL tr_model_add_copy(uint8_t *s, int32_t part, int32_t model, int frame) {
    return add_copied(s, part, model, frame, 0, 0);
}
int THISCALL tr_model_add_copy_colour(uint8_t *s, int32_t part, int32_t colour, int32_t model, int frame) {
    return add_copied(s, part, model, frame, 1, colour);
}

// 0x618340: the Model's three words at 0x2c..0x34, each to a pointer given.
int32_t THISCALL tr_model_get_3(uint8_t *s, int32_t *a, int32_t *b, int32_t *c) {
    if (a) *a = R32(s + 0x2c);
    if (b) *b = R32(s + 0x30);
    if (c) *c = R32(s + 0x34);
    return I(c);
}
// 0x6183d0: the draw target set and the light box reset; 7 when not ready, 0x10 without a target.
int THISCALL tr_model_set_target(uint8_t *s, int32_t target) {
    if (!(R8(s + 4) & 1)) return 7;
    if (!target) return 0x10;
    W32(s + 0xed, 0), W32(s + 0xf1, 0);
    W32(s + 0x14, target);
    W32(s + 0xf5, 0xff), W32(s + 0xf9, 0xff);
    W32(s + 0xfd, 0x100), W32(s + 0x101, 0x100);
    return 0;
}
// 0x618520: the Caviar context's box as a rectangle at 0x9b96a0 (right and bottom one past), or none.
int32_t tr_cvr_box(void) {
    uint8_t *c = P(G32(0x9bb478));
    if (!c) return 0;
    G32(0x9b96a0) = R32(c + 8);
    G32(0x9b96a8) = R32(c + 0x10) + 1;
    G32(0x9b96a4) = R32(c + 0xc);
    G32(0x9b96ac) = R32(c + 0x14) + 1;
    return I(game_at(0x9b96a0));
}
// 0x618560: the same into a rectangle given.
int32_t STD tr_cvr_box_to(int32_t *r) {
    if (r && G32(0x9bb478)) {
        r[0] = R32(G32(0x9bb478) + 8);
        r[2] = R32(G32(0x9bb478) + 0x10) + 1;
        r[1] = R32(G32(0x9bb478) + 0xc);
        r[3] = R32(G32(0x9bb478) + 0x14) + 1;
    }
    return I(r);
}

// 0x618e10..0x618e90: the CaviarData loader's C runtime wrappers (mem_get, free, read, write, lseek, tell).
int32_t tr_cvr_alloc(int n) { return I(mem_get(n)); }
void tr_cvr_free(void *p) {
    if (p) crt_free(p);
}
int tr_cvr_read(int fd, void *buf, int n) { return call_c3(0x64a178, fd, I(buf), n); }
int tr_cvr_write(int fd, const void *buf, int n) { return call_c3(0x649eac, fd, I(buf), n); }
int tr_cvr_lseek(int fd, int off, int whence) { return call_c3(0x64bf67, fd, off, whence); }
int tr_cvr_tell(int fd) { return call_c1(0x650220, fd); }

// ---- Buttons, the random generators and the log ----

typedef int(THISCALL *init8_fn)(void *, int, int, int, int, int, int, int, int);
// 0x625340 and 0x625380: a button's init (0x607210) with its owner kept at 0xab8; the second takes the size from the
// owner (+0x18, +0x1c), 3 without one.
int THISCALL tr_button_init_owner(uint8_t *s, int32_t owner, int a, int b, int c, int d, int e, int f, int g, int h) {
    W32(s + 0xab8, owner);
    return ((init8_fn)game_at(0x607210))(s, a, b, c, d, e, f, g, h);
}
int THISCALL tr_button_init_sized(uint8_t *s, int32_t owner, int a, int b, int c, int d, int e, int f) {
    if (!owner) return 3;
    W32(s + 0xab8, owner);
    return ((init8_fn)game_at(0x607210))(s, a, b, c, d, R32(owner + 0x18), R32(owner + 0x1c), e, f);
}

// 0x6257b0 and 0x625850: a random number in [0, 1): the generator (an object's word, or 0x9bb568) steps by
// 0x19660d, 0x3c6ef35f, and its low 23 bits make a float in [1, 2), less the double at 0x66d8d8.
static long double rand_unit(volatile int32_t *state) {
    *state = (int32_t)((uint32_t)*state * 0x19660du + 0x3c6ef35fu);
    union {
        uint32_t u;
        float f;
    } v = {((uint32_t)*state & 0x7fffff) | 0x3f800000};
    volatile float f = v.f;
    return (long double)f - (long double)*(volatile double *)game_at(0x66d8d8);
}
long double THISCALL tr_rand_unit_obj(int32_t *s) { return rand_unit(s); }
long double tr_rand_unit(void) { return rand_unit((volatile int32_t *)game_at(0x9bb568)); }

// 0x626190: a line appended to the log file named by the object (unless it is off, +4, or logging is held,
// 0x9bc004): with a tag (a2) as format 0x6973b0 (a1, tag, a3, a4, a5), else 0x6973c8 (a1, a3, a4, a5).
int THISCALL tr_log_line(int32_t *s, int a1, int a2, int a3, int a4, int a5) {
    if (!s[0] || s[1] || G32(0x9bc004)) return 0;
    int32_t f = call_c2(0x634bb0, s[0], I(game_at(0x6973ac)));
    if (!f) return 0;
    typedef int (*printf_fn)(int32_t, void *, ...);
    if (a2) ((printf_fn)game_at(0x647815))(f, game_at(0x6973b0), a1, a2, a3, a4, a5);
    else ((printf_fn)game_at(0x647815))(f, game_at(0x6973c8), a1, a3, a4, a5);
    return call_c1(0x645598, f);
}

// ---- The number popups: through the questions' popup (0x9bc074), or its spare (0x9bc078) while that is up ----

static int number_popup(int32_t file, int32_t label, int value, int32_t arg) {
    char digits[0x50];
    uint8_t *pop = P(G32(0x9bc074));
    pop = call_t0(0x5f7e90, pop) ? P(G32(0x9bc078)) : P(G32(0x9bc074));
    R8(game_at(0x9b86a0)) = 0;
    call_c3(0x64fc88, value, I(digits), 10);
    strcat((char *)game_at(0x9b86a0), digits);
    if (((int(THISCALL *)(void *, int32_t, int32_t, int, void *, int, int))game_at(0x601bf0))(pop, file, label, 9,
                                                                                             game_at(0x9b86a0), 0x44, 0))
        return -1;
    call_t1(0x601bb0, pop, G32(0x9bc06c));
    int r = ((vfn2)game_at(0x602600))(pop, 0, arg);
    if (!R32(pop + 0xa14)) call_c0(0x5fcbb0);
    G32(0x9bc070) = R32(pop + 0x3100);
    G32(0x9bb598) = call_c1(0x645da7, I(game_at(0x9bb5e8)));
    call_t0(0x600f00, pop);
    return r;
}
// 0x6279c0: the number asked with label from the script file 0x9b8aa8, starting at value.
int tr_pop_number(int32_t label, int value, int32_t arg) { return number_popup(I(game_at(0x9b8aa8)), label, value, arg); }
// 0x627a90: the same from a file given, starting at 0.
int tr_pop_number_file(int32_t file, int32_t label, int32_t arg) { return number_popup(file, label, 0, arg); }
// 0x627b60: from 0x9b8aa8, starting at 0.
int tr_pop_number_0(int32_t label, int32_t arg) { return number_popup(I(game_at(0x9b8aa8)), label, 0, arg); }

// ---- Small helpers ----

// 0x6283a0 and 0x6283c0: constructors forwarding to 0x628540 (the second with 0 for its second argument).
uint8_t *THISCALL tr_ctor_628540(uint8_t *s, int a, int b) {
    ((vfn2)game_at(0x628540))(s, a, b);
    return s;
}
uint8_t *THISCALL tr_ctor_628540_1(uint8_t *s, int a) {
    ((vfn2)game_at(0x628540))(s, a, 0);
    return s;
}
// 0x628a80: two bytes swapped by three xors (both cleared when they are the same byte).
uint8_t *tr_swap_bytes(volatile uint8_t *a, volatile uint8_t *b) {
    uint8_t x = *a ^ *b;
    *a = x;
    x = *b ^ x;
    *b = x;
    *a = *a ^ x;
    return (uint8_t *)a;
}

// ---- The StringBox's id list (at 0x2b70: vtable, head +8, cursor +0xc, count +0x10, last index +0x14; nodes:
// vtable, id +4, item +8, next +0xc, previous +0x10) ----

static void delete_vbase(int32_t obj) {
    uint8_t *o = P(obj) + R32(R32(obj) + 4);
    vcall1(o, 0, 1);
}
static void list_unlink_cursor(uint8_t *l) {
    int32_t cur = R32(l + 0xc);
    W32(R32(cur + 0xc) + 0x10, R32(cur + 0x10));
    cur = R32(l + 0xc);
    W32(R32(cur + 0x10) + 0xc, R32(cur + 0xc));
    int32_t node = R32(l + 0xc);
    if (node == R32(l + 8)) W32(l + 8, R32(node + 0xc));
    W32(l + 0xc, R32(node + 0xc));
    int32_t item = R32(node + 8);
    vcall1(l, 4, item);
    if (item) delete_vbase(item);
    W32(node + 8, 0);
    if (node) delete_vbase(node);
}
static void list_fix_end(uint8_t *l) {
    int32_t n = R32(l + 0x10);
    if (!n) W32(l + 8, 0);
    W32(l + 0x14, n - 1);
}
// 0x6298b0: the line with id removed, then the box updated (0x629490).
int THISCALL tr_sb_remove_id(uint8_t *s, int id) {
    uint8_t *l = s + 0x2b70;
    if (R32(s + 0x2b78)) {
        int n = R32(l + 0x10);
        for (int i = 0; i < n; i++) {
            if (R32(R32(l + 0xc) + 4) == id) {
                list_unlink_cursor(l);
                W32(l + 0x10, R32(l + 0x10) - 1);
                break;
            }
            W32(l + 0xc, R32(R32(l + 0xc) + 0xc));
        }
        list_fix_end(l);
    }
    return call_t0(0x629490, s);
}
// 0x629980: the lines whose ids (unsigned) are not strictly between hi and lo removed; the loop counts its steps
// against the shrinking count, so it stops early after removals, as the original's does.
int THISCALL tr_sb_keep_between(uint8_t *s, uint32_t lo, uint32_t hi) {
    uint8_t *l = s + 0x2b70;
    if (R32(s + 0x2b78)) {
        for (int k = 0; k < R32(l + 0x10); k++) {
            uint32_t v = (uint32_t)R32(R32(l + 0xc) + 4);
            if (v < lo && v > hi) {
                W32(l + 0xc, R32(R32(l + 0xc) + 0xc));
                continue;
            }
            list_unlink_cursor(l);
            W32(l + 0x10, R32(l + 0x10) - 1);
        }
        list_fix_end(l);
    }
    return call_t0(0x629490, s);
}

// ---- The FLIC player (the target Buffer 0x5a8, position 0x5ac/0x5b0, size 0x59c/0x5a0, rectangle 0x58c, flags
// 0x5b4 (1 loaded, 2 busy), the file 0x5b8, the frame 0xa10 of (word) 0xa1a, the first and second frames' offsets
// 0xa64/0xa68, the frame header 0xab4) ----

static int f_seek(int32_t f, int off, int whence) { return call_c3(0x647330, f, off, whence); }
static int f_tell(int32_t f) { return call_c1(0x647920, f); }
static int f_read(void *buf, int size, int n, int32_t f) {
    return ((int (*)(void *, int, int, int32_t))game_at(0x646178))(buf, size, n, f);
}
// One frame read and decoded (0x62acd0), back to the second frame after the last.
static void flic_step(uint8_t *s) {
    if (R32(s + 0xa10) == *(volatile uint16_t *)(s + 0xa1a)) {
        f_seek(R32(s + 0x5b8), R32(s + 0xa68), 0);
        W32(s + 0xa10, 0);
    }
    f_read(s + 0xab4, 0x10, 1, R32(s + 0x5b8));
    call_t1(0x62acd0, s, I(s + 0xab4));
    W32(s + 0xa10, R32(s + 0xa10) + 1);
}
// 0x62a120: the next frame drawn at (x, y) into the locked target; 7 when not loaded, 0x10 when the lock fails.
int THISCALL tr_flic_frame(uint8_t *s, int x, int y) {
    int32_t flags = R32(s + 0x5b4) | 2;
    W32(s + 0x5b4, flags);
    if (!(flags & 1)) {
        W32(s + 0x5b4, flags & ~2);
        return 7;
    }
    if (!call_t0(0x5e3373, P(R32(s + 0x5a8)))) {
        W32(s + 0x5b4, R32(s + 0x5b4) & ~2);
        return 0x10;
    }
    W32(s + 0x5ac, x);
    W32(s + 0x5b0, y);
    flic_step(s);
    W32(s + 0x5b4, R32(s + 0x5b4) & ~2);
    return 0;
}
// 0x62a210: the next frame skipped (back to the second frame after the last).
int THISCALL tr_flic_skip(uint8_t *s) {
    if (!(R8(s + 0x5b4) & 1)) return 7;
    if (R32(s + 0xa10) == *(volatile uint16_t *)(s + 0xa1a)) {
        f_seek(R32(s + 0x5b8), R32(s + 0xa68), 0);
        return 0;
    }
    f_seek(R32(s + 0x5b8), R32(s + 0xab4), 1);
    W32(s + 0xa10, R32(s + 0xa10) + 1);
    return 0;
}
// 0x62a2c0: frame n (modulo the count) made current: the frames from here on (from the first, when going back) are
// skimmed for the last one with no delta chunk (types 7 and 0xc), and from there each frame is drawn up to n. When no
// frame is skimmed (a negative n, or a player not loaded asked to go back) the original seeks to a word of its frame
// it never set; ours to where the file stood.
int THISCALL tr_flic_seek(uint8_t *s, int n) {
    int target = n % (int)*(volatile uint16_t *)(s + 0xa1a);
    if (target < R32(s + 0xa10) && (R8(s + 0x5b4) & 1)) {
        f_seek(R32(s + 0x5b8), R32(s + 0xa64), 0);
        W32(s + 0xa10, 0);
    }
    int key = R32(s + 0xa10), key_pos = 0;
    int pos = f_tell(R32(s + 0x5b8));
    uint8_t *hdr = s + 0xab4;
    if (R32(s + 0xa10) <= target) {
        do {
            int start = f_tell(R32(s + 0x5b8));
            f_read(hdr, 0x10, 1, R32(s + 0x5b8));
            pos = start;
            int next = R32(hdr) + start;
            int chunks = *(volatile uint16_t *)(hdr + 6), c;
            uint8_t chunk[8];
            for (c = 0; c < chunks; c++) {
                f_read(chunk, 6, 1, R32(s + 0x5b8));
                uint16_t type = *(uint16_t *)(chunk + 4);
                if (type == 7 || type == 0xc) break;
            }
            if (c >= chunks) key = R32(s + 0xa10), key_pos = pos;
            f_seek(R32(s + 0x5b8), next, 0);
            W32(s + 0xa10, R32(s + 0xa10) + 1);
        } while (R32(s + 0xa10) <= target);
    }
    if (key >= R32(s + 0xa10)) {
        f_seek(R32(s + 0x5b8), pos, 0);
        return 0;
    }
    W32(s + 0xa10, key);
    f_seek(R32(s + 0x5b8), key_pos, 0);
    if (R32(s + 0xa10) >= target) return 0;
    do {
        int32_t y = R32(s + 0x5b0), x = R32(s + 0x5ac);
        if ((R8(s + 0x5b4) & 1) && call_t0(0x5e3373, P(R32(s + 0x5a8)))) {
            W32(s + 0x5ac, x);
            W32(s + 0x5b0, y);
            flic_step(s);
        }
    } while (R32(s + 0xa10) < target);
    return 0;
}
static void flic_rect(uint8_t *s) {
    int32_t y = R32(s + 0x5b0), x = R32(s + 0x5ac);
    W32(s + 0x58c, x), W32(s + 0x590, y);
    W32(s + 0x594, x + R32(s + 0x59c)), W32(s + 0x598, y + R32(s + 0x5a0));
}
// 0x62ab10: the frame's rectangle set and filled with colour 0 (0x5d8240) in the target.
int THISCALL tr_flic_clear(uint8_t *s) {
    flic_rect(s);
    return ((int(THISCALL *)(void *, int, int, int, int, int))game_at(0x5d8240))(
        P(R32(s + 0x5a8)), R32(s + 0x5ac), R32(s + 0x5b0), R32(s + 0x59c), R32(s + 0x5a0), 0);
}
// 0x62b600: the rectangle set and, with the transparent key on (byte 0), the target copied into the background
// Buffer at +4; without the key the answer is the rectangle's bottom with its low byte cleared, as the original
// leaves eax.
int THISCALL tr_flic_save_back(uint8_t *s) {
    flic_rect(s);
    if (!s[0]) return (R32(s + 0x5b0) + R32(s + 0x5a0)) & ~0xff;
    return buffer_copy(s + 4, R32(s + 0x5a8), 0, 0, R32(s + 0x5ac), R32(s + 0x5b0), R32(s + 0x59c), R32(s + 0x5a0));
}
// 0x62b780: the background Buffer copied back into the target at the frame's place, when loaded.
int THISCALL tr_flic_restore_back(uint8_t *s) {
    uint8_t *t = P(R32(s + 0x5a8));
    if (!t || !(R8(s + 0x5b4) & 1)) return I(s);
    return buffer_copy(t, I(s + 4), R32(s + 0x5ac), R32(s + 0x5b0), 0, 0, R32(s + 0x59c), R32(s + 0x5a0));
}

// ---- The sweep ----

enum { SC_SIZE = 0x8000, NREC = 512, NSLOT = 48 };
static uint8_t sc[SC_SIZE] __attribute__((aligned(16)));
static uint8_t sc_start[SC_SIZE], sc_after[SC_SIZE];
static uint32_t seed;
static int rnd(int n) {
    seed = seed * 1103515245u + 12345u;
    return n > 0 ? (int)((seed >> 8) % (uint32_t)n) : 0;
}
static uintptr_t stack_lo, stack_hi;
static int32_t norm(int32_t v) {
    uintptr_t u = (uintptr_t)(uint32_t)v;
    if (u >= (uintptr_t)sc && u < (uintptr_t)sc + SC_SIZE) return 0x70000000 + (int32_t)(u - (uintptr_t)sc);
    if (u >= stack_lo && u < stack_hi) return 0x5aac0000;  // (a pointer into the sweep thread's stack)
    return v;
}
static int32_t at(int off) { return I(sc + off); }
static uint32_t hash_bytes(const void *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 16777619u;
    return h;
}

struct rec {
    int32_t id, self, a[8];
};
static struct rec log_[2][NREC];
static int log_n[2], side, recording;
static pthread_t sweep_thread;
static int on_run(void) { return recording && pthread_equal(pthread_self(), sweep_thread); }
static int32_t answer_of[NSLOT];
static int run_calls;  // a count the actions share within a run
static void rec(int32_t id, int32_t self, const int32_t *a, int n) {
    if (log_n[side] >= NREC) return;
    struct rec *r = &log_[side][log_n[side]++];
    memset(r, 0, sizeof *r);
    r->id = id, r->self = norm(self);
    for (int i = 0; i < n && i < 8; i++) r->a[i] = norm(a[i]);
}

// A callee: a game function patched over for the run (addr), or a virtual slot (addr below 0x10000, its offset,
// placed in a stand-in vtable with VT); it pops `ret` bytes, its `nargs` arguments are logged (with `this` unless
// cdecl), and it answers answer_of[k] or what its action works out (n counts its calls in the run).
typedef int32_t (*act_fn)(const int32_t *a, int32_t self, int n);
struct callee {
    uint32_t addr;
    int ret, nargs, cdecl;
    act_fn act;
};
static uint32_t slot_addr[NSLOT];
int32_t tr_slot_ret[NSLOT];
static int32_t slot_nargs[NSLOT], slot_cdecl[NSLOT], slot_calls[NSLOT];
static act_fn slot_act[NSLOT];
int32_t tr_record(int32_t *args, int32_t self, int k) {
    rec((int32_t)slot_addr[k], slot_cdecl[k] ? 0 : self, args, slot_nargs[k]);
    int n = slot_calls[k]++;
    return slot_act[k] ? slot_act[k](args, self, n) : answer_of[k];
}
asm(".text\n"
    "tr_rec_common:\n"
    "\tpush %eax\n"
    "\tpush %ecx\n"
    "\tlea 12(%esp),%edx\n"
    "\tpush %edx\n"
    "\tcall tr_record\n"
    "\tadd $8,%esp\n"
    "\tpop %ecx\n"
    "\tmov tr_slot_ret(,%ecx,4),%ecx\n"
    "\tpop %edx\n"
    "\tadd %ecx,%esp\n"
    "\tjmp *%edx\n"
    "\t.p2align 4\n"
    "tr_rec_stubs:\n"
    "\t.irp k,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,"
    "38,39,40,41,42,43,44,45,46,47\n"
    "\t.p2align 4\n"
    "\tmov $\\k,%eax\n"
    "\tjmp tr_rec_common\n"
    "\t.endr\n");
extern uint8_t tr_rec_stubs[];
static void *stub(int k) { return tr_rec_stubs + 16 * k; }
#define VT(vt, off, k) ((vt)[(off) / 4] = stub(k))

static uint8_t saved_code[NSLOT][5];
static int n_callees;
static void patch(const struct callee *c, int n) {
    for (int k = 0; k < n; k++) {
        slot_addr[k] = c[k].addr, tr_slot_ret[k] = c[k].ret, slot_nargs[k] = c[k].nargs, slot_cdecl[k] = c[k].cdecl;
        slot_act[k] = c[k].act, slot_calls[k] = 0;
        if (c[k].addr < 0x10000) continue;
        memcpy(saved_code[k], game_at(c[k].addr), 5);
        code_put_rel32(game_at(c[k].addr), 0xe9, (uint32_t)(uintptr_t)stub(k));
    }
    n_callees = n;
}
static void unpatch(void) {
    for (int k = n_callees - 1; k >= 0; k--)
        if (slot_addr[k] >= 0x10000) memcpy(game_at(slot_addr[k]), saved_code[k], 5);
    n_callees = 0;
}

// A call with `this` in ecx and ten words pushed; the bytes the callee popped are left in tr_popped.
int32_t tr_popped, tr_sp_before;
int32_t tr_call(void *fn, void *self, const int32_t *a);
asm(".text\n"
    "tr_call:\n"
    "\tpush %ebp\n"
    "\tmov %esp,%ebp\n"
    "\tpush %esi\n"
    "\tpush %edi\n"
    "\tpush %ebx\n"
    "\tmov 16(%ebp),%eax\n"
    "\tpush 36(%eax)\n"
    "\tpush 32(%eax)\n"
    "\tpush 28(%eax)\n"
    "\tpush 24(%eax)\n"
    "\tpush 20(%eax)\n"
    "\tpush 16(%eax)\n"
    "\tpush 12(%eax)\n"
    "\tpush 8(%eax)\n"
    "\tpush 4(%eax)\n"
    "\tpush (%eax)\n"
    "\tmov %esp,tr_sp_before\n"
    "\tmov 12(%ebp),%ecx\n"
    "\tcall *8(%ebp)\n"
    "\tmov %esp,%edx\n"
    "\tsub tr_sp_before,%edx\n"
    "\tmov %edx,tr_popped\n"
    "\tlea -12(%ebp),%esp\n"
    "\tpop %ebx\n"
    "\tpop %edi\n"
    "\tpop %esi\n"
    "\tpop %ebp\n"
    "\tret\n");

// ---- The imports, swapped in the import table for each run; on another thread, or outside a run, they forward ----

static int32_t imp_window;  // GetWindowLongA's answer
static int STD imp_get_window_long(int32_t h, int i);
// PeekMessageA answers yes peek_yes times, filling the message with the window pk_hwnd, the next of pk_msgs and
// made-up words; TranslateMessage and DispatchMessageA log the message.
static int peek_yes, peek_calls;
static int32_t pk_hwnd, pk_msgs[4];
static int STD imp_peek(int32_t *m, int32_t h, int lo, int hi, int rm);
static int STD imp_translate(int32_t *m);
static int STD imp_dispatch(int32_t *m);
// timeGetTime: a clock that moves clock_step a call.
static uint32_t clock_now, clock_step;
static int STD imp_time(void);
static int STD imp_animate(int32_t pal, int first, int count, const uint8_t *entries);
static int imp_is_child;  // the answer of 0x6692dc
static int STD imp_child(int32_t a, int32_t b);
static int STD imp_call_proc(int32_t proc, int32_t h, int m, int32_t w, int32_t l);
static int STD imp_union(int32_t *dst, const int32_t *a, const int32_t *b);

struct imp {
    uint32_t slot;
    void *mock;
    int32_t real;
};
static struct imp imps[] = {
    {0x66934c, (void *)imp_get_window_long}, {0x669358, (void *)imp_peek}, {0x66935c, (void *)imp_translate},
    {0x669340, (void *)imp_dispatch},        {0x669368, (void *)imp_time}, {0x6690a8, (void *)imp_animate},
    {0x6692dc, (void *)imp_child},           {0x6692ac, (void *)imp_call_proc}, {0x669328, (void *)imp_union},
};
enum { NIMP = sizeof imps / sizeof imps[0] };
static int32_t real_of(uint32_t slot) {
    for (int i = 0; i < NIMP; i++)
        if (imps[i].slot == slot) return imps[i].real;
    return 0;
}
#define REAL(slot, type) ((type)(intptr_t)real_of(slot))
static int STD imp_get_window_long(int32_t h, int i) {
    if (!on_run()) return REAL(0x66934c, int(STD *)(int32_t, int))(h, i);
    int32_t a[2] = {h, i};
    rec(0x66934c, 0, a, 2);
    return imp_window;
}
static int STD imp_peek(int32_t *m, int32_t h, int lo, int hi, int rm) {
    if (!on_run()) return REAL(0x669358, peek_fn)(m, h, lo, hi, rm);
    int32_t a[4] = {h, lo, hi, rm};
    rec(0x669358, 0, a, 4);
    if (peek_calls >= peek_yes) return 0;
    m[0] = pk_hwnd, m[1] = pk_msgs[peek_calls & 3];
    for (int i = 2; i < 7; i++) m[i] = 0x1000 * peek_calls + i;
    peek_calls++;
    return 1;
}
static int STD imp_translate(int32_t *m) {
    if (!on_run()) return REAL(0x66935c, msg_fn)(m);
    rec(0x66935c, 0, m, 6);
    return 1;
}
static int STD imp_dispatch(int32_t *m) {
    if (!on_run()) return REAL(0x669340, msg_fn)(m);
    rec(0x669340, 0, m, 6);
    return 0;
}
static int STD imp_time(void) {
    if (!on_run()) return REAL(0x669368, int(STD *)(void))();
    rec(0x669368, 0, NULL, 0);
    return (int)(clock_now += clock_step);
}
static int STD imp_animate(int32_t pal, int first, int count, const uint8_t *entries) {
    if (!on_run()) return REAL(0x6690a8, int(STD *)(int32_t, int, int, const uint8_t *))(pal, first, count, entries);
    int32_t a[5] = {pal, first, count, I(entries), (int32_t)hash_bytes(entries, count > 0 && count <= 256 ? 4 * count : 0)};
    rec(0x6690a8, 0, a, 5);
    return 1;
}
static int STD imp_child(int32_t a, int32_t b) {
    if (!on_run()) return REAL(0x6692dc, int(STD *)(int32_t, int32_t))(a, b);
    int32_t v[2] = {a, b};
    rec(0x6692dc, 0, v, 2);
    return imp_is_child;
}
static int STD imp_call_proc(int32_t proc, int32_t h, int m, int32_t w, int32_t l) {
    if (!on_run()) return REAL(0x6692ac, int(STD *)(int32_t, int32_t, int, int32_t, int32_t))(proc, h, m, w, l);
    int32_t v[5] = {proc, h, m, w, l};
    rec(0x6692ac, 0, v, 5);
    return answer_of[NSLOT - 3];
}
// UnionRect: the rectangles' words logged (the first source lies on the caller's frame); the destination gets the
// first source's words with the second's mixed in.
static int STD imp_union(int32_t *dst, const int32_t *a, const int32_t *b) {
    if (!on_run()) return REAL(0x669328, int(STD *)(int32_t *, const int32_t *, const int32_t *))(dst, a, b);
    int32_t v[8] = {I(dst), I(b), a[0], a[1], a[2], a[3], b[0], b[2]};
    rec(0x669328, 0, v, 8);
    for (int i = 0; i < 4; i++) dst[i] = a[i] ^ (b[i] & 0xff);
    return 1;
}
static void imports_swap(int on) {
    for (int i = 0; i < NIMP; i++)
        if (on) imps[i].real = G32(imps[i].slot), G32(imps[i].slot) = I(imps[i].mock);
        else G32(imps[i].slot) = imps[i].real;
}

// ---- The C runtime's calls, mocked by shadow-only hooks for calls on the sweep's thread during a run ----

static int mem_answer[4], mem_calls;  // mem_get's answers in turn: offsets into the scratch block, or none
static int fgets_yes;                 // fgets reads a made-up line
#define MOCK(name, ret, params)                                    \
    static ret(*orig_m_##name) params;                             \
    static struct hook_stats stats_m_##name = {"(toolrec mock " #name ")"}; \
    static ret shadow_m_##name params
MOCK(free, void, (void *p)) {
    if (!on_run()) {
        orig_m_free(p);
        return;
    }
    int32_t a = I(p);
    rec(0x644ef2, 0, &a, 1);
}
MOCK(delete, void, (void *p)) {
    if (!on_run()) {
        orig_m_delete(p);
        return;
    }
    int32_t a = I(p);
    rec(0x64557f, 0, &a, 1);
}
MOCK(mem_get, void *, (int n)) {
    if (!on_run()) return orig_m_mem_get(n);
    rec(0x5d4510, 0, &n, 1);
    int k = mem_calls++ & 3;
    return mem_answer[k] ? sc + mem_answer[k] : NULL;
}
MOCK(fclose, int, (void *f)) {
    if (!on_run()) return orig_m_fclose(f);
    int32_t a = I(f);
    rec(0x645598, 0, &a, 1);
    return answer_of[NSLOT - 1];
}
MOCK(fgets, char *, (char *buf, int n, void *f)) {
    if (!on_run()) return orig_m_fgets(buf, n, f);
    int32_t a[3] = {I(buf), n, I(f)};
    rec(0x64726a, 0, a, 3);
    if (!fgets_yes) return NULL;
    static const char *const lines[] = {"  alpha, beta ,gamma\n", "x\n", "", " one two ,", ",,\n"};
    strcpy(buf, lines[(answer_of[NSLOT - 2] & 0x7fff) % 5]);
    return buf;
}

static uint32_t file_seed;  // fread's made-up bytes come from it and the call's number
static int fread_calls, ftell_calls, frames_read;
MOCK(fseek, int, (void *f, int off, int whence)) {
    if (!on_run()) return orig_m_fseek(f, off, whence);
    int32_t a[3] = {I(f), off, whence};
    rec(0x647330, 0, a, 3);
    return 0;
}
MOCK(ftell, int, (void *f)) {
    if (!on_run()) return orig_m_ftell(f);
    int32_t a = I(f);
    rec(0x647920, 0, &a, 1);
    return 0x100 * ++ftell_calls;
}
// fread: a FLIC frame header (16 bytes: its size, then its chunk count in the word at +6) or a chunk header (6 bytes:
// its type in the word at +4, a delta type 7 or 0xc never in the first frame) made up, other sizes a byte pattern.
MOCK(fread, int, (void *buf, int size, int n, void *f)) {
    if (!on_run()) return orig_m_fread(buf, size, n, f);
    int32_t a[4] = {I(buf), size, n, I(f)};
    rec(0x646178, 0, a, 4);
    uint32_t h = (file_seed + 0x9e3779b9u * (uint32_t)++fread_calls) * 2654435761u;
    uint8_t *p = buf;
    int len = size * n > 0x100 ? 0x100 : size * n;
    for (int i = 0; i < len; i++) p[i] = (uint8_t)(h >> (8 * (i & 3))) ^ (uint8_t)i;
    if (size == 0x10 && len >= 8) {
        frames_read++;
        W32(p, 0x40 + (h & 0xff));
        *(uint16_t *)(p + 6) = (uint16_t)((h >> 12) % 4);
    } else if (size == 6 && len >= 6) {
        static const uint16_t types[] = {7, 0xc, 0xf, 0x10, 4, 0x10};
        int t = (int)((h >> 9) % 6);
        if (frames_read <= 1 && t < 2) t += 2;
        *(uint16_t *)(p + 4) = types[t];
    }
    return n;
}
MOCK(fprintf, int, (void *f, const char *fmt, int a, int b, int c, int d, int e)) {
    if (!on_run()) return orig_m_fprintf(f, fmt, a, b, c, d, e);
    int32_t v[7] = {I(f), I(fmt), a, b, c, d, e};
    rec(0x647815, 0, v, 7);
    return 1;
}
MOCK(read, int, (int fd, void *buf, int n)) {
    if (!on_run()) return orig_m_read(fd, buf, n);
    int32_t v[3] = {fd, I(buf), n};
    rec(0x64a178, 0, v, 3);
    return answer_of[NSLOT - 4];
}
MOCK(write, int, (int fd, const void *buf, int n)) {
    if (!on_run()) return orig_m_write(fd, buf, n);
    int32_t v[3] = {fd, I(buf), n};
    rec(0x649eac, 0, v, 3);
    return answer_of[NSLOT - 5];
}
MOCK(lseek, int, (int fd, int off, int whence)) {
    if (!on_run()) return orig_m_lseek(fd, off, whence);
    int32_t v[3] = {fd, off, whence};
    rec(0x64bf67, 0, v, 3);
    return answer_of[NSLOT - 6];
}

// Game words the functions read or write, saved around the runs and compared.
static const uint32_t words[] = {0x9b7b48, 0x9b7b4c, 0x9b7b50, 0x696d5c, 0x9b7b58, 0x9b7b5c, 0x9b7b9c, 0x9b7acc,
                                 0x9b7ad0, 0x9bc494, 0x9bc4a0, 0x9b8178, 0x9b8180, 0x9b8184, 0x9b8188, 0x9b7b28,
                                 0x9bb470, 0x9bb474, 0x9bb478, 0x9b9690, 0x9b9694, 0x9b9698, 0x9b969c, 0x9b96a0,
                                 0x9b96a4, 0x9b96a8, 0x9b96ac, 0x9bc004, 0x9bc074, 0x9bc078, 0x9bc06c, 0x9bc070,
                                 0x9bb598, 0x9b86a0, 0x9b86a4, 0x9b86a8, 0x9b86ac, 0x9bb568};
enum { NWORDS = sizeof words / sizeof words[0] };

static void compare(struct hook_stats *s, void *orig, void *ours, void *self, const int32_t *args, int cmp_answer,
                    const struct callee *callees, int ncallees) {
    int32_t w_start[NWORDS], w_after[NWORDS], w_ours[NWORDS];
    int32_t answers[2], popped[2];
    stack_hi = (uintptr_t)__builtin_frame_address(0);
    stack_lo = stack_hi - 0x40000;
    memcpy(sc_start, sc, SC_SIZE);
    for (int i = 0; i < NWORDS; i++) w_start[i] = G32(words[i]);
    for (int k = 0; k < NSLOT; k++) answer_of[k] = rnd(3) ? rnd(0x1000) : 0;
    uint32_t clock0 = (uint32_t)rnd(0x100000);
    file_seed = (uint32_t)rnd(0x1000000);
    for (side = 0; side < 2; side++) {
        memcpy(sc, sc_start, SC_SIZE);
        for (int i = 0; i < NWORDS; i++) G32(words[i]) = w_start[i];
        log_n[side] = 0;
        patch(callees, ncallees);
        imports_swap(1);
        mem_calls = 0, peek_calls = 0, clock_now = clock0, sweep_thread = pthread_self();
        fread_calls = 0, ftell_calls = 0, frames_read = 0, run_calls = 0;
        recording = 1;
        answers[side] = tr_call(side ? ours : orig, self, args);
        popped[side] = tr_popped;
        recording = 0;
        imports_swap(0);
        unpatch();
        if (!side) {
            memcpy(sc_after, sc, SC_SIZE);
            for (int i = 0; i < NWORDS; i++) w_after[i] = G32(words[i]);
        }
    }
    for (int i = 0; i < NWORDS; i++) w_ours[i] = G32(words[i]), G32(words[i]) = w_start[i];
    s->calls++;
    char diff[200] = "";
    if (cmp_answer && norm(answers[0]) != norm(answers[1]))
        snprintf(diff, sizeof diff, "answer %#x, original %#x", norm(answers[1]), norm(answers[0]));
    else if (popped[0] != popped[1])
        snprintf(diff, sizeof diff, "popped %d, original %d", popped[1], popped[0]);
    else if (log_n[0] != log_n[1])
        snprintf(diff, sizeof diff, "%d calls, original %d", log_n[1], log_n[0]);
    for (int i = 0; i < log_n[0] && !diff[0]; i++)
        if (memcmp(&log_[0][i], &log_[1][i], sizeof(struct rec)))
            snprintf(diff, sizeof diff, "call %d: %#x this %#x (%#x, %#x, %#x, %#x), original %#x this %#x (%#x, %#x, %#x, %#x)",
                     i, log_[1][i].id, log_[1][i].self, log_[1][i].a[0], log_[1][i].a[1], log_[1][i].a[2],
                     log_[1][i].a[3], log_[0][i].id, log_[0][i].self, log_[0][i].a[0], log_[0][i].a[1],
                     log_[0][i].a[2], log_[0][i].a[3]);
    for (int i = 0; i < SC_SIZE && !diff[0]; i++)
        if (sc[i] != sc_after[i]) snprintf(diff, sizeof diff, "byte %#x: %#x, original %#x", i, sc[i], sc_after[i]);
    for (int i = 0; i < NWORDS && !diff[0]; i++)
        if (w_ours[i] != w_after[i]) snprintf(diff, sizeof diff, "word %#x: %#x, original %#x", words[i], w_ours[i], w_after[i]);
    if (diff[0]) hooks_mismatch(s, "(sweep) %s", diff);
}

static void fill(void) {
    for (int i = 0; i < SC_SIZE; i += 4) W32(sc + i, rnd(4) ? rnd(0x10000) - 0x8000 : rnd(0x100));
}
static void args6(int32_t *a) {
    for (int i = 0; i < 10; i++) a[i] = rnd(2) ? rnd(0x400) - 0x200 : at(rnd(SC_SIZE / 4) * 4);
}
static void text_at(int off, const char *alphabet, int len) {
    int n = (int)strlen(alphabet);
    for (int i = 0; i < len; i++) sc[off + i] = (uint8_t)alphabet[rnd(n)];
    sc[off + len] = 0;
}

#define TR_ENTRY(name)            \
    static void *orig_##name;     \
    static struct hook_stats stats_##name = {#name};
#define CHECK(name, self, a, cmp, ...)                                                                \
    do {                                                                                              \
        static const struct callee c_[] = {__VA_ARGS__};                                              \
        compare(&stats_##name, orig_##name, (void *)name, self, a, cmp, c_, sizeof c_ / sizeof c_[0]); \
    } while (0)
#define CHECK0(name, self, a, cmp) compare(&stats_##name, orig_##name, (void *)name, self, a, cmp, NULL, 0)
#define TR_LIST(X)                                                                                                   \
    X(tr_win_user_refresh) X(tr_key_ring_differs) X(tr_pulldown_reset) X(tr_menu_clear) X(tr_menu_rename)            \
    X(tr_pump_keys_one) X(tr_pump_keys_one_b) X(tr_pump_char_one) X(tr_pump_mouse_one_b) X(tr_pump_keys_all_flag)    \
    X(tr_pump_keys_all) X(tr_pump_move_one) X(tr_pump_mouse_one) X(tr_pump_mouse_all) X(tr_pump_mouse_all_flag)      \
    X(tr_pump_drop_keys) X(tr_pump_drop_mouse) X(tr_text_buffers) X(tr_text_read_line) X(tr_text_field_copy)         \
    X(tr_text_ctor) X(tr_text_dtor) X(tr_pal_cycle_restart) X(tr_pal_cycle_remove) X(tr_pal_fade_to)                 \
    X(tr_pal_fade_to_colour) X(tr_pop_set_text) X(tr_edit_proc) X(tr_sb_scroll_copy) X(tr_radio_fwd_20)               \
    X(tr_radio_fwd_24) X(tr_widget_sb_330) X(tr_widget_sb_1a0) X(tr_widget_sb_290) X(tr_widget_sb_1f0)               \
    X(tr_widget_event4) X(tr_widget_event1) X(tr_widget_event0) X(tr_widget_radio_24) X(tr_widget_init_2)            \
    X(tr_widget_init_5) X(tr_widget_init_3) X(tr_fw_set_pattern) X(tr_fw_clear_names) X(tr_fw_delay)                 \
    X(tr_edit_init_font) X(tr_triple_list_free) X(tr_cvr_palette) X(tr_cvr_free_18) X(tr_model_extent)                 \
    X(tr_model_draw_flag) X(tr_model_add_mat) X(tr_model_add_mat_colour) X(tr_model_add_copy)                        \
    X(tr_model_add_copy_colour) X(tr_model_get_3) X(tr_model_set_target) X(tr_cvr_box) X(tr_cvr_box_to)              \
    X(tr_cvr_alloc) X(tr_cvr_free) X(tr_cvr_read) X(tr_cvr_write) X(tr_cvr_lseek) X(tr_cvr_tell)                     \
    X(tr_button_init_owner) X(tr_button_init_sized) X(tr_log_line) X(tr_pop_number) X(tr_pop_number_file)            \
    X(tr_pop_number_0) X(tr_ctor_628540) X(tr_ctor_628540_1) X(tr_swap_bytes) X(tr_sb_remove_id)                     \
    X(tr_sb_keep_between) X(tr_flic_frame) X(tr_flic_skip) X(tr_flic_seek) X(tr_flic_clear) X(tr_flic_save_back)     \
    X(tr_flic_restore_back)
TR_LIST(TR_ENTRY)

// The stand-in vtable every made-up object uses; each case places its recorder stubs in it.
static void *fk_vt[0x100];
static void vt_object(int off) { W32(sc + off, I(fk_vt)); }

static int32_t act_stamp(const int32_t *a, int32_t self, int n) {
    (void)a, (void)self;
    return n < (answer_of[0] & 3) ? 0 : answer_of[1] + 1;
}

static void sweep_window(void) {
    int32_t a[10];
    for (int round = 0; round < 6; round++) {
        fill();
        args6(a);
        vt_object(0x100), vt_object(0x400);
        VT(fk_vt, 0x108, 0), VT(fk_vt, 0x174, 1);
        W32(sc + 0x100 + 0xf0, rnd(3) ? at(0x400) : 0);
        imp_window = rnd(4) ? at(0x100) : 0;
        CHECK(tr_win_user_refresh, NULL, a, 1, {0x108, 0, 0}, {0x174, 0, 0});

        for (int i = 0; i < 10; i++) R8(game_at(0x9b7b48 + i)) = (uint8_t)"ab"[rnd(2)];
        G32(0x696d5c) = I(game_at(0x9b7b48 + (uint32_t)rnd(10)));
        text_at(0x1000, "ab", 12);
        a[0] = at(0x1000), a[1] = rnd(13) - 1;
        CHECK0(tr_key_ring_differs, NULL, a, 1);

        G32(0x9b7b58) = rnd(0x10000), G32(0x9b7b5c) = rnd(0x10000);
        CHECK(tr_pulldown_reset, sc + 0x100, a, 1, {0x5f9100, 0, 0}, {0x5d4e40, 0, 0});

        // The Menu: entries with ids 1..6 or the end mark, texts (some), PullDowns (some).
        fill();
        vt_object(0x100);
        for (int k = 0; k < 15; k++) {
            uint8_t *e = sc + 0x100 + 0xa38 + 0x14 * k;
            W32(e, rnd(5) ? 1 + rnd(6) : -1);
            W32(e + 4, rnd(3) ? at(0x2000 + 0x40 * k) : 0);
            W32(e + 0x10, rnd(3) ? at(0x3000 + 0x40 * k) : 0);
            vt_object(0x3000 + 0x40 * k);
        }
        VT(fk_vt, 0, 0), VT(fk_vt, 0x170, 1);
        CHECK(tr_menu_clear, sc + 0x100, a, 0, {0, 4, 1}, {0x170, 0, 0});
        // (the clear left every entry ended: the ids and texts again)
        for (int k = 0; k < 15; k++) {
            uint8_t *e = sc + 0x100 + 0xa38 + 0x14 * k;
            W32(e, rnd(5) ? 1 + rnd(6) : -1);
            W32(e + 4, rnd(3) ? at(0x2000 + 0x40 * k) : 0);
        }
        text_at(0x1800, "ab& ", rnd(12));
        a[0] = 1 + rnd(7), a[1] = rnd(8) ? at(0x1800) : 0;
        for (int k = 0; k < 4; k++) mem_answer[k] = rnd(4) ? 0x4000 + 0x100 * k : 0;
        CHECK(tr_menu_rename, sc + 0x100, a, 1, {0, 4, 1}, {0x170, 0, 0});
    }
}

static void sweep_pumps(void) {
    static const int msgs[] = {0x201, 0x204, 0x202, 0x205, 0x100, 0x200, 0x102};
    int32_t a[10] = {0};
    for (int round = 0; round < 16; round++) {
        peek_yes = rnd(6), pk_hwnd = rnd(0x1000);
        for (int i = 0; i < 4; i++) pk_msgs[i] = msgs[rnd(7)];
        if (rnd(2)) pk_msgs[0] = msgs[rnd(2)];  // (a button press first, half the time, for the paths after one)
        G32(0x9b7b9c) = rnd(16), G32(0x9b7acc) = rnd(16), G32(0x9b7ad0) = rnd(16);
#define PUMP(name) CHECK(name, NULL, a, 1, {0x636300, 0, 0, 1}, {0x62d5d0, 0, 0, 1}, {0x62d5b0, 0, 0, 1})
        PUMP(tr_pump_keys_one);
        PUMP(tr_pump_keys_one_b);
        PUMP(tr_pump_char_one);
        PUMP(tr_pump_mouse_one_b);
        PUMP(tr_pump_keys_all_flag);
        PUMP(tr_pump_keys_all);
        PUMP(tr_pump_move_one);
        PUMP(tr_pump_mouse_one);
        PUMP(tr_pump_mouse_all);
        PUMP(tr_pump_mouse_all_flag);
        PUMP(tr_pump_drop_keys);
        PUMP(tr_pump_drop_mouse);
#undef PUMP
    }
}

static void sweep_text(void) {
    int32_t a[10];
    for (int round = 0; round < 8; round++) {
        fill();
        args6(a);
        uint8_t *s = sc + 0x100;
        W32(s + 0x154, rnd(3) ? at(0x200) : 0);
        W32(s + 0x158, rnd(3) ? at(0x1000) : 0);
        W32(s + 0x15c, rnd(3) ? at(0x2000) : 0);
        for (int k = 0; k < 4; k++) mem_answer[k] = rnd(4) ? 0x3000 + 0x400 * k : 0;
        a[0] = rnd(0x400);
        CHECK0(tr_text_buffers, s, a, 1);

        W32(s + 0x154, at(0x200));
        R8(sc + 0x20c) = (uint8_t)(rnd(3) ? 0 : 0x10);
        W32(s + 0x158, at(0x1000));
        fgets_yes = rnd(4) != 0;
        CHECK(tr_text_read_line, s, a, 1, {0x600820, 0, 1, 1}, {0x6007b0, 0, 1, 1}, {0x616970, 4, 1});

        text_at(0x1000, "ab, ", 20);
        W32(s + 0x150, at(0x1000 + rnd(20)));
        W32(s + 0x15c, at(0x2000));
        CHECK(tr_text_field_copy, s, a, 1, {0x6007b0, 0, 1, 1}, {0x616970, 4, 1});

        CHECK(tr_text_ctor, s, a, 1, {0x5d4560, 0, 0});
        CHECK(tr_text_dtor, s, a, 1, {0x5d45b0, 0, 0});
    }
}

// A made-up Palette at 0x1000: its cycles' ids (1..4 or the end mark), Times, colour ranges and saved copies.
static void palette_object(void) {
    uint8_t *s = sc + 0x1000;
    for (int k = 0; k < 6; k++) {
        uint8_t *e = s + 0x404 + 16 * k;
        W32(e, rnd(5) ? 1 + rnd(4) : -1);
        W32(e + 4, rnd(3) ? at(0x2000 + 0x40 * k) : 0);
        int first = rnd(250);
        R8(e + 8) = (uint8_t)first, R8(e + 9) = (uint8_t)rnd(257 - first < 64 ? 257 - first : 64);
        W32(e + 0xc, at(0x3000 + 0x400 * k));
    }
    W32(s + 0x400, rnd(0x10000));
    G32(0x9bc494) = rnd(3) == 0;
    G32(0x9bc4a0) = rnd(3) ? at(0x200) : 0;
    vt_object(0x200);
    G32(0x9b8178) = rnd(4) ? 0x5150 + rnd(0x100) : 0;
    G32(0x9b8188) = rnd(4) == 0;
    G32(0x9b8184) = rnd(2) ? R32(s + 0x400) : rnd(0x10000);
}

static void sweep_palette(void) {
    int32_t a[10];
    for (int round = 0; round < 8; round++) {
        fill();
        args6(a);
        palette_object();
        a[0] = rnd(6) ? 1 + rnd(5) : -1;
        CHECK(tr_pal_cycle_restart, sc + 0x1000, a, 1, {0x616730, 0, 0});
        VT(fk_vt, 0x18, 3);
        CHECK(tr_pal_cycle_remove, sc + 0x1000, a, 0, {0x616200, 0, 0}, {0x5de8f0, 4, 1}, {0x625810, 0, 2, 1},
              {0x18, 20, 5, 1});

        // The fades: up to 4 steps of up to 24 colours, the clock moving 1..15 ms a call against a hold of up to 30.
        clock_step = 1 + (uint32_t)rnd(15);
        int first = rnd(250), count = rnd(257 - first < 24 ? 257 - first : 24);
        a[0] = rnd(6) ? at(0x5400) : 0, a[1] = first, a[2] = count, a[3] = 1 + rnd(4), a[4] = rnd(30);
        if (rnd(8) == 0) a[3] = -rnd(2), a[2] = 0;
        CHECK(tr_pal_fade_to, sc + 0x1000, a, 1, {0x625810, 0, 2, 1, act_stamp});
        a[0] = rnd(256);
        CHECK(tr_pal_fade_to_colour, sc + 0x1000, a, 1, {0x625810, 0, 2, 1, act_stamp}, {0x5de8f0, 4, 1}, {0x616200, 0, 0},
              {0x18, 20, 5, 1});
    }
}

// An action for the set-ups' steps: the step numbered fail_at (counted across the slots) fails.
static int fail_at;
static int32_t act_fail(const int32_t *a, int32_t self, int n) {
    (void)a, (void)self, (void)n;
    return run_calls++ == fail_at ? 5 + (answer_of[2] & 3) : 0;
}
static int32_t act_yes(const int32_t *a, int32_t self, int n) {
    (void)a, (void)self, (void)n;
    return 1 + (answer_of[5] & 0xff);
}
static int lock_fails;
static int32_t act_lock(const int32_t *a, int32_t self, int n) {
    (void)a, (void)self;
    return n == lock_fails - 1 ? 0 : 1;
}
// 0x5fe5c0's entries lie on the caller's frame: their first three bytes are logged (the fourth is never set).
static int32_t act_pal_entries(const int32_t *a, int32_t self, int n) {
    (void)self, (void)n;
    int count = a[2] < 0 ? 0 : a[2] > 256 ? 256 : a[2];
    uint32_t h = 2166136261u;
    for (int i = 0; i < count; i++)
        for (int c = 0; c < 3; c++) h = (h ^ P(a[0])[4 * i + c]) * 16777619u;
    int32_t v = (int32_t)h;
    rec(0x5fe5c1, 0, &v, 1);
    return answer_of[0];
}

static void *fk_vt2[0x40];

static void sweep_widgets(void) {
    int32_t a[10];
    for (int round = 0; round < 8; round++) {
        fill();
        args6(a);
        uint8_t *s = sc + 0x100;
        W32(s + 0xa48, rnd(3) ? at(0x2000) : 0);
        text_at(0x1000, "abc", rnd(20));
        a[0] = rnd(6) ? at(0x1000) : 0;
        for (int k = 0; k < 4; k++) mem_answer[k] = rnd(4) ? 0x3000 + 0x100 * k : 0;
        CHECK0(tr_pop_set_text, s, a, 1);

        vt_object(0x100);
        VT(fk_vt, 0xf8, 0);
        imp_window = rnd(4) ? at(0x100) : 0;
        imp_is_child = rnd(3) == 0;
        W32(s + 0x98, rnd(2) ? 0x1000 : rnd(0x800));
        G32(0x9b7b28) = rnd(3) != 0;
        a[0] = rnd(0x1000), a[1] = 5 + rnd(5);
        CHECK(tr_edit_proc, NULL, a, 1, {0xf8, 0, 0});

        // The StringBox: its vbtable at 0x200 (the Buffer part, the Win part), the Win's line height and sizes.
        fill();
        args6(a);
        W32(s, at(0x200));
        W32(sc + 0x204, 0x40 + 4 * rnd(0x40)), W32(sc + 0x208, 0x40 + 4 * rnd(0x40));
        uint8_t *w = s + R32(sc + 0x208);
        W32(w + 0x40, rnd(20)), W32(w + 0x54, rnd(50)), W32(w + 0x58, rnd(50)), W32(w + 0x64, rnd(800)),
            W32(w + 0x68, rnd(30));
        a[0] = rnd(6) - 1;
        CHECK(tr_sb_scroll_copy, s, a, 1, {0x5d8000, 4, 1}, {0x5dff00, 0x1c, 7});

        // The RadioButton's part at 0x400 (its outer object through the vbtable at 0x200), and its group.
        uint8_t *p = sc + 0x400;
        W32(p - 0x48, at(0x200));
        W32(sc + 0x204, 0x40 + 4 * rnd(0x40));
        uint8_t *o = p + R32(sc + 0x204);
        R8(o + 0x50) = (uint8_t)(rnd(2) ? 0x40 : rnd(0x40));
        W32(o + 0x7c, rnd(4) ? at(0x3000) : 0);
        vt_object(0x3000);
        VT(fk_vt, 0x20, 0), VT(fk_vt, 0x24, 1);
        CHECK(tr_radio_fwd_20, p, a, 1, {0x20, 0, 0}, {0x24, 4, 1});
        CHECK(tr_radio_fwd_24, p, a, 1, {0x20, 0, 0}, {0x24, 4, 1});

        // The combined widget's dispatches, on the part at 0x1000.
        static const int kinds[] = {1, 2, 4, 8, 16, 3, 0, 5};
        p = sc + 0x1000;
        W32(p - 8, kinds[rnd(8)]);
        W32(p - 0xa20, kinds[rnd(8)]);
        int k8 = R32(p - 8) == 8;
        CHECK(tr_widget_sb_330, p, a, k8, {0x611330, 8, 2});
        CHECK(tr_widget_sb_1a0, p, a, 1, {0x6111a0, 8, 2});
        CHECK(tr_widget_sb_290, p, a, k8, {0x611290, 8, 2});
        CHECK(tr_widget_sb_1f0, p, a, k8, {0x6111f0, 8, 2});
        CHECK(tr_widget_event4, p, a, 1, {0x60e800, 0x10, 4}, {0x60a670, 0x10, 4}, {0x611af0, 0x10, 4},
              {0x610540, 0x10, 4}, {0x60d1f0, 0x10, 4});
        CHECK(tr_widget_event1, p, a, 1, {0x60fb90, 4, 1}, {0x60c7c0, 4, 1}, {0x612670, 4, 1}, {0x6115e0, 4, 1},
              {0x60e300, 4, 1});
        W32(p - 0x188, at(0x200));
        W32(sc + 0x204, 0x100 + 4 * rnd(0x40));
        CHECK(tr_widget_event0, p, a, 1, {0x5ecd20, 0, 0}, {0x6126c0, 0, 0});
        W32(p - 8, rnd(3) ? 2 : 3);
        int off = R32(sc + 0x204);
        R8(p + off - 0xf0) = (uint8_t)(rnd(2) ? 0x40 : rnd(0x40));
        W32(p + off - 0x140 + 0x7c, rnd(4) ? at(0x3000) : 0);
        CHECK(tr_widget_radio_24, p, a, 1, {0x20, 0, 0}, {0x24, 4, 1});

        // The combined widget's set-ups: every part's vbtable at 0x200, its Dialog part 0x10..0x2c in.
        static const int parts[] = {0, 0x44, 0x58, 0xf8};
        for (int k = 0; k < 4; k++) W32(sc + 0x100 + parts[k], at(0x200));
        W32(sc + 0x208, 0x10 + 4 * rnd(8));
        fail_at = rnd(7);
        CHECK(tr_widget_init_2, sc + 0x100, a, 1, {0x60d1b0, 0, 0}, {0x609f20, 0, 0}, {0x60e7c0, 0, 0},
              {0x611a90, 0, 0}, {0x609470, 8, 2, 0, act_fail}, {0x610480, 8, 2, 0, act_fail});
        CHECK(tr_widget_init_3, sc + 0x100, a, 1, {0x60d1b0, 0, 0}, {0x609f20, 0, 0}, {0x60e7c0, 0, 0},
              {0x611a90, 0, 0}, {0x6097f0, 8, 2, 0, act_fail}, {0x610510, 8, 2, 0, act_fail});
        CHECK(tr_widget_init_5, sc + 0x100, a, 1, {0x60d1b0, 0, 0}, {0x609f20, 0, 0}, {0x60e7c0, 0, 0},
              {0x611a90, 0, 0}, {0x609730, 0x14, 5, 0, act_fail}, {0x6104d0, 0x14, 5, 0, act_fail});
    }
}

static void sweep_filewidget(void) {
    int32_t a[10];
    for (int round = 0; round < 6; round++) {
        fill();
        args6(a);
        uint8_t *s = sc + 0x100;
        text_at(0x2000, "ab*.", rnd(4) ? rnd(16) : 0x100 + rnd(16));
        a[0] = rnd(6) ? at(0x2000) : 0;
        CHECK0(tr_fw_set_pattern, s, a, 1);
        CHECK0(tr_fw_clear_names, s, a, 1);
        W32(s + 0x63c, at(0x3000));
        vt_object(0x3000);
        VT(fk_vt, 0xe8, 0);
        CHECK(tr_fw_delay, s, a, 1, {0xe8, 0, 0});
        a[0] = rnd(5) ? at(0x2000) : 0;
        CHECK(tr_edit_init_font, s, a, 1, {0x5dac70, 0x10, 4}, {0x5dcab0, 0, 0}, {0x614fe0, 0x18, 6});
    }
}

// A made-up part (0x1800, its data 0x1900, pairs 0x1a00) and model (0x1c00, its data 0x1d00, frame tables 0x1e00:
// six entries of byte, vector and matrix arrays at 0x2000 + 0x100 i), and the Model at 0x100 with its part slots'
// pointers (bytes, vectors, matrices) into 0x4000 + 0x40 c.
static void model_objects(void) {
    uint8_t *s = sc + 0x100;
    W32(sc + 0x1808, rnd(8) ? at(0x1900) : 0);
    W32(sc + 0x1900 + 0x24, rnd(8) ? rnd(7) : -rnd(3));
    W32(sc + 0x1900 + 0x2c, at(0x1a00));
    W32(sc + 0x1c08, rnd(8) ? at(0x1d00) : 0);
    W32(sc + 0x1d00 + 0x20, 1 + rnd(3));
    W32(sc + 0x1d00 + 0x30, at(0x1e00));
    for (int i = 0; i < 6; i++)
        W32(sc + 0x1e00 + 12 * i, at(0x2000 + 0x100 * i)), W32(sc + 0x1e04 + 12 * i, at(0x2010 + 0x100 * i)),
            W32(sc + 0x1e08 + 12 * i, at(0x2040 + 0x100 * i));
    for (int c = 0; c < 200; c++)
        W32(s + 0x74c + 12 * c, at(0x4000 + 0x40 * c)), W32(s + 0x750 + 12 * c, at(0x4004 + 0x40 * c)),
            W32(s + 0x754 + 12 * c, at(0x4010 + 0x40 * c));
    W32(s + 0x13cc, rnd(3) ? rnd(8) : 194 + rnd(6));
    R8(s + 4) = (uint8_t)rnd(4);
}

static void sweep_model(void) {
    int32_t a[10];
    for (int round = 0; round < 6; round++) {
        fill();
        args6(a);
        int32_t *t = (int32_t *)(sc + 0x100);
        t[0] = rnd(6) ? at(0x1000) : 0, t[1] = rnd(6) - 1;
        for (int i = 0; i < 15; i++) W32(sc + 0x1000 + 4 * i, rnd(3) ? at(0x2000 + 0x40 * i) : 0);
        CHECK0(tr_triple_list_free, t, a, 0);

        uint8_t *s = sc + 0x100;
        W32(s + 8, rnd(6) ? at(0x400) : 0);
        W32(sc + 0x414, rnd(6) ? at(0x1000) : 0);
        int first = rnd(200);
        sc[0x1000] = (uint8_t)first, sc[0x1001] = (uint8_t)(first + rnd(45) - 5);
        a[0] = rnd(6) ? at(0x3000) : 0;
        CHECK(tr_cvr_palette, s, a, 1, {0x5fe5c0, 0xc, 3, 0, act_pal_entries});
        W32(sc + 0x418, rnd(3) ? at(0x2000) : 0);
        CHECK0(tr_cvr_free_18, s, a, 0);

        // The extent and the target.
        fill();
        args6(a);
        model_objects();
        G32(0x9bb478) = at(0x6000);
        a[0] = rnd(6) ? at(0x3000) : 0, a[1] = rnd(4);
        CHECK(tr_model_extent, s, a, 1, {0x639e60, 0, 4, 1}, {0x618470, 4, 1});
        a[3] = rnd(5) ? at(0x3400) : 0;
        CHECK(tr_model_draw_flag, s, a, 1, {0x617230, 0x10, 4});
        a[0] = rnd(6) ? at(0x3000) : 0;
        CHECK0(tr_model_set_target, s, a, 1);
        a[0] = rnd(4) ? at(0x3000) : 0, a[1] = rnd(4) ? at(0x3010) : 0, a[2] = rnd(4) ? at(0x3020) : 0;
        CHECK0(tr_model_get_3, s, a, 1);
        G32(0x9bb478) = rnd(4) ? at(0x6000) : 0;
        CHECK0(tr_cvr_box, NULL, a, 1);
        a[0] = rnd(4) ? at(0x3000) : 0;
        CHECK0(tr_cvr_box_to, NULL, a, 1);

        // The part adders.
        model_objects();
        int32_t part = rnd(8) ? at(0x1800) : 0, model = rnd(8) ? at(0x1c00) : 0, mat = at(0x3800);
        int frame = rnd(8) ? rnd(10) : -rnd(4);
        a[0] = part, a[1] = model, a[2] = mat, a[3] = frame;
        CHECK(tr_model_add_mat, s, a, 1, {0x628150, 0, 3, 1});
        a[0] = part, a[1] = rnd(0x1000), a[2] = model, a[3] = mat, a[4] = frame;
        CHECK(tr_model_add_mat_colour, s, a, 1, {0x628150, 0, 3, 1});
        a[0] = part, a[1] = model, a[2] = frame;
        CHECK0(tr_model_add_copy, s, a, 1);
        a[0] = part, a[1] = rnd(0x1000), a[2] = model, a[3] = frame;
        CHECK0(tr_model_add_copy_colour, s, a, 1);

        // The loader's C runtime wrappers.
        args6(a);
        for (int k = 0; k < 4; k++) mem_answer[k] = rnd(3) ? 0x3000 : 0;
        CHECK0(tr_cvr_alloc, NULL, a, 1);
        a[0] = rnd(3) ? at(0x3000) : 0;
        CHECK0(tr_cvr_free, NULL, a, 0);
        args6(a);
        CHECK0(tr_cvr_read, NULL, a, 1);
        CHECK0(tr_cvr_write, NULL, a, 1);
        CHECK0(tr_cvr_lseek, NULL, a, 1);
        CHECK0(tr_cvr_tell, NULL, a, 1);
    }
}

TR_ENTRY(tr_rand_unit_obj)
TR_ENTRY(tr_rand_unit)
// The generators answer in st(0): both runs are compared by their answers' bits and the state word.
static void check_rand(void) {
    for (int round = 0; round < 4; round++) {
        int32_t state = rnd(0x10000) * 0x10000 + rnd(0x10000), st[2];
        long double r[2];
        for (int k = 0; k < 2; k++) {
            st[k] = state;
            r[k] = k ? tr_rand_unit_obj(&st[k]) : ((long double(THISCALL *)(int32_t *))orig_tr_rand_unit_obj)(&st[k]);
        }
        stats_tr_rand_unit_obj.calls++;
        if (memcmp(&r[0], &r[1], 10) || st[0] != st[1])
            hooks_mismatch(&stats_tr_rand_unit_obj, "(sweep) state %#x, original %#x", st[1], st[0]);
        int32_t g = G32(0x9bb568);
        for (int k = 0; k < 2; k++) {
            G32(0x9bb568) = state;
            r[k] = k ? tr_rand_unit() : ((long double (*)(void))orig_tr_rand_unit)();
            st[k] = G32(0x9bb568);
        }
        G32(0x9bb568) = g;
        stats_tr_rand_unit.calls++;
        if (memcmp(&r[0], &r[1], 10) || st[0] != st[1])
            hooks_mismatch(&stats_tr_rand_unit, "(sweep) state %#x, original %#x", st[1], st[0]);
    }
}

static void sweep_misc(void) {
    int32_t a[10];
    for (int round = 0; round < 6; round++) {
        fill();
        args6(a);
        uint8_t *s = sc + 0x100;
        a[0] = rnd(5) ? at(0x400) : 0;
        CHECK(tr_button_init_owner, s, a, 1, {0x607210, 0x20, 8});
        CHECK(tr_button_init_sized, s, a, 1, {0x607210, 0x20, 8});

        int32_t *lg = (int32_t *)s;
        lg[0] = rnd(5) ? at(0x200) : 0, lg[1] = rnd(5) == 0;
        G32(0x9bc004) = rnd(6) == 0;
        CHECK(tr_log_line, lg, a, 0, {0x634bb0, 0, 2, 1});

        // The number popups: the questions' popup at 0x100, its spare at 0x4000.
        G32(0x9bc074) = at(0x100), G32(0x9bc078) = at(0x4000);
        G32(0x9bc06c) = rnd(0x100);
        W32(sc + 0x100 + 0xa14, rnd(2)), W32(sc + 0x4000 + 0xa14, rnd(2));
        a[0] = at(0x1000), a[1] = rnd(3) ? rnd(100000) - 50000 : at(0x1000), a[2] = rnd(100);
        CHECK(tr_pop_number, NULL, a, 1, {0x5f7e90, 0, 0}, {0x601bf0, 0x18, 6}, {0x601bb0, 4, 1}, {0x602600, 8, 2},
              {0x5fcbb0, 0, 0, 1}, {0x600f00, 0, 0});
        CHECK(tr_pop_number_file, NULL, a, 1, {0x5f7e90, 0, 0}, {0x601bf0, 0x18, 6}, {0x601bb0, 4, 1}, {0x602600, 8, 2},
              {0x5fcbb0, 0, 0, 1}, {0x600f00, 0, 0});
        CHECK(tr_pop_number_0, NULL, a, 1, {0x5f7e90, 0, 0}, {0x601bf0, 0x18, 6}, {0x601bb0, 4, 1}, {0x602600, 8, 2},
              {0x5fcbb0, 0, 0, 1}, {0x600f00, 0, 0});

        CHECK(tr_ctor_628540, s, a, 1, {0x628540, 8, 2});
        CHECK(tr_ctor_628540_1, s, a, 1, {0x628540, 8, 2});
        a[0] = at(0x2000 + rnd(8)), a[1] = rnd(4) ? at(0x2000 + rnd(8)) : a[0];
        CHECK0(tr_swap_bytes, NULL, a, 1);

        // The StringBox's list at 0x100 + 0x2b70: six nodes in a ring at 0x3000 + 0x40 k, items at 0x3400 + 0x40 k;
        // nodes and items are deleted through their vbtable at 0x2e00 (the object 0x20 in, its vtable fk_vt).
        fill();
        uint8_t *l = s + 0x2b70;
        W32(l, I(fk_vt2));
        fk_vt2[1] = stub(1);
        W32(sc + 0x2e04, 0x20);
        for (int k = 0; k < 6; k++) {
            uint8_t *node = sc + 0x3000 + 0x40 * k, *item = sc + 0x3400 + 0x40 * k;
            W32(node, at(0x2e00)), W32(node + 0x20, I(fk_vt));
            W32(item, at(0x2e00)), W32(item + 0x20, I(fk_vt));
            W32(node + 4, rnd(8));
            W32(node + 8, rnd(4) ? at(0x3400 + 0x40 * k) : 0);
            W32(node + 0xc, at(0x3000 + 0x40 * ((k + 1) % 6)));
            W32(node + 0x10, at(0x3000 + 0x40 * ((k + 5) % 6)));
        }
        W32(l + 8, rnd(6) ? at(0x3000 + 0x40 * rnd(6)) : 0);
        W32(l + 0xc, at(0x3000 + 0x40 * rnd(6)));
        W32(l + 0x10, rnd(8) - 1);
        VT(fk_vt, 0, 2);
        a[0] = rnd(8), a[1] = rnd(8);
        CHECK(tr_sb_remove_id, s, a, 1, {0x629490, 0, 0}, {4, 4, 1}, {0, 4, 1});
        CHECK(tr_sb_keep_between, s, a, 1, {0x629490, 0, 0}, {4, 4, 1}, {0, 4, 1});
    }
    check_rand();
}

// A made-up FLIC player at 0x100: its file a token, frames 1..6, its target at 0x7100 (or none).
static void flic_object(void) {
    uint8_t *s = sc + 0x100;
    int frames = 1 + rnd(6);
    *(uint16_t *)(s + 0xa1a) = (uint16_t)frames;
    W32(s + 0xa10, rnd(frames + 1));
    W32(s + 0x5b4, rnd(4));
    W32(s + 0x5b8, 0x46000 + rnd(0x100));
    W32(s + 0xa64, rnd(0x1000)), W32(s + 0xa68, rnd(0x1000));
    W32(s + 0x5a8, rnd(5) ? at(0x7100) : 0);
    s[0] = (uint8_t)rnd(2);
}

static void sweep_flic(void) {
    int32_t a[10];
    for (int round = 0; round < 8; round++) {
        fill();
        args6(a);
        flic_object();
        uint8_t *s = sc + 0x100;
        lock_fails = rnd(3) ? 0 : 1;
        CHECK(tr_flic_frame, s, a, 1, {0x5e3373, 0, 0, 0, act_lock}, {0x62acd0, 4, 1});
        CHECK0(tr_flic_skip, s, a, 1);
        // (seek needs the player loaded and the lock to work, or the original never ends)
        W32(s + 0x5b4, R32(s + 0x5b4) | 1);
        lock_fails = 0;
        // (a negative n makes a negative target, for which the original seeks to a word of its frame it never set)
        a[0] = rnd(20);
        CHECK(tr_flic_seek, s, a, 1, {0x5e3373, 0, 0, 0, act_yes}, {0x62acd0, 4, 1});
        flic_object();
        CHECK(tr_flic_clear, s, a, 1, {0x5d8240, 0x14, 5});
        CHECK(tr_flic_save_back, s, a, 1, {0x5dff00, 0x1c, 7});
        CHECK(tr_flic_restore_back, s, a, 1, {0x5dff00, 0x1c, 7});
    }
}

static void toolrec_sweep(void) {
    seed = (uint32_t)G32(0x9a64d4) * 2246822519u + 11;  // (the turn)
    for (int i = 0; i < 0x100; i++) fk_vt[i] = stub(NSLOT - 1);
    int32_t saved[NWORDS];
    for (int i = 0; i < NWORDS; i++) saved[i] = G32(words[i]);
    sweep_window();
    sweep_pumps();
    sweep_text();
    sweep_palette();
    sweep_widgets();
    sweep_filewidget();
    sweep_model();
    sweep_misc();
    sweep_flic();
    for (int i = 0; i < NWORDS; i++) G32(words[i]) = saved[i];
}

// ---- Hooks ----

#define SF_HOOK(addr, name, ends, ...)                                                                              \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, \
     &orig_##name, &stats_##name, 0, ends}

static const struct hook toolrec_hooks[] = {
    SF_HOOK(0x5f0540, tr_win_user_refresh, 0, 0x8b, 0x44, 0x24, 0x04, 0x56),
    SF_HOOK(0x5f5f60, tr_key_ring_differs, 0, 0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x44, 0x24, 0x04),
    SF_HOOK(0x5f8970, tr_pulldown_reset, 1, 0x56, 0x8b, 0xf1, 0xe8, 0x88, 0x07, 0x00, 0x00),
    SF_HOOK(0x5fae70, tr_menu_clear, 0, 0x53, 0x55, 0x56, 0x57, 0x8b, 0xf9),
    SF_HOOK(0x5fb5a0, tr_menu_rename, 0, 0x51, 0x53, 0x8b, 0x5c, 0x24, 0x10),
    SF_HOOK(0x5fcc20, tr_pump_keys_one, 1, 0x83, 0xec, 0x1c, 0xe8, 0xd8, 0x96, 0x03, 0x00),
    SF_HOOK(0x5fcc70, tr_pump_keys_all_flag, 0, 0x83, 0xec, 0x1c, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x02, 0x00, 0x00, 0x00),
    SF_HOOK(0x5fccf0, tr_pump_keys_one_b, 1, 0x83, 0xec, 0x1c, 0xe8, 0x08, 0x96, 0x03, 0x00),
    SF_HOOK(0x5fcd40, tr_pump_keys_all, 0, 0x83, 0xec, 0x1c, 0x53, 0x8b, 0x1d, 0x40, 0x93, 0x66, 0x00),
    SF_HOOK(0x5fcda0, tr_pump_move_one, 0, 0x83, 0xec, 0x1c, 0x8d, 0x44, 0x24, 0x00),
    SF_HOOK(0x5fcdf0, tr_pump_mouse_one, 0, 0x83, 0xec, 0x1c, 0x53, 0x56),
    SF_HOOK(0x5fcec0, tr_pump_mouse_all, 0, 0x83, 0xec, 0x1c, 0x53, 0x8b, 0x1d, 0x40, 0x93, 0x66, 0x00),
    SF_HOOK(0x5fcf90, tr_pump_char_one, 1, 0x83, 0xec, 0x1c, 0xe8, 0x68, 0x93, 0x03, 0x00),
    SF_HOOK(0x5fd050, tr_pump_mouse_one_b, 1, 0x83, 0xec, 0x1c, 0xe8, 0xa8, 0x92, 0x03, 0x00),
    SF_HOOK(0x5fd0a0, tr_pump_mouse_all_flag, 0, 0x83, 0xec, 0x1c, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x08, 0x00, 0x00, 0x00),
    SF_HOOK(0x5fd1c0, tr_pump_drop_keys, 0, 0x83, 0xec, 0x1c, 0x8d, 0x44, 0x24, 0x00),
    SF_HOOK(0x5fd220, tr_pump_drop_mouse, 0, 0x83, 0xec, 0x1c, 0x8d, 0x44, 0x24, 0x00),
    SF_HOOK(0x5fd8d0, tr_text_buffers, 0, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x86, 0x54, 0x01, 0x00, 0x00),
    SF_HOOK(0x5fdc80, tr_text_read_line, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x54, 0x01, 0x00, 0x00),
    SF_HOOK(0x5fdd80, tr_text_field_copy, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x8e, 0x50, 0x01, 0x00, 0x00),
    SF_HOOK(0x5fdf40, tr_text_ctor, 0, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x04, 0x01, 0x00, 0x00),
    SF_HOOK(0x5fdf60, tr_text_dtor, 0, 0xc7, 0x81, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00),
    SF_HOOK(0x5fe900, tr_pal_cycle_restart, 0, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    SF_HOOK(0x5fe950, tr_pal_cycle_remove, 0, 0x8b, 0x54, 0x24, 0x04, 0x53),
    SF_HOOK(0x5ff930, tr_pal_fade_to, 0, 0x81, 0xec, 0x14, 0x08, 0x00, 0x00),
    SF_HOOK(0x5ffb10, tr_pal_fade_to_colour, 0, 0x81, 0xec, 0x28, 0x04, 0x00, 0x00),
    SF_HOOK(0x601a40, tr_pop_set_text, 0, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    SF_HOOK(0x609bf0, tr_edit_proc, 0, 0x53, 0x8b, 0x5c, 0x24, 0x10),
    SF_HOOK(0x60c1e0, tr_sb_scroll_copy, 0, 0x83, 0xec, 0x08, 0x53, 0x55),
    SF_HOOK(0x60cee0, tr_radio_fwd_20, 0, 0x8b, 0x41, 0xb8, 0x8b, 0x50, 0x04),
    SF_HOOK(0x60cf20, tr_radio_fwd_24, 0, 0x8b, 0x41, 0xb8, 0x8b, 0x50, 0x04),
    SF_HOOK(0x612ef0, tr_widget_sb_330, HOOK_ENDS_IN_JCC8, 0x83, 0x79, 0xf8, 0x08, 0x75, 0x15),
    SF_HOOK(0x612f10, tr_widget_sb_1a0, 0, 0x8b, 0x41, 0xf8, 0x83, 0xf8, 0x04),
    SF_HOOK(0x612f40, tr_widget_sb_290, HOOK_ENDS_IN_JCC8, 0x83, 0x79, 0xf8, 0x08, 0x75, 0x15),
    SF_HOOK(0x612f60, tr_widget_sb_1f0, HOOK_ENDS_IN_JCC8, 0x83, 0x79, 0xf8, 0x08, 0x75, 0x15),
    SF_HOOK(0x612fe0, tr_widget_event4, 0, 0x8b, 0x81, 0xe0, 0xf5, 0xff, 0xff),
    SF_HOOK(0x6130e0, tr_widget_event1, 0, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    SF_HOOK(0x613180, tr_widget_event0, 0, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    SF_HOOK(0x613260, tr_widget_radio_24, 0, 0x8b, 0x41, 0xf8, 0x83, 0xe8, 0x02),
    SF_HOOK(0x613400, tr_widget_init_2, 0, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    SF_HOOK(0x613530, tr_widget_init_5, 0, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    SF_HOOK(0x613610, tr_widget_init_3, 0, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    SF_HOOK(0x6142d0, tr_fw_set_pattern, 0, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    SF_HOOK(0x614320, tr_fw_clear_names, 0, 0x33, 0xc0, 0x88, 0x81, 0x08, 0x02, 0x00, 0x00),
    SF_HOOK(0x614b60, tr_fw_delay, 0, 0xc7, 0x81, 0x38, 0x06, 0x00, 0x00, 0x2c, 0x01, 0x00, 0x00),
    SF_HOOK(0x615180, tr_edit_init_font, 0, 0x8b, 0x44, 0x24, 0x04, 0x57),
    SF_HOOK(0x616b40, tr_triple_list_free, 0, 0x55, 0x56, 0x8b, 0xf1, 0x33, 0xed),
    SF_HOOK(0x616c80, tr_cvr_palette, 0, 0x81, 0xec, 0x00, 0x04, 0x00, 0x00),
    SF_HOOK(0x616d40, tr_cvr_free_18, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x08),
    SF_HOOK(0x617080, tr_model_extent, 0, 0x83, 0xec, 0x10, 0x56, 0x8b, 0xf1),
    SF_HOOK(0x617670, tr_model_draw_flag, 0, 0x8b, 0x44, 0x24, 0x10, 0x56),
    SF_HOOK(0x6176e0, tr_model_add_mat, 0, 0x51, 0x8b, 0x44, 0x24, 0x08),
    SF_HOOK(0x617800, tr_model_add_mat_colour, 0, 0x51, 0x8b, 0x44, 0x24, 0x08),
    SF_HOOK(0x617c30, tr_model_add_copy, 0, 0x51, 0x8b, 0x44, 0x24, 0x08),
    SF_HOOK(0x617db0, tr_model_add_copy_colour, 0, 0x51, 0x8b, 0x44, 0x24, 0x08),
    SF_HOOK(0x618340, tr_model_get_3, 0, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    SF_HOOK(0x6183d0, tr_model_set_target, HOOK_ENDS_IN_JCC8, 0xf6, 0x41, 0x04, 0x01, 0x75, 0x08),
    SF_HOOK(0x618520, tr_cvr_box, 0, 0xa1, 0x78, 0xb4, 0x9b, 0x00),
    SF_HOOK(0x618560, tr_cvr_box_to, 0, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    SF_HOOK(0x618e10, tr_cvr_alloc, 0, 0x8b, 0x44, 0x24, 0x04, 0x50),
    SF_HOOK(0x618e20, tr_cvr_free, 0, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    SF_HOOK(0x618e30, tr_cvr_read, 0, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),
    SF_HOOK(0x618e50, tr_cvr_write, 0, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),
    SF_HOOK(0x618e70, tr_cvr_lseek, 0, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),
    SF_HOOK(0x618e90, tr_cvr_tell, 0, 0x8b, 0x44, 0x24, 0x04, 0x50),
    SF_HOOK(0x625340, tr_button_init_owner, 0, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x24),
    SF_HOOK(0x625380, tr_button_init_sized, 0, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),
    SF_HOOK(0x6257b0, tr_rand_unit_obj, 0, 0x51, 0x8b, 0x01, 0x69, 0xc0, 0x0d, 0x66, 0x19, 0x00),
    SF_HOOK(0x625850, tr_rand_unit, 0, 0x51, 0xa1, 0x68, 0xb5, 0x9b, 0x00),
    SF_HOOK(0x626190, tr_log_line, 0, 0x8b, 0x01, 0x56, 0x85, 0xc0),
    SF_HOOK(0x6279c0, tr_pop_number, 0, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),
    SF_HOOK(0x627a90, tr_pop_number_file, 0, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),
    SF_HOOK(0x627b60, tr_pop_number_0, 0, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),
    SF_HOOK(0x6283a0, tr_ctor_628540, 0, 0x8b, 0x44, 0x24, 0x08, 0x56),
    SF_HOOK(0x6283c0, tr_ctor_628540_1, 0, 0x8b, 0x44, 0x24, 0x04, 0x56),
    SF_HOOK(0x628a80, tr_swap_bytes, 0, 0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x44, 0x24, 0x04),
    SF_HOOK(0x6298b0, tr_sb_remove_id, 0, 0x51, 0x53, 0x8b, 0xd9, 0x56),
    SF_HOOK(0x629980, tr_sb_keep_between, 0, 0x83, 0xec, 0x08, 0x8b, 0x81, 0x78, 0x2b, 0x00, 0x00),
    SF_HOOK(0x62a120, tr_flic_frame, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x96, 0xb4, 0x05, 0x00, 0x00),
    SF_HOOK(0x62a210, tr_flic_skip, 0, 0x56, 0x8b, 0xf1, 0xf6, 0x86, 0xb4, 0x05, 0x00, 0x00, 0x01),
    SF_HOOK(0x62a2c0, tr_flic_seek, 0, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x18),
    SF_HOOK(0x62ab10, tr_flic_clear, 0, 0x8b, 0x81, 0xb0, 0x05, 0x00, 0x00),
    SF_HOOK(0x62b600, tr_flic_save_back, 0, 0x8b, 0x81, 0xb0, 0x05, 0x00, 0x00),
    SF_HOOK(0x62b780, tr_flic_restore_back, 0, 0x8b, 0xc1, 0x8b, 0x88, 0xa8, 0x05, 0x00, 0x00),
};
extern struct hook_module zlib_module;
struct hook_module toolrec_module = {"toolrec", toolrec_hooks, HOOK_COUNT(toolrec_hooks), toolrec_sweep, &zlib_module, -1};

// The C runtime's mocks, listed last in hooks.c so that they chain in front of the other modules' mocks and quiet's
// heap guard.
#define TR_MOCK(addr, id, ends, ...)                                                                              \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_m_##id, \
     (void *)shadow_m_##id, (void **)&orig_m_##id, &stats_m_##id, 1, ends}
static const struct hook toolrec_mock_hooks[] = {
    TR_MOCK(0x644ef2, free, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    TR_MOCK(0x64557f, delete, 1, 0xff, 0x74, 0x24, 0x04, 0xe8, 0x6a, 0xf9, 0xff, 0xff),
    TR_MOCK(0x5d4510, mem_get, 0, 0x8b, 0x44, 0x24, 0x04, 0x50),
    TR_MOCK(0x645598, fclose, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    TR_MOCK(0x64726a, fgets, 0, 0x55, 0x8b, 0xec, 0x83, 0x7d, 0x0c, 0x00),
    TR_MOCK(0x647330, fseek, 0, 0x55, 0x8b, 0xec, 0x56, 0xff, 0x75, 0x08),
    TR_MOCK(0x647920, ftell, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    TR_MOCK(0x646178, fread, 0, 0x55, 0x8b, 0xec, 0x56, 0xff, 0x75, 0x14),
    TR_MOCK(0x647815, fprintf, 0, 0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c),
    TR_MOCK(0x64a178, read, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    TR_MOCK(0x649eac, write, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    TR_MOCK(0x64bf67, lseek, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
};
struct hook_module toolrec_mocks_module = {"toolrec_mocks", toolrec_mock_hooks, HOOK_COUNT(toolrec_mock_hooks), NULL, NULL, -1};
