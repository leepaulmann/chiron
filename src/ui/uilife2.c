// The small functions of 0x480000-0x4dffff that no screen module could prove: module `uilife2`, after uilife.c (whose
// twin checks it shares, uilife.h).
//
// - Destructors and constructors, checked on twins (uilife.c's header): the network set-up window's destructor 0x4834e0,
//   its chat check box's destructor 0x4837f0 and the player record's constructor 0x483820 (netsetup.c's object); the
//   report window's (0x4ad3b0) and the report interface's (0x4acda0), written in reportwin.c and reportif.c; the
//   SetupWin's constructor 0x4ad880, close 0x4ad9c0 and destructor 0x4ae790 (setupwin.c); the plan window's destructor
//   0x48bd80 (planwin.c); and the world map window's destructor 0x4c4a70.
// - The deleting destructors (0x4837c0, 0x4ad840, 0x4ae760, 0x48bf20, 0x4c4c70) and the deleting entries of the
//   classes' virtual tables (`sub ecx, 0x444` or `sub ecx, [ecx-4]`, then a jump), the plan window's virtual-base thunks
//   0x48bf60-0x48c030 (each `sub ecx, [ecx-4]`, mostly `sub ecx, 0x5e4` too, then a jump to the MapWin's method), the
//   three timer callbacks that hand their argument on as `this` (0x49ffc0, 0x4a0250, 0x4a4050), the report interface's
//   done 0x4a3930 and the report window's hide 0x4a5f20, the plan window's blink 0x48bc20, the EA player's constructor
//   0x4bea30, the plan window's static initializer 0x48ae00 and its atexit handler 0x48ae20 (a constructor with an
//   argument and a destructor of the object's virtual base after its own: a shape statinit.c's table has not), and the
//   sound engine's two library forwards nothing calls (0x4c5fb0, 0x4c6000): checked against spies. A spy is a
//   shadow-only hook on a function these call (module `uilife2_spies`, listed after every module whose hooks it chains
//   in front of): while the sweep records, on the sweep's thread, it writes down its address, ecx and the first ten
//   words of its stack arguments and returns a made-up answer without running; otherwise it hands the call on. The sweep
//   runs the original (through its trampoline) and ours with the same registers and arguments over a scratch object
//   and compares the spies' records, the answer, the bytes the callee popped and the scratch memory. A thunk to a
//   function that is only `ret 8` (0x48bfd0, 0x48c000) shows only the bytes popped.
// - Constant stubs of five bytes or more (`xor eax, eax; ret n`, `mov eax, 0xb; ret n`, `mov eax, 1; ret 0x10`):
//   compared by their answer and the bytes they pop. Those shorter than a jump (`ret`, `ret n`, `xor eax, eax; ret`,
//   0x4c6b00's `mov eax, [ecx+0x60]; ret`) cannot be hooked and stay the original's: 0x4834d0, 0x4a6010, 0x4ac130,
//   0x4c1d00, 0x4c38a0, 0x4c3e90, 0x4c45e0, the sound engine's 0x4c5170-0x4c5b50, 0x4c6b00, 0x4c8140, 0x4c8950,
//   0x4d9dc0 and 0x4d9dd0, and in the toolkit 0x5d5240, 0x5df570, 0x5df580, 0x5ed7c0 and 0x5ee020.
// - The SetupWin's two scaling slots (0x4ada80, 0x4adaa0), the map square's draw rank 0x4c99d0 (nothing calls it), and
//   the 24 static initializers at 0x48d550-0x48d820 that work out the plan window's layout words from the font sizes:
//   compared by answer, or by the words they write (from the game's values and from random ones).
// - Code nothing calls, checked against spies the same way: the map square reset 0x4ce6b0 (bit_set, the altitude, the
//   synch and redraw for a player who sees the square; 32 random squares), the scenario editor's treaty pair 0x4da760
//   (scened.c), the Console's two sorts 0x4d5f70/0x4d5ff0 (console.c), the EA player's poll 0x4bf390 (movie.c) and its
//   letter loop 0x4bedc0 (with timeGetTime, PeekMessageA and GetMessageA swapped in the import table for fakes that
//   answer the sweep's thread from a seeded clock and queue, imports_swap), the set-up window's idle method 0x483190,
//   and the sound engine's dead classes: the library's forward and clear 0x4c6030/0x4c6060, the sound class
//   (constructors 0x4c6080/0x4c75b0, names 0x4c6b60/0x4c7cf0, open 0x4c6bb0 over a recorder soundx object), the path
//   table 0x4c7270-0x4c75a0 (its add skips the slot after each node it drops, as the original's does), the file set
//   0x4c8070-0x4c83a0 (its folder setter passes the whole old name to set_file, which keeps only the part after the
//   last backslash anyway) and the loaded list's free 0x4c83f0.
// - The sound engine's version warning 0x4c9080: a BasePop on the stack, started with a label no script file has, run
//   if found and taken apart as BasePop's inlined destructor does. Its check answers every call by a spy: the
//   constructor's spy gives the stack object the virtual-base words the list ends read (fake_pop_ctor), and the
//   object's addresses are recorded relative to the constructor's `this` (spy_rel_first), since the frame lies
//   elsewhere in each run; the start answers found and not found. It sits in module `uilife2_early`, listed before
//   soundeng, whose shadow-only recorder on the same address must chain in front of it. Spies can also answer a
//   countdown (spy_seq: 1 for the first N calls, then 0) and let some callees run unrecorded (spy_silent: strcpy,
//   the heap).
// - More code nothing calls (lane DA; coverage.py sees it by the padding before it): WorldWin's four (worldwin.c), the
//   abstract item class after it (vtable 0x66e098; constructor 0x4c4d70, destructor 0x4c4db0, list append 0x4c4cb0
//   and remove 0x4c4d10), ReportIf's five panel closes 0x4a8470-0x4ac980, the network set-up window's close 0x481d10,
//   the network notice 0x4cd060, soundx.dll's release 0x4c5f70 (FreeLibrary swapped for a recorder), the Wave's chain
//   walk 0x4c7080, the base sound's constructor 0x4c8410 and destructor 0x4c8450 (reached only by unwinding) and the
//   loaded list's remove 0x4c63d0 (a 4-byte test and a short jump: HOOK_JCC8).
// - The toolkit's code nothing calls in 0x5c0000-0x5effff, found the same way, in this file for the same checks: the
//   debug window's slot-0xf8 forward 0x5c98f0 and five constant stubs (0x5dfb40, 0x5e2460, 0x5e2470, 0x5ed9c0,
//   0x5edfe0); GraphicWin's picture forwards 0x5d5470-0x5d54d0, the jump 0x5d5b70 and the row-by-row dissolve
//   0x5d5b80 (BitBlt in a shift register's order), the window-handle forwards 0x5d6350-0x5d63b0 and the child window
//   procedure 0x5d5c50 (GetWindowLongA and CallWindowProcA recorded), the screen fit 0x5d5590, the frame sprites
//   0x5d68c0/0x5d6ec0, the nine-argument init 0x5d50f0, the PCX probe 0x5d7f20 (its stack Buffer recorded by offset),
//   the word clear 0x5d8360; the Buffer's text colour 0x5dab90, the font swap around the writer 0x5db400 and the line
//   0x5e07a0 (over a recorder DirectDraw surface whose Lock hands out a pixel block in the scratch; the original
//   divides by zero on a flat line with dy 0, which the sweep avoids); the ten-object vector's constructor and
//   destructor 0x5e35d0/0x5e35f0; and Win's init from a rectangle 0x5ec630, cursor set 0x5ec780, children's list add
//   0x5ec9a0 and remove 0x5ecb60 (the allocators answer scratch blocks by call index, spy_mask_on), centre on the owner
//   0x5ed700 (IsRectEmpty recorded), the dropped SetRect 0x5edff0, the event dispatchers 0x5ee460-0x5ee6b0 (0x5ee4d0
//   follows a `ret 8` with no padding) and the window-DC drawing 0x5ef1e0-0x5efba0 (a line, two raised frames, a
//   tiled rectangle, a fill: the DC's count, the primary surface and the GDI calls all recorded). The GDI imports are
//   swapped for recorders on the sweep's thread (gdi_swap), whose answers, like the spies', come by call index under
//   spy_mask_on, so each early exit is walked.
// - zlib's zcalloc 0x640a50 and zcfree 0x640a70 (zlib.c's bodies), checked against spies on the C runtime's calloc and
//   free; their hooks are in `uilife2_early`, before zlib, whose sweep's shadow-only pool chains in front of them.
//
// The game's calls run the original in shadow mode (SHADOW_PASS); the stubs, thunks and initializers run ours in both
// modes (they hold nothing a check could compare and run before any game state exists). Their checks run once a turn
// from uilife's sweep (`also`).
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/game.h"
#include "../engine/hooks.h"
#include "../engine/quiet.h"
#include "../engine/shadow.h"
#include "uilife.h"

#define UL_THIS __attribute__((thiscall))
#define STD __attribute__((stdcall))
#define U32(p, off) (*(uint32_t *)((uint8_t *)(p) + (off)))
#define I32(p, off) (*(int32_t *)((uint8_t *)(p) + (off)))
#define B4(x) (uint8_t)(x), (uint8_t)((x) >> 8), (uint8_t)((x) >> 16), (uint8_t)((x) >> 24)

typedef uint32_t(UL_THIS *t0_fn)(void *);
typedef uint32_t(UL_THIS *t1_fn)(void *, uint32_t);
static uint32_t c0(uint32_t addr, void *p) { return ((t0_fn)game_at(addr))(p); }
static uint32_t c1(uint32_t addr, void *p, uint32_t a) { return ((t1_fn)game_at(addr))(p, a); }
static void op_delete(void *p) { ((void (*)(void *))game_at(0x64557f))(p); }
static int32_t vbt(const uint8_t *p, int i) { return ((const int32_t *)(uintptr_t)U32(p, 0))[i]; }
// The C runtime's vector destructor iterator (array, size, count, destructor), stdcall.
static void vec_dtor(void *p, uint32_t size, int count, uint32_t dtor) {
    ((void(STD *)(void *, uint32_t, int, void *))game_at(0x6456e4))(p, size, count, game_at(dtor));
}

// ---- The network set-up window (0x80a6f8, netsetup.c) ---------------------------------------------------------------

// A FlatButton's destructor, inlined: its vtables, its close and the BaseButton's destructor.
static void flat_button_end(uint8_t *b) {
    U32(b, 0) = game_va(0x669754);
    U32(b, 0x444) = game_va(0x66974c);
    c0(0x607da0, b);
    c0(0x607040, b);
}

// 0x4837f0: the chat line's check box member (its CheckBox at 0x1c, its Dialog at 0xa34, its GraphicWin the CheckBox's).
void UL_THIS netsetup_check_dtor(uint8_t *m) {
    c0(0x60e740, m + 0x1c);
    c0(0x608e10, m + 0xa34);
    c0(0x5d4dd0, m + 0x1c);
}

// 0x483820: a player record's constructor (0x17c bytes): the name's word 0x178 cleared, the faction byte -1, two bytes
// cleared, the difficulty byte -1 and the colour byte 2.
void *UL_THIS netsetup_record_ctor(uint8_t *r) {
    U32(r, 0x178) = 0;
    r[0] = 0xff, r[1] = 0, r[2] = 0, r[3] = 0xff, r[4] = 2;
    return r;
}

// 0x4834e0: the destructor. Its vtables; the two blocks the game's settings were read into (0x772c, 0x7730) freed and
// cleared; the seat words 0x761c and 0x7620 set to -1; the Time's close (0xd34), the text viewer's close (0xd40), the 3-D
// viewer's close (0x38e0), the check box member's close (0x4454) and the LAUNCH button's own close through its vtable
// (slot 0x168); then the members unmade from the last: the two buttons (0x5ac8, 0x4f7c), the check box member (0x4454),
// the 3-D viewer (0x38e0: vtables, close, its Model 0xb4c, its GraphicWin), the text viewer (0xd40: vtables, close, its
// string list emptied as its own class and as the StringStruct, its virtual base ended and the game's list head given
// back, its Scroll at 0xa20 with the Scroll's two buttons, its GraphicWin), the Time and the window's GraphicWin.
void UL_THIS netsetup_dtor(uint8_t *o) {
    U32(o, 0) = game_va(0x66ccec);
    U32(o, 0x444) = game_va(0x66cce4);
    if (U32(o, 0x772c)) game_free((void *)(uintptr_t)U32(o, 0x772c)), U32(o, 0x772c) = 0;
    if (U32(o, 0x7730)) game_free((void *)(uintptr_t)U32(o, 0x7730)), U32(o, 0x7730) = 0;
    I32(o, 0x761c) = -1, I32(o, 0x7620) = -1;
    c0(0x5fa830, o + 0xd34);
    c0(0x629210, o + 0xd40);
    c0(0x614f30, o + 0x38e0);
    c0(0x60e7c0, o + 0x4454);
    uint8_t *launch = o + 0x4f7c;
    ((t0_fn)(*(void ***)launch)[0x168 / 4])(launch);
    flat_button_end(o + 0x5ac8);
    flat_button_end(o + 0x4f7c);
    netsetup_check_dtor(o + 0x4454);
    uint8_t *v3 = o + 0x38e0;
    U32(v3, 0) = game_va(0x66a038);
    U32(v3, 0x444) = game_va(0x66a030);
    c0(0x614f30, v3);
    c0(0x616200, v3 + 0xb4c);
    c0(0x5d4dd0, v3);
    uint8_t *tv = o + 0xd40;
    U32(tv, 0) = game_va(0x66adc8);
    U32(tv, 0x444) = game_va(0x66adc0);
    c0(0x629210, tv);
    uint8_t *l = tv + 0x2b70;
    U32(l, 0) = game_va(0x6698c4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6698c0);
    c0(0x402970, l);
    U32(l, 0x14) = 0;
    U32(l, 0) = game_va(0x6693a4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6693a0);
    c0(0x402970, l);
    U32(l, 0x14) = 0;
    U32(l, 0x28) = game_va(0x6693ac);
    U32(game_at(0x9b3374), 0) = U32(l, 0x2c);
    uint8_t *sc = tv + 0xa20;
    U32(sc, 0) = game_va(0x669d58);
    U32(sc, 0x444) = game_va(0x669d50);
    c0(0x605370, sc);
    flat_button_end(sc + 0x15f8);
    flat_button_end(sc + 0xaac);
    c0(0x5d4dd0, sc);
    c0(0x5d4dd0, tv);
    c0(0x5fa870, o + 0xd34);
    c0(0x5d4dd0, o);
}

// 0x4837c0, 0x483840: the deleting destructor, and the Buffer side's entry (0x444 in).
void *UL_THIS netsetup_scalar_dtor(uint8_t *o, int flag) {
    c0(0x4834e0, o);
    if (flag & 1) op_delete(o);
    return o;
}
void *UL_THIS netsetup_thunk_buf(uint8_t *b, int flag) { return (void *)(uintptr_t)c1(0x4837c0, b - 0x444, flag); }

// ---- The world map window (0x8e9f60, worldwin.c) --------------------------------------------------------------------

// 0x4c4a70: the destructor. The MapWin part (0x152c in, its GraphicWin a virtual base at 0x22f98) as the compiler
// inlined MapWin's destructor (its tables and displacement word back to MapWin's, clear_all(0), its four image buttons,
// three fonts, three Buffers and the small objects of its arrays, each array from its last element), the virtual base's
// GraphicWin, then the window's two Buffers and its own GraphicWin.
void UL_THIS worldwin_dtor(uint8_t *o) {
    uint8_t *mw = o + 0x152c;
    int32_t vb = vbt(mw, 1);
    U32(mw, vb) = game_va(0x66a57c);
    U32(mw, vb + 0x444) = game_va(0x66a574);
    I32(mw, vb - 4) = vb - 0x21a6c;
    c1(0x462870, mw, 0);
    vec_dtor(mw + 0x1ef54, 0xabc, 4, 0x625310);
    c0(0x618ee0, mw + 0x1ef20);
    c0(0x618ee0, mw + 0x1eef4);
    c0(0x618ee0, mw + 0x1eec8);
    c0(0x5d7410, mw + 0x1e938);
    c0(0x5d7410, mw + 0x1e3b0);
    c0(0x5d7410, mw + 0x1de28);
    c0(0x6252b0, mw + 0x1db0c);
    vec_dtor(mw + 0x98c, 0x260, 0xc4, 0x6252b0);
    vec_dtor(mw + 0xc, 0x260, 4, 0x6252b0);
    c0(0x5d4dd0, o + 0x22f98);
    c0(0x5d7410, o + 0xfa4);
    c0(0x5d7410, o + 0xa1c);
    c0(0x5d4dd0, o);
}

// 0x4c4c70, 0x4c4ca0: the deleting destructor and the Buffer side's entry.
void *UL_THIS worldwin_scalar_dtor(uint8_t *o, int flag) {
    c0(0x4c4a70, o);
    if (flag & 1) op_delete(o);
    return o;
}
void *UL_THIS worldwin_thunk_buf(uint8_t *b, int flag) { return (void *)(uintptr_t)c1(0x4c4c70, b - 0x444, flag); }

// ---- The report window, the report interface, the SetupWin and the plan window --------------------------------------

void UL_THIS reportwin_dtor(void *o);  // reportwin.c
void UL_THIS reportif_dtor(void *o);   // reportif.c
void *UL_THIS setupwin_ctor(void *o);  // setupwin.c
void UL_THIS setupwin_close(void *o);
void UL_THIS setupwin_dtor(void *o);
int UL_THIS setupwin_scale_x_fn(void *o, int v);
int UL_THIS setupwin_scale_y_fn(void *o, int v);
void UL_THIS planwin_dtor(void *win);  // planwin.c, given the GraphicWin (0x22050 in)
int UL_THIS planwin_blink(void *obj);
void UL_THIS diplo_treaty_pair(void *w, uint32_t bit);  // scened.c
void console_sort_by_key_entry(int32_t *items, int32_t *keys, int n);  // console.c
void console_sort_bases(int32_t *ids);
int ea_poll(void);  // movie.c

// 0x4ad840, 0x4ad870: ReportWin's deleting destructor and its Buffer side's entry.
void *UL_THIS reportwin_scalar_dtor(uint8_t *o, int flag) {
    c0(0x4ad3b0, o);
    if (flag & 1) op_delete(o);
    return o;
}
void *UL_THIS reportwin_thunk_buf(uint8_t *b, int flag) { return (void *)(uintptr_t)c1(0x4ad840, b - 0x444, flag); }

// 0x4ae760, 0x4ae9a0: the SetupWin's.
void *UL_THIS setupwin_scalar_dtor(uint8_t *o, int flag) {
    c0(0x4ae790, o);
    if (flag & 1) op_delete(o);
    return o;
}
void *UL_THIS setupwin_thunk_buf(uint8_t *b, int flag) { return (void *)(uintptr_t)c1(0x4ae760, b - 0x444, flag); }

// 0x48bf20: the plan window's, given its GraphicWin (0x22050 into the object): the destructor, the GraphicWin's, and the
// object freed. 0x48bf10 and 0x48c040: the entries of the GraphicWin's table (less the displacement word before it) and
// of its Buffer's (less its own displacement word, then 0x444).
void *UL_THIS planwin_scalar_dtor(uint8_t *win, int flag) {
    uint8_t *o = win - 0x22050;
    c0(0x48bd80, win);
    c0(0x5d4dd0, win);
    if (flag & 1) op_delete(o);
    return o;
}
void *UL_THIS planwin_thunk_win(uint8_t *p, int flag) { return (void *)(uintptr_t)c1(0x48bf20, p - I32(p, -4), flag); }
void *UL_THIS planwin_thunk_buf(uint8_t *p, int flag) {
    return (void *)(uintptr_t)c1(0x48bf20, p - I32(p, -0x448) - 0x444, flag);
}

// 0x4b3f80: a button class's Buffer side entry (its deleting destructor 0x4b3f20 is button.c's).
void *UL_THIS button_thunk_buf(uint8_t *b, int flag) { return (void *)(uintptr_t)c1(0x4b3f20, b - 0x444, flag); }

// ---- Forwards -------------------------------------------------------------------------------------------------------

// 0x49ffc0, 0x4a0250, 0x4a4050: the report window's two timers' callbacks and the base blink's (cdecl, given the object),
// each the object's method called with it as `this`, its answer handed back.
uint32_t rw_timer_b_cb(void *o) { return c0(0x49fe40, o); }
uint32_t rw_shade_cb(void *o) { return c0(0x4a0100, o); }
uint32_t ri_blink_cb(void *o) { return c0(0x4a4060, o); }

// 0x4a3930: the report is done: ReportWin's modal loop let go of (0x5ee280) and this sub interface taken off the main
// interface (0x45d380), whose answer is handed back.
uint32_t UL_THIS reportif_done(void *ri) {
    c0(0x5ee280, game_at(0x876478));
    return c0(0x45d380, ri);
}

// 0x4a5f20: ReportWin's hide: when the window is up (0x5f7e90), the report interface (0x885f38) taken off the main
// interface; the answer is that call's, or the 0 of the visibility test.
uint32_t UL_THIS reportwin_hide(void *rw) {
    uint32_t up = c0(0x5f7e90, rw);
    if (!up) return up;
    return c0(0x45d380, game_at(0x885f38));
}

// 0x4bea30: the EA player's constructor: its Buffer at 0x8dc built and the word 0x10c cleared.
void *UL_THIS ea_player_ctor(uint8_t *p) {
    c0(0x5d7210, p + 0x8dc);
    U32(p, 0x10c) = 0;
    return p;
}

// 0x4c5fb0 and 0x4c6000: two calls of soundx.dll's entry table (0x90db2c with two words, 0x90db24, the open, with three),
// each made only when the library is loaded (0x90db78) or set up (0x90db7c), answering 4 or 1 otherwise.
uint32_t sound_lib_call_2(uint32_t a, uint32_t b) {
    if (!U32(game_at(0x90db78), 0)) return 4;
    return ((uint32_t(*)(uint32_t, uint32_t))(uintptr_t)U32(game_at(0x90db2c), 0))(a, b);
}
uint32_t sound_lib_open(uint32_t a, uint32_t b, uint32_t c) {
    if (!U32(game_at(0x90db7c), 0)) return 1;
    return ((uint32_t(*)(uint32_t, uint32_t, uint32_t))(uintptr_t)U32(game_at(0x90db24), 0))(a, b, c);
}

// 0x48ae00 and 0x48ae20: the plan window's static initializer (its constructor with the most-derived flag, then the
// handler registered with atexit, whose answer it hands back) and the handler (the destructor of the GraphicWin it is
// given, then the GraphicWin's own, tail-called).
int planwin_static_init(void) {
    c1(0x48bcd0, game_at(0x834d70), 1);
    return game_crt_atexit((void (*)(void))game_at(0x48ae20));
}
uint32_t planwin_static_exit(void) {
    c0(0x48bd80, game_at(0x856dc0));
    return c0(0x5d4dd0, game_at(0x856dc0));
}

// 0x4c99d0: a map square's draw rank (cdecl x, y; nothing calls it): 0x691890 + 0x20 * (5 + the square's bit 4 set) as
// the base, plus 1 for bit 0x80, 2 for bit 0x20 on land (the altitude's top three bits 2 or more), and 2 for bit
// 0x200000 or else the top two bits of byte 5.
int sq_draw_rank(int x, int y) {
    uint32_t i = (uint32_t)(*(int32_t *)game_at(0x68faf0) * y + (x >> 1));
    uint8_t *sq = (uint8_t *)(uintptr_t)U32(game_at(0x94a30c), 0) + i * 0x2c;
    uint32_t f = U32(sq, 8);
    int r = I32(game_at(0x691890), (f & 4 ? 6 : 5) * 0x20);
    if (f & 0x80) r++;
    if ((f & 0x20) && (sq[0] & 0xe0) >= 0x40) r += 2;
    if (f & 0x200000) return r + 2;
    return r + (sq[5] >> 6);
}

// 0x4ce6b0 (cdecl x, y; nothing calls it): a map square put back after the editor changed it: bit_set clears 0x20 and the
// bits 0x28805c and those of the word 0x6919ec, a square below altitude band 2 is raised to 2 (world_alt_set with 2, 0),
// and when the player sees the map whole (rules bit 0x200 in the player's word 0x96c9e0, a faction's 0x20cc bytes), has
// the square in sight (byte 4's bit for the player, read again after the altitude call) or the editor's view is on
// (0x9a64c0 bit 0x80), the square is synchronised (synch_bit) and drawn (draw_tile with 2).
typedef void (*cdecl4_fn)(int, int, uint32_t, uint32_t);
typedef void (*cdecl3_fn)(int, int, int);
static uint8_t *map_square(int x, int y) {
    uint32_t i = (uint32_t)(*(int32_t *)game_at(0x68faf0) * y + (x >> 1));
    return (uint8_t *)(uintptr_t)U32(game_at(0x94a30c), 0) + i * 0x2c;
}
void map_square_reset(int x, int y) {
    cdecl4_fn bit_set = (cdecl4_fn)game_at(0x591d60);
    bit_set(x, y, 0x20, 1);
    bit_set(x, y, 0x28805c, 0);
    bit_set(x, y, U32(game_at(0x6919ec), 0), 0);
    if ((map_square(x, y)[0] & 0xe0) < 0x40) ((cdecl4_fn)game_at(0x5c2020))(x, y, 2, 0);
    int f = *(int32_t *)game_at(0x939284);
    if (!(U32(game_at(0x96c9e0), f * 0x20cc) & 0x200) && !(map_square(x, y)[4] & (uint8_t)(1u << (f & 31))) &&
        !(*(uint8_t *)game_at(0x9a64c0) & 0x80))
        return;
    ((cdecl3_fn)game_at(0x591e50))(x, y, f);
    ((cdecl3_fn)game_at(0x46af40))(x, y, 2);
}

// 0x4bedc0 (nothing calls it): a method twin of the EA player's per-letter callback (movie.c's ea_letters, 0x4bee60):
// the player is `this` rather than the current one, and the callback word (0x8e4, in its Buffer at 0x8dc) is cleared
// even when there are no letters. Each letter is written with the Buffer's raw writer (0x5dbd00) and followed by a busy
// wait of the player's delay (0xe64) on timeGetTime; the callback is put back and the x after the last letter answered.
static uint32_t ul2_now(void) { return (*(uint32_t(STD **)(void))game_at(0x669368))(); }
int UL_THIS ea_letters_method(uint8_t *e, const char *str, int x, int y, int count) {
    typedef int(UL_THIS * write_fn)(void *, const char *, int, int, int);
    U32(e, 0x8e4) = 0;
    for (int i = 0; i < count; i++) {
        uint32_t t0 = ul2_now();
        x = ((write_fn)game_at(0x5dbd00))(e + 0x8dc, str + i, x, y, 1);
        while (ul2_now() - t0 < U32(e, 0xe64)) {
        }
    }
    U32(e, 0x8e4) = game_va(0x4bee60);
    return x;
}

// ---- The sound engine's code nothing calls (0x4c6030-0x4c83f0) ------------------------------------------------------
//
// soundx.dll's one-argument forward and the entry table's clear; a sound class's constructor (vtable 0x66e3c0 over
// 0x66e444) and its derived class's (0x66e538), its name setters and its open; and two small path classes: a table of
// 0x80 slots each pointing to a node (0x110 bytes: the last and first slot it covers, a flag, a name) with a base path
// at 0x200, and a set of file names (a file 0x1c, a folder 0x20, a second name 0x24) with a random pick in a range.
// The C runtime's operator new (0x64558a) and delete (0x64557f) are called by address, so the spies see them.
static void *crt_new(uint32_t n) { return ((void *(*)(uint32_t))game_at(0x64558a))(n); }
static void crt_delete(void *p) { ((void (*)(void *))game_at(0x64557f))(p); }
static char *dup_into(const char *s) {  // new(strlen + 1) and strcpy, as the original inlines it
    char *d = crt_new((uint32_t)strlen(s) + 1);
    strcpy(d, s);
    return d;
}

// 0x4c6030 (cdecl a): soundx.dll's one-argument entry (0x90db28) when the library is loaded (0x90db7c), else 1.
uint32_t sound_lib_call_1(uint32_t a) {
    if (!U32(game_at(0x90db7c), 0)) return 1;
    return ((uint32_t(*)(uint32_t))(uintptr_t)U32(game_at(0x90db28), 0))(a);
}
// 0x4c6060: the entry table's 11 words cleared.
void sound_lib_clear(void) { memset(game_at(0x90db24), 0, 11 * 4); }

// 0x4c6080 and 0x4c75b0: the sound's constructor (the base's fields: 0x7f at 4, a cleared block of 0x24 at 0xc, the
// soundx object 0x3c, flags 0x40, fade time 0x38 = 1000) and the derived class's (a flag byte at 0x54 with bit 1, the
// flags' bit 8). The base would hand the fade time to a soundx object it has just cleared, so never does.
static void sound_base_init(uint8_t *o) {
    U32(o, 0) = game_va(0x66e444);
    U32(o, 4) = 0x7f;
    U32(o, 8) = 0;
    memset(o + 0xc, 0, 0x24);
    U32(o, 0x30) = 0;
    U32(o, 0) = game_va(0x66e3c0);
    U32(o, 0x44) = U32(o, 0x48) = U32(o, 0x3c) = U32(o, 0x4c) = 0;
    memset(o + 0x40, 0, 4);
    U32(o, 0x38) = 1000;
    U32(o, 0x40) &= ~1u;
    if (U32(o, 0x3c)) ((void(UL_THIS *)(void *, int))(uintptr_t)U32((void *)(uintptr_t)U32(o, 0x3c), 0))((void *)(uintptr_t)U32(o, 0x3c), 1000);
    U32(o, 0x50) = 0;
}
void *UL_THIS sound_ctor_a(uint8_t *o) {
    sound_base_init(o);
    return o;
}
void *UL_THIS sound_ctor_b(uint8_t *o) {
    sound_base_init(o);
    U32(o, 0) = game_va(0x66e538);
    memset(o + 0x54, 0, 1);
    o[0x54] |= 1;
    U32(o, 0x40) |= 8;
    return o;
}
// 0x4c6b60 and 0x4c7cf0: the name (0x4c) replaced by a copy of `name` (none: 0xa and nothing changed); the second clears
// the word between the delete and the new.
uint32_t UL_THIS sound_set_name(uint8_t *o, const char *name) {
    if (!name) return 0xa;
    if (U32(o, 0x4c)) crt_delete((void *)(uintptr_t)U32(o, 0x4c));
    U32(o, 0x4c) = (uint32_t)(uintptr_t)dup_into(name);
    return 0;
}
uint32_t UL_THIS sound_set_name_2(uint8_t *o, const char *name) {
    if (!name) return 0xa;
    if (U32(o, 0x4c)) crt_delete((void *)(uintptr_t)U32(o, 0x4c));
    U32(o, 0x4c) = 0;
    U32(o, 0x4c) = (uint32_t)(uintptr_t)dup_into(name);
    return 0;
}
// 0x4c6bb0: the sound opened: 0xc if it has a soundx object, 1 without the library; else the library's open (0x90db24)
// makes the object at 0x3c, and on success the object is given the sound's slot 0x70 answer by its slot 0x6c and the
// sound's slot 0x7c runs. Answers the library's answer.
uint32_t UL_THIS sound_open(uint8_t *o, uint32_t arg) {
    if (U32(o, 0x3c)) return 0xc;
    if (!U32(game_at(0x90db7c), 0)) return 1;
    uint32_t r = ((uint32_t(*)(void *, uint32_t, uint32_t))(uintptr_t)U32(game_at(0x90db24), 0))(o + 0x3c, arg, 1);
    if (r) return r;
    uint8_t *sx = (uint8_t *)(uintptr_t)U32(o, 0x3c);
    void **sx_vt = *(void ***)sx, **vt = *(void ***)o;
    uint32_t v = ((uint32_t(UL_THIS *)(void *))vt[0x70 / 4])(o);
    ((void(UL_THIS *)(void *, uint32_t))sx_vt[0x6c / 4])(sx, v);
    ((void(UL_THIS *)(void *))vt[0x7c / 4])(o);
    return r;
}

// The path table. 0x4c7270: a node (first and last slot 0, flag 1, an empty name).
void *UL_THIS path_node_ctor(uint8_t *n) {
    memset(n + 0xc, 0, 0x104);
    U32(n, 4) = 0;
    U32(n, 0) = 0;
    U32(n, 8) = 1;
    return n;
}
// 0x4c72a0: the table (no base path, flags 0x204 with bit 2 set and bit 4 clear, 0xfa at 0x214, every slot empty).
void *UL_THIS path_table_ctor(uint8_t *t) {
    memset(t + 0x204, 0, 4);
    uint32_t f = U32(t, 0x204);
    f = (f & ~0xffu) | (((f & 0xfb) | 2) & 0xff);
    U32(t, 0x204) = f;
    U32(t, 0x208) = U32(t, 0x20c) = U32(t, 0x200) = U32(t, 0x210) = 0;
    U32(t, 0x214) = 0xfa;
    memset(t, 0, 0x200);
    return t;
}
// A node's slots emptied: the node (read from its first slot) deleted and its first to last slot cleared; answers the
// slot after its last.
static uint32_t path_drop(uint8_t *t, uint32_t lo, uint32_t hi) {
    crt_delete((void *)(uintptr_t)U32(t, 4 * lo));
    if (lo < hi + 1) memset(t + 4 * lo, 0, 4 * (hi + 1 - lo));
    return hi + 1;
}
// 0x4c7300: every node dropped, each reached through the slot its own last-slot field names, then the base path.
void UL_THIS path_table_clear(uint8_t *t) {
    for (uint32_t i = 0; i < 0x80; i++) {
        uint8_t *e = (uint8_t *)(uintptr_t)U32(t, 4 * i);
        if (!e) continue;
        i = U32(e, 0);
        e = (uint8_t *)(uintptr_t)U32(t, 4 * i);
        path_drop(t, U32(e, 4), U32(e, 0));
    }
    if (U32(t, 0x200)) {
        crt_delete((void *)(uintptr_t)U32(t, 0x200));
        U32(t, 0x200) = 0;
    }
}
// 0x4c7380: the node `e` dropped; answers the slot after its last.
uint32_t UL_THIS path_table_remove(uint8_t *t, uint8_t *e) { return path_drop(t, U32(e, 4), U32(e, 0)); }
// 0x4c73c0: a copy of `src` put over its slots: a new node with its name and flag and its range (the first slot clamped
// to the last), the nodes in the way dropped (the original then steps two slots past each, so a node that starts right
// after one is left), and the slots pointed at the new node.
void UL_THIS path_table_add(uint8_t *t, uint8_t *src) {
    uint32_t lo = U32(src, 4), hi = U32(src, 0);
    uint8_t *n = crt_new(0x110);
    if (n) path_node_ctor(n);
    strcpy((char *)n + 0xc, (char *)src + 0xc);
    if (U32(n, 0) < lo) U32(n, 0) = lo;
    U32(n, 4) = lo;
    if (lo > hi) U32(n, 4) = hi;
    U32(n, 0) = hi;
    U32(n, 8) = U32(src, 8);
    if (lo > hi) return;
    for (uint32_t i = lo; i <= hi; i++) {
        uint8_t *e = (uint8_t *)(uintptr_t)U32(t, 4 * i);
        if (e) i = path_drop(t, U32(e, 4), U32(e, 0));
    }
    for (uint32_t i = lo; i <= hi; i++) U32(t, 4 * i) = (uint32_t)(uintptr_t)n;
}
// 0x4c74b0: the base path replaced by a copy.
void UL_THIS path_table_set_base(uint8_t *t, const char *path) {
    if (U32(t, 0x200)) crt_delete((void *)(uintptr_t)U32(t, 0x200));
    U32(t, 0x200) = (uint32_t)(uintptr_t)dup_into(path);
}
// 0x4c74f0: every slot's node name moved into the folder `dir` (a backslash added unless it ends in one): the folder
// and the name's file part (after its last backslash). A node over several slots is rewritten once per slot.
void UL_THIS path_table_prefix(uint8_t *t, const char *dir) {
    char folder[0x100], tmp[0x100];
    strcpy(folder, dir);
    size_t len = strlen(folder);
    if (folder[len - 1] != '\\') folder[len] = '\\', folder[len + 1] = 0;
    for (int i = 0; i < 0x80; i++) {
        uint8_t *e = (uint8_t *)(uintptr_t)U32(t, 4 * i);
        if (!e) continue;
        char *name = (char *)e + 0xc;
        strcpy(tmp, folder);
        char *p = strrchr(name, '\\');
        strcat(tmp, p ? p + 1 : name);
        strcpy(name, tmp);
    }
}
// 0x4c75a0: the base path.
uint32_t UL_THIS path_table_base(uint8_t *t) { return U32(t, 0x200); }

// The file-name set and its smaller relatives. 0x4c8070: 0x24 at 0, 0 at 4, bit 1 of 8 set.
void *UL_THIS sfile_init(uint8_t *o) {
    U32(o, 4) = 0;
    U32(o, 0) = 0x24;
    U32(o, 8) |= 1;
    return o;
}
// 0x4c8090: eight words cleared and -1 at 0x20.
void *UL_THIS sfile_clear(uint8_t *o) {
    U32(o, 4) = U32(o, 8) = U32(o, 0xc) = U32(o, 0x10) = U32(o, 0) = U32(o, 0x14) = U32(o, 0x18) = U32(o, 0x1c) = 0;
    U32(o, 0x20) = 0xffffffff;
    return o;
}
// 0x4c80c0 and 0x4c80e0: the range's low end (8) and high end (0xc) set, the other pushed along when it would cross.
uint32_t UL_THIS sfile_set_low(uint8_t *o, uint32_t v) {
    if (U32(o, 0xc) < v) U32(o, 0xc) = v;
    U32(o, 8) = v;
    return v;
}
uint32_t UL_THIS sfile_set_high(uint8_t *o, uint32_t v) {
    if (U32(o, 8) > v) U32(o, 8) = v;
    U32(o, 0xc) = v;
    return v;
}
// 0x4c8100: words 4 and 8 cleared.
void *UL_THIS sfile_clear_2(uint8_t *o) {
    U32(o, 4) = U32(o, 8) = 0;
    return o;
}
// 0x4c8110 and 0x4c8150: constructors (the second with 0xfa at 0x18).
void *UL_THIS sfile_ctor_a(uint8_t *o) {
    memset(o + 4, 0, 4);
    U32(o, 0) = U32(o, 8) = U32(o, 0xc) = 0;
    return o;
}
void *UL_THIS sfile_ctor_b(uint8_t *o) {
    memset(o + 4, 0, 4);
    U32(o, 0) = U32(o, 8) = U32(o, 0xc) = U32(o, 0x10) = U32(o, 0x14) = U32(o, 0x1c) = U32(o, 0x20) = U32(o, 0x24) = 0;
    U32(o, 0x18) = 0xfa;
    return o;
}
// 0x4c8190: the file and the second name deleted (the folder is kept).
void UL_THIS sfile_dtor(uint8_t *o) {
    if (U32(o, 0x1c)) crt_delete((void *)(uintptr_t)U32(o, 0x1c));
    if (U32(o, 0x24)) crt_delete((void *)(uintptr_t)U32(o, 0x24));
}
// 0x4c8290: the file set from `name`: its file part put in the folder when there is one, else `name` as given.
void UL_THIS sfile_set_file(uint8_t *o, const char *name) {
    char buf[0x100];
    if (U32(o, 0x1c)) crt_delete((void *)(uintptr_t)U32(o, 0x1c));
    U32(o, 0x1c) = 0;
    if (!name) return;
    if (U32(o, 0x20)) {
        strcpy(buf, (const char *)(uintptr_t)U32(o, 0x20));
        const char *p = strrchr(name, '\\');
        strcat(buf, p ? p + 1 : name);
    } else {
        strcpy(buf, name);
    }
    U32(o, 0x1c) = (uint32_t)(uintptr_t)dup_into(buf);
}
// 0x4c81c0: the folder set (a backslash added unless it ends in one), and a file already set moved into it (its part
// after the last backslash, through set_file by the game's address).
void UL_THIS sfile_set_folder(uint8_t *o, const char *dir) {
    char buf[0x100];
    if (U32(o, 0x20)) crt_delete((void *)(uintptr_t)U32(o, 0x20));
    U32(o, 0x20) = 0;
    size_t len = strlen(dir);
    strcpy(buf, dir);
    if (buf[len - 1] != '\\') buf[len] = '\\', buf[len + 1] = 0, len++;
    char *d = crt_new((uint32_t)len + 1);
    U32(o, 0x20) = (uint32_t)(uintptr_t)d;
    strcpy(d, buf);
    const char *f = (const char *)(uintptr_t)U32(o, 0x1c);
    if (!f) return;
    const char *p = f + strlen(f);
    while (p != f && p[-1] != '\\') p--;
    strcat(buf, p);
    ((void(UL_THIS *)(void *, const char *))game_at(0x4c8290))(o, buf);
}
// 0x4c8350: a pick in the range between words 8 and 0xc (either way round) from timeGetTime, when flag 1 of word 4 is
// set; else 0.
uint32_t UL_THIS sfile_pick(uint8_t *o) {
    if (!(U32(o, 4) & 1)) return 0;
    int32_t a = I32(o, 8), b = I32(o, 0xc);
    uint32_t n = a > b ? (uint32_t)(a - b) + 1 : (uint32_t)(b - a) + 1;
    return U32(o, 0xc) + ul2_now() % n;
}
// 0x4c83a0: the second name (0x24) replaced by a copy of `s`, or cleared.
void UL_THIS sfile_set_second(uint8_t *o, const char *str) {
    if (U32(o, 0x24)) crt_delete((void *)(uintptr_t)U32(o, 0x24));
    U32(o, 0x24) = str ? (uint32_t)(uintptr_t)dup_into(str) : 0;
}
// 0x4c83f0: every loaded sound (the list's head 0x90db20) told to go by its slot 0x14 until the list is empty; 0xb.
uint32_t sound_list_free_all(void) {
    void *h;
    while ((h = *(void **)game_at(0x90db20))) ((void(UL_THIS *)(void *))(*(void ***)h)[0x14 / 4])(h);
    return 0xb;
}

// 0x483190 (nothing calls it): the network set-up window's idle check as a method (netsetup.c's netsetup_idle,
// 0x483240, finds the window by its global): the network's packets taken (the window drawn again after any); unless the
// window is already done (0x7614), all-ready (0x7618) is worked out from the seats' ready bytes (0x90dd15, 0x17c apart,
// for seats 1 to the player count 0x93d4f8) and marks the window done; 0 once done or when the game is being left.
int UL_THIS netsetup_idle_method(uint8_t *w) {
    typedef int(UL_THIS * recv_fn)(void *);
    recv_fn recv = (recv_fn)game_at(0x530320);
    void *daemon = game_at(0x93cd90);
    if (recv(daemon)) {
        while (recv(daemon)) {
        }
        ((void(UL_THIS *)(void *))(*(void ***)w)[0x30 / 4])(w);
    }
    if (!I32(w, 0x7614)) {
        I32(w, 0x7618) = 1;
        const uint8_t *ready = game_at(0x90dd15);
        for (int seat = 1; seat <= *(int32_t *)game_at(0x93d4f8); seat++, ready += 0x17c)
            if (!*ready) I32(w, 0x7618) = 0;
        if (I32(w, 0x7618)) I32(w, 0x7614) = 1;
    }
    if (I32(w, 0x7614) || *(int32_t *)game_at(0x9b2068)) return 0;
    return 1;
}

// 0x4c9080 (cdecl text, text2; the sound engine's warning when soundx.dll is of another version): a BasePop on the
// stack with the two lines at 0x3230 and 0x3330, started from jackal.txt's VERSIONCHECK_SOUND_HEADER and run when that
// label is found (it is in no file of the game, so nothing shows), then taken apart as BasePop's destructor does, with
// the two StringStruct lists' ends inlined.
static void crt_strcpy(char *d, const char *s) { ((char *(*)(char *, const char *))game_at(0x645460))(d, s); }
static void vt2(uint8_t *o, uint32_t win, uint32_t buf) {
    U32(o, 0) = game_va(win);
    U32(o, 0x444) = game_va(buf);
}
static void pop_button_end(uint8_t *b) {
    vt2(b, 0x669754, 0x66974c);
    c0(0x607da0, b);
    c0(0x607040, b);
}
static void pop_list_end(uint8_t *l) {  // a list at l: its ring part's vtables, close, count, the nodes; the arena word
    uint32_t vbt = U32(l, 4);
    U32(l, 0) = game_va(0x6698c4);
    U32(l, 4 + I32((void *)(uintptr_t)vbt, 4)) = game_va(0x6698c0);
    c0(0x402970, l);
    U32(l, 0x14) = 0;
    c0(0x401060, l + 0x1c);
    uint32_t saved = U32(l, 0x2c);
    U32(l, 0x28) = game_va(0x6693ac);
    U32(game_at(0x9b3374), 0) = saved;
}
void version_warning(const char *text1, const char *text2) {
    uint8_t pop[0x3430];
    c0(0x600860, pop);
    crt_strcpy((char *)pop + 0x3230, text1);
    crt_strcpy((char *)pop + 0x3330, text2);
    typedef int(UL_THIS * start_fn)(void *, void *, void *, int, int, int, int);
    if (!((start_fn)game_at(0x601bf0))(pop, game_at(0x687b58), game_at(0x687b3c), -1, 0, 0, 0))
        ((int(UL_THIS *)(void *, int, int))game_at(0x602600))(pop, 0, 0);
    vt2(pop, 0x6698d4, 0x6698cc);
    c0(0x600f00, pop);
    c0(0x5fa870, pop + 0x3098);
    c0(0x406910, pop + 0x2358);
    c0(0x608e10, pop + 0x2d70);
    c0(0x5d4dd0, pop + 0x2358);
    pop_list_end(pop + 0x2180);
    pop_list_end(pop + 0x2150);
    c0(0x5e3820, pop + 0x2118);
    pop_button_end(pop + 0x15a8);
    pop_button_end(pop + 0xa5c);
    c0(0x5d45b0, pop + 0xa28);
    c0(0x5d4dd0, pop);
}

// ---- The plan window's layout words: static initializers 0x48d550-0x48d820 ------------------------------------------
//
// From the font metrics words (0x686b6c ...) the run of words 0x8577d8-0x8578d0 is worked out, each initializer one word,
// in the CRT table's order (each may read those set before it).
#define W(a) (*(int32_t *)game_at(a))
#define LAYOUT(addr, out, expr) \
    void layout_##addr(void) { W(out) = (expr); }
LAYOUT(0x48d550, 0x8577ec, W(0x686b6c) + 0x17)
LAYOUT(0x48d560, 0x8577e8, W(0x686b70))
LAYOUT(0x48d570, 0x8578ac, W(0x686b7c) - 2 * W(0x686b6c))
LAYOUT(0x48d590, 0x8578b0, W(0x686b80) - 2 * W(0x686b70))
LAYOUT(0x48d5b0, 0x857888, W(0x686b74) + W(0x8577ec))
LAYOUT(0x48d5d0, 0x857884, W(0x686b78) + W(0x8577e8))
LAYOUT(0x48d5f0, 0x8578c0, W(0x8578b0) - 2 * W(0x686b78))
LAYOUT(0x48d610, 0x85789c, W(0x686b84) + W(0x686b74) + W(0x857888))
LAYOUT(0x48d630, 0x857898, W(0x686b78) + W(0x8577e8))
LAYOUT(0x48d650, 0x8578a8, W(0x8578ac) - 3 * W(0x686b74) - W(0x686b84))
LAYOUT(0x48d670, 0x8578a4, W(0x8578b0) - 2 * W(0x686b78))
LAYOUT(0x48d690, 0x8578c8, W(0x686b74) + W(0x85789c))
LAYOUT(0x48d6b0, 0x8578c4, W(0x686b78) + W(0x857898))
LAYOUT(0x48d6d0, 0x8578a0, W(0x8578a8) - 2 * W(0x686b74))
LAYOUT(0x48d6f0, 0x85788c, W(0x686b74) + W(0x857888))
LAYOUT(0x48d710, 0x857890, W(0x686b78) + W(0x857884))
LAYOUT(0x48d730, 0x857894, W(0x686b84) - 2 * W(0x686b74))
LAYOUT(0x48d750, 0x8577d8, W(0x8578c8))
LAYOUT(0x48d760, 0x8577dc, W(0x8577e8) + 0x11b)
LAYOUT(0x48d770, 0x8577e4, W(0x8578a8) - 2 * W(0x686b74))
LAYOUT(0x48d790, 0x8577e0, W(0x8578b0) - W(0x686b78) - W(0x8577dc))
LAYOUT(0x48d7b0, 0x8578b4, W(0x686b74) + W(0x8577d8))
LAYOUT(0x48d7d0, 0x8578bc, W(0x686b78) + W(0x8577dc))
LAYOUT(0x48d7f0, 0x8578cc, W(0x686b8c) + W(0x686b74) + W(0x8578b4))
LAYOUT(0x48d810, 0x8578d0, W(0x8578bc) - 2)
LAYOUT(0x48d820, 0x8578b8, W(0x8577e4) - 3 * W(0x686b74) - W(0x686b8c))
#undef LAYOUT
#define LAYOUT_LIST(X)                                                                                                    \
    X(0x48d550, 0xa1, 0x6c, 0x6b, 0x68, 0x00) X(0x48d560, 0xa1, 0x70, 0x6b, 0x68, 0x00)                                 \
    X(0x48d570, 0xa1, 0x6c, 0x6b, 0x68, 0x00) X(0x48d590, 0xa1, 0x70, 0x6b, 0x68, 0x00)                                 \
    X(0x48d5b0, 0xa1, 0xec, 0x77, 0x85, 0x00) X(0x48d5d0, 0xa1, 0xe8, 0x77, 0x85, 0x00)                                 \
    X(0x48d5f0, 0xa1, 0x78, 0x6b, 0x68, 0x00) X(0x48d610, 0xa1, 0x84, 0x6b, 0x68, 0x00)                                 \
    X(0x48d630, 0xa1, 0xe8, 0x77, 0x85, 0x00) X(0x48d650, 0xa1, 0x74, 0x6b, 0x68, 0x00)                                 \
    X(0x48d670, 0xa1, 0x78, 0x6b, 0x68, 0x00) X(0x48d690, 0xa1, 0x9c, 0x78, 0x85, 0x00)                                 \
    X(0x48d6b0, 0xa1, 0x98, 0x78, 0x85, 0x00) X(0x48d6d0, 0xa1, 0x74, 0x6b, 0x68, 0x00)                                 \
    X(0x48d6f0, 0xa1, 0x88, 0x78, 0x85, 0x00) X(0x48d710, 0xa1, 0x84, 0x78, 0x85, 0x00)                                 \
    X(0x48d730, 0xa1, 0x74, 0x6b, 0x68, 0x00) X(0x48d750, 0xa1, 0xc8, 0x78, 0x85, 0x00)                                 \
    X(0x48d760, 0xa1, 0xe8, 0x77, 0x85, 0x00) X(0x48d770, 0xa1, 0x74, 0x6b, 0x68, 0x00)                                 \
    X(0x48d790, 0xa1, 0xb0, 0x78, 0x85, 0x00) X(0x48d7b0, 0xa1, 0xd8, 0x77, 0x85, 0x00)                                 \
    X(0x48d7d0, 0xa1, 0xdc, 0x77, 0x85, 0x00) X(0x48d7f0, 0xa1, 0x8c, 0x6b, 0x68, 0x00)                                 \
    X(0x48d810, 0xa1, 0xbc, 0x78, 0x85, 0x00) X(0x48d820, 0xa1, 0x74, 0x6b, 0x68, 0x00)

// ---- Assembly: thunks, stubs, spies and the sweep's caller ----------------------------------------------------------

// A thunk: `this` adjusted as the original does, then a jump to the game's function at `target` (whatever is installed
// there), every register but ecx kept.
#define THUNK(name, adjust, target)                                                                              \
    __asm__(".text\n.intel_syntax noprefix\n.globl " #name "\n.globl shadow_" #name "\n" #name ":\nshadow_" #name \
            ":\n" adjust "    sub esp, 4\n    push eax\n    push ecx\n    push edx\n    push " #target             \
            "\n    call game_at\n    add esp, 4\n    mov [esp+12], eax\n    pop edx\n    pop ecx\n    pop eax\n"    \
            "    ret\n.att_syntax prefix\n");                                                                      \
    extern char name[], shadow_##name[];                                                                         \
    static void *orig_##name;                                                                                    \
    static struct hook_stats stats_##name = {#name};
#define ADJ_VB "    sub ecx, [ecx-4]\n"
#define ADJ_VB_MW "    sub ecx, [ecx-4]\n    sub ecx, 0x5e4\n"
THUNK(ul2_pw_vt_60, ADJ_VB_MW, 0x46eb90)
THUNK(ul2_pw_vt_70, ADJ_VB, 0x48af30)
THUNK(ul2_pw_vt_80, ADJ_VB_MW, 0x46fa00)
THUNK(ul2_pw_vt_90, ADJ_VB_MW, 0x46f880)
THUNK(ul2_pw_vt_a0, ADJ_VB_MW, 0x46f000)
THUNK(ul2_pw_vt_b0, ADJ_VB_MW, 0x46eba0)
THUNK(ul2_pw_vt_c0, ADJ_VB_MW, 0x46ed30)
THUNK(ul2_pw_vt_d0, ADJ_VB_MW, 0x46eff0)
THUNK(ul2_pw_vt_e0, ADJ_VB_MW, 0x46ebe0)
THUNK(ul2_pw_vt_f0, ADJ_VB_MW, 0x46ec10)
THUNK(ul2_pw_vt_100, ADJ_VB_MW, 0x46ebd0)
THUNK(ul2_pw_vt_110, ADJ_VB_MW, 0x46f700)
THUNK(ul2_pw_vt_120, ADJ_VB_MW, 0x46f8c0)
THUNK(ul2_pw_vt_130, ADJ_VB_MW, 0x46f660)

// A constant stub.
#define STUB(name, body)                                                                                         \
    __asm__(".text\n.intel_syntax noprefix\n.globl " #name "\n.globl shadow_" #name "\n" #name ":\nshadow_" #name \
            ":\n" body ".att_syntax prefix\n");                                                                    \
    extern char name[], shadow_##name[];                                                                         \
    static void *orig_##name;                                                                                    \
    static struct hook_stats stats_##name = {#name};
#define ZERO_RET(n) "    xor eax, eax\n    ret " #n "\n"
#define B_RET(n) "    mov eax, 0xb\n    ret " #n "\n"
STUB(ul2_zero_4_51a0, ZERO_RET(4))
STUB(ul2_zero_4_5840, ZERO_RET(4))
STUB(ul2_zero_c_5850, ZERO_RET(0xc))
STUB(ul2_zero_4_5890, ZERO_RET(4))
STUB(ul2_zero_4_5ad0, ZERO_RET(4))
STUB(ul2_zero_c_5ae0, ZERO_RET(0xc))
STUB(ul2_zero_4_5af0, ZERO_RET(4))
STUB(ul2_zero_4_dad0, ZERO_RET(4))
STUB(ul2_zero_4_dae0, ZERO_RET(4))
STUB(ul2_b_4_6430, B_RET(4))
STUB(ul2_b_4_70d0, B_RET(4))
STUB(ul2_b_0_70e0, "    mov eax, 0xb\n    ret\n")
STUB(ul2_b_c_70f0, B_RET(0xc))
STUB(ul2_b_c_7100, B_RET(0xc))
STUB(ul2_b_c_7110, B_RET(0xc))
STUB(ul2_b_c_7120, B_RET(0xc))
STUB(ul2_b_4_93e0, B_RET(4))
STUB(ul2_one_10_6320, "    mov eax, 1\n    ret 0x10\n")
STUB(ul2_fwd_f8_98f0, "    mov eax, [ecx]\n    jmp DWORD PTR [eax+0xf8]\n")
STUB(ul2_eight_10_fb40, "    mov eax, 8\n    ret 0x10\n")
STUB(ul2_eight_14_2460, "    mov eax, 8\n    ret 0x14\n")
STUB(ul2_eight_14_2470, "    mov eax, 8\n    ret 0x14\n")
STUB(ul2_zero_8_d9c0, ZERO_RET(8))
STUB(ul2_zero_4_dfe0, ZERO_RET(4))

// The spies. spy_rec (cdecl: the spy's address, ecx, and where the return address lies) answers whether it recorded.
struct spy_rec {
    uint32_t fn, ecx, a[10];
};
static struct spy_rec spy_log[64];
static int spy_n, spy_on;
static pthread_t spy_thread;
uint32_t ul2_spy_answer;
// With spy_rel_first set, an address within 0x4000 above the first `this` of that function's calls (an object on the
// caller's own stack, whose place differs between the two runs) is recorded by its offset from there; with spy_seq on,
// each recorded answer is 1 while spy_seq counts down, then 0.
static uint32_t spy_rel_first, spy_rel_base;
static int spy_seq_on, spy_seq;
// With spy_mask_on, each recorded answer is chosen by the call's index: 0 where spy_zero_mask has its bit, else
// spy_ans_base + spy_ans_step × the index (pointers into the scratch, for the allocators). one_run clears it.
static int spy_mask_on;
static uint32_t spy_zero_mask, spy_ans_base, spy_ans_step;
static uint32_t rec_answer(int idx) {
    if (idx < 32 && (spy_zero_mask >> idx & 1)) return 0;
    return spy_ans_base + spy_ans_step * (uint32_t)idx;
}
static void (*spy_fake_ctor)(uint32_t obj);  // run on the object when spy_rel_first's call is recorded
static uint32_t spy_silent[4];  // spies that hand the call on without a record (the heap, whose addresses differ)
static int spy_silent_n;
static uint32_t spy_rel(uint32_t v) { return spy_rel_base && v - spy_rel_base < 0x4000 ? 0x7e000000u + (v - spy_rel_base) : v; }
__attribute__((used)) int ul2_spy_rec(uint32_t fn, uint32_t ecx, const uint32_t *ret, uint32_t nargs) {
    if (!spy_on || !pthread_equal(pthread_self(), spy_thread)) return 0;
    for (int i = 0; i < spy_silent_n; i++)
        if (spy_silent[i] == fn) return 0;
    if (spy_rel_first == fn && !spy_rel_base) {
        spy_rel_base = ecx;
        if (spy_fake_ctor) spy_fake_ctor(ecx);
    }
    if (spy_n < (int)(sizeof spy_log / sizeof spy_log[0])) {
        struct spy_rec *r = &spy_log[spy_n];
        memset(r, 0, sizeof *r);
        r->fn = fn;
        // (a cdecl callee, one that pops nothing yet takes arguments: ecx is whatever the caller left)
        uint32_t pop = nargs >> 8;
        nargs &= 0xff;
        // (and the window DC's get and release, 0x5ec690 and 0x5ec6f0, which take nothing)
        r->ecx = (pop == 0 && nargs) || fn == 0x64557f || fn == 0x645398 || fn == 0x5ec690 || fn == 0x5ec6f0 ? 0 : spy_rel(ecx);
        for (uint32_t i = 0; i < nargs && i < 10; i++) r->a[i] = spy_rel(ret[1 + i]);
    }
    spy_n++;
    if (spy_seq_on) ul2_spy_answer = spy_seq > 0 ? (spy_seq--, 1u) : 0u;
    if (spy_mask_on) ul2_spy_answer = rec_answer(spy_n - 1);
    return 1;
}
#define SPY(addr, pop, nargs)                                                                                  \
    __asm__(".text\n.intel_syntax noprefix\n.globl ul2_spy_" #addr "\nul2_spy_" #addr ":\n"                    \
            "    push ecx\n    push edx\n    push eax\n    push (" #nargs " + " #pop " * 256)\n    lea eax, [esp+16]\n    push eax\n" \
            "    push ecx\n    push " #addr "\n    call ul2_spy_rec\n    add esp, 16\n    test eax, eax\n"      \
            "    test eax, eax\n    pop eax\n    pop edx\n    pop ecx\n    jnz 1f\n    jmp DWORD PTR [ul2_spy_tramp_" #addr "]\n"  \
            "1:  mov eax, [ul2_spy_answer]\n    ret " #pop "\n.att_syntax prefix\n");                          \
    extern char ul2_spy_##addr[];                                                                              \
    void *ul2_spy_tramp_##addr;
// (the bytes each callee pops when a spy answers, and how many of its stack words are its arguments)
SPY(0x4834e0, 0, 0) SPY(0x4ad3b0, 0, 0) SPY(0x4ae790, 0, 0) SPY(0x4c4a70, 0, 0) SPY(0x48bd80, 0, 0) SPY(0x5d4dd0, 0, 0)
SPY(0x64557f, 0, 1) SPY(0x4837c0, 4, 1) SPY(0x4ad840, 4, 1) SPY(0x4ae760, 4, 1) SPY(0x4c4c70, 4, 1) SPY(0x48bf20, 4, 1)
SPY(0x4b3f20, 4, 1) SPY(0x50ef50, 0, 3) SPY(0x48af30, 0, 3) SPY(0x46fa00, 8, 2) SPY(0x46f880, 0, 3) SPY(0x46f000, 8, 2)
SPY(0x46eba0, 8, 2) SPY(0x46ed30, 8, 2) SPY(0x46ebe0, 8, 2) SPY(0x46ec10, 8, 2) SPY(0x46f700, 8, 2) SPY(0x46f8c0, 4, 1)
SPY(0x46f660, 8, 2) SPY(0x49fe40, 0, 0) SPY(0x4a0100, 0, 0) SPY(0x4a4060, 0, 0) SPY(0x5ee280, 0, 0) SPY(0x45d380, 0, 0)
SPY(0x5f7e90, 0, 0) SPY(0x5d7210, 0, 0) SPY(0x48bcd0, 4, 1) SPY(0x645398, 0, 1) SPY(0x60ec10, 4, 1) SPY(0x55b870, 0, 3)
SPY(0x55b760, 0, 3) SPY(0x591d60, 0, 4) SPY(0x5c2020, 0, 4) SPY(0x591e50, 0, 3) SPY(0x46af40, 0, 3) SPY(0x5dbd00, 0x10, 4) SPY(0x64558a, 0, 1)
SPY(0x530320, 0, 0) SPY(0x600860, 0, 0) SPY(0x601bf0, 0x18, 6) SPY(0x602600, 8, 2) SPY(0x600f00, 0, 0) SPY(0x5fa870, 0, 0)
SPY(0x406910, 0, 0) SPY(0x608e10, 0, 0) SPY(0x402970, 0, 0) SPY(0x401060, 0, 0) SPY(0x5e3820, 0, 0) SPY(0x607da0, 0, 0)
SPY(0x607040, 0, 0) SPY(0x5d45b0, 0, 0) SPY(0x645460, 0, 2)
SPY(0x62b870, 8, 2) SPY(0x5edcd0, 0, 0) SPY(0x5ed9d0, 4, 1) SPY(0x5d5890, 0, 0) SPY(0x609f20, 0, 0) SPY(0x4c3a40, 0, 0)
SPY(0x47a890, 0x10, 4) SPY(0x644ef2, 0, 1) SPY(0x5fa830, 0, 0) SPY(0x629210, 0, 0) SPY(0x614f30, 0, 0) SPY(0x60e7c0, 0, 0)
SPY(0x5d7a10, 0x10, 4) SPY(0x5d7a30, 0x10, 4) SPY(0x5d7ae0, 0x10, 4) SPY(0x5d5b80, 0, 0) SPY(0x5ebd80, 0x24, 9)
SPY(0x5f1820, 0, 2) SPY(0x5ed7d0, 8, 2) SPY(0x5de8f0, 4, 1) SPY(0x5f2c60, 0, 0) SPY(0x5fe460, 0, 0) SPY(0x5ec690, 0, 0)
SPY(0x646ed0, 0, 2) SPY(0x5e3503, 0, 0) SPY(0x5ec6f0, 0, 0) SPY(0x5e3563, 4, 1) SPY(0x5d9be0, 0x1c, 7) SPY(0x5d4e40, 0, 0) SPY(0x5ec680, 0x24, 9)
SPY(0x5d7030, 0, 0) SPY(0x5eef60, 8, 2) SPY(0x5d7670, 0x10, 4) SPY(0x5d7de0, 0x10, 4) SPY(0x5d7470, 0, 0) SPY(0x5db450, 8, 2)
SPY(0x5d4680, 4, 1) SPY(0x5d4510, 0, 1)

// hcall(fn, ecx, n, args, &popped, &ecx_after): calls fn with ecx and n stack words (args[0] nearest), answers eax, and
// stores the bytes the callee popped and ecx as the callee left it (a thunk to a lone `ret n`, or to a spy, leaves the
// `this` it passed on).
__asm__(".text\n.intel_syntax noprefix\nul2_hcall:\n"
        "    push ebp\n    mov ebp, esp\n    push esi\n    push edi\n    push ebx\n    mov esi, esp\n"
        "    mov ecx, [ebp+16]\n    mov edx, [ebp+20]\n"
        "2:  test ecx, ecx\n    jz 3f\n    push DWORD PTR [edx+ecx*4-4]\n    dec ecx\n    jmp 2b\n"
        "3:  mov edi, esp\n    mov ecx, [ebp+12]\n    call DWORD PTR [ebp+8]\n"
        "    mov ebx, [ebp+28]\n    mov [ebx], ecx\n"
        "    mov edx, esp\n    sub edx, edi\n    mov ecx, [ebp+24]\n    mov [ecx], edx\n"
        "    mov esp, esi\n    pop ebx\n    pop edi\n    pop esi\n    pop ebp\n    ret\n.att_syntax prefix\n");
uint32_t ul2_hcall(const void *fn, uint32_t ecx, int n, const uint32_t *args, int32_t *popped, uint32_t *ecx_after);

// ---- More code nothing calls in 0x480000-0x4dffff (lane DA) ---------------------------------------------------------
//
// None of these is referred to by any code, vtable or table of the executable (a byte scan finds no reference; coverage.py
// sees them only by the padding before them). They call what they call by its game address, where the spies sit.

// WorldWin's four (worldwin.c).
void UL_THIS worldwin_show_map_2(void *ww);
void UL_THIS worldwin_show_world_2(void *ww);
void worldwin_video_rect(void);
void UL_THIS worldwin_redraw_update_2(void *ww, int x, int y);

// 0x4c4d70, 0x4c4db0, 0x4c4cb0, 0x4c4d10: an abstract class after WorldWin's code (vtable 0x66e098, every slot the C
// runtime's _purecall), kept on a list whose ends are the words 0x90d944 (first) and 0x90d948 (last): the flags at +4
// (bit 1: on the list), the previous item at +0x18 and the next at +0x1c. Nothing constructs one; the destructor is
// reached only from two exception-unwinding funclets (0x659ea3, 0x659eb5).
enum { ITEM_VTABLE = 0x66e098, ITEM_FIRST = 0x90d944, ITEM_LAST = 0x90d948 };
void *UL_THIS item_ctor(uint8_t *o) {
    U32(o, 0) = game_va(ITEM_VTABLE);
    U32(o, 4) = 0;  // (a memset of 4 bytes in the original)
    U32(o, 0xc) = 0;
    U32(o, 0x18) = 0;
    U32(o, 0x1c) = 0;
    U32(o, 0x10) = 0;
    U32(o, 0x14) = 0;
    U32(o, 8) = 0x7f;
    return o;
}
// The destructor: the vtable set back, and the object at +0x14, if any, told through its slot 0x10 (a tail jump, so
// its answer is the destructor's; with none, eax is what the caller left).
uint32_t UL_THIS item_dtor(uint8_t *o) {
    U32(o, 0) = game_va(ITEM_VTABLE);
    uint8_t *p = (uint8_t *)(uintptr_t)U32(o, 0x14);
    if (!p) return 0;
    return ((t0_fn)(uintptr_t)U32((void *)(uintptr_t)U32(p, 0), 0x10))(p);
}
// Appended at the list's end unless it has a neighbour already; answers 0. (Each word is read back from the object
// after the writes before it, as the original does, which matters only for an item linked to itself.)
#define PTR(v) ((uint8_t *)(uintptr_t)(v))
uint32_t UL_THIS item_append(uint8_t *o) {
    if (U32(o, 0x1c) || U32(o, 0x18)) return 0;
    uint32_t *first = game_at(ITEM_FIRST), *last = game_at(ITEM_LAST), self = (uint32_t)(uintptr_t)o;
    if (!*last) {
        *first = self;
        *last = self;
        U32(o, 0x1c) = 0;
        U32(o, 0x18) = 0;
    } else {
        U32(o, 0x18) = *last;
        *last = self;
        U32(PTR(U32(o, 0x18)), 0x1c) = self;
        U32(o, 0x1c) = 0;
    }
    U32(o, 4) |= 2;
    return 0;
}
// Taken off the list, if on it (flag bit 1); answers 0.
uint32_t UL_THIS item_remove(uint8_t *o) {
    if (!(o[4] & 2)) return 0;
    if (U32(o, 0x18)) U32(PTR(U32(o, 0x18)), 0x1c) = U32(o, 0x1c);
    else U32(game_at(ITEM_FIRST), 0) = U32(o, 0x1c);
    if (U32(o, 0x1c)) U32(PTR(U32(o, 0x1c)), 0x18) = U32(o, 0x18);
    else U32(game_at(ITEM_LAST), 0) = U32(o, 0x18);
    o[4] &= 0xfd;
    U32(o, 0x1c) = 0;
    U32(o, 0x18) = 0;
    return 0;
}

// ReportIf's panel closings that nothing calls (report, 0x4a3950, has its own inline copies; reportif.c): each closes
// the list boxes (0x609f20) and hides the windows (vtable slot 8) its panel opened.
static void vhide(uint8_t *w) { ((t0_fn)(uintptr_t)U32(PTR(U32(w, 0)), 8))(w); }
// 0x4a8470: the labs panel's.
void UL_THIS reportif_close_labs(uint8_t *r) {
    c0(0x609f20, r + 0xa2d0);
    vhide(r + 0xba0c);
    vhide(r + 0xc558);
}
// 0x4a9020: the energy panel's (the first list box is a global one, 0x87be84).
void UL_THIS reportif_close_energy(uint8_t *r) {
    c0(0x609f20, game_at(0x87be84));
    c0(0x609f20, r + 0xa2d0);
    c0(0x609f20, r + 0xae24);
}
// 0x4aa930: the projects panel's, unless the report shown (+8) is 4 or 5: the world map's windows hidden (hide_all) and
// the two global windows at 0x7b39e8 and 0x7b4534.
void UL_THIS reportif_close_projects(uint8_t *r) {
    if (I32(r, 8) == 4 || I32(r, 8) == 5) return;
    c0(0x4c3a40, game_at(0x8e9f60));
    for (uint32_t w = 0x7b39e8; w <= 0x7b4534; w += 0xb4c) vhide(game_at(w));
}
// 0x4abe30: the security panel's.
void UL_THIS reportif_close_security(uint8_t *r) {
    vhide(r + 0x1bf9c);
    vhide(r + 0x1d634);
    vhide(r + 0x1cae8);
}
// 0x4ac980: the intel panel's.
void UL_THIS reportif_close_intel(uint8_t *r) {
    c0(0x609f20, r + 0xa2d0);
    c0(0x609f20, r + 0xae24);
}

// 0x481d10: the network set-up window's close (netsetup.c's object; its destructor inlines the same steps): the two
// settings blocks freed and cleared, the two seat words set to -1, the members closed (the list's spot 0xd34, the
// StringBox 0xd40, the edit line 0x38e0, the check box 0x4454) and the window at 0x4f7c told through its slot 0x168.
void UL_THIS netsetup_close(uint8_t *w) {
    void (*crt_free)(uint32_t) = (void (*)(uint32_t))game_at(0x644ef2);
    if (U32(w, 0x772c)) {
        crt_free(U32(w, 0x772c));
        U32(w, 0x772c) = 0;
    }
    if (U32(w, 0x7730)) {
        crt_free(U32(w, 0x7730));
        U32(w, 0x7730) = 0;
    }
    I32(w, 0x761c) = -1;
    I32(w, 0x7620) = -1;
    c0(0x5fa830, w + 0xd34);
    c0(0x629210, w + 0xd40);
    c0(0x614f30, w + 0x38e0);
    c0(0x60e7c0, w + 0x4454);
    ((t0_fn)(uintptr_t)U32(PTR(U32(w, 0x4f7c)), 0x168))(w + 0x4f7c);
}

// 0x4cd060: in a network game (0x93f660), the main NetMsg (0x805338) shows the label 0x687fdc for 5000 ms.
void net_notice(void) {
    if (!*(int32_t *)game_at(0x93f660)) return;
    ((void(UL_THIS *)(void *, void *, int, int, int))game_at(0x47a890))(game_at(0x805338), game_at(0x687fdc), 5000, 0, 0);
}

// 0x4c5f70: soundx.dll let go: the loaded flag 0x90db7c cleared, the library freed (FreeLibrary) and its handle
// 0x90db78 cleared if there is one, and the entry table's 11 words cleared.
void sound_lib_free(void) {
    uint32_t h = U32(game_at(0x90db78), 0);
    U32(game_at(0x90db7c), 0) = 0;
    if (h) {
        (*(int(STD **)(uint32_t))game_at(0x669128))(h);
        U32(game_at(0x90db78), 0) = 0;
    }
    memset(game_at(0x90db24), 0, 11 * 4);
}

// 0x4c7080: a Wave's method (one argument, not used) that walks the chain of +0x3c links to its end and answers 1.
uint32_t UL_THIS wave_chain_end(uint8_t *w, uint32_t unused) {
    (void)unused;
    for (uint8_t *p = PTR(U32(w, 0x3c)); p; p = PTR(U32(p, 0x3c))) {
    }
    return 1;
}

// 0x4c8410: the base sound's constructor (vtable 0x66e444): +4 = 0x7f, +8 = 0, 0x24 bytes from +0xc cleared, +0x30 = 0.
void *UL_THIS sound_base_ctor(uint8_t *o) {
    U32(o, 0) = game_va(0x66e444);
    U32(o, 4) = 0x7f;
    U32(o, 8) = 0;
    memset(o + 0xc, 0, 0x24);
    U32(o, 0x30) = 0;
    return o;
}
// 0x4c8450: the base sound's destructor, the vtable set back (reached only from exception-unwinding funclets).
void UL_THIS sound_base_dtor(uint8_t *o) { U32(o, 0) = game_va(0x66e444); }


// 0x4c63d0: a sound taken off the loaded list (first 0x90db20, last 0x90db1c; the flags at +0x40, bit 1 on the list,
// the previous at +0x44, the next at +0x48): item_remove's shape at other offsets. Nothing calls it (soundeng.c inlines
// its body as unlink_sound, where the original inlines it); it starts with a 4-byte test and a short jump.
uint32_t UL_THIS sound_list_remove(uint8_t *o) {
    if (!(o[0x40] & 2)) return 0;
    if (U32(o, 0x44)) U32(PTR(U32(o, 0x44)), 0x48) = U32(o, 0x48);
    else U32(game_at(0x90db20), 0) = U32(o, 0x48);
    if (U32(o, 0x48)) U32(PTR(U32(o, 0x48)), 0x44) = U32(o, 0x44);
    else U32(game_at(0x90db1c), 0) = U32(o, 0x44);
    uint32_t flags = U32(o, 0x40) & ~2u;
    U32(o, 0x48) = 0, U32(o, 0x40) = flags, U32(o, 0x44) = 0;
    return 0;
}

// ---- Code nothing calls in 0x5c0000-0x5effff (lane DA) --------------------------------------------------------------
//
// The toolkit's functions that no code, vtable or table refers to (coverage.py finds them by the padding before them),
// checked here the same way, by spies and recorder vtables and import slots.

// 0x5c98f0 (debugwin.c's class): a tail jump to the vtable's slot 0xf8 (STUB ul2_fwd_f8_98f0, with the stubs). The
// constant stubs here: 0x5dfb40 (`mov eax, 8; ret 0x10`), 0x5e2460 and 0x5e2470 (`mov eax, 8; ret 0x14`), 0x5ed9c0
// (`xor eax, eax; ret 8`) and 0x5edfe0 (`xor eax, eax; ret 4`).

#define VSLOT(o, off) ((void *)(uintptr_t)U32(PTR(U32((o), 0)), (off)))

// 0x5d5470, 0x5d54a0, 0x5d54d0 (graphicwin.c's class): a GraphicWin's four arguments handed to its Buffer's (at 0x444)
// picture methods 0x5d7a10, 0x5d7a30 and 0x5d7ae0 (bufimg.c).
typedef uint32_t(UL_THIS *t4_fn)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
uint32_t UL_THIS gw_pic_a(uint8_t *w, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return ((t4_fn)game_at(0x5d7a10))(w + 0x444, a, b, c, d); }
uint32_t UL_THIS gw_pic_b(uint8_t *w, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return ((t4_fn)game_at(0x5d7a30))(w + 0x444, a, b, c, d); }
uint32_t UL_THIS gw_pic_c(uint8_t *w, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return ((t4_fn)game_at(0x5d7ae0))(w + 0x444, a, b, c, d); }

// 0x5d5b70: a jump to 0x5d5b80.
uint32_t UL_THIS gw_thunk_5b80(uint8_t *w) { return c0(0x5d5b80, w); }

// 0x5d6380 and 0x5d63b0 (cdecl hwnd, a, b, c): the GraphicWin a window handle keeps (GetWindowLongA -21) told through
// its slot 0x40 or 0x154; 0 when the handle keeps none. 0x5d6380 passes (a, b, c, 0), 0x5d63b0 (a, b, c).
typedef uint32_t(STD *get_long_fn)(uint32_t, int);
static uint8_t *hwnd_object(uint32_t hwnd) { return PTR((*(get_long_fn *)game_at(0x66934c))(hwnd, -21)); }
uint32_t gw_hwnd_40(uint32_t hwnd, uint32_t a, uint32_t b, uint32_t c) {
    uint8_t *o = hwnd_object(hwnd);
    if (!o) return 0;
    return ((t4_fn)(uintptr_t)U32(PTR(U32(o, 0)), 0x40))(o, a, b, c, 0);
}
typedef uint32_t(UL_THIS *t3_fn)(void *, uint32_t, uint32_t, uint32_t);
uint32_t gw_hwnd_154(uint32_t hwnd, uint32_t a, uint32_t b, uint32_t c) {
    uint8_t *o = hwnd_object(hwnd);
    if (!o) return 0;
    return ((t3_fn)(uintptr_t)U32(PTR(U32(o, 0)), 0x154))(o, a, b, c);
}
// 0x5d6350 (cdecl hwnd, a, b, c): the same through slot 0x11c (a, b, c).
uint32_t gw_hwnd_11c(uint32_t hwnd, uint32_t a, uint32_t b, uint32_t c) {
    uint8_t *o = hwnd_object(hwnd);
    if (!o) return 0;
    return ((t3_fn)(uintptr_t)U32(PTR(U32(o, 0)), 0x11c))(o, a, b, c);
}
// 0x5d5590: the window sized to the screen (its slot 0xc with the screen's width and height, 0x9b7b1c and 0x9b7b20,
// and 0; that slot's error answered), moved to (0, 0) (0x5ed7d0) and its Buffer synced to the palette; 0.
uint32_t UL_THIS gw_fit_screen(uint8_t *w) {
    uint32_t r = ((t3_fn)VSLOT(w, 0xc))(w, U32(game_at(0x9b7b1c), 0), U32(game_at(0x9b7b20), 0), 0);
    if (r) return r;
    ((uint32_t(UL_THIS *)(void *, int32_t, int32_t))game_at(0x5ed7d0))(w, 0, 0);
    c1(0x5de8f0, w + 0x444, U32(game_at(0x9b8180), 0));
    return 0;
}
// 0x5d5c50 (stdcall hwnd, msg, wparam, lparam): the child windows' procedure: WM_SIZE goes to the GraphicWin's slot
// 0x11c (wparam and the two signed halves of lparam), WM_SETCURSOR to its slot 0x154 (wparam and the unsigned halves),
// both answering 0 without one (WM_SIZE always); anything else to the game's window procedure 0x5f0650
// (CallWindowProcA).
uint32_t STD gw_child_proc(uint32_t hwnd, uint32_t msg, uint32_t wp, uint32_t lp) {
    if (msg == 5) {
        uint8_t *o = hwnd_object(hwnd);
        if (o) ((t3_fn)(uintptr_t)U32(PTR(U32(o, 0)), 0x11c))(o, wp, (uint32_t)(int16_t)lp, (uint32_t)(int16_t)(lp >> 16));
        return 0;
    }
    if (msg == 0x20) {
        uint8_t *o = hwnd_object(hwnd);
        if (!o) return 0;
        return ((t3_fn)(uintptr_t)U32(PTR(U32(o, 0)), 0x154))(o, wp, lp & 0xffff, lp >> 16);
    }
    typedef uint32_t(STD * cwp_fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    return (*(cwp_fn *)game_at(0x6692ac))(game_va(0x5f0650), hwnd, msg, wp, lp);
}

// The GraphicWin's eleven frame sprites (0x9cc..0x9f4) in the order the defaults (0x9b3394..0x9b33bc) are copied.
static const uint16_t frame_from_default[11][2] = {{0x9cc, 0}, {0x9d4, 8}, {0x9d0, 4}, {0x9d8, 0xc}, {0x9e8, 0x10}, {0x9e4, 0x14},
                                                   {0x9dc, 0x18}, {0x9e0, 0x1c}, {0x9ec, 0x24}, {0x9f0, 0x20}, {0x9f4, 0x28}};
// 0x5d6ec0: a framed window's (flags 0x30000000) sprites set to the defaults.
void UL_THIS gw_default_frame(uint8_t *w) {
    if (!(U32(w, 0x98) & 0x30000000)) return;
    for (int i = 0; i < 11; i++) U32(w, frame_from_default[i][0]) = U32(game_at(0x9b3394), frame_from_default[i][1]);
}
// 0x5d68c0 (one argument, an array of eleven sprites): the frame's sprites taken from it and, when the four needed ones
// are set (flag 0x10: the top-left, top-right, bottom-left and bottom-right corners; else the side pieces 0x9ec, 0x9f0
// with 0x9d0, 0x9d8), the frame's least size (0x134, 0x138) worked out from their widths (+0x18) and heights (+0x1c).
static const uint16_t frame_from_array[11][2] = {{0x9cc, 0}, {0x9d4, 4}, {0x9d0, 8}, {0x9d8, 0xc}, {0x9e8, 0x10}, {0x9dc, 0x14},
                                                 {0x9e0, 0x18}, {0x9e4, 0x1c}, {0x9ec, 0x24}, {0x9f0, 0x28}, {0x9f4, 0x20}};
void UL_THIS gw_set_frame(uint8_t *w, const uint8_t *sprites) {
    if (!sprites) return;
    for (int i = 0; i < 11; i++) U32(w, frame_from_array[i][0]) = U32(sprites, frame_from_array[i][1]);
    uint32_t a_off = w[0x98] & 0x10 ? 0x9cc : 0x9ec, b_off = w[0x98] & 0x10 ? 0x9d4 : 0x9f0;
    uint8_t *a = PTR(U32(w, a_off)), *b, *c, *d;
    if (!a) return;
    if (!(b = PTR(U32(w, b_off)))) return;
    if (!(c = PTR(U32(w, 0x9d0)))) return;
    if (!(d = PTR(U32(w, 0x9d8)))) return;
    int32_t x = I32(a, 0x18) + I32(b, 0x18), x2 = I32(d, 0x18) + I32(c, 0x18);
    I32(w, 0x134) = x;
    if (x <= x2) x = x2;
    I32(w, 0x134) = x;
    int32_t y = I32(PTR(U32(w, a_off)), 0x1c) + I32(c, 0x1c), y2 = I32(d, 0x1c) + I32(b, 0x1c);
    I32(w, 0x138) = y;
    if (y <= y2) y = y2;
    I32(w, 0x138) = y;
}

// 0x5d8360: the word 0x9b3a54 cleared.
void clear_9b3a54(void) { U32(game_at(0x9b3a54), 0) = 0; }

// 0x5e35d0 and 0x5e35f0: the constructor and destructor of the ten 0x30-byte objects at 0x9b37e0 (statinit_list.h's
// vector there): nine words cleared; the constructor answers the object, the destructor 0.
void *UL_THIS nine_ctor(uint8_t *o) {
    memset(o, 0, 9 * 4);
    return o;
}
uint32_t UL_THIS nine_dtor(uint8_t *o) {
    memset(o, 0, 9 * 4);
    return 0;
}

// 0x5ec630 (thiscall rect, a, b, c, d, e): Win_init from a rectangle: 3 without one, else Win_init (0x5ebd80) with the
// rectangle's left, top, width and height and the five arguments.
uint32_t UL_THIS win_init_rect(uint8_t *w, const int32_t *r, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) {
    if (!r) return 3;
    typedef uint32_t(UL_THIS * init_fn)(void *, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    return ((init_fn)game_at(0x5ebd80))(w, r[0], r[1], r[2] - r[0], r[3] - r[1], a, b, c, d, e);
}
// 0x5ec780 (one argument, a cursor): 7 for a cursor whose first word is 0; else the window's cursor words set (0x188 and
// 0x198 cleared, 0x194 the cursor) and the software cursor updated (0x5f1820(0, 1)); 0.
uint32_t UL_THIS win_set_cursor_2(uint8_t *w, uint32_t *cur) {
    if (cur && !*cur) return 7;
    U32(w, 0x188) = 0;
    U32(w, 0x194) = (uint32_t)(uintptr_t)cur;
    U32(w, 0x198) = 0;
    ((void (*)(int, int))game_at(0x5f1820))(0, 1);
    return 0;
}
// 0x5ed700: the window centred over its owner (+0xc4) by Win_move (0x5ed7d0): 1 without an owner, 7 when the owner's
// rectangle (0x14c) is empty (IsRectEmpty).
uint32_t UL_THIS win_center_owner(uint8_t *w) {
    uint8_t *p = PTR(U32(w, 0xc4));
    if (!p) return 1;
    int32_t r[4];
    memcpy(r, p + 0x14c, 16);
    if ((*(int(STD **)(const int32_t *))game_at(0x66933c))(r)) return 7;
    int32_t y = ((I32(p, 0x158) - I32(p, 0x150) - I32(w, 0x158) + I32(w, 0x150)) >> 1) + r[1];
    int32_t x = ((I32(p, 0x154) - I32(w, 0x154) + I32(w, 0x14c) - I32(p, 0x14c)) >> 1) + r[0];
    return ((uint32_t(UL_THIS *)(void *, int32_t, int32_t))game_at(0x5ed7d0))(w, x, y);
}
// 0x5edff0 (thiscall a, b, c, d): SetRect on a rectangle of its own frame, (a, b) to (a + c, b + d), which is then
// dropped; answers SetRect's answer.
uint32_t UL_THIS win_rect_dropped(uint8_t *w, int32_t a, int32_t b, int32_t c, int32_t d) {
    (void)w;
    int32_t r[4];
    return (*(uint32_t(STD **)(int32_t *, int32_t, int32_t, int32_t, int32_t))game_at(0x669274))(r, a, b, a + c, b + d);
}

// 0x5ee460: an event of the window's (no argument): it becomes the event window (0x9b7ab8), its callback (0x404) runs, its slot
// 0x38, and the window at 0x18, unless its slot 0x5c answers non-zero, is told through its slot 0x1c.
typedef uint32_t(UL_THIS *v0_fn)(void *);
typedef uint32_t(UL_THIS *v2_fn)(void *, uint32_t, uint32_t);
static void notify_parent(uint8_t *p) {
    if (p && !((v0_fn)VSLOT(p, 0x5c))(p)) ((v0_fn)VSLOT(p, 0x1c))(p);
}
void UL_THIS win_event_460(uint8_t *w) {
    U32(game_at(0x9b7ab8), 0) = (uint32_t)(uintptr_t)w;
    if (U32(w, 0x404)) ((void (*)(void))(uintptr_t)U32(w, 0x404))();
    ((v0_fn)VSLOT(w, 0x38))(w);
    notify_parent(PTR(U32(w, 0x18)));
}
// 0x5ee4a0 (a, b): unless the window is closed (0x200000) or hidden (0x9c bit 8), slot 0x3c (a) when b is 0, else slot
// 0x78 (a).
uint32_t UL_THIS win_event_4a0(uint8_t *w, uint32_t a, uint32_t b) {
    if ((U32(w, 0x98) & 0x200000) || (w[0x9c] & 8)) return 0;
    return ((t1_fn)VSLOT(w, b ? 0x78 : 0x3c))(w, a);
}
// 0x5ee4d0, 0x5ee570, 0x5ee610, 0x5ee6b0 (x, y, double): a mouse button's event, unless closed or hidden: a single
// press makes the window the event window, runs its callback (cdecl x, y) and its slot, then tells a window it keeps
// (unless that one's slot 0x5c answers non-zero) through its slot 0x1c; a double click goes to another slot and window.
static void win_button_event(uint8_t *w, uint32_t x, uint32_t y, uint32_t dbl, uint32_t cb, uint32_t slot, uint32_t keep,
                             uint32_t slot2, uint32_t keep2) {
    if ((U32(w, 0x98) & 0x200000) || (w[0x9c] & 8)) return;
    if (!dbl) {
        U32(game_at(0x9b7ab8), 0) = (uint32_t)(uintptr_t)w;
        if (U32(w, cb)) ((void (*)(uint32_t, uint32_t))(uintptr_t)U32(w, cb))(x, y);
        ((v2_fn)VSLOT(w, slot))(w, x, y);
        notify_parent(PTR(U32(w, keep)));
    } else {
        ((v2_fn)VSLOT(w, slot2))(w, x, y);
        notify_parent(PTR(U32(w, keep2)));
    }
}
void UL_THIS win_button_4d0(uint8_t *w, uint32_t x, uint32_t y, uint32_t d) { win_button_event(w, x, y, d, 0x408, 0x44, 0x1c, 0x7c, 0x4c); }
void UL_THIS win_button_570(uint8_t *w, uint32_t x, uint32_t y, uint32_t d) { win_button_event(w, x, y, d, 0x40c, 0x70, 0x44, 0x98, 0x68); }
void UL_THIS win_button_610(uint8_t *w, uint32_t x, uint32_t y, uint32_t d) { win_button_event(w, x, y, d, 0x410, 0x74, 0x48, 0x9c, 0x6c); }
void UL_THIS win_button_6b0(uint8_t *w, uint32_t x, uint32_t y, uint32_t d) { win_button_event(w, x, y, d, 0x414, 0x4c, 0x20, 0x80, 0x50); }

// 0x5d5b80 (reached by the jump at 0x5d5b70): the window's Buffer copied to the screen a row at a time, the rows in the
// order of a shift register (taps from the table 0x696b6c, indexed by the height's bit length, 0x628ab0), each row
// below the height copied (BitBlt, SRCCOPY); row 0 never is. The Buffer is synced to the palette first; without the
// window's DC nothing is drawn, and without the Buffer's the DC is given back at once.
void UL_THIS gw_dissolve(uint8_t *w) {
    uint8_t *buf = w + 0x444;
    c1(0x5de8f0, buf, U32(game_at(0x9b8180), 0));
    c0(0x5f2c60, w);
    c0(0x5fe460, PTR(U32(game_at(0x9b8180), 0)));
    uint32_t dc = ((uint32_t (*)(void))game_at(0x5ec690))();
    if (!dc) return;
    uint32_t src = c0(0x5e3503, buf);
    if (!src) {
        ((void (*)(void))game_at(0x5ec6f0))();
        return;
    }
    int32_t height = -I32(w, 0x4c8), width = I32(w, 0x4c4);
    uint32_t taps = U32(game_at(0x696b6c), 4 * ((int (*)(int))game_at(0x628ab0))(height));
    typedef int(STD * blt_fn)(uint32_t, int, int, int, int, uint32_t, int, int, uint32_t);
    uint32_t row = 1;
    do {
        if ((int32_t)row < height) (*(blt_fn *)game_at(0x669054))(dc, 0, (int)row, width, 1, src, 0, (int)row, 0xcc0020);
        row = row & 1 ? row >> 1 : (row >> 1) ^ taps;
    } while (row != 1);
    ((void (*)(void))game_at(0x5ec6f0))();
    c1(0x5e3563, buf, 1);
}

// 0x5d50f0 (nine arguments, as Win_init's, 0x5ec680): a GraphicWin set up: its parts reset (0x5d4e40), a framed window
// (flags 0x30000000) given the default frame sprites, the window made (0x5ec680; its error answered), then the Buffer's
// owner set, the frame's sprites laid out (0x5d7030), the client size worked out (0x5eef60 on the arguments' own slots;
// with flag 0x800 the screen's border width 0x9b8dd4 is added for frame bits 8 and 4 instead), and the Buffer made at
// that size (0x5d7670; its error answered) and synced to the palette; 0.
uint32_t UL_THIS gw_init_9(uint8_t *w, uint32_t a1, uint32_t a2, int32_t a3, int32_t a4, uint32_t a5, uint32_t flags,
                           uint32_t a7, uint32_t a8, uint32_t a9) {
    c0(0x5d4e40, w);
    if (flags & 0x30000000)  // (gw_default_frame's copy, tested on the argument)
        for (int i = 0; i < 11; i++) U32(w, frame_from_default[i][0]) = U32(game_at(0x9b3394), frame_from_default[i][1]);
    typedef uint32_t(UL_THIS * init9_fn)(void *, uint32_t, uint32_t, int32_t, int32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                         uint32_t);
    uint32_t r = ((init9_fn)game_at(0x5ec680))(w, a1, a2, a3, a4, a5, flags, a7, a8, a9);
    if (r) return r;
    U32(w, 0x448) = (uint32_t)(uintptr_t)w;
    c0(0x5d7030, w);
    if (!(flags & 0x800)) {
        ((uint32_t(UL_THIS *)(void *, int32_t *, int32_t *))game_at(0x5eef60))(w, &a3, &a4);
    } else {
        int32_t border = *(int32_t *)game_at(0x9b8dd4);
        if (w[0x98] & 8) a3 += border;
        if (w[0x98] & 4) a4 += border;
    }
    r = ((uint32_t(UL_THIS *)(void *, int32_t, int32_t, uint32_t, uint32_t))game_at(0x5d7670))(w + 0x444, a3, a4, 0, 0);
    if (r) return r;
    c1(0x5de8f0, w + 0x444, U32(game_at(0x9b8180), 0));
    return 0;
}

// 0x5d7f20 (four arguments): a picture file read through a Buffer of its own frame (constructor 0x5d7210, read
// 0x5d7de0 with the four arguments, close 0x5d7470 and its font member's 0x5fa870); answers the read's answer, or 0.
uint32_t UL_THIS gw_pcx_probe(uint8_t *w, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    (void)w;
    uint8_t buf[0x588] __attribute__((aligned(4)));
    c0(0x5d7210, buf);
    uint32_t r = ((t4_fn)game_at(0x5d7de0))(buf, a, b, c, d);
    U32(buf, 0) = 0x66fdbc;
    c0(0x5d7470, buf);
    c0(0x5fa870, buf + 0x4b0);
    return r;
}

// 0x5dab90 (one argument, a colour): the Buffer's text colour set (SetTextColor with 0x10ff0000 | the colour's low
// half) on its DC, taken for the call: the DIB's (0x64) when there is no DirectDraw surface (0x58), else the surface's
// GetDC (slot 0x44; a failure goes to the Buffer's slot 4), counted in 0x68 and given back (ReleaseDC, slot 0x68) when
// the count runs out. A Buffer with a surface pointer at 0x50 is first told through its slot 4.
void UL_THIS buffer_text_colour(uint8_t *b, uint32_t colour) {
    if (U32(b, 0x50)) ((v0_fn)VSLOT(b, 4))(b);
    uint8_t *surf = PTR(U32(b, 0x58));
    uint32_t *dc = (uint32_t *)(b + 0x60);
    if (!surf) {
        *dc = U32(b, 0x64);
        U32(b, 0x68)++;
    } else if (*dc) {
        U32(b, 0x68)++;
    } else {
        if (((uint32_t(STD *)(void *, uint32_t *))(uintptr_t)(U32(PTR(U32(surf, 0)), 0x44)))(surf, dc)) ((v0_fn)VSLOT(b, 4))(b);
        U32(b, 0x68)++;
    }
    if (!*dc) return;
    if (colour != U32(b, 0x50c)) {
        (*(uint32_t(STD **)(uint32_t, uint32_t))game_at(0x6690b0))(*dc, (colour & 0xffff) | 0x10ff0000);
        U32(b, 0x50c) = colour;
    }
    surf = PTR(U32(b, 0x58));
    if (!surf) {
        if (--I32(b, 0x68) <= 0) *dc = 0, U32(b, 0x68) = 0;
        return;
    }
    int32_t n = --I32(b, 0x68);
    if (!*dc || n > 0) return;
    if (((uint32_t(STD *)(void *, uint32_t))(uintptr_t)(U32(PTR(U32(surf, 0)), 0x68)))(surf, *dc)) ((v0_fn)VSLOT(b, 4))(b);
    U32(b, 0x68) = 0;
    *dc = 0;
}

// 0x5db400 (font, a, b): the text writer 0x5db450 (a, b) run with the font words 0x52c..0x534 replaced for the call by
// the font (and two zeros) when it is given and its third word is set; the words put back; answers the writer's answer.
uint32_t UL_THIS buffer_write_with_font(uint8_t *b, uint8_t *font, uint32_t x, uint32_t y) {
    uint32_t keep[3] = {U32(b, 0x52c), U32(b, 0x530), U32(b, 0x534)};
    if (font && U32(font, 8)) U32(b, 0x52c) = (uint32_t)(uintptr_t)font, U32(b, 0x530) = 0, U32(b, 0x534) = 0;
    uint32_t r = ((uint32_t(UL_THIS *)(void *, uint32_t, uint32_t))game_at(0x5db450))(b, x, y);
    U32(b, 0x52c) = keep[0], U32(b, 0x530) = keep[1], U32(b, 0x534) = keep[2];
    return r;
}

// 0x5e07a0 (x1, y1, x2, y2, colour): a line drawn into the Buffer's pixels (0x50: the DIB's 0x54 when there is no
// DirectDraw surface 0x58, else the surface locked, slot 0x64, its pitch to 0x4a8), the lock counted in 0x6c and let go
// (slot 0x80) when the count runs out. The original's quirks are kept: the clip rectangle (0x20..0x2c) is tested only
// for a line going down (y1 < y2), and only as a whole line in or out; a line with y1 >= y2 is drawn wherever it goes;
// a flat line (more across than down) draws runs of dx / dy + 1 bytes always rightwards, one run per row, and divides
// by zero when dy is 0; a steep one steps by Bresenham's error. A null pixel pointer writes nothing.
void UL_THIS buffer_line_5e07a0(uint8_t *b, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t colour) {
    int32_t err = 0;
    uint8_t *bits;
    if (!U32(b, 0x58)) {
        U32(b, 0x50) = U32(b, 0x54);
        if (!U32(b, 0x50)) return;
        U32(b, 0x6c)++;
        bits = PTR(U32(b, 0x50));
    } else if (U32(b, 0x50)) {
        U32(b, 0x6c)++;
        bits = PTR(U32(b, 0x50));
    } else {
        uint8_t *surf = PTR(U32(b, 0x58));
        uint32_t desc[0x1b] = {0x6c};
        if (((uint32_t(STD *)(void *, uint32_t, uint32_t *, uint32_t, uint32_t))(uintptr_t)(U32(PTR(U32(surf, 0)), 0x64)))(
                surf, 0, desc, 1, 0))
            return;
        U32(b, 0x6c)++;
        U32(b, 0x4a8) = desc[4];
        U32(b, 0x50) = desc[9];
        bits = PTR(desc[9]);
    }
    if (!bits) return;
    int32_t left = I32(b, 0x20), top = I32(b, 0x24), right = I32(b, 0x28), bottom = I32(b, 0x2c);
    int in;
    if (x1 < x2) in = y1 >= y2 || (x1 >= left && y1 >= top && x2 <= right && y2 <= bottom && y2 >= top && y1 <= bottom);
    else in = y1 >= y2 || (x2 >= left && y1 >= top && x1 <= right && y2 <= bottom && y2 >= top && y1 <= bottom);
    if (in) {
        int32_t dx = x2 - x1, dy = y2 - y1, sx = 1;
        if (dx < 0) sx = -1, dx = -dx;
        int32_t pitch = I32(b, 0x4a8), step = pitch;
        if (dy < 0) step = -pitch, dy = -dy;
        uint8_t *p = PTR((uint32_t)pitch * (uint32_t)y1 + U32(b, 0x50) + (uint32_t)x1);
        if (dx > dy) {
            int32_t run = dx / dy;
            for (int32_t rows = dy + 1; rows; rows--) {
                if (run >= 0)
                    for (int32_t k = run + 1; k; k--)
                        if (p) *p++ = (uint8_t)colour;
                p += step;
            }
        } else {
            for (int32_t k = dy + 1; k; k--) {
                if (p) *p = (uint8_t)colour;
                err += dx;
                if (err > 0) err -= dy, p += sx;
                p += step;
            }
        }
    }
    if (!U32(b, 0x58)) {
        if (--I32(b, 0x6c) <= 0) U32(b, 0x50) = 0, U32(b, 0x6c) = 0;
        return;
    }
    int32_t n = --I32(b, 0x6c);
    uint32_t px = U32(b, 0x50);
    if (px && n <= 0) {
        uint8_t *surf = PTR(U32(b, 0x58));
        ((uint32_t(STD *)(void *, uint32_t))(uintptr_t)(U32(PTR(U32(surf, 0)), 0x80)))(surf, px);
        U32(b, 0x50) = 0, U32(b, 0x6c) = 0;
    }
}

// 0x5ec9a0 (parent): the window added to the parent's list of children (0xcc first node, 0xd0 cursor, 0xd4 count,
// 0xd8 cursor index, 0xdc the arena its nodes come from, else the heap), unless it is closed or hidden, has flag 0x1000
// and no parent, or the parent has flag 0x1000. A node is 0x1c bytes (4 the window, 8 a 4-byte block, 0xc next, 0x10
// previous; the list is a ring); a failed allocation stops short, leaving what was linked. The cursor goes back to the
// first node whenever the count is positive, and the window's parent (0xc4) is set.
typedef void *(*memget_fn)(uint32_t);
static uint8_t *child_alloc(uint8_t *parent, uint32_t size) {
    uint8_t *arena = PTR(U32(parent, 0xdc));
    return arena ? (uint8_t *)((void *(UL_THIS *)(void *, uint32_t))game_at(0x5d4680))(arena, size)
                 : (uint8_t *)((memget_fn)game_at(0x5d4510))(size);
}
#define NODE(v) PTR(v)
#define NADDR(p) ((uint32_t)(uintptr_t)(p))
void UL_THIS win_child_add_5ec9a0(uint8_t *w, uint8_t *parent) {
    uint32_t flags = U32(w, 0x98);
    if ((flags & 0x200000) || (w[0x9c] & 8)) return;
    if ((flags & 0x1000) && !parent) return;
    if (U32(parent, 0x98) & 0x1000) return;
    int32_t count = I32(parent, 0xd4);
    if (count == 0) {
        U32(parent, 0xcc) = NADDR(child_alloc(parent, 0x1c));
        if (!U32(parent, 0xcc)) goto tail;
        U32(NODE(U32(parent, 0xcc)), 4) = NADDR(w);
        U32(NODE(U32(parent, 0xcc)), 0xc) = U32(parent, 0xcc);
        U32(NODE(U32(parent, 0xcc)), 0x10) = U32(parent, 0xcc);
        uint32_t data = NADDR(child_alloc(parent, 4));
        U32(NODE(U32(parent, 0xcc)), 8) = data;
        if (!U32(NODE(U32(parent, 0xcc)), 8)) goto tail;
        U32(parent, 0xd0) = U32(parent, 0xcc);
    } else {
        uint32_t node = NADDR(child_alloc(parent, 0x1c));
        U32(NODE(U32(NODE(U32(parent, 0xcc)), 0x10)), 0xc) = node;
        uint32_t last = U32(NODE(U32(parent, 0xcc)), 0x10), next = U32(NODE(last), 0xc);
        if (!next) goto tail;
        U32(NODE(next), 0x10) = last;
        U32(NODE(U32(NODE(U32(NODE(U32(parent, 0xcc)), 0x10)), 0xc)), 0xc) = U32(parent, 0xcc);
        U32(NODE(U32(parent, 0xcc)), 0x10) = U32(NODE(U32(NODE(U32(parent, 0xcc)), 0x10)), 0xc);
        U32(parent, 0xd0) = U32(NODE(U32(parent, 0xcc)), 0x10);
        U32(NODE(U32(parent, 0xd0)), 4) = NADDR(w);
        uint32_t data = NADDR(child_alloc(parent, 4));
        U32(NODE(U32(parent, 0xd0)), 8) = data;
        if (!U32(NODE(U32(parent, 0xd0)), 8)) goto tail;
    }
    U32(parent, 0xd8) = U32(parent, 0xd4);
    U32(parent, 0xd4) = U32(parent, 0xd8) + 1;
tail:
    if (I32(parent, 0xd4) - 1 >= 0) U32(parent, 0xd8) = 0, U32(parent, 0xd0) = U32(parent, 0xcc);
    U32(w, 0xc4) = NADDR(parent);
}
// 0x5ecb60: the window taken off its parent's list: the search starts at the cursor and goes on for count steps, moving
// the cursor; the node found is unlinked (the first node moved on if it was that one), the cursor left on the next
// node, and without an arena its block and the node freed (0x644ef2); the count goes down, the first node is cleared
// at 0, and the cursor index is set to count - 1 whether or not the window was found.
void UL_THIS win_child_remove_5ecb60(uint8_t *w) {
    uint8_t *parent = PTR(U32(w, 0xc4));
    if (!parent || !U32(parent, 0xcc)) return;
    int32_t count = I32(parent, 0xd4);
    for (int32_t i = 0; i < count; i++) {
        if (U32(NODE(U32(parent, 0xd0)), 4) == NADDR(w)) {
            uint8_t *n = NODE(U32(parent, 0xd0));
            U32(NODE(U32(n, 0xc)), 0x10) = U32(n, 0x10);
            n = NODE(U32(parent, 0xd0));
            U32(NODE(U32(n, 0x10)), 0xc) = U32(n, 0xc);
            n = NODE(U32(parent, 0xd0));
            if (NADDR(n) == U32(parent, 0xcc)) U32(parent, 0xcc) = U32(n, 0xc);
            U32(parent, 0xd0) = U32(n, 0xc);
            if (!U32(parent, 0xdc)) {
                if (U32(n, 8)) ((void (*)(void *))game_at(0x644ef2))(PTR(U32(n, 8)));
                U32(n, 8) = 0;
                if (n) ((void (*)(void *))game_at(0x644ef2))(n);
            }
            I32(parent, 0xd4)--;
            break;
        }
        U32(parent, 0xd0) = U32(NODE(U32(parent, 0xd0)), 0xc);
    }
    int32_t left = I32(parent, 0xd4);
    if (!left) U32(parent, 0xcc) = 0;
    I32(parent, 0xd8) = left - 1;
}

// The window DC as the toolkit's inline copies of 0x5ec690 take it: a count of users (0x9b3ab0) and the DC (0x9b7b2c),
// from the DirectDraw primary surface's GetDC (0x9bc498, slot 0x44) or the window's (GetDC of 0x9b7b28); the copies'
// own release (0x5ec6f0's twin) gives it back when the count runs out.
static uint32_t inline_get_dc(void) {
    uint32_t *count = game_at(0x9b3ab0), *dc = game_at(0x9b7b2c);
    if (*count) {
        ++*count;
        return *dc;
    }
    uint8_t *dd = PTR(U32(game_at(0x9bc498), 0));
    if (dd) ((uint32_t(STD *)(void *, uint32_t *))(uintptr_t)(U32(PTR(U32(dd, 0)), 0x44)))(dd, dc);
    else *dc = (*(uint32_t(STD **)(uint32_t))game_at(0x66927c))(U32(game_at(0x9b7b28), 0));
    if (*dc) *count = 1;
    return *dc;
}
static void inline_release_dc(void) {
    uint32_t *count = game_at(0x9b3ab0), *dc = game_at(0x9b7b2c);
    if (--*count) return;
    uint8_t *dd = PTR(U32(game_at(0x9bc498), 0));
    if (dd) ((uint32_t(STD *)(void *, uint32_t))(uintptr_t)(U32(PTR(U32(dd, 0)), 0x68)))(dd, *dc);
    else (*(uint32_t(STD **)(uint32_t, uint32_t))game_at(0x669280))(U32(game_at(0x9b7b28), 0), *dc);
    *dc = 0;
}
// The window's palette brought up to date (0x5fe4f0, a lone ret) when it is not the current palette's (+0x400).
static void sync_palette(uint8_t *w) {
    uint8_t *pal = PTR(U32(game_at(0x9b8180), 0));
    if (U32(w, 0x184) != U32(pal, 0x400)) {
        ((void (*)(void *))game_at(0x5fe4f0))(w);
        U32(w, 0x184) = U32(PTR(U32(game_at(0x9b8180), 0)), 0x400);
    }
}
typedef uint32_t(STD *select_fn)(uint32_t, uint32_t);
typedef uint32_t(STD *moveto_fn)(uint32_t, int32_t, int32_t, void *);
typedef uint32_t(STD *lineto_fn)(uint32_t, int32_t, int32_t);
#define WDC (*(uint32_t *)game_at(0x9b7b2c))
// One line with a pen on the window DC, the pen put back after.
static void pen_line(uint32_t pen, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
    uint32_t old = (*(select_fn *)game_at(0x669060))(WDC, pen);
    (*(moveto_fn *)game_at(0x669048))(WDC, x1, y1, NULL);
    (*(lineto_fn *)game_at(0x6690c4))(WDC, x2, y2);
    (*(select_fn *)game_at(0x669060))(WDC, old);
}
static void release_fn(void) { ((void (*)(void))game_at(0x5ec6f0))(); }

// 0x5ef1e0 (x1, y1, x2, y2, pen, unused): one line on the window's DC.
void UL_THIS win_dc_line(uint8_t *w, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t pen, uint32_t unused) {
    (void)unused;
    if (!inline_get_dc()) return;
    sync_palette(w);
    pen_line(pen, x1, y1, x2, y2);
    inline_release_dc();
}
// 0x5ef310 (left, top, right, bottom, light pen, dark pen, unused): a raised frame on the window's DC, each side with
// the DC taken and given back (0x5ec6f0): the top a pixel to the right, the bottom, the left and the right a pixel
// down; before the right side the palette is synced by 0x5f2c60 instead.
void UL_THIS win_dc_frame(uint8_t *w, int32_t l, int32_t t, int32_t r, int32_t b, uint32_t light, uint32_t dark, uint32_t unused) {
    (void)unused;
    if (inline_get_dc()) sync_palette(w), pen_line(light, l + 1, t, r + 1, t), release_fn();
    if (inline_get_dc()) sync_palette(w), pen_line(dark, l, b, r, b), release_fn();
    if (inline_get_dc()) sync_palette(w), pen_line(light, l, t, l, b), release_fn();
    if (inline_get_dc()) c0(0x5f2c60, w), pen_line(dark, r, t + 1, r, b + 1), release_fn();
}
// 0x5ef640 (rectangle, light pen, dark pen, unused): the same frame from a rectangle, the last side's DC taken by
// 0x5ec690 itself and the third side's palette synced by 0x5f2c60.
void UL_THIS win_dc_frame_rect(uint8_t *w, const int32_t *rect, uint32_t light, uint32_t dark, uint32_t unused) {
    (void)unused;
    int32_t l = rect[0], t = rect[1], r = rect[2], b = rect[3];
    if (inline_get_dc()) sync_palette(w), pen_line(light, l + 1, t, r + 1, t), release_fn();
    if (inline_get_dc()) sync_palette(w), pen_line(dark, l, b, r, b), release_fn();
    if (inline_get_dc()) c0(0x5f2c60, w), pen_line(light, l, t, l, b), release_fn();
    if (((uint32_t (*)(void))game_at(0x5ec690))()) sync_palette(w), pen_line(dark, r, t + 1, r, b + 1), release_fn();
}
// 0x5ef950 (buffer, ox, oy, x, y, w, h, unused): the rectangle (x, y, w, h) of the window's DC clipped to (a region
// that is never freed; a failed region keeps the DC) and tiled with the Buffer (0x5d9be0 on the Buffer for each tile,
// its width 0x80 and height -0x84), starting at the offset (ox, oy) modulo the tile.
void UL_THIS win_dc_tile(uint8_t *w, uint8_t *tile, int32_t ox, int32_t oy, int32_t x, int32_t y, int32_t width, int32_t height,
                         uint32_t unused) {
    (void)unused;
    if (!tile || !inline_get_dc()) return;
    sync_palette(w);
    int32_t tw = I32(tile, 0x80), th = -I32(tile, 0x84);
    int32_t rect[4] = {x, y, x + width, y + height};
    uint32_t rgn = (*(uint32_t(STD **)(const int32_t *))game_at(0x669078))(rect);
    if (!rgn) return;
    (*(uint32_t(STD **)(uint32_t, uint32_t))game_at(0x669074))(WDC, rgn);
    ox %= tw, oy %= th;
    int32_t across = ox != 0, down = oy != 0;
    int32_t wrest = width - ox, hrest = height - oy;
    across += wrest / tw;
    down += hrest / th;
    if (wrest % tw) across++;
    if (hrest % th) down++;
    int32_t x0 = x - ox, ty = y - oy;
    for (int32_t j = down; j > 0; j--, ty += th) {
        int32_t tx = x0;
        for (int32_t i = across; i > 0; i--, tx += tw)
            ((uint32_t(UL_THIS *)(void *, void *, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t))game_at(0x5d9be0))(
                tile, w, 0, 0, tx, ty, I32(tile, 0x80), -I32(tile, 0x84));
    }
    inline_release_dc();
}
// 0x5efba0 (x, y, w, h, colour, unused): the rectangle filled on the window's DC with a brush of the current palette's
// colour (its RGB bytes at 4 × colour), the brush deleted; a failed brush keeps the DC.
void UL_THIS win_dc_fill(uint8_t *w, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t colour, uint32_t unused) {
    (void)unused;
    if (!inline_get_dc()) return;
    sync_palette(w);
    const uint8_t *pal = PTR(U32(game_at(0x9b8180), 0)) + 4 * colour;
    uint32_t brush = (*(uint32_t(STD **)(uint32_t))game_at(0x6690cc))(pal[0] | pal[1] << 8 | pal[2] << 16);
    if (!brush) return;
    int32_t rect[4] = {x, y, x + width, y + height};
    (*(uint32_t(STD **)(uint32_t, const int32_t *, uint32_t))game_at(0x669294))(WDC, rect, brush);
    (*(uint32_t(STD **)(uint32_t))game_at(0x669058))(brush);
    inline_release_dc();
}

// ---- Shadow mode: the game's calls run the original -----------------------------------------------------------------

SHADOW_PASS_T(NULL, void, netsetup_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, netsetup_check_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, netsetup_record_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, netsetup_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, netsetup_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void, worldwin_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, worldwin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, worldwin_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void, reportwin_dtor, (void *o), (o))
SHADOW_PASS_T(NULL, void, reportif_dtor, (void *o), (o))
SHADOW_PASS_T(NULL, void *, setupwin_ctor, (void *o), (o))
SHADOW_PASS_T(NULL, void, setupwin_close, (void *o), (o))
SHADOW_PASS_T(NULL, void, setupwin_dtor, (void *o), (o))
SHADOW_PASS_T(NULL, int, setupwin_scale_x_fn, (void *o, int v), (o, v))
SHADOW_PASS_T(NULL, int, setupwin_scale_y_fn, (void *o, int v), (o, v))
SHADOW_PASS_T(NULL, void, planwin_dtor, (void *o), (o))
SHADOW_PASS_T(NULL, void *, reportwin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, reportwin_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, setupwin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, setupwin_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, planwin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, planwin_thunk_win, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, planwin_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(NULL, void *, button_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS(NULL, uint32_t, rw_timer_b_cb, (void *o), (o))
SHADOW_PASS(NULL, uint32_t, rw_shade_cb, (void *o), (o))
SHADOW_PASS(NULL, uint32_t, ri_blink_cb, (void *o), (o))
SHADOW_PASS_T(NULL, uint32_t, reportif_done, (void *o), (o))
SHADOW_PASS_T(NULL, uint32_t, reportwin_hide, (void *o), (o))
SHADOW_PASS_T(NULL, int, planwin_blink, (void *o), (o))
SHADOW_PASS_T(NULL, void *, ea_player_ctor, (uint8_t * o), (o))
SHADOW_PASS(NULL, uint32_t, sound_lib_call_2, (uint32_t a, uint32_t b), (a, b))
SHADOW_PASS(NULL, uint32_t, sound_lib_open, (uint32_t a, uint32_t b, uint32_t c), (a, b, c))
SHADOW_PASS(NULL, int, planwin_static_init, (void), ())
SHADOW_PASS(NULL, uint32_t, planwin_static_exit, (void), ())
SHADOW_PASS(NULL, int, sq_draw_rank, (int x, int y), (x, y))
SHADOW_PASS(NULL, void, map_square_reset, (int x, int y), (x, y))
SHADOW_PASS_T(NULL, void, diplo_treaty_pair, (void *w, uint32_t bit), (w, bit))
SHADOW_PASS(NULL, void, console_sort_by_key_entry, (int32_t * items, int32_t *keys, int n), (items, keys, n))
SHADOW_PASS(NULL, void, console_sort_bases, (int32_t * ids), (ids))
SHADOW_PASS(NULL, int, ea_poll, (void), ())
SHADOW_PASS_T(NULL, int, ea_letters_method, (uint8_t * e, const char *str, int x, int y, int count), (e, str, x, y, count))
SHADOW_PASS(NULL, uint32_t, sound_lib_call_1, (uint32_t a), (a))
SHADOW_PASS(NULL, void, sound_lib_clear, (void), ())
SHADOW_PASS_T(NULL, void *, sound_ctor_a, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, sound_ctor_b, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, sound_set_name, (uint8_t * o, const char *n), (o, n))
SHADOW_PASS_T(NULL, uint32_t, sound_set_name_2, (uint8_t * o, const char *n), (o, n))
SHADOW_PASS_T(NULL, uint32_t, sound_open, (uint8_t * o, uint32_t a), (o, a))
SHADOW_PASS_T(NULL, void *, path_node_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, path_table_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, path_table_clear, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, path_table_remove, (uint8_t * o, uint8_t *e), (o, e))
SHADOW_PASS_T(NULL, void, path_table_add, (uint8_t * o, uint8_t *e), (o, e))
SHADOW_PASS_T(NULL, void, path_table_set_base, (uint8_t * o, const char *p), (o, p))
SHADOW_PASS_T(NULL, void, path_table_prefix, (uint8_t * o, const char *p), (o, p))
SHADOW_PASS_T(NULL, uint32_t, path_table_base, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, sfile_init, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, sfile_clear, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, sfile_set_low, (uint8_t * o, uint32_t v), (o, v))
SHADOW_PASS_T(NULL, uint32_t, sfile_set_high, (uint8_t * o, uint32_t v), (o, v))
SHADOW_PASS_T(NULL, void *, sfile_clear_2, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, sfile_ctor_a, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void *, sfile_ctor_b, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, sfile_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, sfile_set_file, (uint8_t * o, const char *p), (o, p))
SHADOW_PASS_T(NULL, void, sfile_set_folder, (uint8_t * o, const char *p), (o, p))
SHADOW_PASS_T(NULL, uint32_t, sfile_pick, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, sfile_set_second, (uint8_t * o, const char *p), (o, p))
SHADOW_PASS(NULL, uint32_t, sound_list_free_all, (void), ())
SHADOW_PASS_T(NULL, int, netsetup_idle_method, (uint8_t * w), (w))
SHADOW_PASS(NULL, void, version_warning, (const char *a, const char *b), (a, b))
SHADOW_PASS_T(NULL, void, worldwin_show_map_2, (void *o), (o))
SHADOW_PASS_T(NULL, void, worldwin_show_world_2, (void *o), (o))
SHADOW_PASS(NULL, void, worldwin_video_rect, (void), ())
SHADOW_PASS_T(NULL, void, worldwin_redraw_update_2, (void *o, int x, int y), (o, x, y))
SHADOW_PASS_T(NULL, void *, item_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, item_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, item_append, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, item_remove, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, reportif_close_labs, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, reportif_close_energy, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, reportif_close_projects, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, reportif_close_security, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, reportif_close_intel, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, netsetup_close, (uint8_t * o), (o))
SHADOW_PASS(NULL, void, net_notice, (void), ())
SHADOW_PASS(NULL, void, sound_lib_free, (void), ())
SHADOW_PASS_T(NULL, uint32_t, wave_chain_end, (uint8_t * o, uint32_t a), (o, a))
SHADOW_PASS_T(NULL, void *, sound_base_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, void, sound_base_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, sound_list_remove, (uint8_t * o), (o))
// zlib's allocators (zlib.c writes them): the game's calls run the original in shadow mode, where zlib's sweep chains
// its pool in front of them.
void *zl_zcalloc(void *opaque, unsigned items, unsigned size);
void zl_zcfree(void *opaque, void *ptr);
SHADOW_PASS(NULL, void *, zl_zcalloc, (void *o, unsigned items, unsigned size), (o, items, size))
SHADOW_PASS(NULL, void, zl_zcfree, (void *o, void *p), (o, p))
// Lane DA's toolkit functions (0x5c0000-0x5effff).
SHADOW_PASS_T(NULL, uint32_t, gw_pic_a, (uint8_t * w, uint32_t a, uint32_t b, uint32_t c, uint32_t d), (w, a, b, c, d))
SHADOW_PASS_T(NULL, uint32_t, gw_pic_b, (uint8_t * w, uint32_t a, uint32_t b, uint32_t c, uint32_t d), (w, a, b, c, d))
SHADOW_PASS_T(NULL, uint32_t, gw_pic_c, (uint8_t * w, uint32_t a, uint32_t b, uint32_t c, uint32_t d), (w, a, b, c, d))
SHADOW_PASS_T(NULL, uint32_t, gw_thunk_5b80, (uint8_t * w), (w))
SHADOW_PASS(NULL, uint32_t, gw_hwnd_40, (uint32_t h, uint32_t a, uint32_t b, uint32_t c), (h, a, b, c))
SHADOW_PASS(NULL, uint32_t, gw_hwnd_154, (uint32_t h, uint32_t a, uint32_t b, uint32_t c), (h, a, b, c))
SHADOW_PASS(NULL, uint32_t, gw_hwnd_11c, (uint32_t h, uint32_t a, uint32_t b, uint32_t c), (h, a, b, c))
SHADOW_PASS_T(NULL, uint32_t, gw_fit_screen, (uint8_t * w), (w))
static uint32_t(STD *orig_gw_child_proc)(uint32_t, uint32_t, uint32_t, uint32_t);
static struct hook_stats stats_gw_child_proc = {"gw_child_proc"};
static uint32_t STD shadow_gw_child_proc(uint32_t h, uint32_t m, uint32_t w, uint32_t l) {
    if (!hooks_nested && !shadow_bypass()) stats_gw_child_proc.calls++;
    return orig_gw_child_proc(h, m, w, l);
}
SHADOW_PASS_T(NULL, void, gw_default_frame, (uint8_t * w), (w))
SHADOW_PASS_T(NULL, void, gw_set_frame, (uint8_t * w, const uint8_t *s), (w, s))
SHADOW_PASS(NULL, void, clear_9b3a54, (void), ())
SHADOW_PASS_T(NULL, void *, nine_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, nine_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(NULL, uint32_t, win_init_rect, (uint8_t * w, const int32_t *r, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e),
              (w, r, a, b, c, d, e))
SHADOW_PASS_T(NULL, uint32_t, win_set_cursor_2, (uint8_t * w, uint32_t *c), (w, c))
SHADOW_PASS_T(NULL, uint32_t, win_center_owner, (uint8_t * w), (w))
SHADOW_PASS_T(NULL, uint32_t, win_rect_dropped, (uint8_t * w, int32_t a, int32_t b, int32_t c, int32_t d), (w, a, b, c, d))
SHADOW_PASS_T(NULL, void, win_event_460, (uint8_t * w), (w))
SHADOW_PASS_T(NULL, uint32_t, win_event_4a0, (uint8_t * w, uint32_t a, uint32_t b), (w, a, b))
SHADOW_PASS_T(NULL, void, win_button_4d0, (uint8_t * w, uint32_t x, uint32_t y, uint32_t d), (w, x, y, d))
SHADOW_PASS_T(NULL, void, win_button_570, (uint8_t * w, uint32_t x, uint32_t y, uint32_t d), (w, x, y, d))
SHADOW_PASS_T(NULL, void, win_button_610, (uint8_t * w, uint32_t x, uint32_t y, uint32_t d), (w, x, y, d))
SHADOW_PASS_T(NULL, void, win_button_6b0, (uint8_t * w, uint32_t x, uint32_t y, uint32_t d), (w, x, y, d))
SHADOW_PASS_T(NULL, void, gw_dissolve, (uint8_t * w), (w))
SHADOW_PASS_T(NULL, uint32_t, gw_init_9,
              (uint8_t * w, uint32_t a1, uint32_t a2, int32_t a3, int32_t a4, uint32_t a5, uint32_t f, uint32_t a7, uint32_t a8, uint32_t a9),
              (w, a1, a2, a3, a4, a5, f, a7, a8, a9))
SHADOW_PASS_T(NULL, uint32_t, gw_pcx_probe, (uint8_t * w, uint32_t a, uint32_t b, uint32_t c, uint32_t d), (w, a, b, c, d))
SHADOW_PASS_T(NULL, void, buffer_text_colour, (uint8_t * b, uint32_t c), (b, c))
SHADOW_PASS_T(NULL, uint32_t, buffer_write_with_font, (uint8_t * b, uint8_t *f, uint32_t x, uint32_t y), (b, f, x, y))
SHADOW_PASS_T(NULL, void, buffer_line_5e07a0, (uint8_t * b, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t c), (b, x1, y1, x2, y2, c))
SHADOW_PASS_T(NULL, void, win_child_add_5ec9a0, (uint8_t * w, uint8_t *p), (w, p))
SHADOW_PASS_T(NULL, void, win_child_remove_5ecb60, (uint8_t * w), (w))
SHADOW_PASS_T(NULL, void, win_dc_line, (uint8_t * w, int32_t a, int32_t b, int32_t c, int32_t d, uint32_t p, uint32_t u), (w, a, b, c, d, p, u))
SHADOW_PASS_T(NULL, void, win_dc_frame,
              (uint8_t * w, int32_t a, int32_t b, int32_t c, int32_t d, uint32_t p, uint32_t q, uint32_t u), (w, a, b, c, d, p, q, u))
SHADOW_PASS_T(NULL, void, win_dc_frame_rect, (uint8_t * w, const int32_t *r, uint32_t p, uint32_t q, uint32_t u), (w, r, p, q, u))
SHADOW_PASS_T(NULL, void, win_dc_tile,
              (uint8_t * w, uint8_t *t, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, uint32_t u),
              (w, t, a, b, c, d, e, f, u))
SHADOW_PASS_T(NULL, void, win_dc_fill, (uint8_t * w, int32_t a, int32_t b, int32_t c, int32_t d, uint32_t e, uint32_t u), (w, a, b, c, d, e, u))
// The layout initializers run ours in both modes: they run before any game state exists.
#define LAYOUT_DECL(addr, ...)                                \
    static void (*orig_layout_##addr)(void);                  \
    static struct hook_stats stats_layout_##addr = {"layout_" #addr}; \
    static void shadow_layout_##addr(void) { layout_##addr(); }
LAYOUT_LIST(LAYOUT_DECL)

// ---- The sweep ------------------------------------------------------------------------------------------------------

enum { SCRATCH = 0x22100 };
static uint8_t *scratch, *snap;

static uint32_t rand_state = 1;
static uint32_t rnd(void) {
    rand_state = rand_state * 1103515245u + 12345u;
    return rand_state >> 8;
}

// A region of game memory a case writes: saved before, compared after each run, put back.
struct region {
    uint32_t addr, size;
};

// One run: the answer, the bytes popped, the spies' records, the scratch object and the regions afterwards.
struct run {
    uint32_t eax, ecx;
    int32_t popped;
    int n;
    struct spy_rec log[64];
    uint8_t regs[0x1000];
};

// A case: the two entries, `this` and the stack words (an argument of SCR_ARG is the scratch object's address plus the
// low bits), what the spies answer, the scratch's set-up (given the seed), the scratch bytes compared, and regions.
#define SCR_ARG 0x51000000u
struct hcase {
    struct hook_stats *s;
    const void *orig, *ours;
    uint32_t ecx;  // SCR_ARG + offset, or a game address / value
    int n;
    uint32_t args[10];
    void (*setup)(uint8_t *scr, uint32_t seed);
    uint32_t scr_size;
    const struct region *regions;
    int no_answer;  // a void function whose eax is whatever its last load left
    int cmp_ecx;    // a thunk: the `this` it passed on is compared too
};

static uint32_t resolve(uint32_t v) { return (v & 0xff000000u) == SCR_ARG ? (uint32_t)(uintptr_t)scratch + (v & 0xffffff) : v; }

static void save_regions(const struct region *r, uint8_t *to) {
    for (; r && r->size; to += r->size, r++) memcpy(to, game_at(r->addr), r->size);
}
static void load_regions(const struct region *r, const uint8_t *from) {
    for (; r && r->size; from += r->size, r++) memcpy(game_at(r->addr), from, r->size);
}

static void one_run(const struct hcase *c, const void *fn, uint32_t seed, struct run *out, uint8_t *mem_out) {
    memset(scratch, (int)(seed & 0xff) | 1, c->scr_size);
    spy_mask_on = 0, spy_zero_mask = 0;
    if (c->setup) c->setup(scratch, seed);
    uint32_t args[10];
    for (int i = 0; i < c->n; i++) args[i] = resolve(c->args[i]);
    spy_n = 0;
    spy_rel_base = 0;
    spy_thread = pthread_self();
    spy_on = 1;
    out->eax = ul2_hcall(fn, resolve(c->ecx), c->n, args, &out->popped, &out->ecx);
    spy_on = 0;
    out->n = spy_n;
    memcpy(out->log, spy_log, sizeof out->log);
    save_regions(c->regions, out->regs);
    if (mem_out) memcpy(mem_out, scratch, c->scr_size);
}

static int harness(const struct hcase *c, uint32_t seed) {
    if (!c->orig) return 1;  // (not installed: another module's hook was there first)
    static struct run a, b;
    static uint8_t keep[0x1000];
    save_regions(c->regions, keep);
    one_run(c, c->orig, seed, &a, snap);
    load_regions(c->regions, keep);
    one_run(c, c->ours, seed, &b, NULL);
    load_regions(c->regions, keep);
    const char *what = NULL;
    char buf[160];
    if (a.eax != b.eax && !c->no_answer) snprintf(buf, sizeof buf, "answers 0x%x, original 0x%x", (unsigned)b.eax, (unsigned)a.eax), what = buf;
    else if (c->cmp_ecx && a.ecx != b.ecx)
        snprintf(buf, sizeof buf, "passes this 0x%x, original 0x%x", (unsigned)b.ecx, (unsigned)a.ecx), what = buf;
    else if (a.popped != b.popped) snprintf(buf, sizeof buf, "pops %d, original %d", (int)b.popped, (int)a.popped), what = buf;
    else if (a.n != b.n) snprintf(buf, sizeof buf, "makes %d calls, original %d", b.n, a.n), what = buf;
    else if (memcmp(a.log, b.log, sizeof(struct spy_rec) * (size_t)(a.n < 64 ? a.n : 64))) {
        for (int i = 0; i < a.n && i < 64; i++)
            if (memcmp(&a.log[i], &b.log[i], sizeof a.log[i])) {
                snprintf(buf, sizeof buf, "call %d: 0x%x(ecx 0x%x, 0x%x 0x%x), original 0x%x(ecx 0x%x, 0x%x 0x%x)", i,
                         (unsigned)b.log[i].fn, (unsigned)b.log[i].ecx, (unsigned)b.log[i].a[0], (unsigned)b.log[i].a[1],
                         (unsigned)a.log[i].fn, (unsigned)a.log[i].ecx, (unsigned)a.log[i].a[0], (unsigned)a.log[i].a[1]);
                break;
            }
        what = buf;
    } else if (c->scr_size && memcmp(scratch, snap, c->scr_size)) {
        uint32_t o = 0;
        while (scratch[o] == snap[o]) o++;
        snprintf(buf, sizeof buf, "writes 0x%x at +0x%x, original 0x%x", scratch[o], (unsigned)o, snap[o]), what = buf;
    } else {
        uint32_t total = 0;
        for (const struct region *r = c->regions; r && r->size; r++) total += r->size;
        if (memcmp(a.regs, b.regs, total)) snprintf(buf, sizeof buf, "writes game memory differently"), what = buf;
    }
    c->s->calls++;
    if (what) hooks_mismatch(c->s, ": %s (seed 0x%x)", what, (unsigned)seed);
    return !what;
}

// Set-ups.
static void setup_pw_thunk(uint8_t *s, uint32_t seed) { I32(s, 0x1000 - 4) = 0x40 + (int)(seed & 0x1c); }
static void setup_pw_buf(uint8_t *s, uint32_t seed) { I32(s, 0x1000 - 0x448) = 0x40 + (int)(seed & 0x1c); }
// The plan window's blink on a made-up object: a virtual base table at 0x21f00 points the GraphicWin at 0x22050, whose
// table's slot 0x30 is a recorder.
static uint32_t UL_THIS blink_redraw(void *win) {
    ul2_spy_rec(0x30, (uint32_t)(uintptr_t)win, (const uint32_t[5]){0}, 0);
    return 0x77;
}
static void *blink_vtable[0x40];
static void setup_blink(uint8_t *s, uint32_t seed) {
    U32(s, 0) = (uint32_t)(uintptr_t)(s + 0x21f00);
    U32(s, 0x21f00) = 0, U32(s, 0x21f04) = 0x22050;
    blink_vtable[0x30 / 4] = (void *)blink_redraw;
    U32(s, 0x22050) = (uint32_t)(uintptr_t)blink_vtable;
    U32(s, 0x21a68) = seed & 1, U32(s, 0x21a6c) = (seed >> 1) & 1;
}
// soundx.dll's entry table given recorders; the library's words set from the seed.
static uint32_t lib_rec2(uint32_t a, uint32_t b) { ul2_spy_rec(0x90db2c, 0, (const uint32_t[5]){0, a, b}, 2); return 0x33; }
static uint32_t lib_rec3(uint32_t a, uint32_t b, uint32_t c) { ul2_spy_rec(0x90db24, 0, (const uint32_t[5]){0, a, b, c}, 3); return 0x44; }
static uint32_t lib_rec1(uint32_t a) { ul2_spy_rec(0x90db28, 0, (const uint32_t[5]){0, a}, 1); return 0x55; }
static void setup_lib(uint8_t *s, uint32_t seed) {
    (void)s;
    U32(game_at(0x90db78), 0) = seed & 1;
    U32(game_at(0x90db7c), 0) = (seed >> 1) & 1;
    U32(game_at(0x90db2c), 0) = (uint32_t)(uintptr_t)lib_rec2;
    U32(game_at(0x90db24), 0) = (uint32_t)(uintptr_t)lib_rec3;
    U32(game_at(0x90db28), 0) = (uint32_t)(uintptr_t)lib_rec1;
}
static const struct region lib_regions[] = {{0x90db24, 0x2c}, {0x90db78, 8}, {0, 0}};
// A set-up runs once for each of the two runs, so it draws from its own generator, seeded by the case's seed.
static uint32_t seeded(uint32_t *st) {
    *st = *st * 1103515245u + 12345u;
    return *st >> 8;
}
static void setup_scale(uint8_t *s, uint32_t seed) {
    I32(s, 0xa14) = (int32_t)(seeded(&seed) % 4000) - 1000;
    I32(s, 0xa18) = (int32_t)(seeded(&seed) % 4000) - 1000;
}
// The layout words: the inputs from the game, or random ones.
static const struct region layout_regions[] = {{0x686b6c, 0x24}, {0x8577d8, 0x100}, {0, 0}};
static void setup_layout(uint8_t *s, uint32_t seed) {
    (void)s;
    if (!(seed & 1)) return;
    for (uint32_t a = 0x686b6c; a < 0x686b90; a += 4) W(a) = (int32_t)(seeded(&seed) % 200) - 20;
    for (uint32_t a = 0x8577d8; a < 0x8578d8; a += 4) W(a) = (int32_t)seeded(&seed);
}

// The treaty switch: whose relations and with whom, from the seed (the spies answer the check box's state).
static void setup_treaty(uint8_t *s, uint32_t seed) {
    I32(s, 0xa1c) = 1 + (int32_t)(seeded(&seed) % 7);
    I32(s, 0xa20) = 1 + (int32_t)(seeded(&seed) % 7);
}
// The sorts: items and keys (few distinct keys, so that equal ones meet), or base ids below the base count.
static void setup_sort_key(uint8_t *s, uint32_t seed) {
    for (int i = 0; i < 40; i++) I32(s, 4 * i) = (int32_t)seeded(&seed), I32(s, 0x100 + 4 * i) = (int32_t)(seeded(&seed) % 9) - 4;
}
static void setup_sort_bases(uint8_t *s, uint32_t seed) {
    int n = *(int32_t *)game_at(0x9a64cc);
    for (int i = 0; i < n; i++) I32(s, 4 * i) = i;
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(seeded(&seed) % (uint32_t)(i + 1)), t = I32(s, 4 * i);
        I32(s, 4 * i) = I32(s, 4 * j), I32(s, 4 * j) = t;
    }
}
// The import slots the movie functions call (PeekMessageA, GetMessageA, timeGetTime) are swapped for recorders while
// those cases run on the sweep's thread; on any other thread the recorders hand the call to what was there.
enum { IMP_PEEK = 0x669358, IMP_GET = 0x669350, IMP_TIME = 0x669368 };
static void *imp_saved[3];
static uint32_t fake_state, fake_clock;
static int on_sweep(void) { return spy_on && pthread_equal(pthread_self(), spy_thread); }
static void fake_msg(uint32_t *m) {
    static const uint32_t kinds[][2] = {{0x100, 0xd}, {0x100, 0x1b}, {0x100, 0x20}, {0x100, 0x41}, {0x201, 0}, {0x204, 0}, {0x200, 0}, {0x101, 0x1b}};
    uint32_t k = seeded(&fake_state) % 8;
    m[1] = kinds[k][0], m[2] = kinds[k][1];
}
static int STD fake_peek(uint32_t *m, void *w, unsigned a, unsigned b, unsigned c) {
    if (!on_sweep()) return ((int(STD *)(uint32_t *, void *, unsigned, unsigned, unsigned))imp_saved[0])(m, w, a, b, c);
    ul2_spy_rec(IMP_PEEK, 0, (const uint32_t[5]){0, (uint32_t)(uintptr_t)w, a, b, c}, 4);
    fake_msg(m);
    return (int)(seeded(&fake_state) % 4 != 0);
}
static int STD fake_get(uint32_t *m, void *w, unsigned a, unsigned b) {
    if (!on_sweep()) return ((int(STD *)(uint32_t *, void *, unsigned, unsigned))imp_saved[1])(m, w, a, b);
    ul2_spy_rec(IMP_GET, 0, (const uint32_t[5]){0, (uint32_t)(uintptr_t)w, a, b}, 3);
    fake_msg(m);
    return (int)(seeded(&fake_state) % 5 != 0);
}
static uint32_t STD fake_time(void) {
    if (!on_sweep()) return ((uint32_t(STD *)(void))imp_saved[2])();
    ul2_spy_rec(IMP_TIME, 0, (const uint32_t[5]){0}, 0);
    return fake_clock += 3;
}
static void imports_swap(int on) {
    static const uint32_t at[3] = {IMP_PEEK, IMP_GET, IMP_TIME};
    static void *const fakes[3] = {(void *)fake_peek, (void *)fake_get, (void *)fake_time};
    for (int i = 0; i < 3; i++) {
        void **slot = game_at(at[i]);
        if (on) imp_saved[i] = *slot, *slot = fakes[i];
        else *slot = imp_saved[i];
    }
}
static void setup_poll(uint8_t *s, uint32_t seed) {
    (void)s;
    fake_state = seed;
    *(int32_t *)game_at(0x8cc250) = 0;
}
static const struct region poll_regions[] = {{0x8cc250, 4}, {0, 0}};
static void setup_letters(uint8_t *s, uint32_t seed) {
    fake_clock = seed;
    U32(s, 0xe64) = seeded(&seed) % 20;
    U32(s, 0x8e4) = 0x1234;
}

// The sound class's open: the library's open answers 0 (making a soundx object in the scratch) or an error, by the seed;
// the sound's and the soundx object's slots are recorders.
static uint32_t open_answer;
static uint32_t UL_THIS rec_70(void *o) { ul2_spy_rec(0x70, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0}, 0); return 0x70aa; }
static void UL_THIS rec_7c(void *o) { ul2_spy_rec(0x7c, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0}, 0); }
static void UL_THIS rec_6c(void *o, uint32_t v) { ul2_spy_rec(0x6c, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0, v}, 1); }
static void UL_THIS rec_14(void *o) {
    ul2_spy_rec(0x14, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0}, 0);
    U32(game_at(0x90db20), 0) = U32(o, 4);
}
static uint32_t open_rec(uint32_t a, uint32_t b, uint32_t c) {
    ul2_spy_rec(0x90db24, 0, (const uint32_t[5]){0, a, b, c}, 3);
    if (!open_answer) U32((void *)(uintptr_t)a, 0) = (uint32_t)(uintptr_t)(scratch + 0x500);
    return open_answer;
}
static void setup_open(uint8_t *s, uint32_t seed) {
    setup_lib(s, seed);
    U32(game_at(0x90db7c), 0) = (seed & 3) != 0;
    U32(game_at(0x90db24), 0) = (uint32_t)(uintptr_t)open_rec;
    open_answer = (seed >> 2) & 1 ? 7 : 0;
    U32(s, 0) = (uint32_t)(uintptr_t)(s + 0x400);
    U32(s, 0x400 + 0x70) = (uint32_t)(uintptr_t)rec_70, U32(s, 0x400 + 0x7c) = (uint32_t)(uintptr_t)rec_7c;
    U32(s, 0x500) = (uint32_t)(uintptr_t)(s + 0x600);
    U32(s, 0x600 + 0x6c) = (uint32_t)(uintptr_t)rec_6c;
    U32(s, 0x3c) = (seed >> 3) % 4 == 0 ? 0x3c3c : 0;
}
// A name at 0x100 and an old name word.
static void setup_name(uint8_t *s, uint32_t seed) {
    snprintf((char *)s + 0x100, 32, "sound%u.wav", (unsigned)(seeded(&seed) % 1000));
    U32(s, 0x4c) = seed & 1 ? 0x4c4c : 0;
}
// A path table at 0 whose slots are covered by nodes (0x1000 on, 0x110 apart) over runs of 1 to 6 slots with gaps, a
// base path or none, a node to add at 0xb000 (its range possibly the wrong way round) and strings at 0xc000.
static void path_name(char *d, uint32_t *st) {
    static const char *const forms[] = {"music\\a%u.amb", "fx\\b\\c%u.wav", "plain%u", "x\\%u"};
    snprintf(d, 0x40, forms[seeded(st) % 4], (unsigned)(seeded(st) % 100));
}
static void setup_path(uint8_t *s, uint32_t seed) {
    memset(s, 0, 0x220);
    uint32_t k = 0;
    for (uint32_t i = 0; i < 0x80;) {
        uint32_t len = 1 + seeded(&seed) % 6;
        if (i && seeded(&seed) % 3 == 0) {
            i += len;
            continue;
        }
        uint32_t hi = i + len - 1 < 0x80 ? i + len - 1 : 0x7f;
        uint8_t *n = s + 0x1000 + 0x110 * k++;
        U32(n, 0) = hi, U32(n, 4) = i, U32(n, 8) = seeded(&seed) & 1;
        path_name((char *)n + 0xc, &seed);
        for (uint32_t j = i; j <= hi; j++) U32(s, 4 * j) = (uint32_t)(uintptr_t)n;
        i = hi + 1;
    }
    U32(s, 0x200) = seed & 1 ? (uint32_t)(uintptr_t)(s + 0xc000) : 0;
    strcpy((char *)s + 0xc000, "old\\base");
    uint8_t *src = s + 0xb000;
    U32(src, 4) = seeded(&seed) % 0x80, U32(src, 0) = seeded(&seed) % 0x80, U32(src, 8) = 7;
    path_name((char *)src + 0xc, &seed);
    snprintf((char *)s + 0xc100, 0x40, "new\\base%u", (unsigned)(seed % 10));
    strcpy((char *)s + 0xc200, seed & 2 ? "C:\\games\\sound\\" : "data\\fx");
}
// The file-name set: random range words, the file, folder and second name set or not (strings at 0x100 on).
static void setup_sfile(uint8_t *s, uint32_t seed) {
    for (int i = 0; i < 10; i++) U32(s, 4 * i) = seeded(&seed);
    I32(s, 8) = (int32_t)(seeded(&seed) % 200) - 100, I32(s, 0xc) = (int32_t)(seeded(&seed) % 200) - 100;
    strcpy((char *)s + 0x100, "sounds\\old.wav");
    strcpy((char *)s + 0x140, "C:\\folder\\");
    strcpy((char *)s + 0x180, "second");
    U32(s, 0x1c) = seed & 1 ? (uint32_t)(uintptr_t)(s + 0x100) : 0;
    U32(s, 0x20) = seed & 2 ? (uint32_t)(uintptr_t)(s + 0x140) : 0;
    U32(s, 0x24) = seed & 4 ? (uint32_t)(uintptr_t)(s + 0x180) : 0;
    snprintf((char *)s + 0x200, 0x40, seed & 8 ? "x\\y\\file%u.wav" : "file%u.wav", (unsigned)(seed % 50));
    strcpy((char *)s + 0x240, seed & 16 ? "music" : "music\\");
    fake_clock = seed;
}
// The loaded sounds' list: three made-up sounds whose slot 0x14 takes each off the head.
static void setup_list(uint8_t *s, uint32_t seed) {
    uint32_t n = seed % 4;
    U32(s, 0x80 + 0x14) = (uint32_t)(uintptr_t)rec_14;
    for (uint32_t i = 0; i < 3; i++) {
        U32(s, 0x10 * i) = (uint32_t)(uintptr_t)(s + 0x80);
        U32(s, 0x10 * i + 4) = i + 1 < n ? (uint32_t)(uintptr_t)(s + 0x10 * (i + 1)) : 0;
    }
    U32(game_at(0x90db20), 0) = n ? (uint32_t)(uintptr_t)s : 0;
}
static const struct region list_regions[] = {{0x90db20, 4}, {0, 0}};

// The set-up window's idle method: a vtable whose slot 0x30 is a recorder, the done words, the seats' ready bytes, the
// player count, the leave word and the number of packets, from the seed.
static void *idle_vtable[0x40];
static void setup_idle(uint8_t *s, uint32_t seed) {
    idle_vtable[0x30 / 4] = (void *)blink_redraw;
    U32(s, 0) = (uint32_t)(uintptr_t)idle_vtable;
    I32(s, 0x7614) = seeded(&seed) % 4 == 0, I32(s, 0x7618) = (int32_t)seeded(&seed);
    *(int32_t *)game_at(0x93d4f8) = (int32_t)(seeded(&seed) % 8) - 1;
    for (int i = 1; i <= 7; i++) *(uint8_t *)game_at(0x90dd15 + 0x17c * (uint32_t)(i - 1)) = seeded(&seed) % 5 != 0;
    *(int32_t *)game_at(0x9b2068) = seeded(&seed) % 6 == 0;
    spy_seq = (int)(seeded(&seed) % 4);
}
static const struct region idle_regions[] = {{0x93d4f8, 4}, {0x90dd14, 0x17c * 7}, {0x9b2068, 4}, {0, 0}};
static const struct region warn_regions[] = {{0x9b3374, 4}, {0, 0}};
// What the BasePop's constructor would leave that the version warning's teardown reads: the two lists' virtual-base
// tables and their saved arena words.
static const int32_t fake_vbt[2] = {0, 0x10};
static void fake_pop_ctor(uint32_t obj) {
    uint8_t *o = (uint8_t *)(uintptr_t)obj;
    U32(o, 0x2184) = U32(o, 0x2154) = (uint32_t)(uintptr_t)fake_vbt;
    U32(o, 0x21ac) = 0x21ac21ac, U32(o, 0x217c) = 0x217c217c;
}

// ---- Lane DA's set-ups ----------------------------------------------------------------------------------------------

// A vtable whose slots record their calls (as the spy of an address 0x10000 + the slot's offset) and answer 0x5100 + the
// offset; vrec_vt holds them at their offsets.
#define VREC0(off) static uint32_t UL_THIS vrec_##off(void *o) { ul2_spy_rec(0x10000 + off, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0}, 0); return 0x5100 + off; }
#define VREC1(off) static uint32_t UL_THIS vrec_##off(void *o, uint32_t a) { ul2_spy_rec(0x10000 + off, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0, a}, 1); return 0x5100 + off; }
VREC1(0x4) VREC0(0x8) VREC0(0x10) VREC0(0x30) VREC0(0x168)
static void *vrec_vt[0x60];
static uint32_t vrec_table(void) {
    vrec_vt[0x4 / 4] = (void *)vrec_0x4, vrec_vt[0x8 / 4] = (void *)vrec_0x8, vrec_vt[0x10 / 4] = (void *)vrec_0x10;
    vrec_vt[0x30 / 4] = (void *)vrec_0x30, vrec_vt[0x168 / 4] = (void *)vrec_0x168;
    return (uint32_t)(uintptr_t)vrec_vt;
}

// The spare map window (game_map_wins[1], 0x7d3c40) made a scratch object whose window part has the recorder vtable: the
// MapWin at 0x100, its virtual-base table at 0x200 (the window 0x40 further on).
static const struct region ww_regions[] = {{0x7d3c40, 4}, {0, 0}};
static void setup_ww(uint8_t *s, uint32_t seed) {
    (void)seed;
    U32(game_at(0x7d3c40), 0) = (uint32_t)(uintptr_t)(s + 0x100);
    U32(s, 0x100) = (uint32_t)(uintptr_t)(s + 0x200);
    U32(s, 0x204) = 0x40;
    U32(s, 0x140) = vrec_table();
    U32(s, 0) = vrec_table();  // `this` for the redraw's twin
}
static const struct region vrect_regions[] = {{0x939ed8, 4}, {0x939f08, 0x10}, {0x7af51c, 0x10}, {0, 0}};
static void setup_vrect(uint8_t *s, uint32_t seed) {
    (void)s;
    for (int i = 0; i < 4; i++) U32(game_at(0x7af51c), 4 * i) = seeded(&seed) % 2000;
    U32(game_at(0x939ed8), 0) = seeded(&seed);
}
// The list: up to eight items 0x40 apart, some linked (forward from 0x90d944), the one passed (at 0) linked or not, with
// random flags; a destructor's object at +0x14 has the recorder vtable.
static const struct region item_regions[] = {{0x90d944, 8}, {0, 0}};
static void setup_items(uint8_t *s, uint32_t seed) {
    uint32_t n = seeded(&seed) % 6, prev = 0, first = 0;
    for (uint32_t i = 0; i < 8; i++) {
        uint8_t *o = s + 0x40 * i;
        U32(o, 4) = seeded(&seed) & ~2u, U32(o, 0x18) = 0, U32(o, 0x1c) = 0;
    }
    uint32_t start = seeded(&seed) & 1;  // the passed item (0) on the list or not
    for (uint32_t i = start ? 0 : 1; i <= n; i++) {
        uint8_t *o = s + 0x40 * i;
        U32(o, 4) |= 2, U32(o, 0x18) = prev;
        if (prev) U32(PTR(prev), 0x1c) = (uint32_t)(uintptr_t)o;
        else first = (uint32_t)(uintptr_t)o;
        prev = (uint32_t)(uintptr_t)o;
    }
    if (seeded(&seed) % 4 == 0 && !start) U32(s, 0x18) = (uint32_t)(uintptr_t)(s + 0x40);  // a stray neighbour
    U32(game_at(ITEM_FIRST), 0) = first;
    U32(game_at(ITEM_LAST), 0) = prev;
    U32(s, 0x14) = seeded(&seed) & 1 ? (uint32_t)(uintptr_t)(s + 0x300) : 0;
    U32(s, 0x300) = vrec_table();
}
// ReportIf's windows given the recorder vtable; the panel word +8 from 3 to 6; the two global windows' vtables swapped.
static const struct region close_regions[] = {{0x7b39e8, 4}, {0x7b4534, 4}, {0, 0}};
static void setup_close(uint8_t *s, uint32_t seed) {
    static const uint32_t at[] = {0xba0c, 0xc558, 0x1bf9c, 0x1d634, 0x1cae8};
    for (int i = 0; i < 5; i++) U32(s, at[i]) = vrec_table();
    I32(s, 8) = 3 + (int32_t)(seeded(&seed) % 4);
    U32(game_at(0x7b39e8), 0) = vrec_table();
    U32(game_at(0x7b4534), 0) = vrec_table();
}
// The network set-up window's two blocks set or not, its window at 0x4f7c given the recorder vtable.
static void setup_ns_close(uint8_t *s, uint32_t seed) {
    U32(s, 0x772c) = seeded(&seed) & 1 ? 0x1234500 : 0;
    U32(s, 0x7730) = seeded(&seed) & 1 ? 0x1234600 : 0;
    U32(s, 0x4f7c) = vrec_table();
}
static const struct region net_regions[] = {{0x93f660, 4}, {0, 0}};
static void setup_net(uint8_t *s, uint32_t seed) {
    (void)s;
    U32(game_at(0x93f660), 0) = seeded(&seed) & 1;
}
// FreeLibrary's import slot: a recorder on the sweep's thread.
static void *free_lib_saved;
static int STD fake_free_lib(uint32_t h) {
    if (!on_sweep()) return ((int(STD *)(uint32_t))free_lib_saved)(h);
    ul2_spy_rec(0x669128, 0, (const uint32_t[5]){0, h}, 1);
    return 1;
}
static void setup_lib_free(uint8_t *s, uint32_t seed) {
    setup_lib(s, seed);
    U32(game_at(0x90db78), 0) = seeded(&seed) & 1 ? 0x10000000 + (seeded(&seed) & 0xfff0) : 0;
    U32(game_at(0x90db7c), 0) = seeded(&seed);
}
// A chain of +0x3c links, 0 to 5 long.
static void setup_chain(uint8_t *s, uint32_t seed) {
    uint32_t n = seeded(&seed) % 6;
    for (uint32_t i = 0; i < 6; i++) U32(s, 0x40 * i + 0x3c) = i < n ? (uint32_t)(uintptr_t)(s + 0x40 * (i + 1)) : 0;
}


// The loaded sounds' list: as setup_items, 0x60 apart, with the links at +0x40.. and the ends 0x90db20/0x90db1c.
static const struct region sound_list_regions[] = {{0x90db1c, 8}, {0, 0}};
static void setup_sound_list(uint8_t *s, uint32_t seed) {
    uint32_t n = seeded(&seed) % 6, prev = 0, first = 0;
    for (uint32_t i = 0; i < 8; i++) U32(s + 0x60 * i, 0x40) = seeded(&seed) & ~2u, U32(s + 0x60 * i, 0x44) = 0, U32(s + 0x60 * i, 0x48) = 0;
    uint32_t start = seeded(&seed) & 1;
    for (uint32_t i = start ? 0 : 1; i <= n; i++) {
        uint8_t *o = s + 0x60 * i;
        U32(o, 0x40) |= 2, U32(o, 0x44) = prev;
        if (prev) U32(PTR(prev), 0x48) = (uint32_t)(uintptr_t)o;
        else first = (uint32_t)(uintptr_t)o;
        prev = (uint32_t)(uintptr_t)o;
    }
    if (seeded(&seed) % 4 == 0 && !start) U32(s, 0x40) |= 2, U32(s, 0x44) = (uint32_t)(uintptr_t)(s + 0x60);  // a stray
    U32(game_at(0x90db20), 0) = first;
    U32(game_at(0x90db1c), 0) = prev;
}

// ---- Lane DA's set-ups for the toolkit's code nothing calls (0x5c0000-0x5effff) ------------------------------------

// Import slots swapped for recorders on the sweep's thread (elsewhere the call goes on to what was there). Each records
// its function as the slot's address and answers ul2_spy_answer; a rectangle passed in is recorded by its contents.
enum { IMP_BITBLT, IMP_GWL, IMP_CWP, IMP_ISEMPTY, IMP_SETRECT, IMP_GETDC, IMP_RELDC, IMP_SELECT, IMP_MOVETO, IMP_LINETO,
       IMP_RGN, IMP_CLIP, IMP_BRUSH, IMP_FILL, IMP_DELETE, IMP_TEXTCOL, IMP_COUNT };
static const uint32_t imp_slot[IMP_COUNT] = {0x669054, 0x66934c, 0x6692ac, 0x66933c, 0x669274, 0x66927c, 0x669280, 0x669060,
                                             0x669048, 0x6690c4, 0x669078, 0x669074, 0x6690cc, 0x669294, 0x669058, 0x6690b0};
static void *imp_was[IMP_COUNT];
#define WAS(i, type) ((type)imp_was[i])
static uint32_t rec_imp(int i, int n, const uint32_t *a) {
    uint32_t w[10] = {0};
    memcpy(w + 1, a, 4 * (size_t)(n < 9 ? n : 9));
    ul2_spy_rec(imp_slot[i], 0, w, (uint32_t)(n < 8 ? n : 8));
    return ul2_spy_answer;
}
static uint32_t STD fake_bitblt(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h,
                                uint32_t k) {
    if (!on_sweep())
        return WAS(IMP_BITBLT, uint32_t(STD *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                               uint32_t))(a, b, c, d, e, f, g, h, k);
    return rec_imp(IMP_BITBLT, 9, (const uint32_t[]){a, b, c, d, e, f, g, h, k});
}
static uint32_t gwl_answer;  // the object a window handle keeps
static uint32_t STD fake_gwl(uint32_t h, int32_t i) {
    if (!on_sweep()) return WAS(IMP_GWL, uint32_t(STD *)(uint32_t, int32_t))(h, i);
    rec_imp(IMP_GWL, 2, (const uint32_t[]){h, (uint32_t)i});
    return gwl_answer;
}
static uint32_t STD fake_cwp(uint32_t p, uint32_t h, uint32_t m, uint32_t w, uint32_t l) {
    if (!on_sweep()) return WAS(IMP_CWP, uint32_t(STD *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(p, h, m, w, l);
    return rec_imp(IMP_CWP, 5, (const uint32_t[]){p, h, m, w, l});
}
static uint32_t STD fake_isempty(const int32_t *r) {
    if (!on_sweep()) return WAS(IMP_ISEMPTY, uint32_t(STD *)(const int32_t *))(r);
    return rec_imp(IMP_ISEMPTY, 4, (const uint32_t *)r);
}
static uint32_t STD fake_setrect(int32_t *r, int32_t a, int32_t b, int32_t c, int32_t d) {
    if (!on_sweep()) return WAS(IMP_SETRECT, uint32_t(STD *)(int32_t *, int32_t, int32_t, int32_t, int32_t))(r, a, b, c, d);
    r[0] = a, r[1] = b, r[2] = c, r[3] = d;
    return rec_imp(IMP_SETRECT, 4, (const uint32_t[]){(uint32_t)a, (uint32_t)b, (uint32_t)c, (uint32_t)d});
}
static uint32_t STD fake_getdc(uint32_t h) {
    if (!on_sweep()) return WAS(IMP_GETDC, uint32_t(STD *)(uint32_t))(h);
    return rec_imp(IMP_GETDC, 1, &h);
}
#define FAKE2(name, i)                                                                                           \
    static uint32_t STD name(uint32_t a, uint32_t b) {                                                         \
        if (!on_sweep()) return WAS(i, uint32_t(STD *)(uint32_t, uint32_t))(a, b);                              \
        return rec_imp(i, 2, (const uint32_t[]){a, b});                                                          \
    }
FAKE2(fake_reldc, IMP_RELDC)
FAKE2(fake_select, IMP_SELECT)
FAKE2(fake_clip, IMP_CLIP)
FAKE2(fake_textcol, IMP_TEXTCOL)
static uint32_t STD fake_moveto(uint32_t dc, uint32_t x, uint32_t y, void *old) {
    if (!on_sweep()) return WAS(IMP_MOVETO, uint32_t(STD *)(uint32_t, uint32_t, uint32_t, void *))(dc, x, y, old);
    return rec_imp(IMP_MOVETO, 4, (const uint32_t[]){dc, x, y, (uint32_t)(uintptr_t)old});
}
static uint32_t STD fake_lineto(uint32_t dc, uint32_t x, uint32_t y) {
    if (!on_sweep()) return WAS(IMP_LINETO, uint32_t(STD *)(uint32_t, uint32_t, uint32_t))(dc, x, y);
    return rec_imp(IMP_LINETO, 3, (const uint32_t[]){dc, x, y});
}
static uint32_t STD fake_rgn(const int32_t *r) {
    if (!on_sweep()) return WAS(IMP_RGN, uint32_t(STD *)(const int32_t *))(r);
    return rec_imp(IMP_RGN, 4, (const uint32_t *)r);
}
static uint32_t STD fake_brush(uint32_t c) {
    if (!on_sweep()) return WAS(IMP_BRUSH, uint32_t(STD *)(uint32_t))(c);
    return rec_imp(IMP_BRUSH, 1, &c);
}
static uint32_t STD fake_fill(uint32_t dc, const int32_t *r, uint32_t br) {
    if (!on_sweep()) return WAS(IMP_FILL, uint32_t(STD *)(uint32_t, const int32_t *, uint32_t))(dc, r, br);
    return rec_imp(IMP_FILL, 6, (const uint32_t[]){dc, (uint32_t)r[0], (uint32_t)r[1], (uint32_t)r[2], (uint32_t)r[3], br});
}
static uint32_t STD fake_delete(uint32_t o) {
    if (!on_sweep()) return WAS(IMP_DELETE, uint32_t(STD *)(uint32_t))(o);
    return rec_imp(IMP_DELETE, 1, &o);
}
static void *const imp_fake[IMP_COUNT] = {
    (void *)fake_bitblt, (void *)fake_gwl,    (void *)fake_cwp,    (void *)fake_isempty, (void *)fake_setrect, (void *)fake_getdc,
    (void *)fake_reldc,  (void *)fake_select, (void *)fake_moveto, (void *)fake_lineto,  (void *)fake_rgn,     (void *)fake_clip,
    (void *)fake_brush,  (void *)fake_fill,   (void *)fake_delete, (void *)fake_textcol};
static void gdi_swap(int on) {
    for (int i = 0; i < IMP_COUNT; i++) {
        void **slot = game_at(imp_slot[i]);
        if (on) imp_was[i] = *slot, *slot = imp_fake[i];
        else *slot = imp_was[i];
    }
}

// A DirectDraw surface whose methods (stdcall, `this` first) record their calls as 0x20000 + the slot: GetDC (0x44) gives
// ul2_spy_answer as the DC, Lock (0x64) the scratch's pixel block and pitch; each answers dd_hr.
static uint32_t dd_hr, lock_pitch, lock_bits;
static uint32_t dd_rec(uint32_t off, const uint32_t *a, int n) {
    uint32_t w[10] = {0};
    memcpy(w + 1, a, 4 * (size_t)n);
    ul2_spy_rec(0x20000 + off, 0, w, (uint32_t)n);
    return ul2_spy_answer;
}
static uint32_t STD dd_getdc(void *s, uint32_t *dc) {
    *dc = dd_rec(0x44, (const uint32_t[]){(uint32_t)(uintptr_t)s}, 1);
    return dd_hr;
}
static uint32_t STD dd_releasedc(void *s, uint32_t dc) {
    dd_rec(0x68, (const uint32_t[]){(uint32_t)(uintptr_t)s, dc}, 2);
    return dd_hr;
}
static uint32_t STD dd_lock(void *s, uint32_t rect, uint32_t *desc, uint32_t flags, uint32_t ev) {
    dd_rec(0x64, (const uint32_t[]){(uint32_t)(uintptr_t)s, rect, desc[0], flags, ev}, 5);
    if (!dd_hr) desc[4] = lock_pitch, desc[9] = lock_bits;
    return dd_hr;
}
static uint32_t STD dd_unlock(void *s, uint32_t p) {
    dd_rec(0x80, (const uint32_t[]){(uint32_t)(uintptr_t)s, p}, 2);
    return dd_hr;
}
static void *dd_vt[0x30];
static uint32_t dd_table(void) {
    dd_vt[0x44 / 4] = (void *)dd_getdc, dd_vt[0x68 / 4] = (void *)dd_releasedc;
    dd_vt[0x64 / 4] = (void *)dd_lock, dd_vt[0x80 / 4] = (void *)dd_unlock;
    return (uint32_t)(uintptr_t)dd_vt;
}

// More recorder slots for the window's table, and the window's callbacks (cdecl).
#define VREC2(off) static uint32_t UL_THIS vrec_##off(void *o, uint32_t a, uint32_t b) { ul2_spy_rec(0x10000 + off, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0, a, b}, 2); return 0x5100 + off; }
#define VREC3(off) static uint32_t UL_THIS vrec_##off(void *o, uint32_t a, uint32_t b, uint32_t c) { ul2_spy_rec(0x10000 + off, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0, a, b, c}, 3); return 0x5100 + off; }
VREC0(0x1c) VREC0(0x38) VREC0(0xf8) VREC1(0x3c) VREC1(0x78) VREC2(0x44) VREC2(0x70) VREC2(0x74) VREC2(0x4c) VREC2(0x7c)
VREC2(0x98) VREC2(0x9c) VREC2(0x80) VREC3(0x11c) VREC3(0x154)
static uint32_t UL_THIS vrec_0x40(void *o, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    ul2_spy_rec(0x10040, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0, a, b, c, d}, 4);
    return 0x5140;
}
static uint32_t UL_THIS vrec_0xc(void *o, uint32_t a, uint32_t b, uint32_t c) {
    ul2_spy_rec(0x1000c, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0, a, b, c}, 3);
    return ul2_spy_answer;
}
static uint32_t vrec_5c_ans;
static uint32_t UL_THIS vrec_0x5c(void *o) {
    ul2_spy_rec(0x1005c, (uint32_t)(uintptr_t)o, (const uint32_t[5]){0}, 0);
    return vrec_5c_ans;
}
static void cb_rec0(void) { ul2_spy_rec(0x30404, 0, (const uint32_t[5]){0}, 0); }
static void cb_rec2(uint32_t x, uint32_t y) { ul2_spy_rec(0x30408, 0, (const uint32_t[5]){0, x, y}, 2); }
// A Buffer's table: slot 4 takes no argument.
static void *bvt[0x10];
static uint32_t buf_table(void) {
    bvt[1] = (void *)vrec_0x8;  // (records as slot 8, answers 0x5108)
    return (uint32_t)(uintptr_t)bvt;
}
static uint32_t win_table(void) {
    vrec_table();
    static const struct {
        uint16_t off;
        void *fn;
    } more[] = {{0x1c, (void *)vrec_0x1c},   {0x38, (void *)vrec_0x38}, {0xf8, (void *)vrec_0xf8}, {0x3c, (void *)vrec_0x3c},
                {0x78, (void *)vrec_0x78},   {0x44, (void *)vrec_0x44}, {0x70, (void *)vrec_0x70}, {0x74, (void *)vrec_0x74},
                {0x4c, (void *)vrec_0x4c},   {0x7c, (void *)vrec_0x7c}, {0x98, (void *)vrec_0x98}, {0x9c, (void *)vrec_0x9c},
                {0x80, (void *)vrec_0x80},   {0x11c, (void *)vrec_0x11c}, {0x154, (void *)vrec_0x154},
                {0x40, (void *)vrec_0x40},   {0x5c, (void *)vrec_0x5c}, {0xc, (void *)vrec_0xc}};
    for (size_t i = 0; i < sizeof more / sizeof more[0]; i++) vrec_vt[more[i].off / 4] = more[i].fn;
    return (uint32_t)(uintptr_t)vrec_vt;
}

// A window in the scratch with the recorder table, random flags (closed, hidden, 0x10 and the frame bits), its palette
// word matching the current palette's or not, the callbacks set or not and two neighbours at 0x18.. with the table.
static void setup_win(uint8_t *s, uint32_t seed) {
    U32(s, 0) = win_table();
    uint32_t r = seeded(&seed);
    U32(s, 0x98) = (r & 1 ? 0x200000 : 0) | (r & 0x3c) | (r & 0x40 ? 0x30000000 : 0) | (r & 0x80 ? 0x1000 : 0) | (r & 0x100 ? 0x800 : 0);
    if (seeded(&seed) % 3) U32(s, 0x98) &= ~0x200000u;
    s[0x9c] = seeded(&seed) % 4 == 0 ? 8 : 0;
    vrec_5c_ans = seeded(&seed) & 1;
    // a palette of its own at 0x1b00 (the sweep's first run comes before the game has made one)
    uint8_t *pal = s + 0x1b00;
    for (int i = 0; i < 0x404; i += 4) U32(pal, i) = seeded(&seed);
    U32(game_at(0x9b8180), 0) = (uint32_t)(uintptr_t)pal;
    // the default frame sprites (none yet at the first run)
    for (int i = 0; i < 11; i++) U32(game_at(0x9b3394), 4 * i) = seeded(&seed) | 1;
    U32(s, 0x184) = seeded(&seed) & 1 ? U32(pal, 0x400) : seeded(&seed);
    static const uint16_t cbs[] = {0x404, 0x408, 0x40c, 0x410, 0x414};
    for (int i = 0; i < 5; i++) U32(s, cbs[i]) = seeded(&seed) & 1 ? (uint32_t)(uintptr_t)(i ? (void *)cb_rec2 : (void *)cb_rec0) : 0;
    static const uint16_t kids[] = {0x18, 0x1c, 0x20, 0x44, 0x48, 0x4c, 0x50, 0x68, 0x6c};
    for (int i = 0; i < 9; i++) U32(s, kids[i]) = seeded(&seed) & 1 ? (uint32_t)(uintptr_t)(s + 0x1000 + 0x10 * i) : 0;
    for (int i = 0; i < 9; i++) U32(s, 0x1000 + 0x10 * i) = win_table();
    // the owner at 0xc4, with its rectangle; the window's own
    U32(s, 0xc4) = seeded(&seed) % 4 ? (uint32_t)(uintptr_t)(s + 0x1200) : 0;
    for (int i = 0; i < 4; i++) I32(s, 0x1200 + 0x14c + 4 * i) = (int32_t)(seeded(&seed) % 900), I32(s, 0x14c + 4 * i) = (int32_t)(seeded(&seed) % 900);
    // the window's size and DIB height for the dissolve, a sprite array at 0x1400 (some null), sprites with sizes
    I32(s, 0x4c4) = 1 + (int32_t)(seeded(&seed) % 800);
    I32(s, 0x4c8) = -(1 + (int32_t)(seeded(&seed) % 300));
    for (int i = 0; i < 11; i++) {
        U32(s, 0x1400 + 4 * i) = seeded(&seed) % 6 ? (uint32_t)(uintptr_t)(s + 0x1500 + 0x40 * i) : 0;
        I32(s, 0x1500 + 0x40 * i + 0x18) = (int32_t)(seeded(&seed) % 60), I32(s, 0x1500 + 0x40 * i + 0x1c) = (int32_t)(seeded(&seed) % 60);
    }
    // a rectangle and a cursor at 0x1800; the default frame sprites are the game's
    for (int i = 0; i < 4; i++) I32(s, 0x1800 + 4 * i) = (int32_t)(seeded(&seed) % 1000) - 50;
    U32(s, 0x1810) = seeded(&seed) & 1;
    gwl_answer = seeded(&seed) % 4 ? (uint32_t)(uintptr_t)s : 0;
    spy_mask_on = 1, spy_ans_base = 0x6700, spy_ans_step = 1;
    spy_zero_mask = seeded(&seed) & seeded(&seed);  // about a quarter of the answers 0
    dd_hr = seeded(&seed) % 4 == 0;
    U32(game_at(0x9b3ab0), 0) = seeded(&seed) % 3;
    U32(game_at(0x9b7b2c), 0) = seeded(&seed) & 1 ? 0x7dc0 : 0;
    U32(game_at(0x9bc498), 0) = seeded(&seed) & 1 ? (uint32_t)(uintptr_t)(s + 0x1900) : 0;
    U32(s, 0x1900) = dd_table();
    U32(game_at(0x9b7ab8), 0) = 0;
    U32(game_at(0x9b3a54), 0) = seeded(&seed);
    // a tile Buffer at 0x1a00 (width and negative height, never 0)
    I32(s, 0x1a00 + 0x80) = 20 + (int32_t)(seeded(&seed) % 70);
    I32(s, 0x1a00 + 0x84) = -(20 + (int32_t)(seeded(&seed) % 70));
}
static const struct region win_regions[] = {{0x9b8180, 4}, {0x9b3394, 0x2c}, {0x9b3ab0, 4}, {0x9b7b2c, 4}, {0x9bc498, 4}, {0x9b7ab8, 4}, {0x9b3a54, 4}, {0, 0}};

// A Buffer for the text colour and the line: its own table, a DirectDraw surface or not, a DC or not, the count, a
// pixel block of 64 rows of 0x80 bytes at 0x2000 as the DIB's and the lock's, and a clip rectangle inside it.
static void setup_buf(uint8_t *s, uint32_t seed) {
    U32(s, 0) = buf_table();
    U32(s, 0x50) = seeded(&seed) % 3 == 0 ? (uint32_t)(uintptr_t)(s + 0x2000) : 0;
    U32(s, 0x54) = seeded(&seed) % 4 ? (uint32_t)(uintptr_t)(s + 0x2000) : 0;
    U32(s, 0x58) = seeded(&seed) & 1 ? (uint32_t)(uintptr_t)(s + 0x1900) : 0;
    U32(s, 0x1900) = dd_table();
    U32(s, 0x60) = seeded(&seed) & 1 ? 0x7dc1 : 0;
    U32(s, 0x64) = seeded(&seed) & 1 ? 0x7dc2 : 0;
    I32(s, 0x68) = (int32_t)(seeded(&seed) % 3);
    I32(s, 0x6c) = (int32_t)(seeded(&seed) % 3);
    U32(s, 0x50c) = seeded(&seed) % 4;
    U32(s, 0x4a8) = 0x80;
    lock_pitch = 0x80, lock_bits = (uint32_t)(uintptr_t)(s + 0x2000);
    I32(s, 0x20) = (int32_t)(seeded(&seed) % 40), I32(s, 0x24) = (int32_t)(seeded(&seed) % 20);
    I32(s, 0x28) = 60 + (int32_t)(seeded(&seed) % 60), I32(s, 0x2c) = 30 + (int32_t)(seeded(&seed) % 30);
    U32(s, 0x52c) = seeded(&seed), U32(s, 0x530) = seeded(&seed), U32(s, 0x534) = seeded(&seed);
    U32(s, 0x100) = seeded(&seed), U32(s, 0x104) = seeded(&seed), U32(s, 0x108) = seeded(&seed) & 1;  // a font
    spy_mask_on = 1, spy_ans_base = 0x6700, spy_ans_step = 1;
    spy_zero_mask = seeded(&seed) & seeded(&seed);
    dd_hr = seeded(&seed) % 4 == 0;
}
// A line inside the 0x80 × 64 block whatever the clipping (a flat line's runs drift right of it by up to 0x141 bytes,
// still inside the scratch compared): from the seed, never flat with dy 0 (the original divides by zero there).
static int32_t line_args[4];
static void pick_line(uint32_t seed) {
    do {
        line_args[0] = (int32_t)(seeded(&seed) % 0x80), line_args[1] = (int32_t)(seeded(&seed) % 64);
        line_args[2] = (int32_t)(seeded(&seed) % 0x80), line_args[3] = (int32_t)(seeded(&seed) % 64);
    } while (line_args[1] == line_args[3] && line_args[0] != line_args[2]);
}
// The children's list: the parent at 0x3000 with 0 to 5 children's nodes in a ring at 0x3100 (0x20 apart), the
// cursor somewhere on it, an arena (0x3800) or not; the window itself maybe among the children. The allocators answer
// blocks at 0x4000 on (the mask makes some fail).
static void setup_children(uint8_t *s, uint32_t seed) {
    uint8_t *par = s + 0x3000;
    U32(s, 0x98) = seeded(&seed) % 4 == 0 ? (seeded(&seed) & 1 ? 0x200000 : 0x1000) : 0;
    s[0x9c] = seeded(&seed) % 6 == 0 ? 8 : 0;
    U32(par, 0x98) = seeded(&seed) % 5 == 0 ? 0x1000 : 0;
    uint32_t n = seeded(&seed) % 6;
    I32(par, 0xd4) = (int32_t)n;
    U32(par, 0xdc) = seeded(&seed) & 1 ? (uint32_t)(uintptr_t)(s + 0x3800) : 0;
    uint32_t mine = seeded(&seed) % (n + 2);  // which child is the window (none when past the end)
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *node = s + 0x3100 + 0x20 * i;
        U32(node, 4) = i == mine ? (uint32_t)(uintptr_t)s : (uint32_t)(uintptr_t)(s + 0x3600 + 4 * i);
        U32(node, 8) = seeded(&seed) & 1 ? (uint32_t)(uintptr_t)(s + 0x3700 + 4 * i) : 0;
        U32(node, 0xc) = (uint32_t)(uintptr_t)(s + 0x3100 + 0x20 * ((i + 1) % n));
        U32(node, 0x10) = (uint32_t)(uintptr_t)(s + 0x3100 + 0x20 * ((i + n - 1) % n));
    }
    U32(par, 0xcc) = n ? (uint32_t)(uintptr_t)(s + 0x3100) : 0;
    U32(par, 0xd0) = n ? (uint32_t)(uintptr_t)(s + 0x3100 + 0x20 * (seeded(&seed) % n)) : 0;
    I32(par, 0xd8) = (int32_t)(seeded(&seed) % 5) - 1;
    U32(s, 0xc4) = seeded(&seed) % 5 ? (uint32_t)(uintptr_t)par : 0;
    spy_mask_on = 1, spy_ans_base = (uint32_t)(uintptr_t)(s + 0x4000), spy_ans_step = 0x20;
    spy_zero_mask = seeded(&seed) % 3 == 0 ? 1u << (seeded(&seed) % 3) : 0;
}
// The palette's colour for the fill, and the PCX probe's stack Buffer recorded by its offset.
static void setup_pcx(uint8_t *s, uint32_t seed) {
    (void)s;
    spy_mask_on = 1, spy_ans_base = 0x6700, spy_ans_step = 1;
    spy_zero_mask = seeded(&seed) & 2;
}

static void run_harness(void) {
    uint32_t s = rnd();
#define H(name, ecx, n, a0, a1, a2, a3, setup, size, regions)                                                    \
    do {                                                                                                         \
        struct hcase c = {&stats_##name, (const void *)orig_##name, (const void *)name, ecx, n, {a0, a1, a2, a3}, setup, size, \
                          regions};                                                                              \
        harness(&c, s);                                                                                          \
    } while (0)
#define HN(name, ecx, n, a0, a1, a2, a3, setup, size, regions)                                                   \
    do {                                                                                                         \
        struct hcase c = {&stats_##name, (const void *)orig_##name, (const void *)name, ecx, n, {a0, a1, a2, a3}, setup, size, \
                          regions, 1};                                                                           \
        harness(&c, s);                                                                                          \
    } while (0)
    for (int flag = 0; flag < 2; flag++) {
        H(netsetup_scalar_dtor, SCR_ARG, 1, flag, 0, 0, 0, NULL, 0x100, NULL);
        H(netsetup_thunk_buf, SCR_ARG + 0x1000, 1, flag, 0, 0, 0, NULL, 0, NULL);
        H(worldwin_scalar_dtor, SCR_ARG, 1, flag, 0, 0, 0, NULL, 0x100, NULL);
        H(worldwin_thunk_buf, SCR_ARG + 0x1000, 1, flag, 0, 0, 0, NULL, 0, NULL);
        H(reportwin_scalar_dtor, SCR_ARG, 1, flag, 0, 0, 0, NULL, 0x100, NULL);
        H(reportwin_thunk_buf, SCR_ARG + 0x1000, 1, flag, 0, 0, 0, NULL, 0, NULL);
        H(setupwin_scalar_dtor, SCR_ARG, 1, flag, 0, 0, 0, NULL, 0x100, NULL);
        H(setupwin_thunk_buf, SCR_ARG + 0x1000, 1, flag, 0, 0, 0, NULL, 0, NULL);
        H(planwin_scalar_dtor, SCR_ARG + 0x22050, 1, flag, 0, 0, 0, NULL, 0x100, NULL);
        H(planwin_thunk_win, SCR_ARG + 0x1000, 1, flag, 0, 0, 0, setup_pw_thunk, 0x1000, NULL);
        H(planwin_thunk_buf, SCR_ARG + 0x1000, 1, flag, 0, 0, 0, setup_pw_buf, 0x1000, NULL);
        H(button_thunk_buf, SCR_ARG + 0x1000, 1, flag, 0, 0, 0, NULL, 0, NULL);
    }
    // The plan window's virtual-base thunks, given three words.
#define HT(name)                                                                                                    \
    {                                                                                                               \
        struct hcase c = {&stats_##name, (const void *)orig_##name, (const void *)name, SCR_ARG + 0x1000, 3,        \
                          {0x11 + s % 7, 0x22, 0x33}, setup_pw_thunk, 0x1000, NULL, 0, 1};                         \
        harness(&c, s);                                                                                             \
    }
    HT(ul2_pw_vt_60); HT(ul2_pw_vt_70); HT(ul2_pw_vt_80); HT(ul2_pw_vt_90); HT(ul2_pw_vt_a0); HT(ul2_pw_vt_b0);
    HT(ul2_pw_vt_c0); HT(ul2_pw_vt_d0); HT(ul2_pw_vt_e0); HT(ul2_pw_vt_f0); HT(ul2_pw_vt_100); HT(ul2_pw_vt_110);
    HT(ul2_pw_vt_120); HT(ul2_pw_vt_130);
#undef HT
    H(rw_timer_b_cb, 0x77, 1, SCR_ARG + 0x40, 0, 0, 0, NULL, 0, NULL);
    H(rw_shade_cb, 0x77, 1, SCR_ARG + 0x40, 0, 0, 0, NULL, 0, NULL);
    H(ri_blink_cb, 0x77, 1, SCR_ARG + 0x40, 0, 0, 0, NULL, 0, NULL);
    for (int up = 0; up < 2; up++) {
        ul2_spy_answer = up ? 0x1234 : 0;
        H(reportif_done, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0, NULL);
        H(reportwin_hide, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0, NULL);
    }
    ul2_spy_answer = 0x5678;
    for (uint32_t k = 0; k < 4; k++) {
        H(planwin_blink, SCR_ARG, 0, 0, 0, 0, 0, setup_blink, SCRATCH, NULL);
        s += 1;
    }
    H(ea_player_ctor, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x200, NULL);
    for (uint32_t k = 0; k < 4; k++) {
        H(sound_lib_call_2, 0, 2, 0x10 + k, 0x20, 0, 0, setup_lib, 0, lib_regions);
        H(sound_lib_open, 0, 3, 0x10 + k, 0x20, 0x30, 0, setup_lib, 0, lib_regions);
        s += 1;
    }
    H(planwin_static_init, 0, 0, 0, 0, 0, 0, NULL, 0, NULL);
    H(planwin_static_exit, 0, 0, 0, 0, 0, 0, NULL, 0, NULL);
    for (int k = 0; k < 8; k++) {
        uint32_t v = rnd() % 3000;
        H(setupwin_scale_x_fn, SCR_ARG, 1, v, 0, 0, 0, setup_scale, 0xa20, NULL);
        H(setupwin_scale_y_fn, SCR_ARG, 1, v, 0, 0, 0, setup_scale, 0xa20, NULL);
    }
    // The stubs, given three words.
#define HS(name) H(name, 0x99, 3, 1, 2, 3, 0, NULL, 0, NULL)
    HS(ul2_zero_4_51a0); HS(ul2_zero_4_5840); HS(ul2_zero_c_5850); HS(ul2_zero_4_5890); HS(ul2_zero_4_5ad0);
    HS(ul2_zero_c_5ae0); HS(ul2_zero_4_5af0); HS(ul2_zero_4_dad0); HS(ul2_zero_4_dae0); HS(ul2_b_4_6430);
    HS(ul2_b_4_70d0); HS(ul2_b_0_70e0); HS(ul2_b_c_70f0); HS(ul2_b_c_7100); HS(ul2_b_c_7110); HS(ul2_b_c_7120);
    HS(ul2_b_4_93e0); HS(ul2_one_10_6320);
#undef HS
    // The layout initializers, in the CRT table's order, from the game's words and from random ones.
    for (uint32_t k = 0; k < 2; k++, s++) {
#define HL(addr, ...)                                                                                     \
    {                                                                                                     \
        struct hcase c = {&stats_layout_##addr, (const void *)orig_layout_##addr, (const void *)layout_##addr, 0, \
                          0, {0}, setup_layout, 0, layout_regions, 1};                                    \
        harness(&c, s);                                                                                   \
    }
        LAYOUT_LIST(HL)
#undef HL
    }
    // The draw rank over a sample of the map's squares.
    int32_t w = *game_map_half_width * 2, h = *game_map_height;
    if (U32(game_at(0x94a30c), 0) && w > 0 && h > 0)
        for (int k = 0; k < 64; k++) {
            int y = (int)(rnd() % (uint32_t)h), x = (int)(rnd() % (uint32_t)(w / 2)) * 2 + (y & 1);
            H(sq_draw_rank, 0, 2, (uint32_t)x, (uint32_t)y, 0, 0, NULL, 0, NULL);
        }
    // The map writer over another sample, with the editor's view off and on.
    if (U32(game_at(0x94a30c), 0) && w > 0 && h > 0)
        for (int k = 0; k < 32; k++) {
            int y = (int)(rnd() % (uint32_t)h), x = (int)(rnd() % (uint32_t)(w / 2)) * 2 + (y & 1);
            uint8_t *flags = game_at(0x9a64c0), keep = *flags;
            if (k & 1) *flags ^= 0x80;
            HN(map_square_reset, 0, 2, (uint32_t)x, (uint32_t)y, 0, 0, NULL, 0, NULL);
            *flags = keep;
        }
    // The treaty switch, the check box answering off and on, for single bits and random words.
    for (int k = 0; k < 8; k++, s++) {
        ul2_spy_answer = k & 1;
        uint32_t bit = k & 4 ? rnd() : 1u << (rnd() % 32);
        HN(diplo_treaty_pair, SCR_ARG, 1, bit, 0, 0, 0, setup_treaty, 0xa24, NULL);
    }
    ul2_spy_answer = 0x5678;
    for (int k = 0; k < 4; k++, s++) {
        HN(console_sort_by_key_entry, 0, 3, SCR_ARG, SCR_ARG + 0x100, (uint32_t)(k * 13 % 41), 0, setup_sort_key, 0x200, NULL);
        int n = *(int32_t *)game_at(0x9a64cc);
        if (n > 0 && n <= 512) HN(console_sort_bases, 0, 1, SCR_ARG, 0, 0, 0, setup_sort_bases, (uint32_t)(4 * n), NULL);
    }
    // The sound engine's unused code: the library's forward and clear, the sound class, the path table, the file set. The
    // C runtime's strcpy runs unrecorded (some of its copies are between buffers on the callers' own stacks); what the
    // copies leave in the scratch is compared.
    spy_silent[0] = 0x645460, spy_silent_n = 1;
    for (int k = 0; k < 4; k++, s++) {
        H(sound_lib_call_1, 0, 1, 0x10 + k, 0, 0, 0, setup_lib, 0, lib_regions);
        HN(sound_lib_clear, 0, 0, 0, 0, 0, 0, setup_lib, 0, lib_regions);
        H(sound_ctor_a, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x60, NULL);
        H(sound_ctor_b, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x60, NULL);
    }
    ul2_spy_answer = (uint32_t)(uintptr_t)(scratch + 0x200);
    for (int k = 0; k < 4; k++, s++) {
        uint32_t name = k & 2 ? SCR_ARG + 0x100 : 0;
        H(sound_set_name, SCR_ARG, 1, name, 0, 0, 0, setup_name, 0x240, NULL);
        H(sound_set_name_2, SCR_ARG, 1, name, 0, 0, 0, setup_name, 0x240, NULL);
    }
    for (int k = 0; k < 8; k++, s++) H(sound_open, SCR_ARG, 1, 0x20 + k, 0, 0, 0, setup_open, 0x700, lib_regions);
    ul2_spy_answer = (uint32_t)(uintptr_t)(scratch + 0xa000);
    for (int k = 0; k < 4; k++, s++) {
        H(path_node_ctor, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x110, NULL);
        H(path_table_ctor, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x220, NULL);
        HN(path_table_clear, SCR_ARG, 0, 0, 0, 0, 0, setup_path, 0xc300, NULL);
        H(path_table_remove, SCR_ARG, 1, SCR_ARG + 0x1000, 0, 0, 0, setup_path, 0xc300, NULL);
        HN(path_table_add, SCR_ARG, 1, SCR_ARG + 0xb000, 0, 0, 0, setup_path, 0xc300, NULL);
        HN(path_table_set_base, SCR_ARG, 1, SCR_ARG + 0xc100, 0, 0, 0, setup_path, 0xc300, NULL);
        HN(path_table_prefix, SCR_ARG, 1, SCR_ARG + 0xc200, 0, 0, 0, setup_path, 0xc300, NULL);
        H(path_table_base, SCR_ARG, 0, 0, 0, 0, 0, setup_path, 0x220, NULL);
    }
    ul2_spy_answer = (uint32_t)(uintptr_t)(scratch + 0x400);
    for (int k = 0; k < 8; k++, s++) {
        uint32_t v = rnd() % 300;
        H(sfile_init, SCR_ARG, 0, 0, 0, 0, 0, setup_sfile, 0x40, NULL);
        H(sfile_clear, SCR_ARG, 0, 0, 0, 0, 0, setup_sfile, 0x40, NULL);
        H(sfile_set_low, SCR_ARG, 1, v, 0, 0, 0, setup_sfile, 0x40, NULL);
        H(sfile_set_high, SCR_ARG, 1, v, 0, 0, 0, setup_sfile, 0x40, NULL);
        H(sfile_clear_2, SCR_ARG, 0, 0, 0, 0, 0, setup_sfile, 0x40, NULL);
        H(sfile_ctor_a, SCR_ARG, 0, 0, 0, 0, 0, setup_sfile, 0x40, NULL);
        H(sfile_ctor_b, SCR_ARG, 0, 0, 0, 0, 0, setup_sfile, 0x40, NULL);
        HN(sfile_dtor, SCR_ARG, 0, 0, 0, 0, 0, setup_sfile, 0x40, NULL);
        HN(sfile_set_file, SCR_ARG, 1, k & 4 ? 0 : SCR_ARG + 0x200, 0, 0, 0, setup_sfile, 0x500, NULL);
        HN(sfile_set_folder, SCR_ARG, 1, SCR_ARG + 0x240, 0, 0, 0, setup_sfile, 0x500, NULL);
        HN(sfile_set_second, SCR_ARG, 1, k & 4 ? 0 : SCR_ARG + 0x200, 0, 0, 0, setup_sfile, 0x500, NULL);
        H(sound_list_free_all, 0, 0, 0, 0, 0, 0, setup_list, 0x100, list_regions);
    }
    // The set-up window's idle method over made-up seats: the packets counted down by the spy on the receive.
    for (int k = 0; k < 6; k++, s++) {
        spy_seq_on = 1;
        H(netsetup_idle_method, SCR_ARG, 0, 0, 0, 0, 0, setup_idle, 0x7620, idle_regions);
        spy_seq_on = 0;
    }
    // The version warning, every call it makes answered by a spy: the BasePop's constructor spy gives the stack object
    // the words its inlined list ends read (fake_pop_ctor), and the object's addresses are recorded by their offset;
    // its start answers found and not found. strcpy (into the object's two text lines) runs unrecorded.
    spy_rel_first = 0x600860;
    spy_fake_ctor = fake_pop_ctor;
    spy_silent[0] = 0x645460, spy_silent_n = 1;
    for (int k = 0; k < 2; k++, s++) {
        ul2_spy_answer = (uint32_t)k;
        HN(version_warning, 0, 2, 0x687b58, 0x687b3c, 0, 0, NULL, 0, warn_regions);
    }
    spy_rel_first = 0;
    spy_fake_ctor = NULL;
    spy_silent_n = 0;
    spy_silent_n = 0;
    ul2_spy_answer = 0x5678;
    imports_swap(1);
    for (int k = 0; k < 8; k++, s++) H(sfile_pick, SCR_ARG, 0, 0, 0, 0, 0, setup_sfile, 0x40, NULL);
    for (int k = 0; k < 8; k++, s++) H(ea_poll, 0, 0, 0, 0, 0, 0, setup_poll, 0, poll_regions);
    for (int k = 0; k < 6; k++, s++)
        H(ea_letters_method, SCR_ARG, 4, SCR_ARG + 0x10, 20 + k, 30, (uint32_t)(k - 1), setup_letters, 0xe68, NULL);
    imports_swap(0);
    // Lane DA: WorldWin's code nothing calls, the abstract list item, ReportIf's dead closings, the set-up window's close,
    // the network notice, soundx.dll's release, the Wave's chain walk and the base sound's constructor and destructor.
    ul2_spy_answer = 0x6789;
    for (int k = 0; k < 4; k++, s++) {
        HN(worldwin_show_map_2, 0x8e9f60, 0, 0, 0, 0, 0, setup_ww, 0x300, ww_regions);
        HN(worldwin_show_world_2, 0x8e9f60, 0, 0, 0, 0, 0, setup_ww, 0x300, ww_regions);
        HN(worldwin_video_rect, 0, 0, 0, 0, 0, 0, setup_vrect, 0, vrect_regions);
        HN(worldwin_redraw_update_2, SCR_ARG, 2, 3 + k, 7, 0, 0, setup_ww, 0x300, ww_regions);
    }
    for (int k = 0; k < 16; k++, s++) {
        H(item_ctor, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x40, NULL);
        HN(item_dtor, SCR_ARG, 0, 0, 0, 0, 0, setup_items, 0x340, item_regions);
        H(item_append, SCR_ARG, 0, 0, 0, 0, 0, setup_items, 0x340, item_regions);
        H(item_remove, SCR_ARG, 0, 0, 0, 0, 0, setup_items, 0x340, item_regions);
        H(item_remove, SCR_ARG + 0x80, 0, 0, 0, 0, 0, setup_items, 0x340, item_regions);
        H(wave_chain_end, SCR_ARG, 1, 0x77, 0, 0, 0, setup_chain, 0x180, NULL);
        H(sound_list_remove, SCR_ARG, 0, 0, 0, 0, 0, setup_sound_list, 0x300, sound_list_regions);
        H(sound_list_remove, SCR_ARG + 0x60, 0, 0, 0, 0, 0, setup_sound_list, 0x300, sound_list_regions);
    }
    for (int k = 0; k < 4; k++, s++) {
        HN(reportif_close_labs, SCR_ARG, 0, 0, 0, 0, 0, setup_close, 0x1d640, close_regions);
        HN(reportif_close_energy, SCR_ARG, 0, 0, 0, 0, 0, setup_close, 0x1d640, close_regions);
        HN(reportif_close_projects, SCR_ARG, 0, 0, 0, 0, 0, setup_close, 0x1d640, close_regions);
        HN(reportif_close_security, SCR_ARG, 0, 0, 0, 0, 0, setup_close, 0x1d640, close_regions);
        HN(reportif_close_intel, SCR_ARG, 0, 0, 0, 0, 0, setup_close, 0x1d640, close_regions);
        HN(netsetup_close, SCR_ARG, 0, 0, 0, 0, 0, setup_ns_close, 0x7734, NULL);
        HN(net_notice, 0, 0, 0, 0, 0, 0, setup_net, 0, net_regions);
        H(sound_base_ctor, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x40, NULL);
        HN(sound_base_dtor, SCR_ARG, 0, 0, 0, 0, 0, NULL, 0x40, NULL);
    }
    {
        void **slot = game_at(0x669128);
        free_lib_saved = *slot, *slot = (void *)fake_free_lib;
        for (int k = 0; k < 4; k++, s++) HN(sound_lib_free, 0, 0, 0, 0, 0, 0, setup_lib_free, 0, lib_regions);
        *slot = free_lib_saved;
    }
    ul2_spy_answer = 0;
    // Lane DA: the toolkit's code nothing calls (0x5c0000-0x5effff), with the GDI imports given recorders.
#define HX(name, ecx, noans, setup, size, regions, n, ...)                                                       \
    do {                                                                                                         \
        struct hcase c = {&stats_##name, (const void *)orig_##name, (const void *)name, ecx, n, {__VA_ARGS__}, setup, size, \
                          regions, noans};                                                                       \
        harness(&c, s);                                                                                          \
    } while (0)
    ul2_spy_answer = 0x6789;
    gdi_swap(1);
    for (int k = 0; k < 16; k++, s++) {
        uint32_t r = s * 2654435761u, q = r * 2246822519u;
        HX(ul2_fwd_f8_98f0, SCR_ARG, 0, setup_win, 0x1b00, win_regions, 0, 0);
        HX(ul2_eight_10_fb40, 0x99, 0, NULL, 0, NULL, 4, 1, 2, 3, 4);
        HX(ul2_eight_14_2460, 0x99, 0, NULL, 0, NULL, 5, 1, 2, 3, 4, 5);
        HX(ul2_eight_14_2470, 0x99, 0, NULL, 0, NULL, 5, 1, 2, 3, 4, 5);
        HX(ul2_zero_8_d9c0, 0x99, 0, NULL, 0, NULL, 2, 1, 2);
        HX(ul2_zero_4_dfe0, 0x99, 0, NULL, 0, NULL, 1, 1);
        HX(gw_pic_a, SCR_ARG, 0, NULL, 0, NULL, 4, r, q, r >> 7, k);
        HX(gw_pic_b, SCR_ARG, 0, NULL, 0, NULL, 4, r, q, r >> 7, k);
        HX(gw_pic_c, SCR_ARG, 0, NULL, 0, NULL, 4, r, q, r >> 7, k);
        HX(gw_thunk_5b80, SCR_ARG, 0, NULL, 0, NULL, 0, 0);
        HX(gw_hwnd_40, 0, 0, setup_win, 0x1b00, win_regions, 4, 0x1234, r, q, k);
        HX(gw_hwnd_154, 0, 0, setup_win, 0x1b00, win_regions, 4, 0x1234, r, q, k);
        HX(gw_hwnd_11c, 0, 0, setup_win, 0x1b00, win_regions, 4, 0x1234, r, q, k);
        HX(gw_fit_screen, SCR_ARG, 0, setup_win, 0x1b00, win_regions, 0, 0);
        static const uint32_t msgs[] = {5, 0x20, 0x201, 0x0f};
        HX(gw_child_proc, 0, 0, setup_win, 0x1b00, win_regions, 4, 0x1234, msgs[k & 3], r, q);
        HX(gw_default_frame, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 0, 0);
        HX(gw_set_frame, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 1, k % 5 ? SCR_ARG + 0x1400 : 0);
        HX(clear_9b3a54, 0, 1, setup_win, 0, win_regions, 0, 0);
        HX(nine_ctor, SCR_ARG, 0, NULL, 0x30, NULL, 0, 0);
        HX(nine_dtor, SCR_ARG, 0, NULL, 0x30, NULL, 0, 0);
        HX(win_init_rect, SCR_ARG, 0, setup_win, 0x1b00, win_regions, 6, k % 4 ? SCR_ARG + 0x1800 : 0, r, q, r >> 8, q >> 8, k);
        HX(win_set_cursor_2, SCR_ARG, 0, setup_win, 0x1b00, win_regions, 1, k % 3 ? SCR_ARG + 0x1810 : 0);
        HX(win_center_owner, SCR_ARG, 0, setup_win, 0x1b00, win_regions, 0, 0);
        HX(win_rect_dropped, SCR_ARG, 0, NULL, 0, NULL, 4, r, q, r >> 9, q >> 13);
        HX(zl_zcalloc, 0, 0, NULL, 0, NULL, 3, r, k + 1, q & 0xff);
        HX(zl_zcfree, 0, 1, NULL, 0, NULL, 2, r, q);
        HX(win_event_460, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 0, 0);
        HX(win_event_4a0, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 2, r, k & 1);
        HX(win_button_4d0, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 3, r & 0x3ff, q & 0x3ff, k & 1);
        HX(win_button_570, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 3, r & 0x3ff, q & 0x3ff, k & 1);
        HX(win_button_610, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 3, r & 0x3ff, q & 0x3ff, k & 1);
        HX(win_button_6b0, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 3, r & 0x3ff, q & 0x3ff, k & 1);
        HX(gw_dissolve, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 0, 0);
        HX(gw_init_9, SCR_ARG, 0, setup_win, 0x1b00, win_regions, 9, r & 0x3ff, q & 0x3ff, (r >> 10) & 0x3ff, (q >> 10) & 0x3ff,
           k, (r & 0x3000000c) | (k & 1 ? 0x800 : 0), 7, 8, 9);
        HX(win_dc_line, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 6, r & 0x3ff, q & 0x3ff, (r >> 10) & 0x3ff, (q >> 10) & 0x3ff,
           0x9e70 + k, 0);
        HX(win_dc_frame, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 7, r & 0x3ff, q & 0x3ff, (r >> 10) & 0x3ff, (q >> 10) & 0x3ff,
           0x9e71, 0x9e72, 0);
        HX(win_dc_frame_rect, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 4, SCR_ARG + 0x1800, 0x9e71, 0x9e72, 0);
        HX(win_dc_tile, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 8, k % 5 ? SCR_ARG + 0x1a00 : 0, (r & 0xff) - 0x80,
           (q & 0xff) - 0x80, (r >> 8) & 0x3ff, (q >> 8) & 0x3ff, (r >> 20) % 300, (q >> 20) % 300, 0);
        HX(win_dc_fill, SCR_ARG, 1, setup_win, 0x1b00, win_regions, 6, r & 0x3ff, q & 0x3ff, (r >> 10) & 0x3ff, (q >> 10) & 0x3ff,
           (r >> 24) & 0xff, 0);
    }
    for (int k = 0; k < 24; k++, s++) {
        uint32_t r = s * 2654435761u;
        HX(buffer_text_colour, SCR_ARG, 1, setup_buf, 0x600, NULL, 1, (uint32_t)k % 4);
        HX(buffer_write_with_font, SCR_ARG, 0, setup_buf, 0x600, NULL, 3, k % 3 ? SCR_ARG + 0x100 : 0, r, r >> 7);
        pick_line(s);
        HX(buffer_line_5e07a0, SCR_ARG, 1, setup_buf, 0x4200, NULL, 5, (uint32_t)line_args[0], (uint32_t)line_args[1], (uint32_t)line_args[2],
           (uint32_t)line_args[3], r >> 24);
        HX(win_child_add_5ec9a0, SCR_ARG, 1, setup_children, 0x4100, NULL, 1, SCR_ARG + 0x3000);
        HX(win_child_remove_5ecb60, SCR_ARG, 1, setup_children, 0x4100, NULL, 0, 0);
    }
    spy_rel_first = 0x5d7210;
    for (int k = 0; k < 4; k++, s++) HX(gw_pcx_probe, SCR_ARG, 0, setup_pcx, 0, NULL, 4, s, s >> 3, k, 7);
    spy_rel_first = 0;
    gdi_swap(0);
    ul2_spy_answer = 0;
#undef HX
#undef H
#undef HN
    ul2_spy_answer = 0;
}

// ---- Twins ----------------------------------------------------------------------------------------------------------

#define TWIN_FN(name, call_orig, call_ours)                              \
    static uint32_t twin_orig_##name(void *o) { call_orig; return 0; } \
    static uint32_t twin_ours_##name(void *o) { call_ours; return 0; }
#define TWIN_RET(name, call_orig, call_ours)                                                \
    static uint32_t twin_orig_##name(void *o) { return (uint32_t)(uintptr_t)(call_orig); } \
    static uint32_t twin_ours_##name(void *o) { return (uint32_t)(uintptr_t)(call_ours); }
#define AT(k) ((uint8_t *)o + (k))

// The network set-up window's two settings blocks given heap blocks first, so that the destructor's frees are walked.
static void *netsetup_blocks(void *o) {
    U32(o, 0x772c) = (uint32_t)(uintptr_t)game_mem_get(0x40);
    U32(o, 0x7730) = (uint32_t)(uintptr_t)game_mem_get(0x40);
    return o;
}
TWIN_FN(netsetup_dtor, orig_netsetup_dtor(netsetup_blocks(o)), netsetup_dtor(netsetup_blocks(o)))
TWIN_FN(netsetup_check_dtor, orig_netsetup_check_dtor(AT(0x4454)), netsetup_check_dtor(AT(0x4454)))
TWIN_RET(netsetup_record_ctor, orig_netsetup_record_ctor(AT(0x40)), netsetup_record_ctor(AT(0x40)))
TWIN_FN(worldwin_dtor, orig_worldwin_dtor(o), worldwin_dtor(o))
TWIN_FN(reportwin_dtor, orig_reportwin_dtor(o), reportwin_dtor(o))
TWIN_FN(reportif_dtor, orig_reportif_dtor(o), reportif_dtor(o))
TWIN_RET(setupwin_ctor, orig_setupwin_ctor(o), setupwin_ctor(o))
TWIN_FN(setupwin_close, orig_setupwin_close(o), setupwin_close(o))
TWIN_FN(setupwin_dtor, orig_setupwin_dtor(o), setupwin_dtor(o))
TWIN_FN(planwin_dtor, orig_planwin_dtor(AT(0x22050)), planwin_dtor(AT(0x22050)))
#undef AT
static void after_setupwin(void *o) { orig_setupwin_dtor(o); }

static const uint32_t netsetup_slots[] = {0x772c, 0x7730, 0};
static const struct twin_class netsetup_class = {"NetSetup", 0x7734, 0x481c50, 0, netsetup_slots, NULL};
static const struct twin_class record_raw = {"player record", 0x200, 0, 0, NULL, NULL};
static const struct twin_class worldwin_class = {"WorldWin", 0x239d4, 0x4c4bf0, 0, NULL, NULL};
// (the FLIC's Palette's GDI palette, 0xee34 + 0x5bc + 0x400, is each twin's own)
static const uint32_t reportwin_slots[] = {0xf7f0, 0};
static const struct twin_class reportwin_class = {"ReportWin", 0xf914, 0x4ad6b0, 0, reportwin_slots, NULL};
static const struct twin_class reportif_class = {"ReportIf", 0x20304, 0x4ad170, 0, NULL, NULL};
static const struct twin_class setupwin_class = {"SetupWin", 0x1118 + 0x588, 0x4ad880, 0, NULL, NULL};
static const struct twin_class setupwin_raw = {"SetupWin ctor", 0x1118 + 0x588, 0, 0, NULL, NULL};
static const struct twin_class planwin_class = {"PlanWin", 0x22a1c, 0x48bcd0, 1, NULL, NULL};

struct twin_case {
    struct hook_stats *s;
    const struct twin_class *c;
    twin_fn o, n;
    void (*after)(void *);
};
#define CASE(cls, name) {&stats_##name, &cls, twin_orig_##name, twin_ours_##name, NULL}
#define CASE_CTOR(cls, name, after) {&stats_##name, &cls, twin_orig_##name, twin_ours_##name, after}

static void run_twins(void) {
    if (!uilife_twins_room(0x60000)) return;
    static const struct twin_case cases[] = {
        CASE(netsetup_class, netsetup_dtor), CASE(netsetup_class, netsetup_check_dtor),
        CASE(record_raw, netsetup_record_ctor), CASE(worldwin_class, worldwin_dtor),
        CASE(reportwin_class, reportwin_dtor), CASE(reportif_class, reportif_dtor),
        CASE_CTOR(setupwin_raw, setupwin_ctor, after_setupwin), CASE(setupwin_class, setupwin_close),
        CASE(setupwin_class, setupwin_dtor), CASE(planwin_class, planwin_dtor),
    };
    for (int round = 0; round < 2; round++) {
        uint8_t fill = (uint8_t)(round * 0x55 + 0x21);
        for (unsigned k = 0; k < sizeof cases / sizeof cases[0]; k++) {
            uilife_twin_build(cases[k].c, fill);
            cases[k].s->calls++;
            uilife_twin_check(cases[k].s, cases[k].c, cases[k].o, cases[k].n, cases[k].after);
        }
    }
}

static void uilife2_sweep(void) {
    if (!scratch) scratch = aligned_alloc(16, SCRATCH), snap = aligned_alloc(16, SCRATCH);
    if (!scratch || !snap) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    run_harness();
    run_twins();
    hooks_sweeping = sweeping;
}

// ---- Hooks ----------------------------------------------------------------------------------------------------------

#define SEH_ENTRY 0x55, 0x8b, 0xec, 0x6a, 0xff  // push ebp; mov ebp, esp; push -1
#define SCALAR_ENTRY 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1  // push ebp; mov ebp, esp; push esi; mov esi, ecx
#define SUB_THUNK(a, b, c, d) 0x81, 0xe9, a, b, 0x00, 0x00, 0xe9, c, d, 0xff, 0xff  // sub ecx, k; jmp
#define VB_THUNK(rel) 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0xe4, 0x05, 0x00, 0x00, 0xe9, B4(rel)  // sub ecx, [ecx-4]; sub ecx, 0x5e4; jmp
static const struct hook uilife2_hooks[] = {
    HOOK(0x4834e0, netsetup_dtor, SEH_ENTRY),
    HOOK(0x4837f0, netsetup_check_dtor, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x7e, 0x1c),  // push esi; mov esi, ecx; push edi; lea edi, [esi+0x1c]
    HOOK(0x483820, netsetup_record_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x88, 0x78, 0x01, 0x00, 0x00),  // mov eax, ecx; xor ecx, ecx; mov [eax+0x178], ecx
    HOOK(0x4837c0, netsetup_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x483840, netsetup_thunk_buf, SUB_THUNK(0x44, 0x04, 0x75, 0xff)),
    HOOK(0x4c4a70, worldwin_dtor, SEH_ENTRY),
    HOOK(0x4c4c70, worldwin_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x4c4ca0, worldwin_thunk_buf, SUB_THUNK(0x44, 0x04, 0xc5, 0xff)),
    HOOK(0x4ad3b0, reportwin_dtor, SEH_ENTRY),
    HOOK(0x4ad840, reportwin_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x4ad870, reportwin_thunk_buf, SUB_THUNK(0x44, 0x04, 0xc5, 0xff)),
    HOOK(0x4acda0, reportif_dtor, SEH_ENTRY),
    HOOK(0x4ad880, setupwin_ctor, SEH_ENTRY),
    HOOK(0x4ad9c0, setupwin_close, 0x55, 0x8b, 0xec, 0x51, 0x53),  // push ebp; mov ebp, esp; push ecx; push ebx
    HOOK(0x4ae790, setupwin_dtor, SEH_ENTRY),
    HOOK(0x4ae760, setupwin_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x4ae9a0, setupwin_thunk_buf, SUB_THUNK(0x44, 0x04, 0xb5, 0xfd)),
    HOOK(0x4ada80, setupwin_scale_x_fn, 0x55, 0x8b, 0xec, 0x8b, 0x81, 0x14, 0x0a, 0x00, 0x00),  // ...; mov eax, [ecx+0xa14]
    HOOK(0x4adaa0, setupwin_scale_y_fn, 0x55, 0x8b, 0xec, 0x8b, 0x89, 0x18, 0x0a, 0x00, 0x00),  // ...; mov ecx, [ecx+0xa18]
    HOOK(0x48bd80, planwin_dtor, SEH_ENTRY),
    HOOK(0x48bf20, planwin_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8d, 0xb1, 0xb0, 0xdf, 0xfd, 0xff),  // ...; lea esi, [ecx-0x22050]
    HOOK_CALL(0x48bf10, planwin_thunk_win, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0x00, 0x00, 0x00),  // sub ecx, [ecx-4]; jmp
    HOOK_CALL(0x48c040, planwin_thunk_buf, 0x2b, 0x89, 0xb8, 0xfb, 0xff, 0xff, SUB_THUNK(0x44, 0x04, 0xcf, 0xfe)),
    HOOK_CALL(0x4b3f80, button_thunk_buf, SUB_THUNK(0x44, 0x04, 0x95, 0xff)),
    HOOK_CALL(0x48bf60, ul2_pw_vt_60, VB_THUNK(0x46eb90 - 0x48bf6e)),
    HOOK_CALL(0x48bf70, ul2_pw_vt_70, 0x2b, 0x49, 0xfc, 0xe9, B4(0x48af30 - 0x48bf78)),
    HOOK_CALL(0x48bf80, ul2_pw_vt_80, VB_THUNK(0x46fa00 - 0x48bf8e)),
    HOOK_CALL(0x48bf90, ul2_pw_vt_90, VB_THUNK(0x46f880 - 0x48bf9e)),
    HOOK_CALL(0x48bfa0, ul2_pw_vt_a0, VB_THUNK(0x46f000 - 0x48bfae)),
    HOOK_CALL(0x48bfb0, ul2_pw_vt_b0, VB_THUNK(0x46eba0 - 0x48bfbe)),
    HOOK_CALL(0x48bfc0, ul2_pw_vt_c0, VB_THUNK(0x46ed30 - 0x48bfce)),
    HOOK_CALL(0x48bfd0, ul2_pw_vt_d0, VB_THUNK(0x46eff0 - 0x48bfde)),
    HOOK_CALL(0x48bfe0, ul2_pw_vt_e0, VB_THUNK(0x46ebe0 - 0x48bfee)),
    HOOK_CALL(0x48bff0, ul2_pw_vt_f0, VB_THUNK(0x46ec10 - 0x48bffe)),
    HOOK_CALL(0x48c000, ul2_pw_vt_100, VB_THUNK(0x46ebd0 - 0x48c00e)),
    HOOK_CALL(0x48c010, ul2_pw_vt_110, VB_THUNK(0x46f700 - 0x48c01e)),
    HOOK_CALL(0x48c020, ul2_pw_vt_120, VB_THUNK(0x46f8c0 - 0x48c02e)),
    HOOK_CALL(0x48c030, ul2_pw_vt_130, VB_THUNK(0x46f660 - 0x48c03e)),
    HOOK(0x49ffc0, rw_timer_b_cb, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),  // push ebp; mov ebp, esp; mov ecx, [ebp+8]
    HOOK(0x4a0250, rw_shade_cb, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    HOOK(0x4a4050, ri_blink_cb, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    HOOK(0x4a3930, reportif_done, 0x56, 0x8b, 0xf1, 0xb9, 0x78, 0x64, 0x87, 0x00),  // push esi; mov esi, ecx; mov ecx, ReportWin
    HOOK_CALL(0x4a5f20, reportwin_hide, 0xe8, 0x6b, 0x1f, 0x15, 0x00),  // call 0x5f7e90
    HOOK(0x48bc20, planwin_blink, 0x8b, 0x81, 0x68, 0x1a, 0x02, 0x00),  // mov eax, [ecx+0x21a68]
    HOOK(0x4bea30, ea_player_ctor, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0xdc, 0x08, 0x00, 0x00),  // push esi; mov esi, ecx; lea ecx, [esi+0x8dc]
    HOOK(0x4c5fb0, sound_lib_call_2, 0x55, 0x8b, 0xec, 0xa1, 0x78, 0xdb, 0x90, 0x00),  // ...; mov eax, [0x90db78]
    HOOK(0x4c6000, sound_lib_open, 0x55, 0x8b, 0xec, 0xa1, 0x7c, 0xdb, 0x90, 0x00),  // ...; mov eax, [0x90db7c]
    HOOK(0x48ae00, planwin_static_init, 0x6a, 0x01, 0xb9, 0x70, 0x4d, 0x83, 0x00),  // push 1; mov ecx, 0x834d70
    HOOK(0x48ae20, planwin_static_exit, 0xb9, 0xc0, 0x6d, 0x85, 0x00),  // mov ecx, 0x856dc0
    HOOK(0x4c99d0, sq_draw_rank, 0x55, 0x8b, 0xec, 0xa1, 0xf0, 0xfa, 0x68, 0x00),  // ...; mov eax, [0x68faf0]
    HOOK(0x4c6030, sound_lib_call_1, 0x55, 0x8b, 0xec, 0xa1, 0x7c, 0xdb, 0x90, 0x00),  // ...; mov eax, [0x90db7c]
    HOOK(0x4c6060, sound_lib_clear, 0x57, 0xb9, 0x0b, 0x00, 0x00, 0x00),  // push edi; mov ecx, 11
    HOOK(0x4c6080, sound_ctor_a, SEH_ENTRY),
    HOOK(0x4c75b0, sound_ctor_b, SEH_ENTRY),
    HOOK(0x4c6b60, sound_set_name, 0x55, 0x8b, 0xec, 0x56, 0x57),  // push ebp; mov ebp, esp; push esi; push edi
    HOOK(0x4c7cf0, sound_set_name_2, 0x55, 0x8b, 0xec, 0x56, 0x57),
    HOOK(0x4c6bb0, sound_open, SCALAR_ENTRY),
    HOOK(0x4c7270, path_node_ctor, 0x56, 0x8b, 0xf1, 0x68, 0x04, 0x01, 0x00, 0x00),  // push esi; mov esi, ecx; push 0x104
    HOOK(0x4c72a0, path_table_ctor, 0x53, 0x56, 0x8b, 0xf1, 0x57),  // push ebx; push esi; mov esi, ecx; push edi
    HOOK(0x4c7300, path_table_clear, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // ...; sub esp, 8
    HOOK(0x4c7380, path_table_remove, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // ...; mov eax, [ebp+8]
    HOOK(0x4c73c0, path_table_add, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // ...; sub esp, 0x10
    HOOK(0x4c74b0, path_table_set_base, SCALAR_ENTRY),
    HOOK(0x4c74f0, path_table_prefix, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x00, 0x02, 0x00, 0x00),  // ...; sub esp, 0x200
    HOOK(0x4c75a0, path_table_base, 0x8b, 0x81, 0x00, 0x02, 0x00, 0x00),  // mov eax, [ecx+0x200]
    HOOK(0x4c8070, sfile_init, 0x8b, 0xc1, 0x8b, 0x48, 0x08),  // mov eax, ecx; mov ecx, [eax+8]
    HOOK(0x4c8090, sfile_clear, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x48, 0x04),  // mov eax, ecx; xor ecx, ecx; mov [eax+4], ecx
    HOOK(0x4c80c0, sfile_set_low, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c80e0, sfile_set_high, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x4c8100, sfile_clear_2, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x48, 0x04),
    HOOK(0x4c8110, sfile_ctor_a, 0x56, 0x8b, 0xf1, 0x6a, 0x04),  // push esi; mov esi, ecx; push 4
    HOOK(0x4c8150, sfile_ctor_b, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),  // push esi; mov esi, ecx; push edi; xor edi, edi
    HOOK(0x4c8190, sfile_dtor, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x1c),  // push esi; mov esi, ecx; mov eax, [esi+0x1c]
    HOOK(0x4c81c0, sfile_set_folder, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),  // ...; sub esp, 0x100
    HOOK(0x4c8290, sfile_set_file, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),
    HOOK(0x4c8350, sfile_pick, 0x57, 0x8b, 0xf9, 0xf6, 0x47, 0x04, 0x01),  // push edi; mov edi, ecx; test byte [edi+4], 1
    HOOK(0x4c83a0, sfile_set_second, SCALAR_ENTRY),
    HOOK(0x4c83f0, sound_list_free_all, 0x8b, 0x0d, 0x20, 0xdb, 0x90, 0x00),  // mov ecx, [0x90db20]
    HOOK(0x483190, netsetup_idle_method, 0x56, 0x8b, 0xf1, 0xb9, 0x90, 0xcd, 0x93, 0x00),  // push esi; mov esi, ecx; mov ecx, daemon
    HOOK(0x4ce6b0, map_square_reset, 0x55, 0x8b, 0xec, 0x53, 0x56),  // push ebp; mov ebp, esp; push ebx; push esi
    HOOK(0x4da760, diplo_treaty_pair, 0x55, 0x8b, 0xec, 0x56, 0x57),  // push ebp; mov ebp, esp; push esi; push edi
    HOOK(0x4d5f70, console_sort_by_key_entry, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // push ebp; mov ebp, esp; sub esp, 8
    HOOK(0x4d5ff0, console_sort_bases, 0x55, 0x8b, 0xec, 0x51, 0xa1, 0xcc, 0x64, 0x9a, 0x00),  // ...; push ecx; mov eax, [0x9a64cc]
    HOOK(0x4bf390, ea_poll, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),  // push ebp; mov ebp, esp; sub esp, 0x1c
    HOOK(0x4bedc0, ea_letters_method, 0x55, 0x8b, 0xec, 0x51, 0x53),  // push ebp; mov ebp, esp; push ecx; push ebx
    HOOK(0x4c38e0, worldwin_show_map_2, 0x6a, 0x00, 0x68, 0xef, 0x03, 0x00, 0x00),  // push 0; push 0x3ef
    HOOK(0x4c3910, worldwin_show_world_2, 0x6a, 0x00, 0x68, 0xee, 0x03, 0x00, 0x00),  // push 0; push 0x3ee
    HOOK(0x4c3a70, worldwin_video_rect, 0xa1, 0x1c, 0xf5, 0x7a, 0x00),  // mov eax, [0x7af51c]
    HOOK(0x4c4610, worldwin_redraw_update_2, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0xff, 0x50, 0x30),  // push esi; mov esi, ecx; mov eax, [esi]; call [eax+0x30]
    HOOK(0x4c4d70, item_ctor, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),  // push esi; mov esi, ecx; push edi; xor edi, edi
    HOOK(0x4c4db0, item_dtor, 0xc7, 0x01, B4(0x66e098)),  // mov [ecx], 0x66e098
    HOOK(0x4c4cb0, item_append, 0x8b, 0x41, 0x1c, 0x33, 0xd2),  // mov eax, [ecx+0x1c]; xor edx, edx
    HOOK_JCC8(0x4c4d10, item_remove, 0xf6, 0x41, 0x04, 0x02, 0x75, 0x03),
    HOOK_JCC8(0x4c63d0, sound_list_remove, 0xf6, 0x41, 0x40, 0x02, 0x75, 0x03),  // test byte [ecx+0x40], 2; jne  // test byte [ecx+4], 2; jne
    HOOK(0x4a8470, reportif_close_labs, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0xd0, 0xa2, 0x00, 0x00),  // push esi; mov esi, ecx; lea ecx, [esi+0xa2d0]
    HOOK(0x4a9020, reportif_close_energy, 0x56, 0x8b, 0xf1, 0xb9, 0x84, 0xbe, 0x87, 0x00),  // push esi; mov esi, ecx; mov ecx, 0x87be84
    HOOK(0x4aa930, reportif_close_projects, 0x8b, 0x41, 0x08, 0x83, 0xf8, 0x04),  // mov eax, [ecx+8]; cmp eax, 4
    HOOK(0x4abe30, reportif_close_security, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x9c, 0xbf, 0x01, 0x00),  // push esi; mov esi, ecx; mov eax, [esi+0x1bf9c]
    HOOK(0x4ac980, reportif_close_intel, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0xd0, 0xa2, 0x00, 0x00),
    HOOK(0x481d10, netsetup_close, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x2c, 0x77, 0x00, 0x00),  // push esi; mov esi, ecx; mov eax, [esi+0x772c]
    HOOK(0x4cd060, net_notice, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // mov eax, [0x93f660]
    HOOK(0x4c5f70, sound_lib_free, 0xa1, 0x78, 0xdb, 0x90, 0x00),  // mov eax, [0x90db78]
    HOOK(0x4c7080, wave_chain_end, 0x8b, 0x41, 0x3c, 0x85, 0xc0),  // mov eax, [ecx+0x3c]; test eax, eax
    HOOK(0x4c8410, sound_base_ctor, 0x56, 0x8b, 0xf1, 0x6a, 0x24),  // push esi; mov esi, ecx; push 0x24
    HOOK(0x4c8450, sound_base_dtor, 0xc7, 0x01, B4(0x66e444)),  // mov [ecx], 0x66e444
    // Lane DA: the toolkit's code nothing calls (0x5c0000-0x5effff).
    HOOK(0x5c98f0, ul2_fwd_f8_98f0, 0x8b, 0x01, 0xff, 0xa0, 0xf8, 0x00, 0x00, 0x00),  // mov eax, [ecx]; jmp [eax+0xf8]
    HOOK(0x5dfb40, ul2_eight_10_fb40, 0xb8, 0x08, 0x00, 0x00, 0x00),
    HOOK(0x5e2460, ul2_eight_14_2460, 0xb8, 0x08, 0x00, 0x00, 0x00),
    HOOK(0x5e2470, ul2_eight_14_2470, 0xb8, 0x08, 0x00, 0x00, 0x00),
    HOOK(0x5ed9c0, ul2_zero_8_d9c0, 0x33, 0xc0, 0xc2, 0x08, 0x00),
    HOOK(0x5edfe0, ul2_zero_4_dfe0, 0x33, 0xc0, 0xc2, 0x04, 0x00),
#define GW_FWD 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x54, 0x24, 0x0c  // mov eax, [esp+0x10]; mov edx, [esp+0xc]
    HOOK(0x5d5470, gw_pic_a, GW_FWD),
    HOOK(0x5d54a0, gw_pic_b, GW_FWD),
    HOOK(0x5d54d0, gw_pic_c, GW_FWD),
    HOOK_CALL(0x5d5b70, gw_thunk_5b80, 0xe9, B4(0xb)),  // jmp 0x5d5b80
    HOOK(0x5d5b80, gw_dissolve, 0x83, 0xec, 0x0c, 0xa1, B4(0x9b8180)),  // sub esp, 0xc; mov eax, [0x9b8180]
    HOOK(0x5d5c50, gw_child_proc, 0x8b, 0x44, 0x24, 0x08, 0x56, 0x83, 0xf8, 0x05),  // mov eax, [esp+8]; push esi; cmp eax, 5
#define GW_HWND 0x8b, 0x44, 0x24, 0x04, 0x6a, 0xeb  // mov eax, [esp+4]; push -21
    HOOK(0x5d6350, gw_hwnd_11c, GW_HWND),
    HOOK(0x5d6380, gw_hwnd_40, GW_HWND),
    HOOK(0x5d63b0, gw_hwnd_154, GW_HWND),
    HOOK(0x5d5590, gw_fit_screen, 0x8b, 0x15, B4(0x9b7b1c)),  // mov edx, [0x9b7b1c]
    HOOK(0x5d68c0, gw_set_frame, 0x8b, 0x44, 0x24, 0x04, 0x53),  // mov eax, [esp+4]; push ebx
    HOOK(0x5d6ec0, gw_default_frame, 0xf7, 0x81, 0x98, 0x00, 0x00, 0x00, B4(0x30000000)),
    HOOK_CALL(0x5d50f0, gw_init_9, 0x56, 0x57, 0x8b, 0xf1, 0xe8, B4(0x5d4e40 - 0x5d50f9)),  // ...; call 0x5d4e40
    HOOK(0x5d7f20, gw_pcx_probe, 0x6a, 0xff, 0x68, B4(0x662bf2)),  // push -1; push 0x662bf2
    HOOK(0x5d8360, clear_9b3a54, 0xc7, 0x05, B4(0x9b3a54), B4(0)),
    HOOK(0x5dab90, buffer_text_colour, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x46, 0x50),
    HOOK(0x5db400, buffer_write_with_font, 0x53, 0x55, 0x56, 0x8d, 0xb1, B4(0x52c)),
    HOOK(0x5e07a0, buffer_line_5e07a0, 0x81, 0xec, B4(0x88)),  // sub esp, 0x88
    HOOK(0x5e35d0, nine_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),
    HOOK(0x5e35f0, nine_dtor, 0x33, 0xc0, 0x89, 0x01, 0x89, 0x41, 0x04),
    HOOK(0x5ec630, win_init_rect, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0),  // mov eax, [esp+4]; test eax, eax
    HOOK(0x5ec780, win_set_cursor_2, 0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2),
    HOOK(0x5ec9a0, win_child_add_5ec9a0, 0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x87, B4(0x98)),
    HOOK(0x5ecb60, win_child_remove_5ecb60, 0x56, 0x8b, 0xb1, B4(0xc4)),
    HOOK(0x5ed700, win_center_owner, 0x83, 0xec, 0x10, 0x53, 0x56),
    HOOK(0x5edff0, win_rect_dropped, 0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x10),
    HOOK(0x5ee460, win_event_460, 0x56, 0x8b, 0xf1, 0x89, 0x35, B4(0x9b7ab8)),
    HOOK(0x5ee4a0, win_event_4a0, 0xf7, 0x81, 0x98, 0x00, 0x00, 0x00, B4(0x200000)),
#define WIN_BTN 0x56, 0x8b, 0xf1, 0xf7, 0x86, 0x98, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00  // ...; test [esi+0x98], 0x200000
    HOOK(0x5ee4d0, win_button_4d0, WIN_BTN),
    HOOK(0x5ee570, win_button_570, WIN_BTN),
    HOOK(0x5ee610, win_button_610, WIN_BTN),
    HOOK(0x5ee6b0, win_button_6b0, WIN_BTN),
    HOOK(0x5ef1e0, win_dc_line, 0xa1, B4(0x9b3ab0)),
    HOOK(0x5ef310, win_dc_frame, 0x51, 0xa1, B4(0x9b3ab0)),
    HOOK(0x5ef640, win_dc_frame_rect, 0x83, 0xec, 0x0c, 0x8b, 0x44, 0x24, 0x10),
    HOOK(0x5ef950, win_dc_tile, 0x83, 0xec, 0x18, 0x53, 0x55, 0x56, 0x57),
    HOOK(0x5efba0, win_dc_fill, 0xa1, B4(0x9b3ab0)),
    HOOK(0x4c51a0, ul2_zero_4_51a0, 0x33, 0xc0, 0xc2, 0x04, 0x00),  // xor eax, eax; ret 4
    HOOK(0x4c5840, ul2_zero_4_5840, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    HOOK(0x4c5850, ul2_zero_c_5850, 0x33, 0xc0, 0xc2, 0x0c, 0x00),
    HOOK(0x4c5890, ul2_zero_4_5890, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    HOOK(0x4c5ad0, ul2_zero_4_5ad0, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    HOOK(0x4c5ae0, ul2_zero_c_5ae0, 0x33, 0xc0, 0xc2, 0x0c, 0x00),
    HOOK(0x4c5af0, ul2_zero_4_5af0, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    HOOK(0x4adad0, ul2_zero_4_dad0, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    HOOK(0x4adae0, ul2_zero_4_dae0, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    HOOK(0x4c6430, ul2_b_4_6430, 0xb8, 0x0b, 0x00, 0x00, 0x00),  // mov eax, 0xb (then ret 4)
    HOOK(0x4c70d0, ul2_b_4_70d0, 0xb8, 0x0b, 0x00, 0x00, 0x00),
    HOOK(0x4c70e0, ul2_b_0_70e0, 0xb8, 0x0b, 0x00, 0x00, 0x00),
    HOOK(0x4c70f0, ul2_b_c_70f0, 0xb8, 0x0b, 0x00, 0x00, 0x00),
    HOOK(0x4c7100, ul2_b_c_7100, 0xb8, 0x0b, 0x00, 0x00, 0x00),
    HOOK(0x4c7110, ul2_b_c_7110, 0xb8, 0x0b, 0x00, 0x00, 0x00),
    HOOK(0x4c7120, ul2_b_c_7120, 0xb8, 0x0b, 0x00, 0x00, 0x00),
    HOOK(0x4c93e0, ul2_b_4_93e0, 0xb8, 0x0b, 0x00, 0x00, 0x00),
    HOOK(0x4a6320, ul2_one_10_6320, 0xb8, 0x01, 0x00, 0x00, 0x00),  // mov eax, 1 (then ret 0x10)
    // the layout initializers, each starting with `mov eax, [word]`
    HOOK(0x48d550, layout_0x48d550, 0xa1, 0x6c, 0x6b, 0x68, 0x00),
    HOOK(0x48d560, layout_0x48d560, 0xa1, 0x70, 0x6b, 0x68, 0x00),
    HOOK(0x48d570, layout_0x48d570, 0xa1, 0x6c, 0x6b, 0x68, 0x00),
    HOOK(0x48d590, layout_0x48d590, 0xa1, 0x70, 0x6b, 0x68, 0x00),
    HOOK(0x48d5b0, layout_0x48d5b0, 0xa1, 0xec, 0x77, 0x85, 0x00),
    HOOK(0x48d5d0, layout_0x48d5d0, 0xa1, 0xe8, 0x77, 0x85, 0x00),
    HOOK(0x48d5f0, layout_0x48d5f0, 0xa1, 0x78, 0x6b, 0x68, 0x00),
    HOOK(0x48d610, layout_0x48d610, 0xa1, 0x84, 0x6b, 0x68, 0x00),
    HOOK(0x48d630, layout_0x48d630, 0xa1, 0xe8, 0x77, 0x85, 0x00),
    HOOK(0x48d650, layout_0x48d650, 0xa1, 0x74, 0x6b, 0x68, 0x00),
    HOOK(0x48d670, layout_0x48d670, 0xa1, 0x78, 0x6b, 0x68, 0x00),
    HOOK(0x48d690, layout_0x48d690, 0xa1, 0x9c, 0x78, 0x85, 0x00),
    HOOK(0x48d6b0, layout_0x48d6b0, 0xa1, 0x98, 0x78, 0x85, 0x00),
    HOOK(0x48d6d0, layout_0x48d6d0, 0xa1, 0x74, 0x6b, 0x68, 0x00),
    HOOK(0x48d6f0, layout_0x48d6f0, 0xa1, 0x88, 0x78, 0x85, 0x00),
    HOOK(0x48d710, layout_0x48d710, 0xa1, 0x84, 0x78, 0x85, 0x00),
    HOOK(0x48d730, layout_0x48d730, 0xa1, 0x74, 0x6b, 0x68, 0x00),
    HOOK(0x48d750, layout_0x48d750, 0xa1, 0xc8, 0x78, 0x85, 0x00),
    HOOK(0x48d760, layout_0x48d760, 0xa1, 0xe8, 0x77, 0x85, 0x00),
    HOOK(0x48d770, layout_0x48d770, 0xa1, 0x74, 0x6b, 0x68, 0x00),
    HOOK(0x48d790, layout_0x48d790, 0xa1, 0xb0, 0x78, 0x85, 0x00),
    HOOK(0x48d7b0, layout_0x48d7b0, 0xa1, 0xd8, 0x77, 0x85, 0x00),
    HOOK(0x48d7d0, layout_0x48d7d0, 0xa1, 0xdc, 0x77, 0x85, 0x00),
    HOOK(0x48d7f0, layout_0x48d7f0, 0xa1, 0x8c, 0x6b, 0x68, 0x00),
    HOOK(0x48d810, layout_0x48d810, 0xa1, 0xbc, 0x78, 0x85, 0x00),
    HOOK(0x48d820, layout_0x48d820, 0xa1, 0x74, 0x6b, 0x68, 0x00),
};
extern struct hook_module uirec_module;
struct hook_module uilife2_module = {"uilife2", uilife2_hooks, HOOK_COUNT(uilife2_hooks), uilife2_sweep, &uirec_module, -1};

// The version warning, in a module of its own listed before soundeng's, whose sweep puts a shadow-only recorder on it
// (a hook installed after a shadow-only one at the same address would be skipped); uilife2's sweep checks it.
static const struct hook uilife2_early_hooks[] = {
    HOOK(0x4c9080, version_warning, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // ...; mov eax, fs:0
    // zlib's zcalloc and zcfree: here, before zlib's module, whose sweep's shadow-only pool must chain in front.
    HOOK(0x640a50, zl_zcalloc, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),  // mov eax, [esp+0xc]; mov ecx, [esp+8]
    HOOK(0x640a70, zl_zcfree, 0x8b, 0x44, 0x24, 0x08, 0x50),  // mov eax, [esp+8]; push eax
};
struct hook_module uilife2_early_module = {"uilife2_early", uilife2_early_hooks, HOOK_COUNT(uilife2_early_hooks), NULL, NULL, -1};

// The spies: shadow-only, in front of whatever is installed at each address (the original's bytes are given for when
// nothing is).
#define SPY_HOOK(addr, call, ...)                                                                                     \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)ul2_spy_##addr,           \
     (void *)ul2_spy_##addr, &ul2_spy_tramp_##addr, &(struct hook_stats){"uilife2_spy_" #addr}, 1, call}
static const struct hook uilife2_spy_hooks[] = {
    SPY_HOOK(0x4834e0, 0, SEH_ENTRY), SPY_HOOK(0x4ad3b0, 0, SEH_ENTRY), SPY_HOOK(0x4ae790, 0, SEH_ENTRY),
    SPY_HOOK(0x4c4a70, 0, SEH_ENTRY), SPY_HOOK(0x48bd80, 0, SEH_ENTRY),
    SPY_HOOK(0x5d4dd0, 0, 0x6a, 0xff, 0x68, 0x2a, 0x2b, 0x66, 0x00),
    SPY_HOOK(0x64557f, 1, 0xff, 0x74, 0x24, 0x04, 0xe8, 0x6a, 0xf9, 0xff, 0xff),
    SPY_HOOK(0x4837c0, 0, SCALAR_ENTRY), SPY_HOOK(0x4ad840, 0, SCALAR_ENTRY), SPY_HOOK(0x4ae760, 0, SCALAR_ENTRY),
    SPY_HOOK(0x4c4c70, 0, SCALAR_ENTRY), SPY_HOOK(0x48bf20, 0, 0x55, 0x8b, 0xec, 0x56, 0x8d, 0xb1, 0xb0, 0xdf, 0xfd, 0xff),
    SPY_HOOK(0x4b3f20, 0, SCALAR_ENTRY), SPY_HOOK(0x50ef50, 0, 0x55, 0x8b, 0xec, 0x51, 0x53),
    SPY_HOOK(0x48af30, 0, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x2c),
    SPY_HOOK(0x46fa00, 0, 0xf7, 0x81, 0x04, 0xc3, 0xff, 0xff, 0x00, 0x00, 0x00, 0x80),
    SPY_HOOK(0x46f880, 0, 0x8b, 0x81, 0x0c, 0xc3, 0xff, 0xff), SPY_HOOK(0x46f000, 0, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x68),
    SPY_HOOK(0x46eba0, 0, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    SPY_HOOK(0x46ed30, 0, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    SPY_HOOK(0x46ebe0, 0, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    SPY_HOOK(0x46ec10, 0, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    SPY_HOOK(0x46f700, 0, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10), SPY_HOOK(0x46f8c0, 0, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    SPY_HOOK(0x46f660, 0, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    SPY_HOOK(0x49fe40, 0, 0x56, 0x8b, 0xf1, 0x57, 0x6a, 0x41), SPY_HOOK(0x4a0100, 0, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    SPY_HOOK(0x4a4060, 0, 0x56, 0x8b, 0xf1, 0xb9, 0x60, 0x9f, 0x8e, 0x00),
    SPY_HOOK(0x5ee280, 0, 0x8b, 0x15, 0xe4, 0x7a, 0x9b, 0x00), SPY_HOOK(0x45d380, 0, 0x55, 0x8b, 0xec, 0x51, 0x56),
    SPY_HOOK(0x5f7e90, 0, 0xf6, 0x81, 0x9c, 0x00, 0x00, 0x00, 0x01),
    SPY_HOOK(0x5d7210, 0, 0x6a, 0xff, 0x68, 0x5e, 0x2b, 0x66, 0x00), SPY_HOOK(0x48bcd0, 0, SEH_ENTRY),
    SPY_HOOK(0x645398, 1, 0xff, 0x74, 0x24, 0x04, 0xe8, 0x79, 0xff, 0xff, 0xff),
    SPY_HOOK(0x60ec10, 0, 0x8b, 0x01, 0x53, 0x55, 0x56), SPY_HOOK(0x55b870, 0, 0x55, 0x8b, 0xec, 0x8b, 0x0d, 0x84, 0x92, 0x93, 0x00),
    SPY_HOOK(0x55b760, 0, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x10), SPY_HOOK(0x591d60, 0, 0x55, 0x8b, 0xec, 0xa1, 0xf0, 0xfa, 0x68, 0x00),
    SPY_HOOK(0x5c2020, 0, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x18), SPY_HOOK(0x591e50, 0, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x10),
    SPY_HOOK(0x46af40, 0, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c), SPY_HOOK(0x5dbd00, 0, 0x83, 0xec, 0x14, 0x53, 0x55, 0x56),
    SPY_HOOK(0x64558a, 0, 0x6a, 0x01, 0xff, 0x74, 0x24, 0x08), SPY_HOOK(0x530320, 0, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    SPY_HOOK(0x600860, 0, 0x6a, 0xff, 0x68, 0xf8, 0x2d, 0x66, 0x00), SPY_HOOK(0x601bf0, 0, 0x81, 0xec, 0x0c, 0x01, 0x00, 0x00),
    SPY_HOOK(0x602600, 0, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00), SPY_HOOK(0x600f00, 0, 0x51, 0xa1, 0xcc, 0x8d, 0x9b, 0x00),
    SPY_HOOK(0x5fa870, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x06), SPY_HOOK(0x406910, 0, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    SPY_HOOK(0x608e10, 0, 0x6a, 0xff, 0x68, 0xe4, 0x2e, 0x66, 0x00), SPY_HOOK(0x402970, 0, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    SPY_HOOK(0x401060, 0, 0x55, 0x8b, 0xec, 0x51, 0x53), SPY_HOOK(0x5e3820, 0, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    SPY_HOOK(0x607da0, 0, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x8e, 0x1c, 0x0a, 0x00, 0x00),
    SPY_HOOK(0x607040, 0, 0x6a, 0xff, 0x68, 0x94, 0x2e, 0x66, 0x00), SPY_HOOK(0x5d45b0, 0, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    SPY_HOOK(0x645460, 0, 0x57, 0x8b, 0x7c, 0x24, 0x08),
    SPY_HOOK(0x62b870, 0, 0x8b, 0x44, 0x24, 0x08, 0x56), SPY_HOOK(0x5edcd0, 0, 0x53, 0x8b, 0xd9, 0x56, 0x57),
    SPY_HOOK(0x5ed9d0, 0, 0x83, 0xec, 0x14, 0x56, 0x8b, 0xf1), SPY_HOOK(0x5d5890, 0, 0x83, 0xec, 0x18, 0x56, 0x8b, 0xf1),
    SPY_HOOK(0x609f20, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x06), SPY_HOOK(0x4c3a40, 0, 0x6a, 0x00, 0x6a, 0xff, 0xb9, 0x2c, 0xd1, 0x7c, 0x00),
    SPY_HOOK(0x47a890, 0, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00), SPY_HOOK(0x644ef2, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    SPY_HOOK(0x646ed0, 0, 0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c),  // calloc: push ebx; push esi; mov esi, [esp+0xc]
    SPY_HOOK(0x5fa830, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x06), SPY_HOOK(0x629210, 0, 0x51, 0x53, 0x55, 0x8b, 0xd9),
    SPY_HOOK(0x614f30, 0, 0x56, 0x8b, 0xf1, 0x33, 0xc0), SPY_HOOK(0x60e7c0, 0, 0x56, 0x8b, 0xf1, 0x33, 0xc0),    SPY_HOOK(0x5d7a10, 0, 0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0), SPY_HOOK(0x5d7a30, 0, 0x6a, 0xff, 0x68, B4(0x662b88)),
    SPY_HOOK(0x5d7ae0, 0, 0x8b, 0x54, 0x24, 0x04, 0x85, 0xd2), SPY_HOOK(0x5d5b80, 0, 0x83, 0xec, 0x0c, 0xa1, B4(0x9b8180)),
    SPY_HOOK(0x5ebd80, 0, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00), SPY_HOOK(0x5f1820, 0, 0x83, 0xec, 0x30, 0x53, 0x55, 0x56),
    SPY_HOOK(0x5ed7d0, 0, 0x8a, 0x81, B4(0x9c), 0x56), SPY_HOOK(0x5de8f0, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x54),
    SPY_HOOK(0x5f2c60, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x0d, B4(0x9b8180)), SPY_HOOK(0x5fe460, 0, 0xa1, B4(0x9bc494)),
    SPY_HOOK(0x5ec690, 0, 0xa1, B4(0x9b3ab0)), SPY_HOOK(0x5e3503, 0, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x46, 0x50),
    SPY_HOOK(0x5ec6f0, 0, 0xa1, B4(0x9b3ab0)), SPY_HOOK(0x5e3563, 0, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    SPY_HOOK(0x5d9be0, 0, 0x83, 0xec, 0x20, 0x53, 0x55, 0x56), SPY_HOOK(0x5d4e40, 1, 0x56, 0x57, 0x8b, 0xf1, 0xe8, B4(0x5eb640 - 0x5d4e49)),
    SPY_HOOK(0x5ec680, 0, 0x33, 0xc0, 0xc2, 0x24, 0x00), SPY_HOOK(0x5d7030, 0, 0x8a, 0x81, B4(0x98), 0x53),
    SPY_HOOK(0x5eef60, 0, 0x8b, 0x44, 0x24, 0x04, 0x56), SPY_HOOK(0x5d7670, 0, 0x83, 0xec, 0x74, 0x8b, 0x84, 0x24, B4(0x80)),
    SPY_HOOK(0x5d7de0, 0, 0x6a, 0xff, 0x68, B4(0x662bc7)), SPY_HOOK(0x5d7470, 0, 0x53, 0x55, 0x56, 0x8b, 0xf1, 0x57),
    SPY_HOOK(0x5db450, 0, 0x83, 0xec, 0x14, 0x55, 0x56), SPY_HOOK(0x5d4680, 0, 0x83, 0xec, 0x50, 0x53, 0x56),
    SPY_HOOK(0x5d4510, 0, 0x8b, 0x44, 0x24, 0x04, 0x50),
};
struct hook_module uilife2_spies_module = {"uilife2_spies", uilife2_spy_hooks, HOOK_COUNT(uilife2_spy_hooks), NULL, NULL, -1};
