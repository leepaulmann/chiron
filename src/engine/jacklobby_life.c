// The host steps for src/engine/jacklobby.c, whose functions nothing in the exe reaches. Each runs them by the game's
// addresses (so the original runs in one snapcheck mode and Chiron's in the other) with every callee replaced for the
// step by a recorder: a jump over its first 5 bytes, or a pointer in an import slot or in the popup factory's word.
// The recorders hash their arguments into the step's hash: pointers into the step's memory and into the function's
// own stack frame as offsets (the frame's base is found from the first stack object handed to a recorder), strings
// and structures by content. The game's words the cases change are saved and put back.
//
// `lobby_life V` (lobby.scene): V 0-7 the service chooser (0x630d70), 8-24 the session lobby (0x631050), one path a
// case; exit (0x644dff, after the lobby's "no sessions" popup is cancelled) jumps back to the step, with the SEH chain
// put back. `cursor_life V` (jackcursor.scene): 0 the cursor's constructor, 1 the build's early answers, 2 the build
// with the Nth DC, DIB, cursor or allocation refused, 3 hot spots on and off the cursor, 4 the close.
// Each case is a slot of the state region `lobby` or `jcursor`, also written to the log.
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "code.h"
#include "game.h"

#define STD __attribute__((stdcall))
#define THIS __attribute__((thiscall))

void scene_live_state(const char *name, const void *p, size_t size);  // scene.c

static uint32_t *w32(uint32_t addr) { return (uint32_t *)game_at(addr); }
static void *fn(uint32_t addr) { return (void *)(uintptr_t)game_va(addr); }

// ---- The step's memory and hash ------------------------------------------------------------------------------------

struct item {  // a session or service: its name at +4 and the lobby's password word at +8
    uint32_t pad0;
    const char *name;
    const char *pass;
    uint32_t pad[5];
};
struct node {  // a ring node: the item at +8, the links at +0xc and +0x10
    uint32_t pad0, key;
    struct item *item;
    struct node *link_c, *link_10;
    uint32_t pad[3];
};
static struct {
    uint8_t net[0x800];
    uint8_t pop[0x3400];
    uint32_t pop_vt[4];
    uint32_t group_vbt[4];
    struct node nodes[8];
    struct item items[8];
    struct item dummy;
    int32_t cursor[4];
    uint8_t sprite[0x40];
    uint8_t sprite_copy[0x40];
    uint8_t bits[0x100];
} M;

static uint32_t h_;
static void note(uint32_t v) { h_ = (h_ ^ v) * 16777619u; }
static uint32_t frame_base, frame_size;
static uint32_t norm(uint32_t v) {
    uint32_t base = (uint32_t)(uintptr_t)&M;
    if (v - base < sizeof M) return 0x0a000000u + (v - base);
    if (frame_base && v - frame_base < frame_size) return 0x0c000000u + (v - frame_base);
    uint32_t image = game_va(0x400000);
    if (v - image < 0x600000u) return 0x00400000u + (v - image);
    if (v >= 0x00a00000u && v < 0xffff0000u) return 0x0b000000u;
    return v;
}
static void notep(const void *p) { note(norm((uint32_t)(uintptr_t)p)); }
static void note_block(const void *p, size_t n) {
    for (size_t i = 0; p && i < n; i++) note(((const uint8_t *)p)[i]);
}
static void note_str(const char *s) {
    note(s != NULL);
    if (s) note_block(s, strlen(s) + 1);
}
static void note_heap(void) { note(norm(*w32(0x9b3374))); }
// The frame's base from the first stack object a recorder is handed, `at` bytes into the frame.
static void frame_from(const void *p, uint32_t at, uint32_t size) {
    if (!frame_base) frame_base = (uint32_t)(uintptr_t)p - at, frame_size = size;
}

struct patch {
    uint32_t addr;
    uint8_t saved[5];
};
static struct patch patches[64];
static int npatch;
static void patch(uint32_t addr, void *to) {
    struct patch *p = &patches[npatch++];
    p->addr = addr;
    memcpy(p->saved, game_at(addr), 5);
    code_put_rel32(game_at(addr), 0xe9, (uint32_t)(uintptr_t)to);
}
struct swap {
    uint32_t slot, saved;
};
static struct swap swaps[24];
static int nswap;
static void swap(uint32_t slot, void *to) {
    struct swap *s = &swaps[nswap++];
    s->slot = slot, s->saved = *w32(slot);
    *w32(slot) = (uint32_t)(uintptr_t)to;
}
static void unpatch_all(void) {
    while (npatch) {
        struct patch *p = &patches[--npatch];
        memcpy(game_at(p->addr), p->saved, 5);
    }
    while (nswap) {
        struct swap *s = &swaps[--nswap];
        *w32(s->slot) = s->saved;
    }
}

static jmp_buf exit_jump;
static void r_exit(int code) {
    note(0xe1e), note((uint32_t)code);
    longjmp(exit_jump, 1);
}

static void log_slots(const char *name, const uint32_t *slots, int n) {
    for (int i = 0; i < n; i++) fprintf(stderr, "chiron: %s slot %d %08x\n", name, i, slots[i]);
}

// ---- `lobby_life` ----------------------------------------------------------------------------------------------------

struct lcase {
    int lobby;                // 0 the chooser, 1 the lobby
    int net6e0, net6e8;       // the network object's words
    int factory_null;
    int init[8];              // the popup inits' answers in turn (then 0)
    int exec[8];              // the popup runs' answers in turn (then -1)
    int flag[8];              // the popup's word 0x3100 after each run
    const char *typed[8][3];  // the name, players and password texts after each run (NULL: left alone)
    int enum_ans[4];          // the enumerations' answers (then the last)
    int enum_count[4];        // the sessions each enumeration lists (then the last)
    int head_null;            // the enumerated ring has a count but no head
    int start_ans;            // the chooser's popup start
    int create_null;
    const char *pass;         // the sessions' password words
};
static const struct lcase *lc;
static int n_init, n_exec, n_enum;

static void ring_fill(uint8_t *list, int count) {
    for (int k = 0; k < 8; k++) {
        M.items[k].name = k & 1 ? "beta" : "alpha";
        M.items[k].pass = lc->pass;
        M.nodes[k].key = 0x100 + (uint32_t)k;
        M.nodes[k].item = &M.items[k];
    }
    int n = count > 0 ? count : 1;
    for (int k = 0; k < n; k++) {
        M.nodes[k].link_10 = &M.nodes[(k + 1) % n];
        M.nodes[k].link_c = &M.nodes[(k + n - 1) % n];
    }
    uint32_t *l = (uint32_t *)list;
    l[2] = lc->head_null || !count ? 0 : (uint32_t)(uintptr_t)&M.nodes[0];
    l[3] = l[2];
    l[4] = (uint32_t)count;
    l[5] = 0;
}
static void note_list(const uint8_t *list) {
    const uint32_t *l = (const uint32_t *)list;
    for (int k = 2; k < 6; k++) note(norm(l[k]));
}

static void THIS r_list_ctor(uint8_t *list, int a) {
    frame_from(list, lc->lobby ? 0x14 : 0x18, lc->lobby ? 0x3830 : 0x50);
    note(0x101), notep(list), note((uint32_t)a), note(norm(*(uint32_t *)(list + 4))), note_heap();
    memset(list + 8, 0, 0x10);
}
static void THIS r_sess_ctor(uint8_t *win) {
    note(0x102), notep(win);
    memset(win, 0x5a, 0x37a8);
    *(uint32_t *)(win + 0x36e4) = 0x36e4;
}
static void THIS r_sess_close(uint8_t *win) {
    note(0x103), notep(win), note(norm(*(uint32_t *)win)), note(norm(*(uint32_t *)(win + 0x444))), note_heap();
}
#define REC0(name, id) \
    static void THIS name(void *s) { note(id), notep(s), note_heap(); }
REC0(r_list_dtor, 0x104)
REC0(r_vbase_dtor, 0x105)
REC0(r_btn_dtor, 0x106)
REC0(r_lb_dtor, 0x107)
REC0(r_arena_dtor, 0x108)
REC0(r_time_dtor, 0x109)
REC0(r_gw_dtor, 0x10a)
REC0(r_remove_all, 0x10b)
REC0(r_members_dtor, 0x10c)
REC0(r_arena3730, 0x10d)
static void THIS r_next(uint8_t *list) {
    note(0x10e), notep(list), note_list(list);
    struct node *cur = *(struct node **)(list + 0xc);
    *(struct node **)(list + 0xc) = cur ? cur->link_10 : *(struct node **)(list + 8);
}
static struct item *THIS r_current(uint8_t *list) {
    note(0x10f), notep(list), note_list(list);
    struct node *cur = *(struct node **)(list + 0xc);
    return cur ? cur->item : &M.dummy;
}
static void *r_factory(void) {
    note(0x110);
    return lc->factory_null ? NULL : M.pop;
}
static int THIS r_pop_init(void *s, int flags, int b) {
    note(0x111), notep(s), note((uint32_t)flags), note((uint32_t)b);
    int k = n_init++;
    return k < 8 ? lc->init[k] : 0;
}
static void THIS r_pop_text(void *s, const char *t) { note(0x112), notep(s), notep(t), note_str(t); }
static void THIS r_pop_button(void *s, const char *t) { note(0x113), notep(s), notep(t), note_str(t); }
static void THIS r_pop_width(void *s, int n) { note(0x114), notep(s), note((uint32_t)n); }
static void THIS r_pop_item(void *s, const char *t, int id) { note(0x115), notep(s), notep(t), note_str(t), note((uint32_t)id); }
static void THIS r_pop_edit(void *s, const char *label, const char *dflt, int len) {
    note(0x116), notep(s), notep(label), note_str(label), notep(dflt), note_str(dflt), note((uint32_t)len);
}
static int THIS r_pop_exec(uint8_t *s, int a, int b) {
    note(0x117), notep(s), note((uint32_t)a), note((uint32_t)b);
    note_block(game_at(0x9bb5e8), 4), note_block(game_at(0x9bb6e8), 4), note_block(game_at(0x9bb7e8), 4);
    note(*(uint32_t *)(M.pop + 0x221c + M.group_vbt[2]));
    int k = n_exec++;
    if (k < 8) {
        *(int32_t *)(M.pop + 0x3100) = lc->flag[k];
        static const uint32_t texts[3] = {0x9bb5e8, 0x9bb6e8, 0x9bb7e8};
        for (int j = 0; j < 3; j++)
            if (lc->typed[k][j]) strcpy(game_at(texts[j]), lc->typed[k][j]);
        return lc->exec[k];
    }
    *(int32_t *)(M.pop + 0x3100) = 0;
    return -1;
}
static int THIS r_pop_start(void *s, const char *f, const char *l, int a, int b, int c, int d) {
    note(0x118), notep(s), note_str(f), note_str(l), note((uint32_t)a), note((uint32_t)b), note((uint32_t)c), note((uint32_t)d);
    return lc->start_ans;
}
static void THIS r_pop_delete(void *s, int flags) { note(0x119), notep(s), note((uint32_t)flags); }
static int THIS r_enum(void *net, uint8_t *list, int a) {
    note(0x11a), notep(net), notep(list), note((uint32_t)a), note_list(list);
    int k = n_enum < 4 ? n_enum : 3;
    n_enum++;
    ring_fill(list, lc->enum_count[k]);
    return lc->enum_ans[k];
}
static void *THIS r_create(void *net, const char *name, int players, const char *password) {
    note(0x11b), notep(net), notep(name), note_str(name), note((uint32_t)players), notep(password), note_str(password);
    return lc->create_null ? NULL : &M.items[5];
}
static int THIS r_join(void *net, void *session, const char *a, const char *b) {
    note(0x11c), notep(net), notep(session), notep(a), note_str(a), notep(b), note_str(b);
    return 0x77;
}
static int THIS r_service_open(void *net, void *service) {
    note(0x11d), notep(net), notep(service);
    return 0x55;
}
static int STD r_dp_enum(void *cb, void *ctx) {
    note(0x11e), note(cb == fn(0x630bf0)), notep(ctx);
    uint8_t *list = (uint8_t *)(uintptr_t)*w32(0x9be5f0);
    notep(list);
    int k = n_enum < 4 ? n_enum : 3;
    n_enum++;
    if (list) ring_fill(list, lc->enum_count[k]);
    return lc->enum_ans[k];
}

#define L(...) {__VA_ARGS__}
static const struct lcase lcases[] = {
    // The chooser.
    {.lobby = 0, .net6e0 = 0, .net6e8 = 1},                                                   // 0: no object
    {.lobby = 0, .net6e0 = 1, .net6e8 = 1, .factory_null = 1},                                // 1: no popup
    {.lobby = 0, .net6e0 = 1, .net6e8 = 0},                                                   // 2: no DirectPlay
    {.lobby = 0, .net6e0 = 1, .net6e8 = 1, .enum_ans = L(5, 5, 5, 5)},                        // 3: enumeration fails
    {.lobby = 0, .net6e0 = 1, .net6e8 = 1, .enum_count = L(2, 2, 2, 2), .start_ans = 9},      // 4: start fails
    {.lobby = 0, .net6e0 = 1, .net6e8 = 1, .enum_count = L(3, 3, 3, 3), .exec = L(-1)},       // 5: cancelled
    {.lobby = 0, .net6e0 = 1, .net6e8 = 1, .enum_count = L(4, 4, 4, 4), .exec = L(2)},        // 6: the third
    {.lobby = 0, .net6e0 = 1, .net6e8 = 1, .enum_count = L(3, 3, 3, 3), .exec = L(-2)},       // 7: from the end
    // The lobby.
    {.lobby = 1, .net6e0 = 0},                                                                // 8: no object
    {.lobby = 1, .net6e0 = 1, .factory_null = 1},                                             // 9: no popup
    {.lobby = 1, .net6e0 = 1, .init = L(1)},                                                  // 10: init fails
    {.lobby = 1, .net6e0 = 1, .exec = L(1), .enum_ans = L(3, 3, 3, 3)},                       // 11: enumeration fails
    {.lobby = 1, .net6e0 = 1, .exec = L(1, 1, 0), .enum_count = L(3, 3, 3, 3), .pass = "pw"}, // 12: join, password
    {.lobby = 1, .net6e0 = 1, .exec = L(1, 2, 0), .enum_count = L(3, 3, 3, 3), .pass = ""},   // 13: join, none
    {.lobby = 1, .net6e0 = 1, .exec = L(1, 0, -1), .enum_count = L(0, 2, 2, 2)},              // 14: none, then two
    {.lobby = 1, .net6e0 = 1, .exec = L(1, 1, -1, -1), .flag = L(0, 1), .enum_count = L(0, 0, 0, 0)},  // 15: none: create, cancelled
    {.lobby = 1, .net6e0 = 1, .exec = L(1, 1), .enum_count = L(0, 0, 0, 0)},                  // 16: none: exit
    {.lobby = 1, .net6e0 = 1, .exec = L(0, 0, 0, 0), .pass = "x",                             // 17: create, too many
     .typed = L(L(0), L("game", "20", ""), L("game", "4", "secret"))},
    {.lobby = 1, .net6e0 = 1, .exec = L(0, -1, -1)},                                          // 18: create cancelled
    {.lobby = 1, .net6e0 = 1, .exec = L(0, 0), .create_null = 1, .typed = L(L(0), L("g", "3", ""))},  // 19: refused
    {.lobby = 1, .net6e0 = 1, .exec = L(0, 0), .init = L(0, 0, 1), .typed = L(L(0), L("g", "", ""))},  // 20: no join popup
    {.lobby = 1, .net6e0 = 1, .exec = L(1, 0), .flag = L(0, 1), .init = L(0, 0, 1), .enum_count = L(2, 2, 2, 2)},  // 21
    {.lobby = 1, .net6e0 = 1, .exec = L(1, 7, 0), .enum_count = L(3, 3, 3, 3), .pass = ""},   // 22: past the last
    {.lobby = 1, .net6e0 = 1, .exec = L(1, -3, 0), .enum_count = L(3, 3, 3, 3), .pass = "p"}, // 23: from the end
    {.lobby = 1, .net6e0 = 1, .exec = L(0, 0, 0), .init = L(0, 0, 1), .typed = L(L(0), L("g", "17", "")),  // 24
     .enum_count = L(1, 1, 1, 1)},
};
enum { NLC = sizeof lcases / sizeof *lcases };
static uint32_t lobby_state[32];

static void lobby_case(const struct lcase *c) {
    lc = c;
    n_init = n_exec = n_enum = 0;
    frame_base = 0;
    memset(&M, 0, sizeof M);
    *(int32_t *)(M.net + 0x6e0) = c->net6e0;
    *(int32_t *)(M.net + 0x6e8) = c->net6e8;
    M.pop_vt[0] = (uint32_t)(uintptr_t)r_pop_delete;
    *(uint32_t *)M.pop = (uint32_t)(uintptr_t)M.pop_vt;
    M.group_vbt[2] = 0x40;
    *(uint32_t *)(M.pop + 0x21d0) = (uint32_t)(uintptr_t)M.group_vbt;
    M.dummy.name = "dummy";
    memset(game_at(0x9bb5e8), 0, 0x300);
    strcpy(game_at(0x9bb5e8), "old name"), strcpy(game_at(0x9bb6e8), "old me");
    *w32(0x9b3374) = 0x4321;
    patch(0x401c80, r_list_ctor), patch(0x401660, r_list_ctor), patch(0x63bb20, r_sess_ctor);
    patch(0x63bd10, r_sess_close), patch(0x4e34b0, r_list_dtor), patch(0x4e3350, r_vbase_dtor);
    patch(0x62c010, r_btn_dtor), patch(0x4080b0, r_lb_dtor), patch(0x5d45b0, r_arena_dtor);
    patch(0x616200, r_time_dtor), patch(0x5d4dd0, r_gw_dtor), patch(0x402970, r_remove_all);
    patch(0x401ce0, r_members_dtor), patch(0x4e3730, r_arena3730), patch(0x402500, r_next);
    patch(0x402530, r_current), patch(0x6015b0, r_pop_init), patch(0x601980, r_pop_text);
    patch(0x6019f0, r_pop_button), patch(0x601b20, r_pop_width), patch(0x612a70, r_pop_item);
    patch(0x611f80, r_pop_edit), patch(0x602600, r_pop_exec), patch(0x601bf0, r_pop_start);
    patch(0x62e420, r_enum), patch(0x62eaa0, r_create), patch(0x62e540, r_join);
    patch(0x62e2a0, r_service_open), patch(0x644dff, r_exit);
    swap(0x696ecc, (void *)r_factory), swap(0x669028, (void *)r_dp_enum);
    void *seh;
    __asm__ volatile("movl %%fs:0, %0" : "=r"(seh));
    if (!setjmp(exit_jump)) {
        int32_t r = c->lobby ? ((int32_t(THIS *)(void *))fn(0x631050))(M.net)
                             : ((int32_t(THIS *)(void *))fn(0x630d70))(M.net);
        note(0xa45), note((uint32_t)r);
    }
    __asm__ volatile("movl %0, %%fs:0" : : "r"(seh) : "memory");
    unpatch_all();
    note_heap(), note(*w32(0x9be5f0));
    note_block(game_at(0x9bb5e8), 0x20), note_block(game_at(0x9bb6e8), 0x20), note_block(game_at(0x9bb7e8), 0x20);
}

int scene_lobby_life(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (v < 0 || v >= NLC) return -1;
    static uint8_t saved_text[0x300];
    uint32_t saved_heap = *w32(0x9b3374), saved_list = *w32(0x9be5f0);
    memcpy(saved_text, game_at(0x9bb5e8), sizeof saved_text);
    h_ = 2166136261u, npatch = nswap = 0;
    lobby_case(&lcases[v]);
    *w32(0x9b3374) = saved_heap, *w32(0x9be5f0) = saved_list;
    memcpy(game_at(0x9bb5e8), saved_text, sizeof saved_text);
    lobby_state[v] = h_;
    log_slots("lobby", lobby_state, NLC);
    scene_live_state("lobby", lobby_state, sizeof lobby_state);
    return 0;
}

// ---- `cursor_life` ---------------------------------------------------------------------------------------------------

static int fcalls, fail_at;
static int fallible(void) { return ++fcalls != fail_at; }
static int caps_bits;

static void THIS r_buf_ctor(uint8_t *b) {
    frame_from(b, 0x9ec, 0x13a8);
    note(0x201), notep(b);
    memset(b, 0x3c, 0x588);
}
static void THIS r_buf_dtor(uint8_t *b) { note(0x202), notep(b); }
static void THIS r_buf_init(uint8_t *b, int w, int h, int c, int d) {
    note(0x203), notep(b), note((uint32_t)w), note((uint32_t)h), note((uint32_t)c), note((uint32_t)d);
    *(int32_t *)(b + 0x80) = w, *(int32_t *)(b + 0x84) = h;
}
static void THIS r_buf_palette(uint8_t *b, uint32_t pal) { note(0x204), notep(b), note(norm(pal)); }
static void THIS r_buf_fill(uint8_t *b, int color) { note(0x205), notep(b), note((uint32_t)color); }
static void THIS r_draw_mono(void *s, void *b, int key, int x, int y, int z) {
    note(0x206), notep(s), notep(b), note((uint32_t)key), note((uint32_t)x), note((uint32_t)y), note((uint32_t)z);
}
static void THIS r_draw(void *s, void *b, int key, int x, int y) {
    note(0x207), notep(s), notep(b), note((uint32_t)key), note((uint32_t)x), note((uint32_t)y);
}
static void *THIS r_buf_bits(void *b) { return note(0x208), notep(b), M.bits; }
static void *THIS r_buf_dc(void *b) { return note(0x209), notep(b), (void *)0x3503; }
static void THIS r_sprite_close(void *s) { note(0x20a), notep(s); }
static void r_delete(void *p) { note(0x20b), notep(p); }
static void *r_new(unsigned n) {
    note(0x20c), note(n);
    return fallible() ? M.sprite_copy : NULL;
}
static void *THIS r_sprite_ctor(void *s) { return note(0x20d), notep(s), s; }
static void THIS r_sprite_copy(void *s, void *to) { note(0x20e), notep(s), notep(to); }

static void note_rgb(const uint8_t *e, unsigned n) {
    for (unsigned k = 0; k < n; k++) note_block(e + 4 * k, 3);
}
static void *STD r_compat_dc(void *dc) {
    note(0x301), note((uint32_t)(uintptr_t)dc);
    return fallible() ? (void *)(uintptr_t)(0xdc00 + fcalls) : NULL;
}
static void *STD r_dib(void *dc, const uint8_t *bmi, unsigned usage, void **bits, void *sec, unsigned off) {
    note(0x302), note((uint32_t)(uintptr_t)dc), notep(bmi), note_block(bmi, 0x28);
    if (*(const uint16_t *)(bmi + 0xe) == 1) note_rgb(bmi + 0x28, 2);
    note(usage), notep(bits), notep(sec), note(off);
    *bits = M.bits;
    return fallible() ? (void *)(uintptr_t)(0xb000 + fcalls) : NULL;
}
static void *STD r_select(void *dc, void *obj) {
    note(0x303), note((uint32_t)(uintptr_t)dc), note((uint32_t)(uintptr_t)obj);
    return (void *)0x5e1;
}
static unsigned STD r_table(void *dc, unsigned start, unsigned n, const uint8_t *e) {
    note(0x304), note((uint32_t)(uintptr_t)dc), note(start), note(n), notep(e), note_rgb(e, n);
    return n;
}
static int STD r_set_bits(void *dc, void *bmp, unsigned start, unsigned lines, void *bits, void *bmi, unsigned use) {
    note(0x305), note((uint32_t)(uintptr_t)dc), note((uint32_t)(uintptr_t)bmp), note(start), note(lines), notep(bits);
    notep(bmi), note(use);
    return (int)lines;
}
static void *STD r_create_dc(const char *a, const char *b, const char *c, void *d) {
    note(0x306), note_str(a), note_str(b), note_str(c), notep(d);
    return (void *)0xdcd;
}
static int STD r_caps(void *dc, int which) {
    note(0x307), note((uint32_t)(uintptr_t)dc), note((uint32_t)which);
    return which == 0xc ? caps_bits : 1;
}
static int STD r_delete_dc(void *dc) { return note(0x308), note((uint32_t)(uintptr_t)dc), 1; }
static int STD r_delete_object(void *o) { return note(0x309), note((uint32_t)(uintptr_t)o), 1; }
static int STD r_flush(void) { return note(0x30a), 1; }
static int STD r_blt(void *dc, int x, int y, int w, int h, void *src, int sx, int sy, unsigned rop) {
    note(0x30b), note((uint32_t)(uintptr_t)dc), note((uint32_t)x), note((uint32_t)y), note((uint32_t)w);
    note((uint32_t)h), note((uint32_t)(uintptr_t)src), note((uint32_t)sx), note((uint32_t)sy), note(rop);
    return 1;
}
static int32_t STD r_icon(const int32_t *info) {
    note(0x30c), notep(info);
    for (int k = 0; k < 5; k++) note((uint32_t)info[k]);
    return fallible() ? 0xc0 + fcalls : 0;
}
static int STD r_destroy_cursor(int32_t h) { return note(0x30d), note((uint32_t)h), 1; }

static void cursor_patches(void) {
    patch(0x5d7210, r_buf_ctor), patch(0x5d7410, r_buf_dtor), patch(0x5d7670, r_buf_init);
    patch(0x5de8f0, r_buf_palette), patch(0x5dfb50, r_buf_fill), patch(0x5e3e50, r_draw_mono);
    patch(0x5e4b9a, r_draw), patch(0x5e3373, r_buf_bits), patch(0x5e3503, r_buf_dc);
    patch(0x5e3820, r_sprite_close), patch(0x64557f, r_delete), patch(0x64558a, r_new);
    patch(0x5e37e0, r_sprite_ctor), patch(0x5eae4f, r_sprite_copy);
    swap(0x669070, (void *)r_compat_dc), swap(0x66906c, (void *)r_dib), swap(0x669060, (void *)r_select);
    swap(0x6690b4, (void *)r_table), swap(0x66903c, (void *)r_set_bits), swap(0x669040, (void *)r_create_dc);
    swap(0x669080, (void *)r_caps), swap(0x66905c, (void *)r_delete_dc), swap(0x669084, (void *)r_flush);
    swap(0x669054, (void *)r_blt), swap(0x6692fc, (void *)r_icon), swap(0x669058, (void *)r_delete_object);
    swap(0x669300, (void *)r_destroy_cursor);
}

static void note_cursor(void) {
    for (int k = 0; k < 4; k++) note(norm((uint32_t)M.cursor[k]));
}
static void build(int32_t hx, int32_t hy) {
    frame_base = 0, fcalls = 0;
    int32_t r = ((int32_t(THIS *)(void *, void *, int32_t, int32_t))fn(0x63b2e0))(M.cursor, M.sprite, hx, hy);
    note(0xb1d), note((uint32_t)r), note_cursor();
}
static void sprite_setup(int w, int h, int key) {
    memset(M.sprite, 0, sizeof M.sprite);
    *(int32_t *)(M.sprite + 4) = 1;
    M.sprite[8] = (uint8_t)key;
    *(int32_t *)(M.sprite + 0x18) = w, *(int32_t *)(M.sprite + 0x1c) = h;
}

static uint32_t cursor_state[16];
int scene_cursor_life(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (v < 0 || v > 4) return -1;
    static const uint32_t kept[] = {0x9be6d4, 0x9be6d8, 0x9bc494, 0x9b8174};
    uint32_t saved[4];
    for (int k = 0; k < 4; k++) saved[k] = *w32(kept[k]);
    h_ = 2166136261u, npatch = nswap = 0;
    memset(&M, 0, sizeof M);
    for (int k = 0; k < (int)sizeof M.bits; k++) M.bits[k] = (uint8_t)(k * 7);
    *w32(0x9be6d4) = 32, *w32(0x9be6d8) = 32, *w32(0x9bc494) = 0, *w32(0x9b8174) = 0x8174;
    caps_bits = 16, fail_at = 0;
    cursor_patches();
    if (v == 0) {
        for (int k = 0; k < 4; k++) M.cursor[k] = 0xabab + k;
        notep(((void *(THIS *)(void *))fn(0x63b2d0))(M.cursor));
        note_cursor();
    } else if (v == 4) {
        typedef void(THIS * close_fn)(void *);
        M.cursor[0] = 0, M.cursor[1] = 0, M.cursor[2] = 3, M.cursor[3] = 4;
        ((close_fn)fn(0x63b8d0))(M.cursor);
        note_cursor();
        M.cursor[0] = 0x777, M.cursor[1] = (int32_t)(uintptr_t)M.sprite_copy, M.cursor[2] = 5, M.cursor[3] = 6;
        ((close_fn)fn(0x63b8d0))(M.cursor);
        note_cursor();
        M.cursor[0] = 0, M.cursor[1] = (int32_t)(uintptr_t)M.sprite_copy;
        ((close_fn)fn(0x63b8d0))(M.cursor);
        note_cursor();
    } else if (v == 1) {
        typedef int32_t(THIS * build_fn)(void *, void *, int32_t, int32_t);
        build_fn bf = fn(0x63b2e0);
        frame_base = 0;
        note((uint32_t)bf(M.cursor, NULL, 1, 2)), note_cursor();
        sprite_setup(16, 16, 3);
        *(int32_t *)(M.sprite + 4) = 0;
        frame_base = 0;
        note((uint32_t)bf(M.cursor, M.sprite, 1, 2)), note_cursor();
        sprite_setup(16, 16, 3);
        *w32(0x9bc494) = 1;
        M.cursor[0] = 0x55;
        frame_base = 0;
        note((uint32_t)bf(M.cursor, M.sprite, 1, 2)), note_cursor();
    } else if (v == 2) {
        // Each of the six refusals in turn (the two DCs and DIBs, the cursor, the sprite's copy), with an old cursor
        // to close first.
        for (int k = 1; k <= 6; k++) {
            sprite_setup(20, 12, 0x11 + k);
            M.cursor[0] = 0x900 + k, M.cursor[1] = k & 1 ? (int32_t)(uintptr_t)M.sprite_copy : 0;
            fail_at = k;
            build(3, 4);
        }
    } else if (v == 3) {
        // Hot spots on and off the cursor, odd and larger sprites, a cursor of another size and depth.
        static const int32_t spots[][4] = {{0, 0, 16, 16}, {-20, -3, 16, 16}, {40, 100, 16, 16}, {7, -9, 31, 9},
                                           {-1, 31, 33, 40}, {16, 16, 0, 0}, {-17, 17, 1, 63}};
        for (int k = 0; k < 7; k++) {
            sprite_setup(spots[k][2], spots[k][3], k);
            M.cursor[0] = 0, M.cursor[1] = k & 1 ? (int32_t)(uintptr_t)M.sprite_copy : 0;
            build(spots[k][0], spots[k][1]);
        }
        *w32(0x9be6d4) = 48, *w32(0x9be6d8) = 24, caps_bits = 32;
        sprite_setup(9, 7, 0xfe);
        M.cursor[0] = 0, M.cursor[1] = 0;
        build(30, -30);
    }
    unpatch_all();
    for (int k = 0; k < 4; k++) *w32(kept[k]) = saved[k];
    cursor_state[v] = h_;
    log_slots("jcursor", cursor_state, 5);
    scene_live_state("jcursor", cursor_state, sizeof cursor_state);
    return 0;
}
