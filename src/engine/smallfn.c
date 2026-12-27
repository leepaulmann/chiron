// Chiron: the small toolkit functions in 0x5f0000-0x63ffff that no screen module took: the this-adjusting thunks of the
// dialog widgets' and the Buffer-side windows' virtual tables, the widgets' deleting destructors and their sprite list,
// the SpriteBox's init overloads, CheckBox_close, the rectangle helpers, the let-go helper, the window list's clears,
// the BasePop's write_check, the Palette class's close and a few stubs; and the small uncalled methods that only the
// padding before them shows (the scroll-bar forwarders 0x5f8530..0x5f8590, the Model's work Buffers' atexit handlers
// 0x616ac0/0x616b00, the word setters and clears, the group destructor 0x5f8630, the sprite list's close 0x6116c0,
// the generator's state 0x625800, the CD letter 0x6003a0, the jump 0x608c00, the look clear and copy 0x62bd40/0x62bdd0,
// the list's widest text 0x604ea0, the reparenting callback 0x5f4d50, the owner setter 0x5f4d90, six of the old
// window procedure's message crackers (0x5f1230..0x5f1420), its palette handlers 0x5f1070/0x5f1150, its paint
// handlers 0x5f1340/0x5f13b0, WM_ACTIVATE 0x5f1480, the minimize and restore 0x5f2830 and the mouse move 0x5f2290
// and the constant stubs of five bytes).
// Copyright (C) 2026 Chiron contributors. GPL-3.0-or-later.
//
// None of these has a shadow check: the game's calls run ours in every mode, as a screen's do. They are checked by
// this module's sweep instead, chained from jacknet_lib's, on scratch memory: each function runs once as the original
// (through its trampoline) and once as ours, from the same bytes, with every game function it calls patched over for
// the length of the run with a recorder (a jmp to a stub that logs `this`, the arguments and the return address's
// caller-visible effects, answers a made-up value and pops what the callee pops), the CRT's free mocked for pointers
// into the scratch block, and the import a function uses swapped. The two runs' call logs, answers, popped bytes,
// scratch bytes and the game words they write are compared.
//
// The thunks are written in assembly (their whole job is the register arithmetic in front of a jump; a C version
// would have to know each target's arguments), as the original's: `sub ecx,[ecx-4]` (the virtual base's
// displacement kept just below the part), `sub ecx,[ecx-0x448]` then `sub ecx,0x444` (the Buffer part's), `sub
// ecx,[ecx-4]` then `sub ecx,0xa18` (the Dialog part's) or a plain `sub ecx,0x444`, then a jump to the target.
//
// Quirks kept: the window list's clear (0x5f86f0) writes its count word twice and leaves the cursor word; its deleting
// twin (0x5f8770) also writes the count twice; the sprite list's destructor (0x6116e0) frees the block only when the
// saved list head is 0 and clears the head in either case; 0x616890 leaves eax as its caller had it.
//
// Left to the original: the lone `ret`/`ret N` stubs (0x5f54b0, 0x5f54c0, 0x5f54d0, 0x5f6a40, 0x5fe4f0, 0x606310,
// 0x611040, 0x611050, 0x612960, 0x6339a0, 0x6339b0, 0x634c20, 0x639380, 0x63b930, 0x63c500 is jacksess.c's; and those
// found after padding: 0x5fd280, 0x5fd290, 0x5fd2a0, 0x614350, 0x616d90, 0x618250..0x618270, 0x618290, 0x6183a0,
// 0x62a710, 0x62aaf0, 0x62ab00, 0x62acc0, 0x62b5f0, 0x62d150, 0x62ee80, 0x62ee90, 0x631a10, 0x63c9c0), the three- and
// four-byte answers (`xor eax,eax; ret`: 0x5fc9e0, 0x5fd2b0, 0x62d140; `mov eax,ecx; ret`: 0x616d70, 0x634ba0), all
// too short for a jump.

#include <stdint.h>
#include <stdio.h>
#include <pthread.h>
#include <string.h>

#include "code.h"
#include "game.h"
#include "hooks.h"
#include "shadow.h"

#define STD __attribute__((stdcall))
#define R32(a) (*(volatile int32_t *)(a))
#define W32(a, v) (*(volatile int32_t *)(a) = (int32_t)(v))
#define G32(addr) (*(volatile int32_t *)game_at(addr))

static void THISCALL call0(uint32_t fn, void *self) { ((void(THISCALL *)(void *))game_at(fn))(self); }
static int THISCALL calli0(uint32_t fn, void *self) { return ((int(THISCALL *)(void *))game_at(fn))(self); }
static void op_delete(void *p) { ((void (*)(void *))game_at(0x64557f))(p); }
static void crt_free(void *p) { ((void (*)(void *))game_at(0x644ef2))(p); }

// ---- The thunks ----

#define THUNK_D4(name, target) \
    asm(".text\n.globl " #name "\n" #name ":\n\tsubl -4(%ecx),%ecx\n\tjmp *1f\n\t.p2align 2\n1:\t.long " #target "\n");
#define THUNK_D448(name, target)                                                                              \
    asm(".text\n.globl " #name "\n" #name ":\n\tsubl -0x448(%ecx),%ecx\n\tsubl $0x444,%ecx\n\tjmp *1f\n\t" \
        ".p2align 2\n1:\t.long " #target "\n");
#define THUNK_D4A18(name, target)                                                                          \
    asm(".text\n.globl " #name "\n" #name ":\n\tsubl -4(%ecx),%ecx\n\tsubl $0xa18,%ecx\n\tjmp *1f\n\t" \
        ".p2align 2\n1:\t.long " #target "\n");
#define THUNK_K444(name, target) \
    asm(".text\n.globl " #name "\n" #name ":\n\tsubl $0x444,%ecx\n\tjmp *1f\n\t.p2align 2\n1:\t.long " #target "\n");
#define THUNK_JMP(name, target) asm(".text\n.globl " #name "\n" #name ":\n\tjmp *1f\n\t.p2align 2\n1:\t.long " #target "\n");

// The thunk table: address, kind, target, the target's popped bytes. X(addr, kind, target, ret)
#define SF_THUNKS(SF_THUNK)                       \
    SF_THUNK(0x5fa790, K444, 0x5fa770, 4)         \
    SF_THUNK(0x5fc6f0, K444, 0x5fc6d0, 4)         \
    SF_THUNK(0x607ce0, K444, 0x607cc0, 4)         \
    SF_THUNK(0x6256f0, K444, 0x6256d0, 4)         \
    SF_THUNK(0x62c850, K444, 0x62c830, 4)         \
    SF_THUNK(0x5fe2e0, JMP, 0x5fe500, 0)          \
    SF_THUNK(0x608c00, JMP, 0x5fd970, 0)          \
    SF_THUNK(0x60cf60, D4, 0x60cb70, 4)           \
    SF_THUNK(0x60cfd0, D4, 0x60c6d0, 8)           \
    SF_THUNK(0x60d010, D448, 0x60ce50, 4)         \
    SF_THUNK(0x60d030, D4A18, 0x60ce50, 4)        \
    SF_THUNK(0x60d050, D4A18, 0x60c350, 0)        \
    SF_THUNK(0x60ced0, D4, 0x60cee0, 0)           \
    SF_THUNK(0x60cf10, D4, 0x60cf20, 4)           \
    SF_THUNK(0x60ce40, D4, 0x60ce50, 4)           \
    SF_THUNK(0x60fd80, D4, 0x60fd90, 4)           \
    SF_THUNK(0x60fe40, D4, 0x60fab0, 0)           \
    SF_THUNK(0x60fe50, D4, 0x60fbb0, 8)           \
    SF_THUNK(0x60fe60, D4, 0x60fc30, 8)           \
    SF_THUNK(0x60fe70, D4, 0x60f700, 8)           \
    SF_THUNK(0x60fe80, D4, 0x60f8b0, 4)           \
    SF_THUNK(0x60fe90, D4, 0x60fa80, 8)           \
    SF_THUNK(0x60fea0, D4, 0x60fb90, 4)           \
    SF_THUNK(0x60feb0, D448, 0x60fd90, 4)         \
    SF_THUNK(0x60fed0, D4A18, 0x60fd90, 4)        \
    SF_THUNK(0x60fee0, D4, 0x60e800, 16)          \
    SF_THUNK(0x60fef0, D4A18, 0x60fab0, 0)        \
    SF_THUNK(0x6117d0, D4, 0x6117e0, 4)           \
    SF_THUNK(0x611820, D4, 0x611380, 0)           \
    SF_THUNK(0x611830, D4, 0x611040, 8)           \
    SF_THUNK(0x611840, D4, 0x611050, 8)           \
    SF_THUNK(0x611850, D4, 0x611060, 8)           \
    SF_THUNK(0x611860, D4, 0x611150, 8)           \
    SF_THUNK(0x611870, D4, 0x6111a0, 8)           \
    SF_THUNK(0x611880, D4, 0x6111f0, 8)           \
    SF_THUNK(0x611890, D4, 0x611240, 8)           \
    SF_THUNK(0x6118a0, D4, 0x611290, 8)           \
    SF_THUNK(0x6118b0, D4, 0x611400, 4)           \
    SF_THUNK(0x6118c0, D4, 0x6112e0, 8)           \
    SF_THUNK(0x6118d0, D4, 0x611330, 8)           \
    SF_THUNK(0x6118e0, D4, 0x6115e0, 4)           \
    SF_THUNK(0x6118f0, D448, 0x6117e0, 4)         \
    SF_THUNK(0x611910, D4A18, 0x6117e0, 4)        \
    SF_THUNK(0x611920, D4, 0x610540, 16)          \
    SF_THUNK(0x611930, D4A18, 0x611380, 0)        \
    SF_THUNK(0x612700, D4, 0x612710, 4)           \
    SF_THUNK(0x6127b0, D4, 0x612450, 0)           \
    SF_THUNK(0x6127c0, D4, 0x612670, 4)           \
    SF_THUNK(0x6127d0, D4, 0x6126c0, 4)           \
    SF_THUNK(0x6127e0, D448, 0x612710, 4)         \
    SF_THUNK(0x612800, D4A18, 0x612710, 4)        \
    SF_THUNK(0x612810, D4, 0x611af0, 16)          \
    SF_THUNK(0x612820, D4A18, 0x612450, 0)

#define DEF_THUNK(addr, kind, target, ret) THUNK_##kind(sf_thunk_##addr, target)
SF_THUNKS(DEF_THUNK)
#define DECL_THUNK(addr, kind, target, ret)  \
    void sf_thunk_##addr(void);              \
    static void *orig_sf_thunk_##addr;       \
    static struct hook_stats stats_sf_thunk_##addr = {"sf_thunk_" #addr};
SF_THUNKS(DECL_THUNK)

// ---- The deleting destructors and their parts ----

// 0x5f8610: the window list item's deleting destructor: its destructor (0x5ebc90), then the block if asked.
void *THISCALL sf_item_delete(uint8_t *s, int flags) {
    call0(0x5ebc90, s);
    if (flags & 1) op_delete(s);
    return s;
}

// 0x5f8640: the button group's deleting destructor: its vtable set back to the base's, the base's destructor.
void *THISCALL sf_group_delete(uint8_t *s, int flags) {
    W32(s, 0x66ff34);
    call0(0x62bbf0, s);
    if (flags & 1) op_delete(s);
    return s;
}

// The window list's clear, shared by 0x5f86f0 and 0x5f8770 up to their ends: unless the list keeps its nodes (+0x14),
// each of the count's nodes is freed with its item, walking the ring through +0xc.
static int list_free_nodes(uint8_t *s) {
    W32(s, 0x66ff30);
    if (!R32(s + 4)) return 0;
    if (!R32(s + 0x14))
        for (int i = 0; i < R32(s + 0xc); i++) {
            uint8_t *node = (uint8_t *)(intptr_t)R32(s + 4);
            W32(s + 8, R32(node + 0xc));
            int32_t item = R32(node + 8);
            if (item) crt_free((void *)(intptr_t)item);
            W32((uint8_t *)(intptr_t)R32(s + 4) + 8, 0);
            int32_t n = R32(s + 4);
            if (n) crt_free((void *)(intptr_t)n);
            W32(s + 4, R32(s + 8));
        }
    return 1;
}

// 0x5f86f0: the window list's destructor body.
void THISCALL sf_list_clear(uint8_t *s) {
    if (list_free_nodes(s)) {
        W32(s + 0x10, 0);
        W32(s + 4, 0);
        W32(s + 0xc, 0);
    }
    W32(s + 0x10, 0);
}

// 0x5f8770: its deleting destructor.
void *THISCALL sf_list_delete(uint8_t *s, int flags) {
    if (list_free_nodes(s)) {
        W32(s + 4, 0);
        W32(s + 0x10, 0);
        W32(s + 0xc, 0);
    }
    W32(s + 0x10, 0);
    if (flags & 1) op_delete(s);
    return s;
}

// The virtual-base parts' vtables and displacements, as the widgets' destructors set them back: the part at the
// vbtable's first entry (the GraphicWin, its Buffer part 0x444 further) and at its second (the Dialog), each with its
// displacement word just below it.
static void vbase_reset(uint8_t *s, uint32_t win, uint32_t buf, uint32_t dlg, int32_t win_k, int32_t dlg_k) {
    W32(s + R32(R32(s) + 4), win);
    W32(s + R32(R32(s) + 4) + 0x444, buf);
    W32(s + R32(R32(s) + 8), dlg);
    int32_t o = R32(R32(s) + 4);
    W32(s + o - 4, o - win_k);
    o = R32(R32(s) + 8);
    W32(s + o - 4, o - dlg_k);
}

// CheckBox_close's body (0x60e7c0, also inlined in the CheckBox's deleting destructor): the check state and the box
// cleared, the colours from the defaults, then the Dialog's and the GraphicWin's closes.
static int checkbox_close_body(uint8_t *s) {
    int32_t vbt = R32(s);
    W32(s + 4, 0), W32(s + 8, 0), W32(s + 0xc, 0);
    W32(s + 0x14, G32(0x697108));
    W32(s + 0x10, G32(0x697104));
    call0(0x608f50, s + R32(vbt + 8));
    return calli0(0x5d4e40, s + R32(R32(s) + 4));
}

// 0x60e7c0.
int THISCALL sf_checkbox_close(uint8_t *s) { return checkbox_close_body(s); }

// 0x60fd90: the CheckBox's deleting destructor, given its part at +0x1c.
void *THISCALL sf_checkbox_delete(uint8_t *p, int flags) {
    uint8_t *s = p - 0x1c;
    vbase_reset(s, 0x6705b0, 0x6705a8, 0x67059c, 0x1c, 0xa34);
    checkbox_close_body(s);
    call0(0x608e10, s + 0xa34);
    call0(0x5d4dd0, p);
    if (flags & 1) op_delete(s);
    return s;
}

// 0x60ce50: the RadioButton's, given its part at +0x48.
void *THISCALL sf_radio_delete(uint8_t *p, int flags) {
    uint8_t *s = p - 0x48;
    vbase_reset(s, 0x67041c, 0x670414, 0x670408, 0x48, 0xa60);
    call0(0x609f20, s);
    call0(0x608e10, s + 0xa60);
    call0(0x5d4dd0, p);
    if (flags & 1) op_delete(s);
    return s;
}

// 0x6117e0: the SpriteBox's, given its part at +0x8c.
void *THISCALL sf_spritebox_delete(uint8_t *p, int flags) {
    uint8_t *s = p - 0x8c;
    call0(0x610120, p);
    call0(0x608e10, s + 0xaa4);
    call0(0x5d4dd0, p);
    if (flags & 1) op_delete(s);
    return s;
}

// 0x612710: the EditGroup's, given its part at +0x8c.
void *THISCALL sf_editgroup_delete(uint8_t *p, int flags) {
    uint8_t *s = p - 0x8c;
    vbase_reset(s, 0x6708d4, 0x6708cc, 0x6708c0, 0x8c, 0xaa4);
    call0(0x611a90, s);
    call0(0x608e10, s + 0xaa4);
    call0(0x5d4dd0, p);
    if (flags & 1) op_delete(s);
    return s;
}

// 0x611730: the SpriteBox's sprite list emptied, given its part at +0x28: the vtables set back to the list's, then each
// node removed through the list's own slot 1 (0x404270, a stub) and deleted with its item through their deleting
// destructors (slot 0 of the virtual base's vtable).
void THISCALL sf_sprites_remove_all(uint8_t *p) {
    uint8_t *s = p - 0x28;
    W32(s, 0x66943c);
    W32(p + R32(R32(p - 0x24) + 4) - 0x24, 0x669438);
    if (R32(s + 8)) {
        for (int i = 0; i < R32(s + 0x10); i++) {
            uint8_t *node = (uint8_t *)(intptr_t)R32(s + 8);
            int32_t vt = R32(s);
            W32(s + 0xc, R32(node + 0xc));
            uint8_t *item = (uint8_t *)(intptr_t)R32(node + 8);
            ((void(THISCALL *)(void *, void *))(intptr_t)R32(vt + 4))(s, item);
            if (item) {
                uint8_t *b = item + R32(R32(item) + 4);
                ((void(THISCALL *)(void *, int))(intptr_t)R32(R32(b)))(b, 1);
            }
            W32(R32(s + 8) + 8, 0);
            uint8_t *n = (uint8_t *)(intptr_t)R32(s + 8);
            if (n) {
                uint8_t *b = n + R32(R32(n) + 4);
                ((void(THISCALL *)(void *, int))(intptr_t)R32(R32(b)))(b, 1);
            }
            W32(s + 8, R32(s + 0xc));
        }
        W32(s + 0x14, 0), W32(s + 8, 0), W32(s + 0x10, 0);
    }
    W32(s + 0x14, 0);
}

// 0x6116e0: the sprite list's deleting destructor, given its part at +0x28; the list head 0x9b3374 is set to the
// list's saved word, and the block freed (when the saved word is 0) and the head cleared when deleting.
void *THISCALL sf_sprites_delete(uint8_t *p, int flags) {
    uint8_t *s = p - 0x28;
    call0(0x611730, p);
    W32(p, 0x6693ac);
    int32_t saved = R32(p + 4);
    G32(0x9b3374) = saved;
    if ((flags & 1) && s) {
        if (!saved) crt_free(s);
        G32(0x9b3374) = 0;
    }
    return s;
}

// ---- The SpriteBox's init overloads: the box's init (0x610280), then the Dialog part's ----

static uint8_t *dialog_part(uint8_t *s) { return s + R32(R32(s) + 8); }
int THISCALL sf_spritebox_init_1(uint8_t *s, int a) {  // 0x610420
    call0(0x610280, s);
    return ((int(THISCALL *)(void *, int))game_at(0x6095f0))(dialog_part(s), a);
}
int THISCALL sf_spritebox_init_5(uint8_t *s, int a, int b, int c, int d, int e) {  // 0x610440
    call0(0x610280, s);
    return ((int(THISCALL *)(void *, int, int, int, int, int))game_at(0x609300))(dialog_part(s), a, b, c, d, e);
}
int THISCALL sf_spritebox_init_2(uint8_t *s, int a, int b) {  // 0x610480
    call0(0x610280, s);
    return ((int(THISCALL *)(void *, int, int))game_at(0x609470))(dialog_part(s), a, b);
}
int THISCALL sf_spritebox_init_4(uint8_t *s, int a) {  // 0x6104b0
    call0(0x610280, s);
    return ((int(THISCALL *)(void *, int))game_at(0x6098d0))(dialog_part(s), a);
}
int THISCALL sf_spritebox_init_6(uint8_t *s, int a, int b, int c, int d, int e) {  // 0x6104d0
    call0(0x610280, s);
    return ((int(THISCALL *)(void *, int, int, int, int, int))game_at(0x609730))(dialog_part(s), a, b, c, d, e);
}
int THISCALL sf_spritebox_init_3(uint8_t *s, int a, int b) {  // 0x610510
    call0(0x610280, s);
    return ((int(THISCALL *)(void *, int, int))game_at(0x6097f0))(dialog_part(s), a, b);
}

// ---- Rectangles, let-go, write_check, the Palette class's close, stubs ----

// 0x5f8670: a rectangle moved by (dx, dy).
void sf_rect_offset(int32_t *r, int dx, int dy) {
    r[0] += dx, r[2] += dx;
    r[1] += dy, r[3] += dy;
}
// 0x5f86c0: a rectangle set from a corner and a size.
void sf_rect_set(int32_t *r, int x, int y, int w, int h) {
    r[0] = x, r[1] = y, r[2] = x + w, r[3] = y + h;
}
// 0x606f00: a rectangle grown by (dx, dy) on each side.
void sf_rect_inflate(int32_t *r, int dx, int dy) {
    r[0] -= dx, r[2] += dx;
    r[1] -= dy, r[3] += dy;
}

// 0x5f86a0: a window let go of: unless its slot 0x5c says it is held, its slot 0x1c (hide).
void STD sf_let_go(uint8_t *w) {
    if (!w) return;
    if (!((int(THISCALL *)(void *))(intptr_t)R32(R32(w) + 0x5c))(w)) ((void(THISCALL *)(void *))(intptr_t)R32(R32(w) + 0x1c))(w);
}

// 0x607a00: BaseButton's right click: with a right-click action (+0xa80), the button's 0x607b30 with 0.
int THISCALL sf_button_right_click(uint8_t *s, int a, int b) {
    if (!R32(s + 0xa80)) return 0;
    return ((int(THISCALL *)(void *, int))game_at(0x607b30))(s, 0);
}

// 0x601bb0: the BasePop's write_check, on its check-box group at +0x2228.
int THISCALL sf_write_check(uint8_t *s, int v) { return ((int(THISCALL *)(void *, int))game_at(0x60ece0))(s + 0x2228, v); }

// 0x5fecf0: the Palette class's close: the class's GDI palette (0x9b8178) deleted.
int sf_palette_class_close(void) {
    int32_t h = G32(0x9b8178);
    if (!h) return 0;
    int r = ((int(STD *)(int32_t))(intptr_t)G32(0x669058))(h);
    G32(0x9b8178) = 0;
    return r;
}

int THISCALL sf_win_set_cursor_yes(void *s, int a, int b, int c) { return 1; }  // 0x5f6a30
int sf_net_yes(void) { return 1; }                                             // 0x62d390
void THISCALL sf_time_hold(void *t) { G32(0x9b90d0) = (int32_t)(intptr_t)t; }   // 0x616860
void sf_time_release(void) { G32(0x9b90d0) = 0; }                               // 0x616870
int sf_busy_enter(void) {                                                       // 0x616880
    G32(0x9b90cc) = G32(0x9b90cc) + 1;
    return 0;
}
void sf_busy_leave(void) { G32(0x9b90cc) = G32(0x9b90cc) - 1; }  // 0x616890

// ---- The closes and static initializers ----

static void cd0(uint32_t fn) { ((void (*)(void))game_at(fn))(); }
static int32_t mem_get(int n) { return (int32_t)(intptr_t)((void *(*)(int))game_at(0x5d4510))(n); }
static int crt_atexit(uint32_t fn) { return ((int (*)(void *))game_at(0x645398))(game_at(fn)); }

// 0x62d500: the Jackal library's close, at exit: every part's close in turn, then the started bit of 0x9bc4b0 cleared.
int sf_jackal_close(void) {
    cd0(0x62d100);
    cd0(0x616890);
    call0(0x635750, game_at(0x9be618));
    cd0(0x6339b0);
    cd0(0x5df580);
    cd0(0x60fd60);
    cd0(0x60e5d0);
    cd0(0x619610);
    cd0(0x63cef0);
    cd0(0x614e30);
    cd0(0x604680);
    cd0(0x63b930);
    cd0(0x5f04e0);
    cd0(0x5fecf0);
    call0(0x616950, game_at(0x9b90d8));
    return G32(0x9bc4b0) = G32(0x9bc4b0) & ~1;
}

// 0x5f04e0: the window toolkit's close: the main window destroyed (0x9b7b28), the window list (0x9b7490) emptied, the
// class unregistered.
int sf_toolkit_close(void) {
    int32_t w = G32(0x9b7b28);
    if (w) {
        ((int(STD *)(int32_t))(intptr_t)G32(0x66930c))(w);
        G32(0x9b7b28) = 0;
    }
    call0(0x5d7470, game_at(0x9b7490));
    int r = ((int(STD *)(int32_t, int32_t))(intptr_t)G32(0x6692a4))((int32_t)(intptr_t)game_at(0x696dec), G32(0x9b7b14));
    G32(0x9b7b14) = 0;
    return r;
}

// 0x6169d0: the timer list's close: its block (0x9b90f8) freed, its count cleared.
void sf_time_list_close(void) {
    int32_t b = G32(0x9b90f8);
    if (b) {
        crt_free((void *)(intptr_t)b);
        G32(0x9b90f8) = 0;
    }
    G32(0x9b90fc) = 0;
}

// 0x5fd400: the static initializer of the Text library's reader: the global Text (0x9b7ba0) emptied and its two
// 0x200-byte line buffers taken (the second only if the first was), with 0x5fd460 to free them at exit.
int sf_text_static_init(void) {
    *(volatile uint8_t *)game_at(0x9b7ba0) = 0;
    G32(0x9b7cf0) = 0, G32(0x9b7cf4) = 0, G32(0x9b7cf8) = 0, G32(0x9b7cfc) = 0;
    int32_t b = mem_get(0x200);
    G32(0x9b7cf8) = b;
    if (b) G32(0x9b7cfc) = mem_get(0x200);
    return crt_atexit(0x5fd460);
}
// 0x5fd460: its exit handler: the open file closed, the buffers freed.
void sf_text_static_exit(void) {
    int32_t f = G32(0x9b7cf4);
    if (f) {
        ((int (*)(void *))game_at(0x645598))((void *)(intptr_t)f);
        G32(0x9b7cf4) = 0;
    }
    int32_t b = G32(0x9b7cf8);
    if (b) {
        crt_free((void *)(intptr_t)b);
        G32(0x9b7cf8) = 0;
    }
    b = G32(0x9b7cfc);
    if (b) {
        crt_free((void *)(intptr_t)b);
        G32(0x9b7cfc) = 0;
    }
}

// 0x625f20: the static initializer of the texture code's file name (0x9bbff8): a copy of the name 0x697374 taken, and
// the file opened (env_open, 0x634bb0) and closed again if it is there; 0x625f90 frees the copy at exit.
int sf_name_static_init(void) {
    const char *name = (const char *)game_at(0x697374);
    G32(0x9bbff8) = 0;
    if (name) {
        int n = ((int (*)(const char *))game_at(0x6453e0))(name);
        int32_t b = mem_get(n + 1);
        G32(0x9bbff8) = b;
        if (b) {
            *(char *)(intptr_t)b = 0;
            ((char *(*)(char *, const char *))game_at(0x645470))((char *)(intptr_t)G32(0x9bbff8), name);
            void *f = ((void *(*)(const char *, const char *))game_at(0x634bb0))(name, (const char *)game_at(0x697380));
            if (f) ((int (*)(void *))game_at(0x645598))(f);
        }
    }
    return crt_atexit(0x625f90);
}
// 0x625f90.
void sf_name_static_exit(void) {
    int32_t b = G32(0x9bbff8);
    if (b) {
        crt_free((void *)(intptr_t)b);
        G32(0x9bbff8) = 0;
    }
}

// 0x6168a0: the static initializer of the arena at 0x9b90d8 (its constructor 0x6168d0), and its exit handler 0x6168c0,
// which closes it (0x6169c0, a jump to the arena's close).
int sf_arena_static_init(void) {
    call0(0x6168d0, game_at(0x9b90d8));
    return crt_atexit(0x6168c0);
}
int sf_arena_static_exit(void) { return calli0(0x6169c0, game_at(0x9b90d8)); }

// ---- Dead and unreached window and pump functions ----

// 0x5f2670: the window class's WM_SETCURSOR default for the game's window: handled.
int sf_set_cursor_default(void) { return 1; }

// 0x5f2680: a WM_SYSCOMMAND handler nothing references: SC_CLOSE on a toolkit window (GetWindowLong -21) makes it the
// closing window (0x9b7ab8), runs its close callback (+0x404) and its slot 0x38, and lets its parent go; any other
// command goes to DefWindowProc with the point packed.
int sf_syscommand(int32_t hwnd, int cmd, int x, int y) {
    uint8_t *w = (uint8_t *)(intptr_t)((int(STD *)(int32_t, int))(intptr_t)G32(0x66934c))(hwnd, -21);
    if (!w) return 0;
    if (cmd != 0xf060)
        return ((int(STD *)(int32_t, int, int, int))(intptr_t)G32(0x6692b0))(hwnd, 0x112, cmd,
                                                                           (int)((uint32_t)(y & 0xffff) << 16 | (uint32_t)(x & 0xffff)));
    G32(0x9b7ab8) = (int32_t)(intptr_t)w;
    void (*cb)(void) = (void (*)(void))(intptr_t)R32(w + 0x404);
    if (cb) cb();
    int r = ((int(THISCALL *)(void *))(intptr_t)R32(R32(w) + 0x38))(w);
    uint8_t *p = (uint8_t *)(intptr_t)R32(w + 0x18);
    if (!p) return r;
    r = ((int(THISCALL *)(void *))(intptr_t)R32(R32(p) + 0x5c))(p);
    if (r) return r;
    return ((int(THISCALL *)(void *))(intptr_t)R32(R32(p) + 0x1c))(p);
}

// 0x5fd2c0 and 0x5fd310: two pumps of the private message 0x401 that nothing calls: one message, or every one there
// is, translated, dispatched and followed by the network library's tick (0x62d5d0).
static int peek401(int32_t *m) { return ((int(STD *)(int32_t *, int, int, int, int))(intptr_t)G32(0x669358))(m, 0, 0x401, 0x401, 1); }
static void handle401(int32_t *m) {
    ((int(STD *)(int32_t *))(intptr_t)G32(0x66935c))(m);
    ((int(STD *)(int32_t *))(intptr_t)G32(0x669340))(m);
    cd0(0x62d5d0);
}
int sf_pump_401_one(void) {
    int32_t m[7];
    if (!peek401(m)) return 0;
    handle401(m);
    return 1;
}
int sf_pump_401_all(void) {
    int32_t m[7];
    int r;
    while ((r = peek401(m))) handle401(m);
    return r;
}
// 0x5fd360: the task flag (0x9b7b9c) cleared; nothing calls it.
void sf_task_flag_clear(void) { G32(0x9b7b9c) = 0; }

// 0x6051c0: the static initializer of the scroll bars' width (0x9b8dd4, GetSystemMetrics(SM_CXVSCROLL)).
int sf_bar_width_init(void) { return G32(0x9b8dd4) = ((int(STD *)(int))(intptr_t)G32(0x669334))(3); }

// 0x605960: Scroll's init_horz_nc: a horizontal non-client bar (flag 0x9b8e24 set), given a parent and a range, through
// the general set-up 0x6054d0 with the bars' width; 3 without either.
int THISCALL sf_scroll_init_horz_nc(void *self, int a, int b, int parent, int range, int e) {
    G32(0x9b8e24) = 1;
    if (!range || !parent) return 3;
    return ((int(THISCALL *)(void *, int, int, int, int, int, int, int))game_at(0x6054d0))(self, a, b, parent, G32(0x9b8dd4),
                                                                                         range, e, 0);
}

// 0x6120d0: EditGroup_set_default: box i's default text (+0x2c + 4i) emptied (none given) or replaced by a copy; 4
// when the copy can't be made.
int THISCALL sf_editgroup_set_default(uint8_t *g, const char *text, int i) {
    if (!text) {
        char *d = (char *)(intptr_t)R32(g + 0x2c + 4 * i);
        if (d) *d = 0;
        return 0;
    }
    int32_t old = R32(g + 0x2c + 4 * i);
    if (old) crt_free((void *)(intptr_t)old);
    int n = ((int (*)(const char *))game_at(0x6453e0))(text);
    int32_t b = mem_get(n + 1);
    W32(g + 0x2c + 4 * i, b);
    if (!b) return 4;
    *(char *)(intptr_t)b = 0;
    ((char *(*)(char *, const char *))game_at(0x645470))((char *)(intptr_t)R32(g + 0x2c + 4 * i), text);
    return 0;
}

// 0x6136b0: the combined widget's set-up with an arena: each part's init and its Dialog part's arena set-up (0x6098d0),
// stopping at the first that fails: the button group (+0x44), the radio buttons (the widget), the check boxes (+0x58),
// the sprite box (+0x70, its own overload) and the edit group (+0xf8).
static int arena_part(uint8_t *b, int arena) {
    return ((int(THISCALL *)(void *, int))game_at(0x6098d0))(b + R32(R32(b) + 8), arena);
}
int THISCALL sf_widget_init_arena(uint8_t *w, int arena) {
    int r;
    call0(0x60d1b0, w + 0x44);
    if ((r = arena_part(w + 0x44, arena))) return r;
    call0(0x609f20, w);
    if ((r = arena_part(w, arena))) return r;
    call0(0x60e7c0, w + 0x58);
    if ((r = arena_part(w + 0x58, arena))) return r;
    if ((r = ((int(THISCALL *)(void *, int))game_at(0x6104b0))(w + 0x70, arena))) return r;
    call0(0x611a90, w + 0xf8);
    return arena_part(w + 0xf8, arena);
}

// 0x613900: the file widget's close: its two list boxes' closes (slot 0x168), the name line's (0x614f30) and the radio
// group's, the names and the file part emptied, the pattern set back to 0x69711c, the three shared sprites closed, and its
// tool window destroyed.
int THISCALL sf_filewidget_close(uint8_t *w) {
    ((void(THISCALL *)(void *))(intptr_t)R32(R32(w + 0x660) + 0x168))(w + 0x660);
    ((void(THISCALL *)(void *))(intptr_t)R32(R32(w + 0x11ac) + 0x168))(w + 0x11ac);
    call0(0x614f30, w + 0x1cf8);
    call0(0x609f20, w + 0x286c);
    w[0x208] = 0, w[0x30c] = 0, w[0x410] = 0;
    W32(w + 0x514, 0);
    w[0x531] = 0;
    ((char *(*)(char *, const char *))game_at(0x645470))((char *)w + 0x531, (const char *)game_at(0x69711c));
    call0(0x5e3820, game_at(0x9b9048));
    call0(0x5e3820, game_at(0x9b9018));
    call0(0x5e3820, game_at(0x9b9078));
    W32(w + 0x63c, 0);
    int32_t h = R32(w + 0x33c0);
    if (!h) return 0;
    int r = ((int(STD *)(int32_t))(intptr_t)G32(0x66930c))(h);
    W32(w + 0x33c0, 0);
    return r;
}

// 0x6272f0: pops_close: the two shared popups' (0x9bc074, 0x9bc078) closes.
int sf_pops_close(void) {
    call0(0x600f00, (void *)(intptr_t)G32(0x9bc074));
    return calli0(0x600f00, (void *)(intptr_t)G32(0x9bc078));
}

// 0x629d40: StringBox's on_scrolling: its slot 0xc0 with the two arguments.
int THISCALL sf_stringbox_on_scrolling(uint8_t *s, int a, int b) {
    return ((int(THISCALL *)(void *, int, int))(intptr_t)R32(R32(s) + 0xc0))(s, a, b);
}

// ---- Small methods and stubs found after padding (nothing in the game calls them) ----

// 0x5f8530, 0x5f8550, 0x5f8570, 0x5f8590: a window's forwarders to its vertical (+0x43c) or horizontal (+0x440) scroll
// bar's methods 0x606320 and 0x606440, when it has that bar.
static void bar_forward(uint8_t *s, int off, uint32_t fn, int v) {
    void *bar = (void *)(intptr_t)R32(s + off);
    if (bar) ((void(THISCALL *)(void *, int))game_at(fn))(bar, v);
}
void THISCALL sf_bar_v_a(uint8_t *s, int v) { bar_forward(s, 0x43c, 0x606320, v); }
void THISCALL sf_bar_h_a(uint8_t *s, int v) { bar_forward(s, 0x440, 0x606320, v); }
void THISCALL sf_bar_v_b(uint8_t *s, int v) { bar_forward(s, 0x43c, 0x606440, v); }
void THISCALL sf_bar_h_b(uint8_t *s, int v) { bar_forward(s, 0x440, 0x606440, v); }
// 0x616ac0, 0x616b00: the Model's two work Buffers' atexit handlers (guard bits 1 and 2 of 0x9b9104): the first run
// closes the Buffer (0x5d7410), a second does nothing.
static void work_buffer_exit(int bit, uint32_t buffer) {
    uint8_t *guard = (uint8_t *)game_at(0x9b9104);
    if (*guard & bit) return;
    *guard |= (uint8_t)bit;
    ((void(THISCALL *)(void *))game_at(0x5d7410))(game_at(buffer));
}
void sf_work_buffer_exit_1(void) { work_buffer_exit(1, 0x9b9108); }
void sf_work_buffer_exit_2(void) { work_buffer_exit(2, 0x9b96b0); }
// 0x616b20: three words cleared; answers the object. 0x5fd860: the text's first byte and the four words at 0x150
// cleared; answers the object.
void *THISCALL sf_clear3(int32_t *s) {
    s[0] = s[1] = s[2] = 0;
    return s;
}
void *THISCALL sf_text_clear(uint8_t *s) {
    s[0] = 0;
    W32(s + 0x150, 0), W32(s + 0x154, 0), W32(s + 0x158, 0), W32(s + 0x15c, 0);
    return s;
}
// 0x618320: three words at 0x2c; answers the last. 0x618280 and 0x5f05c0: one word at 0x108 or 0x128.
int32_t THISCALL sf_set_2c(uint8_t *s, int32_t a, int32_t b, int32_t c) {
    W32(s + 0x2c, a), W32(s + 0x30, b), W32(s + 0x34, c);
    return c;
}
int32_t THISCALL sf_set_108(uint8_t *s, int32_t a) { W32(s + 0x108, a); return a; }
int32_t THISCALL sf_set_128(uint8_t *s, int32_t a) { W32(s + 0x128, a); return a; }
// 0x6116c0: the sprite list at 0x28 emptied (0x611730), its base's vtable put back and the saved heap word (0x2c) back
// in 0x9b3374.
int32_t THISCALL sf_sprites_close(uint8_t *s) {
    uint8_t *list = s + 0x28;
    ((void(THISCALL *)(void *))game_at(0x611730))(list);
    int32_t saved = R32(list + 4);
    W32(list, 0x6693ac);
    G32(0x9b3374) = saved;
    return saved;
}
// 0x5f8630: a destructor that puts the class's vtable back and goes on to the base's (0x62bbf0).
int THISCALL sf_dtor_66ff34(uint8_t *s) {
    W32(s, 0x66ff34);
    return ((int(THISCALL *)(void *))game_at(0x62bbf0))(s);
}
// 0x625800: the global generator's state. 0x6003a0: the CD folder's first letter (0x9b8198), sign-extended.
int sf_rand_state(void) { return G32(0x9bb568); }
int sf_cd_letter(void) { return *(int8_t *)game_at(0x9b8198); }
// Constant stubs, each five bytes or more: 0x62ed30 answers 1 (one argument), 0x6176c0, 0x6176d0, 0x616d80 and
// 0x616b30 answer 0 (three, four, three and two arguments).
int THISCALL sf_one_1(void *s, int a) { (void)s, (void)a; return 1; }
int THISCALL sf_zero_3(void *s, int a, int b, int c) { (void)s, (void)a, (void)b, (void)c; return 0; }
int THISCALL sf_zero_4(void *s, int a, int b, int c, int d) { (void)s, (void)a, (void)b, (void)c, (void)d; return 0; }
int THISCALL sf_zero_3b(void *s, int a, int b, int c) { (void)s, (void)a, (void)b, (void)c; return 0; }
int THISCALL sf_zero_2(void *s, int a, int b) { (void)s, (void)a, (void)b; return 0; }
// 0x62bd40: a look's 37 words from +4 cleared (answers 0). 0x62bdd0: the default look (0x9bc080..0x9bc110) copied in,
// its first four words out of order (+4 from 0x9bc080, +8 from 0x9bc08c, +0xc from 0x9bc084, +0x10 from 0x9bc088),
// then 0x9bc090 on in order; answers the last word.
int THISCALL sf_look_clear(uint8_t *s) {
    for (int k = 1; k <= 37; k++) W32(s + 4 * k, 0);
    return 0;
}
// 0x604ea0 (no caller): the widest text of a list in the object's font (0x316c, font_width 0x619280): with flag
// 0x10000 of 0x30a8 clear the first caption (0x3224, else 0x9b8d80, else the string at 0x697014), with flag 0x40 the
// second (0x3228, 0x9b8d84, 0x697018), then every item's name (+4) of the ring at 0x2158 (head, cursor 0x215c, count
// 0x2160, index 0x2164), walked from the head's previous node forwards as the ring's own iteration does; 0 when the
// word at 0x30b0 is clear. The cursor and index are left where the walk ends.
static int font_width_of(uint8_t *s, const void *text) {
    return ((int(THISCALL *)(void *, const void *))game_at(0x619280))((void *)(intptr_t)R32(s + 0x316c), text);
}
static const void *caption_or(uint8_t *s, int off, uint32_t fallback, uint32_t literal) {
    if (R32(s + off)) return (const void *)(intptr_t)R32(s + off);
    if (G32(fallback)) return (const void *)(intptr_t)G32(fallback);
    return game_at(literal);
}
int THISCALL sf_list_widest(uint8_t *s) {
    if (!R32(s + 0x30b0)) return 0;
    int best = 0;
    if (!(R32(s + 0x30a8) & 0x10000)) {
        int w = font_width_of(s, caption_or(s, 0x3224, 0x9b8d80, 0x697014));
        if (w > 0) best = w;
    }
    if (R32(s + 0x30a8) & 0x40) {
        int w = font_width_of(s, caption_or(s, 0x3228, 0x9b8d84, 0x697018));
        if (w > best) best = w;
    }
    int32_t count = R32(s + 0x2160);
    if (count - 1 >= -1) {
        W32(s + 0x215c, R32(s + 0x2158));
        if (1 <= count) {
            W32(s + 0x215c, R32((uint8_t *)(intptr_t)R32(s + 0x215c) + 0x10));
            W32(s + 0x2164, count - 1);
        }
    }
    for (int i = 0; i < R32(s + 0x2160); i++) {
        int32_t head = R32(s + 0x2158);
        if (head) {
            W32(s + 0x215c, R32((uint8_t *)(intptr_t)R32(s + 0x215c) + 0xc));
            W32(s + 0x2164, R32(s + 0x2164) + 1);
            if (R32(s + 0x2164) == R32(s + 0x2160)) W32(s + 0x2164, 0);
        }
        const void *name = NULL;
        uint8_t *cur = (uint8_t *)(intptr_t)R32(s + 0x215c);
        if (cur) name = (const void *)(intptr_t)R32((uint8_t *)(intptr_t)R32(cur + 8) + 4);  // (a cursor with no head faults, as the original)
        int w = font_width_of(s, name);
        if (w > best) best = w;
    }
    return best;
}
// 0x5f4d50 (no caller; an EnumThreadWindows callback's shape): a window of ours (its Win in GWL_USERDATA) without
// flag 0x20 at +0x98 whose parent is the old desktop window (0x9b7b40) is given the new one (0x9b7b44); always 1.
int STD sf_reparent(int32_t hwnd, int32_t lparam) {
    (void)lparam;
    uint8_t *w = (uint8_t *)(intptr_t)((int(STD *)(int32_t, int))(intptr_t)G32(0x66934c))(hwnd, -21);
    if (w && !(w[0x98] & 0x20) && ((int(STD *)(int32_t))(intptr_t)G32(0x6692c4))(hwnd) == G32(0x9b7b40))
        ((int(STD *)(int32_t, int32_t))(intptr_t)G32(0x6692c0))(hwnd, G32(0x9b7b44));
    return 1;
}
// 0x5f4d90 (no caller): a window given a new owner window `w` (+0xa8): none answers 0x10, the same one 0; otherwise
// `w` is sized (its slot 0xc: width, height, 1) to the old owner's rectangle (+0x13c), or to this window's when it had
// none, unless its own (+0x474) already equals it; then every listed window (0x9b6e48, 0x9b7b34 of them) with flag 1
// at +0x9c is restacked (0x5f4ec0), the drag state (0x9b7b30, and 0x9b7a78 when the dragged window 0x9b7a6c is
// listed) cleared, and this window redrawn (slot 0xfc); answers 0.
int THISCALL sf_set_owner(uint8_t *s, uint8_t *w) {
    if (!w) return 0x10;
    uint8_t *old = (uint8_t *)(intptr_t)R32(s + 0xa8);
    if (w == old) return 0;
    uint8_t *from = old ? old : s;
    if (!((int(STD *)(void *, void *))(intptr_t)G32(0x6692bc))(from + 0x13c, w + 0x474))
        ((void(THISCALL *)(void *, int, int, int))(intptr_t)R32(R32(w) + 0xc))(w, R32(from + 0x144) - R32(from + 0x13c),
                                                                             R32(from + 0x148) - R32(from + 0x140), 1);
    W32(s + 0xa8, (intptr_t)w);
    G32(0x9b7b30) = 0;
    for (int i = 0; i < G32(0x9b7b34); i++) {
        int32_t win = G32(0x9b6e48 + 4 * i);
        if (G32(0x9b7a6c) && G32(0x9b7a6c) == win) G32(0x9b7b30) = 0, G32(0x9b7a78) = 0;
        if (*((uint8_t *)(intptr_t)win + 0x9c) & 1) ((void (*)(int32_t))game_at(0x5f4ec0))(win);
    }
    ((void(THISCALL *)(void *))(intptr_t)R32(R32(s) + 0xfc))(s);
    return 0;
}
// The window procedure's message crackers for the Win class (0x5f1230..0x5f1420; nothing calls them any more, since
// the rebuilt window procedure answers these messages itself): the Win kept in GWL_USERDATA gets the message through
// a slot of its vtable; a window that has none answers 0, or goes to DefWindowProc for the two messages that need an
// answer.
static uint8_t *win_of(int32_t hwnd) {
    return (uint8_t *)(intptr_t)((int(STD *)(int32_t, int))(intptr_t)G32(0x66934c))(hwnd, -21);
}
static int def_proc(int32_t h, int m, int w, int l) {
    return ((int(STD *)(int32_t, int, int, int))(intptr_t)G32(0x6692b0))(h, m, w, l);
}
typedef int(THISCALL *slot1_fn)(void *, int);
typedef int(THISCALL *slot2_fn)(void *, int, int);
typedef int(THISCALL *slot3_fn)(void *, int, int, int);
#define WIN_SLOT(w, off, type) ((type)(intptr_t)R32(R32(w) + (off)))
// 0x5f1230: WM_WINDOWPOSCHANGING (0x46): the game window (0x9b7b28) and windows not ours to DefWindowProc, ours to
// slot 0x110.
int sf_msg_poschanging(int32_t h, int lp) {
    uint8_t *w = win_of(h);
    if (!w || G32(0x9b7b28) == h) return def_proc(h, 0x46, 0, lp);
    return WIN_SLOT(w, 0x110, slot1_fn)(w, lp);
}
int sf_msg_114(int32_t h, int a) {  // 0x5f1280
    uint8_t *w = win_of(h);
    return w ? WIN_SLOT(w, 0x114, slot1_fn)(w, a) : 0;
}
int sf_msg_118(int32_t h, int a, int b) {  // 0x5f12b0
    uint8_t *w = win_of(h);
    return w ? WIN_SLOT(w, 0x118, slot2_fn)(w, a, b) : 0;
}
int sf_msg_11c(int32_t h, int a, int b, int c) {  // 0x5f12e0
    uint8_t *w = win_of(h);
    return w ? WIN_SLOT(w, 0x11c, slot3_fn)(w, a, b, c) : 0;
}
int sf_msg_120(int32_t h, int a, int b, int c) {  // 0x5f1310
    uint8_t *w = win_of(h);
    return w ? WIN_SLOT(w, 0x120, slot3_fn)(w, a, b, c) : 0;
}
// 0x5f1420: WM_NCHITTEST: ours to slot 0x12c (x, y), others to DefWindowProc with the point packed.
int sf_msg_hittest(int32_t h, int x, int y) {
    uint8_t *w = win_of(h);
    if (w) return WIN_SLOT(w, 0x12c, slot2_fn)(w, x, y);
    return def_proc(h, 0x84, 0, (int)(((uint32_t)y & 0xffff) << 16 | ((uint32_t)x & 0xffff)));
}
// 0x5f1070 and 0x5f1150 (no caller; the old window procedure's WM_QUERYNEWPALETTE and WM_PALETTECHANGED): unless the
// word 0x9bc494 is set (and, for the second, unless the window that changed it is the one given), the game's palette
// (0x9b8178) is selected into the screen's DC and realized. The DC is the one held (0x9b7b2c, counted in 0x9b3ab0),
// or taken from the DirectDraw surface (0x9bc498, its slot 0x44) or with GetDC on the game window, and given back
// (slot 0x68 or ReleaseDC) when the count falls to 0. The first answers 1 when the word is set, else 0.
static int32_t palette_dc_take(void) {
    int32_t dc;
    if (G32(0x9b3ab0)) {
        G32(0x9b3ab0) = G32(0x9b3ab0) + 1;
        return G32(0x9b7b2c);
    }
    void *dd = (void *)(intptr_t)G32(0x9bc498);
    if (dd) {
        ((int(STD *)(void *, void *))(intptr_t)R32(R32(dd) + 0x44))(dd, game_at(0x9b7b2c));
        dc = G32(0x9b7b2c);
    } else {
        dc = G32(0x9b7b2c) = ((int32_t(STD *)(int32_t))(intptr_t)G32(0x66927c))(G32(0x9b7b28));
    }
    if (dc) G32(0x9b3ab0) = 1;
    return dc;
}
static int palette_realize(int32_t dc) {
    if (!dc) return 0;
    ((int(STD *)(int32_t, int32_t, int))(intptr_t)G32(0x6690b8))(dc, G32(0x9b8178), 0);
    ((int(STD *)(int32_t))(intptr_t)G32(0x66909c))(G32(0x9b7b2c));
    G32(0x9b3ab0) = G32(0x9b3ab0) - 1;
    if (G32(0x9b3ab0)) return G32(0x9b3ab0);
    void *dd = (void *)(intptr_t)G32(0x9bc498);
    int r;
    if (dd) r = ((int(STD *)(void *, int32_t))(intptr_t)R32(R32(dd) + 0x68))(dd, G32(0x9b7b2c));
    else r = ((int(STD *)(int32_t, int32_t))(intptr_t)G32(0x669280))(G32(0x9b7b28), G32(0x9b7b2c));
    G32(0x9b7b2c) = 0;
    return r;
}
int sf_query_palette(void) {
    if (G32(0x9bc494)) return 1;
    palette_realize(palette_dc_take());
    return 0;
}
int sf_palette_changed(int32_t hwnd, int32_t from) {
    if (hwnd == from || G32(0x9bc494)) return 0;
    return palette_realize(palette_dc_take());
}
// 0x5f1480 (no caller; the old WM_ACTIVATE): the game window is invalidated; losing the focus clears the mouse
// press words (0x9b7acc, 0x9b7ad0), gaining it unminimized realizes the palette as above (unless 0x9bc494 is set);
// then DefWindowProc gets the message with (minimized, active) packed back into its first parameter.
int sf_activate(int32_t h, int active, int lp, int minimized) {
    ((int(STD *)(int32_t, int32_t, int))(intptr_t)G32(0x669304))(G32(0x9b7b28), 0, 0);
    if (!active) G32(0x9b7acc) = 0, G32(0x9b7ad0) = 0;
    else if (!minimized && !G32(0x9bc494)) palette_realize(palette_dc_take());
    return def_proc(h, 6, (int)(((uint32_t)minimized & 0xffff) << 16 | ((uint32_t)active & 0xffff)), lp);
}
// 0x5f1340 (no caller; the old WM_PAINT of the game window): the painted rectangle is copied to the screen
// (0x5f7320 with flag 0) and flipped (0x5efd20); answers EndPaint's answer, or 0 when BeginPaint gives no DC.
int sf_paint_main(int32_t h) {
    int32_t ps[16], rect[4];
    int r = ((int(STD *)(int32_t, int32_t *))(intptr_t)G32(0x6692b8))(h, ps);
    if (!r) return 0;
    memcpy(rect, ps + 2, sizeof rect);
    ((void (*)(int32_t *, int))game_at(0x5f7320))(rect, 0);
    ((void (*)(int32_t *))game_at(0x5efd20))(rect);
    return ((int(STD *)(int32_t, int32_t *))(intptr_t)G32(0x6692b4))(h, ps);
}
// 0x5f13b0 (no caller; the old WM_PAINT of the other windows): ours redraw the painted rectangle through slot 0x128
// (rectangle, -1); answers EndPaint's answer, or 0.
int sf_paint_win(int32_t h) {
    int32_t ps[16], rect[4];
    uint8_t *w = win_of(h);
    if (!w) return 0;
    int r = ((int(STD *)(int32_t, int32_t *))(intptr_t)G32(0x6692b8))(h, ps);
    if (!r) return 0;
    memcpy(rect, ps + 2, sizeof rect);
    WIN_SLOT(w, 0x128, int(THISCALL *)(void *, int32_t *, int))(w, rect, -1);
    return ((int(STD *)(int32_t, int32_t *))(intptr_t)G32(0x6692b4))(h, ps);
}
// 0x5f2830 (no caller; the old WM_SYSCOMMAND's minimize and restore): mode 0 (restore) and 1 (minimize) clear the
// press words and the pressed (0x9b7abc, told through slot 0x10) and captured (0x9b7ac0) windows when they are the
// active window (0x9b7ab8), then show the game window as 3 (maximized) or 6 (minimized); mode 0 asks IsZoomed first,
// whose answer changes nothing. Mode 2 tells the active window (slot 0xd0), calls its callback at +0x438 if any, and
// hides its owner (+0x8c, slot 0x1c) unless the owner's slot 0x5c says it is held.
void sf_sys_size(int mode) {
    uint8_t *w = (uint8_t *)(intptr_t)G32(0x9b7ab8);
    if (mode == 2) {
        WIN_SLOT(w, 0xd0, int(THISCALL *)(void *))(w);
        void (*fn)(void) = (void (*)(void))(intptr_t)R32(w + 0x438);
        if (fn) fn();
        uint8_t *o = (uint8_t *)(intptr_t)R32(w + 0x8c);
        if (o && !WIN_SLOT(o, 0x5c, int(THISCALL *)(void *))(o)) WIN_SLOT(o, 0x1c, int(THISCALL *)(void *))(o);
        return;
    }
    if (mode != 0 && mode != 1) return;
    if (mode == 0) ((int(STD *)(int32_t))(intptr_t)G32(0x669270))(G32(0x9b7b28));
    G32(0x9b7acc) = 0, G32(0x9b7ad0) = 0;
    if (G32(0x9b7abc) == (int32_t)(intptr_t)w) {
        G32(0x9b7abc) = 0;
        WIN_SLOT(w, 0x10, int(THISCALL *)(void *))(w);
    }
    if (G32(0x9b7ac0) == (int32_t)(intptr_t)w) G32(0x9b7ac0) = 0;
    ((int(STD *)(int32_t, int))(intptr_t)G32(0x669320))(G32(0x9b7b28), mode == 0 ? 3 : 6);
}
// 0x5f2290 (no caller; the old WM_MOUSEMOVE): the "moved" word (0x9b7b3c) is cleared; while a window is tracked
// (0x9b7aac) the move goes to its do_tracking. Otherwise the window under the mouse is found (0x5f6f10, which turns
// the point into its client's), the cursor updated (0x5f1820 with 1), and if there is one: the window the mouse was
// over (0x9b7a7c) is told it left (slot 0x48, the new point) when the mouse moved on to another or the cursor moved,
// and nothing or it is pressed; then the new one becomes that window and gets the move (slot 0x40: x, y, keys, and
// the word 0x9b7aa4).
void sf_mouse_move(int32_t h, int x, int y, int keys) {
    (void)h;
    G32(0x9b7b3c) = 0;
    uint8_t *t = (uint8_t *)(intptr_t)G32(0x9b7aac);
    if (t) {
        ((void(THISCALL *)(void *, int, int))game_at(0x5f7580))(t, x, y);
        return;
    }
    int32_t w = ((int32_t(*)(int *, int *))game_at(0x5f6f10))(&x, &y);
    ((void (*)(int32_t, int))game_at(0x5f1820))(w, 1);
    if (!w) return;
    int32_t c = G32(0x9b7a7c);
    if (c && (G32(0x9b7b3c) || w != c) && (!G32(0x9b7abc) || G32(0x9b7abc) == c))
        WIN_SLOT(c, 0x48, int(THISCALL *)(void *, int, int))((void *)(intptr_t)c, x, y);
    G32(0x9b7a7c) = w;
    WIN_SLOT(w, 0x40, int(THISCALL *)(void *, int, int, int, int))((void *)(intptr_t)w, x, y, keys, G32(0x9b7aa4));
}
int32_t THISCALL sf_look_default(uint8_t *s) {
    W32(s + 4, G32(0x9bc080)), W32(s + 8, G32(0x9bc08c)), W32(s + 0xc, G32(0x9bc084)), W32(s + 0x10, G32(0x9bc088));
    for (int k = 0; k < 33; k++) W32(s + 0x14 + 4 * k, G32(0x9bc090 + 4 * k));
    return G32(0x9bc110);
}

// ---- The sweep ----

enum { SC_SIZE = 0x4000, NREC = 64, NSLOT = 16 };
static uint8_t sc[SC_SIZE] __attribute__((aligned(16)));
static uint8_t sc_start[SC_SIZE], sc_after[SC_SIZE];
static uint32_t seed;
static int rnd(int n) {
    seed = seed * 1103515245u + 12345u;
    return n ? (int)((seed >> 8) % (uint32_t)n) : 0;
}
static int32_t norm(int32_t v) {
    if ((uint8_t *)(intptr_t)v >= sc && (uint8_t *)(intptr_t)v < sc + SC_SIZE) return 0x70000000 + (int32_t)((uint8_t *)(intptr_t)v - sc);
    return v;
}
static int32_t at(int off) { return (int32_t)(intptr_t)(sc + off); }

struct rec {
    int32_t id, self, a[5];
};
static struct rec log_[2][NREC];
static int log_n[2], side, recording;
static int32_t answer_of[NSLOT];
static void rec(int32_t id, int32_t self, const int32_t *a, int n) {
    if (log_n[side] >= NREC) return;
    struct rec *r = &log_[side][log_n[side]++];
    memset(r, 0, sizeof *r);
    r->id = id, r->self = norm(self);
    for (int i = 0; i < n && i < 5; i++) r->a[i] = norm(a[i]);
}

// The callee recorders: slot k logs `this` and its arguments and answers answer_of[k], popping slot_ret[k].
static uint32_t slot_addr[NSLOT];
int32_t sf_slot_ret[NSLOT];
static int32_t slot_nargs[NSLOT], slot_cdecl[NSLOT], slot_deref[NSLOT];
int32_t sf_record(int32_t *args, int32_t self, int k) {
    if (slot_deref[k]) {
        const int32_t *p = (const int32_t *)(intptr_t)args[0];
        int32_t v[5] = {p[0], p[1], p[2], p[3], slot_nargs[k] > 1 ? args[1] : 0};
        rec((int32_t)slot_addr[k], slot_cdecl[k] ? 0 : self, v, 5);
        return answer_of[k];
    }
    rec((int32_t)slot_addr[k], slot_cdecl[k] ? 0 : self, args, slot_nargs[k]);
    return answer_of[k];
}
asm(".text\n"
    "sf_rec_common:\n"
    "\tpush %eax\n"
    "\tpush %ecx\n"
    "\tlea 12(%esp),%edx\n"
    "\tpush %edx\n"
    "\tcall sf_record\n"
    "\tadd $8,%esp\n"
    "\tpop %ecx\n"
    "\tmov sf_slot_ret(,%ecx,4),%ecx\n"
    "\tpop %edx\n"
    "\tadd %ecx,%esp\n"
    "\tjmp *%edx\n");
#define REC_STUB(k) asm(".text\nsf_rec_" #k ":\n\tmov $" #k ",%eax\n\tjmp sf_rec_common\n");
REC_STUB(0)
REC_STUB(1)
REC_STUB(2)
REC_STUB(3)
REC_STUB(4)
REC_STUB(5)
REC_STUB(6)
REC_STUB(7)
REC_STUB(8)
REC_STUB(9)
REC_STUB(10)
REC_STUB(11)
REC_STUB(12)
REC_STUB(13)
REC_STUB(14)
REC_STUB(15)
void sf_rec_0(void), sf_rec_1(void), sf_rec_2(void), sf_rec_3(void), sf_rec_4(void), sf_rec_5(void), sf_rec_6(void),
    sf_rec_7(void), sf_rec_8(void), sf_rec_9(void), sf_rec_10(void), sf_rec_11(void), sf_rec_12(void), sf_rec_13(void),
    sf_rec_14(void), sf_rec_15(void);
static void (*const rec_stubs[NSLOT])(void) = {sf_rec_0, sf_rec_1, sf_rec_2, sf_rec_3, sf_rec_4, sf_rec_5, sf_rec_6, sf_rec_7,
                                                     sf_rec_8, sf_rec_9, sf_rec_10, sf_rec_11, sf_rec_12, sf_rec_13, sf_rec_14, sf_rec_15};

struct callee {
    uint32_t addr;
    int ret, nargs, cdecl;  // (a cdecl callee's ecx is whatever its caller left there: not recorded)
    int deref;              // the first argument points at four words (a rectangle on the caller's frame): log those
};
static uint8_t saved_code[NSLOT][5];
static int n_patched;
static void patch(const struct callee *c, int n) {
    for (int k = 0; k < n; k++) {
        slot_addr[k] = c[k].addr, sf_slot_ret[k] = c[k].ret, slot_nargs[k] = c[k].nargs, slot_cdecl[k] = c[k].cdecl,
        slot_deref[k] = c[k].deref;
        memcpy(saved_code[k], game_at(c[k].addr), 5);
        code_put_rel32(game_at(c[k].addr), 0xe9, (uint32_t)(uintptr_t)rec_stubs[k]);
    }
    n_patched = n;
}
static void unpatch(void) {
    for (int k = n_patched - 1; k >= 0; k--) memcpy(game_at(slot_addr[k]), saved_code[k], 5);
    n_patched = 0;
}

// A call with `this` in ecx and six words pushed; the bytes the callee popped are left in sf_popped.
int32_t sf_popped, sf_sp_before;
int32_t sf_call(void *fn, void *self, const int32_t *a);
asm(".text\n"
    "sf_call:\n"
    "\tpush %ebp\n"
    "\tmov %esp,%ebp\n"
    "\tpush %esi\n"
    "\tpush %edi\n"
    "\tpush %ebx\n"
    "\tmov 16(%ebp),%eax\n"
    "\tpush 20(%eax)\n"
    "\tpush 16(%eax)\n"
    "\tpush 12(%eax)\n"
    "\tpush 8(%eax)\n"
    "\tpush 4(%eax)\n"
    "\tpush (%eax)\n"
    "\tmov %esp,sf_sp_before\n"
    "\tmov 12(%ebp),%ecx\n"
    "\tcall *8(%ebp)\n"
    "\tmov %esp,%edx\n"
    "\tsub sf_sp_before,%edx\n"
    "\tmov %edx,sf_popped\n"
    "\tlea -12(%ebp),%esp\n"
    "\tpop %ebx\n"
    "\tpop %edi\n"
    "\tpop %esi\n"
    "\tpop %ebp\n"
    "\tret\n");

// The CRT's free, mocked for blocks in the scratch area while a run records.
static void (*orig_m_free)(void *p);
static struct hook_stats stats_m_free = {"(smallfn mock free)"};
static void shadow_m_free(void *p) {
    if (recording && (uint8_t *)p >= sc && (uint8_t *)p < sc + SC_SIZE) {
        int32_t a = (int32_t)(intptr_t)p;
        rec(0x644ef2, 0, &a, 1);
        return;
    }
    orig_m_free(p);
}

// The imports the closes call, swapped in the import table for a run: DeleteObject, DestroyWindow, UnregisterClassA.
static pthread_t sweep_thread;
static int on_run(void) { return recording && pthread_equal(pthread_self(), sweep_thread); }
enum { NIMP = 21 };
static int32_t real_imp[NIMP];
static int STD imp_delete_object(int32_t h) {
    if (!on_run()) return ((int(STD *)(int32_t))(intptr_t)real_imp[0])(h);
    rec(0x669058, 0, &h, 1);
    return answer_of[NSLOT - 1];
}
static int STD imp_destroy_window(int32_t h) {
    if (!on_run()) return ((int(STD *)(int32_t))(intptr_t)real_imp[1])(h);
    rec(0x66930c, 0, &h, 1);
    return answer_of[NSLOT - 2];
}
static int STD imp_unregister_class(int32_t name, int32_t inst) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t))(intptr_t)real_imp[2])(name, inst);
    int32_t a[2] = {name, inst};
    rec(0x6692a4, 0, a, 2);
    return answer_of[NSLOT - 3];
}
// GetWindowLongA answers the window at 0x300 or none; PeekMessageA fills the message with made-up words and answers
// yes peek_yes times; TranslateMessage and DispatchMessageA record the message's words (it lies on the caller's stack).
static int peek_yes, peek_calls;
static int32_t imp_window;
static int STD imp_get_window_long(int32_t h, int i) {
    if (!on_run()) return ((int(STD *)(int32_t, int))(intptr_t)real_imp[3])(h, i);
    int32_t a[2] = {h, i};
    rec(0x66934c, 0, a, 2);
    return imp_window;
}
static int STD imp_def_window_proc(int32_t h, int m, int w, int l) {
    if (!on_run()) return ((int(STD *)(int32_t, int, int, int))(intptr_t)real_imp[4])(h, m, w, l);
    int32_t a[4] = {h, m, w, l};
    rec(0x6692b0, 0, a, 4);
    return answer_of[NSLOT - 5];
}
static int STD imp_peek(int32_t *m, int32_t h, int lo, int hi, int rm) {
    if (!on_run()) return ((int(STD *)(int32_t *, int32_t, int, int, int))(intptr_t)real_imp[5])(m, h, lo, hi, rm);
    int32_t a[4] = {h, lo, hi, rm};
    rec(0x669358, 0, a, 4);
    for (int i = 0; i < 7; i++) m[i] = 0x1000 * peek_calls + i;
    return peek_calls++ < peek_yes;
}
static int STD imp_translate(int32_t *m) {
    if (!on_run()) return ((int(STD *)(int32_t *))(intptr_t)real_imp[6])(m);
    rec(0x66935c, 0, m, 5);
    return 1;
}
static int STD imp_dispatch(int32_t *m) {
    if (!on_run()) return ((int(STD *)(int32_t *))(intptr_t)real_imp[7])(m);
    rec(0x669340, 0, m, 5);
    return 0;
}
static int STD imp_metrics(int i) {
    if (!on_run()) return ((int(STD *)(int))(intptr_t)real_imp[8])(i);
    rec(0x669334, 0, &i, 1);
    return answer_of[NSLOT - 6];
}
static int32_t imp_parent;
static int STD imp_get_parent(int32_t h) {
    if (!on_run()) return ((int(STD *)(int32_t))(intptr_t)real_imp[9])(h);
    rec(0x6692c4, 0, &h, 1);
    return imp_parent;
}
static int STD imp_set_parent(int32_t h, int32_t parent) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t))(intptr_t)real_imp[10])(h, parent);
    int32_t a[2] = {h, parent};
    rec(0x6692c0, 0, a, 2);
    return answer_of[NSLOT - 7];
}
static int imp_equal;
static int STD imp_equal_rect(int32_t a, int32_t b) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t))(intptr_t)real_imp[11])(a, b);
    int32_t v[2] = {a, b};
    rec(0x6692bc, 0, v, 2);
    return imp_equal;
}
static int32_t imp_dc;
static int STD imp_get_dc(int32_t h) {
    if (!on_run()) return ((int(STD *)(int32_t))(intptr_t)real_imp[12])(h);
    rec(0x66927c, 0, &h, 1);
    return imp_dc;
}
static int STD imp_select_palette(int32_t dc, int32_t pal, int bg) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t, int))(intptr_t)real_imp[13])(dc, pal, bg);
    int32_t v[3] = {dc, pal, bg};
    rec(0x6690b8, 0, v, 3);
    return answer_of[NSLOT - 8];
}
static int STD imp_realize_palette(int32_t dc) {
    if (!on_run()) return ((int(STD *)(int32_t))(intptr_t)real_imp[14])(dc);
    rec(0x66909c, 0, &dc, 1);
    return answer_of[NSLOT - 9];
}
static int STD imp_release_dc(int32_t h, int32_t dc) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t))(intptr_t)real_imp[15])(h, dc);
    int32_t v[2] = {h, dc};
    rec(0x669280, 0, v, 2);
    return answer_of[NSLOT - 10];
}
static int STD imp_invalidate(int32_t h, int32_t rect, int erase) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t, int))(intptr_t)real_imp[16])(h, rect, erase);
    int32_t v[3] = {h, rect, erase};
    rec(0x669304, 0, v, 3);
    return 1;
}
// BeginPaint fills the paint rectangle with made-up numbers (and the DC); its answer is the DC or none.
static int32_t imp_paint_dc, imp_paint_rect[4];
static int STD imp_begin_paint(int32_t h, int32_t *ps) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t *))(intptr_t)real_imp[17])(h, ps);
    rec(0x6692b8, 0, &h, 1);
    if (!imp_paint_dc) return 0;
    ps[0] = imp_paint_dc;
    memcpy(ps + 2, imp_paint_rect, sizeof imp_paint_rect);
    return imp_paint_dc;
}
static int STD imp_end_paint(int32_t h, int32_t *ps) {
    if (!on_run()) return ((int(STD *)(int32_t, int32_t *))(intptr_t)real_imp[18])(h, ps);
    int32_t v[5] = {h, ps[0], ps[2], ps[3], ps[5]};
    rec(0x6692b4, 0, v, 5);
    return answer_of[NSLOT - 11];
}
static int imp_zoomed;
static int STD imp_is_zoomed(int32_t h) {
    if (!on_run()) return ((int(STD *)(int32_t))(intptr_t)real_imp[19])(h);
    rec(0x669270, 0, &h, 1);
    return imp_zoomed;
}
static int STD imp_show_window(int32_t h, int cmd) {
    if (!on_run()) return ((int(STD *)(int32_t, int))(intptr_t)real_imp[20])(h, cmd);
    int32_t v[2] = {h, cmd};
    rec(0x669320, 0, v, 2);
    return answer_of[NSLOT - 12];
}
static const uint32_t imp_slots[NIMP] = {0x669058, 0x66930c, 0x6692a4, 0x66934c, 0x6692b0, 0x669358, 0x66935c,
                                         0x669340, 0x669334, 0x6692c4, 0x6692c0, 0x6692bc, 0x66927c, 0x6690b8,
                                         0x66909c, 0x669280, 0x669304, 0x6692b8, 0x6692b4, 0x669270, 0x669320};
static void *const imp_mocks[NIMP] = {(void *)imp_delete_object, (void *)imp_destroy_window, (void *)imp_unregister_class,
                                      (void *)imp_get_window_long, (void *)imp_def_window_proc, (void *)imp_peek,
                                      (void *)imp_translate, (void *)imp_dispatch, (void *)imp_metrics,
                                      (void *)imp_get_parent, (void *)imp_set_parent, (void *)imp_equal_rect,
                                      (void *)imp_get_dc, (void *)imp_select_palette, (void *)imp_realize_palette,
                                      (void *)imp_release_dc, (void *)imp_invalidate, (void *)imp_begin_paint,
                                      (void *)imp_end_paint, (void *)imp_is_zoomed, (void *)imp_show_window};
static void imports_swap(int on) {
    for (int i = 0; i < NIMP; i++)
        if (on) real_imp[i] = G32(imp_slots[i]), G32(imp_slots[i]) = (int32_t)(intptr_t)imp_mocks[i];
        else G32(imp_slots[i]) = real_imp[i];
}

// mem_get and fclose, mocked on the sweep's thread while a run records: mem_get answers a block of the scratch area
// or none, fclose records its file.
static int mem_answer[4], mem_calls;
static void *(*orig_m_mem_get)(int n);
static struct hook_stats stats_m_mem_get = {"(smallfn mock mem_get)"};
static void *shadow_m_mem_get(int n) {
    if (!on_run()) return orig_m_mem_get(n);
    rec(0x5d4510, 0, &n, 1);
    int k = mem_calls++ & 3;
    return mem_answer[k] ? sc + mem_answer[k] : NULL;
}
static int (*orig_m_fclose)(void *f);
static struct hook_stats stats_m_fclose = {"(smallfn mock fclose)"};
static int shadow_m_fclose(void *f) {
    if (!on_run()) return orig_m_fclose(f);
    int32_t a = (int32_t)(intptr_t)f;
    rec(0x645598, 0, &a, 1);
    return answer_of[NSLOT - 4];
}

// Game words a function writes, saved around the runs and compared.
static const uint32_t words[] = {0x9b3374, 0x9b8178, 0x9b90d0, 0x9b90cc, 0x9b7ba0, 0x9b7cf0, 0x9b7cf4, 0x9b7cf8,
                                 0x9b7cfc, 0x9bbff8, 0x9b90f8, 0x9b90fc, 0x9b7b28, 0x9b7b14, 0x9bc4b0, 0x9b7ab8, 0x9b7b9c, 0x9b8dd4, 0x9b8e24,
                                 0x9bb568, 0x9b8198, 0x9b9104, 0x9b7b30, 0x9b7a78,
                                 0x9b3ab0, 0x9b7b2c, 0x9bc494, 0x9bc498, 0x9b7acc, 0x9b7ad0,
                                 0x9b7abc, 0x9b7ac0, 0x9b7a7c, 0x9b7b3c};
enum { NWORDS = sizeof words / sizeof words[0] };

static void compare(struct hook_stats *s, void *orig, void *ours, void *self, const int32_t *args, int cmp_answer,
                    const struct callee *callees, int n_callees, int swap_imports) {
    int32_t w_start[NWORDS], w_after[NWORDS], w_ours[NWORDS];
    int32_t answers[2], popped[2];
    memcpy(sc_start, sc, SC_SIZE);
    for (int i = 0; i < NWORDS; i++) w_start[i] = G32(words[i]);
    for (int k = 0; k < NSLOT; k++) answer_of[k] = rnd(3) ? rnd(0x1000) : 0;
    for (side = 0; side < 2; side++) {
        memcpy(sc, sc_start, SC_SIZE);
        for (int i = 0; i < NWORDS; i++) G32(words[i]) = w_start[i];
        log_n[side] = 0;
        patch(callees, n_callees);
        if (swap_imports) imports_swap(1);
        mem_calls = 0, peek_calls = 0, sweep_thread = pthread_self();
        recording = 1;
        answers[side] = sf_call(side ? ours : orig, self, args);
        popped[side] = sf_popped;
        recording = 0;
        if (swap_imports) imports_swap(0);
        unpatch();
        if (!side) {
            memcpy(sc_after, sc, SC_SIZE);
            for (int i = 0; i < NWORDS; i++) w_after[i] = G32(words[i]);
        }
    }
    for (int i = 0; i < NWORDS; i++) w_ours[i] = G32(words[i]), G32(words[i]) = w_start[i];
    s->calls++;
    char diff[160] = "";
    if (cmp_answer && norm(answers[0]) != norm(answers[1]))
        snprintf(diff, sizeof diff, "answer %#x, original %#x", norm(answers[1]), norm(answers[0]));
    else if (popped[0] != popped[1])
        snprintf(diff, sizeof diff, "popped %d, original %d", popped[1], popped[0]);
    else if (log_n[0] != log_n[1])
        snprintf(diff, sizeof diff, "%d calls, original %d", log_n[1], log_n[0]);
    for (int i = 0; i < log_n[0] && !diff[0]; i++)
        if (memcmp(&log_[0][i], &log_[1][i], sizeof(struct rec)))
            snprintf(diff, sizeof diff, "call %d: %#x this %#x (%#x, %#x), original %#x this %#x (%#x, %#x)", i,
                     log_[1][i].id, log_[1][i].self, log_[1][i].a[0], log_[1][i].a[1], log_[0][i].id, log_[0][i].self,
                     log_[0][i].a[0], log_[0][i].a[1]);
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
    for (int i = 0; i < 6; i++) a[i] = rnd(2) ? rnd(0x400) - 0x200 : at(rnd(SC_SIZE / 4) * 4);
}

#define SF_ENTRY(name) \
    static void *orig_##name; \
    static struct hook_stats stats_##name = {#name};
SF_ENTRY(sf_item_delete)
SF_ENTRY(sf_group_delete)
SF_ENTRY(sf_list_clear)
SF_ENTRY(sf_list_delete)
SF_ENTRY(sf_checkbox_close)
SF_ENTRY(sf_checkbox_delete)
SF_ENTRY(sf_radio_delete)
SF_ENTRY(sf_spritebox_delete)
SF_ENTRY(sf_editgroup_delete)
SF_ENTRY(sf_sprites_remove_all)
SF_ENTRY(sf_sprites_delete)
SF_ENTRY(sf_spritebox_init_1)
SF_ENTRY(sf_spritebox_init_5)
SF_ENTRY(sf_spritebox_init_2)
SF_ENTRY(sf_spritebox_init_4)
SF_ENTRY(sf_spritebox_init_6)
SF_ENTRY(sf_spritebox_init_3)
SF_ENTRY(sf_rect_offset)
SF_ENTRY(sf_rect_set)
SF_ENTRY(sf_rect_inflate)
SF_ENTRY(sf_let_go)
SF_ENTRY(sf_button_right_click)
SF_ENTRY(sf_write_check)
SF_ENTRY(sf_palette_class_close)
SF_ENTRY(sf_win_set_cursor_yes)
SF_ENTRY(sf_net_yes)
SF_ENTRY(sf_time_hold)
SF_ENTRY(sf_time_release)
SF_ENTRY(sf_busy_enter)
SF_ENTRY(sf_busy_leave)
SF_ENTRY(sf_jackal_close)
SF_ENTRY(sf_toolkit_close)
SF_ENTRY(sf_time_list_close)
SF_ENTRY(sf_text_static_init)
SF_ENTRY(sf_text_static_exit)
SF_ENTRY(sf_name_static_init)
SF_ENTRY(sf_name_static_exit)
SF_ENTRY(sf_arena_static_init)
SF_ENTRY(sf_arena_static_exit)
SF_ENTRY(sf_set_cursor_default)
SF_ENTRY(sf_syscommand)
SF_ENTRY(sf_pump_401_one)
SF_ENTRY(sf_pump_401_all)
SF_ENTRY(sf_task_flag_clear)
SF_ENTRY(sf_bar_width_init)
SF_ENTRY(sf_scroll_init_horz_nc)
SF_ENTRY(sf_editgroup_set_default)
SF_ENTRY(sf_widget_init_arena)
SF_ENTRY(sf_filewidget_close)
SF_ENTRY(sf_pops_close)
SF_ENTRY(sf_stringbox_on_scrolling)
SF_ENTRY(sf_bar_v_a)
SF_ENTRY(sf_bar_h_a)
SF_ENTRY(sf_bar_v_b)
SF_ENTRY(sf_bar_h_b)
SF_ENTRY(sf_work_buffer_exit_1)
SF_ENTRY(sf_work_buffer_exit_2)
SF_ENTRY(sf_clear3)
SF_ENTRY(sf_text_clear)
SF_ENTRY(sf_set_2c)
SF_ENTRY(sf_set_108)
SF_ENTRY(sf_set_128)
SF_ENTRY(sf_sprites_close)
SF_ENTRY(sf_dtor_66ff34)
SF_ENTRY(sf_rand_state)
SF_ENTRY(sf_cd_letter)
SF_ENTRY(sf_one_1)
SF_ENTRY(sf_zero_3)
SF_ENTRY(sf_zero_4)
SF_ENTRY(sf_zero_3b)
SF_ENTRY(sf_zero_2)
SF_ENTRY(sf_look_clear)
SF_ENTRY(sf_look_default)
SF_ENTRY(sf_list_widest)
SF_ENTRY(sf_reparent)
SF_ENTRY(sf_set_owner)
SF_ENTRY(sf_msg_poschanging)
SF_ENTRY(sf_msg_114)
SF_ENTRY(sf_msg_118)
SF_ENTRY(sf_msg_11c)
SF_ENTRY(sf_msg_120)
SF_ENTRY(sf_msg_hittest)
SF_ENTRY(sf_query_palette)
SF_ENTRY(sf_palette_changed)
SF_ENTRY(sf_activate)
SF_ENTRY(sf_paint_main)
SF_ENTRY(sf_paint_win)
SF_ENTRY(sf_sys_size)
SF_ENTRY(sf_mouse_move)

#define CHECK(name, self, a, cmp, ...)                                                                    \
    do {                                                                                                  \
        static const struct callee c_[] = {__VA_ARGS__};                                                  \
        compare(&stats_##name, orig_##name, (void *)name, self, a, cmp, c_, sizeof c_ / sizeof c_[0], 0); \
    } while (0)
#define CHECK0(name, self, a, cmp) compare(&stats_##name, orig_##name, (void *)name, self, a, cmp, NULL, 0, 0)

// A virtual-base object at `base`: its vbtable (outside the object, at 0x3000) with the two parts' offsets.
static void vbase_object(int base) {
    W32(sc + base, at(0x3000));
    W32(sc + 0x3004, 0x20 + 4 * rnd(0x80));
    W32(sc + 0x3008, 0x20 + 4 * rnd(0x80));
}

// The vtable stand-ins the items and the windows answer through: a deleting destructor and two window slots.
static void *THISCALL fk_delete(void *t, int f) {
    int32_t a = f;
    rec(0x7001, (int32_t)(intptr_t)t, &a, 1);
    return t;
}
static int fk_held;
static int THISCALL fk_held_slot(void *t) {
    rec(0x7002, (int32_t)(intptr_t)t, NULL, 0);
    return fk_held;
}
static int THISCALL fk_hide(void *t) {
    rec(0x7003, (int32_t)(intptr_t)t, NULL, 0);
    return 7;
}
static void *fk_vt[0x80];
static void fk_callback(void) { rec(0x7004, 0, NULL, 0); }
static int THISCALL fk_scroll(void *t, int a, int b) {
    int32_t v[2] = {a, b};
    rec(0x7005, (int32_t)(intptr_t)t, v, 2);
    return 9;
}

static int THISCALL fk_size(void *t, int a, int b, int c) {
    int32_t v[3] = {a, b, c};
    rec(0x7006, (int32_t)(intptr_t)t, v, 3);
    return 3;
}
static void *fk_vt_size[0x80];
static int THISCALL fk_a1(void *t, int a) {
    rec(0x7007, (int32_t)(intptr_t)t, &a, 1);
    return 11;
}
static int THISCALL fk_a2(void *t, int a, int b) {
    int32_t v[2] = {a, b};
    rec(0x7008, (int32_t)(intptr_t)t, v, 2);
    return 12;
}
static int THISCALL fk_a3(void *t, int a, int b, int c) {
    int32_t v[3] = {a, b, c};
    rec(0x7009, (int32_t)(intptr_t)t, v, 3);
    return 13;
}
static void *fk_vt_msg[0x80];
static int32_t fk_dd_dc;
static int STD fk_dd_get_dc(void *t, int32_t *out) {
    int32_t a = (int32_t)(intptr_t)out;
    rec(0x700a, (int32_t)(intptr_t)t, &a, 1);
    *out = fk_dd_dc;
    return 0;
}
static int STD fk_dd_release_dc(void *t, int32_t dc) {
    rec(0x700b, (int32_t)(intptr_t)t, &dc, 1);
    return 21;
}
static void *fk_vt_dd[0x80];
// The hit test's stand-in (patched over 0x5f6f10 for the mouse-move case): moves the point and answers a window.
static int THISCALL fk_a4(void *t, int a, int b, int c, int d) {
    int32_t v[4] = {a, b, c, d};
    rec(0x700d, (int32_t)(intptr_t)t, v, 4);
    return 15;
}
static int32_t fk_hit_window;
static int fk_hit(int *x, int *y) {
    int32_t v[2] = {*x, *y};
    rec(0x5f6f10, 0, v, 2);
    *x -= 3, *y += 5;
    return fk_hit_window;
}
static int THISCALL fk_redraw_rect(void *t, int32_t *rect, int flag) {
    int32_t v[5] = {rect[0], rect[1], rect[2], rect[3], flag};
    rec(0x700c, (int32_t)(intptr_t)t, v, 5);
    return 14;
}

static void sweep_lists(void) {
    int32_t a[6] = {0};
    for (int round = 0; round < 8; round++) {
        // The window list: nodes at 0x1000 + 0x20 k in a ring, items in the scratch block or none.
        fill();
        int n = rnd(5);
        for (int k = 0; k < 4; k++) {
            uint8_t *node = sc + 0x1000 + 0x20 * k;
            W32(node + 8, rnd(4) ? at(0x2000 + 0x40 * k) : 0);
            W32(node + 0xc, at(0x1000 + 0x20 * ((k + 1) % 4)));
        }
        W32(sc + 0x104, rnd(5) ? at(0x1000) : 0);
        W32(sc + 0x10c, n);
        W32(sc + 0x114, rnd(4) ? 0 : 1);
        a[0] = rnd(4);
        CHECK0(sf_list_clear, sc + 0x100, a, 0);
        CHECK0(sf_list_delete, sc + 0x100, a, 1);
        CHECK(sf_item_delete, sc + 0x100, a, 1, {0x5ebc90, 0, 0});
        CHECK(sf_group_delete, sc + 0x100, a, 1, {0x62bbf0, 0, 0});

        // The sprite list: its vbtable at 0x3000 for the part at +4 (the list's own vtable 0x66943c, whose slot 1 is
        // the stub 0x404270, recorded), nodes and items with fk_vt deleting destructors.
        fill();
        uint8_t *s = sc + 0x100, *p = s + 0x28;
        W32(s + 4, at(0x3000));
        W32(sc + 0x3004, 0x40 + 4 * rnd(0x40));
        for (int k = 0; k < 4; k++) {
            uint8_t *node = sc + 0x1000 + 0x20 * k, *item = sc + 0x2000 + 0x40 * k;
            W32(node, at(0x3100)), W32(item, at(0x3100));
            W32(node + 8, rnd(4) ? at(0x2000 + 0x40 * k) : 0);
            W32(node + 0xc, at(0x1000 + 0x20 * ((k + 1) % 4)));
        }
        W32(sc + 0x3104, 0x10);  // the virtual base 0x10 into a node or item, its vtable fk_vt
        for (int k = 0; k < 4; k++)
            W32(sc + 0x1010 + 0x20 * k, (intptr_t)fk_vt), W32(sc + 0x2010 + 0x40 * k, (intptr_t)fk_vt);
        W32(s + 8, rnd(5) ? at(0x1000) : 0);
        W32(s + 0x10, rnd(5));
        W32(p + 4, rnd(2) ? 0 : 0x5a5a);
        a[0] = rnd(4);
        CHECK(sf_sprites_remove_all, p, a, 0, {0x404270, 4, 1});
        CHECK(sf_sprites_delete, p, a, 1, {0x611730, 0, 0});
        CHECK(sf_sprites_delete, sc + 0x28, a, 1, {0x611730, 0, 0});  // (an object at the block's start: s == sc)
    }
}

static void sweep_widgets(void) {
    int32_t a[6];
    for (int round = 0; round < 8; round++) {
        fill();
        vbase_object(0x100);
        args6(a);
        a[0] = rnd(4);
        CHECK(sf_checkbox_close, sc + 0x100, a, 1, {0x608f50, 0, 0}, {0x5d4e40, 0, 0});
        CHECK(sf_checkbox_delete, sc + 0x11c, a, 1, {0x608f50, 0, 0}, {0x5d4e40, 0, 0}, {0x608e10, 0, 0}, {0x5d4dd0, 0, 0});
        CHECK(sf_radio_delete, sc + 0x148, a, 1, {0x609f20, 0, 0}, {0x608e10, 0, 0}, {0x5d4dd0, 0, 0});
        CHECK(sf_spritebox_delete, sc + 0x18c, a, 1, {0x610120, 0, 0}, {0x608e10, 0, 0}, {0x5d4dd0, 0, 0});
        CHECK(sf_editgroup_delete, sc + 0x18c, a, 1, {0x611a90, 0, 0}, {0x608e10, 0, 0}, {0x5d4dd0, 0, 0});
        args6(a);
        CHECK(sf_spritebox_init_1, sc + 0x100, a, 1, {0x610280, 0, 0}, {0x6095f0, 4, 1});
        CHECK(sf_spritebox_init_5, sc + 0x100, a, 1, {0x610280, 0, 0}, {0x609300, 0x14, 5});
        CHECK(sf_spritebox_init_2, sc + 0x100, a, 1, {0x610280, 0, 0}, {0x609470, 8, 2});
        CHECK(sf_spritebox_init_4, sc + 0x100, a, 1, {0x610280, 0, 0}, {0x6098d0, 4, 1});
        CHECK(sf_spritebox_init_6, sc + 0x100, a, 1, {0x610280, 0, 0}, {0x609730, 0x14, 5});
        CHECK(sf_spritebox_init_3, sc + 0x100, a, 1, {0x610280, 0, 0}, {0x6097f0, 8, 2});
        W32(sc + 0x100 + 0xa80, rnd(2) ? 0 : rnd(100));
        CHECK(sf_button_right_click, sc + 0x100, a, 1, {0x607b30, 4, 1});
        CHECK(sf_write_check, sc + 0x100, a, 1, {0x60ece0, 4, 1});

        // Rectangles and the let-go.
        a[0] = at(0x200), a[1] = rnd(0x400) - 0x200, a[2] = rnd(0x400) - 0x200, a[3] = rnd(800), a[4] = rnd(600);
        CHECK0(sf_rect_offset, NULL, a, 0);
        CHECK0(sf_rect_set, NULL, a, 0);
        CHECK0(sf_rect_inflate, NULL, a, 0);
        fk_held = rnd(2);
        W32(sc + 0x300, (intptr_t)fk_vt);
        a[0] = rnd(5) ? at(0x300) : 0;
        CHECK0(sf_let_go, NULL, a, 0);

        // The stubs and the class words.
        args6(a);
        CHECK0(sf_win_set_cursor_yes, sc + 0x100, a, 1);
        CHECK0(sf_net_yes, NULL, a, 1);
        CHECK0(sf_time_hold, sc + 0x100 + 4 * rnd(16), a, 0);
        CHECK0(sf_time_release, NULL, a, 0);
        CHECK0(sf_busy_enter, NULL, a, 1);
        CHECK0(sf_busy_leave, NULL, a, 0);
        int32_t h = G32(0x9b8178);
        G32(0x9b8178) = rnd(3) ? 0x1234 + rnd(100) : 0;  // (the recorder never deletes it; the word is put back)
        answer_of[NSLOT - 1] = rnd(2);
        compare(&stats_sf_palette_class_close, orig_sf_palette_class_close, (void *)sf_palette_class_close, NULL, a, 1, NULL, 0, 1);
        G32(0x9b8178) = h;
    }
}

// Each thunk run from a part whose displacement words are random, its target recorded.
#define THUNK_ENTRY(addr, kind, target, ret) {addr, #kind, target, ret, &orig_sf_thunk_##addr, (void *)sf_thunk_##addr, &stats_sf_thunk_##addr},
static const struct thunk {
    uint32_t addr;
    const char *kind;
    uint32_t target;
    int ret;
    void **orig;
    void *ours;
    struct hook_stats *stats;
} thunks[] = {SF_THUNKS(THUNK_ENTRY)};
static void sweep_thunks(void) {
    int32_t a[6];
    for (unsigned t = 0; t < sizeof thunks / sizeof thunks[0]; t++)
        for (int round = 0; round < 3; round++) {
            fill();
            args6(a);
            uint8_t *p = sc + 0x1000 + 4 * rnd(0x100);
            struct callee c = {thunks[t].target, thunks[t].ret, thunks[t].ret / 4};
            compare(thunks[t].stats, *thunks[t].orig, thunks[t].ours, p, a, 1, &c, 1, 0);
        }
}

// The closes and static initializers, with the game words they write set to scratch blocks or 0 (put back after the
// sweep) and every callee recorded.
static void sweep_closes(void) {
    int32_t a[6] = {0};
    for (int round = 0; round < 6; round++) {
        fill();
        for (int k = 0; k < 4; k++) mem_answer[k] = rnd(4) ? 0x3800 + 0x200 * k : 0;
        G32(0x9b7b28) = rnd(3) ? 0x10000 + rnd(100) : 0;
        G32(0x9b7b14) = 0x400000;
        G32(0x9bc4b0) = rnd(0x10000);
        G32(0x9b90f8) = rnd(3) ? at(0x3000) : 0;
        G32(0x9b7cf4) = rnd(2) ? at(0x3100) : 0;
        G32(0x9b7cf8) = rnd(2) ? at(0x3200) : 0;
        G32(0x9b7cfc) = rnd(2) ? at(0x3300) : 0;
        G32(0x9bbff8) = rnd(2) ? at(0x3400) : 0;
        CHECK(sf_jackal_close, NULL, a, 1, {0x62d100, 0, 0, 1}, {0x616890, 0, 0, 1}, {0x635750, 0, 0}, {0x6339b0, 0, 0, 1},
              {0x5df580, 0, 0, 1}, {0x60fd60, 0, 0, 1}, {0x60e5d0, 0, 0, 1}, {0x619610, 0, 0, 1}, {0x63cef0, 0, 0, 1}, {0x614e30, 0, 0, 1},
              {0x604680, 0, 0, 1}, {0x63b930, 0, 0, 1}, {0x5f04e0, 0, 0, 1}, {0x5fecf0, 0, 0, 1}, {0x616950, 0, 0});
        {
            static const struct callee c[] = {{0x5d7470, 0, 0}};
            compare(&stats_sf_toolkit_close, orig_sf_toolkit_close, (void *)sf_toolkit_close, NULL, a, 1, c, 1, 1);
        }
        CHECK0(sf_time_list_close, NULL, a, 0);
        CHECK(sf_text_static_init, NULL, a, 1, {0x645398, 0, 1, 1});
        CHECK0(sf_text_static_exit, NULL, a, 0);
        CHECK(sf_name_static_init, NULL, a, 1, {0x645398, 0, 1, 1}, {0x634bb0, 0, 2, 1});
        CHECK0(sf_name_static_exit, NULL, a, 0);
        CHECK(sf_arena_static_init, NULL, a, 1, {0x6168d0, 0, 0}, {0x645398, 0, 1, 1});
        CHECK(sf_arena_static_exit, NULL, a, 1, {0x6169c0, 0, 0});
    }
}

// The dead and unreached window, pump and widget functions.
static void sweep_rest(void) {
    int32_t a[6];
    for (int round = 0; round < 6; round++) {
        fill();
        args6(a);
        a[1] = rnd(2) ? 0xf060 : rnd(0x10000);
        imp_window = rnd(4) ? at(0x300) : 0;
        W32(sc + 0x300, (intptr_t)fk_vt);
        W32(sc + 0x300 + 0x404, rnd(2) ? (int32_t)(intptr_t)fk_callback : 0);
        W32(sc + 0x318, rnd(3) ? at(0x400) : 0);
        W32(sc + 0x400, (intptr_t)fk_vt);
        fk_held = rnd(2);
        peek_yes = rnd(4);
        compare(&stats_sf_syscommand, orig_sf_syscommand, (void *)sf_syscommand, NULL, a, 1, NULL, 0, 1);
        CHECK0(sf_set_cursor_default, NULL, a, 1);
        {
            static const struct callee c[] = {{0x62d5d0, 0, 0, 1}};
            compare(&stats_sf_pump_401_one, orig_sf_pump_401_one, (void *)sf_pump_401_one, NULL, a, 1, c, 1, 1);
            compare(&stats_sf_pump_401_all, orig_sf_pump_401_all, (void *)sf_pump_401_all, NULL, a, 1, c, 1, 1);
            compare(&stats_sf_bar_width_init, orig_sf_bar_width_init, (void *)sf_bar_width_init, NULL, a, 1, NULL, 0, 1);
        }
        CHECK0(sf_task_flag_clear, NULL, a, 0);
        args6(a);
        if (rnd(3) == 0) a[2] = 0;
        if (rnd(3) == 0) a[3] = 0;
        CHECK(sf_scroll_init_horz_nc, sc + 0x100, a, 1, {0x6054d0, 0x1c, 7});
        // EditGroup_set_default: a text in the block or none, box 0..3 with an old copy or none.
        for (int k = 0; k < 4; k++) W32(sc + 0x100 + 0x2c + 4 * k, rnd(2) ? at(0x2000 + 0x40 * k) : 0);
        strcpy((char *)sc + 0x2800, rnd(2) ? "default" : "");
        a[0] = rnd(4) ? at(0x2800) : 0, a[1] = rnd(4);
        for (int k = 0; k < 4; k++) mem_answer[k] = rnd(4) ? 0x3800 + 0x200 * k : 0;
        CHECK0(sf_editgroup_set_default, sc + 0x100, a, 1);
        // The widget's arena set-up: its parts' vbtables at 0x3000, answers 0 or not.
        static const int parts[4] = {0, 0x44, 0x58, 0xf8};
        for (int part = 0; part < 4; part++) W32(sc + 0x100 + parts[part], at(0x3000));
        W32(sc + 0x3008, 4 * rnd(0x40));
        a[0] = rnd(0x1000);
        CHECK(sf_widget_init_arena, sc + 0x100, a, 1, {0x60d1b0, 0, 0}, {0x6098d0, 4, 1}, {0x609f20, 0, 0}, {0x60e7c0, 0, 0},
              {0x6104b0, 4, 1}, {0x611a90, 0, 0});
        // The file widget's close, at 0x200 so that its tool window word (+0x33c0) lies in the block.
        W32(sc + 0x200 + 0x660, (intptr_t)fk_vt), W32(sc + 0x200 + 0x11ac, (intptr_t)fk_vt);
        W32(sc + 0x200 + 0x33c0, rnd(2) ? 0x20000 + rnd(100) : 0);
        {
            static const struct callee c[] = {{0x614f30, 0, 0}, {0x609f20, 0, 0}, {0x5e3820, 0, 0}};
            compare(&stats_sf_filewidget_close, orig_sf_filewidget_close, (void *)sf_filewidget_close, sc + 0x200, a, 1, c, 3, 1);
        }
        CHECK(sf_pops_close, NULL, a, 1, {0x600f00, 0, 0});
        W32(sc + 0x100, (intptr_t)fk_vt);
        args6(a);
        CHECK0(sf_stringbox_on_scrolling, sc + 0x100, a, 1);

        // The small methods found after padding.
        args6(a);
        W32(sc + 0x100 + 0x43c, rnd(3) ? at(0x800) : 0), W32(sc + 0x100 + 0x440, rnd(3) ? at(0x900) : 0);
        CHECK(sf_bar_v_a, sc + 0x100, a, 0, {0x606320, 4, 1});
        CHECK(sf_bar_h_a, sc + 0x100, a, 0, {0x606320, 4, 1});
        CHECK(sf_bar_v_b, sc + 0x100, a, 0, {0x606440, 4, 1});
        CHECK(sf_bar_h_b, sc + 0x100, a, 0, {0x606440, 4, 1});
        *(uint8_t *)game_at(0x9b9104) = (uint8_t)rnd(4);
        CHECK(sf_work_buffer_exit_1, NULL, a, 0, {0x5d7410, 0, 0});
        CHECK(sf_work_buffer_exit_2, NULL, a, 0, {0x5d7410, 0, 0});
        CHECK0(sf_clear3, sc + 0x100 + 4 * rnd(16), a, 1);
        CHECK0(sf_text_clear, sc + 0x100, a, 1);
        CHECK0(sf_set_2c, sc + 0x100, a, 1);
        CHECK0(sf_set_108, sc + 0x100, a, 1);
        CHECK0(sf_set_128, sc + 0x100, a, 1);
        W32(sc + 0x100 + 0x2c, rnd(0x10000));
        CHECK(sf_sprites_close, sc + 0x100, a, 1, {0x611730, 0, 0});
        CHECK(sf_dtor_66ff34, sc + 0x100, a, 1, {0x62bbf0, 0, 0});
        G32(0x9bb568) = rnd(0x10000) * 0x10001;
        CHECK0(sf_rand_state, NULL, a, 1);
        *(int8_t *)game_at(0x9b8198) = (int8_t)(rnd(2) ? 'A' + rnd(26) : 0x80 + rnd(0x80));
        CHECK0(sf_cd_letter, NULL, a, 1);
        CHECK0(sf_one_1, sc + 0x100, a, 1);
        CHECK0(sf_zero_3, sc + 0x100, a, 1);
        CHECK0(sf_zero_4, sc + 0x100, a, 1);
        CHECK0(sf_zero_3b, sc + 0x100, a, 1);
        CHECK0(sf_zero_2, sc + 0x100, a, 1);
        CHECK0(sf_look_clear, sc + 0x100, a, 1);
        {
            static int32_t look[37];
            memcpy(look, game_at(0x9bc080), sizeof look);
            for (int k = 0; k < 37; k++) G32(0x9bc080 + 4 * k) = rnd(0x10000) * 3 + k;
            CHECK0(sf_look_default, sc + 0x100, a, 1);
            memcpy(game_at(0x9bc080), look, sizeof look);
        }
        // The list's widest text: the object at the block's start (its words reach 0x3228), a ring of up to five nodes
        // at 0x3600 with items at 0x3700 and names at 0x3800.
        {
            uint8_t *o = sc;
            int n = rnd(6);
            for (int k = 0; k < n; k++) {
                uint8_t *node = sc + 0x3600 + 0x20 * k, *item = sc + 0x3700 + 0x10 * k;
                W32(node + 8, (intptr_t)item), W32(node + 0xc, at(0x3600 + 0x20 * ((k + 1) % n)));
                W32(node + 0x10, at(0x3600 + 0x20 * ((k + n - 1) % n)));
                W32(item + 4, rnd(5) ? at(0x3800 + 0x10 * k) : 0);
            }
            W32(o + 0x2158, n ? at(0x3600) : 0), W32(o + 0x215c, n ? at(0x3600 + 0x20 * rnd(n)) : 0);
            W32(o + 0x2160, n), W32(o + 0x2164, rnd(5));
            W32(o + 0x30b0, rnd(5) ? 1 : 0), W32(o + 0x30a8, (rnd(2) ? 0x10000 : 0) | (rnd(2) ? 0x40 : 0));
            W32(o + 0x3224, rnd(2) ? at(0x3900) : 0), W32(o + 0x3228, rnd(2) ? at(0x3910) : 0);
            W32(o + 0x316c, at(0x3920));
            int32_t c1 = G32(0x9b8d80), c2 = G32(0x9b8d84);
            G32(0x9b8d80) = rnd(2) ? at(0x3930) : 0, G32(0x9b8d84) = rnd(2) ? at(0x3940) : 0;
            CHECK(sf_list_widest, o, a, 1, {0x619280, 4, 1});
            G32(0x9b8d80) = c1, G32(0x9b8d84) = c2;
        }
        // The reparenting callback: a Win at 0x300 or none, its flag 0x20 or not, the parent the old desktop or not.
        {
            int32_t d0 = G32(0x9b7b40), d1 = G32(0x9b7b44);
            G32(0x9b7b40) = 0x1000 + rnd(4), G32(0x9b7b44) = 0x2000 + rnd(100);
            imp_window = rnd(4) ? at(0x300) : 0;
            sc[0x300 + 0x98] = (uint8_t)(rnd(3) ? 0 : 0x20);
            imp_parent = rnd(3) ? G32(0x9b7b40) : 0x1000 + rnd(4);
            compare(&stats_sf_reparent, orig_sf_reparent, (void *)sf_reparent, NULL, a, 1, NULL, 0, 1);
            G32(0x9b7b40) = d0, G32(0x9b7b44) = d1;
        }
        // A new owner: windows at 0x100 (this), 0x600 (the old owner, or none), 0xc00 (the new one, or the old one, or
        // none), the list's first entries made windows of the block at 0x1400.. with or without flag 1.
        {
            memcpy(fk_vt_size, fk_vt, sizeof fk_vt_size);
            fk_vt_size[0xc / 4] = (void *)fk_size;
            for (int k = 0; k < 3; k++) W32(sc + 0x100 + 0x500 * k + (k == 2 ? 0x100 : 0), (intptr_t)fk_vt_size);
            W32(sc + 0x100 + 0xa8, rnd(3) ? at(0x600) : 0);
            int pick = rnd(6);
            a[0] = pick == 0 ? 0 : pick == 1 ? R32(sc + 0x100 + 0xa8) : at(0xc00);
            imp_equal = rnd(3) == 0;
            static int32_t list[8];
            int32_t n0 = G32(0x9b7b34), drag = G32(0x9b7a6c);
            memcpy(list, game_at(0x9b6e48), sizeof list);
            int n = rnd(5);
            for (int k = 0; k < n; k++) {
                G32(0x9b6e48 + 4 * k) = at(0x1400 + 0x100 * k);
                sc[0x1400 + 0x100 * k + 0x9c] = (uint8_t)rnd(4);
            }
            G32(0x9b7b34) = n;
            G32(0x9b7a6c) = rnd(2) && n ? at(0x1400 + 0x100 * rnd(n)) : rnd(2) ? 0 : 0x77;
            static const struct callee c[] = {{0x5f4ec0, 0, 1, 1}};
            compare(&stats_sf_set_owner, orig_sf_set_owner, (void *)sf_set_owner, sc + 0x100, a, 1, c, 1, 1);
            memcpy(game_at(0x9b6e48), list, sizeof list);
            G32(0x9b7b34) = n0, G32(0x9b7a6c) = drag;
        }
        // The message crackers: a Win at 0x300 or none, the window the game's own or not.
        {
            memcpy(fk_vt_msg, fk_vt, sizeof fk_vt_msg);
            fk_vt_msg[0x110 / 4] = fk_vt_msg[0x114 / 4] = (void *)fk_a1;
            fk_vt_msg[0x118 / 4] = fk_vt_msg[0x12c / 4] = (void *)fk_a2;
            fk_vt_msg[0x11c / 4] = fk_vt_msg[0x120 / 4] = (void *)fk_a3;
            args6(a);
            W32(sc + 0x300, (intptr_t)fk_vt_msg);
            imp_window = rnd(4) ? at(0x300) : 0;
            G32(0x9b7b28) = rnd(3) ? a[0] : a[0] + 1;
            compare(&stats_sf_msg_poschanging, orig_sf_msg_poschanging, (void *)sf_msg_poschanging, NULL, a, 1, NULL, 0, 1);
            compare(&stats_sf_msg_114, orig_sf_msg_114, (void *)sf_msg_114, NULL, a, 1, NULL, 0, 1);
            compare(&stats_sf_msg_118, orig_sf_msg_118, (void *)sf_msg_118, NULL, a, 1, NULL, 0, 1);
            compare(&stats_sf_msg_11c, orig_sf_msg_11c, (void *)sf_msg_11c, NULL, a, 1, NULL, 0, 1);
            compare(&stats_sf_msg_120, orig_sf_msg_120, (void *)sf_msg_120, NULL, a, 1, NULL, 0, 1);
            a[1] = rnd(2) ? rnd(0x20000) - 0x10000 : a[1], a[2] = rnd(2) ? rnd(0x20000) - 0x10000 : a[2];
            compare(&stats_sf_msg_hittest, orig_sf_msg_hittest, (void *)sf_msg_hittest, NULL, a, 1, NULL, 0, 1);
        }
        // The palette handlers: the held DC's count 0..2, a DirectDraw surface at 0x500 or none, a DC from it or GetDC.
        for (int k = 0; k < 3; k++) {
            memcpy(fk_vt_dd, fk_vt, sizeof fk_vt_dd);
            fk_vt_dd[0x44 / 4] = (void *)fk_dd_get_dc, fk_vt_dd[0x68 / 4] = (void *)fk_dd_release_dc;
            W32(sc + 0x500, (intptr_t)fk_vt_dd);
            G32(0x9bc494) = rnd(4) == 0;
            G32(0x9b3ab0) = rnd(3);
            G32(0x9b7b2c) = G32(0x9b3ab0) ? 0x3000 + rnd(16) : 0;
            G32(0x9bc498) = rnd(2) ? at(0x500) : 0;
            fk_dd_dc = rnd(4) ? 0x4000 + rnd(16) : 0;
            imp_dc = rnd(4) ? 0x5000 + rnd(16) : 0;
            G32(0x9b8178) = 0x6000 + rnd(16);
            args6(a);
            if (rnd(3) == 0) a[1] = a[0];
            compare(&stats_sf_query_palette, orig_sf_query_palette, (void *)sf_query_palette, NULL, a, 1, NULL, 0, 1);
            compare(&stats_sf_palette_changed, orig_sf_palette_changed, (void *)sf_palette_changed, NULL, a, 0, NULL, 0, 1);
            a[1] = rnd(3) ? rnd(3) : rnd(0x20000), a[3] = rnd(3) ? 0 : rnd(0x20000);
            G32(0x9b7acc) = 5 + rnd(5), G32(0x9b7ad0) = 7 + rnd(5);
            compare(&stats_sf_activate, orig_sf_activate, (void *)sf_activate, NULL, a, 1, NULL, 0, 1);
            imp_paint_dc = rnd(4) ? 0x7000 + rnd(16) : 0;
            for (int i = 0; i < 4; i++) imp_paint_rect[i] = rnd(1024);
            static const struct callee pc[] = {{0x5f7320, 0, 2, 1, 1}, {0x5efd20, 0, 1, 1, 1}};
            compare(&stats_sf_paint_main, orig_sf_paint_main, (void *)sf_paint_main, NULL, a, 1, pc, 2, 1);
            fk_vt_msg[0x128 / 4] = (void *)fk_redraw_rect;
            W32(sc + 0x300, (intptr_t)fk_vt_msg);
            imp_window = rnd(4) ? at(0x300) : 0;
            compare(&stats_sf_paint_win, orig_sf_paint_win, (void *)sf_paint_win, NULL, a, 1, NULL, 0, 1);
        }
        // Minimize and restore: the active window at 0x300 with its owner at 0x600 (or none) and callback (or none).
        {
            int32_t act = G32(0x9b7ab8), pr = G32(0x9b7abc), cap = G32(0x9b7ac0), over = G32(0x9b7a7c);
            int32_t trk = G32(0x9b7aac);
            fk_vt_msg[0x5c / 4] = (void *)fk_held_slot;
            fk_vt_msg[0x48 / 4] = (void *)fk_a2, fk_vt_msg[0x40 / 4] = (void *)fk_a4;
            W32(sc + 0x300, (intptr_t)fk_vt_msg), W32(sc + 0x600, (intptr_t)fk_vt_msg);
            G32(0x9b7ab8) = at(0x300);
            W32(sc + 0x300 + 0x438, rnd(2) ? (int32_t)(intptr_t)fk_callback : 0);
            W32(sc + 0x300 + 0x8c, rnd(3) ? at(0x600) : 0);
            fk_held = rnd(2);
            G32(0x9b7abc) = rnd(2) ? at(0x300) : rnd(2) ? at(0x900) : 0;
            G32(0x9b7ac0) = rnd(2) ? at(0x300) : at(0x900);
            imp_zoomed = rnd(2);
            a[0] = rnd(4);
            compare(&stats_sf_sys_size, orig_sf_sys_size, (void *)sf_sys_size, NULL, a, 0, NULL, 0, 1);
            // The mouse move: tracking or not; the window under the mouse 0x300, 0x600 or none; the old one either.
            args6(a);
            a[1] = rnd(800), a[2] = rnd(600);
            G32(0x9b7aac) = rnd(4) ? 0 : at(0x900);
            fk_hit_window = rnd(4) ? at(rnd(2) ? 0x300 : 0x600) : 0;
            G32(0x9b7a7c) = rnd(4) ? at(rnd(2) ? 0x300 : 0x600) : 0;
            G32(0x9b7abc) = rnd(2) ? 0 : rnd(2) ? G32(0x9b7a7c) : at(0x900);
            G32(0x9b7aa4) = rnd(16);
            uint8_t hit_code[5];
            memcpy(hit_code, game_at(0x5f6f10), 5);
            code_put_rel32(game_at(0x5f6f10), 0xe9, (uint32_t)(uintptr_t)fk_hit);
            static const struct callee mc[] = {{0x5f7580, 8, 2}, {0x5f1820, 0, 2, 1}};
            compare(&stats_sf_mouse_move, orig_sf_mouse_move, (void *)sf_mouse_move, NULL, a, 0, mc, 2, 1);
            memcpy(game_at(0x5f6f10), hit_code, 5);
            G32(0x9b7ab8) = act, G32(0x9b7abc) = pr, G32(0x9b7ac0) = cap, G32(0x9b7a7c) = over, G32(0x9b7aac) = trk;
        }
    }
}

static void smallfn_sweep(void) {
    seed = (uint32_t)G32(0x9a64d4) * 2654435761u + 7;  // (the turn)
    for (int i = 0; i < 0x80; i++) fk_vt[i] = (void *)fk_hide;
    fk_vt[0] = (void *)fk_delete, fk_vt[0x5c / 4] = (void *)fk_held_slot, fk_vt[0xc0 / 4] = (void *)fk_scroll;
    sweep_thunks();
    sweep_lists();
    sweep_widgets();
    int32_t saved[NWORDS];
    for (int i = 0; i < NWORDS; i++) saved[i] = G32(words[i]);
    sweep_closes();
    sweep_rest();
    for (int i = 0; i < NWORDS; i++) G32(words[i]) = saved[i];
}

// ---- Hooks ----

#define SF_HOOK(addr, name, ends, ...)                                                                              \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, \
     &orig_##name, &stats_##name, 0, ends}
#define THUNK_HOOK_D4(addr, target) 0x2b, 0x49, 0xfc, 0xe9, (uint8_t)((target) - (addr) - 8), (uint8_t)(((target) - (addr) - 8) >> 8), (uint8_t)(((target) - (addr) - 8) >> 16), (uint8_t)(((target) - (addr) - 8) >> 24)
#define THUNK_HOOK_D448(addr, target) 0x2b, 0x89, 0xb8, 0xfb, 0xff, 0xff, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, (uint8_t)((target) - (addr) - 17), (uint8_t)(((target) - (addr) - 17) >> 8), (uint8_t)(((target) - (addr) - 17) >> 16), (uint8_t)(((target) - (addr) - 17) >> 24)
#define THUNK_HOOK_D4A18(addr, target) 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x18, 0x0a, 0x00, 0x00, 0xe9, (uint8_t)((target) - (addr) - 14), (uint8_t)(((target) - (addr) - 14) >> 8), (uint8_t)(((target) - (addr) - 14) >> 16), (uint8_t)(((target) - (addr) - 14) >> 24)
#define THUNK_HOOK_K444(addr, target) 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, (uint8_t)((target) - (addr) - 11), (uint8_t)(((target) - (addr) - 11) >> 8), (uint8_t)(((target) - (addr) - 11) >> 16), (uint8_t)(((target) - (addr) - 11) >> 24)
#define THUNK_HOOK_JMP(addr, target) 0xe9, (uint8_t)((target) - (addr) - 5), (uint8_t)(((target) - (addr) - 5) >> 8), (uint8_t)(((target) - (addr) - 5) >> 16), (uint8_t)(((target) - (addr) - 5) >> 24)
#define THUNK_HOOK(addr, kind, target, ret)                                                                   \
    {addr, (const uint8_t[]){THUNK_HOOK_##kind(addr, target)}, sizeof((const uint8_t[]){THUNK_HOOK_##kind(addr, target)}), \
     (void *)sf_thunk_##addr, (void *)sf_thunk_##addr, &orig_sf_thunk_##addr, &stats_sf_thunk_##addr, 0, 1},

static const struct hook smallfn_hooks[] = {
    SF_THUNKS(THUNK_HOOK)
    SF_HOOK(0x5f8610, sf_item_delete, 1, 0x56, 0x8b, 0xf1, 0xe8, 0x78, 0x36, 0xff, 0xff),
    SF_HOOK(0x5f8640, sf_group_delete, 0, 0x56, 0x8b, 0xf1, 0xc7, 0x06, 0x34, 0xff, 0x66, 0x00),
    SF_HOOK(0x5f86f0, sf_list_clear, 0, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    SF_HOOK(0x5f8770, sf_list_delete, 0, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    SF_HOOK(0x60e7c0, sf_checkbox_close, 0, 0x56, 0x8b, 0xf1, 0x33, 0xc0),
    SF_HOOK(0x60fd90, sf_checkbox_delete, 0, 0x53, 0x8d, 0x59, 0xe4, 0x56),
    SF_HOOK(0x60ce50, sf_radio_delete, 0, 0x56, 0x57, 0x8d, 0x79, 0xb8),
    SF_HOOK(0x6117e0, sf_spritebox_delete, 0, 0x56, 0x8d, 0xb1, 0x74, 0xff, 0xff, 0xff),
    SF_HOOK(0x612710, sf_editgroup_delete, 0, 0x56, 0x57, 0x8d, 0xb9, 0x74, 0xff, 0xff, 0xff),
    SF_HOOK(0x611730, sf_sprites_remove_all, 0, 0x53, 0x56, 0x8d, 0x71, 0xd8),
    SF_HOOK(0x6116e0, sf_sprites_delete, 0, 0x56, 0x57, 0x8d, 0x79, 0xd8),
    SF_HOOK(0x610420, sf_spritebox_init_1, 1, 0x56, 0x8b, 0xf1, 0xe8, 0x58, 0xfe, 0xff, 0xff),
    SF_HOOK(0x610440, sf_spritebox_init_5, 1, 0x56, 0x8b, 0xf1, 0xe8, 0x38, 0xfe, 0xff, 0xff),
    SF_HOOK(0x610480, sf_spritebox_init_2, 1, 0x56, 0x8b, 0xf1, 0xe8, 0xf8, 0xfd, 0xff, 0xff),
    SF_HOOK(0x6104b0, sf_spritebox_init_4, 1, 0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xfd, 0xff, 0xff),
    SF_HOOK(0x6104d0, sf_spritebox_init_6, 1, 0x56, 0x8b, 0xf1, 0xe8, 0xa8, 0xfd, 0xff, 0xff),
    SF_HOOK(0x610510, sf_spritebox_init_3, 1, 0x56, 0x8b, 0xf1, 0xe8, 0x68, 0xfd, 0xff, 0xff),
    SF_HOOK(0x5f8670, sf_rect_offset, 0, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
    SF_HOOK(0x5f86c0, sf_rect_set, 0, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
    SF_HOOK(0x606f00, sf_rect_inflate, 0, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
    SF_HOOK(0x5f86a0, sf_let_go, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    SF_HOOK(0x607a00, sf_button_right_click, 0, 0x8b, 0x81, 0x80, 0x0a, 0x00, 0x00),
    SF_HOOK(0x601bb0, sf_write_check, 0, 0x8b, 0x44, 0x24, 0x04, 0x81, 0xc1, 0x28, 0x22, 0x00, 0x00),
    SF_HOOK(0x5fecf0, sf_palette_class_close, 0, 0xa1, 0x78, 0x81, 0x9b, 0x00),
    SF_HOOK(0x5f6a30, sf_win_set_cursor_yes, 0, 0xb8, 0x01, 0x00, 0x00, 0x00),
    SF_HOOK(0x62d390, sf_net_yes, 0, 0xb8, 0x01, 0x00, 0x00, 0x00),
    SF_HOOK(0x616860, sf_time_hold, 0, 0x89, 0x0d, 0xd0, 0x90, 0x9b, 0x00),
    SF_HOOK(0x616870, sf_time_release, 0, 0xc7, 0x05, 0xd0, 0x90, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00),
    SF_HOOK(0x616880, sf_busy_enter, 0, 0xa1, 0xcc, 0x90, 0x9b, 0x00),
    SF_HOOK(0x616890, sf_busy_leave, 0, 0xff, 0x0d, 0xcc, 0x90, 0x9b, 0x00),
    SF_HOOK(0x62d500, sf_jackal_close, 1, 0xe8, 0xfb, 0xfb, 0xff, 0xff),
    SF_HOOK(0x5f04e0, sf_toolkit_close, 0, 0xa1, 0x28, 0x7b, 0x9b, 0x00),
    SF_HOOK(0x6169d0, sf_time_list_close, 0, 0xa1, 0xf8, 0x90, 0x9b, 0x00),
    SF_HOOK(0x5fd400, sf_text_static_init, 0, 0x53, 0x33, 0xdb, 0x68, 0x00, 0x02, 0x00, 0x00),
    SF_HOOK(0x5fd460, sf_text_static_exit, 0, 0xa1, 0xf4, 0x7c, 0x9b, 0x00),
    SF_HOOK(0x625f20, sf_name_static_init, 0, 0xb8, 0x74, 0x73, 0x69, 0x00),
    SF_HOOK(0x625f90, sf_name_static_exit, 0, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    SF_HOOK(0x6168a0, sf_arena_static_init, 0, 0xb9, 0xd8, 0x90, 0x9b, 0x00),
    SF_HOOK(0x6168c0, sf_arena_static_exit, 0, 0xb9, 0xd8, 0x90, 0x9b, 0x00),
    SF_HOOK(0x5f2670, sf_set_cursor_default, 0, 0xb8, 0x01, 0x00, 0x00, 0x00),
    SF_HOOK(0x5f2680, sf_syscommand, 0, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    SF_HOOK(0x5fd2c0, sf_pump_401_one, 0, 0x83, 0xec, 0x1c, 0x8d, 0x44, 0x24, 0x00),
    SF_HOOK(0x5fd310, sf_pump_401_all, 0, 0x83, 0xec, 0x1c, 0x53, 0x8b, 0x1d, 0x40, 0x93, 0x66, 0x00),
    SF_HOOK(0x5fd360, sf_task_flag_clear, 0, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00),
    SF_HOOK(0x6051c0, sf_bar_width_init, 0, 0x6a, 0x03, 0xff, 0x15, 0x34, 0x93, 0x66, 0x00),
    SF_HOOK(0x605960, sf_scroll_init_horz_nc, 0, 0x8b, 0x54, 0x24, 0x10, 0xc7, 0x05, 0x24, 0x8e, 0x9b, 0x00, 0x01, 0x00, 0x00, 0x00),
    SF_HOOK(0x6120d0, sf_editgroup_set_default, 0, 0x53, 0x8b, 0x5c, 0x24, 0x08),
    SF_HOOK(0x6136b0, sf_widget_init_arena, 0, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    SF_HOOK(0x613900, sf_filewidget_close, 0, 0x53, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x60, 0x06, 0x00, 0x00),
    SF_HOOK(0x6272f0, sf_pops_close, 0, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),
    SF_HOOK(0x629d40, sf_stringbox_on_scrolling, 0, 0x8b, 0x54, 0x24, 0x08, 0x8b, 0x01),
    SF_HOOK(0x5f8530, sf_bar_v_a, 0, 0x8b, 0x89, 0x3c, 0x04, 0x00, 0x00),
    SF_HOOK(0x5f8550, sf_bar_h_a, 0, 0x8b, 0x89, 0x40, 0x04, 0x00, 0x00),
    SF_HOOK(0x5f8570, sf_bar_v_b, 0, 0x8b, 0x89, 0x3c, 0x04, 0x00, 0x00),
    SF_HOOK(0x5f8590, sf_bar_h_b, 0, 0x8b, 0x89, 0x40, 0x04, 0x00, 0x00),
    SF_HOOK(0x616ac0, sf_work_buffer_exit_1, 0, 0x8a, 0x0d, 0x04, 0x91, 0x9b, 0x00),
    SF_HOOK(0x616b00, sf_work_buffer_exit_2, 0, 0x8a, 0x0d, 0x04, 0x91, 0x9b, 0x00),
    SF_HOOK(0x616b20, sf_clear3, 0, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),
    SF_HOOK(0x5fd860, sf_text_clear, 0, 0x8b, 0xc1, 0x33, 0xc9, 0x88, 0x08),
    SF_HOOK(0x618320, sf_set_2c, 0, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x08),
    SF_HOOK(0x618280, sf_set_108, 0, 0x8b, 0x44, 0x24, 0x04, 0x89, 0x81, 0x08, 0x01, 0x00, 0x00),
    SF_HOOK(0x5f05c0, sf_set_128, 0, 0x8b, 0x44, 0x24, 0x04, 0x89, 0x81, 0x28, 0x01, 0x00, 0x00),
    SF_HOOK(0x6116c0, sf_sprites_close, 0, 0x56, 0x8d, 0x71, 0x28, 0x8b, 0xce),
    SF_HOOK(0x5f8630, sf_dtor_66ff34, 0, 0xc7, 0x01, 0x34, 0xff, 0x66, 0x00),
    SF_HOOK(0x625800, sf_rand_state, 0, 0xa1, 0x68, 0xb5, 0x9b, 0x00),
    SF_HOOK(0x6003a0, sf_cd_letter, 0, 0x0f, 0xbe, 0x05, 0x98, 0x81, 0x9b, 0x00),
    SF_HOOK(0x62ed30, sf_one_1, 0, 0xb8, 0x01, 0x00, 0x00, 0x00),
    SF_HOOK(0x6176c0, sf_zero_3, 0, 0x33, 0xc0, 0xc2, 0x0c, 0x00),
    SF_HOOK(0x6176d0, sf_zero_4, 0, 0x33, 0xc0, 0xc2, 0x10, 0x00),
    SF_HOOK(0x616d80, sf_zero_3b, 0, 0x33, 0xc0, 0xc2, 0x0c, 0x00),
    SF_HOOK(0x616b30, sf_zero_2, 0, 0x33, 0xc0, 0xc2, 0x08, 0x00),
    SF_HOOK(0x62bd40, sf_look_clear, 0, 0x33, 0xc0, 0x89, 0x41, 0x04),
    SF_HOOK(0x62bdd0, sf_look_default, 0, 0xa1, 0x80, 0xc0, 0x9b, 0x00),
    SF_HOOK(0x5f4d50, sf_reparent, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    SF_HOOK(0x5f1070, sf_query_palette, 0, 0xa1, 0x94, 0xc4, 0x9b, 0x00),
    SF_HOOK(0x5f1150, sf_palette_changed, 0, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
    SF_HOOK(0x5f1340, sf_paint_main, 0, 0x83, 0xec, 0x50, 0x8d, 0x44, 0x24, 0x10),
    SF_HOOK(0x5f13b0, sf_paint_win, 0, 0x83, 0xec, 0x50, 0x56, 0x57),
    SF_HOOK(0x5f1480, sf_activate, 0, 0xa1, 0x28, 0x7b, 0x9b, 0x00),
    SF_HOOK(0x5f2830, sf_sys_size, 0, 0x8b, 0x44, 0x24, 0x04, 0x56),
    SF_HOOK(0x5f2290, sf_mouse_move, 0, 0x8b, 0x0d, 0xac, 0x7a, 0x9b, 0x00),
    SF_HOOK(0x5f1230, sf_msg_poschanging, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    SF_HOOK(0x5f1280, sf_msg_114, 0, 0x8b, 0x44, 0x24, 0x04, 0x6a, 0xeb),
    SF_HOOK(0x5f12b0, sf_msg_118, 0, 0x8b, 0x44, 0x24, 0x04, 0x6a, 0xeb),
    SF_HOOK(0x5f12e0, sf_msg_11c, 0, 0x8b, 0x44, 0x24, 0x04, 0x6a, 0xeb),
    SF_HOOK(0x5f1310, sf_msg_120, 0, 0x8b, 0x44, 0x24, 0x04, 0x6a, 0xeb),
    SF_HOOK(0x5f1420, sf_msg_hittest, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    SF_HOOK(0x5f4d90, sf_set_owner, 0, 0x56, 0x8b, 0x74, 0x24, 0x08),
    SF_HOOK(0x604ea0, sf_list_widest, 0, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0xb0, 0x30, 0x00, 0x00),
};
extern struct hook_module toolrec_module;
struct hook_module smallfn_module = {"smallfn", smallfn_hooks, HOOK_COUNT(smallfn_hooks), smallfn_sweep, &toolrec_module, -1};

// The free mock, listed last in hooks.c so that it chains in front of the other modules' free mocks and quiet's guard.
#define SF_MOCK(addr, id, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_m_##id, \
     (void *)shadow_m_##id, (void **)&orig_m_##id, &stats_m_##id, 1}
static const struct hook smallfn_mock_hooks[] = {
    SF_MOCK(0x644ef2, free, 0x56, 0x8b, 0x74, 0x24, 0x08),
    SF_MOCK(0x5d4510, mem_get, 0x8b, 0x44, 0x24, 0x04, 0x50),
    SF_MOCK(0x645598, fclose, 0x56, 0x8b, 0x74, 0x24, 0x08),
};
struct hook_module smallfn_mocks_module = {"smallfn_mocks", smallfn_mock_hooks, HOOK_COUNT(smallfn_mock_hooks), NULL, NULL, -1};
