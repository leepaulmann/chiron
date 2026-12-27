// The host step for src/engine/jacksess.c, whose functions no game path reaches: `sess_life V` (jacksess.scene) runs
// them by the game's addresses on static scratch objects (so the original runs in one snapcheck mode and Chiron's in
// the other), with the callees that would touch Windows, the network or the heap replaced for the step by jumps to
// recorders, and puts what they did in a state region `sess`, one slot a variant, also written to the log. Each
// recorder hashes its arguments: pointers into the step's own memory as offsets, strings and rectangles by content.
// The objects are hashed whole after each call, heap pointers as one token. The game's words the variants change are
// saved and put back.
//
// V: 0 the constructor with its members' constructors recorded; 1 a real construction, close and destruction; 2 the
// close over lists of sessions; 3 the two scales; 4 the init; 5 the run, the timer and the refresh-if-active; 6 the
// buttons and the empty slot; 7 the create; 8 the join; 9 the refresh; 10 the draw; 11 the list's draw; 12 the frame
// and the row picture; 13 the destructors; 14 the metrics, the sine table and the lookups; 15 the logo's load and
// close; 16 the two buttons' inits; 17 the voice receiver's destructors.
#include <stdarg.h>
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

// ---- The step's memory ---------------------------------------------------------------------------------------------

struct node {
    void *vbptr;
    int32_t key;
    void *item;
    struct node *next, *prev;
    uint32_t pad;
    void **del_vt;  // the virtual base, at vbtable[1] = 0x18
};
struct item {
    void *vbptr;
    const char *name;
    uint32_t pad[4];
    void **del_vt;
};
struct ring {  // what the ListBox's chosen-row call answers
    uint32_t pad0[8];
    int32_t sel;  // 0x20
    uint32_t pad1[4];
    struct node *head, *cur;  // 0x34, 0x38
    int32_t count, index;     // 0x3c, 0x40
};
static struct {
    uint8_t obj[0x3800];
    uint8_t net[0x800];
    uint8_t pop[0x3400];
    uint8_t picture[0x40];
    uint8_t btn[0xb40];
    uint8_t voice[0x100];
    uint8_t buf[0x600];
    struct node nodes[8];
    struct item items[8];
    struct ring ring;
    void *wvt[0x200 / 4];  // the window's
    void *bvt[0x200 / 4];  // the buttons'
    void *lvt[4];          // the session list's
    void *winvt[4];        // the ListBox's Win part's
    void *popvt[4];
    void *delvt[4];
    int32_t lb_vbt[4], dvbt[4];
    char names[8][8];
} M;

static uint32_t h_;
static void note(uint32_t v) { h_ = (h_ ^ v) * 16777619u; }
static uint32_t norm(uint32_t v) {
    uint32_t base = (uint32_t)(uintptr_t)&M;
    if (v - base < sizeof M) return 0x0a000000u + (v - base);
    uint32_t image = game_va(0x400000);
    if (v - image < 0x600000u) return 0x00400000u + (v - image);
    if (v >= 0x00a00000u && v < 0xffff0000u) return 0x0b000000u;
    return v;
}
static void notep(const void *p) { note(norm((uint32_t)(uintptr_t)p)); }
static void note_block(const void *p, size_t n) {
    for (size_t i = 0; p && i < n; i++) note(((const uint8_t *)p)[i]);
}
static void note_words(const void *p, size_t n) {
    for (size_t i = 0; i + 4 <= n; i += 4) {
        uint32_t v;
        memcpy(&v, (const uint8_t *)p + i, 4);
        note(norm(v));
    }
}
static void note_str(const char *s) {
    note(s != NULL);
    if (s) note_block(s, strlen(s) + 1);
}
static void note_obj(void) {
    note_words(M.obj, 0x37a8);
    note(norm(*w32(0x9b3374)));
}

// A game function replaced for the step by a jump to a recorder, and put back.
struct patch {
    uint32_t addr;
    uint8_t saved[5];
};
static struct patch patches[48];
static int npatch;
static void patch(uint32_t addr, void *to) {
    struct patch *p = &patches[npatch++];
    p->addr = addr;
    memcpy(p->saved, game_at(addr), 5);
    code_put_rel32(game_at(addr), 0xe9, (uint32_t)(uintptr_t)to);
}
static void unpatch_all(void) {
    while (npatch) {
        struct patch *p = &patches[--npatch];
        memcpy(game_at(p->addr), p->saved, 5);
    }
}

// ---- Recorders -----------------------------------------------------------------------------------------------------

static int script[16], script_n;  // answers in turn, then `dflt`
static int dflt;
static int answer(void) {
    int k = script_n++;
    return k < 16 ? script[k] : dflt;
}
static void scripted(int d, int n, ...) {
    va_list ap;
    va_start(ap, n);
    dflt = d, script_n = 0;
    for (int k = 0; k < 16; k++) script[k] = d;
    for (int k = 0; k < n; k++) script[k] = va_arg(ap, int);
    va_end(ap);
}

#define REC0(name, id) \
    static void THIS name(void *s) { note(id), notep(s); }
REC0(r_gw_ctor, 0x101)
REC0(r_time_ctor, 0x102)
REC0(r_arena_ctor, 0x103)
REC0(r_btn_ctor, 0x104)
REC0(r_time_close, 0x105)
REC0(r_lb_close, 0x106)
REC0(r_gw_close, 0x107)
REC0(r_set_modal_pre, 0x108)
REC0(r_lb_dtor, 0x10a)
REC0(r_sb_dtor, 0x10b)
REC0(r_gw_dtor, 0x10c)
REC0(r_arena_dtor, 0x10d)
REC0(r_time_dtor, 0x10e)
REC0(r_remove_all, 0x10f)
REC0(r_btn_dtor, 0x110)
REC0(r_refresh, 0x111)
REC0(r_btn_vt_close, 0x112)
REC0(r_btn_vt_draw, 0x113)
REC0(r_end_modal, 0x114)
REC0(r_hide, 0x115)
static void THIS r_lb_ctor(void *s, int a) {
    note(0x116), notep(s), note((uint32_t)a);
    *(void **)s = M.lb_vbt;
}
static void THIS r_sess_close(void *s) { note(0x117), notep(s); }
static void THIS r_modal(void *s, int a, int b, int c) { note(0x118), notep(s), note(a), note(b), note(c); }
static void THIS r_win_show(void *s, int a) { note(0x119), notep(s), note((uint32_t)a); }
static void THIS r_pop_delete(void *s, int a) { note(0x11a), notep(s), note((uint32_t)a); }
static void THIS r_item_delete(void *s, int a) { note(0x11b), notep(s), note((uint32_t)a); }
static int remove_drops;  // at this removal the list loses one of its count
static int removes;
static void THIS r_list_remove(void *list, void *it) {
    note(0x11c), notep(list), notep(it);
    note_words(list, 0x18);
    if (++removes == remove_drops) ((uint32_t *)list)[4]--;
}
static int THIS r_gw_init(void *s, int a, int b, int c, int d, void *e, int f, int g, int h, int i) {
    note(0x201), notep(s), note(a), note(b), note(c), note(d), notep(e), note(f), note(norm((uint32_t)g)), note(h),
        note(i);
    return answer();
}
static void THIS r_picture(void *s, void *pic, int a, int b, int c) {
    note(0x202), notep(s), notep(pic), note(a), note(b), note(c);
}
static int THIS r_button(void *s, const char *label, int id, int x, int y, int w, int h, void *parent, int flags) {
    note(0x203), notep(s), note((uint32_t)(uintptr_t)label), note(id), note(x), note(y), note(w), note(h),
        notep(parent), note(flags);
    return answer();
}
static int THIS r_dialog_rect(void *s, const int *rect, int a) {
    note(0x204), notep(s), notep(rect), note_block(rect, 16), note(a);
    return answer();
}
static void THIS r_color1(void *s, int a, int b, int c, int d) { note(0x205), notep(s), note(a), note(b), note(c), note(d); }
static void THIS r_color2(void *s, int a, int b, int c, int d) { note(0x206), notep(s), note(a), note(b), note(c), note(d); }
static void THIS r_font(void *s, void *f, int a, int b) { note(0x207), notep(s), notep(f), note(a), note(b); }
static int THIS r_timer_start(void *s, void *cb, void *arg, int ms, int mode) {
    note(0x208), notep(s), note(cb == fn(0x63c4e0)), notep(arg), note(ms), note(mode);
    return answer();
}
static void r_says(int n, const char *s, int a, int b) { note(0x209), note(n), note_str(s), note(a), note(b); }
static int r_popup5(const char *label, const char *file, int a, int b, int c) {
    note(0x20a), note_str(label), note_str(file), note(a), note(b), note(c);
    return answer();
}
static int fill_at_warn;  // a warning fills the next missing name
static void r_popup2(const char *label, const char *file, int a) {
    note(0x20b), note_str(label), note_str(file), note(a);
    if (fill_at_warn) {
        if (!*(char *)game_at(0x9bb5e8)) strcpy(game_at(0x9bb5e8), "game");
        else if (!*(char *)game_at(0x9bb6e8)) strcpy(game_at(0x9bb6e8), "me");
    }
}
static int factory_fails;
static void *r_factory(void) {
    note(0x20c);
    return factory_fails ? NULL : M.pop;
}
static void THIS r_pop_start(void *s, const char *f, const char *l, int a, int b, int c, int d) {
    note(0x20d), notep(s), note_str(f), note_str(l), note(a), note(b), note(c), note(d);
}
static void THIS r_pop_item(void *s, const char *t, int id) { note(0x20e), notep(s), note_str(t), note(id); }
static int pop_answer;
static int THIS r_pop_exec(void *s, int a, int b) {
    note(0x20f), notep(s), note(a), note(b);
    return pop_answer;
}
static void *net_session;
static int net_join_answer, net_enum_answer;
static void *THIS r_net_create(void *s, const char *name, int n, const char *password) {
    note(0x210), notep(s), note_str(name), note(n), note_str(password);
    return net_session;
}
static int THIS r_net_join(void *s, void *session, const char *player, int a) {
    note(0x211), notep(s), notep(session), note_str(player), note(a);
    return net_join_answer;
}
// The enumeration fills the list with the first `enum_count` sessions of the step's ring.
static int enum_count, enum_head_null;
static void ring_link(int count) {
    for (int k = 0; k < count; k++) {
        M.nodes[k].next = &M.nodes[(k + 1) % count];
        M.nodes[k].prev = &M.nodes[(k + count - 1) % count];
    }
}
static int THIS r_net_enum(void *s, void *list, int a) {
    note(0x212), notep(s), notep(list), note(a), note_words(list, 0x18);
    uint32_t *l = list;
    // The list's clearing took the nodes' sessions; give them back.
    for (int k = 0; k < 8; k++) M.nodes[k].item = &M.items[k];
    if (enum_count >= 0) {
        ring_link(enum_count ? enum_count : 1);
        l[2] = enum_head_null ? 0 : (uint32_t)(uintptr_t)M.nodes;
        l[4] = (uint32_t)enum_count;
    }
    return net_enum_answer;
}
static void THIS r_lb_item(void *s, const char *name, void *data) { note(0x213), notep(s), note_str(name), notep(data); }
static int THIS r_lb_attach(void *s, void *parent, int x, int y, int flags) {
    note(0x214), notep(s), notep(parent), note(x), note(y), note(flags);
    return answer();
}
static int THIS r_lb_update(void *s) {
    note(0x215), notep(s);
    return answer();
}
static void THIS r_fill(void *s, const int *r, int color) { note(0x216), notep(s), note_block(r, 16), note(color); }
static void THIS r_box(void *s, const int *r, int a, int b) { note(0x217), notep(s), note_block(r, 16), note(a), note(b); }
static void THIS r_change(void *s, const int *r, int a, int b) {
    note(0x218), notep(s), note_block(r, 16), note(a), note(b);
}
static void THIS r_ink(void *s, int a, int b, int c, int d) { note(0x219), notep(s), note(a), note(b), note(c), note(d); }
static void THIS r_write(void *s, const char *str, const int *r, int len) {
    note(0x21a), notep(s), note_str(str), note_block(r, 16), note(len);
}
static int ring_null;
static void *THIS r_chosen(void *s) {
    note(0x21b), notep(s);
    return ring_null ? NULL : &M.ring;
}
static void THIS r_sprite(void *s, void *buf, int key, int x, int y) {
    note(0x21c), note(s == game_at(0x9beae8)), notep(buf), note(key), note(x), note(y);
}
static int create_answer;
static int THIS r_create(void *s) {
    note(0x21d), notep(s);
    return create_answer;
}
static int r_sine_word;
static int STD r_metric(int which) {
    note(0x21e), note((uint32_t)which);
    return 1000 + which * 3 + r_sine_word;
}
static int pcx_answer;
static int THIS r_load_pcx(void *s, const char *name, int a, int b, int c) {
    note(0x21f), note(s != NULL), note_str(name), note(a), note(b), note(c);
    return pcx_answer;
}
static int THIS r_blank(void *s, int w, int h, int key) {
    note(0x220), note(s == game_at(0x9beae8)), note(w), note(h), note(key);
    return 0x61;
}
static int THIS r_extract(void *s, void *pcx, int a, int b, int c, int d, int e, int f) {
    note(0x221), note(s == game_at(0x9beae8)), note(pcx != NULL), note(a), note(b), note(c), note(d), note(e), note(f);
    return 0x62;
}
static int THIS r_sprite_close(void *s) {
    note(0x222), note(s == game_at(0x9beae8));
    return 0x63;
}
static int THIS r_reset(void *s) {
    note(0x223), notep(s);
    return 0x64;
}
static void r_delete(void *p) { note(0x224), notep(p); }
static void r_free(void *p) { note(0x225), notep(p); }
static void *THIS r_voice_dtor(void *s) {
    note(0x226), notep(s);
    return M.voice + 0x10;
}

// ---- Objects -------------------------------------------------------------------------------------------------------

static void statics_init(void) {
    memset(&M, 0, sizeof M);
    M.wvt[2] = (void *)r_hide, M.wvt[0xe4 / 4] = (void *)r_modal, M.wvt[0xe8 / 4] = (void *)r_end_modal;
    M.bvt[0x168 / 4] = (void *)r_btn_vt_close, M.bvt[0xf8 / 4] = (void *)r_btn_vt_draw;
    M.lvt[1] = (void *)r_list_remove;
    M.winvt[1] = (void *)r_win_show;
    M.popvt[0] = (void *)r_pop_delete;
    M.delvt[0] = (void *)r_item_delete;
    M.lb_vbt[1] = 0x48, M.lb_vbt[2] = 0xa60;
    M.dvbt[1] = 0x18;
    for (int k = 0; k < 8; k++) {
        snprintf(M.names[k], sizeof M.names[k], "s%d", k);
        M.nodes[k].vbptr = M.dvbt, M.nodes[k].item = &M.items[k], M.nodes[k].key = k;
        M.nodes[k].del_vt = M.delvt;
        M.items[k].vbptr = M.dvbt, M.items[k].name = k == 2 ? NULL : M.names[k];
        M.items[k].del_vt = M.delvt;
    }
    *(void **)M.pop = M.popvt;
}

static void put(uint32_t off, uint32_t v) { memcpy(M.obj + off, &v, 4); }
static void putp(uint32_t off, const void *p) { put(off, (uint32_t)(uintptr_t)p); }

// The dialog as a test finds it: a known pattern, recorder vtables, and the fields a function reads set.
static void object_fill(void) {
    statics_init();
    memset(M.obj, 0xab, sizeof M.obj);
    putp(0, M.wvt);
    putp(0x15a4, M.bvt), putp(0x20a4, M.bvt), putp(0x2ba4, M.bvt);
    putp(0xa50, M.lb_vbt), putp(0xa50 + 0x48, M.winvt);
    putp(0x36a4, M.net);
    put(0x970, 0x1111), put(0x21f4, 300), put(0x3068, 7), put(0x306c, -40), put(0x3714, 0x21), put(0x3718, 7);
    put(0x36a8, (uint32_t)(uintptr_t)M.lvt);
    put(0x36ac, game_va(0x66eaf0));
    put(0x36b0, 0), put(0x36b4, 0), put(0x36b8, 0), put(0x36bc, 0);
    put(0x377c, 3), put(0x3798, 640), put(0x379c, 480), put(0x37a0, 4);
}
static void list_set(int count) {
    ring_link(count > 0 ? count : 1);
    putp(0x36b0, M.nodes), putp(0x36b4, &M.nodes[1]);
    put(0x36b8, (uint32_t)count), put(0x36bc, 99);
}

#define CALL_T(R, addr, ...) ((R(THIS *)(__VA_ARGS__))fn(addr))

static uint32_t sess_state[32];
static void log_slots(void) {
    for (int i = 0; i < 18; i++) fprintf(stderr, "chiron: sess slot %d %08x\n", i, sess_state[i]);
}

// ---- The variants --------------------------------------------------------------------------------------------------

static void v_ctor(void) {
    patch(0x5d4cf0, r_gw_ctor), patch(0x6161d0, r_time_ctor), patch(0x5d4560, r_arena_ctor);
    patch(0x609db0, r_lb_ctor), patch(0x62bf20, r_btn_ctor);
    for (int k = 0; k < 2; k++) {
        statics_init();
        memset(M.obj, k ? 0x5c : 0xab, sizeof M.obj);
        *w32(0x9b3374) = 0x12345 + k;
        notep(CALL_T(void *, 0x63bb20, void *)(M.obj));
        note_obj();
    }
}

static void v_real(void) {
    for (int k = 0; k < 2; k++) {
        statics_init();
        memset(M.obj, 0xab, sizeof M.obj);
        *w32(0x9b3374) = 0;
        notep(CALL_T(void *, 0x63bb20, void *)(M.obj));
        note_obj();
        if (k) put(0x3798, 800), put(0x379c, 600), note(CALL_T(int, 0x63beb0, void *, int)(M.obj, 10));
        CALL_T(void, 0x63bd10, void *)(M.obj);
        note_obj();
        CALL_T(void, 0x633010, void *)(M.obj);
        note_obj();
    }
}

static void v_close(void) {
    patch(0x616780, r_time_close), patch(0x609f20, r_lb_close), patch(0x5d4e40, r_gw_close);
    static const int counts[] = {0, 1, 3, 4, 4, -1, 0};
    for (int k = 0; k < 7; k++) {
        object_fill();
        if (k < 6) list_set(counts[k]);  // the last keeps no head
        if (k == 6) put(0x36b8, 5), put(0x36bc, 3);
        removes = 0, remove_drops = k == 4 ? 2 : 0;
        CALL_T(void, 0x63bd10, void *)(M.obj);
        note_obj();
        for (int i = 0; i < 8; i++) note(M.nodes[i].item != NULL);
    }
}

static void v_scale(void) {
    static const int32_t sizes[] = {0, 1, 599, 600, 440, 640, 800, 1024, -640, 100000, 0x7fffffff, (int32_t)0x80000000};
    static const int32_t vals[] = {0, 1, 7, 10, 200, 439, 600, 601, -1, -600, 100000, 0x10000001};
    object_fill();
    for (int i = 0; i < 12; i++)
        for (int j = 0; j < 12; j++) {
            put(0x3798, (uint32_t)sizes[i]), put(0x379c, (uint32_t)sizes[(i + 3) % 12]);
            note((uint32_t)CALL_T(int, 0x63beb0, void *, int)(M.obj, vals[j]));
            note((uint32_t)CALL_T(int, 0x63bee0, void *, int)(M.obj, vals[j]));
        }
}

typedef int(THIS *init_fn)(void *, void *, void *, void *, int, int, int);
static void v_init(void) {
    patch(0x5d4ef0, r_gw_init), patch(0x5ed5c0, r_set_modal_pre), patch(0x5dac70, r_picture);
    patch(0x607210, r_button), patch(0x609f20, r_lb_close), patch(0x609470, r_dialog_rect);
    patch(0x609c90, r_color1), patch(0x609cc0, r_color2), patch(0x609c60, r_font);
    init_fn init = fn(0x63bf10);
    *w32(0x9b8d80) = 0x1001, *w32(0x9b8d84) = 0x1002, *w32(0x9b8dd0) = 0x1003, *w32(0x9beb00) = 0x77;
    static const struct {
        int w, h, players, ph, bw3068, b306c, top21f4;
    } cases[] = {
        {640, 480, 4, 37, 7, -40, 300}, {800, 600, 7, 50, 13, -60, 420}, {1024, 768, 2, 33, 1, 5, 500},
        {599, 439, 1, 2, 0, 0, 100}, {-640, -480, 3, -9, -5, 9, -30},
    };
    for (int k = 0; k < 5; k++) {
        object_fill();
        put(0x3068, (uint32_t)cases[k].bw3068), put(0x306c, (uint32_t)cases[k].b306c);
        put(0x21f4, (uint32_t)cases[k].top21f4);
        *(int *)(M.picture + 8) = 1, *(int *)(M.picture + 0x10) = cases[k].ph;
        scripted(0, 0);
        note((uint32_t)init(M.obj, M.net, (void *)(uintptr_t)0x2222, M.picture, cases[k].w, cases[k].h, cases[k].players));
        note_obj();
    }
    // The refusals, and each call failing in turn.
    object_fill();
    *(int *)(M.picture + 8) = 1, *(int *)(M.picture + 0x10) = 40;
    scripted(0, 0);
    note((uint32_t)init(M.obj, M.net, NULL, M.picture, 640, 480, 0));
    note((uint32_t)init(M.obj, NULL, NULL, M.picture, 640, 480, 2));
    note((uint32_t)init(M.obj, M.net, NULL, NULL, 640, 480, 2));
    *(int *)(M.picture + 8) = 0;
    note((uint32_t)init(M.obj, M.net, NULL, M.picture, 640, 480, 2));
    note_obj();
    *(int *)(M.picture + 8) = 1;
    for (int k = 0; k < 5; k++) {
        object_fill();
        *(int *)(M.picture + 8) = 1, *(int *)(M.picture + 0x10) = 40;
        scripted(0, 0);
        script[k] = 40 + k;
        note((uint32_t)init(M.obj, M.net, NULL, M.picture, 640, 480, 3));
        note_obj();
    }
}

static void v_run(void) {
    patch(0x616350, r_timer_start), patch(0x63c7c0, r_refresh);
    for (int k = 0; k < 2; k++) {
        object_fill();
        *(int *)(M.net + 0x760) = 0x4321 + k;
        scripted(k ? 9 : 0, 0);
        note((uint32_t)CALL_T(int, 0x63c340, void *)(M.obj));
        note_obj();
    }
    for (int k = 0; k < 3; k++) {
        object_fill();
        *w32(0x9b7ae0) = k == 1 ? (uint32_t)(uintptr_t)M.obj : k == 2 ? 0 : 0x1234;
        CALL_T(void, 0x63c390, void *)(M.obj);
        note(1);
        ((void (*)(void *))fn(0x63c4e0))(M.obj);
        note(2);
        ((void (*)(void *))fn(0x63c4e0))(NULL);
        note(3);
    }
}

static void names_set(const char *name, const char *player, const char *password) {
    strcpy(game_at(0x9bb5e8), name), strcpy(game_at(0x9bb6e8), player), strcpy(game_at(0x9bb7e8), password);
}

// A ListBox whose chosen row is `sel`, over a list of `count` sessions.
static void choose(int sel, int count, int head) {
    object_fill();
    list_set(count);
    if (!head) put(0x36b0, 0), putp(0x36b4, &M.nodes[0]);
    put(0xa50 + 0xa60 + 0xec, (uint32_t)sel);
}
static const int sels[] = {0, 1, 2, 3, 5, -1, -2, -3, -4, -10};

static void v_buttons(void) {
    patch(0x627200, r_popup5), patch(0x62e540, r_net_join), patch(0x63c510, r_create);
    for (int k = 0; k < 10; k++)
        for (int r = 0; r < 2; r++) {
            choose(sels[k], 3, 1);
            scripted(0, 0);
            net_join_answer = r ? 5 : 0;
            CALL_T(void, 0x63c3a0, void *, int)(M.obj, -1);
            note_obj();
        }
    choose(-1, 0, 0), scripted(0, 0), net_join_answer = 1;
    CALL_T(void, 0x63c3a0, void *, int)(M.obj, -1);
    choose(1, 3, 1), scripted(-1, 0);
    CALL_T(void, 0x63c3a0, void *, int)(M.obj, -1);
    note_obj();
    static const int ids[] = {-2, 0, 0, 1, 7, -3};
    for (int k = 0; k < 6; k++) {
        object_fill();
        create_answer = k == 2;
        CALL_T(void, 0x63c3a0, void *, int)(M.obj, ids[k]);
        note_obj();
        CALL_T(void, 0x63c500, void *, int)(M.obj, ids[k]);
        note_obj();
    }
}

static void v_create(void) {
    patch(0x625ec0, r_says), patch(0x627200, r_popup5), patch(0x627160, r_popup2), patch(0x601bf0, r_pop_start);
    patch(0x612a70, r_pop_item), patch(0x602600, r_pop_exec), patch(0x62eaa0, r_net_create);
    patch(0x62e540, r_net_join);
    *w32(0x696ecc) = (uint32_t)(uintptr_t)r_factory;
    static const struct {
        const char *name, *player, *password;
        int players, popups[3], fill, fails, choice, session, join;
    } cases[] = {
        {"g", "p", "", 4, {-1, 0, 0}, 0, 0, 3, 1, 0},       // cancelled at once
        {"g", "p", "", 4, {0, 0, 0}, 0, 0, 3, 1, 0},        // created and joined
        {"g", "p", "pw", 7, {0, 0, 0}, 0, 0, 2, 1, 1},      // a password warning, the join refused
        {"g", "p", "", 1, {0, 0, 0}, 0, 0, 2, 0, 0},        // one player, no session made
        {"g", "p", "", 2, {0, 0, -1}, 0, 0, -1, 1, 0},      // the players popup cancelled, then the first
        {"", "", "", 3, {0, 0, 0}, 1, 0, 2, 1, 0},          // both names missing, then filled by the warnings
        {"", "p", "", 3, {0, -1, 0}, 0, 0, 2, 1, 0},        // no name, then cancelled
        {"g", "", "", 3, {0, -1, 0}, 0, 0, 2, 1, 0},        // no player name, then cancelled
        {"g", "p", "", 3, {0, 0, 0}, 0, 1, 2, 1, 0},        // no popup
    };
    for (int k = 0; k < 9; k++) {
        object_fill();
        put(0x37a0, (uint32_t)cases[k].players);
        names_set(cases[k].name, cases[k].player, cases[k].password);
        scripted(-1, 3, cases[k].popups[0], cases[k].popups[1], cases[k].popups[2]);
        fill_at_warn = cases[k].fill, factory_fails = cases[k].fails, pop_answer = cases[k].choice;
        net_session = cases[k].session ? M.items : NULL, net_join_answer = cases[k].join;
        note((uint32_t)CALL_T(int, 0x63c510, void *)(M.obj));
        note_obj();
    }
}

static void v_join(void) {
    patch(0x627200, r_popup5), patch(0x62e540, r_net_join);
    for (int k = 0; k < 10; k++)
        for (int r = 0; r < 2; r++) {
            choose(sels[k], 3, 1);
            scripted(0, 0);
            net_join_answer = r ? 5 : 0;
            note((uint32_t)CALL_T(int, 0x63c6d0, void *)(M.obj));
            note_obj();
        }
    choose(0, 0, 0), scripted(0, 0), net_join_answer = 2;
    note((uint32_t)CALL_T(int, 0x63c6d0, void *)(M.obj));
    choose(1, 3, 1), scripted(-1, 0);
    note((uint32_t)CALL_T(int, 0x63c6d0, void *)(M.obj));
    note_obj();
}

static void v_refresh(void) {
    patch(0x62e420, r_net_enum), patch(0x402970, r_remove_all), patch(0x60c920, r_lb_item);
    patch(0x60a670, r_lb_attach), patch(0x60c9b0, r_lb_update);
    static const struct {
        int before, count, enum_answer, hwnd, attach;
    } cases[] = {
        {0, 3, 7, 0, 0}, {3, 0, 0, 0, 1}, {2, 0, 0, 1, 0}, {0, 1, 0, 0, 0}, {4, 3, 0, 1, 1},
        {1, 5, 0, 0, 1}, {3, 4, 0, 1, 0},
    };
    for (int k = 0; k < 7; k++) {
        object_fill();
        if (cases[k].before) list_set(cases[k].before);
        put(0xa50 + 0xa60 + 0x24, 0x31), put(0xa50 + 0xa60 + 0x28, 0x32);
        removes = 0, remove_drops = 0;
        enum_count = cases[k].count, net_enum_answer = cases[k].enum_answer, enum_head_null = 0;
        *w32(0x9b7b28) = cases[k].hwnd ? 0x4d570000 : 0;
        scripted(cases[k].attach, 0);
        CALL_T(void, 0x63c7c0, void *)(M.obj);
        note_obj();
        for (int i = 0; i < 8; i++) note(M.nodes[i].item != NULL);
    }
}

static void draw_setup(void) {
    object_fill();
    put(0x371c, 3), put(0x3720, 4), put(0x3724, 200), put(0x3728, 150), put(0x372c, 0xff);
    put(0x3730, 0x41), put(0x3734, 0x42), put(0x3738, 2);
    static const int32_t rows[] = {11, 22, 333, 444}, header[] = {5, 6, 70, 80}, title[] = {1, 2, 90, 30};
    memcpy(M.obj + 0x374c, rows, 16), memcpy(M.obj + 0x375c, header, 16), memcpy(M.obj + 0x36f8, title, 16);
    put(0x376c, 19), put(0x3770, 7), put(0x3774, 0xf7), put(0x3778, 0xf6), put(0x377c, 3), put(0x3784, 0xf8);
    put(0x3788, 1), put(0x378c, -1), put(0x3790, 2), put(0x3794, 3), put(0x37a0, 4);
}
static void ring_setup(int count, int head, int sel) {
    ring_link(count > 0 ? count : 1);
    memset(&M.ring, 0, sizeof M.ring);
    M.ring.sel = sel;
    M.ring.head = head ? M.nodes : NULL, M.ring.cur = head ? &M.nodes[0] : NULL;
    M.ring.count = count, M.ring.index = 77;
}
static void note_ring(void) { note_words(&M.ring, sizeof M.ring); }
static void draw_patches(void) {
    patch(0x5d5350, r_fill), patch(0x5e3203, r_box), patch(0x5de730, r_change), patch(0x5dacb0, r_ink);
    patch(0x5dcf40, r_write), patch(0x609a50, r_chosen);
}

static void v_draw(void) {
    draw_patches();
    for (int k = 0; k < 3; k++) {
        draw_setup();
        ring_setup(k + 1, 1, k);
        ring_null = k == 2;
        CALL_T(void, 0x63c9d0, void *)(M.obj);
        note_obj(), note_ring();
    }
}

static void v_draw_list(void) {
    draw_patches();
    static const struct {
        int players, lines, count, head, sel, null;
    } cases[] = {
        {4, 3, 3, 1, 1, 0}, {0, 3, 5, 1, 2, 0}, {3, 0, 4, 1, 0, 0}, {2, -2, 1, 1, 0, 0}, {3, 1, 0, 0, 0, 0},
        {5, 2, 3, 1, -1, 0}, {2, 2, 3, 1, 1, 1}, {1, 3, 7, 1, 3, 0},
    };
    for (int k = 0; k < 8; k++) {
        draw_setup();
        put(0x37a0, (uint32_t)cases[k].players), put(0x377c, (uint32_t)cases[k].lines);
        ring_setup(cases[k].count, cases[k].head, cases[k].sel);
        ring_null = cases[k].null;
        CALL_T(void, 0x63caa0, void *)(M.obj);
        note_obj(), note_ring();
    }
}

static void v_frame(void) {
    draw_patches();
    patch(0x5e4b9a, r_sprite);
    for (int k = 0; k < 4; k++) {
        draw_setup();
        put(0x3738, (uint32_t)(k == 3 ? -1 : k));
        CALL_T(void, 0x63cd50, void *)(M.obj);
        note_obj();
    }
    *w32(0x9beb04) = 17, *w32(0x9beaf0) = 0x12345609;
    typedef void (*logo_fn)(void *, void *, int, int, int, int);
    logo_fn logo = fn(0x63cdc0);
    static const int hs[] = {0, 17, 18, 40, 16, -5, 100};
    for (int k = 0; k < 7; k++) {
        *(int *)(M.picture + 8) = 1;
        logo(M.obj, M.picture, 9, 100 + k, 200, hs[k]);
        note(1);
    }
    logo(NULL, M.picture, 9, 5, 6, 30);
    note(2);
    logo(M.obj, NULL, 9, 5, 6, 30);
    *(int *)(M.picture + 8) = 0;
    logo(M.obj, M.picture, 9, 5, 6, 30);
}

static void v_dtors(void) {
    patch(0x63bd10, r_sess_close), patch(0x402970, r_remove_all), patch(0x62c010, r_btn_dtor);
    patch(0x609ec0, r_lb_dtor), patch(0x608e10, r_sb_dtor), patch(0x5d4dd0, r_gw_dtor);
    patch(0x5d45b0, r_arena_dtor), patch(0x616200, r_time_dtor), patch(0x64557f, r_delete);
    for (int k = 0; k < 5; k++) {
        object_fill();
        put(0x36e4, 0x5151 + k), put(0x36bc, 9);
        *w32(0x9b3374) = 0x999;
        if (k == 0) CALL_T(void, 0x633010, void *)(M.obj);
        else if (k < 3) notep(CALL_T(void *, 0x633160, void *, int)(M.obj, k == 1 ? 0 : 1));
        else notep(CALL_T(void *, 0x633740, void *, int)(M.obj + 0x444, k == 3 ? 3 : 2));
        note_obj();
    }
}

static void v_math(void) {
    static uint32_t saved[0x414 / 4];
    memcpy(saved, game_at(0x9be6d4), sizeof saved);
    uint32_t old = *w32(0x669334);
    *w32(0x669334) = (uint32_t)(uintptr_t)r_metric;
    r_sine_word = 0;
    note((uint32_t)((int (*)(void))fn(0x63b910))());
    note(*w32(0x9be6d4)), note(*w32(0x9be6d8));
    r_sine_word = 7;
    note((uint32_t)((int (*)(void))fn(0x63b910))());
    note(*w32(0x9be6d4)), note(*w32(0x9be6d8));
    *w32(0x669334) = old;
    memset(game_at(0x9be6dc), 0xab, 0x400);
    *w32(0x9beadc) = 0x10007;
    note((uint32_t)((int (*)(void))fn(0x63b940))());
    note_block(game_at(0x9be6dc), 0x404);
    typedef int (*sine_fn)(uint32_t, int);
    sine_fn sine = fn(0x63b9b0), cosine = fn(0x63bac0);
    static const uint32_t angles[] = {0, 1, 0x3fffff, 0x400000, 0x12345678, 0x1fffffff, 0x3fbfffff, 0x3fffffff,
                                      0x40000000, 0x40000001, 0x7fffffff, 0x80000000, 0x9abcdef0, 0xc0000000,
                                      0xe02d82d7, 0xffc00001, 0xffffffff};
    static const int32_t mags[] = {0, 1, 100, 0x7fff, 0xfffe, 0xffff, 0x10000, 0x123456, 0xfffffe, 0xffffff,
                                   0x1000000, 0x7fffffff, -1, -100, -0xffff, -0x1000000, (int32_t)0x80000000};
    for (int i = 0; i < 17; i++)
        for (int j = 0; j < 17; j++) {
            note((uint32_t)sine(angles[i], mags[j]));
            note((uint32_t)cosine(angles[i], mags[j]));
        }
    for (uint32_t k = 0; k < 4000; k++) {
        uint32_t a = k * 0x9e3779b9u;
        note((uint32_t)sine(a, (int32_t)(k * 37u) - 70000));
        note((uint32_t)cosine(a, (int32_t)(k * 2654435761u)));
    }
    memcpy(game_at(0x9be6d4), saved, sizeof saved);
}

static void note_sprite(void) {
    const struct game_sprite *s = game_at(0x9beae8);
    note_words(s, sizeof *s);
    if (s->data && s->stride > 0 && s->height > 0 && s->stride * s->height < 0x100000)
        note_block(s->data, (size_t)(s->stride * s->height));
}

static void v_logo(void) {
    static struct game_sprite saved;
    memcpy(&saved, game_at(0x9beae8), sizeof saved);
    CALL_T(void *, 0x5e37e0, void *)(game_at(0x9beae8));
    note((uint32_t)((int (*)(void))fn(0x63ce20))());
    note_sprite();
    note((uint32_t)((int (*)(void))fn(0x63cef0))());
    note_sprite();
    // Recorded: the load of the picture refused and taken, and the close.
    patch(0x5d7de0, r_load_pcx), patch(0x5eaf3f, r_blank), patch(0x5e39a0, r_extract), patch(0x5e3820, r_sprite_close);
    for (int k = 0; k < 2; k++) {
        pcx_answer = k;
        note((uint32_t)((int (*)(void))fn(0x63ce20))());
    }
    note((uint32_t)((int (*)(void))fn(0x63cef0))());
    unpatch_all();
    memcpy(game_at(0x9beae8), &saved, sizeof saved);
}

static void v_buttons_init(void) {
    static uint32_t saved[18];
    memcpy(saved, game_at(0x9bc118), sizeof saved);
    for (int k = 0; k < 18; k++) w32(0x9bc118)[k] = 0x3000 + k;
    patch(0x6070c0, r_reset);
    statics_init();
    memset(M.btn, 0xab, sizeof M.btn);
    note((uint32_t)CALL_T(int, 0x62c030, void *)(M.btn));
    note_words(M.btn, sizeof M.btn);
    memset(M.btn, 0xab, sizeof M.btn);
    note((uint32_t)CALL_T(int, 0x625330, void *)(M.btn));
    note_words(M.btn, sizeof M.btn);
    unpatch_all();
    // For real, on a push button.
    memset(M.btn, 0, sizeof M.btn);
    CALL_T(void *, 0x62bf20, void *)(M.btn);
    CALL_T(int, 0x62c030, void *)(M.btn);
    note_words(M.btn, 0xb00);
    CALL_T(int, 0x625330, void *)(M.btn);
    note_words(M.btn, 0xb00);
    CALL_T(void, 0x62c010, void *)(M.btn);
    memcpy(game_at(0x9bc118), saved, sizeof saved);
}

static void v_voice(void) {
    patch(0x4c8a50, r_voice_dtor), patch(0x644ef2, r_free);
    static const struct {
        int flags, saved;
    } cases[] = {{0, 0}, {1, 0}, {1, 0x6161}, {0, 0x6161}, {2, 0}, {3, 0}};
    for (int how = 0; how < 2; how++)
        for (int k = 0; k < 6; k++) {
            statics_init();
            memset(M.voice, 0xab, sizeof M.voice);
            *(int *)(M.voice + 0x5c) = cases[k].saved;
            *w32(0x9b3374) = 0x999;
            void *r = how ? CALL_T(void *, 0x633730, void *, int)(M.voice + 0x58, cases[k].flags)
                          : CALL_T(void *, 0x6336d0, void *, int)(M.voice, cases[k].flags);
            notep(r);
            note_words(M.voice, sizeof M.voice);
            note(*w32(0x9b3374));
        }
    statics_init();
    notep(CALL_T(void *, 0x633720, void *)(M.voice));
}

int scene_sess_life(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    static void (*const variants[])(void) = {v_ctor,   v_real,   v_close, v_scale,  v_init,         v_run,
                                             v_buttons, v_create, v_join,  v_refresh, v_draw,       v_draw_list,
                                             v_frame,   v_dtors,  v_math,  v_logo,   v_buttons_init, v_voice};
    if (v < 0 || v >= (int)(sizeof variants / sizeof *variants)) return -1;
    static const struct {
        uint32_t addr, size;
    } kept[] = {{0x9b3374, 4}, {0x9b7ae0, 4}, {0x9b7b28, 4}, {0x9b8d80, 8}, {0x9b8dd0, 4}, {0x9beae8, 0x2c},
                {0x9bb5e8, 0x300}, {0x696ecc, 4}};
    static uint8_t saved[0x400];
    size_t at = 0;
    for (unsigned k = 0; k < sizeof kept / sizeof *kept; k++) {
        memcpy(saved + at, game_at(kept[k].addr), kept[k].size);
        at += kept[k].size;
    }
    h_ = 2166136261u, npatch = 0, fill_at_warn = 0, factory_fails = 0;
    scripted(0, 0);
    variants[v]();
    unpatch_all();
    at = 0;
    for (unsigned k = 0; k < sizeof kept / sizeof *kept; k++) {
        memcpy(game_at(kept[k].addr), saved + at, kept[k].size);
        at += kept[k].size;
    }
    sess_state[v] = h_;
    log_slots();
    scene_live_state("sess", sess_state, sizeof sess_state);
    return 0;
}
