// Host steps for src/engine/jackdd.c, whose functions no game path reaches: each runs them by the game's addresses on
// scratch objects (so the original runs in one snapcheck mode and Chiron's in the other) and puts what they did in a
// state region, one slot a variant, also written to the log.
//
// `ddw_life V` (jackdd.scene): the DirectDraw display wrapper, its error text and the DirectX set-up search. The
// DirectDraw, window, class, metrics and file calls are import-table slots swapped for recorders; the popup (0x627260),
// the set-up search (when the error text is checked on its own) and atexit (0x645398) are replaced for the step by a
// jump to a recorder and put back. Each recorder hashes its arguments (strings by content, pointers as tokens) into the
// variant's slot, and answers as scripted. The game's words the variants change are saved and put back; the variants
// with the logo leave it in the main Buffer, which the next redraw covers.
//
// `pool_life 0` (pool.scene): the page pool's life on a scratch object, its words and arenas hashed by their offsets from
// the block (the block is a large heap block, 64 KB-aligned under CHIRON_FIXED_TIME).
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "code.h"
#include "game.h"

#define STD __attribute__((stdcall))
#define THIS __attribute__((thiscall))

void scene_live_state(const char *name, const void *p, size_t size);  // scene.c

static uint32_t h_;
static void note(uint32_t v) { h_ = (h_ ^ v) * 16777619u; }
static void note_block(const void *p, size_t n) {
    for (size_t i = 0; p && i < n; i++) note(((const uint8_t *)p)[i]);
}
static void note_str(const char *s) {
    note(s != NULL);
    if (s) note_block(s, strlen(s) + 1);
}
static uint32_t *w32(uint32_t addr) { return (uint32_t *)game_at(addr); }
static void *fn(uint32_t addr) { return (void *)(uintptr_t)game_va(addr); }

// A game function replaced for the step by a jump to a recorder, and put back.
struct patch {
    uint32_t addr;
    uint8_t saved[5];
};
static void patch_on(struct patch *p, uint32_t addr, void *to) {
    p->addr = addr;
    memcpy(p->saved, game_at(addr), 5);
    code_put_rel32(game_at(addr), 0xe9, (uint32_t)(uintptr_t)to);
}
static void patch_off(struct patch *p) { memcpy(game_at(p->addr), p->saved, 5); }
// An import slot swapped, and put back.
struct swap {
    uint32_t slot, old;
};
static void swap_on(struct swap *s, uint32_t slot, void *to) {
    s->slot = slot, s->old = *w32(slot);
    *w32(slot) = (uint32_t)(uintptr_t)to;
}
static void swap_off(struct swap *s) { *w32(s->slot) = s->old; }

static void log_slots(const char *name, const uint32_t *v, int n) {
    for (int i = 0; i < n; i++) fprintf(stderr, "chiron: %s slot %d %08x\n", name, i, v[i]);
}

// ---- `ddw_life V` ------------------------------------------------------------------------------------------------

enum { FAKE_HWND = 0x4d570000, FAKE_LIB = 0x4d571000, FAKE_FIND = 0x4d572000, FAKE_BITS = 0x4d573000 };
struct mock {
    void **vt;
    uint32_t kind;
};
static struct mock m_dd = {0, 1}, m_surf = {0, 2};
static uint32_t fail_key;  // the call (kind << 8 | slot) that fails, at its fail_nth time
static int fail_nth, calls;
static int pop_answers[8], pop_n;  // the popup's answers in turn (then -1)
static int pop_retry[8];          // 0x9bc070 set with each answer
static int cd_mask;               // drives (bit 0 = A:) that are CD-ROMs
static int find_ok_at;            // the FindFirstFile call (from 1) that finds the file, 0 none
static int finds, lib_fail, proc_fail, version_answer, dx_setup_answer;

static uint32_t tok(const void *p) {
    if (!p) return 0;
    if (p == &m_dd) return 0x100;
    if (p == &m_surf) return 0x200;
    if ((uintptr_t)p == *w32(0x9b7b28)) return 1;
    if ((uintptr_t)p == FAKE_HWND) return 2;
    if ((uintptr_t)p == FAKE_LIB) return 3;
    if ((uintptr_t)p == FAKE_BITS) return 4;
    if ((uintptr_t)p >= FAKE_FIND && (uintptr_t)p < FAKE_FIND + 0x100) return 0x300 + (uint32_t)((uintptr_t)p - FAKE_FIND);
    return 0xff;
}
static int call(uint32_t kind, uint32_t slot) {
    note(kind << 8 | slot);
    calls++;
    return (kind << 8 | slot) == fail_key && --fail_nth == 0;
}
enum { FAIL = (int)0x88760064u };  // DDERR_INVALIDMODE

static uint32_t STD m_release(struct mock *o) { return (uint32_t)call(o->kind, 2); }
static uint32_t STD m_restore(struct mock *o) { return call(o->kind, 19) ? (uint32_t)FAIL : 0; }
static uint32_t STD m_coop(struct mock *o, void *hwnd, uint32_t flags) {
    note(tok(hwnd)), note(flags);
    return call(o->kind, 20) ? (uint32_t)FAIL : 0;
}
static uint32_t STD m_mode(struct mock *o, int w, int h, int bpp) {
    note((uint32_t)w), note((uint32_t)h), note((uint32_t)bpp);
    return call(o->kind, 21) ? (uint32_t)FAIL : 0;
}
static uint32_t STD m_lock(struct mock *o, void *rect, uint32_t *desc, uint32_t flags, void *event) {
    note(tok(rect)), note_block(desc, 0x6c), note(flags), note(tok(event));
    if (call(o->kind, 25)) return (uint32_t)FAIL;
    desc[4] = 0x1234, desc[9] = FAKE_BITS;
    return 0;
}
static uint32_t STD m_unlock(struct mock *o, void *bits) {
    note(tok(bits));
    return call(o->kind, 32) ? (uint32_t)FAIL : 0;
}
static void *vt[34];
static void mocks_init(void) {
    vt[2] = (void *)m_release, vt[19] = (void *)m_restore, vt[20] = (void *)m_coop, vt[21] = (void *)m_mode;
    vt[25] = (void *)m_lock, vt[32] = (void *)m_unlock;
    m_dd.vt = m_surf.vt = vt;
}
static uint32_t STD m_dd_create(void *guid, void **out, void *outer) {
    note(tok(guid)), note(tok(outer));
    if (call(0x10, 0)) return (uint32_t)FAIL;
    *out = &m_dd;
    return 0;
}
static int STD m_destroy_window(void *hwnd) { return note(tok(hwnd)), call(0x11, 0), 1; }
static int STD m_unregister(const char *name, uint32_t inst) {
    note_str(name), note(inst == *w32(0x9b7b14));
    return call(0x12, 0), 1;
}
static int STD m_metrics(int which) {
    note((uint32_t)which), call(0x13, 0);
    return which == 0 ? (int)*w32(0x9b7510) : which == 1 ? -(int)*w32(0x9b7514) : 0;
}
static int m_popup(const char *label, const char *file, int flags, int arg) {
    note_str(label), note_str(file), note((uint32_t)flags), note((uint32_t)arg);
    note_block(game_at(0x9bb5e8), 0x100), note(*w32(0x9bb598));  // text and number variables 0
    call(0x14, 0);
    int k = pop_n++;
    if (k >= 8) return -1;
    *w32(0x9bc070) = (uint32_t)pop_retry[k];
    return pop_answers[k];
}
static int m_dx_setup(void) { return call(0x15, 0), dx_setup_answer; }
static int m_atexit(void *f) { return note(f == fn(0x635450)), call(0x16, 0), 0; }
static int STD m_drive_type(const char *path) {
    note_str(path), call(0x17, 0);
    int d = path[0] - 'A';
    return d >= 0 && d < 26 && (cd_mask >> d & 1) ? 5 : 3;
}
static void *STD m_find_first(const char *path, void *data) {
    note_str(path), note(data != NULL), call(0x18, 0);
    return ++finds == find_ok_at ? (void *)(uintptr_t)(FAKE_FIND + finds) : (void *)(intptr_t)-1;
}
static int STD m_find_close(void *h) { return note(tok(h)), call(0x19, 0), 1; }
static void *STD m_load_library(const char *path) {
    note_str(path);
    return call(0x1a, 0) || lib_fail ? NULL : (void *)(uintptr_t)FAKE_LIB;
}
static int STD m_dx_run(void *hwnd, void *dir, uint32_t flags) {
    note(tok(hwnd)), note(tok(dir)), note(flags);
    return call(0x1b, 0), 0;
}
static int STD m_dx_version(uint32_t *version, uint32_t *revision) {
    note(version != NULL), note(revision != NULL), call(0x1c, 0);
    *version = 0x40005;
    return version_answer;
}
static void *STD m_get_proc(void *lib, const char *name) {
    note(tok(lib)), note_str(name);
    int k = call(0x1d, 0);
    if (proc_fail && proc_fail-- == 1) return NULL;
    (void)k;
    return strstr(name, "Version") ? (void *)m_dx_version : (void *)m_dx_run;
}
static int STD m_get_cwd(int n, char *buf) {
    note((uint32_t)n), call(0x1e, 0);
    strcpy(buf, "C:\\cwd");
    return 6;
}
static int STD m_set_cwd(const char *path) { return note_str(path), call(0x1f, 0), 1; }
static int STD m_free_library(void *lib) { return note(tok(lib)), call(0x20, 0), 1; }

// The Windows file dialog (0x634c30, 0x634cf0): GetSaveFileNameA and GetOpenFileNameA record the OPENFILENAME they
// are handed, pointers as offsets into the wrapper, and answer as scripted.
static uint8_t *dlg_obj;
static int dlg_answer;
static uint32_t dlg_off(uint32_t p) { return p ? p - (uint32_t)(uintptr_t)dlg_obj : 0xffffffff; }
static int STD m_file_dialog(const uint32_t *ofn) {
    call(0x21, 0);
    note(ofn[0]), note(ofn[1]), note(ofn[2]), note(dlg_off(ofn[3])), note(ofn[4]), note(ofn[5]), note(ofn[6]);
    note(dlg_off(ofn[7])), note(ofn[8]), note(dlg_off(ofn[9])), note(ofn[10]), note(dlg_off(ofn[11]));
    note(ofn[12]), note(ofn[13]), note(ofn[14]), note(dlg_off(ofn[15]));
    note(ofn[16]), note(ofn[17]), note(ofn[18]);
    return dlg_answer;
}
// The wrapper's run with a known word where the original's frame leaves the filter index unset (0x34 below the entry's
// stack pointer, so 0x38 below the caller's before the call).
static void *call_windlg(uint32_t addr, void *obj, uint32_t stale) {
    void *r;
    __asm__ volatile("movl %3, -0x38(%%esp)\n\t"
                     "call *%2"
                     : "=a"(r), "+c"(obj)
                     : "r"(fn(addr)), "r"(stale)
                     : "edx", "memory", "cc");
    return r;
}

static uint32_t ddw_state[32];
typedef int(THIS *mode_fn)(void *, int, int, int, int);

static void ddw_object(uint32_t *o, int open) {
    memset(o, 0xab, 0x20);
    if (open) {
        o[0] = FAKE_HWND, o[1] = (uint32_t)(uintptr_t)&m_dd, o[3] = (uint32_t)(uintptr_t)&m_surf;
        o[4] = FAKE_BITS;
    } else o[0] = o[1] = o[3] = o[4] = 0;
}
static void note_object(const uint32_t *o) {
    note(tok((void *)(uintptr_t)o[0])), note(tok((void *)(uintptr_t)o[1])), note(o[2]);
    note(tok((void *)(uintptr_t)o[3])), note(tok((void *)(uintptr_t)o[4]));
    note(o[5]), note(o[6]), note(o[7]);
}

int scene_ddw_life(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (v < 0 || v >= 32) return -1;
    mocks_init();
    h_ = 2166136261u, fail_key = 0, fail_nth = 1, calls = 0, pop_n = 0, cd_mask = 0, find_ok_at = 0, finds = 0;
    lib_fail = 0, proc_fail = 0, version_answer = 1, dx_setup_answer = 5;
    memset(pop_answers, 0xff, sizeof pop_answers), memset(pop_retry, 0, sizeof pop_retry);
    static uint8_t saved_text[0xa80], saved_wrapper[0x20];
    memcpy(saved_text, game_at(0x9bb570), sizeof saved_text);
    memcpy(saved_wrapper, game_at(0x9be618), sizeof saved_wrapper);
    uint32_t saved_retry = *w32(0x9bc070), saved_sw = *w32(0x9b7b1c), saved_sh = *w32(0x9b7b20);
    uint32_t saved_flag = *w32(0x9b8dd0);
    struct swap swaps[16];
    int ns = 0;
    swap_on(&swaps[ns++], 0x669018, (void *)m_dd_create);
    swap_on(&swaps[ns++], 0x66930c, (void *)m_destroy_window);
    swap_on(&swaps[ns++], 0x6692a4, (void *)m_unregister);
    swap_on(&swaps[ns++], 0x669334, (void *)m_metrics);
    swap_on(&swaps[ns++], 0x669140, (void *)m_drive_type);
    swap_on(&swaps[ns++], 0x6690e0, (void *)m_find_first);
    swap_on(&swaps[ns++], 0x66911c, (void *)m_find_close);
    swap_on(&swaps[ns++], 0x669120, (void *)m_load_library);
    swap_on(&swaps[ns++], 0x669124, (void *)m_get_proc);
    swap_on(&swaps[ns++], 0x6690e4, (void *)m_get_cwd);
    swap_on(&swaps[ns++], 0x669114, (void *)m_set_cwd);
    swap_on(&swaps[ns++], 0x669128, (void *)m_free_library);
    struct patch pop, dxs, ate;
    patch_on(&pop, 0x627260, (void *)m_popup);
    int with_dxs = v < 13;
    if (with_dxs) patch_on(&dxs, 0x628f30, (void *)m_dx_setup);
    patch_on(&ate, 0x645398, (void *)m_atexit);
    int mw = (int)*w32(0x9b7510), mh = -(int)*w32(0x9b7514);
    uint32_t o[8];
    int answer = 0;
    mode_fn set_mode = fn(0x635510);
    switch (v) {
    case 0: {  // the constructor, lock, unlock and release
        memset(o, 0xab, sizeof o);
        ((void *(THIS *)(void *))fn(0x6354d0))(o);
        note_object(o);
        typedef void *(THIS * lock_fn)(void *);
        typedef void(THIS * void_fn)(void *);
        lock_fn lock = fn(0x6357d0);
        void_fn unlock = fn(0x635840), release = fn(0x635750);
        note(tok(lock(o)));                         // no surface
        o[3] = (uint32_t)(uintptr_t)&m_surf;
        fail_key = 0x219;
        note(tok(lock(o))), note_object(o);         // refused
        note(tok(lock(o))), note_object(o);         // locked
        note(tok(lock(o))), note_object(o);         // already
        unlock(o), note_object(o);
        unlock(o), note_object(o);                  // nothing locked
        ddw_object(o, 1);
        release(o), note_object(o);
        release(o), note_object(o);                 // nothing open
        o[3] = 0, o[4] = FAKE_BITS, o[1] = (uint32_t)(uintptr_t)&m_dd;
        release(o), note_object(o);                 // bits but no surface
        break;
    }
    case 1: {  // the static initializer and the release at exit
        memset(game_at(0x9be618), 0xab, 0x20);
        answer = ((int (*)(void))fn(0x635410))();
        note_object(game_at(0x9be618));
        ddw_object(game_at(0x9be618), 1);
        ((void (*)(void))fn(0x635450))();
        note_object(game_at(0x9be618));
        break;
    }
    case 2: ddw_object(o, 1), answer = set_mode(o, 640, 480, 0, 1), note_object(o); break;  // no bits a pixel
    case 3: {  // no window
        uint32_t hwnd = *w32(0x9b7b28);
        *w32(0x9b7b28) = 0;
        ddw_object(o, 1), answer = set_mode(o, 640, 480, 16, 0);
        *w32(0x9b7b28) = hwnd;
        note_object(o);
        break;
    }
    case 4: case 5: case 6: case 7: {  // a refusal: the create, the first level, the mode, the second level
        ddw_object(o, v != 4);
        fail_key = v == 4 ? 0x1000 : v == 6 ? 0x115 : 0x114;
        fail_nth = v == 7 ? 2 : 1;
        if (v == 5) pop_answers[0] = 0;
        answer = set_mode(o, v == 4 ? 0 : 640, 480, 16, 0);
        note_object(o);
        break;
    }
    case 8: ddw_object(o, 1), answer = set_mode(o, 640, 480, 16, 0), note_object(o); break;
    case 9: ddw_object(o, 0), answer = set_mode(o, mw, mh, 8, 1), note_object(o); break;
    case 10: ddw_object(o, 0), answer = ((int(THIS *)(void *, int))fn(0x6354f0))(o, 8), note_object(o); break;
    case 11: {
        ddw_object(game_at(0x9be618), 1);
        answer = ((int (*)(int, int, int, int))fn(0x5f2c40))(800, 600, 16, 0);
        note_object(game_at(0x9be618));
        break;
    }
    case 12: {  // the error text: every code of the switch, its neighbours and others, then a popup that goes on
        typedef int(THIS * err_fn)(void *, int32_t);
        err_fn err = fn(0x635870);
        static const uint32_t bases[] = {0x88760000, 0x80004000, 0x80070000, 0x80040000};
        for (int k = 0; k < 4; k++)
            for (int i = 0; i < 0x260; i++) {
                int32_t hr = (int32_t)(bases[k] + (uint32_t)i);
                pop_n = 0;
                int r = err(o, hr);
                note((uint32_t)r);
            }
        pop_n = 0, pop_answers[0] = 2;
        note((uint32_t)err(o, (int32_t)0x88760064));
        pop_n = 0, pop_answers[0] = 0, dx_setup_answer = 7;
        answer = err(o, 0x1234);
        break;
    }
    // The set-up search: no file on the CD-ROM drives and a popup that cancels; a refused library; each missing entry
    // point; a version with the version popup cancelled or answering 1; the set-up run with and without the game's
    // window; a first look that finds nothing and a second that does.
    case 13: cd_mask = 1 << 3 | 1 << 5, find_ok_at = 0; goto setup;
    case 14: cd_mask = 1 << 3, find_ok_at = 1, lib_fail = 1; goto setup;
    case 15: cd_mask = 1 << 3, find_ok_at = 1, proc_fail = 1; goto setup;
    case 16: cd_mask = 1 << 3, find_ok_at = 1, proc_fail = 2; goto setup;
    case 17: cd_mask = 1 << 4, find_ok_at = 1, version_answer = 0; goto setup;
    case 18: cd_mask = 1 << 4, find_ok_at = 1, pop_answers[0] = 1; goto setup;
    case 19: cd_mask = 1 << 3 | 1 << 7, find_ok_at = 2, pop_answers[0] = 0, *w32(0x9b8dd0) = 1; goto setup;
    case 20: cd_mask = 1 << 3, find_ok_at = 1, version_answer = 0, pop_answers[0] = 2, *w32(0x9b8dd0) = 0; goto setup;
    case 21:
        cd_mask = 1 << 2, find_ok_at = 2, pop_answers[0] = 3, pop_retry[0] = 1, pop_answers[1] = 0;
        goto setup;
    case 22: cd_mask = 1 << 2, find_ok_at = 0, pop_answers[0] = 3, pop_retry[0] = 2; goto setup;
    setup:
        answer = ((int (*)(void))fn(0x628f30))();
        break;
    case 23: case 24: {  // the file dialog's two runs: title or none, extension and folder or none, answered or not
        static uint8_t obj[0x420];
        struct swap fd;
        swap_on(&fd, v == 23 ? 0x669394 : 0x669398, (void *)m_file_dialog);
        dlg_obj = obj;
        for (int k = 0; k < 4; k++) {
            memset(obj, 0, sizeof obj);
            strcpy((char *)obj, "old name.sav");
            if (k & 1) strcpy((char *)obj + 0x104, "title.sav");
            strcpy((char *)obj + 0x30c, "Saves");
            if (k & 2) strcpy((char *)obj + 0x414, "SAV"), strcpy((char *)obj + 0x418, "saves");
            dlg_answer = k == 1 || k == 2;
            void *r = call_windlg(v == 23 ? 0x634c30 : 0x634cf0, obj, 0x5ca1e + (uint32_t)k);
            note(r ? (uint32_t)((uint8_t *)r - obj) : 0xffffffff), note_block(obj, 0x30c);
        }
        swap_off(&fd);
        break;
    }
    case 25: {  // the dialog wrapper's folder setter and reset (a long folder runs past the wrapper's 0x41c bytes)
        static uint8_t obj[0x540];
        typedef int(__attribute__((thiscall)) * folder_fn)(void *, const char *);
        typedef void(__attribute__((thiscall)) * reset_fn)(void *);
        folder_fn folder = fn(0x634f20);
        reset_fn reset = fn(0x634f70);
        static char longer[0x110];
        memset(obj, 0x5a, sizeof obj);
        note((uint32_t)folder(obj, "saves\\maps")), note_block(obj + 0x410, 0x10);
        memset(longer, 'a', sizeof longer - 1);
        longer[0x105] = 0;
        note((uint32_t)folder(obj, longer)), note_block(obj + 0x410, 0x10);  // 0x105 bytes: refused
        longer[0x105] = 'a', longer[0x104] = 0;
        note((uint32_t)folder(obj, longer)), note(obj[0x418 + 0x103]), note(obj[0x418 + 0x104]);  // 0x104: taken
        note((uint32_t)folder(obj, NULL)), note_block(obj + 0x410, 0x10);
        memset(obj, 0x5a, sizeof obj);
        reset(obj);
        for (unsigned i = 0; i < sizeof obj; i++)
            if (i < 0x410 || i >= 0x414) note(obj[i]);
        note(*(uint32_t *)(obj + 0x410) == (uint32_t)(uintptr_t)(obj + 0x30c));
        break;
    }
    default: break;
    }
    note((uint32_t)answer);
    note(*w32(0x9b7b1c)), note(*w32(0x9b7b20));
    patch_off(&ate);
    if (with_dxs) patch_off(&dxs);
    patch_off(&pop);
    while (ns) swap_off(&swaps[--ns]);
    memcpy(game_at(0x9bb570), saved_text, sizeof saved_text);
    memcpy(game_at(0x9be618), saved_wrapper, sizeof saved_wrapper);
    *w32(0x9bc070) = saved_retry, *w32(0x9b7b1c) = saved_sw, *w32(0x9b7b20) = saved_sh, *w32(0x9b8dd0) = saved_flag;
    ddw_state[v] = h_;
    log_slots("ddw", ddw_state, 32);
    scene_live_state("ddw", ddw_state, sizeof ddw_state);
    return answer;
}

// ---- `pool_life 0` -----------------------------------------------------------------------------------------------

static uint32_t pool_state[16];
static int pool_slot;
static void note_pool(const uint32_t *p) {
    uint32_t base = p[0];
    note(base != 0), note(base & 0xffff), note(p[1]), note(p[2] != 0), note(p[3]);
    if (!p[2]) return;
    const uint32_t *const *arenas = (const uint32_t *const *)(uintptr_t)p[2];
    for (uint32_t i = 0; i < p[3] + 1 && i < 64; i++) {
        const uint32_t *a = arenas[i];
        note(a != NULL);
        if (!a) continue;
        note(*(const uint8_t *)a), note(a[1] - base), note(a[2] - base), note(a[3]), note(a[4]);
    }
}
static void pool_end(void) {
    pool_state[pool_slot++ & 15] = h_;
    h_ = 2166136261u;
}
int scene_pool_life(int v, int b, int c, int d) {
    (void)v, (void)b, (void)c, (void)d;
    typedef void *(THIS * ctor_fn)(void *);
    typedef void *(THIS * ctor_n_fn)(void *, int);
    typedef int(THIS * init_fn)(void *, int);
    typedef void *(THIS * take_fn)(void *, int);
    typedef void(THIS * free_fn)(void *);
    ctor_fn ctor = fn(0x634fb0);
    ctor_n_fn ctor_n = fn(0x634fc0);
    init_fn init = fn(0x635050);
    take_fn take_fresh = fn(0x635370), take = fn(0x6353c0);
    free_fn pool_free = fn(0x634fe0);
    uint32_t p[4];
    h_ = 2166136261u, pool_slot = 0;
    memset(p, 0xab, sizeof p);
    note(ctor(p) == p), note_pool(p);
    note(take(p, 16) != NULL), note(take_fresh(p, 16) != NULL);  // no block
    pool_end();
    note(ctor_n(p, 3) == p), note_pool(p);
    pool_end();
    // Takes: fresh arenas first, then any with room, sizes up to a whole page and past it.
    static const int sizes[] = {0x10000, 16, 100, 0x8000, 0xffff, 0x10000, 1, 0x7000, 0x9000, 40, 0xfff0, 3};
    for (int round = 0; round < 2; round++) {
        {  // a take of exactly the room the first arena with any (a fresh one, for take_fresh) has left
            const uint32_t *const *arenas = (const uint32_t *const *)(uintptr_t)p[2];
            for (uint32_t i = 0; i < p[3] + 1; i++)
                if (arenas[i][4] && (round || !(arenas[i][2] & 0xffff))) {
                    uint8_t *q = round ? take(p, (int)arenas[i][4]) : take_fresh(p, (int)arenas[i][4]);
                    note(q ? (uint32_t)(q - (uint8_t *)(uintptr_t)p[0]) : 0xffffffff);
                    break;
                }
        }
        for (unsigned k = 0; k < sizeof sizes / sizeof *sizes; k++) {
            uint8_t *q = round ? take(p, sizes[k]) : take_fresh(p, sizes[k]);
            note(q ? (uint32_t)(q - (uint8_t *)(uintptr_t)p[0]) : 0xffffffff);
        }
        note_pool(p);
        pool_end();
    }
    note((uint32_t)init(p, 1)), note_pool(p);  // again over the old block
    note(take_fresh(p, 0x100) != NULL), note_pool(p);
    pool_end();
    note((uint32_t)init(p, 0)), note_pool(p);  // the first arena made twice
    note(take(p, 0x20) != NULL), note_pool(p);
    pool_end();
    pool_free(p), note_pool(p);
    pool_free(p), note_pool(p);
    pool_end();
    log_slots("pool", pool_state, 16);
    scene_live_state("pool", pool_state, sizeof pool_state);
    return 0;
}

// ---- `jq_life 0` -------------------------------------------------------------------------------------------------
//
// The video player's chunk queue (0x63e540..0x63e85f) on a scratch queue, with mem_get (0x5d4510) and free
// (0x644ef2) patched to a pool of the step's own whose memory starts as a known pattern (so the unset words the
// original leaves in a node without data are the same in both modes) and whose allocations can be refused. Each stage
// hashes the answers, the allocation and free log and the queue (nodes as pool offsets) into a slot of `jq`.
static uint8_t jq_pool[0x4000] __attribute__((aligned(16)));
static uint32_t jq_used;
static int jq_allocs, jq_fail_at;
static uint32_t jq_off(const void *p) {
    const uint8_t *q = p;
    return q >= jq_pool && q < jq_pool + sizeof jq_pool ? (uint32_t)(q - jq_pool) : (p ? 0xeeeeeeee : 0xffffffff);
}
static void *m_jq_get(uint32_t n) {
    note(0x6e7), note(n);
    if (++jq_allocs == jq_fail_at) return NULL;
    uint32_t size = (n + 15) & ~15u;
    if (jq_used + size > sizeof jq_pool) return NULL;
    void *p = jq_pool + jq_used;
    jq_used += size;
    return p;
}
static void m_jq_free(void *p) { note(0xf7ee), note(jq_off(p)); }
struct jq_node_s {
    uint32_t a, b, data, size, next;
};
static void note_queue(const uint32_t *q) {
    note(jq_off((void *)(uintptr_t)q[0])), note(jq_off((void *)(uintptr_t)q[1])), note(q[2]), note(q[3]);
    const struct jq_node_s *n = (const struct jq_node_s *)(uintptr_t)q[0];
    for (int k = 0; n && k < 64; k++, n = (const struct jq_node_s *)(uintptr_t)n->next) {
        note(n->a), note(n->b), note(jq_off((void *)(uintptr_t)n->data)), note(n->size);
        if (n->data && (uint8_t *)(uintptr_t)n->data >= jq_pool && n->size < 0x100)
            note_block((void *)(uintptr_t)n->data, n->size);
    }
}
static uint32_t jq_state[16];
int scene_jq_life(int v, int b, int c, int d) {
    (void)v, (void)b, (void)c, (void)d;
    typedef void(__attribute__((thiscall)) * init_fn)(uint32_t *, int32_t);
    typedef void(__attribute__((thiscall)) * close_fn)(uint32_t *);
    typedef int(__attribute__((thiscall)) * put_fn)(uint32_t *, const void *, uint32_t, uint32_t, uint32_t);
    typedef int(__attribute__((thiscall)) * put_out_fn)(uint32_t *, uint8_t **, uint32_t, uint32_t, uint32_t);
    typedef uint8_t *(__attribute__((thiscall)) * peek_fn)(uint32_t *, uint32_t *, uint32_t *);
    init_fn init = fn(0x63e540);
    close_fn close_q = fn(0x63e590), drop = fn(0x63e820);
    put_fn put = fn(0x63e5e0);
    put_out_fn put_out = fn(0x63e6e0);
    peek_fn peek = fn(0x63e7f0);
    struct patch pg, pf;
    patch_on(&pg, 0x5d4510, (void *)m_jq_get);
    patch_on(&pf, 0x644ef2, (void *)m_jq_free);
    memset(jq_pool, 0xc5, sizeof jq_pool);
    jq_used = 0, jq_allocs = 0, jq_fail_at = 0, h_ = 2166136261u;
    static const char text[] = "a chunk of made-up video";
    uint32_t q[4] = {0, 0xdead, 7, 9};
    int slot = 0;
    init(q, 4), note_queue(q);
    note((uint32_t)put(q, text, 10, 1, 2)), note((uint32_t)put(q, NULL, 6, 3, 4)), note((uint32_t)put(q, text, 0, 5, 6));
    note_queue(q), jq_state[slot++] = h_;
    uint8_t *out = (uint8_t *)1;
    note((uint32_t)put_out(q, &out, 12, 7, 8)), note(jq_off(out));
    note((uint32_t)put(q, text, 3, 9, 10)), note((uint32_t)put_out(q, &out, 3, 9, 10)), note(jq_off(out));  // full
    note((uint32_t)put_out(q, NULL, 3, 9, 10));
    note_queue(q), jq_state[slot++] = h_;
    uint32_t a = 0x11, bb = 0x22;
    note(jq_off(peek(q, &a, &bb))), note(a), note(bb), note(jq_off(peek(q, NULL, NULL)));
    drop(q), drop(q), note(jq_off(peek(q, &a, NULL))), note(a);
    drop(q), note(jq_off(peek(q, NULL, &bb))), note(bb);
    note_queue(q), jq_state[slot++] = h_;
    // A size-0 put_out hands back the node's unset word.
    note((uint32_t)put_out(q, &out, 0, 0x31, 0x32)), note(jq_off(out)), note((uint32_t)(uintptr_t)out);
    note_queue(q), jq_state[slot++] = h_;
    // Refusals: the node, then the data block (which frees the first node), for each kind of put.
    jq_fail_at = jq_allocs + 1;
    note((uint32_t)put(q, text, 4, 0x41, 0x42)), note_queue(q);
    jq_fail_at = jq_allocs + 2;
    note((uint32_t)put(q, text, 4, 0x43, 0x44)), note_queue(q);
    jq_fail_at = jq_allocs + 2;
    out = (uint8_t *)1;
    note((uint32_t)put_out(q, &out, 4, 0x45, 0x46)), note(jq_off(out)), note_queue(q);
    jq_fail_at = jq_allocs + 1;
    note((uint32_t)put_out(q, &out, 4, 0x47, 0x48)), note(jq_off(out)), note_queue(q);
    jq_state[slot++] = h_;
    // A refusal on an empty queue's data block; init over a full queue; close; the empty queue's calls.
    jq_fail_at = 0;
    uint32_t e[4] = {0, 0, 0, 3};
    jq_fail_at = jq_allocs + 2;
    note((uint32_t)put(e, text, 4, 0x51, 0x52)), note_queue(e);
    jq_fail_at = 0;
    note((uint32_t)put(e, text, 4, 0x53, 0x54)), note_queue(e);
    jq_state[slot++] = h_;
    init(q, 2), note_queue(q);
    note((uint32_t)put(q, text, 5, 0x61, 0x62)), note_queue(q);
    close_q(q), note_queue(q);
    close_q(q), drop(q), note(jq_off(peek(q, &a, &bb))), note(a), note(bb), note_queue(q);
    close_q(e), note_queue(e);
    jq_state[slot++] = h_;
    patch_off(&pf);
    patch_off(&pg);
    log_slots("jq", jq_state, 16);
    scene_live_state("jq", jq_state, sizeof jq_state);
    return 0;
}

// ---- `vl_life 0` -------------------------------------------------------------------------------------------------
//
// The network library's voice list add (0x633180) on a scratch list: the arena take (0x5d4680), mem_get, the voice
// receiver's constructor (0x4c8960) and the list's own entry (its vtable slot 0) are recorders, the arena take and
// mem_get handing out blocks of a pool of the step's own and refusing a chosen call; the message box (import slot
// 0x669318) is a recorder and exit (0x644dff) jumps back to the step (the SEH chain put back after the jump). Each
// stage hashes the answers, the calls, the list's words and its ring (nodes and items as pool offsets, their vtables
// and arena words) into a slot of `vl`.
#include <setjmp.h>
static uint8_t vl_pool[0x2000] __attribute__((aligned(16)));
static uint32_t vl_used;
static int vl_allocs, vl_fail_at;
static jmp_buf vl_exit_jump;
static uint32_t vl_off(const void *p) {
    const uint8_t *q = p;
    return q >= vl_pool && q < vl_pool + sizeof vl_pool ? (uint32_t)(q - vl_pool) : (p ? 0xeeeeeeee : 0xffffffff);
}
static void *vl_take(uint32_t n) {
    if (++vl_allocs == vl_fail_at) return NULL;
    void *p = vl_pool + vl_used;
    vl_used += (n + 15) & ~15u;
    return p;
}
static void *__attribute__((thiscall)) m_vl_arena_take(void *arena, int n) {
    note(0xa7e), note(vl_off(arena)), note((uint32_t)n);
    return vl_take((uint32_t)n);
}
static void *m_vl_mem_get(int n) { return note(0x6e7), note((uint32_t)n), vl_take((uint32_t)n); }
static void *__attribute__((thiscall)) m_vl_vrx(uint8_t *it) {
    note(0x7c7), note(vl_off(it)), note(*(uint32_t *)(it + 0x54)), note(*(uint32_t *)(it + 0x58));
    note(vl_off(*(void **)(it + 0x5c)));
    *(uint32_t *)(it + 4) = 0x7f, *(uint32_t *)(it + 0x54) = game_va(0x670fe0);
    return it;
}
static void __attribute__((thiscall)) m_vl_entry(uint8_t *l, uint8_t *item) { note(0xe27), note(vl_off(l)), note(vl_off(item)); }
static int STD m_vl_box(void *w, const char *text, const char *caption, uint32_t flags) {
    note(0xb0c), note_str(text), note_str(caption), note(flags), note(w != NULL);
    return 1;
}
static void m_vl_exit(int code) {
    note(0xe1e), note((uint32_t)code);
    longjmp(vl_exit_jump, 1);
}
static void note_vlist(const uint8_t *l) {
    const uint32_t *w = (const uint32_t *)l;
    note(vl_off((void *)(uintptr_t)w[2])), note(vl_off((void *)(uintptr_t)w[3])), note(w[4]), note(w[5]);
    const uint32_t *n = (const uint32_t *)(uintptr_t)w[2];
    for (int k = 0; n && vl_off(n) < sizeof vl_pool && k < 16; k++) {
        note(n[0]), note(n[1]), note(vl_off((void *)(uintptr_t)n[2])), note(vl_off((void *)(uintptr_t)n[3]));
        note(vl_off((void *)(uintptr_t)n[4])), note(n[5]), note(vl_off((void *)(uintptr_t)n[6]));
        note_block(n, 0x1c);
        const uint8_t *it = (const uint8_t *)(uintptr_t)n[2];
        if (it && vl_off(it) < sizeof vl_pool) {
            for (int i = 0; i < 0x60; i += 4)
                if (i != 0x5c) note(*(const uint32_t *)(it + i));
            note(vl_off(*(void *const *)(it + 0x5c)));
        }
        n = (const uint32_t *)(uintptr_t)n[3];
        if (n == (const uint32_t *)(uintptr_t)w[2]) break;
    }
}
static uint32_t vl_state[16];
int scene_vl_life(int v, int b, int c, int d) {
    (void)v, (void)b, (void)c, (void)d;
    typedef int(__attribute__((thiscall)) * add_fn)(uint8_t *, uint32_t);
    add_fn add = fn(0x633180);
    struct patch pt, pg, pv, pe;
    struct swap sb;
    patch_on(&pt, 0x5d4680, (void *)m_vl_arena_take);
    patch_on(&pg, 0x5d4510, (void *)m_vl_mem_get);
    patch_on(&pv, 0x4c8960, (void *)m_vl_vrx);
    patch_on(&pe, 0x644dff, (void *)m_vl_exit);
    swap_on(&sb, 0x669318, (void *)m_vl_box);
    uint32_t saved_global = *w32(0x9b3374);
    memset(vl_pool, 0xd3, sizeof vl_pool);
    vl_used = 0x100, vl_allocs = 0, vl_fail_at = 0, h_ = 2166136261u;
    // The list: its vtable (slot 0 the entry), a virtual base table whose second word puts the base at 0x20, the base's
    // arena word at 0x28; arenas are fake records in the pool (the take is a recorder).
    static uint32_t vtable[4], vbtable[2] = {0, 0x20};
    vtable[0] = (uint32_t)(uintptr_t)m_vl_entry;
    uint8_t *own_arena = vl_pool + 0x10, *base_arena = vl_pool + 0x40;
    int slot = 0;
    for (int kind = 0; kind < 3; kind++) {  // the list's own arena, the base's, the heap
        uint8_t *l = vl_pool + 0x80;
        memset(l, 0, 0x40);
        *(uint32_t *)l = (uint32_t)(uintptr_t)vtable, *(uint32_t *)(l + 4) = (uint32_t)(uintptr_t)vbtable;
        *(uint32_t *)(l + 0x18) = kind == 0 ? (uint32_t)(uintptr_t)own_arena : 0;
        *(uint32_t *)(l + 0x28) = kind == 1 ? (uint32_t)(uintptr_t)base_arena : 0;
        *w32(0x9b3374) = 0x1234;
        for (uint32_t id = 1; id <= 3; id++) note((uint32_t)add(l, id * 0x11)), note(*w32(0x9b3374));
        note_vlist(l);
        if (kind == 2) {  // heap refusals: an item, a node in a full list, a node in an empty one, an item first
            vl_fail_at = vl_allocs + 2;
            note((uint32_t)add(l, 0x44)), note_vlist(l);
            vl_fail_at = vl_allocs + 1;
            note((uint32_t)add(l, 0x55)), note(*(uint32_t *)(l + 8) != 0);
            memset(l + 8, 0, 0x10);
            vl_fail_at = vl_allocs + 1;
            note((uint32_t)add(l, 0x66)), note_vlist(l);
            vl_fail_at = vl_allocs + 2;
            note((uint32_t)add(l, 0x77)), note_vlist(l);
            vl_fail_at = 0;
        }
        vl_state[slot++] = h_;
    }
    // An arena with no room: the message box, then exit(3), for a node and for an item.
    for (int which = 1; which <= 2; which++) {
        uint8_t *l = vl_pool + 0x80;
        memset(l, 0, 0x40);
        *(uint32_t *)l = (uint32_t)(uintptr_t)vtable, *(uint32_t *)(l + 4) = (uint32_t)(uintptr_t)vbtable;
        *(uint32_t *)(l + 0x18) = (uint32_t)(uintptr_t)own_arena;
        void *seh;
        __asm__ volatile("movl %%fs:0, %0" : "=r"(seh));
        vl_fail_at = vl_allocs + which;
        if (!setjmp(vl_exit_jump)) note((uint32_t)add(l, 0x88));
        __asm__ volatile("movl %0, %%fs:0" : : "r"(seh) : "memory");
        vl_fail_at = 0;
        note(*w32(0x9b3374) == (uint32_t)(uintptr_t)own_arena), note_vlist(l);
        vl_state[slot++] = h_;
    }
    *w32(0x9b3374) = saved_global;
    swap_off(&sb);
    patch_off(&pe);
    patch_off(&pv);
    patch_off(&pg);
    patch_off(&pt);
    log_slots("vl", vl_state, 16);
    scene_live_state("vl", vl_state, sizeof vl_state);
    return 0;
}
