// Small functions of 0x400000-0x47ffff that no screen module hooks, checked against recorders: module `uirec`.
//
// What is here: the screens' slot stubs (a bare `ret n`, `xor eax, eax; ret n`, a field read or a flag set), the
// thunks a class's virtual table holds for a part reached through a virtual base or a fixed offset (`sub ecx, k; jmp
// X`, `sub ecx, [ecx-4]; jmp X`), the one-line forwards of the screens' handlers, the functions nothing in the
// executable calls (each listed with its case below), and some written in the screens' own files that no scene's plant
// showed (their bodies stay there; they are hooked and checked here, as uilife.c does for the destructors).
//
// The check (a sweep, chained from uilife's): every hooked function is run twice on scratch memory, the original
// through its trampoline and ours, with every function it calls replaced for the moment by a recorder. A recorder is a
// jump written over the callee's first five bytes (or a pointer put in an import slot) for the length of the two runs;
// it writes down which callee was reached, `this` and the stack arguments, pops what the callee pops and answers a
// value the case gives. A virtual call reaches a recorder through a stand-in virtual table that the scratch object
// points to. The two runs are compared on: the answer, the bytes the function popped, the calls in order with their
// arguments, the scratch object after the run, and the game's globals the case names (put back after each run). A word
// that points into the scratch object is compared by its offset in it, and a pointer into the caller's stack (a
// rectangle on the frame) by the 16 bytes it points to. The functions run only on the sweep's thread, with the clock
// and the message pump untouched; a callee is replaced only while the two runs last, so nothing else can reach a
// recorder.
//
// The game's own calls of these functions run ours in shadow mode as in normal mode (no shadow entries: what they do is
// a jump on, a constant, or a call the recorders see, and the sweep is the check).
//
// Some functions of other modules have cases here as well (their hooks stay in their own modules: ur_modules lists
// them). For those, the callees the recorder must see are called by their game addresses (a direct call into Chiron's
// code bypasses the recorder). A case's setup runs before each of the two runs, after the named globals are put back, so
// it may poke globals it lists; it must give both runs the same values (a static counter in a setup makes the runs
// differ: use the turn word 0x9a64d4 to vary a case between sweeps).
//
// WinMain (0x45f950) is winmain.c's, checked by the start-up probe (src/engine/startprobe.c, winmain*.scene). The code
// that tools/coverage.py finds only by the padding in front of it (padding_starts: functions nothing calls and no table
// points to, bare `ret`/`ret n` stubs, jump thunks, two atexit handlers and BattleWin's timer callbacks and destructor) has
// its cases here too. Everything else of 0x400000-0x47ffff is hooked (here or in a screen's module) or listed in
// tools/coverage.py's NOT_STARTS.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/code.h"
#include "../engine/game.h"
#include "../engine/hooks.h"
#include "ui.h"

#define UR_THIS __attribute__((thiscall))
#define UR_STD __attribute__((stdcall))
#define UR_CDECL __attribute__((cdecl))
#define U32(p, off) (*(uint32_t *)((uint8_t *)(p) + (off)))
#define U8(p, off) (*(uint8_t *)((uint8_t *)(p) + (off)))

extern struct hook_module uirec_module;

// ---- The recorders --------------------------------------------------------------------------------------------------
//
// Recorder ids: 0..0x3f the case's callees (by their place in its list), 0x40 + i slot i*4 of the stand-in virtual
// table. Each id has a 10-byte entry `push id; jmp uirec_rec_common`.
#define UR_MOCKS 0x40
#define UR_SLOTS 0x100
#define UR_IDS (UR_MOCKS + UR_SLOTS)

uint32_t uirec_pop_now, uirec_save_eax, uirec_save_ret;
uint32_t uirec_harness_esp, uirec_call_esp, uirec_popped;
static uint8_t *ur_entries;
static void *ur_vtable[UR_SLOTS];
static uint8_t ur_pops[UR_IDS], ur_nargs[UR_IDS], ur_cdecl[UR_IDS];
static uint32_t ur_answer[UR_IDS];
static uint32_t ur_who[UR_IDS];  // what the log writes for an id (a callee's address, or 0x40000000 | slot)

uint32_t UR_CDECL uirec_log(uint32_t id, uint32_t ecx, const uint32_t *args);

// The recorders' common part. On entry [esp] is the id, [esp+4] the return address, the arguments above. uirec_log
// writes the call down and sets the bytes to pop; the answer goes back in eax, ecx and edx as they were.
__asm__(".text\n"
        ".globl uirec_rec_common\n"
        "uirec_rec_common:\n"
        "  pushl %edx\n"
        "  pushl %ecx\n"
        "  leal 16(%esp), %eax\n"
        "  pushl %eax\n"
        "  pushl %ecx\n"
        "  pushl 16(%esp)\n"
        "  call uirec_log\n"
        "  addl $12, %esp\n"
        "  popl %ecx\n"
        "  popl %edx\n"
        "  movl %eax, uirec_save_eax\n"
        "  movl 4(%esp), %eax\n"
        "  movl %eax, uirec_save_ret\n"
        "  movl uirec_pop_now, %eax\n"
        "  leal 8(%esp,%eax), %esp\n"
        "  movl uirec_save_eax, %eax\n"
        "  jmp *uirec_save_ret\n");
void uirec_rec_common(void);

// Calls fn with ecx and eight stack words; the bytes it popped go to uirec_popped, and the stack is put back whatever
// it popped. Answers eax.
uint32_t UR_CDECL uirec_call(void *fn, uint32_t ecx, const uint32_t *args);
__asm__(".text\n"
        ".globl uirec_call\n"
        "uirec_call:\n"
        "  pushl %ebp\n"
        "  movl %esp, %ebp\n"
        "  pushl %ebx\n"
        "  pushl %esi\n"
        "  pushl %edi\n"
        "  movl %esp, uirec_harness_esp\n"
        "  movl 16(%ebp), %eax\n"
        "  pushl 28(%eax)\n"
        "  pushl 24(%eax)\n"
        "  pushl 20(%eax)\n"
        "  pushl 16(%eax)\n"
        "  pushl 12(%eax)\n"
        "  pushl 8(%eax)\n"
        "  pushl 4(%eax)\n"
        "  pushl 0(%eax)\n"
        // The stack below the arguments is filled alike for both runs, for the words a function leaves unset (an
        // out argument a mocked callee does not write).
        "  leal -0x1000(%esp), %edi\n"
        "  movl $0x400, %ecx\n"
        "  movl $0x5ca1ab1e, %eax\n"
        "  cld\n"
        "  rep stosl\n"
        "  movl 12(%ebp), %ecx\n"
        "  movl 8(%ebp), %edx\n"
        "  movl %esp, uirec_call_esp\n"
        "  call *%edx\n"
        "  movl %esp, %ecx\n"
        "  subl uirec_call_esp, %ecx\n"
        "  movl %ecx, uirec_popped\n"
        "  movl uirec_harness_esp, %esp\n"
        "  popl %edi\n"
        "  popl %esi\n"
        "  popl %ebx\n"
        "  popl %ebp\n"
        "  ret\n");

static int ur_init(void) {
    if (ur_entries) return 1;
    ur_entries = code_stub_alloc(UR_IDS * 10);
    if (!ur_entries) return 0;
    for (int i = 0; i < UR_IDS; i++) {
        uint8_t *e = ur_entries + i * 10;
        e[0] = 0x68;
        memcpy(e + 1, &(uint32_t){(uint32_t)i}, 4);
        code_put_rel32(e + 5, 0xe9, (uint32_t)(uintptr_t)uirec_rec_common);
    }
    for (int i = 0; i < UR_SLOTS; i++) ur_vtable[i] = ur_entries + (UR_MOCKS + i) * 10;
    return 1;
}

// ---- What a run writes down -------------------------------------------------------------------------------------------

struct ur_rec {
    uint32_t who, ecx, n, arg[8];
};
#define UR_LOG 96
static struct ur_rec ur_log_buf[2][UR_LOG];
static int ur_log_n[2], ur_side;
static uintptr_t ur_obj, ur_objsize;

// A word as the comparison sees it: a pointer into the scratch object by its offset, a pointer into the stack below
// the harness by a hash of the 16 bytes there.
#define TAG_OBJ 0xf0000000u
#define TAG_STACK 0xe0000000u
static int ur_stack_bytes = 16;  // how many bytes a pointer into the stack is compared by (the case's choice)
static uint32_t ur_norm(uint32_t v) {
    if (v - ur_obj < ur_objsize) return TAG_OBJ | (uint32_t)(v - ur_obj);
    if (v < uirec_harness_esp && v + 0x4000 > uirec_harness_esp) {
        uint32_t h = 2166136261u;
        for (int i = 0; i < ur_stack_bytes; i++) h = (h ^ ((uint8_t *)(uintptr_t)v)[i]) * 16777619u;
        return TAG_STACK | (h & 0x0fffffff);
    }
    return v;
}

static void (*ur_on_call)(int n, uint32_t who, const uint32_t *args);
uint32_t UR_CDECL uirec_log(uint32_t id, uint32_t ecx, const uint32_t *args) {
    uirec_pop_now = id < UR_IDS ? ur_pops[id] : 0;
    if (id >= UR_IDS) return 0;
    if (ur_on_call) ur_on_call(ur_log_n[ur_side], ur_who[id], args);
    if (ur_log_n[ur_side] < UR_LOG) {
        struct ur_rec *r = &ur_log_buf[ur_side][ur_log_n[ur_side]++];
        r->who = ur_who[id];
        r->ecx = ur_cdecl[id] ? 0 : ur_norm(ecx);
        r->n = ur_nargs[id] > 8 ? 8 : ur_nargs[id];
        for (uint32_t k = 0; k < 8; k++) r->arg[k] = k < r->n ? ur_norm(args[k]) : 0;
    }
    return ur_answer[id];
}

// ---- The Hall of Fame's file (no caller in the executable) -------------------------------------------------------

// The Hall of Fame's 35 entries of 0x8c bytes at 0x9a3840; 0x759194 says whether the file was last read (1) or
// written (0).
enum { FAME = 0x9a3840, FAME_SIZE = 0x1324, FAME_READ = 0x759194, FAME_NAME_R = 0x684610, FAME_MODE_R = 0x68460c,
       FAME_NAME_W = 0x684624, FAME_MODE_W = 0x684620 };
typedef void *(UR_CDECL *ur_fopen_fn)(const char *, const char *);
typedef int(UR_CDECL *ur_fio_fn)(void *, int, int, void *);
typedef int(UR_CDECL *ur_fclose_fn)(void *);
// 0x44af70: every entry emptied (its first byte cleared).
static void UR_CDECL fame_clear(void) {
    for (uint32_t k = 0; k < FAME_SIZE; k += 0x8c) *(uint8_t *)game_at(FAME + k) = 0;
}
// 0x44af90: the table read from or written to an open file (fread 0x64603f, fwrite 0x646178), emptied when that
// fails; always 0.
static int UR_CDECL fame_file(void *file, int read) {
    U32(game_at(FAME_READ), 0) = (uint32_t)read;
    int got = ((ur_fio_fn)game_at(read ? 0x64603f : 0x646178))(game_at(FAME), FAME_SIZE, 1, file);
    if (!got) fame_clear();
    return 0;
}
// 0x44b000: the table read from its file; 1 when the file does not open (the table as it was).
static int UR_CDECL fame_load(void) {
    void *f = ((ur_fopen_fn)game_at(0x645646))(game_at(FAME_NAME_R), game_at(FAME_MODE_R));
    if (!f) return 1;
    U32(game_at(FAME_READ), 0) = 1;
    if (!((ur_fio_fn)game_at(0x64603f))(game_at(FAME), FAME_SIZE, 1, f)) fame_clear();
    ((ur_fclose_fn)game_at(0x645598))(f);
    return 0;
}
// 0x44b070: the table written to its file; 1 when the file does not open (the table emptied).
static int UR_CDECL fame_save(void) {
    void *f = ((ur_fopen_fn)game_at(0x645646))(game_at(FAME_NAME_W), game_at(FAME_MODE_W));
    if (!f) {
        fame_clear();
        return 1;
    }
    U32(game_at(FAME_READ), 0) = 0;
    if (!((ur_fio_fn)game_at(0x646178))(game_at(FAME), FAME_SIZE, 1, f)) fame_clear();
    ((ur_fclose_fn)game_at(0x645598))(f);
    return 0;
}

// ---- Small functions with no caller in the executable -----------------------------------------------------------

typedef void(UR_THIS *ur_th0)(void *);
#define VA(a) ((uint32_t)(uintptr_t)game_va(a))

// 0x407f00: a destructor body: the base part, a ListBox member at 0x28b4 (its list, its string list at 0x32cc and its
// GraphicWin), a member at 0x1cf8 with its Time at 0xb4c, and two Buttons at 0x11ac and 0x660, each given its vtables
// back before its destructors run.
static void UR_THIS dtor_407f00(uint8_t *o) {
    ((ur_th0)game_at(0x613900))(o);
    ((ur_th0)game_at(0x609ec0))(o + 0x28b4);
    ((ur_th0)game_at(0x608e10))(o + 0x32cc);
    ((ur_th0)game_at(0x5d4dd0))(o + 0x28b4);
    uint8_t *m = o + 0x1cf8;
    U32(m, 0) = VA(0x66a038), U32(m, 0x444) = VA(0x66a030);
    ((ur_th0)game_at(0x614f30))(m);
    ((ur_th0)game_at(0x616200))(m + 0xb4c);
    ((ur_th0)game_at(0x5d4dd0))(m);
    for (int i = 0; i < 2; i++) {
        m = o + (i ? 0x660 : 0x11ac);
        U32(m, 0) = VA(0x669754), U32(m, 0x444) = VA(0x66974c);
        ((ur_th0)game_at(0x607da0))(m);
        ((ur_th0)game_at(0x607040))(m);
    }
}
// 0x4080b0: a ListBox member's destructor body: the list at 0x48, its string list at 0xa60, its GraphicWin.
static void UR_THIS dtor_4080b0(uint8_t *o) {
    ((ur_th0)game_at(0x609ec0))(o + 0x48);
    ((ur_th0)game_at(0x608e10))(o + 0xa60);
    ((ur_th0)game_at(0x5d4dd0))(o + 0x48);
}
// 0x404900: a destructor body: the member at 0x3230 (0x605370), then the base (0x600f00).
static void UR_THIS dtor_404900(uint8_t *o) {
    ((ur_th0)game_at(0x605370))(o + 0x3230);
    ((ur_th0)game_at(0x600f00))(o);
}
// 0x408470: where a span of n starts to centre it in a rectangle's width (its words 4 and 5), halved toward 0.
static int UR_CDECL centre_408470(const int32_t *r, int n) { return (r[5] - r[4] + n) / 2; }
// 0x4090c0: the first of 21 pairs of the tables 0x66efbc/0x66f440 that equals the pair at k in 0x66a1a0/0x66a1f4,
// or 0 (also when the first pair matches).
static int __attribute__((stdcall)) pair_index(int k) {
    const int32_t *a = (const int32_t *)game_at(0x66a1a0), *b = (const int32_t *)game_at(0x66a1f4);
    const int32_t *c = (const int32_t *)game_at(0x66efbc), *d = (const int32_t *)game_at(0x66f440);
    for (int i = 0; i < 21; i++)
        if (a[k] == c[i] && b[k] == d[i]) return i;
    return 0;
}
// 0x40b120: the same call to 0x40b140 (stdcall, four arguments).
static int __attribute__((stdcall)) fwd_40b120(int a, int b, int c, int d) {
    return ((int(__attribute__((stdcall)) *)(int, int, int, int))game_at(0x40b140))(a, b, c, d);
}
// 0x404f90: the Win's hit test (0x5f5ad0) on the same object.
static int UR_THIS fwd_404f90(void *o, int x, int y) {
    return ((int(UR_THIS *)(void *, int, int))game_at(0x5f5ad0))(o, x, y);
}
// 0x406860: a hide that clears the word at 0xa9c when the one at 0xaa8 is 0, then Win's hide (0x5edcd0).
static void UR_THIS hide_406860(uint8_t *o) {
    if (!U32(o, 0xaa8)) U32(o, 0xa9c) = 0;
    ((ur_th0)game_at(0x5edcd0))(o);
}
// 0x4620c0: whether any of the eight squares around (x, y) (offsets 0x66ef50/0x66ef74; the columns wrap unless the
// map's flag 1 says not) is on the map and has its first byte's top three bits at 3 or above; 0 for a square off it.
static int UR_CDECL land_near(int x, int y) {
    int w = (int)U32(game_at(0x949870), 0), h = (int)U32(game_at(0x949874), 0);
    if (y < 0 || y >= h || x < 0 || x >= w) return 0;
    int nowrap = U32(game_at(0x94988c), 0) & 1;
    const uint8_t *map = *(uint8_t **)game_at(0x94a30c);
    for (int i = 0; i < 8; i++) {
        int sx = ((int32_t *)game_at(0x66ef50))[i] + x;
        if (!nowrap) {
            if (sx < 0) sx += w;
            else if (sx >= w) sx -= w;
        }
        int sy = ((int32_t *)game_at(0x66ef74))[i] + y;
        if (sy < 0 || sy >= h || sx < 0 || sx >= w) continue;
        if ((map[44 * ((int)U32(game_at(0x68faf0), 0) * sy + (sx >> 1))] & 0xe0) >= 0x60) return 1;
    }
    return 0;
}

// ---- Sprite cutters before the art loader (no caller in the executable) -------------------------------------------

// Each cuts a sprite from the picture Buffer 0x798668 (its colours 0x106 and 0x107 first made transparent with 0x109,
// 0x5de580) by Sprite's cut 0x5e39a0 (the transparent colour 0x109) or plain cut 0x619710.
enum { SHEET = 0x798668 };
typedef void(UR_THIS *ur_cut_fn)(void *, void *, int, int, int, int, int, int);
static void sheet_keys(void) {
    ((void(UR_THIS *)(void *, int, int))game_at(0x5de580))(game_at(SHEET), 0x107, 0x109);
    ((void(UR_THIS *)(void *, int, int))game_at(0x5de580))(game_at(SHEET), 0x106, 0x109);
}
static void sheet_cut(void *sprite, int x, int y, int w, int h) {
    ((ur_cut_fn)game_at(0x5e39a0))(sprite, game_at(SHEET), 0x109, x, y, w, h, 0);
}
static void UR_CDECL cut_450de0(void *s, int x, int y) { sheet_keys(), sheet_cut(s, x, y, 100, 50); }
static void UR_CDECL cut_450e30(void *s, int x, int y) { sheet_keys(), sheet_cut(s, x, y, 100, 62); }
static void UR_CDECL cut_450e80(void *s, int x, int y) { sheet_keys(), sheet_cut(s, x, y, 100, 75); }
static void UR_CDECL cut_450ed0(void *s, int x, int y, int w, int h) { sheet_keys(), sheet_cut(s, x, y, w, h); }
static void UR_CDECL cut_450f30(void *s, int x, int y, int w, int h) { sheet_keys(), sheet_cut(s, x, y, w, h); }
static void UR_CDECL cut_450f90(void *s, int x, int y) {
    ((void(UR_THIS *)(void *, void *, int, int, int, int, int))game_at(0x619710))(s, game_at(SHEET), x, y, 0x38, 0x38, 0);
}
// 0x450fb0: a 28-pixel quarter of a 57-pixel cell: k's bit 1 the lower half, (k + 1)'s bit 1 the right half.
static void UR_CDECL cut_450fb0(void *s, int x, int y, int k, int keys) {
    if (keys) sheet_keys();
    sheet_cut(s, x + ((k + 1) & 2 ? 0x1d : 0), y + (k & 2 ? 0x1d : 0), 0x1c, 0x1c);
}

// ---- Help-text glue (no caller in the executable) -----------------------------------------------------------------

// 0x44c7d0: the line handed to the StringBox kept at 0x7591b0 (its add, 0x601980).
static void UR_CDECL help_line_add(const char *line) {
    ((void(UR_THIS *)(void *, const char *))game_at(0x601980))(*(void **)game_at(0x7591b0), line);
}
// 0x44c7f0: a technology's help text (0x44b9e0) into a StringBox, kept at 0x7591b0 for the lines.
static void UR_CDECL help_tech_into(void *box, int a, int b) {
    U32(game_at(0x7591b0), 0) = (uint32_t)(uintptr_t)box;
    ((void(UR_CDECL *)(void *, int, int, int))game_at(0x44b9e0))(game_at(0x44c7d0), a, b, -1);
}
// 0x44c830: the same text with the lines dropped (the bare ret 0x44c820).
static void UR_CDECL help_tech_none(void *unused, int a, int b) {
    (void)unused;
    ((void(UR_CDECL *)(void *, int, int, int))game_at(0x44b9e0))(game_at(0x44c820), a, b, -1);
}
// 0x44cb80: "<pre>a<mid>b<post>" appended to a string (strcat 0x645470, the pieces at 0x683544, 0x683540, 0x68353c).
static void UR_CDECL help_join(char *dst, const char *a, const char *b) {
    typedef char *(UR_CDECL * cat_fn)(char *, const char *);
    cat_fn cat = (cat_fn)game_at(0x645470);
    cat(dst, game_at(0x683544)), cat(dst, a), cat(dst, game_at(0x683540)), cat(dst, b), cat(dst, game_at(0x68353c));
}
// 0x44cbd0: a script popup (0x5bf310) from the label, then again from the label at 0x7591c8 for as long as the
// popup's flag 0x7592c8 comes back set (it is cleared before each).
static void UR_CDECL help_popup_loop(const char *label) {
    typedef void(UR_CDECL * pop_fn)(const char *, int);
    U32(game_at(0x7592c8), 0) = 0;
    ((pop_fn)game_at(0x5bf310))(label, 0);
    while (U32(game_at(0x7592c8), 0)) {
        U32(game_at(0x7592c8), 0) = 0;
        ((pop_fn)game_at(0x5bf310))(game_at(0x7591c8), 0);
    }
}
// 0x44b340: the callback given the line at 0x684638 once (when 0x7591bc is clear and 0x684634 is -1; 0x7591bc then
// set), then the string 0x9b7d00 points at.
static void UR_CDECL help_once(void(UR_CDECL *fn)(const void *)) {
    if (!U32(game_at(0x7591bc), 0) && U32(game_at(0x684634), 0) == 0xffffffff) {
        U32(game_at(0x7591bc), 0) = 1;
        fn(game_at(0x684638));
    }
    fn(*(void **)game_at(0x9b7d00));
}
// 0x4468f0: which way the map window 0x7d3c3c scrolls to bring column x into view: its centre word (0x1dd9c) and a
// quarter of the map's width, in half-columns; 1 or -1.
static int UR_CDECL scroll_way(int x) {
    int w = (int)U32(game_at(0x949870), 0);
    int c = (int)U32(*(uint8_t **)game_at(0x7d3c3c), 0x1dd9c) / 2, q = w / 4, h = w / 2, xx = x / 2;
    int e = q + c;
    if (e > h) e -= h;
    if (c < q) return xx > c && xx < e ? 1 : -1;
    return xx >= c || xx <= e ? 1 : -1;
}
// 0x455e50: a Buffer made on the stack (0x5d7210) and taken apart (0x5d7410), nothing else.
static void UR_CDECL buffer_once(void) {
    uint8_t b[0x588];
    ((ur_th0)game_at(0x5d7210))(b);
    ((ur_th0)game_at(0x5d7410))(b);
}

// ---- Two set-up methods -----------------------------------------------------------------------------------------

// 0x4595c0 (game_init's last call): the StringBox 0x7cd2ec set up 0x140 pixels narrower than the screen and centred,
// four lines high (the line height: the font 0x7cfedc's height plus its leading, or its other height when the first
// is negative) above the main interface's top 0x7af558, in the console's window; its Buffer 0x7cd730 given the font
// and the colours, the words 0x7cdd00/0x7cdd04 set, the box cleared and shown.
static void UR_CDECL textbox_init(void) {
    int sw = (int)U32(game_at(0x9b7b1c), 0), w = sw - 0x140;
    int fh = (int)U32(game_at(0x7cfedc), 0);
    int line = fh >= 0 ? fh + (int)U32(game_at(0x7cfeec), 0) : (int)U32(game_at(0x7cfee8), 0);
    int h = line * 4, top = (int)U32(game_at(0x7af558), 0) - h, left = (sw - w) / 2;
    uint8_t *console = game_at(0x9156b0);
    void *parent = console + ((int32_t *)*(void **)console)[1];
    ((void(UR_THIS *)(void *, int, int, int, int, void *, int, int))game_at(0x6292d0))(game_at(0x7cd2ec), left, top, w, h,
                                                                                    parent, 0, 0x1000022);
    U32(game_at(0x7cdd00), 0) = 1;
    U32(game_at(0x7cdd04), 0) = 4;
    ((void(UR_THIS *)(void *, void *, void *, void *, void *))game_at(0x5dac70))(game_at(0x7cd730), game_at(0x7cfedc), NULL,
                                                                               NULL, NULL);
    ((void(UR_THIS *)(void *, int, int, int, int))game_at(0x5dacb0))(game_at(0x7cd730), 0x5f, -1, 1, 1);
    ((ur_th0)game_at(0x629780))(game_at(0x7cd2ec));
    ((void(UR_THIS *)(void *, int))game_at(0x5ed9d0))(game_at(0x7cd2ec), 0);
}
// 0x479270: a rectangle made a hot spot (kind 3, id 2) of the list at 0x28ac, and, for a player whose faction word
// 0x96ea34 (0x20cc a faction) is above 0, a string of up to three marks (0x682820 then 0x6867c0 that many times, in
// the buffer 0x9b86a0) written centred in it on the Buffer at 0x444.
static void UR_THIS marks_479270(uint8_t *o, int32_t *r) {
    ((void(UR_THIS *)(void *, int, int, int, int, int, int))game_at(0x5fa960))(o + 0x28ac, 3, 2, r[0], r[1], r[2] - r[0],
                                                                              r[3] - r[1]);
    int32_t n = *(int32_t *)game_at(0x96ea34 + 0x20cc * U32(game_at(0x939284), 0));
    if (n < 0) return;
    if (n > 3) n = 3;
    if (!n) return;
    typedef char *(UR_CDECL * cat_fn)(char *, const char *);
    char *buf = (char *)game_at(0x9b86a0);
    buf[0] = 0;
    ((cat_fn)game_at(0x645470))(buf, game_at(0x682820));
    for (; n > 0; n--) ((cat_fn)game_at(0x645470))(buf, game_at(0x6867c0));
    int len = ((int(UR_CDECL *)(const char *))game_at(0x6453e0))(buf);
    ((void(UR_THIS *)(void *, const char *, int32_t *, int))game_at(0x5dd130))(o + 0x444, buf, r, len);
}

// 0x43ef70: the Popup loader 0x406380 with a sixth argument 0 (commlink.c and scened.c call the loader directly).
static int __attribute__((stdcall)) popup_load_5(int a, int b, int c, int d, int e) {
    return ((int(__attribute__((stdcall)) *)(int, int, int, int, int, int))game_at(0x406380))(a, b, c, d, e, 0);
}

// ---- The trade window's dead helpers (diplowin.c's class) ---------------------------------------------------------

// The chat StringBox 0x747bd0: its first line 0x747bd8, the line its walk is at 0x747bdc and that line's number
// 0x747be4, its line count 0x747be0; a line has its text at +4, a record at +8 whose word +4 is kept, and the next line
// at +0xc. The pair records are 0x30 bytes at 0x737cd8 (b + 8 * a).
enum { CHAT_FIRST = 0x747bd8, CHAT_AT = 0x747bdc, CHAT_COUNT = 0x747be0, CHAT_AT_N = 0x747be4, CHAT_PAIRS = 0x737cd8 };
// 0x441040: the chat's last three lines copied into the pair's record (a and b in order, 0x628a50 swapping them):
// for each line number from count - 3 up, not below 0, the walk moved to it (when it is a line), the record's word
// 0x1c given the line's record word and 0x20 and 0x24 cleared, and its text set from the line's (0x401100).
static void UR_CDECL chat_to_pair(int a, int b) {
    if (a > b) ((void(UR_CDECL *)(int *, int *))game_at(0x628a50))(&a, &b);
    int count = (int)U32(game_at(CHAT_COUNT), 0);
    for (int i = count - 3; i < count; i++) {
        if (i < 0) continue;
        uint32_t first = U32(game_at(CHAT_FIRST), 0), at;
        if (i <= (int)U32(game_at(CHAT_COUNT), 0) - 1) {
            at = first;
            U32(game_at(CHAT_AT), 0) = at;
            for (int k = i; k > 0; k--) at = U32((void *)(uintptr_t)at, 0xc), U32(game_at(CHAT_AT), 0) = at;
            U32(game_at(CHAT_AT_N), 0) = (uint32_t)i;
        } else {
            at = U32(game_at(CHAT_AT), 0);
        }
        uint32_t text = 0, word = 0;
        if (first) {
            text = U32((void *)(uintptr_t)at, 4);
            word = U32((void *)(uintptr_t)U32((void *)(uintptr_t)at, 8), 4);
        }
        uint8_t *rec = game_at(CHAT_PAIRS + 0x30 * (uint32_t)(b + 8 * a));
        U32(rec, 0x1c) = word, U32(rec, 0x20) = 0, U32(rec, 0x24) = 0;
        ((void(UR_THIS *)(void *, uint32_t))game_at(0x401100))(rec, text);
    }
}
// 0x4411f0: the first four words of both pair records (0x90 bytes a pair at 0x7388d8) of a and b cleared.
static void UR_CDECL pair_clear(int a, int b) {
    uint8_t *p = game_at(0x7388d8 + 0x90 * (uint32_t)(b + 8 * a)), *q = game_at(0x7388d8 + 0x90 * (uint32_t)(a + 8 * b));
    U32(p, 0) = 0, U32(p, 4) = 0, U32(q, 0) = 0, U32(q, 4) = 0;
    U32(p, 8) = 0, U32(p, 12) = 0, U32(q, 8) = 0, U32(q, 12) = 0;
}
// 0x442560 (the window's key-down slot): Return and Escape answer 0; other keys go to the EditBox at 0xda7c (its slot
// 0x68).
static int UR_THIS key_forward(uint8_t *w, int key) {
    if (key == 0xd || key == 0x1b) return 0;
    return UI_VCALL(int(UR_THIS *)(void *, int), w + 0xda7c, 0x68, key);
}

typedef int(UR_CDECL *ur_atexit_fn)(uint32_t);

// ---- CRT initializers of other shapes ------------------------------------------------------------------------------

// 0x462080: the object 0x7d4060 built with the argument 1 (0x4626e0), and 0x4620a0 registered for the exit.
static int UR_CDECL init_462080(void) {
    ((void(UR_THIS *)(void *, int))game_at(0x4626e0))(game_at(0x7d4060), 1);
    return ((ur_atexit_fn)game_at(0x645398))(game_va(0x4620a0));
}
// 0x4620a0: at the exit, the Buffer-owning object 0x7f5acc taken apart (0x420f90, then GraphicWin's close 0x5d4dd0).
static void UR_CDECL exit_4620a0(void) {
    ((ur_th0)game_at(0x420f90))(game_at(0x7f5acc));
    ((ur_th0)game_at(0x5d4dd0))(game_at(0x7f5acc));
}
// 0x47a770 and 0x47a7a0: the two NetMsg notices (0x805338, 0x7fff80) built (0x47acf0) with their constants, and their
// destructor thunks (0x47a790, 0x47a7c0) registered for the exit.
static int UR_CDECL init_47a770(void) {
    ((void(UR_THIS *)(void *, int, int, int))game_at(0x47acf0))(game_at(0x805338), 0x1000, 8, 0);
    return ((ur_atexit_fn)game_at(0x645398))(game_va(0x47a790));
}
static int UR_CDECL init_47a7a0(void) {
    ((void(UR_THIS *)(void *, int, int, int))game_at(0x47acf0))(game_at(0x7fff80), -5, 0x28, 1);
    return ((ur_atexit_fn)game_at(0x645398))(game_va(0x47a7c0));
}
// 0x47a860 (NetMsg's button handler): with the waiting word 0x5384 set, it cleared, the Time at 0x538c stopped
// (0x616780) and the notice closed (0x404a80).
static void UR_THIS netmsg_button(uint8_t *n, int id) {
    (void)id;
    if (!U32(n, 0x5384)) return;
    U32(n, 0x5384) = 0;
    ((ur_th0)game_at(0x616780))(n + 0x538c);
    ((ur_th0)game_at(0x404a80))(n);
}
// 0x46a530: 0x46a2a0 on the same object with 1 put third.
static void UR_THIS fwd_46a530(void *o, int a, int b, int c) {
    ((void(UR_THIS *)(void *, int, int, int, int))game_at(0x46a2a0))(o, a, b, 1, c);
}
// 0x46fc30: with a table at word 4, each of its 0x949884 records of 12 bytes given 0xff in its bytes 4 to 8.
static void UR_THIS marks_clear(uint8_t *o) {
    if (!U32(o, 4)) return;
    for (int k = 0; k < (int)U32(game_at(0x949884), 0); k++)
        for (int j = 0; j < 5; j++) ((uint8_t *)(uintptr_t)U32(o, 4))[12 * k + j + 4] = 0xff;
}

// ---- MapWin methods nothing references (mapwin.c's class) ---------------------------------------------------------

// The radius tables: how many squares lie within radius k (0x66f8c8), and their offsets (dx 0x66efbc, dy 0x66f440).
static int32_t rad_count(int k) { return ((int32_t *)game_at(0x66f8c8))[k]; }
// The cache cell of the i-th square around the window's origin: 12 bytes a square, half-columns across.
static int32_t *rad_cell(uint8_t *o, int i) {
    int half = (int)U32(game_at(0x949870), 0) >> 1;
    int idx = ((int32_t *)game_at(0x66f440))[i] * half + (((int32_t *)game_at(0x66efbc))[i] >> 1);
    return (int32_t *)((uint8_t *)(uintptr_t)U32(o, 4) + 12 * idx);
}
// 0x46fc80: with a cache (word 4), the first word of each cell within radius k set to -1.
static void UR_THIS cache_clear_radius(uint8_t *o, int a, int b, int k) {
    (void)a, (void)b;
    if (!U32(o, 4)) return;
    for (int i = 0; i < rad_count(k); i++) *rad_cell(o, i) = -1;
}
// 0x46fce0: with a cache, the first four bytes of each of 0x949884 cells set to 0xff.
static void UR_THIS cache_clear_all(uint8_t *o) {
    if (!U32(o, 4)) return;
    for (int k = 0; k < (int)U32(game_at(0x949884), 0); k++)
        for (int j = 0; j < 4; j++) ((uint8_t *)(uintptr_t)U32(o, 4))[12 * k + j] = 0xff;
}
// 0x46fd20: 0x46fc80's clearing, then clear_alt (0x46fb90) with the same arguments.
static void UR_THIS cache_clear_alt(uint8_t *o, int a, int b, int k) {
    if (U32(o, 4))
        for (int i = 0; i < rad_count(k); i++) *rad_cell(o, i) = -1;
    ((void(UR_THIS *)(void *, int, int, int))game_at(0x46fb90))(o, a, b, k);
}
// 0x4712d0: gen_terrain_poly (0x4632d0) with the window's Buffer (its Win, a virtual base, 0x444 on; none for no window)
// put in front of the window and the other eight arguments.
static void UR_CDECL terrain_poly_wrap(uint8_t *w, int a, int b, int c, int d, int e, int f, int g, int h) {
    void *buf = w ? w + ((int32_t *)*(void **)w)[1] + 0x444 : NULL;
    ((void(UR_CDECL *)(void *, void *, int, int, int, int, int, int, int, int))game_at(0x4632d0))(buf, w, a, b, c, d, e, f,
                                                                                                g, h);
}
// 0x46c020 (the editor's UNK4): 0x46b510 with the redraw word's bit 2 (0x1dd8c, then cleared); in paint modes 0, 2 and
// 0x12 (0x945ae0) 0x5c5a30 first; then the Console and each spare map window that is on (0x1dd74) redrawn (0x46a550).
static void UR_THIS editor_unk4(uint8_t *o, int a, int b) {
    ((void(UR_THIS *)(void *, int, int, int))game_at(0x46b510))(o, a, b, U32(o, 0x1dd8c) & 2);
    U32(o, 0x1dd8c) = 0;
    uint32_t mode = U32(game_at(0x945ae0), 0);
    if (mode == 0 || mode == 2 || mode == 0x12) ((void(UR_CDECL *)(void))game_at(0x5c5a30))();
    for (uint32_t p = 0x7d3c3c; p < 0x7d3c5c; p += 4) {
        uint8_t *w = *(uint8_t **)game_at(p);
        if (w && (p == 0x7d3c3c || U32(w, 0x1dd74))) ((void(UR_THIS *)(void *, int))game_at(0x46a550))(w, 1);
    }
}
// 0x468c20: a square's terrain drawn (0x462f00 gives its place on the window, then gen_terrain_poly with the window's
// Buffer, its zoom word 0x1dd98, colour c, -1 and the word 0x1dd70), and on the map with the flag its contents
// (0x466ca0, the height less 0x1ddc0) and its labels (0x4688e0).
static void UR_THIS draw_square(uint8_t *o, int x, int y, int c, int flag) {
    int sx = x, sy = y;
    ((void(UR_THIS *)(void *, int, int, int *, int *))game_at(0x462f00))(o, x, y, &sx, &sy);
    uint32_t w70 = U32(o, 0x1dd70);
    void *buf = o ? o + ((int32_t *)*(void **)o)[1] + 0x444 : NULL;
    ((void(UR_CDECL *)(void *, void *, uint32_t, int, int, uint32_t, int, int, int, int))game_at(0x4632d0))(
        buf, o, U32(o, 0x1dd98), c, -1, w70, x, y, sx, sy);
    if (y < 0 || y >= (int)U32(game_at(0x949874), 0) || x < 0 || x >= (int)U32(game_at(0x949870), 0) || !flag) return;
    ((void(UR_THIS *)(void *, int, int, int, int, int))game_at(0x466ca0))(o, x, y, sx, sy - (int)U32(o, 0x1ddc0), c);
    ((void(UR_THIS *)(void *, int, int))game_at(0x4688e0))(o, x, y);
}

// ---- MapWin's rectangles and the base screen's dead UNK3 ------------------------------------------------------------

// 0x46fa20 (MapWin's, but it never reads the window): spare map window n's rectangle (16 bytes at 0x939f48) worked out
// from the screen's size (0x8ea0b0, less the main interface's panel height 0x915b78 and the bar 0x8ea0b8) and the panel's
// width (0x915b74; both through the interface's virtual base, its displacement at [0x9156b0] + 4): window 0 the panel's
// whole width (three quarters of it in a network game), the others a quarter of it beside that, half the height; its bit
// set in 0x939edc. mapwin.c calls it by its game address.
static void UR_THIS map_rect(void *mw, int n) {
    (void)mw;
    int32_t disp = ((int32_t *)(uintptr_t)U32(game_at(0x9156b0), 0))[1];
    int32_t panel_w = (int32_t)U32(game_at(0x915b74 + (uint32_t)disp), 0);
    int32_t panel_h = (int32_t)U32(game_at(0x915b78 + (uint32_t)disp), 0);
    int32_t h = (int32_t)U32(game_at(0x8ea0b0), 0) - panel_h - (int32_t)U32(game_at(0x8ea0b8), 0);
    int32_t *r = (int32_t *)game_at(0x939f48 + 16 * (uint32_t)n);
    if (n) {
        int32_t left = panel_w * 3 / 4;
        r[1] = 0, r[0] = left, r[2] = panel_w / 4 + left, r[3] = h / 2;
    } else {
        int32_t right = U32(game_at(0x93f660), 0) ? panel_w * 3 / 4 : panel_w;
        r[0] = 0, r[1] = 0, r[2] = right, r[3] = h;
    }
    U32(game_at(0x939edc), 0) |= 1u << (n & 31);
}
// 0x415e60 (the base screen's UNK3, nothing calls it): base `id` made the screen's, the worked-out base 0x689374 forgotten,
// the base set (0x4e39d0) and worked out (0x4ec3b0); in a network game outside the upkeep, when that changed the squares it
// works (0x78 in the base), the current base 0x689370 locked and let go at once (0x530d50, 0x530e50 on the NetDaemon).
static void UR_THIS bw_unk3(uint8_t *bw, int id) {
    U32(bw, 0x40b0c) = (uint32_t)id;
    U32(game_at(0x689374), 0) = 0xffffffff;
    int b = (int)U32(bw, 0x40b0c);
    uint32_t worked = U32(game_at(0x97d0b8 + 0x134 * (uint32_t)b), 0);
    ((void(UR_CDECL *)(int))game_at(0x4e39d0))(b);
    ((void(UR_CDECL *)(int))game_at(0x4ec3b0))(0);
    if (!U32(game_at(0x93f660), 0) || U32(game_at(0x93a938), 0)) return;
    b = (int)U32(bw, 0x40b0c);
    if (worked == U32(game_at(0x97d0b8 + 0x134 * (uint32_t)b), 0)) return;
    void *daemon = game_at(0x93cd90);
    if (!((int(UR_THIS *)(void *, uint32_t, int, int, int))game_at(0x530d50))(daemon, U32(game_at(0x689370), 0), 0, -1, -1))
        ((void(UR_THIS *)(void *, uint32_t))game_at(0x530e50))(daemon, U32(game_at(0x689370), 0));
}

// ---- The MCI window's life cycle and the EA player's destructor (movie.c's classes) -------------------------------

// movie.c writes these for its own amovie_project_2 with Chiron's calls; the game-address forms here are what the hooks
// run, so that the recorder sees each call. With no MCI in Chiron's winmm nothing past the device's failed open happens.
// 0x404010: the MCI window built (GraphicWin's constructor 0x5d4cf0, the device's 0x5ffd80 at 0xa14) and its two
// vtables set; nothing calls it (amovie_project_2 inlines it).
static void *UR_THIS mciwin_ctor(uint8_t *w) {
    ((ur_th0)game_at(0x5d4cf0))(w);
    ((ur_th0)game_at(0x5ffd80))(w + 0xa14);
    U32(w, 0) = game_va(0x669458), U32(w, 0x444) = game_va(0x669450);
    return w;
}
// 0x4041c0 (the window's modal-loop slot): whether the device still plays (0x600320).
static int UR_THIS mciwin_playing_g(uint8_t *w) { return ((int(UR_THIS *)(void *))game_at(0x600320))(w + 0xa14) != 0; }
// 0x4042c0: the device closed (0x5ffdb0) and its Palette at 0x10 taken down (0x5fe2e0); what that answers is left in eax.
static uint32_t UR_THIS mci_dtor_g(uint8_t *m) {
    ((ur_th0)game_at(0x5ffdb0))(m);
    return ((uint32_t(UR_THIS *)(void *))game_at(0x5fe2e0))(m + 0x10);
}
// 0x404310: the window's vtables set again, the device closed, the window closed (0x5d4e40), the device's destructor
// (inlined: closed again, its Palette taken down) and GraphicWin's (0x5d4dd0).
static uint32_t UR_THIS mciwin_dtor_g(uint8_t *w) {
    U32(w, 0) = game_va(0x669458), U32(w, 0x444) = game_va(0x669450);
    ((ur_th0)game_at(0x5ffdb0))(w + 0xa14);
    ((ur_th0)game_at(0x5d4e40))(w);
    ((ur_th0)game_at(0x5ffdb0))(w + 0xa14);
    ((ur_th0)game_at(0x5fe2e0))(w + 0xa24);
    return ((uint32_t(UR_THIS *)(void *))game_at(0x5d4dd0))(w);
}
// 0x4043a0 (the deleting destructor, reached only through the vtable): 0x404310, then freed (0x64557f) with flag 1.
static void *UR_THIS mciwin_scalar_dtor_g(uint8_t *w, int flags) {
    ((ur_th0)game_at(0x404310))(w);
    if (flags & 1) ((void(UR_CDECL *)(void *))game_at(0x64557f))(w);
    return w;
}
// 0x4043d0 (the EA player's destructor; amovie_project_2 inlines it): released (0x4bf400), then its Buffer at 0x8dc
// taken down (0x5d7410), whose answer is left in eax.
static uint32_t UR_THIS eaplayer_dtor_g(uint8_t *e) {
    ((ur_th0)game_at(0x4bf400))(e);
    return ((uint32_t(UR_THIS *)(void *))game_at(0x5d7410))(e + 0x8dc);
}

// ---- The interlude's close and the spare map window's opening ----------------------------------------------------

// An object reached through a virtual base (the displacement in the second word of its first word's table) deleted by
// that part's first slot with flag 1.
static void vbase_delete(uint8_t *o) {
    uint8_t *part = o + ((int32_t *)(uintptr_t)U32(o, 0))[1];
    UI_VCALL(void(UR_THIS *)(void *, int), part, 0, 1);
}
// 0x45f640 (the interlude's close; interlude.c calls it by its game address): the window closed (0x5d4e40), then, with
// a first node, its text list at 0xa24 emptied: for as many nodes as the count says (read again each time), the next node
// kept at 0xc, the node's item taken off the list (its slot 4), the item deleted, the item word of the node at the head
// cleared (the node is still the head: the original writes it after the item is gone), the node deleted and the head
// moved on; then the head and the counts cleared, and the picture's Buffer at 0xa54 taken down (0x5d7470).
static void UR_THIS interlude_close(uint8_t *il) {
    ((ur_th0)game_at(0x5d4e40))(il);
    uint8_t *list = il + 0xa24;
    if (U32(list, 8)) {
        for (int i = 0; i < (int)U32(list, 0x10); i++) {
            uint8_t *node = (uint8_t *)(uintptr_t)U32(list, 8);
            U32(list, 0xc) = U32(node, 0xc);
            uint8_t *item = (uint8_t *)(uintptr_t)U32(node, 8);
            UI_VCALL(void(UR_THIS *)(void *, void *), list, 4, item);
            if (item) vbase_delete(item);
            U32((uint8_t *)(uintptr_t)U32(list, 8), 8) = 0;
            if (U32(list, 8)) vbase_delete((uint8_t *)(uintptr_t)U32(list, 8));
            U32(list, 8) = U32(list, 0xc);
        }
        U32(list, 8) = 0, U32(list, 0x14) = 0, U32(list, 0x10) = 0;
    }
    U32(list, 0x14) = 0;
    ((ur_th0)game_at(0x5d7470))(il + 0xa54);
}
// 0x470fa0 (nothing in the executable calls it; wintrack.scene does): the first spare map window (slots 1 to 7 of
// 0x7d3c3c) that exists and is off (0x1dd74) has its view reset (0x462870 with its word 0x1dd78), is set up again (init_2
// 0x470a90 with 0, 1), placed at (x, y) (0x1dd9c, 0x1dda0) and shown (its Win's slot 4 with 0, through the virtual base).
static void UR_CDECL map_win_open(int x, int y) {
    int i = 1;
    for (; i < 8; i++) {
        uint8_t *w = *(uint8_t **)game_at(0x7d3c3c + 4 * (uint32_t)i);
        if (w && !U32(w, 0x1dd74)) break;
    }
    if (i == 8) return;
    uint8_t **slot = (uint8_t **)game_at(0x7d3c3c + 4 * (uint32_t)i);
    ((void(UR_THIS *)(void *, uint32_t))game_at(0x462870))(*slot, U32(*slot, 0x1dd78));
    ((void(UR_THIS *)(void *, int, int))game_at(0x470a90))(*slot, 0, 1);
    U32(*slot, 0x1dd9c) = (uint32_t)x;
    U32(*slot, 0x1dda0) = (uint32_t)y;
    uint8_t *w = *slot, *win = w + ((int32_t *)(uintptr_t)U32(w, 0))[1];
    UI_VCALL(void(UR_THIS *)(void *, int), win, 4, 0);
}

// ---- Cases ------------------------------------------------------------------------------------------------------------

// A callee replaced by a recorder: its address (or an import slot's, with UR_SLOT in kind), the bytes it pops, how many
// stack arguments to write down, and its answer (UR_RND: 0, 1, 2 and -1 in the four rounds).
#define UR_RND 0x7eadbeefu
#define UR_SLOTK 1  // an import slot, not code
#define UR_CDECLK 2  // a cdecl callee: ecx not written down
struct ur_mock {
    uint32_t addr;
    uint8_t pops, nargs, kind;
    uint32_t answer;
};
struct ur_vslot {
    uint16_t slot;
    uint8_t pops, nargs;
    uint32_t answer;
};
struct ur_span {
    uint32_t addr, size;
};
struct ur_ctx {
    uint8_t *obj;
    uint32_t ecx, args[8];
    int round;
};

// flags
#define UR_VOID 1     // the original's eax is whatever it was: the answers are not compared
#define UR_RAWECX 2   // ecx is the round's number, not the scratch object
#define UR_STACK4 4   // pointers into the stack are compared by 4 bytes (an out word), not 16 (a rectangle)

struct ur_case {
    uint32_t addr;
    uint32_t flags;
    uint32_t ecx_off;  // ecx is the scratch object plus this
    uint32_t objsize;  // the scratch object's bytes (0: 0x1000)
    void (*setup)(struct ur_ctx *c);
    struct ur_mock mocks[10];
    struct ur_vslot vs[8];
    struct ur_span globals[6];
    // Called at each recorded call (n: its place in the log), for a callee's writes through its arguments.
    void (*on_call)(int n, uint32_t who, const uint32_t *args);
};

static uint8_t *ur_a, *ur_b;
static uint32_t ur_cap;

static uint32_t mix(uint32_t x) {
    x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b, x ^= x >> 16;
    return x;
}

// The scratch object for a round: words a little random (small numbers, flags), the stand-in virtual table at the start,
// and the stack words.
static void ur_fill(const struct ur_case *c, uint8_t *o, uint32_t size, struct ur_ctx *x, int round) {
    for (uint32_t k = 0; k + 4 <= size; k += 4) {
        uint32_t r = mix(k * 2654435761u + (uint32_t)round * 0x9e3779b9u + c->addr);
        U32(o, k) = (r & 3) == 0 ? (r >> 8) & 1 : (r & 3) == 1 ? (r >> 8) & 0xff : (r >> 4) & 0xffff;
    }
    U32(o, 0) = (uint32_t)(uintptr_t)ur_vtable;
    x->obj = o;
    x->round = round;
    x->ecx = (uint32_t)(uintptr_t)o + c->ecx_off;
    static const uint32_t small[4][8] = {{0, 1, 2, 3, 0, 1, 0, 0},
                                         {1, 0, 3, 2, 1, 0, 1, 1},
                                         {2, 5, 1, 0, 7, 3, 2, 0},
                                         {0xd, 0x1b, 0x1000, 9, 0xffffffff, 2, 4, 1}};
    memcpy(x->args, small[round & 3], sizeof x->args);
    if (c->flags & UR_RAWECX) x->ecx = (uint32_t)round * 3 + 1;
}

static int ur_room(uint32_t size) {
    if (size <= ur_cap) return 1;
    free(ur_a), free(ur_b);
    ur_a = aligned_alloc(16, (size + 15) & ~15u);
    ur_b = aligned_alloc(16, (size + 15) & ~15u);
    ur_cap = ur_a && ur_b ? size : 0;
    return ur_cap != 0;
}

// Callees put back after the runs.
struct ur_patch {
    uint8_t *at;
    uint8_t saved[5];
    uint8_t len;
};
static struct ur_patch ur_patches[10];
static int ur_npatch;

static void ur_install(const struct ur_case *c, int round) {
    memset(ur_pops, 0, sizeof ur_pops);
    memset(ur_nargs, 0, sizeof ur_nargs);
    memset(ur_cdecl, 0, sizeof ur_cdecl);
    for (int i = 0; i < UR_IDS; i++) ur_answer[i] = 0, ur_who[i] = i < UR_MOCKS ? 0 : 0x40000000u | (uint32_t)(i - UR_MOCKS) * 4;
    static const uint32_t rnd[4] = {0, 1, 2, 0xffffffff};
    for (int i = 0; i < 8 && c->vs[i].slot; i++) {
        int id = UR_MOCKS + c->vs[i].slot / 4;
        ur_pops[id] = c->vs[i].pops;
        ur_nargs[id] = c->vs[i].nargs;
        ur_answer[id] = c->vs[i].answer == UR_RND ? rnd[round & 3] : c->vs[i].answer;
    }
    ur_on_call = c->on_call;
    ur_npatch = 0;
    for (int i = 0; i < 10 && c->mocks[i].addr; i++) {
        const struct ur_mock *m = &c->mocks[i];
        ur_pops[i] = m->pops;
        ur_nargs[i] = m->nargs;
        ur_answer[i] = m->answer == UR_RND ? rnd[(round + i) & 3] : m->answer;
        ur_who[i] = m->addr;
        ur_cdecl[i] = (m->kind & UR_CDECLK) != 0;
        struct ur_patch *p = &ur_patches[ur_npatch++];
        p->at = game_at(m->addr);
        if (m->kind & UR_SLOTK) {
            p->len = 4;
            memcpy(p->saved, p->at, 4);
            U32(p->at, 0) = (uint32_t)(uintptr_t)(ur_entries + i * 10);
        } else {
            p->len = 5;
            memcpy(p->saved, p->at, 5);
            code_put_rel32(p->at, 0xe9, (uint32_t)(uintptr_t)(ur_entries + i * 10));
        }
    }
}

static void ur_uninstall(void) {
    while (ur_npatch > 0) {
        struct ur_patch *p = &ur_patches[--ur_npatch];
        memcpy(p->at, p->saved, p->len);
    }
}

// The game's globals a case names: saved, put back, and compared (a word pointing into the scratch object by its
// offset).
static uint32_t ur_gtotal(const struct ur_case *c) {
    uint32_t t = 0;
    for (int i = 0; i < 6 && c->globals[i].size; i++) t += c->globals[i].size;
    return t;
}
static void ur_gcopy(const struct ur_case *c, uint8_t *buf, int out) {
    uint32_t off = 0;
    for (int i = 0; i < 6 && c->globals[i].size; i++) {
        uint8_t *g = game_at(c->globals[i].addr);
        if (out) memcpy(buf + off, g, c->globals[i].size);
        else memcpy(g, buf + off, c->globals[i].size);
        off += c->globals[i].size;
    }
}

// Words a and b, each normalized against its own run's object: equal?
static int ur_same(uint32_t x, uint32_t y) {
    if (x == y) return 1;
    uintptr_t o = ur_obj;
    ur_obj = (uintptr_t)ur_a;
    uint32_t nx = ur_norm(x);
    ur_obj = (uintptr_t)ur_b;
    uint32_t ny = ur_norm(y);
    ur_obj = o;
    return nx == ny && (nx & 0xf0000000u) == TAG_OBJ;
}

static void ur_check(const struct ur_case *c, void *orig, void *ours, struct hook_stats *s) {
    uint32_t size = c->objsize ? c->objsize : 0x1000;
    if (!ur_room(size)) return;
    uint32_t gtotal = ur_gtotal(c);
    uint8_t *gsave = gtotal ? malloc(gtotal) : NULL, *gafter = gtotal ? malloc(gtotal) : NULL;
    if (gtotal) ur_gcopy(c, gsave, 1);
    for (int round = 0; round < 4; round++) {
        struct ur_ctx xa, xb;
        ur_fill(c, ur_a, size, &xa, round);
        ur_fill(c, ur_b, size, &xb, round);
        ur_objsize = size;
        ur_install(c, round);
        ur_stack_bytes = c->flags & UR_STACK4 ? 4 : 16;
        // The original's run.
        ur_obj = (uintptr_t)ur_a;
        if (c->setup) c->setup(&xa);
        ur_side = 0, ur_log_n[0] = 0;
        uint32_t ret_a = uirec_call(orig, xa.ecx, xa.args), pop_a = uirec_popped;
        ret_a = ur_norm(ret_a);
        if (gtotal) ur_gcopy(c, gafter, 1), ur_gcopy(c, gsave, 0);
        // Ours.
        ur_obj = (uintptr_t)ur_b;
        if (c->setup) c->setup(&xb);
        ur_side = 1, ur_log_n[1] = 0;
        uint32_t ret_b = uirec_call(ours, xb.ecx, xb.args), pop_b = uirec_popped;
        ret_b = ur_norm(ret_b);
        ur_uninstall();
        const char *what = NULL;
        char buf[200];
        if (pop_a != pop_b) snprintf(buf, sizeof buf, "popped %u, ours %u", pop_a, pop_b), what = buf;
        else if (!(c->flags & UR_VOID) && ret_a != ret_b)
            snprintf(buf, sizeof buf, "answer 0x%x, ours 0x%x", ret_a, ret_b), what = buf;
        else if (ur_log_n[0] != ur_log_n[1])
            snprintf(buf, sizeof buf, "%d calls, ours %d", ur_log_n[0], ur_log_n[1]), what = buf;
        for (int i = 0; !what && i < ur_log_n[0]; i++)
            if (memcmp(&ur_log_buf[0][i], &ur_log_buf[1][i], sizeof(struct ur_rec))) {
                const struct ur_rec *p = &ur_log_buf[0][i], *q = &ur_log_buf[1][i];
                snprintf(buf, sizeof buf, "call %d: 0x%x(this 0x%x, 0x%x 0x%x 0x%x 0x%x), ours 0x%x(this 0x%x, 0x%x 0x%x 0x%x 0x%x)",
                         i, p->who, p->ecx, p->arg[0], p->arg[1], p->arg[2], p->arg[3], q->who, q->ecx, q->arg[0], q->arg[1],
                         q->arg[2], q->arg[3]);
                what = buf;
            }
        for (uint32_t k = 0; !what && k + 4 <= size; k += 4)
            if (!ur_same(U32(ur_a, k), U32(ur_b, k)))
                snprintf(buf, sizeof buf, "object +0x%x: 0x%x, ours 0x%x", k, U32(ur_a, k), U32(ur_b, k)), what = buf;
        uint32_t off = 0;
        for (int i = 0; i < 6 && c->globals[i].size; i++) {
            uint8_t *g = game_at(c->globals[i].addr);
            uint32_t n = c->globals[i].size;
            for (uint32_t k = 0; !what && k < n; k += 4) {
                uint32_t x = 0, y = 0;
                memcpy(&x, gafter + off + k, n - k < 4 ? n - k : 4);
                memcpy(&y, g + k, n - k < 4 ? n - k : 4);
                if (!ur_same(x, y))
                    snprintf(buf, sizeof buf, "global 0x%x: 0x%x, ours 0x%x", c->globals[i].addr + k, x, y), what = buf;
            }
            off += n;
        }
        if (gtotal) ur_gcopy(c, gsave, 0);
        s->calls++;
        if (what) {
            hooks_mismatch(s, " (round %d): %s", round, what);
            break;
        }
    }
    free(gsave), free(gafter);
}

// ---- The functions ----------------------------------------------------------------------------------------------------

// The recorders' entries are hooked like the screens' (the trampoline kept for the sweep), named by their address.
#define UR_HOOK(addr, name, ...)                                                                                    \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, \
     &(void *){0}, &(struct hook_stats){"uirec " #addr}}
#define UR_HOOK_CALL(addr, name, ...)                                                                               \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, \
     &(void *){0}, &(struct hook_stats){"uirec " #addr}, 0, 1}
#define LONE_RET 0xc3, 0x90, 0x90, 0x90, 0x90
#define RET4 0xc2, 0x04, 0x00, 0x90, 0x90
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

typedef uint32_t(UR_THIS *th0)(void *);
typedef uint32_t(UR_THIS *th1)(void *, uint32_t);
typedef uint32_t(UR_THIS *th2)(void *, uint32_t, uint32_t);
typedef uint32_t(UR_THIS *th3)(void *, uint32_t, uint32_t, uint32_t);
typedef uint32_t(UR_THIS *th4)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
typedef uint32_t(UR_CDECL *cd0)(void);
typedef uint32_t(UR_CDECL *cd1)(uint32_t);

// ---- Code found after padding ---------------------------------------------------------------------------------------
//
// Starts that tools/coverage.py finds only by the padding in front of them (nothing calls them, no table holds their
// address, or only a push or jump of another unreferenced or start-up function does), checked here like the rest.
typedef uint32_t(UR_STD *st4)(uint32_t, uint32_t, uint32_t, uint32_t);
typedef uint32_t(UR_CDECL *cd2)(uint32_t, uint32_t);
// 0x4041e0 (the MCI window's close, never reached: its vtable slot holds 0x404310's caller instead): the device at 0xa14
// closed (0x5ffdb0), then the window (0x5d4e40), whose answer is left in eax.
static uint32_t UR_THIS mciwin_close_g(uint8_t *w) {
    ((ur_th0)game_at(0x5ffdb0))(w + 0xa14);
    return ((th0)game_at(0x5d4e40))(w);
}
// 0x408410 (basewin.c's unreferenced loader): the script section 0x682830 of the file named at 0x682824 opened
// (0x5fd550; non-zero, left in eax, ends it), a line read (0x5fd570), the count read (0x5fd740) into 0x6eee60, then for
// each entry (the count read again each time) a line read and its text (0x9b7d00) copied (0x645460) into the 32-byte
// row at 0x6a7528; the section closed (0x5fd530), whose answer is left in eax.
static uint32_t UR_CDECL invert_list_load(void) {
    uint32_t r = ((cd2)game_at(0x5fd550))(game_va(0x682830), game_va(0x682824));
    if (r) return r;
    ((cd0)game_at(0x5fd570))();
    int32_t *count = (int32_t *)game_at(0x6eee60);
    *count = (int32_t)((cd0)game_at(0x5fd740))();
    for (int32_t i = 0; i < *count; i++) {
        ((cd0)game_at(0x5fd570))();
        ((cd2)game_at(0x645460))(game_va(0x6a7528) + 0x20 * (uint32_t)i, *(uint32_t *)game_at(0x9b7d00));
    }
    return ((cd0)game_at(0x5fd530))();
}
// 0x4210f0 (a destructor's jump, reached from the unwind funclets 0x650f96...): on to 0x617020 with the same object.
static uint32_t UR_THIS jump_617020(void *o) { return ((th0)game_at(0x617020))(o); }
// 0x456100 (the art cache's element destructor, statinit_list.h's SI_VEC rows): on to 0x616c60.
static uint32_t UR_THIS jump_616c60(void *o) { return ((th0)game_at(0x616c60))(o); }
// 0x4219d0 (BattleWin's atexit handler): its destructor (0x422ed0) on the window 0x6eeed8.
static uint32_t UR_CDECL battlewin_atexit_g(void) { return ((th0)game_at(0x422ed0))(game_at(0x6eeed8)); }
// 0x422eb0 and 0x422ec0 (BattleWin's timer callbacks): the window's mode handed back (release_iface_mode, 0x45d380).
static uint32_t UR_CDECL battlewin_timer_g(void) { return ((th0)game_at(0x45d380))(game_at(0x6eeed8)); }
// 0x422ed0 (BattleWin's destructor): its Time at 8 taken down (0x616200).
static uint32_t UR_THIS battlewin_dtor_g(uint8_t *bw) { return ((th0)game_at(0x616200))(bw + 8); }
// 0x4289c0 (the credits' close, unreferenced): the Model at 0x2d44 closed (0x616780), the window closed (0x5d4e40), and
// the Buffer part at 0x21f8 cleared by its slot 0x168, whose answer is left in eax.
static uint32_t UR_THIS credits_close_g(uint8_t *w) {
    ((ur_th0)game_at(0x616780))(w + 0x2d44);
    ((ur_th0)game_at(0x5d4e40))(w);
    return UI_VCALL(uint32_t(UR_THIS *)(void *), w + 0x21f8, 0x168);
}
// 0x428dc0 (the credits' step's second entry, unreferenced): the scroll at 0xa14 moved on by one, then the step (0x428c00).
static uint32_t UR_THIS credits_step_2_g(uint8_t *w) {
    U32(w, 0xa14)++;
    return ((th0)game_at(0x428c00))(w);
}
// 0x43efe0 (DiploPop's atexit handler): its destructor (0x440d50) on the window 0x733990.
static uint32_t UR_CDECL diplopop_atexit_g(void) { return ((th0)game_at(0x440d50))(game_at(0x733990)); }
// 0x43f0f0 (DiploPop's reset, unreferenced): its two Times at 0xa98 and 0xac0 stopped (0x616730), its slot 8 called,
// the window closed (0x5d4e40, its answer left in eax), the speaker 0xa94 set to -1, 0x20b0 to 0 and 0x2154 to 1.
static uint32_t UR_THIS diplopop_reset_g(uint8_t *w) {
    ((ur_th0)game_at(0x616730))(w + 0xa98);
    ((ur_th0)game_at(0x616730))(w + 0xac0);
    UI_VCALL(void(UR_THIS *)(void *), w, 8);
    uint32_t r = ((th0)game_at(0x5d4e40))(w);
    U32(w, 0xa94) = 0xffffffff, U32(w, 0x20b0) = 0, U32(w, 0x2154) = 1;
    return r;
}
// 0x447d10 (a sound class's jump to its own slot 0x1c, unreferenced): `mov eax, [ecx]; jmp [eax+0x1c]`, every argument
// passed on as it stands, so it is written as that jump (the slot's arguments are not known).
void uirec_slot_1c(void);
__asm__(".text\nuirec_slot_1c:\n  movl (%ecx), %eax\n  jmp *0x1c(%eax)\n");
// 0x448290 (the bank's destructor, statinit_list.h's SI_ONE for 0x749cf8): its 0x61 records of 0x6c bytes taken down
// by the vector destructor iterator (0x6456e4) with the record destructor 0x4482c0.
static uint32_t UR_THIS bank_dtor_g(void *bank) {
    return ((st4)game_at(0x6456e4))((uint32_t)(uintptr_t)bank, 0x6c, 0x61, game_va(0x4482c0));
}
// 0x4482d0 (the FxWave constructor, unreferenced but by the static initializer that never calls it): the base (0x4c66e0)
// built and the vtable 0x66b7a4 set.
static void *UR_THIS fxwave_ctor_g(uint8_t *o) {
    ((ur_th0)game_at(0x4c66e0))(o);
    U32(o, 0) = game_va(0x66b7a4);
    return o;
}
// 0x453a20 (artload.c's faction-art pointer table, unreferenced): 0x76e590's 192 words, eight blocks of 0x65c bytes from
// 0x78e978, each eight groups 0x84 apart of three pointers 0x2c apart; the word past the table left in eax.
static uint32_t UR_CDECL art_table_g(void) {
    uint32_t *p = (uint32_t *)game_at(0x76e590), *end = (uint32_t *)game_at(0x76e890);
    for (uint32_t block = 0; p < end; block += 0x65c)
        for (uint32_t group = 0; group < 0x420; group += 0x84)
            for (int k = 0; k < 3; k++) *p++ = game_va(0x78e978) + block + group + 0x2c * (uint32_t)k;
    return (uint32_t)(uintptr_t)p;
}
// 0x479900 (multiwin.c's unreferenced layout helper): the panel's rectangle at 0xa38 set to (0, 0, 0x8a, h), h being
// seven lines (0x1158) plus the font's 0x1100 and the gap 0x11b4, and in a network game (0x93f660) the clock line's
// 0x112c, the gap again and 14 more; the redraw flags 0x939ed8 given 0x40, and left in eax.
static uint32_t UR_THIS multiwin_layout_g(uint8_t *w) {
    uint32_t gap = U32(w, 0x11b4);
    uint32_t h = U32(w, 0x1158) * 7 + U32(w, 0x1100) + gap;
    if (*(uint32_t *)game_at(0x93f660)) h += U32(w, 0x112c) + gap + 0xe;
    U32(w, 0xa38) = 0, U32(w, 0xa3c) = 0, U32(w, 0xa40) = 0x8a, U32(w, 0xa44) = h;
    return *(uint32_t *)game_at(0x939ed8) |= 0x40;
}
// 0x46fb20 (MapWin's, unreferenced): the caption built in the string buffer 0x9b86a0 from the label set (0x9b90d8,
// 0x6169a0) entry at the art table's 0x400 (window flag 0x40000000 at 0x1dd70) or 0x404, and set on the window's Win
// part (0x5edf50), whose answer is left in eax.
static uint32_t UR_THIS mapwin_caption_g(uint8_t *w) {
    char *buf = (char *)game_at(0x9b86a0);
    buf[0] = 0;
    uint8_t *t = *(uint8_t **)game_at(0x9b90f8);
    uint32_t which = U32(w, 0x1dd70) & 0x40000000 ? U32(t, 0x400) : U32(t, 0x404);
    uint32_t label = ((th1)game_at(0x6169a0))(game_at(0x9b90d8), which);
    ((cd2)game_at(0x645470))(game_va(0x9b86a0), label);
    uint8_t *win = w + ((int32_t *)(uintptr_t)U32(w, 0))[1];
    return ((th1)game_at(0x5edf50))(win, game_va(0x9b86a0));
}
static void UR_THIS nothing_20(void *t, int a, int b, int c, int d, int e) { (void)t, (void)a, (void)b, (void)c, (void)d, (void)e; }

// ---- Slot stubs ---------------------------------------------------------------------------------------------------
//
// The screens' and the sound classes' virtual slots that do nothing (a bare `ret` or `ret n`, padded), answer a
// constant, or touch one field.
static void UR_THIS nothing_0(void *t) { (void)t; }
static void UR_THIS nothing_4(void *t, int a) { (void)t, (void)a; }
static void UR_THIS nothing_8(void *t, int a, int b) { (void)t, (void)a, (void)b; }
static void UR_THIS nothing_12(void *t, int a, int b, int c) { (void)t, (void)a, (void)b, (void)c; }
static int UR_THIS zero_0(void *t) { return (void)t, 0; }
static int UR_THIS zero_4(void *t, int a) { return (void)t, (void)a, 0; }
static int UR_THIS zero_8(void *t, int a, int b) { return (void)t, (void)a, (void)b, 0; }
static int UR_THIS zero_12(void *t, int a, int b, int c) { return (void)t, (void)a, (void)b, (void)c, 0; }
static int UR_THIS zero_16(void *t, int a, int b, int c, int d) { return (void)t, (void)a, (void)b, (void)c, (void)d, 0; }
static int UR_THIS one_0(void *t) { return (void)t, 1; }
static int UR_THIS one_8(void *t, int a, int b) { return (void)t, (void)a, (void)b, 1; }
static void *UR_THIS self_0(void *t) { return t; }
static int UR_THIS arg_4(void *t, int a) { return (void)t, a; }

// 0x404210 and 0x404200, the MCI window's slots (its vtable 0x669458): its virtual slot 0xe8 (Win's show-all), then 1
// (two arguments ignored), or that slot's answer.
static int UR_THIS show_one_8(void *t, int a, int b) {
    (void)a, (void)b;
    UI_VCALL(void(UR_THIS *)(void *), t, 0xe8);
    return 1;
}
static uint32_t UR_THIS show_0(void *t) { return UI_VCALL(th0, t, 0xe8); }

// 0x404290: 0x5d56b0 (thiscall, one argument) given 0.
static void UR_THIS push0_5d56b0(void *t) { ((th1)game_at(0x5d56b0))(t, 0); }

// The sound classes' small slots (sound.c's objects): the "playing" and "looping" bytes at 0x6c and 0x6d, the counter at
// 0x58, three getters, the low bit of 0x40 spread over the word, and the part at 0x3c asked through its slot 0x60.
static void UR_THIS sound_set_6c(uint8_t *s) { s[0x6c] = 1; }
static void UR_THIS sound_clear_6c(uint8_t *s) { s[0x6c] = 0; }
static void UR_THIS sound_set_6d(uint8_t *s) { s[0x6d] = 1; }
static void UR_THIS sound_clear_6d(uint8_t *s) { s[0x6d] = 0; }
// (0x447be0 leaves the flag in al, which no caller reads)
static void UR_THIS sound_set_6c_once(uint8_t *s) {
    if (!s[0x6c]) s[0x6c] = 1;
}
static void UR_THIS sound_count_58(uint8_t *s) { U32(s, 0x58)++; }
static uint32_t UR_THIS sound_get_48(uint8_t *s) { return U32(s, 0x48); }
static uint32_t UR_THIS sound_get_44(uint8_t *s) { return U32(s, 0x44); }
static uint32_t UR_THIS sound_get_50(uint8_t *s) { return U32(s, 0x50); }
static int32_t UR_THIS sound_flag_40(uint8_t *s) { return -(int32_t)(U32(s, 0x40) & 1); }
static uint32_t UR_THIS sound_part_60(uint8_t *s) {
    void *part = *(void **)(s + 0x3c);
    return part ? UI_VCALL(th0, part, 0x60) : 0;
}

// ---- Thunks -------------------------------------------------------------------------------------------------------
//
// A virtual table's entry for a part of an object reached through its virtual base (`sub ecx, [ecx-4]`, the
// displacement word before the part, or [ecx-0x448] for the Buffer side of such a part) or at a fixed offset (`sub
// ecx, 0x444`, a GraphicWin's Buffer), then a jump to the class's method; a lone jump; or an atexit handler's
// `mov ecx, object; jmp destructor`. The methods are called by the game's address with the arguments the jump
// passed on.
#define THUNK_THIS(p, vb, k) ((uint8_t *)(p) - ((vb) ? *(int32_t *)((uint8_t *)(p) - (vb)) : 0) - (k))
#define THUNK_0(name, vb, k, to) \
    static uint32_t UR_THIS name(void *p) { return ((th0)game_at(to))(THUNK_THIS(p, vb, k)); }
#define THUNK_1(name, vb, k, to) \
    static uint32_t UR_THIS name(void *p, uint32_t a) { return ((th1)game_at(to))(THUNK_THIS(p, vb, k), a); }
#define THUNK_2(name, vb, k, to)                                  \
    static uint32_t UR_THIS name(void *p, uint32_t a, uint32_t b) { \
        return ((th2)game_at(to))(THUNK_THIS(p, vb, k), a, b);      \
    }
#define THUNK_4(name, vb, k, to)                                                          \
    static uint32_t UR_THIS name(void *p, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { \
        return ((th4)game_at(to))(THUNK_THIS(p, vb, k), a, b, c, d);                        \
    }
#define THUNK(name, vb, k, to, n) THUNK_##n(name, vb, k, to)
#define FIXED(name, obj, to, n) \
    static uint32_t UR_CDECL name(void) { return ((th0)game_at(to))(game_at(obj)); }
FIXED(thunk_402f30, 0x6a7090, 0x4c67c0, 0)  // mov ecx, 0x6a7090; jmp 0x4c67c0
THUNK(thunk_404420, 0x0, 0x444, 0x4042b0, 0)
THUNK(thunk_404430, 0x0, 0x444, 0x4043a0, 1)
THUNK(thunk_404b00, 0x0, 0x0, 0x604ab0, 0)
THUNK(thunk_406f50, 0x4, 0x0, 0x406f60, 1)
THUNK(thunk_406ff0, 0x4, 0x0, 0x60e220, 0)
THUNK(thunk_407000, 0x4, 0x0, 0x60e320, 2)
THUNK(thunk_407010, 0x4, 0x0, 0x60e4a0, 2)
THUNK(thunk_407020, 0x4, 0x0, 0x60de10, 2)
THUNK(thunk_407030, 0x4, 0x0, 0x60e020, 1)
THUNK(thunk_407040, 0x4, 0x0, 0x60e1e0, 2)
THUNK(thunk_407050, 0x4, 0x0, 0x60e300, 1)
THUNK(thunk_407060, 0x448, 0x444, 0x406f60, 1)
THUNK(thunk_407080, 0x4, 0xa18, 0x406f60, 1)
THUNK(thunk_407090, 0x4, 0x0, 0x60d1f0, 4)
THUNK(thunk_4070a0, 0x4, 0xa18, 0x60e220, 0)
THUNK(thunk_4070b0, 0x0, 0x444, 0x406b40, 1)
THUNK(thunk_4070c0, 0x0, 0x444, 0x406f20, 1)
THUNK(thunk_4070d0, 0x0, 0x444, 0x406bd0, 1)
THUNK(thunk_4070e0, 0x0, 0x444, 0x4068e0, 1)
THUNK(thunk_407150, 0x4, 0x0, 0x613220, 0)
THUNK(thunk_407160, 0x4, 0x0, 0x613260, 1)
THUNK(thunk_407170, 0x4, 0x0, 0x612e00, 0)
THUNK(thunk_407180, 0x4, 0x0, 0x612fc0, 1)
THUNK(thunk_407190, 0x4, 0x0, 0x612b80, 2)
THUNK(thunk_4071a0, 0x4, 0x0, 0x612ae0, 2)
THUNK(thunk_4071b0, 0x4, 0x0, 0x612e80, 2)
THUNK(thunk_4071c0, 0x4, 0x0, 0x612c20, 2)
THUNK(thunk_4071d0, 0x4, 0x0, 0x612f10, 2)
THUNK(thunk_4071e0, 0x4, 0x0, 0x612f60, 2)
THUNK(thunk_4071f0, 0x4, 0x0, 0x612ed0, 2)
THUNK(thunk_407200, 0x4, 0x0, 0x612f40, 2)
THUNK(thunk_407210, 0x4, 0x0, 0x612cc0, 1)
THUNK(thunk_407220, 0x4, 0x0, 0x612d60, 2)
THUNK(thunk_407230, 0x4, 0x0, 0x612ef0, 2)
THUNK(thunk_407240, 0x4, 0x0, 0x612f80, 2)
THUNK(thunk_407250, 0x4, 0x0, 0x612fa0, 2)
THUNK(thunk_407260, 0x4, 0x0, 0x6130e0, 1)
THUNK(thunk_407270, 0x4, 0x0, 0x613180, 0)
THUNK(thunk_4072b0, 0x4, 0x0, 0x612fe0, 4)
THUNK(thunk_4072c0, 0x4, 0xa18, 0x612e00, 0)
THUNK(thunk_4083a0, 0x0, 0x444, 0x408080, 1)
THUNK(thunk_421870, 0x4, 0x0, 0x46eb90, 0)
THUNK(thunk_421880, 0x4, 0x0, 0x46b1d0, 0)
THUNK(thunk_421890, 0x4, 0x0, 0x46fa00, 2)
THUNK(thunk_4218a0, 0x4, 0x0, 0x46f880, 0)
THUNK(thunk_4218b0, 0x4, 0x0, 0x46f000, 2)
THUNK(thunk_4218c0, 0x4, 0x0, 0x46eba0, 2)
THUNK(thunk_4218d0, 0x4, 0x0, 0x46ed30, 2)
THUNK(thunk_4218e0, 0x4, 0x0, 0x46eff0, 2)
THUNK(thunk_4218f0, 0x4, 0x0, 0x46ebe0, 2)
THUNK(thunk_421900, 0x4, 0x0, 0x46ec10, 2)
THUNK(thunk_421910, 0x4, 0x0, 0x46ebd0, 2)
THUNK(thunk_421920, 0x4, 0x0, 0x46f700, 2)
THUNK(thunk_421930, 0x4, 0x0, 0x46f8c0, 1)
THUNK(thunk_421940, 0x4, 0x0, 0x46f660, 2)
THUNK(thunk_421950, 0x448, 0x444, 0x421830, 1)
FIXED(thunk_4243c0, 0x6fec80, 0x428550, 0)  // mov ecx, 0x6fec80; jmp 0x428550
FIXED(thunk_428770, 0x703e30, 0x4c67c0, 0)  // mov ecx, 0x703e30; jmp 0x4c67c0
THUNK(thunk_428f80, 0x0, 0x444, 0x428e60, 1)
FIXED(thunk_428fb0, 0x703ea0, 0x432290, 0)  // mov ecx, 0x703ea0; jmp 0x432290
THUNK(thunk_432830, 0x0, 0x444, 0x432770, 1)
THUNK(thunk_4406f0, 0x0, 0x0, 0x5ee280, 0)
THUNK(thunk_445120, 0x0, 0x444, 0x445080, 1)
THUNK(thunk_4482c0, 0x0, 0x0, 0x4c67c0, 0)
THUNK(thunk_4483c0, 0x0, 0x0, 0x4c7670, 0)
THUNK(thunk_47a760, 0x0, 0x444, 0x47a6c0, 1)
FIXED(thunk_47a790, 0x805338, 0x47ada0, 0)  // mov ecx, 0x805338; jmp 0x47ada0
FIXED(thunk_47a7c0, 0x7fff80, 0x47ada0, 0)  // mov ecx, 0x7fff80; jmp 0x47ada0
THUNK(thunk_47afe0, 0x0, 0x444, 0x47ad70, 1)

// ---- Static initializers of the screens' objects ---------------------------------------------------------------------
//
// The C runtime's start-up table runs these before WinMain (statinit.c has the rest, in its four shapes; these four lie
// in the blocks it left out): the constructor on the global object, then atexit with the handler (a thunk above).
#define INIT_ONE(name, obj, ctor, handler)                     \
    static uint32_t UR_CDECL name(void) {                      \
        ((th0)game_at(ctor))(game_at(obj));                    \
        return ((cd1)game_at(0x645398))(game_va(handler));     \
    }
INIT_ONE(init_402f10, 0x6a7090, 0x4c66e0, 0x402f30)  // the menu bar's Wave
INIT_ONE(init_4243a0, 0x6fec80, 0x428620, 0x4243c0)  // the Planetary Council's window (councwin)
INIT_ONE(init_428750, 0x703e30, 0x4c66e0, 0x428770)  // the credits' Wave
INIT_ONE(init_428f90, 0x703ea0, 0x428fc0, 0x428fb0)  // the Datalinks

// ---- Set-ups ----------------------------------------------------------------------------------------------------------

// The displacement words a virtual-base thunk reads (at this-4 and this-0x448), one per round.
static void su_vb(struct ur_ctx *c) {
    uint32_t d = 0x40 + (uint32_t)c->round * 8;
    U32(c->obj, 0x1800 - 4) = d;
    U32(c->obj, 0x1800 - 0x448) = d + 0x10;
}
// 0x448340's part at 0x3c: none in the even rounds, an object with the stand-in table in the odd ones.
static void su_part_3c(struct ur_ctx *c) {
    U32(c->obj, 0x3c) = c->round & 1 ? (uint32_t)(uintptr_t)(c->obj + 0x100) : 0;
    U32(c->obj, 0x100) = (uint32_t)(uintptr_t)ur_vtable;
}

// 0x44cb40's word holds an old index, and the index is negative in one round.
static void su_menu_index(struct ur_ctx *c) {
    static const uint32_t v[4] = {0, 0xffffffff, 7, 1};
    c->args[0] = v[c->round & 3];
    U32(game_at(0x7591ac), 0) = 0x55;
}
// 0x447be0's flag clear in the even rounds.
static void su_flag_6c(struct ur_ctx *c) { c->obj[0x6c] = (uint8_t)(c->round & 1); }

// The main interface's forwarders find the sub interface in front through the mode stack; the set-up points it at the
// scratch object, or holds the input (round 3) or leaves no sub interface (round 2).
static void su_mi_fwd(struct ur_ctx *c) {
    U32(game_at(0x68f21c), 0) = c->round == 3;
    U32(game_at(0x7d392c), 0) = 2;
    U32(game_at(0x7ae778), 8) = 5;
    U32(game_at(0x7ae7f0), 20) = c->round == 2 ? 0 : (uint32_t)(uintptr_t)c->obj;
    for (int i = 0; i < 4; i++) c->args[i] = 0x100 * c->round + 7 * i;
}
#define MI_FWD(addr, isvoid, slot, n)                                                                   \
    {addr, (isvoid) | UR_RAWECX, 0, 0, su_mi_fwd, {{0}}, {{slot, 4 * (n), n, UR_RND}},                  \
     {{0x68f21c, 4}, {0x7d392c, 4}, {0x7ae778, 12}, {0x7ae7f0, 24}}}
static void su_args(struct ur_ctx *c) {
    for (int i = 0; i < 4; i++) c->args[i] = 0x40 * c->round + 3 * i + 1;
}
// The bubble reads a word of the object 0x9b90f8 points at: the scratch object, whose word 0xc4c is set.
static void su_bubble(struct ur_ctx *c) {
    su_args(c);
    U32(game_at(0x9b90f8), 0) = (uint32_t)(uintptr_t)c->obj;
    U32(c->obj, 0xc4c) = 0x1234 + (uint32_t)c->round;
}
static void su_mi_clock(struct ur_ctx *c) {
    c->args[0] = (uint32_t)c->round % 3;
    U32(c->obj, 0x216f0) = c->round == 1 ? 0xffffffff : 6;
    for (int i = 0; i < 8; i++) U32(c->obj, 0xde0 + 4 * i) = (uint32_t)(10 * i + c->round);
}
// The hot spot lookup writes its kind; 5 in rounds 0 and 2.
static void oc_kind(int n, uint32_t who, const uint32_t *args) {
    (void)n;
    if (who == 0x5fab00) *(int32_t *)(uintptr_t)args[2] = (int32_t)(args[0] & 0x40 ? 4 : 5);
}
// The Datalinks' text id is read into two words of the scratch object.
static void su_dl_parse(struct ur_ctx *c) {
    c->args[0] = (uint32_t)(uintptr_t)(c->obj + 0x200);
    memcpy(c->obj + 0x200, "123456", 7);
    c->args[1] = (uint32_t)(uintptr_t)(c->obj + 0x100);
    c->args[2] = (uint32_t)(uintptr_t)(c->obj + 0x104);
}
// The Datalinks' history (at 0x29e4, its count at 0x2a34, the list-filling word at 0x2a38): ids made of a category
// and an entry, empty, one long, the last id the argument's, and full; the list's virtual base 0x200 on.
static void su_dl_history(struct ur_ctx *c) {
    static const uint32_t count[4] = {0, 1, 7, 20};
    U32(c->obj, 0x2a34) = count[c->round];
    U32(c->obj, 0x2a38) = 0;
    for (int i = 0; i < 20; i++) U32(c->obj, 0x29e4 + 4 * i) = (uint32_t)(10000 * (i % 16) + 3 * i + c->round);
    c->args[0] = 6, c->args[1] = 3 * 6 + c->round;
    if (c->round == 2) c->args[0] = 0, c->args[1] = 0;  // differs from history[6] = 18 + 2
    if (c->round == 1) U32(c->obj, 0x2a38) = 1;
    U32(c->obj, 0x29dc) = 7;
    U32(c->obj, 0xf628) = (uint32_t)(uintptr_t)(c->obj + 0x40);
    U32(c->obj, 0x44) = 0x200;
    U32(c->obj, 0xf628 + 0x200) = (uint32_t)(uintptr_t)ur_vtable;
}
// The debug viewer works only with the debug word set (odd rounds); its StringBox is at 0x130b4.
static void su_dl_debug(struct ur_ctx *c) {
    U32(game_at(0x7d3930), 0) = c->round & 1;
    U32(c->obj, 0x130b4) = (uint32_t)(uintptr_t)ur_vtable;
    c->args[0] = 0x111 + (uint32_t)c->round, c->args[1] = 0x222;
}
// The base screen's Scrolls: the facility list's id 1 and the supported units' id 2, or another id.
static void su_bw_scroll(struct ur_ctx *c) {
    c->args[0] = (uint32_t)c->round % 3;
    c->args[1] = 5 + (uint32_t)c->round;
}
static void su_bw_iface(struct ur_ctx *c) {
    su_args(c);
    U32(c->obj, 0xa14) = (uint32_t)(uintptr_t)ur_vtable;
}
// The Hall of Fame: each entry's first byte set, the file argument and the read flag varied.
#define FAME_IO                                                                                          \
    {{0x645646, 0, 2, UR_CDECLK, UR_RND}, {0x64603f, 0, 4, UR_CDECLK, UR_RND},                         \
     {0x646178, 0, 4, UR_CDECLK, UR_RND}, {0x645598, 0, 1, UR_CDECLK, UR_RND}}
static void su_fame(struct ur_ctx *c) {
    for (uint32_t k = 0; k < FAME_SIZE; k++) *(uint8_t *)game_at(FAME + k) = (uint8_t)(k * 7 + 1);
    U32(game_at(FAME_READ), 0) = 0x55;
    c->args[0] = 0x1000 + (uint32_t)c->round, c->args[1] = (uint32_t)c->round & 1;
}
// The caption: left, right or centred by the style (both bits in round 3); in rounds 1 and 2 of every other turn the
// world map's window and no text, which draw nothing.
static void su_caption(struct ur_ctx *c) {
    static const uint32_t style[4] = {0x10000, 0x40000, 0x2000, 0x50000};
    uint8_t *w = c->obj;
    c->args[0] = (uint32_t)(uintptr_t)w;
    memcpy(w + 0x300, "Caption", 8);
    int odd = U32(game_at(0x9a64d4), 0) & 1;
    c->args[1] = c->round == 2 && odd ? 0 : (uint32_t)(uintptr_t)(w + 0x300);
    c->args[2] = (uint32_t)(uintptr_t)(w + 0x800);
    U32(w, 0x9dc) = (uint32_t)(uintptr_t)(w + 0x400);
    U32(w, 0x9e8) = (uint32_t)(uintptr_t)(w + 0x480);
    U32(w, 0x98) = style[c->round];
    if (c->round == 1 && odd) c->args[0] = (uint32_t)(uintptr_t)game_at(0x8e9f60);  // the world map's window: none
}
static void su_vb3280(struct ur_ctx *c) {
    su_args(c);
    U32(c->obj, 0x3280) = (uint32_t)(uintptr_t)(c->obj + 0x40);
    U32(c->obj, 0x44) = 0x200;
    U32(c->obj, 0x3480) = (uint32_t)(uintptr_t)ur_vtable;
}
static void su_centre(struct ur_ctx *c) {
    c->args[0] = (uint32_t)(uintptr_t)(c->obj + 0x100);
    U32(c->obj, 0x110) = 7 + 5 * (uint32_t)c->round, U32(c->obj, 0x114) = 100 - 40 * (uint32_t)c->round;
    c->args[1] = (uint32_t)(c->round & 1 ? -3 : 30);
}
static void su_pair(struct ur_ctx *c) {
    static const uint32_t k[4] = {0, 3, 9, 20};
    c->args[0] = k[c->round];
}
static void su_hide_406860(struct ur_ctx *c) {
    U32(c->obj, 0xaa8) = c->round & 1;
    U32(c->obj, 0xa9c) = 0x77;
}
// Squares across the map, its edges and one off it (the real map, which the function only reads).
static void su_land_near(struct ur_ctx *c) {
    int w = (int)U32(game_at(0x949870), 0), h = (int)U32(game_at(0x949874), 0);
    int turn = (int)U32(game_at(0x9a64d4), 0) + 1;
    int x[4] = {(turn * 7) % (w ? w : 1), 0, w - 1, -1}, y[4] = {(turn * 3) % (h ? h : 1), h / 2, h - 1, 4};
    c->args[0] = (uint32_t)x[c->round], c->args[1] = (uint32_t)y[c->round];
}
#define CUT(addr, su) {addr, UR_VOID | UR_RAWECX, 0, 0, su, {{0x5de580, 8, 2, 0, UR_RND}, {0x5e39a0, 28, 7, 0, UR_RND}}}
// 0x450fb0's quarter k is the round, its keys flag every other round.
static void su_cut_quarter(struct ur_ctx *c) {
    su_args(c);
    c->args[3] = (uint32_t)c->round, c->args[4] = (uint32_t)c->round & 1;
}
static void su_help_box(struct ur_ctx *c) {
    su_args(c);
    U32(game_at(0x7591b0), 0) = 0x5000 + (uint32_t)c->round;
}
// The popup's flag comes back set after the first two popups.
static void oc_popup_flag(int n, uint32_t who, const uint32_t *args) {
    (void)args;
    if (who == 0x5bf310 && n < 2) U32(game_at(0x7592c8), 0) = 1;
}
// The callback is a mocked function (strcat's address); the once-only word clear or set, the guard -1 or not.
static void su_help_once(struct ur_ctx *c) {
    c->args[0] = (uint32_t)(uintptr_t)game_at(0x645470);
    U32(game_at(0x7591bc), 0) = c->round == 1;
    U32(game_at(0x684634), 0) = c->round == 2 ? 3 : 0xffffffff;
    U32(game_at(0x9b7d00), 0) = 0x9000 + (uint32_t)c->round;
}
// The map window points at the scratch object, whose centre word and the map's width vary.
static void su_scroll_way(struct ur_ctx *c) {
    static const int32_t centre[4] = {10, 70, 37, -9}, width[4] = {80, 80, 64, 50}, x[4] = {30, 5, 70, -7};
    U32(game_at(0x7d3c3c), 0) = (uint32_t)(uintptr_t)c->obj;
    U32(c->obj, 0x1dd9c) = (uint32_t)centre[c->round];
    U32(game_at(0x949870), 0) = (uint32_t)width[c->round];
    c->args[0] = (uint32_t)(x[c->round] + (int)(U32(game_at(0x9a64d4), 0) % 40));
    if (c->round == 2) c->args[0] = 36;  // on the centre column
}
static void su_textbox(struct ur_ctx *c) {
    static const int32_t fh[4] = {12, -1, 0, 30};
    U32(game_at(0x7cfedc), 0) = (uint32_t)fh[c->round];
    U32(game_at(0x7af558), 0) = 600 + 7 * (uint32_t)c->round;
    U32(game_at(0x7cdd00), 0) = 0x33, U32(game_at(0x7cdd04), 0) = 0x44;
    // the console's word: a virtual base table in the scratch object (the console's Win 0x100 on)
    U32(game_at(0x9156b0), 0) = (uint32_t)(uintptr_t)(c->obj + 0x40);
    U32(c->obj, 0x44) = 0x100 + 8 * (uint32_t)c->round;
}
// Player 0, whose faction word is -1, 0, 2 or 7.
static void su_marks(struct ur_ctx *c) {
    static const int32_t n[4] = {-1, 0, 2, 7};
    c->args[0] = (uint32_t)(uintptr_t)(c->obj + 0x100);
    for (int i = 0; i < 4; i++) U32(c->obj, 0x100 + 4 * i) = (uint32_t)(10 + 30 * i + c->round);
    U32(game_at(0x939284), 0) = 0;
    U32(game_at(0x96ea34), 0) = (uint32_t)n[c->round];
    U32(game_at(0x9b86a0), 0) = 0x41414141;
}
// No faction in round 2, and in round 0 (the window hidden) on every other turn.
static void su_dp_faction(struct ur_ctx *c) {
    int none = c->round == 2 || (c->round == 0 && (U32(game_at(0x9a64d4), 0) & 1));
    U32(c->obj, 0xa94) = none ? 0xffffffff : 3;
}
static void su_even_flags(struct ur_ctx *c) {
    su_args(c);
    c->args[0] = 2 * (uint32_t)c->round;
}
// The modal window in front (0x9b8d7c) is the scratch object, or none in round 3.
static void su_modal_focus(struct ur_ctx *c) {
    su_args(c);
    U32(game_at(0x9b8d7c), 0) = c->round == 3 ? 0 : (uint32_t)(uintptr_t)c->obj;
}
static void su_group(struct ur_ctx *c) {
    su_args(c);
    c->args[0] = c->round & 1 ? 1 : (uint32_t)c->round;
}
// A chat of 1 to 7 lines built in the scratch object (lines at 0x100, 0x10 bytes each, their records at 0x400),
// the walk left at the first line; the pair in either order.
static void su_chat(struct ur_ctx *c) {
    static const int count[4] = {1, 3, 7, 0};
    uint8_t *o = c->obj;
    int n = count[c->round];
    for (int i = 0; i < 8; i++) {
        uint8_t *line = o + 0x100 + 0x10 * i;
        U32(line, 4) = 0x7000 + (uint32_t)i;
        U32(line, 8) = (uint32_t)(uintptr_t)(o + 0x400 + 8 * i);
        U32(o, 0x404 + 8 * i) = 0x100 + (uint32_t)i;
        U32(line, 0xc) = (uint32_t)(uintptr_t)(o + 0x110 + 0x10 * i);
    }
    U32(game_at(CHAT_FIRST), 0) = n ? (uint32_t)(uintptr_t)(o + 0x100) : 0;
    U32(game_at(CHAT_AT), 0) = (uint32_t)(uintptr_t)(o + 0x100);
    U32(game_at(CHAT_COUNT), 0) = (uint32_t)(c->round == 3 ? 1 : n);  // (no first line: line 0 only, no walk)
    U32(game_at(CHAT_AT_N), 0) = 0;
    c->args[0] = c->round & 1 ? 5 : 2, c->args[1] = c->round & 1 ? 1 : 6;
}
// The swap (0x628a50) is mocked: it swaps its two words here, as the real one does.
static void oc_swap(int n, uint32_t who, const uint32_t *args) {
    (void)n;
    if (who != 0x628a50) return;
    uint32_t *a = (uint32_t *)(uintptr_t)args[0], *b = (uint32_t *)(uintptr_t)args[1], t = *a;
    *a = *b, *b = t;
}
static void su_pairs(struct ur_ctx *c) {
    for (uint32_t k = 0; k < 0x90 * 64; k += 4) U32(game_at(0x7388d8), k) = k + 1;
    c->args[0] = (uint32_t)(c->round * 2 + 1) & 7, c->args[1] = (uint32_t)(7 - c->round);
}
static void su_key_fwd(struct ur_ctx *c) {
    static const uint32_t key[4] = {0xd, 0x41, 0x1b, 0x20};
    c->args[0] = key[c->round];
    U32(c->obj, 0xda7c) = (uint32_t)(uintptr_t)ur_vtable;
}
// The interface part's child window is the scratch object, the rectangle in it; no window or no rectangle in round
// 3; looks 0, 2 and 5.
static void su_item_back(struct ur_ctx *c) {
    static const uint32_t look[4] = {0, 2, 5, 1};
    c->args[0] = (uint32_t)(uintptr_t)c->obj, c->args[1] = 9, c->args[2] = look[c->round];
    c->args[3] = (uint32_t)(uintptr_t)(c->obj + 0x900);
    for (int i = 0; i < 4; i++) U32(c->obj, 0x900 + 4 * i) = (uint32_t)(20 * i + c->round);
    if (c->round == 3) c->args[U32(game_at(0x9a64d4), 0) & 1 ? 0 : 3] = 0;
}
static void su_netmsg_button(struct ur_ctx *c) { U32(c->obj, 0x5384) = c->round & 1 ? 0 : 3; }
// A table of 0 to 9 records in the scratch object, or none (round 3).
static void su_marks_clear(struct ur_ctx *c) {
    static const uint32_t n[4] = {3, 0, 9, 2};
    U32(game_at(0x949884), 0) = n[c->round];
    U32(c->obj, 4) = c->round == 3 ? 0 : (uint32_t)(uintptr_t)(c->obj + 0x200);
}
// A cache at 0x400 in the scratch object, the map 8 columns wide, radius 0 to 2 (or no cache in round 3), and
// 0x949884 cells.
static void su_cache(struct ur_ctx *c) {
    U32(c->obj, 4) = c->round == 3 ? 0 : (uint32_t)(uintptr_t)(c->obj + 0x400);
    U32(game_at(0x949870), 0) = 8;
    U32(game_at(0x949884), 0) = 5 + (uint32_t)c->round;
    c->args[0] = 3, c->args[1] = 4, c->args[2] = (uint32_t)c->round % 3;
}
// The window is the scratch object (its virtual base table at 0x40, the Win 0x100 on), or none in round 3.
static void su_poly_wrap(struct ur_ctx *c) {
    su_args(c);
    U32(c->obj, 0) = (uint32_t)(uintptr_t)(c->obj + 0x40);
    U32(c->obj, 0x44) = 0x100;
    c->args[0] = c->round == 3 ? 0 : (uint32_t)(uintptr_t)c->obj;
}
// Paint modes 0, 5, 0x12 and 2; the scratch object is the Console, its spare windows off or on.
static void su_editor_unk4(struct ur_ctx *c) {
    static const uint32_t mode[4] = {0, 5, 0x12, 2};
    su_args(c);
    U32(game_at(0x945ae0), 0) = mode[c->round];
    U32(c->obj, 0x1dd8c) = 3 + (uint32_t)c->round;
    for (int i = 0; i < 8; i++) U32(game_at(0x7d3c3c), 4 * i) = i == 0 || (i & 1) ? (uint32_t)(uintptr_t)c->obj : 0;
    U32(c->obj, 0x1dd74) = c->round & 1;
}
// A square on the map, off it (round 2), or with the flag clear (round 3).
static void su_draw_square(struct ur_ctx *c) {
    U32(c->obj, 0) = (uint32_t)(uintptr_t)(c->obj + 0x40);
    U32(c->obj, 0x44) = 0x100;
    c->args[0] = c->round == 2 ? (uint32_t)-1 : 2, c->args[1] = 3, c->args[2] = 7, c->args[3] = c->round != 3;
}
// Styles bare (1000), 0, 5 and 2; the scroll bar's vtable the stand-in; the scroll look's words with a step.
static void su_pop_scroll(struct ur_ctx *c) {
    static const uint32_t style[4] = {1000, 0, 5, 2};
    U32(c->obj, 0x30ac) = style[c->round] * 10000 + 3;
    U32(c->obj, 0x3230) = (uint32_t)(uintptr_t)ur_vtable;
    for (int i = 0; i < 4; i++) U32(c->obj, 0x474 + 4 * i) = (uint32_t)(10 + 90 * i + c->round);
    U32(c->obj, 0x4c4) = 300 + (uint32_t)c->round;
    U32(game_at(0x7cff30), 0) = 7, U32(game_at(0x7cff5c), 0) = 3 + (uint32_t)c->round, U32(game_at(0x7cff88), 0) = 11;
    c->args[0] = (uint32_t)(uintptr_t)(c->obj + 0x3230);
}
// No link, then a link of the scratch object's.
static void su_pop_link(struct ur_ctx *c) {
    memcpy(c->obj + 0x200, "Topic", 6);
    c->args[0] = 9, c->args[1] = c->round == 0 ? 0 : (uint32_t)(uintptr_t)(c->obj + 0x200);
}
// A base of the scratch object (0x100) made current, with 1 to 9 lines queued and the mark at 0 to 7.
static void su_del_queue(struct ur_ctx *c) {
    static const uint32_t k[4] = {2, 9, 0, 5}, size[4] = {3, 4, 9, 1}, mark[4] = {5, 1, 7, 0};
    U32(game_at(0x90ea30), 0) = (uint32_t)(uintptr_t)(c->obj + 0x100);
    for (int i = 0; i < 10; i++) U32(c->obj, 0x150 + 4 * i) = 0x40 + (uint32_t)i;
    U32(c->obj, 0x14c) = size[c->round];
    U32(c->obj, 0x40b2c) = mark[c->round];
    c->args[0] = k[c->round];
}
static uint32_t ur_lu_first;
// A drag (hover 1 or 2) or none (0, -1); the mouse held by the window, hovered by it, both or neither.
static void su_bw_left_up(struct ur_ctx *c) {
    static const uint32_t hover[4] = {1, 0, 2, 0xffffffff};
    U32(c->obj, 0) = (uint32_t)(uintptr_t)ur_vtable, U32(c->obj, 0xa14) = (uint32_t)(uintptr_t)ur_vtable;
    U32(c->obj, 0x40b54) = hover[c->round];
    ur_lu_first = c->round == 2;
    for (int i = 0; i < 4; i++) U32(c->obj, 0x474 + 4 * i) = (uint32_t)(5 + 100 * i);
    U32(game_at(0x9b7abc), 0) = c->round & 1 ? 0 : (uint32_t)(uintptr_t)c->obj;
    U32(game_at(0x9b7abc), 4) = c->round >= 2 ? (uint32_t)(uintptr_t)c->obj : 0;
    c->args[0] = 40 + (uint32_t)c->round, c->args[1] = 60;
}
// The first box test answers by the round (setting it here, since the second changes the recorder's answer for the run
// after), the second (after the point is converted) by the turn, so a drop on the window is walked too.
static void oc_bw_left_up(int n, uint32_t who, const uint32_t *args) {
    (void)args;
    if (who == 0x5fa7e0) ur_answer[0] = n == 0 ? ur_lu_first : U32(game_at(0x9a64d4), 0) & 1;
}
static int ur_unk3_base;
// Bases 0 to 2, in and out of a network game and its upkeep.
static void su_bw_unk3(struct ur_ctx *c) {
    c->args[0] = (uint32_t)c->round % 3;
    ur_unk3_base = c->round % 3;
    U32(game_at(0x93f660), 0) = c->round != 1;
    U32(game_at(0x93a938), 0) = c->round == 3;
    U32(game_at(0x689370), 0) = 7, U32(game_at(0x689374), 0) = 2;
}
// On odd turns the worked-out base's squares change, as a real base_compute may change them.
static void oc_bw_unk3(int n, uint32_t who, const uint32_t *args) {
    (void)n, (void)args;
    if (who == 0x4ec3b0 && (U32(game_at(0x9a64d4), 0) & 1)) U32(game_at(0x97d0b8), 0x134 * (uint32_t)ur_unk3_base) ^= 0x10;
}
// Spare windows 0 to 7 with the interface's displacement 0 or 8, in and out of a network game.
static void su_map_rect(struct ur_ctx *c) {
    U32(c->obj, 0x40) = 0, U32(c->obj, 0x44) = c->round & 1 ? 8 : 0;
    U32(game_at(0x9156b0), 0) = (uint32_t)(uintptr_t)(c->obj + 0x40);
    for (int i = 0; i < 6; i++) U32(game_at(0x915b74), 4 * i) = (uint32_t)(301 + 17 * i + c->round);
    U32(game_at(0x8ea0b0), 0) = 768, U32(game_at(0x8ea0b8), 0) = 23 + (uint32_t)c->round;
    U32(game_at(0x93f660), 0) = c->round >= 2;
    U32(game_at(0x939edc), 0) = 0x10;
    c->args[0] = (uint32_t)(U32(game_at(0x9a64d4), 0) + (uint32_t)c->round * 3) & 7;
}
// A part's table at 0x40 whose displacement is 0x10, where the part's vtable starts at the stand-in's slot 4 (so its
// first slot is recorded as slot 4).
static void vbase_part(uint8_t *obj, uint8_t *o) {
    U32(o, 0) = (uint32_t)(uintptr_t)(obj + 0x40);
    U32(o, 0x10) = (uint32_t)(uintptr_t)(ur_vtable + 1);
}
// The text list with 0 to 3 nodes (the second without an item), or a count but no first node (round 3).
static void su_il_close(struct ur_ctx *c) {
    static const uint32_t count[4] = {0, 1, 3, 2};
    uint8_t *o = c->obj;
    U32(o, 0x40) = 0, U32(o, 0x44) = 0x10;
    U32(o, 0xa24) = (uint32_t)(uintptr_t)ur_vtable;
    for (int k = 0; k < 3; k++) {
        uint8_t *node = o + 0x100 + 0x20 * k, *item = o + 0x400 + 0x20 * k;
        vbase_part(o, node), vbase_part(o, item);
        U32(node, 8) = k == 1 ? 0 : (uint32_t)(uintptr_t)item;
        U32(node, 0xc) = k == 2 ? 0 : (uint32_t)(uintptr_t)(node + 0x20);
    }
    U32(o, 0xa2c) = c->round == 3 ? 0 : (uint32_t)(uintptr_t)(o + 0x100);
    U32(o, 0xa34) = count[c->round];
    U32(o, 0xa38) = 5;
}
// The spare windows: the scratch object in some slots, off (round 0 and 2) or on, or none at all (round 3).
// The credits' Buffer part at 0x21f8 with the stand-in table.
static void su_credits(struct ur_ctx *c) { U32(c->obj, 0x21f8) = (uint32_t)(uintptr_t)ur_vtable; }
// 0x479900: the network flag on in the odd rounds.
static void su_net_flag(struct ur_ctx *c) { *(uint32_t *)game_at(0x93f660) = (uint32_t)c->round & 1; }
// 0x46fb20: the window's virtual base 0x40 + 8 * round in, through a table in the scratch object; the flag in the odd
// rounds.
static void su_mw_caption(struct ur_ctx *c) {
    U32(c->obj, 0) = (uint32_t)(uintptr_t)(c->obj + 0x10);
    U32(c->obj, 0x14) = 0x40 + (uint32_t)c->round * 8;
    U32(c->obj, 0x1dd70) = c->round & 1 ? 0x40000000 : 0;
    // the art table it reads two words of (not loaded yet when the sweep first runs): scratch words
    *(uint32_t *)game_at(0x9b90f8) = (uint32_t)(uintptr_t)(c->obj + 0x2000);
}
static void su_map_win_open(struct ur_ctx *c) {
    uint8_t *o = c->obj;
    for (int i = 0; i < 8; i++) {
        int set = c->round != 3 && (i != 1 || c->round != 0);
        U32(game_at(0x7d3c3c), 4 * i) = set ? (uint32_t)(uintptr_t)o : 0;
    }
    U32(o, 0x1dd74) = c->round == 1;
    U32(o, 0x1dd78) = 0x33;
    U32(o, 0) = (uint32_t)(uintptr_t)(o + 0x40);
    U32(o, 0x40) = 0, U32(o, 0x44) = 0x80;
    U32(o, 0x80) = (uint32_t)(uintptr_t)ur_vtable;
    c->args[0] = 20 + (uint32_t)c->round, c->args[1] = 30;
}
#define HELP_CASE(addr) {addr, UR_VOID | UR_RAWECX, 0, 0, NULL, {{0x429180, 8, 2, 0, UR_RND}}}
#define INIT_CASE(addr, ctor) {addr, UR_RAWECX, 0, 0, NULL, {{ctor, 0, 0, 0, UR_RND}, {0x645398, 0, 1, UR_CDECLK, UR_RND}}}
static const struct ur_case ur_cases[] = {
    {0x404210, 0, 0, 0, NULL, {{0}}, {{0xe8, 0, 0, UR_RND}}},
    {0x404200, 0, 0, 0, NULL, {{0}}, {{0xe8, 0, 0, UR_RND}}},
    {0x404290, UR_VOID, 0, 0, NULL, {{0x5d56b0, 4, 1, 0, UR_RND}}},
    {0x448340, 0, 0, 0, su_part_3c, {{0}}, {{0x60, 0, 0, UR_RND}}},
    // maininterface.c's forwarders: the sub interface in front is the scratch object (its globals are poked).
    MI_FWD(0x45c5c0, 1, 0x08, 2), MI_FWD(0x45c600, 1, 0x04, 2), MI_FWD(0x45c640, 1, 0x2c, 2),
    MI_FWD(0x45c680, 1, 0x30, 2), MI_FWD(0x45c6c0, 1, 0x18, 2), MI_FWD(0x45c830, 0, 0x38, 1),
    MI_FWD(0x45c870, 1, 0x3c, 2), MI_FWD(0x45c8b0, 0, 0x44, 1), MI_FWD(0x45c8f0, 0, 0x48, 4),
    MI_FWD(0x45ca00, 1, 0x28, 2), MI_FWD(0x45c700, 1, 0x0c, 2), MI_FWD(0x45c740, 1, 0x10, 2),
    MI_FWD(0x45c780, 1, 0x14, 2), MI_FWD(0x45c7c0, 1, 0x10, 2), MI_FWD(0x45c800, 1, 0x34, 1),
    MI_FWD(0x45c940, 1, 0x40, 3), MI_FWD(0x45c980, 1, 0x20, 2), MI_FWD(0x45c9c0, 1, 0x24, 2),
    {0x45c180, UR_VOID, 0, 0x26000, su_mi_clock, {{0x616730, 0, 0, 0, UR_RND}, {0x5d5930, 4, 1, 0, UR_RND}}},
    {0x45cd80, UR_VOID, 0, 0, su_args, {{0x5fa7e0, 0, 3, UR_CDECLK, UR_RND}, {0x4b8990, 8, 2, 0, UR_RND}}},
    {0x45cf80, UR_VOID | UR_STACK4, 0xa14, 0x26000, su_bubble, {{0x5fab00, 16, 4, 0, UR_RND}, {0x5ed240, 8, 2, 0, UR_RND},
     {0x6169a0, 4, 1, 0, UR_RND}, {0x5f83d0, 8, 2, 0, UR_RND}}, {{0}}, {{0x9b90f8, 4}}, oc_kind},
    // datalink.c's unreached functions
    {0x42a020, UR_RAWECX, 0, 0, su_args},
    {0x42a0b0, UR_VOID | UR_RAWECX, 0, 0, su_dl_parse, {{0x645da7, 0, 1, UR_CDECLK, UR_RND}}},
    {0x42bd20, UR_VOID, 0, 0x3000},
    {0x42bd60, UR_VOID, 0, 0x1000, NULL, {{0x5f7e90, 0, 0, 0, UR_RND}, {0x45d380, 0, 0, 0, UR_RND}}},
    {0x42bd80, UR_VOID, 0, 0x3000, su_dl_history},
    {0x42be00, UR_VOID, 0, 0x10000, su_dl_history, {{0x42a2c0, 8, 2, 0, UR_RND}, {0x609fa0, 4, 1, 0, UR_RND},
     {0x42bf10, 0, 0, 0, UR_RND}}, {{0xf8, 0, 0, UR_RND}}},
    {0x42beb0, UR_VOID, 0, 0x16000, su_dl_debug, {{0x629780, 0, 0, 0, UR_RND}, {0x608980, 16, 4, 0, UR_RND},
     {0x629490, 0, 0, 0, UR_RND}}, {{0x4, 4, 1, UR_RND}}, {{0x7d3930, 4}}},
    // basewin.c's handlers no scene reaches (the iface ones take the sub interface, 0xa14 into the window)
    {0x41af50, UR_RAWECX, 0, 0, su_args, {{0x5178c0, 8, 2, 0, UR_RND}}},
    {0x41afb0, UR_VOID, 0, 0, su_args, {{0x4165d0, 16, 4, 0, UR_RND}}},
    {0x41b1e0, UR_VOID | UR_RAWECX, 0, 0, su_args, {{0x5f8500, 0, 0, 0, UR_RND}}},
    {0x41b4a0, UR_VOID, 0, 0x41000, su_bw_scroll, {{0x40fcc0, 4, 1, 0, UR_RND}}},
    {0x41b4c0, UR_VOID, 0, 0, su_args, {{0}}, {{0xc0, 8, 2, UR_RND}}},
    {0x41dc80, UR_VOID, 0xa14, 0x41000, su_bw_scroll, {{0x40c850, 4, 1, 0, UR_RND}}},
    {0x41dcb0, UR_VOID, 0xa14, 0x2000, su_bw_iface, {{0}}, {{0x4, 8, 2, UR_RND}}},
    {0x41e4d0, UR_VOID, 0xa14, 0x2000, su_args, {{0x4160f0, 16, 4, 0, UR_RND}}},
    {0x41e4f0, UR_VOID, 0xa14, 0x2000, su_args, {{0x4160f0, 16, 4, 0, UR_RND}}},
    {0x41e510, UR_VOID, 0xa14, 0x2000, su_args, {{0}}, {{0xb0, 4, 1, UR_RND}}},
    {0x41e530, UR_VOID, 0xa14, 0x2000, su_args, {{0}}, {{0xb4, 8, 2, UR_RND}}},
    {0x41e8b0, UR_VOID, 0, 0x1000, NULL, {{0x5f7e90, 0, 0, 0, UR_RND}, {0x45d380, 0, 0, 0, UR_RND}}},
    {0x416540, UR_VOID | UR_STACK4, 0, 0, su_args, {{0x5ed240, 8, 2, 0, UR_RND}, {0x5f83d0, 8, 2, 0, UR_RND}}},
    {0x416580, UR_VOID | UR_STACK4, 0, 0, su_args, {{0x5ed240, 8, 2, 0, UR_RND}, {0x5f83d0, 8, 2, 0, UR_RND}}},
    // the Hall of Fame's file (the CRT's file calls mocked)
    {0x44af70, UR_VOID | UR_RAWECX, 0, 0, su_fame, {{0}}, {{0}}, {{FAME, FAME_SIZE}, {FAME_READ, 4}}},
    {0x44af90, UR_RAWECX, 0, 0, su_fame, FAME_IO, {{0}}, {{FAME, FAME_SIZE}, {FAME_READ, 4}}},
    {0x44b000, UR_RAWECX, 0, 0, su_fame, FAME_IO, {{0}}, {{FAME, FAME_SIZE}, {FAME_READ, 4}}},
    {0x44b070, UR_RAWECX, 0, 0, su_fame, FAME_IO, {{0}}, {{FAME, FAME_SIZE}, {FAME_READ, 4}}},
    // artload.c's caption callback: the window is the scratch object, its text and Buffer inside it
    {0x4554c0, UR_VOID | UR_RAWECX, 0, 0x1000, su_caption, {{0x5dacb0, 16, 4, 0, UR_RND}, {0x5dac70, 16, 4, 0, UR_RND},
     {0x5d8000, 4, 1, 0, UR_RND}, {0x6453e0, 0, 1, UR_CDECLK, UR_RND}, {0x5dcf40, 12, 3, 0, UR_RND},
     {0x5dd450, 12, 3, 0, UR_RND}, {0x5dd130, 12, 3, 0, UR_RND}}},
    // filebox.c's unreached functions
    {0x407910, UR_VOID, 0, 0, NULL, {{0x5d4e40, 0, 0, 0, UR_RND}}},
    {0x407ed0, 0, 0, 0, su_args, {{0x5f7e90, 0, 0, 0, UR_RND}, {0x45e540, 0, 2, UR_CDECLK, UR_RND}}},
    {0x408110, 0, 0, 0x4000, su_vb3280, {{0}}, {{0xc4, 8, 2, UR_RND}}},
    // the small functions with no caller
    {0x407f00, UR_VOID, 0, 0x4000, NULL, {{0x613900, 0, 0, 0, UR_RND}, {0x609ec0, 0, 0, 0, UR_RND},
     {0x608e10, 0, 0, 0, UR_RND}, {0x5d4dd0, 0, 0, 0, UR_RND}, {0x614f30, 0, 0, 0, UR_RND}, {0x616200, 0, 0, 0, UR_RND},
     {0x607da0, 0, 0, 0, UR_RND}, {0x607040, 0, 0, 0, UR_RND}}},
    {0x4080b0, UR_VOID, 0, 0x1000, NULL, {{0x609ec0, 0, 0, 0, UR_RND}, {0x608e10, 0, 0, 0, UR_RND},
     {0x5d4dd0, 0, 0, 0, UR_RND}}},
    {0x404900, UR_VOID, 0, 0x4000, NULL, {{0x605370, 0, 0, 0, UR_RND}, {0x600f00, 0, 0, 0, UR_RND}}},
    {0x408470, UR_RAWECX, 0, 0, su_centre},
    {0x4090c0, UR_RAWECX, 0, 0, su_pair},
    {0x40b120, UR_RAWECX, 0, 0, su_args, {{0x40b140, 16, 4, UR_CDECLK, UR_RND}}},
    {0x404f90, 0, 0, 0, su_args, {{0x5f5ad0, 8, 2, 0, UR_RND}}},
    {0x406860, UR_VOID, 0, 0x1000, su_hide_406860, {{0x5edcd0, 0, 0, 0, UR_RND}}},
    {0x4620c0, UR_RAWECX, 0, 0, su_land_near},
    // the sprite cutters before the art loader
    CUT(0x450de0, su_args), CUT(0x450e30, su_args), CUT(0x450e80, su_args), CUT(0x450ed0, su_args),
    CUT(0x450f30, su_args), CUT(0x450fb0, su_cut_quarter),
    {0x450f90, UR_VOID | UR_RAWECX, 0, 0, su_args, {{0x619710, 24, 6, 0, UR_RND}}},
    // help-text glue
    {0x44c7d0, UR_VOID | UR_RAWECX, 0, 0, su_help_box, {{0x601980, 4, 1, 0, UR_RND}}, {{0}}, {{0x7591b0, 4}}},
    {0x44c7f0, UR_VOID | UR_RAWECX, 0, 0, su_args, {{0x44b9e0, 0, 4, UR_CDECLK, UR_RND}}, {{0}}, {{0x7591b0, 4}}},
    {0x44c830, UR_VOID | UR_RAWECX, 0, 0, su_args, {{0x44b9e0, 0, 4, UR_CDECLK, UR_RND}}},
    {0x44cb80, UR_VOID | UR_RAWECX, 0, 0, su_args, {{0x645470, 0, 2, UR_CDECLK, UR_RND}}},
    {0x44cbd0, UR_VOID | UR_RAWECX, 0, 0, su_args, {{0x5bf310, 0, 2, UR_CDECLK, UR_RND}}, {{0}}, {{0x7592c8, 4}},
     oc_popup_flag},
    {0x44b340, UR_VOID | UR_RAWECX, 0, 0, su_help_once, {{0x645470, 0, 1, UR_CDECLK, UR_RND}}, {{0}},
     {{0x7591bc, 4}, {0x684634, 4}, {0x9b7d00, 4}}},
    {0x4468f0, UR_RAWECX, 0, 0x1e000, su_scroll_way, {{0}}, {{0}}, {{0x7d3c3c, 4}, {0x949870, 4}}},
    {0x455e50, UR_VOID | UR_RAWECX, 0, 0, NULL, {{0x5d7210, 0, 0, 0, UR_RND}, {0x5d7410, 0, 0, 0, UR_RND}}},
    {0x4595c0, UR_VOID | UR_RAWECX, 0, 0, su_textbox, {{0x6292d0, 28, 7, 0, UR_RND}, {0x5dac70, 16, 4, 0, UR_RND},
     {0x5dacb0, 16, 4, 0, UR_RND}, {0x629780, 0, 0, 0, UR_RND}, {0x5ed9d0, 4, 1, 0, UR_RND}}, {{0}},
     {{0x7cdd00, 8}, {0x7cfedc, 4}, {0x7af558, 4}, {0x9156b0, 4}}},
    {0x479270, UR_VOID, 0, 0x3000, su_marks, {{0x5fa960, 24, 6, 0, UR_RND}, {0x645470, 0, 2, UR_CDECLK, UR_RND},
     {0x6453e0, 0, 1, UR_CDECLK, UR_RND}, {0x5dd130, 12, 3, 0, UR_RND}}, {{0}}, {{0x9b86a0, 4}, {0x939284, 4}, {0x96ea34, 4}}},
    // diplopop.c's and battlewin.c's unreached methods
    {0x43f140, UR_VOID, 0, 0x1000, su_dp_faction, {{0x5f7e90, 0, 0, 0, UR_RND}, {0x5ed9d0, 4, 1, 0, UR_RND}}},
    {0x43f170, UR_VOID, 0, 0x1000, NULL, {{0x5f7e90, 0, 0, 0, UR_RND}, {0x5edcd0, 0, 0, 0, UR_RND}}},
    {0x43f190, UR_VOID, 0, 0x2100, NULL, {{0x62a070, 8, 2, 0, UR_RND}, {0x5d5930, 4, 1, 0, UR_RND}}},
    {0x43f1c0, UR_VOID, 0, 0x2100, NULL, {{0x62a070, 8, 2, 0, UR_RND}, {0x5d5930, 4, 1, 0, UR_RND}}},
    {0x43f290, UR_VOID | UR_RAWECX, 0, 0, su_modal_focus, {{0}}, {{0xb0, 4, 1, UR_RND}}, {{0x9b8d7c, 4}}},
    {0x4406d0, UR_VOID, 0, 0, su_even_flags, {{0x5ee190, 12, 3, 0, UR_RND}}},
    {0x422dc0, UR_VOID, 0, 0, su_args, {{0x45d380, 0, 0, 0, UR_RND}, {0x45d170, 4, 1, 0, UR_RND}}},
    {0x422de0, UR_VOID, 0, 0, su_group, {{0x45d380, 0, 0, 0, UR_RND}, {0x45ccb0, 12, 3, 0, UR_RND}}},
    {0x43ef70, UR_RAWECX, 0, 0, su_args, {{0x406380, 24, 6, UR_CDECLK, UR_RND}}},
    // the trade window's
    {0x441040, UR_VOID | UR_RAWECX, 0, 0x1000, su_chat, {{0x628a50, 0, 2, UR_CDECLK, UR_RND}, {0x401100, 4, 1, 0, UR_RND}},
     {{0}}, {{CHAT_FIRST, 0x10}, {CHAT_PAIRS, 0xc00}}, oc_swap},
    {0x4411f0, UR_VOID | UR_RAWECX, 0, 0, su_pairs, {{0}}, {{0}}, {{0x7388d8, 0x90 * 64}}},
    {0x442560, 0, 0, 0xe000, su_key_fwd, {{0}}, {{0x68, 4, 1, UR_RND}}},
    {0x443e50, 0, 0xa00, 0x1000, su_item_back, {{0x5d8000, 4, 1, 0, UR_RND}, {0x5dacb0, 16, 4, 0, UR_RND},
     {0x5d5350, 8, 2, 0, UR_RND}, {0x5e2dd3, 8, 2, 0, UR_RND}}},
    {0x462080, UR_RAWECX, 0, 0, NULL, {{0x4626e0, 4, 1, 0, UR_RND}, {0x645398, 0, 1, UR_CDECLK, UR_RND}}},
    {0x4620a0, UR_VOID | UR_RAWECX, 0, 0, NULL, {{0x420f90, 0, 0, 0, UR_RND}, {0x5d4dd0, 0, 0, 0, UR_RND}}},
    {0x47a770, UR_RAWECX, 0, 0, NULL, {{0x47acf0, 12, 3, 0, UR_RND}, {0x645398, 0, 1, UR_CDECLK, UR_RND}}},
    {0x47a7a0, UR_RAWECX, 0, 0, NULL, {{0x47acf0, 12, 3, 0, UR_RND}, {0x645398, 0, 1, UR_CDECLK, UR_RND}}},
    {0x47a860, UR_VOID, 0, 0x6000, su_netmsg_button, {{0x616780, 0, 0, 0, UR_RND}, {0x404a80, 0, 0, 0, UR_RND}}},
    {0x46a530, UR_VOID, 0, 0, su_args, {{0x46a2a0, 16, 4, 0, UR_RND}}},
    {0x46fc30, UR_VOID, 0, 0x1000, su_marks_clear, {{0}}, {{0}}, {{0x949884, 4}}},
    // MapWin's unreferenced methods (the map's width poked small, a cache in the scratch object)
    {0x46fc80, UR_VOID, 0, 0x1000, su_cache, {{0}}, {{0}}, {{0x949870, 4}, {0x949884, 4}}},
    {0x46fce0, UR_VOID, 0, 0x1000, su_cache, {{0}}, {{0}}, {{0x949870, 4}, {0x949884, 4}}},
    {0x46fd20, UR_VOID, 0, 0x1000, su_cache, {{0x46fb90, 12, 3, 0, UR_RND}}, {{0}}, {{0x949870, 4}, {0x949884, 4}}},
    {0x4712d0, UR_VOID | UR_RAWECX, 0, 0x1000, su_poly_wrap, {{0x4632d0, 0, 10, UR_CDECLK, UR_RND}}},
    {0x46c020, UR_VOID, 0, 0x1e000, su_editor_unk4, {{0x46b510, 12, 3, 0, UR_RND}, {0x5c5a30, 0, 0, UR_CDECLK, UR_RND},
     {0x46a550, 4, 1, 0, UR_RND}}, {{0}}, {{0x945ae0, 4}, {0x7d3c3c, 0x20}}},
    {0x468c20, UR_VOID | UR_STACK4, 0, 0x1e000, su_draw_square, {{0x462f00, 16, 4, 0, UR_RND},
     {0x4632d0, 0, 10, UR_CDECLK, UR_RND}, {0x466ca0, 20, 5, 0, UR_RND}, {0x4688e0, 8, 2, 0, UR_RND}}},
    // the Popup's unreached slots
    {0x406260, 0, 0, 0x6000, su_pop_scroll, {{0x588340, 0, 0, UR_CDECLK, UR_RND}, {0x6054d0, 28, 7, 0, UR_RND},
     {0x5f7e90, 0, 0, 0, UR_RND}, {0x45dea0, 0, 2, UR_CDECLK, UR_RND}}, {{0x8, 0, 0, UR_RND}},
     {{0x7cff30, 4}, {0x7cff5c, 4}, {0x7cff88, 4}}},
    {0x406330, 0, 0, 0x6000, su_pop_scroll, {{0x5f7e90, 0, 0, 0, UR_RND}, {0x45e540, 0, 2, UR_CDECLK, UR_RND}}},
    {0x4050a0, 0, 0, 0, su_pop_link, {{0x64fd20, 0, 2, UR_CDECLK, UR_RND}, {0x604a90, 0, 0, UR_CDECLK, UR_RND},
     {0x669320, 8, 2, UR_SLOTK | UR_CDECLK, UR_RND}, {0x669268, 24, 6, UR_SLOTK | UR_CDECLK, UR_RND},
     {0x645470, 0, 2, UR_CDECLK, UR_RND}}, {{0}}, {{0x9b2068, 4}, {0x7591c8, 0x104}}},
    // the base screen's
    {0x416fb0, UR_VOID, 0, 0x41000, su_del_queue, {{0x415080, 4, 1, 0, UR_RND}}, {{0}}, {{0x90ea30, 4}}},
    {0x41dd10, UR_VOID | UR_STACK4, 0xa14, 0x41000, su_bw_left_up, {{0x5fa7e0, 0, 3, UR_CDECLK, UR_RND}, {0x5ed240, 8, 2, 0, UR_RND},
     {0x5ed2d0, 8, 2, 0, UR_RND}, {0x5ec7c0, 4, 1, 0, UR_RND}}, {{0xc, 8, 2, UR_RND}, {0x4c, 8, 2, UR_RND},
     {0x10, 0, 0, UR_RND}}, {{0x9b7abc, 8}}, oc_bw_left_up},
    {0x415e60, UR_VOID, 0, 0x41000, su_bw_unk3, {{0x4e39d0, 0, 1, UR_CDECLK, UR_RND}, {0x4ec3b0, 0, 1, UR_CDECLK, UR_RND},
     {0x530d50, 16, 4, 0, UR_RND}, {0x530e50, 4, 1, 0, UR_RND}}, {{0}},
     {{0x689370, 8}, {0x93f660, 4}, {0x93a938, 4}, {0x97d0b8, 0x134 * 3 + 4}}, oc_bw_unk3},
    {0x46fa20, UR_VOID, 0, 0, su_map_rect, {{0}}, {{0}},
     {{0x9156b0, 4}, {0x915b74, 0x18}, {0x8ea0b0, 0xc}, {0x93f660, 4}, {0x939edc, 4}, {0x939f48, 0x80}}},
    // the MCI window's life cycle and the EA player's destructor
    {0x404010, 0, 0, 0x2000, NULL, {{0x5d4cf0, 0, 0, 0, UR_RND}, {0x5ffd80, 0, 0, 0, UR_RND}}},
    {0x4041c0, 0, 0, 0x2000, NULL, {{0x600320, 0, 0, 0, UR_RND}}},
    {0x4042c0, 0, 0, 0x2000, NULL, {{0x5ffdb0, 0, 0, 0, UR_RND}, {0x5fe2e0, 0, 0, 0, UR_RND}}},
    {0x404310, 0, 0, 0x2000, NULL, {{0x5ffdb0, 0, 0, 0, UR_RND}, {0x5d4e40, 0, 0, 0, UR_RND}, {0x5fe2e0, 0, 0, 0, UR_RND},
     {0x5d4dd0, 0, 0, 0, UR_RND}}},
    {0x4043a0, 0, 0, 0x2000, su_args, {{0x404310, 0, 0, 0, UR_RND}, {0x64557f, 0, 1, UR_CDECLK, UR_RND}}},
    {0x4043d0, 0, 0, 0x2000, NULL, {{0x4bf400, 0, 0, 0, UR_RND}, {0x5d7410, 0, 0, 0, UR_RND}}},
    // code found after padding
    {0x4041e0, 0, 0, 0x2000, NULL, {{0x5ffdb0, 0, 0, 0, UR_RND}, {0x5d4e40, 0, 0, 0, UR_RND}}},
    {0x408410, UR_RAWECX, 0, 0, NULL, {{0x5fd550, 0, 2, UR_CDECLK, UR_RND}, {0x5fd570, 0, 0, UR_CDECLK, 0},
     {0x5fd740, 0, 0, UR_CDECLK, 2}, {0x645460, 0, 2, UR_CDECLK, 0}, {0x5fd530, 0, 0, UR_CDECLK, UR_RND}}, {{0}},
     {{0x6eee60, 4}}},
    {0x4210f0, 0, 0, 0, NULL, {{0x617020, 0, 0, 0, UR_RND}}},
    {0x456100, 0, 0, 0, NULL, {{0x616c60, 0, 0, 0, UR_RND}}},
    {0x4219d0, UR_RAWECX, 0, 0, NULL, {{0x422ed0, 0, 0, 0, UR_RND}}},
    {0x422eb0, UR_RAWECX, 0, 0, NULL, {{0x45d380, 0, 0, 0, UR_RND}}},
    {0x422ec0, UR_RAWECX, 0, 0, NULL, {{0x45d380, 0, 0, 0, UR_RND}}},
    {0x422ed0, 0, 0, 0, NULL, {{0x616200, 0, 0, 0, UR_RND}}},
    {0x4289c0, 0, 0, 0x3000, su_credits, {{0x616780, 0, 0, 0, UR_RND}, {0x5d4e40, 0, 0, 0, UR_RND}},
     {{0x168, 0, 0, UR_RND}}},
    {0x428dc0, 0, 0, 0x2000, NULL, {{0x428c00, 0, 0, 0, UR_RND}}},
    {0x43efe0, UR_RAWECX, 0, 0, NULL, {{0x440d50, 0, 0, 0, UR_RND}}},
    {0x43f0f0, 0, 0, 0x3000, NULL, {{0x616730, 0, 0, 0, UR_RND}, {0x5d4e40, 0, 0, 0, UR_RND}}, {{0x8, 0, 0, UR_RND}}},
    {0x447d10, 0, 0, 0, su_args, {{0}}, {{0x1c, 0, 0, UR_RND}}},
    {0x448290, 0, 0, 0, NULL, {{0x6456e4, 16, 4, UR_CDECLK, UR_RND}}},
    {0x4482d0, 0, 0, 0, NULL, {{0x4c66e0, 0, 0, 0, UR_RND}}},
    {0x453a20, UR_RAWECX, 0, 0, NULL, {{0}}, {{0}}, {{0x76e590, 0x300}}},
    {0x479900, 0, 0, 0x2000, su_net_flag, {{0}}, {{0}}, {{0x93f660, 4}, {0x939ed8, 4}}},
    {0x46fb20, 0, 0, 0x1e000, su_mw_caption, {{0x6169a0, 4, 1, 0, UR_RND}, {0x645470, 0, 2, UR_CDECLK, 0},
     {0x5edf50, 4, 1, 0, UR_RND}}, {{0}}, {{0x9b86a0, 0x100}, {0x9b90f8, 4}}},
    // the interlude's close and the spare map window's opening
    {0x45f640, UR_VOID, 0, 0x2000, su_il_close, {{0x5d4e40, 0, 0, 0, UR_RND}, {0x5d7470, 0, 0, 0, UR_RND}},
     {{4, 4, 1, UR_RND}}},
    {0x470fa0, UR_VOID | UR_RAWECX, 0, 0x1e000, su_map_win_open, {{0x462870, 4, 1, 0, UR_RND}, {0x470a90, 8, 2, 0, UR_RND}},
     {{4, 4, 1, UR_RND}}, {{0x7d3c3c, 0x20}}},
    // help.c's dead glue (hooked in help's own table)
    {0x44c860, UR_VOID | UR_RAWECX, 0, 0, NULL, {{0}}, {{0}}, {{0x7591c4, 4}}},
    {0x44c870, UR_VOID | UR_RAWECX, 0, 0, NULL, {{0}}, {{0}}, {{0x7591c4, 4}}},
    {0x44cb40, UR_VOID | UR_RAWECX, 0, 0, su_menu_index, {{0}}, {{0}}, {{0x7591ac, 4}}},
    {0x447be0, UR_VOID, 0, 0, su_flag_6c},
    {0x44ca90, UR_VOID | UR_RAWECX, 0, 0, NULL, {{0x5bf330, 0, 3, UR_CDECLK, UR_RND}}},
    HELP_CASE(0x44c880), HELP_CASE(0x44c910), HELP_CASE(0x44c940), HELP_CASE(0x44c980), HELP_CASE(0x44c9b0),
    HELP_CASE(0x44ca10), HELP_CASE(0x44ca40), HELP_CASE(0x44ca70), HELP_CASE(0x44cad0),
    INIT_CASE(0x402f10, 0x4c66e0), INIT_CASE(0x4243a0, 0x428620), INIT_CASE(0x428750, 0x4c66e0),
    INIT_CASE(0x428f90, 0x428fc0),
    {0x402f30, UR_RAWECX, 0x1800, 0x2000, su_vb, {{0x4c67c0, 0, 0, 0, UR_RND}}},
    {0x404420, 0, 0x1800, 0x2000, su_vb, {{0x4042b0, 0, 0, 0, UR_RND}}},
    {0x404430, 0, 0x1800, 0x2000, su_vb, {{0x4043a0, 4, 1, 0, UR_RND}}},
    {0x404b00, 0, 0x1800, 0x2000, su_vb, {{0x604ab0, 0, 0, 0, UR_RND}}},
    {0x406f50, 0, 0x1800, 0x2000, su_vb, {{0x406f60, 4, 1, 0, UR_RND}}},
    {0x406ff0, 0, 0x1800, 0x2000, su_vb, {{0x60e220, 0, 0, 0, UR_RND}}},
    {0x407000, 0, 0x1800, 0x2000, su_vb, {{0x60e320, 8, 2, 0, UR_RND}}},
    {0x407010, 0, 0x1800, 0x2000, su_vb, {{0x60e4a0, 8, 2, 0, UR_RND}}},
    {0x407020, 0, 0x1800, 0x2000, su_vb, {{0x60de10, 8, 2, 0, UR_RND}}},
    {0x407030, 0, 0x1800, 0x2000, su_vb, {{0x60e020, 4, 1, 0, UR_RND}}},
    {0x407040, 0, 0x1800, 0x2000, su_vb, {{0x60e1e0, 8, 2, 0, UR_RND}}},
    {0x407050, 0, 0x1800, 0x2000, su_vb, {{0x60e300, 4, 1, 0, UR_RND}}},
    {0x407060, 0, 0x1800, 0x2000, su_vb, {{0x406f60, 4, 1, 0, UR_RND}}},
    {0x407080, 0, 0x1800, 0x2000, su_vb, {{0x406f60, 4, 1, 0, UR_RND}}},
    {0x407090, 0, 0x1800, 0x2000, su_vb, {{0x60d1f0, 16, 4, 0, UR_RND}}},
    {0x4070a0, 0, 0x1800, 0x2000, su_vb, {{0x60e220, 0, 0, 0, UR_RND}}},
    {0x4070b0, 0, 0x1800, 0x2000, su_vb, {{0x406b40, 4, 1, 0, UR_RND}}},
    {0x4070c0, 0, 0x1800, 0x2000, su_vb, {{0x406f20, 4, 1, 0, UR_RND}}},
    {0x4070d0, 0, 0x1800, 0x2000, su_vb, {{0x406bd0, 4, 1, 0, UR_RND}}},
    {0x4070e0, 0, 0x1800, 0x2000, su_vb, {{0x4068e0, 4, 1, 0, UR_RND}}},
    {0x407150, 0, 0x1800, 0x2000, su_vb, {{0x613220, 0, 0, 0, UR_RND}}},
    {0x407160, 0, 0x1800, 0x2000, su_vb, {{0x613260, 4, 1, 0, UR_RND}}},
    {0x407170, 0, 0x1800, 0x2000, su_vb, {{0x612e00, 0, 0, 0, UR_RND}}},
    {0x407180, 0, 0x1800, 0x2000, su_vb, {{0x612fc0, 4, 1, 0, UR_RND}}},
    {0x407190, 0, 0x1800, 0x2000, su_vb, {{0x612b80, 8, 2, 0, UR_RND}}},
    {0x4071a0, 0, 0x1800, 0x2000, su_vb, {{0x612ae0, 8, 2, 0, UR_RND}}},
    {0x4071b0, 0, 0x1800, 0x2000, su_vb, {{0x612e80, 8, 2, 0, UR_RND}}},
    {0x4071c0, 0, 0x1800, 0x2000, su_vb, {{0x612c20, 8, 2, 0, UR_RND}}},
    {0x4071d0, 0, 0x1800, 0x2000, su_vb, {{0x612f10, 8, 2, 0, UR_RND}}},
    {0x4071e0, 0, 0x1800, 0x2000, su_vb, {{0x612f60, 8, 2, 0, UR_RND}}},
    {0x4071f0, 0, 0x1800, 0x2000, su_vb, {{0x612ed0, 8, 2, 0, UR_RND}}},
    {0x407200, 0, 0x1800, 0x2000, su_vb, {{0x612f40, 8, 2, 0, UR_RND}}},
    {0x407210, 0, 0x1800, 0x2000, su_vb, {{0x612cc0, 4, 1, 0, UR_RND}}},
    {0x407220, 0, 0x1800, 0x2000, su_vb, {{0x612d60, 8, 2, 0, UR_RND}}},
    {0x407230, 0, 0x1800, 0x2000, su_vb, {{0x612ef0, 8, 2, 0, UR_RND}}},
    {0x407240, 0, 0x1800, 0x2000, su_vb, {{0x612f80, 8, 2, 0, UR_RND}}},
    {0x407250, 0, 0x1800, 0x2000, su_vb, {{0x612fa0, 8, 2, 0, UR_RND}}},
    {0x407260, 0, 0x1800, 0x2000, su_vb, {{0x6130e0, 4, 1, 0, UR_RND}}},
    {0x407270, 0, 0x1800, 0x2000, su_vb, {{0x613180, 0, 0, 0, UR_RND}}},
    {0x4072b0, 0, 0x1800, 0x2000, su_vb, {{0x612fe0, 16, 4, 0, UR_RND}}},
    {0x4072c0, 0, 0x1800, 0x2000, su_vb, {{0x612e00, 0, 0, 0, UR_RND}}},
    {0x4083a0, 0, 0x1800, 0x2000, su_vb, {{0x408080, 4, 1, 0, UR_RND}}},
    {0x421870, 0, 0x1800, 0x2000, su_vb, {{0x46eb90, 0, 0, 0, UR_RND}}},
    {0x421880, 0, 0x1800, 0x2000, su_vb, {{0x46b1d0, 0, 0, 0, UR_RND}}},
    {0x421890, 0, 0x1800, 0x2000, su_vb, {{0x46fa00, 8, 2, 0, UR_RND}}},
    {0x4218a0, 0, 0x1800, 0x2000, su_vb, {{0x46f880, 0, 0, 0, UR_RND}}},
    {0x4218b0, 0, 0x1800, 0x2000, su_vb, {{0x46f000, 8, 2, 0, UR_RND}}},
    {0x4218c0, 0, 0x1800, 0x2000, su_vb, {{0x46eba0, 8, 2, 0, UR_RND}}},
    {0x4218d0, 0, 0x1800, 0x2000, su_vb, {{0x46ed30, 8, 2, 0, UR_RND}}},
    {0x4218e0, 0, 0x1800, 0x2000, su_vb, {{0x46eff0, 8, 2, 0, UR_RND}}},
    {0x4218f0, 0, 0x1800, 0x2000, su_vb, {{0x46ebe0, 8, 2, 0, UR_RND}}},
    {0x421900, 0, 0x1800, 0x2000, su_vb, {{0x46ec10, 8, 2, 0, UR_RND}}},
    {0x421910, 0, 0x1800, 0x2000, su_vb, {{0x46ebd0, 8, 2, 0, UR_RND}}},
    {0x421920, 0, 0x1800, 0x2000, su_vb, {{0x46f700, 8, 2, 0, UR_RND}}},
    {0x421930, 0, 0x1800, 0x2000, su_vb, {{0x46f8c0, 4, 1, 0, UR_RND}}},
    {0x421940, 0, 0x1800, 0x2000, su_vb, {{0x46f660, 8, 2, 0, UR_RND}}},
    {0x421950, 0, 0x1800, 0x2000, su_vb, {{0x421830, 4, 1, 0, UR_RND}}},
    {0x4243c0, UR_RAWECX, 0x1800, 0x2000, su_vb, {{0x428550, 0, 0, 0, UR_RND}}},
    {0x428770, UR_RAWECX, 0x1800, 0x2000, su_vb, {{0x4c67c0, 0, 0, 0, UR_RND}}},
    {0x428f80, 0, 0x1800, 0x2000, su_vb, {{0x428e60, 4, 1, 0, UR_RND}}},
    {0x428fb0, UR_RAWECX, 0x1800, 0x2000, su_vb, {{0x432290, 0, 0, 0, UR_RND}}},
    {0x432830, 0, 0x1800, 0x2000, su_vb, {{0x432770, 4, 1, 0, UR_RND}}},
    {0x4406f0, 0, 0x1800, 0x2000, su_vb, {{0x5ee280, 0, 0, 0, UR_RND}}},
    {0x445120, 0, 0x1800, 0x2000, su_vb, {{0x445080, 4, 1, 0, UR_RND}}},
    {0x4482c0, 0, 0x1800, 0x2000, su_vb, {{0x4c67c0, 0, 0, 0, UR_RND}}},
    {0x4483c0, 0, 0x1800, 0x2000, su_vb, {{0x4c7670, 0, 0, 0, UR_RND}}},
    {0x47a760, 0, 0x1800, 0x2000, su_vb, {{0x47a6c0, 4, 1, 0, UR_RND}}},
    {0x47a790, UR_RAWECX, 0x1800, 0x2000, su_vb, {{0x47ada0, 0, 0, 0, UR_RND}}},
    {0x47a7c0, UR_RAWECX, 0x1800, 0x2000, su_vb, {{0x47ada0, 0, 0, 0, UR_RND}}},
    {0x47afe0, 0, 0x1800, 0x2000, su_vb, {{0x47ad70, 4, 1, 0, UR_RND}}},
};

static const struct hook uirec_hooks[] = {
    UR_HOOK_CALL(0x402f10, init_402f10, 0xb9, 0x90, 0x70, 0x6a, 0x00, 0xe8, 0xc6, 0x37, 0x0c, 0x00),
    UR_HOOK_CALL(0x4243a0, init_4243a0, 0xb9, 0x80, 0xec, 0x6f, 0x00, 0xe8, 0x76, 0x42, 0x00, 0x00),
    UR_HOOK_CALL(0x428750, init_428750, 0xb9, 0x30, 0x3e, 0x70, 0x00, 0xe8, 0x86, 0xdf, 0x09, 0x00),
    UR_HOOK_CALL(0x428f90, init_428f90, 0xb9, 0xa0, 0x3e, 0x70, 0x00, 0xe8, 0x26, 0x00, 0x00, 0x00),
    UR_HOOK_CALL(0x402f30, thunk_402f30, 0xb9, 0x90, 0x70, 0x6a, 0x00, 0xe9, 0x86, 0x38, 0x0c, 0x00),
    UR_HOOK_CALL(0x404420, thunk_404420, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x85, 0xfe, 0xff, 0xff),
    UR_HOOK_CALL(0x404430, thunk_404430, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x65, 0xff, 0xff, 0xff),
    UR_HOOK_CALL(0x404b00, thunk_404b00, 0xe9, 0xab, 0xff, 0x1f, 0x00),
    UR_HOOK_CALL(0x406f50, thunk_406f50, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0x00, 0x00, 0x00),
    UR_HOOK_CALL(0x406ff0, thunk_406ff0, 0x2b, 0x49, 0xfc, 0xe9, 0x28, 0x72, 0x20, 0x00),
    UR_HOOK_CALL(0x407000, thunk_407000, 0x2b, 0x49, 0xfc, 0xe9, 0x18, 0x73, 0x20, 0x00),
    UR_HOOK_CALL(0x407010, thunk_407010, 0x2b, 0x49, 0xfc, 0xe9, 0x88, 0x74, 0x20, 0x00),
    UR_HOOK_CALL(0x407020, thunk_407020, 0x2b, 0x49, 0xfc, 0xe9, 0xe8, 0x6d, 0x20, 0x00),
    UR_HOOK_CALL(0x407030, thunk_407030, 0x2b, 0x49, 0xfc, 0xe9, 0xe8, 0x6f, 0x20, 0x00),
    UR_HOOK_CALL(0x407040, thunk_407040, 0x2b, 0x49, 0xfc, 0xe9, 0x98, 0x71, 0x20, 0x00),
    UR_HOOK_CALL(0x407050, thunk_407050, 0x2b, 0x49, 0xfc, 0xe9, 0xa8, 0x72, 0x20, 0x00),
    UR_HOOK_CALL(0x407060, thunk_407060, 0x2b, 0x89, 0xb8, 0xfb, 0xff, 0xff, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xef, 0xfe, 0xff, 0xff),
    UR_HOOK_CALL(0x407080, thunk_407080, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x18, 0x0a, 0x00, 0x00, 0xe9, 0xd2, 0xfe, 0xff, 0xff),
    UR_HOOK_CALL(0x407090, thunk_407090, 0x2b, 0x49, 0xfc, 0xe9, 0x58, 0x61, 0x20, 0x00),
    UR_HOOK_CALL(0x4070a0, thunk_4070a0, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x18, 0x0a, 0x00, 0x00, 0xe9, 0x72, 0x71, 0x20, 0x00),
    UR_HOOK_CALL(0x4070b0, thunk_4070b0, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x85, 0xfa, 0xff, 0xff),
    UR_HOOK_CALL(0x4070c0, thunk_4070c0, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x55, 0xfe, 0xff, 0xff),
    UR_HOOK_CALL(0x4070d0, thunk_4070d0, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xf5, 0xfa, 0xff, 0xff),
    UR_HOOK_CALL(0x4070e0, thunk_4070e0, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xf5, 0xf7, 0xff, 0xff),
    UR_HOOK_CALL(0x407150, thunk_407150, 0x2b, 0x49, 0xfc, 0xe9, 0xc8, 0xc0, 0x20, 0x00),
    UR_HOOK_CALL(0x407160, thunk_407160, 0x2b, 0x49, 0xfc, 0xe9, 0xf8, 0xc0, 0x20, 0x00),
    UR_HOOK_CALL(0x407170, thunk_407170, 0x2b, 0x49, 0xfc, 0xe9, 0x88, 0xbc, 0x20, 0x00),
    UR_HOOK_CALL(0x407180, thunk_407180, 0x2b, 0x49, 0xfc, 0xe9, 0x38, 0xbe, 0x20, 0x00),
    UR_HOOK_CALL(0x407190, thunk_407190, 0x2b, 0x49, 0xfc, 0xe9, 0xe8, 0xb9, 0x20, 0x00),
    UR_HOOK_CALL(0x4071a0, thunk_4071a0, 0x2b, 0x49, 0xfc, 0xe9, 0x38, 0xb9, 0x20, 0x00),
    UR_HOOK_CALL(0x4071b0, thunk_4071b0, 0x2b, 0x49, 0xfc, 0xe9, 0xc8, 0xbc, 0x20, 0x00),
    UR_HOOK_CALL(0x4071c0, thunk_4071c0, 0x2b, 0x49, 0xfc, 0xe9, 0x58, 0xba, 0x20, 0x00),
    UR_HOOK_CALL(0x4071d0, thunk_4071d0, 0x2b, 0x49, 0xfc, 0xe9, 0x38, 0xbd, 0x20, 0x00),
    UR_HOOK_CALL(0x4071e0, thunk_4071e0, 0x2b, 0x49, 0xfc, 0xe9, 0x78, 0xbd, 0x20, 0x00),
    UR_HOOK_CALL(0x4071f0, thunk_4071f0, 0x2b, 0x49, 0xfc, 0xe9, 0xd8, 0xbc, 0x20, 0x00),
    UR_HOOK_CALL(0x407200, thunk_407200, 0x2b, 0x49, 0xfc, 0xe9, 0x38, 0xbd, 0x20, 0x00),
    UR_HOOK_CALL(0x407210, thunk_407210, 0x2b, 0x49, 0xfc, 0xe9, 0xa8, 0xba, 0x20, 0x00),
    UR_HOOK_CALL(0x407220, thunk_407220, 0x2b, 0x49, 0xfc, 0xe9, 0x38, 0xbb, 0x20, 0x00),
    UR_HOOK_CALL(0x407230, thunk_407230, 0x2b, 0x49, 0xfc, 0xe9, 0xb8, 0xbc, 0x20, 0x00),
    UR_HOOK_CALL(0x407240, thunk_407240, 0x2b, 0x49, 0xfc, 0xe9, 0x38, 0xbd, 0x20, 0x00),
    UR_HOOK_CALL(0x407250, thunk_407250, 0x2b, 0x49, 0xfc, 0xe9, 0x48, 0xbd, 0x20, 0x00),
    UR_HOOK_CALL(0x407260, thunk_407260, 0x2b, 0x49, 0xfc, 0xe9, 0x78, 0xbe, 0x20, 0x00),
    UR_HOOK_CALL(0x407270, thunk_407270, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0xbf, 0x20, 0x00),
    UR_HOOK_CALL(0x4072b0, thunk_4072b0, 0x2b, 0x49, 0xfc, 0xe9, 0x28, 0xbd, 0x20, 0x00),
    UR_HOOK_CALL(0x4072c0, thunk_4072c0, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x18, 0x0a, 0x00, 0x00, 0xe9, 0x32, 0xbb, 0x20, 0x00),
    UR_HOOK_CALL(0x4083a0, thunk_4083a0, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xd5, 0xfc, 0xff, 0xff),
    UR_HOOK_CALL(0x421870, thunk_421870, 0x2b, 0x49, 0xfc, 0xe9, 0x18, 0xd3, 0x04, 0x00),
    UR_HOOK_CALL(0x421880, thunk_421880, 0x2b, 0x49, 0xfc, 0xe9, 0x48, 0x99, 0x04, 0x00),
    UR_HOOK_CALL(0x421890, thunk_421890, 0x2b, 0x49, 0xfc, 0xe9, 0x68, 0xe1, 0x04, 0x00),
    UR_HOOK_CALL(0x4218a0, thunk_4218a0, 0x2b, 0x49, 0xfc, 0xe9, 0xd8, 0xdf, 0x04, 0x00),
    UR_HOOK_CALL(0x4218b0, thunk_4218b0, 0x2b, 0x49, 0xfc, 0xe9, 0x48, 0xd7, 0x04, 0x00),
    UR_HOOK_CALL(0x4218c0, thunk_4218c0, 0x2b, 0x49, 0xfc, 0xe9, 0xd8, 0xd2, 0x04, 0x00),
    UR_HOOK_CALL(0x4218d0, thunk_4218d0, 0x2b, 0x49, 0xfc, 0xe9, 0x58, 0xd4, 0x04, 0x00),
    UR_HOOK_CALL(0x4218e0, thunk_4218e0, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0xd7, 0x04, 0x00),
    UR_HOOK_CALL(0x4218f0, thunk_4218f0, 0x2b, 0x49, 0xfc, 0xe9, 0xe8, 0xd2, 0x04, 0x00),
    UR_HOOK_CALL(0x421900, thunk_421900, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0xd3, 0x04, 0x00),
    UR_HOOK_CALL(0x421910, thunk_421910, 0x2b, 0x49, 0xfc, 0xe9, 0xb8, 0xd2, 0x04, 0x00),
    UR_HOOK_CALL(0x421920, thunk_421920, 0x2b, 0x49, 0xfc, 0xe9, 0xd8, 0xdd, 0x04, 0x00),
    UR_HOOK_CALL(0x421930, thunk_421930, 0x2b, 0x49, 0xfc, 0xe9, 0x88, 0xdf, 0x04, 0x00),
    UR_HOOK_CALL(0x421940, thunk_421940, 0x2b, 0x49, 0xfc, 0xe9, 0x18, 0xdd, 0x04, 0x00),
    UR_HOOK_CALL(0x421950, thunk_421950, 0x2b, 0x89, 0xb8, 0xfb, 0xff, 0xff, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xcf, 0xfe, 0xff, 0xff),
    UR_HOOK_CALL(0x4243c0, thunk_4243c0, 0xb9, 0x80, 0xec, 0x6f, 0x00, 0xe9, 0x86, 0x41, 0x00, 0x00),
    UR_HOOK_CALL(0x428770, thunk_428770, 0xb9, 0x30, 0x3e, 0x70, 0x00, 0xe9, 0x46, 0xe0, 0x09, 0x00),
    UR_HOOK_CALL(0x428f80, thunk_428f80, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xd5, 0xfe, 0xff, 0xff),
    UR_HOOK_CALL(0x428fb0, thunk_428fb0, 0xb9, 0xa0, 0x3e, 0x70, 0x00, 0xe9, 0xd6, 0x92, 0x00, 0x00),
    UR_HOOK_CALL(0x432830, thunk_432830, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x35, 0xff, 0xff, 0xff),
    UR_HOOK_CALL(0x4406f0, thunk_4406f0, 0xe9, 0x8b, 0xdb, 0x1a, 0x00),
    UR_HOOK_CALL(0x445120, thunk_445120, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x55, 0xff, 0xff, 0xff),
    UR_HOOK_CALL(0x4482c0, thunk_4482c0, 0xe9, 0xfb, 0xe4, 0x07, 0x00),
    UR_HOOK_CALL(0x4483c0, thunk_4483c0, 0xe9, 0xab, 0xf2, 0x07, 0x00),
    UR_HOOK_CALL(0x47a760, thunk_47a760, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x55, 0xff, 0xff, 0xff),
    UR_HOOK_CALL(0x47a790, thunk_47a790, 0xb9, 0x38, 0x53, 0x80, 0x00, 0xe9, 0x06, 0x06, 0x00, 0x00),
    UR_HOOK_CALL(0x47a7c0, thunk_47a7c0, 0xb9, 0x80, 0xff, 0x7f, 0x00, 0xe9, 0xd6, 0x05, 0x00, 0x00),
    UR_HOOK_CALL(0x47afe0, thunk_47afe0, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x85, 0xfd, 0xff, 0xff),
    // code found after padding
    UR_HOOK(0x4041e0, mciwin_close_g, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x14, 0x0a, 0x00, 0x00),
    UR_HOOK(0x408410, invert_list_load, 0x68, 0x24, 0x28, 0x68, 0x00),
    UR_HOOK_CALL(0x4210f0, jump_617020, 0xe9, 0x2b, 0x5f, 0x1f, 0x00),
    UR_HOOK_CALL(0x456100, jump_616c60, 0xe9, 0x5b, 0x0b, 0x1c, 0x00),
    UR_HOOK(0x4219d0, battlewin_atexit_g, 0xb9, 0xd8, 0xee, 0x6e, 0x00),
    UR_HOOK(0x422eb0, battlewin_timer_g, 0xb9, 0xd8, 0xee, 0x6e, 0x00),
    UR_HOOK(0x422ec0, battlewin_timer_g, 0xb9, 0xd8, 0xee, 0x6e, 0x00),
    UR_HOOK_CALL(0x422ed0, battlewin_dtor_g, 0x83, 0xc1, 0x08, 0xe9, 0x28, 0x33, 0x1f, 0x00),
    UR_HOOK(0x4289c0, credits_close_g, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x44, 0x2d, 0x00, 0x00),
    UR_HOOK_CALL(0x428dc0, credits_step_2_g, 0xff, 0x81, 0x14, 0x0a, 0x00, 0x00, 0xe9, 0x35, 0xfe, 0xff, 0xff),
    UR_HOOK(0x43efe0, diplopop_atexit_g, 0xb9, 0x90, 0x39, 0x73, 0x00),
    UR_HOOK(0x43f0f0, diplopop_reset_g, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x98, 0x0a, 0x00, 0x00),
    UR_HOOK(0x447d10, uirec_slot_1c, 0x8b, 0x01, 0xff, 0x60, 0x1c),
    UR_HOOK(0x448290, bank_dtor_g, 0x68, 0xc0, 0x82, 0x44, 0x00),
    UR_HOOK_CALL(0x4482d0, fxwave_ctor_g, 0x56, 0x8b, 0xf1, 0xe8, 0x08, 0xe4, 0x07, 0x00),
    UR_HOOK(0x453a20, art_table_g, 0x53, 0x56, 0x57, 0x33, 0xdb),
    UR_HOOK(0x479900, multiwin_layout_g, 0x8b, 0x91, 0x58, 0x11, 0x00, 0x00),
    UR_HOOK(0x46fb20, mapwin_caption_g, 0x56, 0x8b, 0xf1, 0xc6, 0x05, 0xa0, 0x86, 0x9b, 0x00, 0x00),
    UR_HOOK(0x416dd0, nothing_0, LONE_RET),
    UR_HOOK(0x41a610, nothing_4, RET4),
    UR_HOOK(0x41af20, nothing_0, LONE_RET),
    UR_HOOK(0x41af30, nothing_0, LONE_RET),
    UR_HOOK(0x41af40, nothing_0, LONE_RET),
    UR_HOOK(0x442a00, nothing_0, LONE_RET),
    UR_HOOK(0x44ca00, nothing_0, LONE_RET),
    UR_HOOK(0x45c280, nothing_4, RET4),
    UR_HOOK(0x45c5b0, nothing_0, LONE_RET),
    UR_HOOK(0x45eb60, nothing_0, LONE_RET),
    UR_HOOK(0x45eb70, nothing_0, LONE_RET),
    UR_HOOK(0x471160, nothing_8, RET8),
    UR_HOOK(0x471170, nothing_8, RET8),
    UR_HOOK(0x471180, nothing_8, RET8),
    UR_HOOK(0x471190, nothing_8, RET8),
    UR_HOOK(0x4713a0, nothing_20, 0xc2, 0x14, 0x00, 0x90, 0x90),
    UR_HOOK(0x471d40, nothing_4, RET4),
    UR_HOOK(0x47f920, nothing_0, LONE_RET),
    UR_HOOK(0x47f930, nothing_0, LONE_RET),
    UR_HOOK(0x404280, nothing_0, LONE_RET),
    UR_HOOK(0x408710, nothing_0, LONE_RET),
    UR_HOOK(0x42bea0, nothing_0, LONE_RET),
    UR_HOOK(0x42bf00, nothing_0, LONE_RET),
    UR_HOOK(0x447220, nothing_0, LONE_RET),
    UR_HOOK(0x447230, nothing_0, LONE_RET),
    UR_HOOK(0x447240, nothing_0, LONE_RET),
    UR_HOOK(0x447250, nothing_0, LONE_RET),
    UR_HOOK(0x447260, nothing_0, LONE_RET),
    UR_HOOK(0x4472b0, nothing_0, LONE_RET),
    UR_HOOK(0x4472c0, nothing_0, LONE_RET),
    UR_HOOK(0x4472d0, nothing_0, LONE_RET),
    UR_HOOK(0x4472e0, nothing_0, LONE_RET),
    UR_HOOK(0x4472f0, nothing_0, LONE_RET),
    UR_HOOK(0x447300, nothing_0, LONE_RET),
    UR_HOOK(0x447690, nothing_0, LONE_RET),
    UR_HOOK(0x4476a0, nothing_0, LONE_RET),
    UR_HOOK(0x4476b0, nothing_0, LONE_RET),
    UR_HOOK(0x447c60, nothing_0, LONE_RET),
    UR_HOOK(0x447ca0, nothing_0, LONE_RET),
    UR_HOOK(0x447cb0, nothing_0, LONE_RET),
    UR_HOOK(0x447cc0, nothing_0, LONE_RET),
    UR_HOOK(0x44c820, nothing_0, LONE_RET),
    UR_HOOK(0x44c850, nothing_0, LONE_RET),
    UR_HOOK(0x44c8a0, nothing_0, LONE_RET),
    UR_HOOK(0x44c8b0, nothing_0, LONE_RET),
    UR_HOOK(0x44c8d0, nothing_0, LONE_RET),
    UR_HOOK(0x44c8e0, nothing_0, LONE_RET),
    UR_HOOK(0x44c8f0, nothing_0, LONE_RET),
    UR_HOOK(0x44c900, nothing_0, LONE_RET),
    UR_HOOK(0x44c930, nothing_0, LONE_RET),
    UR_HOOK(0x44c960, nothing_0, LONE_RET),
    UR_HOOK(0x44c9a0, nothing_0, LONE_RET),
    UR_HOOK(0x44c9d0, nothing_0, LONE_RET),
    UR_HOOK(0x44ca30, nothing_0, LONE_RET),
    UR_HOOK(0x44ca60, nothing_0, LONE_RET),
    UR_HOOK(0x44cac0, nothing_0, LONE_RET),
    UR_HOOK(0x44caf0, nothing_0, LONE_RET),
    UR_HOOK(0x44cb00, nothing_0, LONE_RET),
    UR_HOOK(0x44cb10, nothing_0, LONE_RET),
    UR_HOOK(0x44cb20, nothing_0, LONE_RET),
    UR_HOOK(0x45c170, nothing_0, LONE_RET),
    UR_HOOK(0x404270, nothing_4, RET4),
    UR_HOOK(0x428db0, nothing_4, RET4),
    UR_HOOK(0x4321f0, nothing_4, RET4),
    UR_HOOK(0x443e20, nothing_4, RET4),
    UR_HOOK(0x404260, nothing_8, RET8),
    UR_HOOK(0x404f80, nothing_8, RET8),
    UR_HOOK(0x41b4e0, nothing_8, RET8),
    UR_HOOK(0x41df40, nothing_8, RET8),
    UR_HOOK(0x41e4c0, nothing_8, RET8),
    UR_HOOK(0x431eb0, nothing_8, RET8),
    UR_HOOK(0x431fb0, nothing_8, RET8),
    UR_HOOK(0x432000, nothing_8, RET8),
    UR_HOOK(0x432160, nothing_8, RET8),
    UR_HOOK(0x432170, nothing_8, RET8),
    UR_HOOK(0x432180, nothing_8, RET8),
    UR_HOOK(0x432190, nothing_8, RET8),
    UR_HOOK(0x4321a0, nothing_8, RET8),
    UR_HOOK(0x4321b0, nothing_8, RET8),
    UR_HOOK(0x4321c0, nothing_8, RET8),
    UR_HOOK(0x4321d0, nothing_8, RET8),
    UR_HOOK(0x4321e0, nothing_8, RET8),
    UR_HOOK(0x432200, nothing_8, RET8),
    UR_HOOK(0x443d80, nothing_8, RET8),
    UR_HOOK(0x443d90, nothing_8, RET8),
    UR_HOOK(0x443da0, nothing_8, RET8),
    UR_HOOK(0x443db0, nothing_8, RET8),
    UR_HOOK(0x443dc0, nothing_8, RET8),
    UR_HOOK(0x443dd0, nothing_8, RET8),
    UR_HOOK(0x443de0, nothing_8, RET8),
    UR_HOOK(0x443df0, nothing_8, RET8),
    UR_HOOK(0x443e00, nothing_8, RET8),
    UR_HOOK(0x443e10, nothing_8, RET8),
    UR_HOOK(0x443e30, nothing_8, RET8),
    UR_HOOK(0x45cc80, nothing_8, RET8),
    UR_HOOK(0x45cc90, nothing_8, RET8),
    UR_HOOK(0x45cca0, nothing_8, RET8),
    UR_HOOK(0x45cdb0, nothing_8, RET8),
    UR_HOOK(0x47f940, nothing_8, RET8),
    UR_HOOK(0x47f950, nothing_8, RET8),
    UR_HOOK(0x406b20, nothing_12, 0xc2, 0x0c, 0x00, 0x90, 0x90),
    UR_HOOK(0x406b30, zero_0, 0x33, 0xc0, 0xc3, 0x90, 0x90),
    UR_HOOK(0x44c8c0, zero_0, 0x33, 0xc0, 0xc3, 0x90, 0x90),
    UR_HOOK(0x44c970, zero_0, 0x33, 0xc0, 0xc3, 0x90, 0x90),
    UR_HOOK(0x404250, zero_4, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    UR_HOOK(0x405b10, zero_4, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    UR_HOOK(0x443e40, zero_4, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    UR_HOOK(0x45d160, zero_4, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    UR_HOOK(0x406a80, zero_8, 0x33, 0xc0, 0xc2, 0x08, 0x00),
    UR_HOOK(0x404220, zero_12, 0x33, 0xc0, 0xc2, 0x0c, 0x00),
    UR_HOOK(0x404240, zero_16, 0x33, 0xc0, 0xc2, 0x10, 0x00),
    UR_HOOK(0x406840, one_0, 0xb8, 0x01, 0x00, 0x00, 0x00),
    UR_HOOK(0x4042a0, one_8, 0xb8, 0x01, 0x00, 0x00, 0x00),
    UR_HOOK(0x47b750, one_8, 0xb8, 0x01, 0x00, 0x00, 0x00),
    UR_HOOK(0x407f00, dtor_407f00, 0x55, 0x8b, 0xec, 0x6a, 0xff),
    UR_HOOK(0x4080b0, dtor_4080b0, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x7e, 0x48),
    UR_HOOK(0x404900, dtor_404900, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x30, 0x32, 0x00, 0x00),
    UR_HOOK(0x408470, centre_408470, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    UR_HOOK(0x4090c0, pair_index, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    UR_HOOK(0x40b120, fwd_40b120, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x14),
    UR_HOOK(0x404f90, fwd_404f90, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    UR_HOOK(0x406860, hide_406860, 0x8b, 0x81, 0xa8, 0x0a, 0x00, 0x00),
    UR_HOOK(0x4620c0, land_near, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x0c),
    UR_HOOK(0x450de0, cut_450de0, 0x55, 0x8b, 0xec, 0x68, 0x09, 0x01, 0x00, 0x00),
    UR_HOOK(0x450e30, cut_450e30, 0x55, 0x8b, 0xec, 0x68, 0x09, 0x01, 0x00, 0x00),
    UR_HOOK(0x450e80, cut_450e80, 0x55, 0x8b, 0xec, 0x68, 0x09, 0x01, 0x00, 0x00),
    UR_HOOK(0x450ed0, cut_450ed0, 0x55, 0x8b, 0xec, 0x68, 0x09, 0x01, 0x00, 0x00),
    UR_HOOK(0x450f30, cut_450f30, 0x55, 0x8b, 0xec, 0x68, 0x09, 0x01, 0x00, 0x00),
    UR_HOOK(0x450f90, cut_450f90, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),
    UR_HOOK(0x450fb0, cut_450fb0, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x18),
    UR_HOOK(0x44c7d0, help_line_add, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UR_HOOK(0x44c7f0, help_tech_into, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x10),
    UR_HOOK(0x44c830, help_tech_none, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),
    UR_HOOK(0x44cb80, help_join, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),
    UR_HOOK(0x44cbd0, help_popup_loop, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UR_HOOK(0x44b340, help_once, 0x55, 0x8b, 0xec, 0xa1, 0xbc, 0x91, 0x75, 0x00),
    UR_HOOK(0x4468f0, scroll_way, 0x55, 0x8b, 0xec, 0xa1, 0x3c, 0x3c, 0x7d, 0x00),
    UR_HOOK(0x455e50, buffer_once, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x88, 0x05, 0x00, 0x00),
    UR_HOOK(0x4595c0, textbox_init, 0xa1, 0x1c, 0x7b, 0x9b, 0x00),
    UR_HOOK(0x479270, marks_479270, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0x75, 0x08),
    UR_HOOK(0x43ef70, popup_load_5, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x18),
    UR_HOOK(0x441040, chat_to_pair, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x0c),
    UR_HOOK(0x4411f0, pair_clear, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x0c),
    UR_HOOK(0x442560, key_forward, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UR_HOOK(0x462080, init_462080, 0x6a, 0x01, 0xb9, 0x60, 0x40, 0x7d, 0x00),
    UR_HOOK_CALL(0x4620a0, exit_4620a0, 0xb9, 0xcc, 0x5a, 0x7f, 0x00, 0xe8, 0xe6, 0xee, 0xfb, 0xff),
    UR_HOOK(0x47a770, init_47a770, 0x6a, 0x00, 0x6a, 0x08, 0x68, 0x00, 0x10, 0x00, 0x00),
    UR_HOOK(0x47a7a0, init_47a7a0, 0x6a, 0x01, 0x6a, 0x28, 0x6a, 0xfb),
    UR_HOOK(0x47a860, netmsg_button, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x84, 0x53, 0x00, 0x00),
    UR_HOOK(0x46a530, fwd_46a530, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),
    UR_HOOK(0x46fc30, marks_clear, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x41, 0x04),
    UR_HOOK(0x46fc80, cache_clear_radius, 0x55, 0x8b, 0xec, 0x8b, 0x41, 0x04),
    UR_HOOK(0x46fce0, cache_clear_all, 0x8b, 0x41, 0x04, 0x56, 0x85, 0xc0),
    UR_HOOK(0x46fd20, cache_clear_alt, 0x55, 0x8b, 0xec, 0x8b, 0x41, 0x04),
    UR_HOOK(0x4712d0, terrain_poly_wrap, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UR_HOOK(0x46c020, editor_unk4, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x55, 0x08),
    UR_HOOK(0x468c20, draw_square, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08),
    UR_HOOK(0x46fa20, map_rect, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0x75, 0x08),
    UR_HOOK(0x415e60, bw_unk3, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UR_HOOK(0x404010, mciwin_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xe4, 0x06, 0x65, 0x00),
    UR_HOOK(0x4041c0, mciwin_playing_g, 0x81, 0xc1, 0x14, 0x0a, 0x00, 0x00),
    UR_HOOK(0x4042c0, mci_dtor_g, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xfb, 0x06, 0x65, 0x00),
    UR_HOOK(0x404310, mciwin_dtor_g, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x31, 0x07, 0x65, 0x00),
    UR_HOOK_CALL(0x4043a0, mciwin_scalar_dtor_g, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0xe8, 0x65, 0xff, 0xff, 0xff),
    UR_HOOK(0x4043d0, eaplayer_dtor_g, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x4e, 0x07, 0x65, 0x00),
    UR_HOOK(0x45f640, interlude_close, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    UR_HOOK(0x470fa0, map_win_open, 0x55, 0x8b, 0xec, 0x56, 0xbe, 0x01, 0x00, 0x00, 0x00),
    UR_HOOK(0x44af70, fame_clear, 0xb8, 0x40, 0x38, 0x9a, 0x00),
    UR_HOOK(0x44af90, fame_file, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    UR_HOOK(0x44b000, fame_load, 0x56, 0x68, 0x0c, 0x46, 0x68, 0x00),
    UR_HOOK(0x44b070, fame_save, 0x56, 0x68, 0x20, 0x46, 0x68, 0x00),
    UR_HOOK(0x4042b0, self_0, 0x8b, 0xc1, 0xc3, 0x90, 0x90),
    UR_HOOK(0x404230, arg_4, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    UR_HOOK(0x404210, show_one_8, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    UR_HOOK(0x404200, show_0, 0x8b, 0x01, 0xff, 0xa0, 0xe8, 0x00, 0x00, 0x00),
    UR_HOOK_CALL(0x404290, push0_5d56b0, 0x6a, 0x00, 0xe8, 0x19, 0x14, 0x1d, 0x00),
    UR_HOOK(0x447270, sound_set_6c, 0xc6, 0x41, 0x6c, 0x01, 0xc3),
    UR_HOOK(0x447280, sound_clear_6c, 0xc6, 0x41, 0x6c, 0x00, 0xc3),
    UR_HOOK(0x447290, sound_set_6d, 0xc6, 0x41, 0x6d, 0x01, 0xc3),
    UR_HOOK(0x4472a0, sound_clear_6d, 0xc6, 0x41, 0x6d, 0x00, 0xc3),
    UR_HOOK(0x447ab0, sound_set_6d, 0xc6, 0x41, 0x6d, 0x01, 0xc3),
    UR_HOOK(0x447bf0, sound_clear_6c, 0xc6, 0x41, 0x6c, 0x00, 0xc3),
    UR_HOOK(0x447be0, sound_set_6c_once, 0x8a, 0x41, 0x6c, 0x84, 0xc0),
    UR_HOOK(0x4476e0, sound_count_58, 0xff, 0x41, 0x58, 0xc3, 0x90),
    UR_HOOK(0x448280, sound_count_58, 0xff, 0x41, 0x58, 0xc3, 0x90),
    UR_HOOK(0x448310, sound_get_48, 0x8b, 0x41, 0x48, 0xc3, 0x90),
    UR_HOOK(0x448320, sound_get_44, 0x8b, 0x41, 0x44, 0xc3, 0x90),
    UR_HOOK(0x448330, sound_get_50, 0x8b, 0x41, 0x50, 0xc3, 0x90),
    UR_HOOK(0x448380, sound_flag_40, 0x8b, 0x41, 0x40, 0xc1, 0xe0, 0x1f),
    UR_HOOK(0x448340, sound_part_60, 0x8b, 0x49, 0x3c, 0x85, 0xc9),
};
#define UR_HOOK_COUNT ((int)(sizeof uirec_hooks / sizeof uirec_hooks[0]))

// ---- Hooks and the sweep ----------------------------------------------------------------------------------------------

// The modules whose hooks have cases here (the functions written in the screens' files stay hooked in their own
// modules, so that CHIRON_SKIP gives them back with the rest of their class).
extern struct hook_module help_module;
extern struct hook_module maininterface_module, datalink_module, basewin_module, artload_module, filebox_module, diplopop_module,
    battlewin_module, diplowin_module, popup_module;
static struct hook_module *const ur_modules[] = {&uirec_module, &help_module, &maininterface_module, &datalink_module, &basewin_module, &artload_module, &filebox_module, &diplopop_module, &battlewin_module, &diplowin_module, &popup_module};

static void uirec_sweep(void) {
    if (!ur_init()) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    for (unsigned m = 0; m < sizeof ur_modules / sizeof ur_modules[0]; m++)
        for (int i = 0; i < ur_modules[m]->count; i++) {
            const struct hook *h = &ur_modules[m]->hooks[i];
            const struct ur_case *c = NULL;
            for (int k = 0; k < (int)(sizeof ur_cases / sizeof ur_cases[0]); k++)
                if (ur_cases[k].addr == h->addr) c = &ur_cases[k];
            struct ur_case dflt = {0};
            if (!c && m) continue;  // another module's function without a case here
            if (!c) {
                dflt.addr = h->addr, c = &dflt;
                // (the bare `ret` stubs leave eax as it was, which no caller reads)
                static void *const voids[] = {nothing_0,      nothing_4,         nothing_8,     nothing_12,    nothing_20,
                                              sound_set_6c,   sound_clear_6c,    sound_set_6d,  sound_clear_6d,
                                              sound_set_6c_once, sound_count_58};
                for (unsigned v = 0; v < sizeof voids / sizeof voids[0]; v++)
                    if (h->ours == voids[v]) dflt.flags = UR_VOID;
            }
            if (!h->original || !*h->original) continue;
            ur_check(c, *h->original, h->ours, h->stats);
        }
    hooks_sweeping = sweeping;
}

struct hook_module uirec_module = {"uirec", uirec_hooks, UR_HOOK_COUNT, uirec_sweep, NULL, -1};
