// The game's NetMsg: a notice in a popup. There are two of them, global objects built by static initializers (the main one,
// 0x805338, which the game's notices go to through netmsg_pop, and a second one, 0x7fff80, placed elsewhere). A NetMsg is a Popup
// with a place on the screen, a flag saying it is showing, a number its timer is told apart by, and a timer (a Time) that takes it
// down again when the notice's time is up.
//
// netmsg_pop shows a notice in one of two ways. A notice that waits for the player (the kind 0, or a kind above 1 when the
// interface's table says so, and then only while the main screen is showing or in a game that is not a network game) is a modal
// popup on the stack, with the notice's picture when the delay is negative; the others are shown in the NetMsg itself, without
// waiting, and taken down after the delay (when it is positive) by the timer, or by netmsg_close.
// Both build and take down a Popup on the stack: the original's constructor and its destructor's members, call for call (the
// destruction is inlined in the original, and the modal path's and the other's differ in how they reach the members; the stores
// of vtable pointers are made as the original makes them).
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=netmsg gives the hooked functions
// back. In shadow mode quiet.c keeps its hook on netmsg_pop in front of this one (a check holds the call).
//
// What stays with the original, and why: the destructor (0x47ada0), its scalar form (0x47ad70) and the thunk that reaches it from the
// Buffer part (0x47afe0) run only at exit, after the last snap, so no scene can see a planted mistake in them. The static
// initializers (0x47a770, 0x47a7a0) are lone calls of the constructor with constants. The button handler (0x47a860, vtable slot
// 0xb0, which takes the notice down like netmsg_close) is reached only from a button in the Popup, and the notice shown in the NetMsg
// has none: a click on it is not passed there (a plant that left the notice up changed no snap).
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the names netmsg_pop and netmsg_close are Thinker's (NetMsg_pop,
// NetMsg_close), the others our own.
#include "ui.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/dialog.h"
#include "../engine/game.h"
#include "../engine/strlist.h"
#include "../engine/win.h"

// ---- The object -------------------------------------------------------------------------------------------

enum { NETMSG_MAIN = 0x805338, NETMSG_ALERT = 0x7fff80 };
enum { POPUP_SIZE = 0x537c, STACK_POPUP = 0x5400 };
// The number a NetMsg's timer passes to the expiry callback is the NetMsg's own number plus this.
enum { TIMER_ID = 0x46 };

struct game_netmsg {
    uint8_t popup[POPUP_SIZE];  // 0x0: a Popup (its Win and Buffer first)
    int32_t x, y;               // 0x537c: where the notice is put (pop_set_loc's arguments)
    int32_t active;             // 0x5384: a notice is showing
    int32_t id;                 // 0x5388: 0 for the main NetMsg, 1 for the other; the timer is given this plus 0x46
    struct game_time time;      // 0x538c: takes the notice down
};
GAME_AT(struct game_netmsg, x, 0x537c);
GAME_AT(struct game_netmsg, y, 0x5380);
GAME_AT(struct game_netmsg, active, 0x5384);
GAME_AT(struct game_netmsg, id, 0x5388);
GAME_AT(struct game_netmsg, time, 0x538c);
_Static_assert(sizeof(struct game_netmsg) == 0x53b4, "layout of the game's NetMsg");

enum { VTABLE_WIN = 0x66cb60, VTABLE_BUF = 0x66cb58 };

// ---- The game's data and code it uses (by address) ---------------------------------------------------------

enum {
    SCRIPT_FILE = 0x9b8aa8,   // the name of the script file the notices are read from
    CONSOLE = 0x9156b0,       // the main screen (its Win is a virtual base, found through the vbtable at its start)
    IFACE_MODE = 0x7d392c,    // the interface's mode, which indexes...
    IFACE_MODAL = 0x7ae778,   // ...a table of whether the notices of kinds above 1 are shown without waiting in it
    POP_STYLE = 0x6a721c,     // a style word the Popup's set-up reads: 6 while a NetMsg's notice is set up
    LABEL_TAIL = 0xdb,        // the label added under a notice shown in the NetMsg
    EXPIRE = 0x47a800,        // the expiry callback, as the timer is given it (the game's address: it is the Time's state)
};
// The Popup's offsets the notices use: its picture (a Sprite) and the pointer that shows it, and the flag a modal notice sets.
enum { POP_SPRITE = 0x2118, POP_ICON = 0x2144, POP_NO_PICTURE = 0x30ac };

static void *at(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static void put32(void *o, uint32_t off, uint32_t v) { *(uint32_t *)((uint8_t *)o + off) = v; }

typedef void(UI_THIS *method_fn)(void *);
static void call(uint32_t addr, void *o) { ((method_fn)(uintptr_t)game_va(addr))(o); }

// The Popup's close (it hides and frees what its set-up made), and its "add a line of text".
static void popup_hide(void *pop) { call(0x404a80, pop); }
static void popup_add_text(void *pop, char *s) { ((int(UI_THIS *)(void *, char *))(uintptr_t)game_va(0x6019f0))(pop, s); }

static struct game_win *console_win(void) {
    uint8_t *c = at(CONSOLE);
    int32_t vbase = (*(int32_t **)c)[1];
    return (struct game_win *)(c + vbase);
}

// The Popup on the stack taken apart as the modal path does: the Popup's own close, its scroll bar's, the scroll bar's two buttons'
// destructors, the scroll bar's GraphicWin, then the BasePop's destructor.
static void stack_popup_end_modal(uint8_t *pop) {
    put32(pop, 0, game_va(0x6695c8));
    put32(pop, 0x444, game_va(0x6695c0));
    call(0x404900, pop);
    put32(pop, 0x3230, game_va(0x669d58));
    put32(pop, 0x3230 + 0x444, game_va(0x669d50));
    call(0x605370, pop + 0x3230);
    call(0x406880, pop + 0x4828);
    call(0x406880, pop + 0x3cdc);
    call(0x5d4dd0, pop + 0x3230);
    call(0x4064d0, pop);
}

// A button member taken apart by its two destructor calls.
static void button_member_end(uint8_t *m) {
    put32(m, 0, game_va(0x669754));
    put32(m, 0x444, game_va(0x66974c));
    call(0x607da0, m);
    call(0x607040, m);
}

// The rest of the Popup taken apart as the original inlines it, from the BasePop's close on: the members in the destructor's order.
static void popup_members_end(uint8_t *pop) {
    put32(pop, 0, game_va(0x6698d4));
    put32(pop, 0x444, game_va(0x6698cc));
    call(0x600f00, pop);
    call(0x5fa870, pop + 0x3098);
    call(0x406910, pop + 0x2358);
    call(0x608e10, pop + 0x2d70);
    call(0x5d4dd0, pop + 0x2358);
    uint32_t *head = at(0x9b3374);
    call(0x4066c0, pop + 0x21a8);
    put32(pop, 0x21a8, game_va(0x6693ac));
    *head = *(uint32_t *)(pop + 0x21a8 + 4);
    call(0x4066c0, pop + 0x2178);
    put32(pop, 0x2178, game_va(0x6693ac));
    *head = *(uint32_t *)(pop + 0x2178 + 4);
    call(0x5e3820, pop + 0x2118);
    call(0x406880, pop + 0x15a8);
    call(0x406880, pop + 0xa5c);
    call(0x5d45b0, pop + 0xa28);
    call(0x5d4dd0, pop);
}

// The Popup on the stack taken apart as the other path does: the destructor inlined whole.
static void stack_popup_end(uint8_t *pop) {
    put32(pop, 0, game_va(0x6695c8));
    put32(pop, 0x444, game_va(0x6695c0));
    call(0x404900, pop);
    put32(pop, 0x3230, game_va(0x669d58));
    put32(pop, 0x3230 + 0x444, game_va(0x669d50));
    call(0x605370, pop + 0x3230);
    button_member_end(pop + 0x4828);
    button_member_end(pop + 0x3cdc);
    call(0x5d4dd0, pop + 0x3230);
    popup_members_end(pop);
}

// ---- The class ---------------------------------------------------------------------------------------------

static struct game_netmsg *UI_THIS netmsg_ctor(struct game_netmsg *m, int x, int y, int id) {
    game_popup_ctor(m);
    time_ctor(&m->time);
    m->y = y;
    m->x = x;
    put32(m, 0, game_va(VTABLE_WIN));
    put32(m, 0x444, game_va(VTABLE_BUF));
    m->active = 0;
    m->id = id;
    return m;
}

// The notice taken down, if one is showing: the flag cleared, the timer closed and the Popup closed.
static void UI_THIS netmsg_close(struct game_netmsg *m) {
    if (!m->active) return;
    m->active = 0;
    time_close(&m->time);
    popup_hide(m);
}

// The timer's callback, given the NetMsg's number plus 0x46: the main NetMsg's notice is taken down for 0x46, the other's for any
// other number.
static void UI_CDECL netmsg_expire(int id) {
    struct game_netmsg *m = at(id - TIMER_ID == 0 ? NETMSG_MAIN : NETMSG_ALERT);
    if (!m->active) return;
    m->active = 0;
    time_close(&m->time);
    popup_hide(m);
}

// Whether a notice of this kind waits for the player.
static int waits(int kind) {
    if (kind != 0) {
        if (kind <= 1) return 0;
        if (word(IFACE_MODAL + 4 * word(IFACE_MODE)) != 0) return 0;
    }
    if (win_is_visible(console_win())) return 1;
    return *game_net_multiplayer == 0;
}

static void UI_THIS netmsg_pop(struct game_netmsg *m, char *label, int delay, int kind, char *picture) {
    uint8_t pop[STACK_POPUP] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    if (waits(kind)) {
        game_popup_start(pop, at(SCRIPT_FILE), label, -1, 0, 0, 0);
        int no_picture = (*game_net_multiplayer != 0 || delay >= 0) ? 1 : 0;
        *(int32_t *)(pop + POP_NO_PICTURE) = no_picture;
        if (picture && !no_picture) {
            int w, h;
            if (!game_pcx_dimensions(picture, &w, &h) && !game_sprite_init(pop + POP_SPRITE, picture, w, h))
                *(void **)(pop + POP_ICON) = pop + POP_SPRITE;
        }
        game_base_pop_exec_3(pop, 0, 0);
        stack_popup_end_modal(pop);
        return;
    }
    if (m->active) {
        m->active = 0;
        time_close(&m->time);
        popup_hide(m);
    }
    put_word(POP_STYLE, 6);
    game_base_pop_init(m, 0x100, 0);
    pop_set_loc((struct game_base_pop *)m, m->x, m->y);
    if (!game_popup_start(m, at(SCRIPT_FILE), label, -1, 0, 0x180, 0)) {
        char line[0x64];
        line[0] = 0;
        strcat(line, game_label(LABEL_TAIL));
        popup_add_text(m, line);
        m->active = 1;
        game_base_pop_exec_3(m, 0, 0);
        put_word(POP_STYLE, 0);
        if (delay > 0) time_start(&m->time, (void *)(uintptr_t)game_va(EXPIRE), (void *)(intptr_t)(m->id + TIMER_ID), (uint32_t)delay, 0x3c);
    }
    put_word(POP_STYLE, 0);
    stack_popup_end(pop);
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook netmsg_hooks[] = {
    UI_HOOK(0x47acf0, netmsg_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x48, 0x64, 0x65, 0x00),  // push ebp; mov ebp, esp; push -1; push handler
    UI_HOOK(0x47a7d0, netmsg_close, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x84, 0x53, 0x00, 0x00),       // push esi; mov esi, ecx; mov eax, [esi+0x5384]
    UI_HOOK(0x47a800, netmsg_expire, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x83, 0xc0, 0xba),     // push ebp; mov ebp, esp; mov eax, [ebp+8]; add eax, -0x46
    UI_HOOK(0x47a890, netmsg_pop, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),         // push ebp; mov ebp, esp; mov eax, fs:0
};

struct hook_module netmsg_module = {"netmsg", netmsg_hooks, UI_HOOK_COUNT(netmsg_hooks), NULL, NULL, -1};
