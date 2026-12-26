// The game's task loop: the small message pumps every screen runs (Thinker's and OpenSMACX's do_all_draws,
// do_all_non_input, flush_input and their kin). Each takes some kind of message out of the queue and
// dispatches it (WM_PAINT 0xf, the keys 0x100..0x108, the mouse 0x200..0x209, WM_CHAR 0x102, the game's own
// timer message 0x401, anything up to 0x400 or from 0x400 on), with the word at 0x9b7b9c saying which kind
// the pump is in (the window procedure and the timers read it), and between messages lets the network
// layer (0x636300) and the key recorder (0x62d5b0, 0x62d5d0) have a turn. Message 0x402 is the key
// recorder's: it goes to its object (0x632db0) instead of the window, and is dropped when there is none.
//
// Hooked the way the rebuilt screens are (src/ui/ui.h): the same code in on and shadow mode, no check;
// every scene and soak runs them (a mistake here stalls every run). quiet.c's holds on do_all_non_input,
// do_all_draws and flush_input stay chained in front (hooks_apply puts a quiet hook ahead of a module's
// entry at the same address). The module is its own (`tasks`), so CHIRON_SKIP=tasks gives them back.
//
// Reimplemented from terranx.exe 2.0's disassembly. wait_task, do_task and do_all_tasks are mostly called
// by the network code, but wait_task is also the Win class's modal loop's pump (winplumb.c) and do_task the
// Console's and the planet buster's.
//
// Left with the original, with the reason:
//   do_sound (0x5fd2b0): `xor eax, eax; ret`, three bytes, shorter than a jump.
//   Written here but unhooked, since no scene calls them or a plant in them changed no snap or state (a trace
//   of 18 scenes, first_turn, console_orders, menubar_popup and menuevt among them): do_task (0x5fc7f0), do_all_tasks
//   (0x5fc8f0) and do_draw (0x5fcb60), which the trace saw no call of (do_task's callers are the planet buster's wait
//   and a debug loop, the other two the network code's); do_all_tasks_2 (0x5fc9f0), called after a PullDown closes,
//   where every caller has cleared the press words already (plants that cleared them always, or left the first
//   naming the window, changed nothing); time_flush (0x5fd370), called whenever a Time is stopped, whose plants
//   (the timer messages dispatched with the flag clear, so their callbacks run, or left in the queue) changed only
//   the `flips` of the menu column's second slide up, as an unused environment variable does too (see
//   graphicwin.c on init_2). Their hook entries are kept in tasks_unhooked.
//   The functions between these that nothing calls (0x5fc9e0, 0x5fcc20..0x5fcf90, 0x5fd050, 0x5fd0a0,
//   0x5fd1c0, 0x5fd220, 0x5fd280..0x5fd2a0, 0x5fd2c0, 0x5fd310, 0x5fd360).
#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "game.h"

#define STD __attribute__((stdcall))

enum {
    TASK_FLAG = 0x9b7b9c,  // which kind of message the pump is taking (0 none)
    PRESS1 = 0x9b7acc, PRESS2 = 0x9b7ad0,
    MACROS = 0x9be608,     // the key recorder's object, or NULL
    NET_TICK = 0x636300, MACRO_A = 0x62d5b0, MACRO_B = 0x62d5d0, MACRO_MSG = 0x632db0,
    IMP_DISPATCH = 0x669340, IMP_PEEK = 0x669358, IMP_TRANSLATE = 0x66935c,
    PM_REMOVE = 1,
    WM_PAINT = 0xf, WM_KEYFIRST = 0x100, WM_KEYLAST = 0x108, WM_CHAR = 0x102, WM_MOUSEFIRST = 0x200,
    WM_MOUSELAST = 0x209, WM_USER = 0x400, MSG_TIMER = 0x401, MSG_MACRO = 0x402,
};

// A Windows MSG.
struct msg {
    uint32_t hwnd, message, wparam, lparam, time, x, y;
};

static int32_t *w32(uint32_t addr) { return (int32_t *)game_at(addr); }
static void *import(uint32_t addr) { return *(void **)game_at(addr); }

static void set_flag(int v) { *w32(TASK_FLAG) = v; }
static void net_tick(void) { ((void (*)(void))game_at(NET_TICK))(); }
static void macro_a(void) { ((void (*)(void))game_at(MACRO_A))(); }
static void macro_b(void) { ((void (*)(void))game_at(MACRO_B))(); }

static int peek(struct msg *m, uint32_t hwnd, unsigned lo, unsigned hi, unsigned remove) {
    return ((int(STD *)(struct msg *, uint32_t, unsigned, unsigned, unsigned))import(IMP_PEEK))(m, hwnd, lo, hi, remove);
}
static void dispatch(struct msg *m) {
    ((int(STD *)(struct msg *))import(IMP_TRANSLATE))(m);
    ((intptr_t(STD *)(struct msg *))import(IMP_DISPATCH))(m);
}

// A message from WM_USER on: the key recorder's goes to it (and is dropped without one); others are
// dispatched.
static void user_message(struct msg *m) {
    if (m->message == MSG_MACRO) {
        void *o = *(void **)game_at(MACROS);
        if (o) ((void(UI_THIS *)(void *))game_at(MACRO_MSG))(o);
        return;
    }
    dispatch(m);
}

// Every WM_PAINT dispatched, with the flag set to 1 for each.
static void paint_all(void) {
    struct msg m;
    for (;;) {
        set_flag(1);
        net_tick();
        macro_b();
        macro_a();
        if (!peek(&m, 0, WM_PAINT, WM_PAINT, PM_REMOVE)) return;
        dispatch(&m);
    }
}

// The paints, then one message of any other kind.
void wait_task(void) {
    struct msg m;
    set_flag(0);
    net_tick();
    macro_a();
    macro_b();
    paint_all();
    set_flag(0);
    if (peek(&m, 0, 0, WM_USER, PM_REMOVE)) {
        dispatch(&m);
        return;
    }
    if (peek(&m, 0, WM_USER, 0xffff, PM_REMOVE)) user_message(&m);
}

// The same, answering whether there was a message besides the paints.
int do_task(void) {
    struct msg m;
    set_flag(0);
    net_tick();
    macro_a();
    macro_b();
    paint_all();
    set_flag(0);
    if (peek(&m, 0, 0, WM_USER, PM_REMOVE)) {
        dispatch(&m);
        return 1;
    }
    if (!peek(&m, 0, WM_USER, 0xffff, PM_REMOVE)) return 0;
    user_message(&m);
    return 1;
}

// Every message, the paints first each time round.
void do_all_tasks(void) {
    struct msg m;
    for (;;) {
        set_flag(0);
        net_tick();
        macro_a();
        macro_b();
        for (;;) {
            set_flag(1);
            net_tick();
            macro_b();
            macro_a();
            if (!peek(&m, 0, WM_PAINT, WM_PAINT, PM_REMOVE)) break;
            dispatch(&m);
        }
        set_flag(0);
        if (peek(&m, 0, 0, WM_USER, PM_REMOVE)) {
            dispatch(&m);
            continue;
        }
        if (!peek(&m, 0, WM_USER, 0xffff, PM_REMOVE)) break;
        user_message(&m);
    }
    set_flag(0);
    macro_a();
}

// After a window closed: it no longer has the mouse's press (the first press word, or the second when the
// first is clear, names it).
void do_all_tasks_2(void *win) {
    set_flag(0);
    if (win) {
        int32_t p = *w32(PRESS1);
        if (!p) p = *w32(PRESS2);
        if ((intptr_t)win == p) *w32(PRESS1) = *w32(PRESS2) = 0;
    }
    macro_a();
}

// One message that is not input (not the keys 0x100..0x108 and not the mouse 0x200..0x209): the first of
// the three kinds that has one waiting, then the earliest of what was found, taken and dispatched.
int do_non_input(void) {
    struct msg m[3];
    net_tick();
    macro_b();
    macro_a();
    for (int i = 0; i < 3; i++) m[i].time = 0xffffffff;
    if (!peek(&m[0], 0, 0, 0xff, 0) && !peek(&m[1], 0, 0x109, 0x1ff, 0) && !peek(&m[2], 0, 0x20a, 0xffff, 0)) return 0;
    int best = 0;
    for (int k = 1; k < 3; k++)
        if (m[k].time < m[best].time) best = k;
    uint32_t hwnd = m[best].hwnd, message = m[best].message;
    peek(&m[0], hwnd, message, message, PM_REMOVE);
    dispatch(&m[0]);
    return 1;
}

// Every message that is not input.
void do_all_non_input(void) {
    do set_flag(0x20);
    while (do_non_input());
    set_flag(0);
    macro_a();
    macro_b();
}

// One paint, answering whether there was one.
int do_draw(void) {
    struct msg m;
    net_tick();
    macro_b();
    macro_a();
    if (!peek(&m, 0, WM_PAINT, WM_PAINT, PM_REMOVE)) return 0;
    dispatch(&m);
    return 1;
}

// Every paint.
void do_all_draws(void) {
    paint_all();
    set_flag(0);
}

// Every character message.
void do_all_chars(void) {
    struct msg m;
    set_flag(4);
    do {
        net_tick();
        macro_b();
    } while (peek(&m, 0, WM_CHAR, WM_CHAR, PM_REMOVE) && (dispatch(&m), 1));
    set_flag(0);
    macro_a();
}

// Throw away the keys and the mouse messages waiting; nobody has the mouse's press any more.
void flush_input(void) {
    struct msg m;
    while (peek(&m, 0, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE)) {
    }
    *w32(PRESS1) = *w32(PRESS2) = 0;
    macro_b();
    while (peek(&m, 0, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE)) {
    }
    *w32(PRESS1) = *w32(PRESS2) = 0;
    macro_b();
    macro_b();
}

// Every message of the game's timers, with the flag's low six bits set meanwhile.
void time_flush(void) {
    struct msg m;
    *w32(TASK_FLAG) |= 0x3f;
    while (peek(&m, 0, MSG_TIMER, MSG_TIMER, PM_REMOVE)) dispatch(&m);
    set_flag(0);
}

static const struct hook tasks_hooks[] = {
    UI_HOOK(0x5fc700, wait_task, 0x83, 0xec, 0x38, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK_CALL(0x5fca30, do_non_input, 0x83, 0xec, 0x54, 0xe8, 0xc8, 0x98, 0x03, 0x00),
    UI_HOOK(0x5fcb20, do_all_non_input, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x20, 0x00, 0x00, 0x00),
    UI_HOOK(0x5fcbb0, do_all_draws, 0x83, 0xec, 0x1c, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x01, 0x00, 0x00, 0x00),
    UI_HOOK(0x5fcfe0, do_all_chars, 0x83, 0xec, 0x1c, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x04, 0x00, 0x00, 0x00),
    UI_HOOK(0x5fd120, flush_input, 0x83, 0xec, 0x1c, 0x8d, 0x44, 0x24, 0x00),
};

// Written but unhooked (see the header): no scene shows a plant in them. Their hook entries are kept here.
static const struct hook tasks_unhooked[] __attribute__((unused)) = {
    UI_HOOK(0x5fc7f0, do_task, 0x83, 0xec, 0x38, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x5fc8f0, do_all_tasks, 0x83, 0xec, 0x38, 0x53, 0x8b, 0x1d, 0x5c, 0x93, 0x66, 0x00),
    UI_HOOK(0x5fc9f0, do_all_tasks_2, 0x8b, 0x4c, 0x24, 0x04, 0x33, 0xd2),
    UI_HOOK_CALL(0x5fcb60, do_draw, 0x83, 0xec, 0x1c, 0xe8, 0x98, 0x97, 0x03, 0x00),
    UI_HOOK(0x5fd370, time_flush, 0x8b, 0x0d, 0x9c, 0x7b, 0x9b, 0x00),
};

struct hook_module tasks_module = {"tasks", tasks_hooks, UI_HOOK_COUNT(tasks_hooks), NULL, NULL, -1};
