// Three dead pieces of the Jackal library, reimplemented from terranx.exe 2.0's disassembly (neither OpenSMACX nor
// Thinker has them); nothing in the exe refers to any of them.
//
// - The service chooser (0x630d70, thiscall on the network object, no arguments): a list of DirectPlay services is
//   filled by DirectPlayEnumerateA with jacknet_lib's callback 0x630bf0 (the list's address in 0x9be5f0 for the
//   call), a popup offers them, and the chosen one is opened with the service open 0x62e2a0. Answers 7 when the
//   object's word 0x6e0 (or 0x6e8) is clear, 4 when the popup factory fails, 1 when the enumeration fails or the
//   popup is cancelled, else what the start or the open answers. The list is a ring on the stack (vtables 0x66eb20
//   and 0x66eb1c, its virtual base arena at +0x24), of which only the arena is taken down at the end.
// - The session lobby (0x631050, thiscall on the network object, no arguments), an older form of the session
//   dialog (jacksess.c), whose window it builds on its stack and takes down unused: a popup asks whether to join or
//   create; joining enumerates the sessions (0x62e420) into a ring on the stack, asks again while there are none
//   (Cancel exits the program, exit(2); the popup's word 0x3100 set goes on to creating), then offers the sessions;
//   the chosen one is joined (0x62e540) after a popup for the player's name (and the password, if the session's
//   name word is set). Creating asks for the names and the most players (a two-digit field, "16"; more than 16
//   asks again), creates the session (0x62eaa0) and joins it the same way. Cancelling the create popup goes on to
//   the session list as it stands. Answers 0 when the object's word 0x6e0 is clear or on any failure, 4 when the
//   popup factory fails, else the join's answer.
// - A cursor made from a sprite (vtable-less, 0x10 bytes: the cursor handle, a copy of the sprite, the hot spot):
//   the constructor (0x63b2d0), the build (0x63b2e0: the sprite drawn centred into two stack Buffers the size of the
//   system cursor, a white one and a black one, the first copied into a 1-bit DIB and the second blitted into a DIB
//   of the screen's depth, the two made into a cursor with CreateIconIndirect at the hot spot clamped to the
//   cursor; answers 3 for no sprite, 7 for an empty one, 1 when a DC or a DIB can't be made, 2 when the cursor
//   can't, else 0; does nothing while the word 0x9bc494 is set) and the close (0x63b8d0).
//
// Quirks kept: the chooser's list loop reads a session's name through a null pointer when the ring has a current
// node but no head (the original faults there; no test takes it); the lobby's join and create paths take its
// window down in a different order from its other exits (the window's session list by its virtual base alone),
// and only the last exit empties the session ring; the cursor's build leaks its DCs and DIBs when the second DC
// fails, and the reserved bytes of its two-colour table are left as the stack had them.
//
// Checks. Nothing in a game reaches these, so each is a UI_HOOK checked by host steps on scratch objects with every
// callee recorded: `host lobby_life V` (lobby.scene) and `host cursor_life V` (jackcursor.scene), in
// jacklobby_life.c. Their stack objects are passed to the recorders by offset from the first one, so both runs
// must build them at the original's offsets in a frame of the original's size.
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "../ui/ui.h"

#define STD __attribute__((stdcall))

enum {
    G_HEAP_LIST = 0x9b3374, G_ENUM_LIST = 0x9be5f0, G_CURSOR_OFF = 0x9bc494, G_PALETTE = 0x9b8174,
    G_CURSOR_X = 0x9be6d4, G_CURSOR_Y = 0x9be6d8, POP_FACTORY = 0x696ecc,
    TEXT_NAME = 0x9bb5e8, TEXT_PLAYER = 0x9bb6e8, TEXT_PASSWORD = 0x9bb7e8,
    VT_HEAP = 0x6693ac, VT_SESS = 0x670ddc, VT_SESS_BUF = 0x670dd4,
    IMP_CREATE_COMPATIBLE_DC = 0x669070, IMP_CREATE_DIB_SECTION = 0x66906c, IMP_SELECT_OBJECT = 0x669060,
    IMP_SET_DIB_COLOR_TABLE = 0x6690b4, IMP_SET_DI_BITS = 0x66903c, IMP_CREATE_DC = 0x669040,
    IMP_GET_DEVICE_CAPS = 0x669080, IMP_DELETE_DC = 0x66905c, IMP_GDI_FLUSH = 0x669084, IMP_BIT_BLT = 0x669054,
    IMP_CREATE_ICON_INDIRECT = 0x6692fc, IMP_DELETE_OBJECT = 0x669058, IMP_DESTROY_CURSOR = 0x669300,
};

static int32_t *i32(uint32_t addr) { return (int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static uint32_t va(uint32_t addr) { return game_va(addr); }
static void *imp(uint32_t slot) { return (void *)(uintptr_t)*i32(slot); }
static int32_t *w(uint8_t *p, int off) { return (int32_t *)(p + off); }
static uint8_t *pw(uint8_t *p, int off) { return (uint8_t *)(uintptr_t) * (uint32_t *)(p + off); }

#define M0(R, addr, self) ((R(UI_THIS *)(void *))game_at(addr))(self)
#define M1(R, addr, self, A, a) ((R(UI_THIS *)(void *, A))game_at(addr))(self, a)
#define M2(R, addr, self, A, a, B, b) ((R(UI_THIS *)(void *, A, B))game_at(addr))(self, a, b)
#define M3(R, addr, self, A, a, B, b, C, c) ((R(UI_THIS *)(void *, A, B, C))game_at(addr))(self, a, b, c)
#define M4(R, addr, self, A, a, B, b, C, c, D, d) ((R(UI_THIS *)(void *, A, B, C, D))game_at(addr))(self, a, b, c, d)

static int32_t crt_abs(int32_t v) { return ((int32_t(UI_CDECL *)(int32_t))game_at(0x644f3a))(v); }

// The ring's inlined seek (a list with its head at +8, the current node at +0xc, the count at +0x10 and the index
// at +0x14; a node's next at +0x10, previous at +0xc): an index past the last leaves the ring as it is and answers
// its current node; otherwise the current node becomes the head and is walked forward |i| times for a negative i
// (unless |i| passes the count, which leaves it at the head) or back i times, and the index is set.
static uint8_t *ring_seek(uint8_t *list, int32_t i) {
    int32_t count = *w(list, 0x10);
    if (i > count - 1) return pw(list, 0xc);
    *w(list, 0xc) = *w(list, 8);
    if (i < 0) {
        if (crt_abs(i) > *w(list, 0x10)) return pw(list, 0xc);
        for (int32_t n = crt_abs(i); n > 0; n--) *w(list, 0xc) = *w(pw(list, 0xc), 0x10);
        *w(list, 0x14) = *w(list, 0x10) + i;
    } else {
        for (int32_t n = i; n > 0; n--) *w(list, 0xc) = *w(pw(list, 0xc), 0xc);
        *w(list, 0x14) = i;
    }
    return pw(list, 0xc);
}

static void pop_delete(uint8_t *pop) { UI_VCALL(void(UI_THIS *)(void *, int), pop, 0, 1); }
static int pop_init(uint8_t *pop, int flags) { return M2(int, 0x6015b0, pop, int, flags, int, 0); }
static int pop_exec(uint8_t *pop) { return M2(int, 0x602600, pop, int, 0, int, 0); }
static void pop_item(uint8_t *pop, const char *t, int id) { M2(void, 0x612a70, pop + 0x21d0, const char *, t, int, id); }
static void pop_edit(uint8_t *pop, const char *label, const char *dflt, int len) {
    M3(void, 0x611f80, pop + 0x22c8, const char *, label, const char *, dflt, int, len);
}

// ---- The service chooser (0x630d70) --------------------------------------------------------------------------------

static int32_t UI_THIS service_choose(uint8_t *net) {
    uint8_t f[0x50] __attribute__((aligned(16)));
    uint8_t *list = f + 0x18;
    *w(f, 0x10) = 0;
    *w(f, 0x14) = (int32_t)(uintptr_t)net;
    *w(f, 0x1c) = (int32_t)va(0x66eb28);
    *w(f, 0x3c) = (int32_t)va(VT_HEAP);
    *w(f, 0x40) = *i32(G_HEAP_LIST);
    *i32(G_HEAP_LIST) = 0;
    *w(f, 0x10) = 1;
    M1(void, 0x401660, list, int, 0);
    *w(f, 0x18) = (int32_t)va(0x66eb20);
    *w(f + 0x1c, *w(pw(f, 0x1c), 4)) = (int32_t)va(0x66eb1c);
    if (!*w(net, 0x6e0)) {
        M0(void, 0x4e3730, f + 0x3c);
        *i32(G_HEAP_LIST) = *w(f, 0x40);
        return 7;
    }
    uint8_t *pop = ((uint8_t * (*)(void))(uintptr_t) * i32(POP_FACTORY))();
    if (!pop) {
        M0(void, 0x4e3730, f + 0x3c);
        *i32(G_HEAP_LIST) = *w(f, 0x40);
        return 4;
    }
    int32_t r = 1;
    if (!*w(net, 0x6e8)) {
        r = 7;
    } else {
        *i32(G_ENUM_LIST) = (int32_t)(uintptr_t)list;
        int e = ((int(STD *)(void *, void *))game_at(0x65020e))((void *)(uintptr_t)va(0x630bf0), NULL);
        *i32(G_ENUM_LIST) = 0;
        if (!e) {
            r = ((int(UI_THIS *)(void *, char *, char *, int, int, int, int))game_at(0x601bf0))(
                pop, text(0x6979fc), text(0x6979ec), -1, 0, 0x42, 0);
            if (!r) {
                ring_seek(list, -1);
                for (int k = 0; k < *w(list, 0x10); k++) {
                    M0(void, 0x402500, list);
                    const char *name = NULL;
                    uint8_t *cur = pw(list, 0xc);
                    if (cur) {
                        if (*w(list, 8)) name = (const char *)pw(pw(cur, 8), 4);
                        else name = *(char *volatile *)(uintptr_t)4;  // the original's null read
                    }
                    pop_item(pop, name, k);
                }
                int32_t chosen = pop_exec(pop);
                if (chosen == -1) {
                    r = 1;
                } else {
                    uint8_t *node = ring_seek(list, chosen);
                    void *service = *w(list, 8) ? pw(node, 8) : NULL;
                    r = M1(int32_t, 0x62e2a0, pw(f, 0x14), void *, service);
                }
            }
        }
    }
    pop_delete(pop);
    M0(void, 0x4e3730, f + 0x3c);
    *i32(G_HEAP_LIST) = *w(f, 0x40);
    return r;
}

// ---- The session lobby (0x631050) ----------------------------------------------------------------------------------

enum { LF = 0x3830 };  // the frame: the ring at 0x14 (its arena at 0x4c), a name at 0x58, digits at 0x70, the window at 0x7c

// The session window's members taken down as most exits do: the window's vtables put back, its close, the session
// list (0x36a8), the three buttons, the ListBox, the arena, the Time and the GraphicWin.
static void window_down(uint8_t *f, int by_heap) {
    uint8_t *win = f + 0x7c;
    *w(win, 0) = (int32_t)va(VT_SESS);
    *w(win, 0x444) = (int32_t)va(VT_SESS_BUF);
    M0(void, 0x63bd10, win);
    if (by_heap) {
        M0(void, 0x4e3350, win + 0x36e0);
        int32_t saved = *w(win, 0x36e4);
        *w(win, 0x36e0) = (int32_t)va(VT_HEAP);
        *i32(G_HEAP_LIST) = saved;
    } else {
        M0(void, 0x4e34b0, win + 0x36a8);
    }
    M0(void, 0x62c010, win + 0x2ba4);
    M0(void, 0x62c010, win + 0x20a4);
    M0(void, 0x62c010, win + 0x15a4);
    M0(void, 0x4080b0, win + 0xa50);
    M0(void, 0x5d45b0, win + 0xa3c);
    M0(void, 0x616200, win + 0xa14);
    M0(void, 0x5d4dd0, win);
}

static int32_t lobby_end(uint8_t *f, int32_t r) {
    window_down(f, 0);
    M0(void, 0x4e3350, f + 0x4c);
    *i32(G_HEAP_LIST) = *w(f, 0x50);
    return r;
}

static int32_t lobby_fail(uint8_t *f, uint8_t *pop) {
    if (pop) pop_delete(pop);
    window_down(f, 0);
    M0(void, 0x4e34b0, f + 0x14);
    return 0;
}

static int32_t lobby_join(uint8_t *f, uint8_t *pop, uint8_t *session) {
    pop_edit(pop, text(0x697b04), NULL, 0x32);
    const char *name = (const char *)pw(session, 8);
    if (name && *name) pop_edit(pop, text(0x697b10), NULL, 0x32);
    pop_exec(pop);
    if (pop) pop_delete(pop);
    uint8_t *net = pw(f, 0x10);
    int32_t r;
    name = (const char *)pw(session, 8);
    if (name && *name) {
        r = M3(int32_t, 0x62e540, net, void *, session, char *, text(TEXT_NAME), char *, text(TEXT_PLAYER));
        window_down(f, 1);
        M0(void, 0x4e3350, f + 0x4c);
        *i32(G_HEAP_LIST) = *w(f, 0x50);
        return r;
    }
    f[0x58] = 0;
    ((char *(UI_CDECL *)(char *, const char *))game_at(0x645470))((char *)f + 0x58, text(TEXT_NAME));
    r = M3(int32_t, 0x62e540, net, void *, session, char *, (char *)f + 0x58, char *, NULL);
    window_down(f, 1);
    uint8_t *list = f + 0x14;
    *w(list, 0) = (int32_t)va(0x66eae8);
    *w(f, 0x54) = (int32_t)(uintptr_t)(f + 0x4c);
    *w(list + 4, *w(pw(list, 4), 4)) = (int32_t)va(0x66eae4);
    M0(void, 0x402970, list);
    *w(f, 0x28) = 0;
    M0(void, 0x401ce0, f + 0x30);
    *i32(G_HEAP_LIST) = *w(f, 0x50);
    return r;
}

static int32_t UI_THIS session_lobby(uint8_t *net) {
    uint8_t f[LF] __attribute__((aligned(16)));
    uint8_t *list = f + 0x14;
    *w(f, 0x54) = 0;
    *w(f, 0x10) = (int32_t)(uintptr_t)net;
    *w(f, 0x18) = (int32_t)va(0x66eaf0);
    *w(f, 0x4c) = (int32_t)va(VT_HEAP);
    *w(f, 0x50) = *i32(G_HEAP_LIST);
    *i32(G_HEAP_LIST) = 0;
    *w(f, 0x54) = 1;
    M1(void, 0x401c80, list, int, 0);
    *w(list, 0) = (int32_t)va(0x66eae8);
    *w(list + 4, *w(pw(list, 4), 4)) = (int32_t)va(0x66eae4);
    M0(void, 0x63bb20, f + 0x7c);
    if (!*w(net, 0x6e0)) return lobby_end(f, 0);
    uint8_t *pop = ((uint8_t * (*)(void))(uintptr_t) * i32(POP_FACTORY))();
    if (!pop) return lobby_end(f, 4);
    int (*atoi_)(const char *) = (int (*)(const char *))game_at(0x645da7);
    char *(*strcpy_)(char *, const char *) = (char *(*)(char *, const char *))game_at(0x645470);
    uint8_t *session;
    int32_t r;
    if (pop_init(pop, 0x10)) goto fail;
    M1(void, 0x601980, pop, char *, text(0x697a04));
    pop_item(pop, text(0x697a1c), 0);
    pop_item(pop, text(0x697a38), 1);
    if (!pop_exec(pop)) goto create;
    // Join: the sessions enumerated, asked again while there are none.
    if (M2(int, 0x62e420, pw(f, 0x10), void *, list, int, 0)) goto fail;
    while (!*w(list, 0x10)) {
        if (pop_init(pop, 0x10)) goto fail;
        M1(void, 0x601980, pop, char *, text(0x697a54));
        pop_item(pop, text(0x697a98), 0);
        pop_item(pop, text(0x697a9c), 1);
        M1(void, 0x6019f0, pop, char *, text(0x697aa0));
        r = pop_exec(pop);
        if (*w(pop, 0x3100) == 1) goto create;
        if (r) {
            ((void(UI_CDECL *)(int))game_at(0x644dff))(2);
            break;
        }
        if (M2(int, 0x62e420, pw(f, 0x10), void *, list, int, 0)) goto fail;
    }
choose:
    // The list of sessions.
    if (pop_init(pop, 0x42)) goto fail;
    ring_seek(list, -1);
    for (int k = 0; k < *w(list, 0x10); k++) {
        M0(void, 0x402500, list);
        const char *name = pw(list, 0xc) ? (const char *)pw(M0(uint8_t *, 0x402530, list), 4) : NULL;
        pop_item(pop, name, k);
    }
    M1(void, 0x6019f0, pop, char *, text(0x697ab0));
    r = pop_exec(pop);
    if (r == -1) goto fail;
    if (*w(pop, 0x3100) == 1) goto create;
    {
        uint8_t *node = ring_seek(list, r);
        session = *w(list, 8) ? pw(node, 8) : NULL;
    }
    goto join;
create:
    if (pop_init(pop, 0x44)) goto fail;
    for (;;) {
        M1(void, 0x601b20, pop, int, 0x190);
        pop_edit(pop, text(0x697ac0), NULL, 0x32);
        char *digits = ((char *(UI_CDECL *)(int, char *, int))game_at(0x64fc88))(0x10, (char *)f + 0x70, 10);
        pop_edit(pop, text(0x697ad0), digits, 2);
        pop_edit(pop, text(0x697ae4), NULL, 0x32);
        *w(pop + 0x221c, *w(pw(pop + 0x21d0, 0), 8)) = 1;
        *text(TEXT_NAME) = 0;
        *text(TEXT_PLAYER) = 0;
        *text(TEXT_PASSWORD) = 0;
        if (pop_exec(pop) == -1) goto choose;
        if (!*text(TEXT_PLAYER) || atoi_(text(TEXT_PLAYER)) <= 0x10) break;
        if (pop_init(pop, 0x44)) goto fail;
    }
    f[0x58] = 0;
    strcpy_((char *)f + 0x58, text(TEXT_NAME));
    if (*text(TEXT_PASSWORD)) {
        int players = atoi_(text(TEXT_PLAYER));
        session = M3(uint8_t *, 0x62eaa0, pw(f, 0x10), char *, (char *)f + 0x58, int, players, char *, text(TEXT_PASSWORD));
    } else {
        int players = atoi_(text(TEXT_PLAYER));
        session = M3(uint8_t *, 0x62eaa0, pw(f, 0x10), char *, (char *)f + 0x58, int, players, char *, NULL);
    }
    if (!session) goto fail;
join:
    if (pop_init(pop, 4)) goto fail;
    return lobby_join(f, pop, session);
fail:
    return lobby_fail(f, pop);
}

// ---- The cursor (0x63b2d0, 0x63b2e0, 0x63b8d0) ---------------------------------------------------------------------

static void *UI_THIS cursor_ctor(int32_t *c) {
    c[0] = 0, c[2] = 0, c[3] = 0, c[1] = 0;
    return c;
}

static void cursor_close_body(int32_t *c) {
    if (c[0]) {
        ((int(STD *)(int32_t))imp(IMP_DESTROY_CURSOR))(c[0]);
        c[0] = 0;
    }
    uint8_t *sprite = (uint8_t *)(uintptr_t)c[1];
    if (sprite) {
        M0(void, 0x5e3820, sprite);
        ((void(UI_CDECL *)(void *))game_at(0x64557f))(sprite);
        c[1] = 0;
    }
    c[2] = 0, c[3] = 0;
}

static void UI_THIS cursor_close(int32_t *c) { cursor_close_body(c); }

static int32_t clamp_hot(int32_t size, int32_t sprite_size, int32_t hot) {
    int32_t at = (size - sprite_size) / 2 + hot;
    int32_t low = size - 1 < at ? size - 1 : at;
    if (low < 0) return 0;
    if (size - 1 < at) return size - 1;
    return at;
}

static int32_t UI_THIS cursor_build(int32_t *c, uint8_t *sprite, int32_t hx, int32_t hy) {
    uint8_t f[0x13a8] __attribute__((aligned(16)));
    uint8_t *color = f + 0x9ec, *mask = f + 0x464;
    *(int32_t **)(f + 0x18) = c;
    M0(void, 0x5d7210, color);
    M0(void, 0x5d7210, mask);
    int32_t r = 0;
    if (!sprite) {
        r = 3;
    } else if (!*w(sprite, 4)) {
        r = 7;
    } else if (!*i32(G_CURSOR_OFF)) {
        r = -1;
    }
    if (r >= 0) {
        M0(void, 0x5d7410, mask);
        M0(void, 0x5d7410, color);
        return r;
    }
    cursor_close_body(c);
    int32_t cx = *i32(G_CURSOR_X), cy = *i32(G_CURSOR_Y);
    M4(void, 0x5d7670, color, int32_t, cx, int32_t, cy, int, 0, int, 0);
    M1(void, 0x5de8f0, color, int32_t, *i32(G_PALETTE));
    M1(void, 0x5dfb50, color, int, 0xff);
    int32_t y0 = (*i32(G_CURSOR_Y) - *w(sprite, 0x1c)) / 2, x0 = (*i32(G_CURSOR_X) - *w(sprite, 0x18)) / 2;
    ((void(UI_THIS *)(void *, void *, int, int32_t, int32_t, int))game_at(0x5e3e50))(sprite, color, sprite[8], x0, y0, 0);
    M4(void, 0x5d7670, mask, int32_t, *i32(G_CURSOR_X), int32_t, *i32(G_CURSOR_Y), int, 0, int, 0);
    M1(void, 0x5de8f0, mask, int32_t, *i32(G_PALETTE));
    M1(void, 0x5dfb50, mask, int, 0);
    y0 = (*i32(G_CURSOR_Y) - *w(sprite, 0x1c)) / 2, x0 = (*i32(G_CURSOR_X) - *w(sprite, 0x18)) / 2;
    ((void(UI_THIS *)(void *, void *, int, int32_t, int32_t))game_at(0x5e4b9a))(sprite, mask, sprite[8], x0, y0);
    // The 1-bit DIB's header and its two colours, black and white (their reserved bytes left as they are).
    uint8_t *bmi = f + 0x3c;
    *w(bmi, 0) = 0x28;
    *w(bmi, 4) = *i32(G_CURSOR_X);
    *w(bmi, 8) = -*i32(G_CURSOR_Y);
    *(uint16_t *)(bmi + 0xc) = 1, *(uint16_t *)(bmi + 0xe) = 1;
    memset(bmi + 0x10, 0, 0x18);
    bmi[0x2a] = bmi[0x29] = bmi[0x28] = 0;
    bmi[0x2e] = bmi[0x2d] = bmi[0x2c] = 0xff;
    typedef void *(STD * dc_fn)(void *);
    typedef void *(STD * dib_fn)(void *, void *, unsigned, void **, void *, unsigned);
    typedef int(STD * del_fn)(void *);
    typedef unsigned(STD * table_fn)(void *, unsigned, unsigned, void *);
    void *dc = ((dc_fn)imp(IMP_CREATE_COMPATIBLE_DC))(NULL);
    if (!dc) {
        M0(void, 0x5d7410, mask);
        M0(void, 0x5d7410, color);
        return 1;
    }
    void *bits1 = ((dib_fn)imp(IMP_CREATE_DIB_SECTION))(dc, bmi, 0, (void **)(f + 0x34), NULL, 0);
    *(void **)(f + 0x1c) = bits1;
    if (!bits1) {
        ((del_fn)imp(IMP_DELETE_DC))(dc);
        M0(void, 0x5d7410, mask);
        M0(void, 0x5d7410, color);
        return 1;
    }
    ((void *(STD *)(void *, void *))imp(IMP_SELECT_OBJECT))(dc, bits1);
    ((table_fn)imp(IMP_SET_DIB_COLOR_TABLE))(dc, 0, 2, f + 0x64);
    void *pixels = M0(void *, 0x5e3373, color);
    ((int(STD *)(void *, void *, unsigned, unsigned, void *, void *, unsigned))imp(IMP_SET_DI_BITS))(
        dc, bits1, 0, (unsigned)*i32(G_CURSOR_Y), pixels, color + 0x7c, 0);
    void *screen = ((void *(STD *)(const char *, const char *, const char *, void *))imp(IMP_CREATE_DC))(
        text(0x698b7c), NULL, NULL, NULL);
    // The screen-depth DIB's header.
    uint8_t *bmi2 = f + 0xf74;
    *w(bmi2, 0) = 0x28;
    *w(bmi2, 4) = *i32(G_CURSOR_X);
    *w(bmi2, 8) = -*i32(G_CURSOR_Y);
    int (STD *caps)(void *, int) = (int(STD *)(void *, int))imp(IMP_GET_DEVICE_CAPS);
    *(uint16_t *)(bmi2 + 0xc) = (uint16_t)caps(screen, 0xe);
    *(uint16_t *)(bmi2 + 0xe) = (uint16_t)caps(screen, 0xc);
    ((del_fn)imp(IMP_DELETE_DC))(screen);
    memset(bmi2 + 0x10, 0, 0x18);
    void *dc2 = ((dc_fn)imp(IMP_CREATE_COMPATIBLE_DC))(NULL);
    if (!dc2) {
        M0(void, 0x5d7410, mask);
        M0(void, 0x5d7410, color);
        return 1;
    }
    void *bits2 = ((dib_fn)imp(IMP_CREATE_DIB_SECTION))(dc2, bmi2, 0, (void **)(f + 0x34), NULL, 0);
    *(void **)(f + 0x14) = bits2;
    if (!bits2) {
        ((del_fn)imp(IMP_DELETE_DC))(dc2);
        M0(void, 0x5d7410, mask);
        M0(void, 0x5d7410, color);
        return 1;
    }
    ((void *(STD *)(void *, void *))imp(IMP_SELECT_OBJECT))(dc2, bits2);
    ((table_fn)imp(IMP_SET_DIB_COLOR_TABLE))(dc2, 0, 0x100, f + 0x508);
    ((table_fn)imp(IMP_SET_DIB_COLOR_TABLE))(dc, 0, 2, f + 0x64);
    ((int(STD *)(void))imp(IMP_GDI_FLUSH))();
    int32_t width = *w(f, 0x4e4), height = -*w(f, 0x4e8);
    *w(f, 0x38) = height;
    *w(f, 0x10) = width;
    void *mask_dc = M0(void *, 0x5e3503, mask);
    ((int(STD *)(void *, int, int, int, int, void *, int, int, unsigned))imp(IMP_BIT_BLT))(
        dc2, 0, 0, *w(f, 0x10), *w(f, 0x38), mask_dc, 0, 0, 0xcc0020);
    ((int(STD *)(void))imp(IMP_GDI_FLUSH))();
    // The cursor: its hot spot clamped to the cursor's size.
    *w(f, 0x20) = 0;
    *w(f, 0x24) = clamp_hot(*i32(G_CURSOR_X), *w(sprite, 0x18), hx);
    *w(f, 0x28) = clamp_hot(*i32(G_CURSOR_Y), *w(sprite, 0x1c), hy);
    *w(f, 0x2c) = *w(f, 0x1c);
    *w(f, 0x30) = *w(f, 0x14);
    int32_t cursor = ((int32_t(STD *)(void *))imp(IMP_CREATE_ICON_INDIRECT))(f + 0x20);
    (*(int32_t **)(f + 0x18))[0] = cursor;
    ((del_fn)imp(IMP_DELETE_OBJECT))(*(void **)(f + 0x14));
    ((del_fn)imp(IMP_DELETE_DC))(dc2);
    ((del_fn)imp(IMP_DELETE_OBJECT))(*(void **)(f + 0x1c));
    ((del_fn)imp(IMP_DELETE_DC))(dc);
    c = *(int32_t **)(f + 0x18);
    if (!c[0]) {
        M0(void, 0x5d7410, mask);
        M0(void, 0x5d7410, color);
        return 2;
    }
    if (!c[1]) {
        void *p = ((void *(UI_CDECL *)(unsigned))game_at(0x64558a))(0x2c);
        *(void **)(f + 0x10) = p;
        c[1] = p ? (int32_t)(uintptr_t)M0(void *, 0x5e37e0, p) : 0;
    }
    if (c[1]) {
        M1(void, 0x5eae4f, sprite, void *, (void *)(uintptr_t)c[1]);
        c[2] = hx;
        c[3] = hy;
    }
    M0(void, 0x5d7410, mask);
    M0(void, 0x5d7410, color);
    return 0;
}

// ---- Hooks ---------------------------------------------------------------------------------------------------------

static const struct hook jacklobby_hooks[] = {
    UI_HOOK(0x630d70, service_choose, 0x6a, 0xff, 0x68, 0x1e, 0x35, 0x66, 0x00),
    UI_HOOK(0x631050, session_lobby, 0x6a, 0xff, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x63b2d0, cursor_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),
    UI_HOOK(0x63b2e0, cursor_build, 0x6a, 0xff, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x63b8d0, cursor_close, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
};

struct hook_module jacklobby_module = {"jacklobby", jacklobby_hooks, UI_HOOK_COUNT(jacklobby_hooks), NULL, NULL, -1};
