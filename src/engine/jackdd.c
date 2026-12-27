// Pieces of the Jackal library that nothing in a Chiron run reaches, reimplemented from terranx.exe 2.0's
// disassembly (neither OpenSMACX nor Thinker has them): the DirectDraw display wrapper, the DirectX set-up search, a
// page pool, the Windows file dialog wrapper's runs, the video player's chunk queue and the network voice list's add.
//
// The DirectDraw display wrapper (the object at 0x9be618, 0x635410..0x6362ff), used only with the DirectDraw
// preference: its static initializer (0x635410: the words cleared, the release at exit registered) and that release
// (0x635450), the constructor (0x6354d0), the display-mode set (0x635510, with 0x6354f0 for the screen's own size and
// the toolkit's cdecl entry 0x5f2c40, which jackal_start calls with its flag 4), the release (0x635750), the surface lock
// and unlock (0x6357d0, 0x635840), and the DirectDraw error text (0x635870). The object (0x20 bytes): a window (0, made
// by nobody here: the release destroys it and unregisters the class 0x697f3c), the IDirectDraw (4), a surface (0xc,
// likewise never set here: the release and the unlock unlock it), the locked bits (0x10) and pitch (0x14).
// - The mode set builds a Buffer on its frame, answers 0 at once for 0 bits a pixel and 7 without the game's window,
//   releases what is open, takes the screen's size from GetSystemMetrics when a width or height is 0, creates the
//   IDirectDraw when there is none, and sets the cooperative level (exclusive, full screen), the display mode and the
//   cooperative level again (normal); a refusal shows the error text and answers 0x12. With its flag it then sets the
//   main Buffer to the new size, fills it with colour 0 and puts the Jackal logo (0x697f30) in its middle. The screen's
//   size words 0x9b7b1c/0x9b7b20 take the mode's, and the screen is flipped.
// - The lock answers 0 without a surface, the bits already locked, or locks the whole surface (DDLOCK_WAIT, no
//   rectangle) and keeps its bits and pitch; a refused lock answers 0 and keeps nothing.
// - The error text puts the message of a DirectDraw (or COM) code into text variable 0 (99 codes, from the original's
//   switch; an unknown code leaves the variable as it was), shows the NETERROR popup (0x627260) and answers 0 if that
//   answers -1, else runs the DirectX set-up search and answers what it does.
//
// The DirectX set-up search (0x628f30): the drives A: to Z: are tried in turn; on the first CD-ROM drive whose
// 0x6973e8 file (the DirectX set-up DLL) is found, the DLL is loaded, its DirectXSetupGetVersion asked (the version
// shown in a popup, or a popup that it has none), and unless that popup answers -1 or 1, its DirectXSetup run from
// the drive's root folder (with the game's window when 0x9b8dd0 is set) and the DLL freed: answers 1. Without one it
// shows a popup and, if that answers other than -1 with 0x9bc070 at 1, looks again. Quirks kept: the found handle is a
// frame word the original never sets when no drive is a CD-ROM (ours enters through an assembly stub that hands the
// body that word), and the DLL is not freed when an entry point is missing or the version popup cancels.
//
// The page pool (0x634fb0..0x6353ff): a block of (n + 1) * 64 KB split into n + 1 arenas (arena.c's 0x14-byte records)
// at the 64 KB boundaries (the first from the block's start to the first boundary, the last from the last boundary to
// the block's end), and two takes that find an arena with room: 0x635370 one that is still at a boundary (its `cur`
// 64 KB aligned), 0x6353c0 any. Reached from the pool paths of sprite_extract_2 and texture_extract_2 only; the
// constructors (0x634fb0, 0x634fc0) and the free (0x634fe0) have no caller. Quirks kept: the init with n = 0 makes the
// first arena twice (the first leaks), a failed arena frees the table's later entries, which are still unset, and a
// failed table leaves the count and size set.
//
// The Windows file dialog wrapper's runs (0x634c30 save, 0x634cf0 load; the rest of the class is fileutil.c's) and its
// folder setter (0x634f20) and reset (0x634f70); the video player's chunk queue (0x63e540..0x63e85f; the player itself,
// 0x636300..0x638130, is dead code, see movie.c); the network voice list's add (0x633180, from jacknet_lib.c's player
// record add). Each is described above its code.
//
// Checks. None of this runs in a game, so each is a UI_HOOK checked by a host step on scratch objects:
// `host ddw_life V` (jackdd_life.c, jackdd.scene) for the wrapper, the error text, the set-up search and the file
// dialog wrapper, against recorders of DirectDrawCreate, the COM objects, the window and file calls, the dialogs, the
// popup and the search; `host pool_life 0` (pool.scene) for the pool; `host jq_life 0` (jackq.scene) for the queue;
// `host vl_life 0` (voicelist.scene) for the voice list. A planted wrong value in each function changed its scene's
// state.
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "../ui/ui.h"

#define STD __attribute__((stdcall))

enum {
    GAME_HWND = 0x9b7b28, HINSTANCE = 0x9b7b14, SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20, MAIN_BUFFER = 0x9b7490,
    PALETTE = 0x9b8180, CLASS_NAME = 0x697f3c, LOGO = 0x697f30, WRAPPER = 0x9be618,
    IMP_DESTROY_WINDOW = 0x66930c, IMP_UNREGISTER_CLASS = 0x6692a4, IMP_METRICS = 0x669334, FN_DD_CREATE = 0x5d44fc,
    FN_ATEXIT = 0x645398, FN_METRICS = 0x5efd00, FN_FLIP = 0x5efd20, FN_BUF_CTOR = 0x5d7210, FN_BUF_DTOR = 0x5d7410,
    FN_BUF_INIT = 0x5d7670, FN_BUF_FILL = 0x5dfb50, FN_BUF_PCX = 0x5d7de0, FN_BUF_COPY = 0x5dff00,
    FN_PARSE_SAYS = 0x625ec0, FN_PARSE_NUM = 0x625e30, FN_POPUP_7 = 0x627260, FN_DX_SETUP = 0x628f30,
    FN_MEM_GET = 0x5d4510, FN_FREE = 0x644ef2, FN_ARENA_TAKE = 0x5d4680, FN_STRCAT = 0x645470,
    IMP_FIND_CLOSE = 0x66911c, IMP_FIND_FIRST = 0x6690e0, IMP_DRIVE_TYPE = 0x669140, IMP_LOAD_LIBRARY = 0x669120,
    IMP_GET_PROC = 0x669124, IMP_GET_CWD = 0x6690e4, IMP_SET_CWD = 0x669114, IMP_FREE_LIBRARY = 0x669128,
};

static uint32_t *w32(uint32_t addr) { return (uint32_t *)game_at(addr); }
static void *imp(uint32_t slot) { return (void *)(uintptr_t)*w32(slot); }
static void *fn(uint32_t addr) { return (void *)(uintptr_t)game_va(addr); }
#define COM(obj, slot, type, ...) ((type)((*(void ***)(obj))[(slot)]))(obj, ##__VA_ARGS__)
static int popup_7(uint32_t label, uint32_t file, int flags, int arg) {
    return ((int (*)(void *, void *, int, int))fn(FN_POPUP_7))(game_at(label), game_at(file), flags, arg);
}

// ---- The DirectDraw display wrapper ----------------------------------------------------------------------------

struct ddw {
    void *hwnd;     // 0
    void *dd;       // 4: IDirectDraw
    uint32_t pad8;  // 8
    void *surface;  // 0xc
    void *bits;     // 0x10
    int32_t pitch;  // 0x14
    uint32_t w18, w1c;
};
_Static_assert(sizeof(struct ddw) == 0x20, "wrapper");

int UI_THIS ddw_error(void *self, int32_t hr);

// 0x6354d0
static void *UI_THIS ddw_ctor(struct ddw *o) {
    o->hwnd = NULL, o->dd = NULL, o->pad8 = 0, o->surface = NULL, o->bits = NULL, o->w18 = 0, o->w1c = 0;
    return o;
}

// The release's steps, shared by the mode set: the surface unlocked, the display mode put back and the IDirectDraw
// released, the window destroyed and its class unregistered, the surface word cleared and the screen's size read.
static void ddw_close(struct ddw *o) {
    if (o->surface && o->bits) {
        COM(o->surface, 32, uint32_t(STD *)(void *, void *), o->bits);
        o->bits = NULL;
    }
    if (o->dd) {
        COM(o->dd, 19, uint32_t(STD *)(void *));
        COM(o->dd, 2, uint32_t(STD *)(void *));
        o->dd = NULL;
    }
    if (o->hwnd) {
        ((int(STD *)(void *))imp(IMP_DESTROY_WINDOW))(o->hwnd);
        o->hwnd = NULL;
        ((int(STD *)(void *, uint32_t))imp(IMP_UNREGISTER_CLASS))(game_at(CLASS_NAME), *w32(HINSTANCE));
    }
    o->surface = NULL;
    ((void (*)(void))fn(FN_METRICS))();
}

// 0x635750
static void UI_THIS ddw_release(struct ddw *o) { ddw_close(o); }

// 0x635450: the static object's release, registered at exit.
static void UI_CDECL ddw_release_static(void) { ddw_close(game_at(WRAPPER)); }

// 0x635410: the static object's words cleared (0x14 is left) and its release registered.
static int UI_CDECL ddw_static_init(void) {
    struct ddw *o = game_at(WRAPPER);
    o->hwnd = NULL, o->dd = NULL, o->pad8 = 0, o->surface = NULL, o->bits = NULL, o->w18 = 0, o->w1c = 0;
    return ((int (*)(void *))fn(FN_ATEXIT))(fn(0x635450));
}

// 0x635510
static int UI_THIS ddw_set_mode(struct ddw *o, int w, int h, int bpp, int logo) {
    uint8_t buf[0x588];
    ((void *(UI_THIS *)(void *))fn(FN_BUF_CTOR))(buf);
    int answer = 0;
    if (!bpp) goto done;
    if (!*w32(GAME_HWND)) {
        answer = 7;
        goto done;
    }
    ddw_close(o);
    if (!w || !h) {
        int(STD * metrics)(int) = imp(IMP_METRICS);
        w = metrics(0);
        h = metrics(1);
    }
    uint32_t r = 0;
    if (!o->dd) r = ((uint32_t(STD *)(void *, void **, void *))fn(FN_DD_CREATE))(NULL, &o->dd, NULL);
    if (!r) r = COM(o->dd, 20, uint32_t(STD *)(void *, uint32_t, uint32_t), *w32(GAME_HWND), 0x11);
    if (!r) r = COM(o->dd, 21, uint32_t(STD *)(void *, int, int, int), w, h, bpp);
    if (!r) r = COM(o->dd, 20, uint32_t(STD *)(void *, uint32_t, uint32_t), 0, 8);
    if (r) {
        ddw_error(o, (int32_t)r);
        answer = 0x12;
        goto done;
    }
    *w32(SCREEN_W) = (uint32_t)w, *w32(SCREEN_H) = (uint32_t)h;
    if (logo) {
        void *main = game_at(MAIN_BUFFER);
        ((int(UI_THIS *)(void *, int, int, int, int))fn(FN_BUF_INIT))(main, w, h, 0, 0);
        ((int(UI_THIS *)(void *, int))fn(FN_BUF_FILL))(main, 0);
        if (!((int(UI_THIS *)(void *, void *, uint32_t, int, int))fn(FN_BUF_PCX))(buf, game_at(LOGO), *w32(PALETTE),
                                                                                    10, 0xec)) {
            int32_t lw = *(int32_t *)(buf + 0x80), lneg = *(int32_t *)(buf + 0x84);
            int32_t x = ((int32_t)*w32(MAIN_BUFFER + 0x80) - lw) / 2;
            int32_t y = (lneg - (int32_t)*w32(MAIN_BUFFER + 0x84)) / 2;
            ((int(UI_THIS *)(void *, void *, int, int, int, int, int, int))fn(FN_BUF_COPY))(buf, main, 0, 0, x, y, lw,
                                                                                            -lneg);
        }
    }
    ((void (*)(int))fn(FN_FLIP))(0);
done:
    ((void(UI_THIS *)(void *))fn(FN_BUF_DTOR))(buf);
    return answer;
}

// 0x6354f0: the mode set at the screen's size, with the logo.
static int UI_THIS ddw_set_mode_screen(struct ddw *o, int bpp) {
    return ((int(UI_THIS *)(void *, int, int, int, int))fn(0x635510))(o, 0, 0, bpp, 1);
}

// 0x5f2c40: the toolkit's entry, on the static object.
static int UI_CDECL ddw_mode(int w, int h, int bpp, int logo) {
    return ((int(UI_THIS *)(void *, int, int, int, int))fn(0x635510))(game_at(WRAPPER), w, h, bpp, logo);
}

// 0x6357d0
static void *UI_THIS ddw_lock(struct ddw *o) {
    if (!o->surface) return NULL;
    if (o->bits) return o->bits;
    uint32_t desc[0x6c / 4];
    memset(desc, 0, sizeof desc);
    desc[0] = 0x6c;
    if (COM(o->surface, 25, uint32_t(STD *)(void *, void *, void *, uint32_t, void *), NULL, desc, 0x21, NULL))
        return NULL;
    o->pitch = (int32_t)desc[4];
    o->bits = (void *)(uintptr_t)desc[9];
    return o->bits;
}

// 0x635840
static void UI_THIS ddw_unlock(struct ddw *o) {
    if (o->surface && o->bits) {
        COM(o->surface, 32, uint32_t(STD *)(void *, void *), o->bits);
        o->bits = NULL;
    }
}

// 0x635870: the code -> text pairs of the original's switch.
static const struct {
    int32_t hr;
    uint32_t text;
} ddw_texts[] = {
    {(int32_t)0x80004001, 0x698424}, {(int32_t)0x80004005, 0x697fc8}, {(int32_t)0x800401f0, 0x6987cc},
    {(int32_t)0x8007000e, 0x6982a0}, {(int32_t)0x80070057, 0x69805c}, {(int32_t)0x88760005, 0x697f4c},
    {(int32_t)0x8876000a, 0x697f68}, {(int32_t)0x88760014, 0x697f84}, {(int32_t)0x88760028, 0x697fa0},
    {(int32_t)0x88760037, 0x697fb8}, {(int32_t)0x8876005a, 0x697fd8}, {(int32_t)0x8876005f, 0x697fec},
    {(int32_t)0x88760064, 0x698008}, {(int32_t)0x8876006e, 0x69801c}, {(int32_t)0x88760078, 0x698034},
    {(int32_t)0x88760082, 0x698048}, {(int32_t)0x88760091, 0x698070}, {(int32_t)0x88760096, 0x69808c},
    {(int32_t)0x887600a0, 0x6980a0}, {(int32_t)0x887600aa, 0x6980b8}, {(int32_t)0x887600b4, 0x6980c4},
    {(int32_t)0x887600cd, 0x6980d4}, {(int32_t)0x887600d2, 0x6980e8}, {(int32_t)0x887600d4, 0x6980fc},
    {(int32_t)0x887600d7, 0x698118}, {(int32_t)0x887600dc, 0x69812c}, {(int32_t)0x887600de, 0x698140},
    {(int32_t)0x887600e1, 0x69815c}, {(int32_t)0x887600e6, 0x698174}, {(int32_t)0x887600f0, 0x698184},
    {(int32_t)0x887600fa, 0x698190}, {(int32_t)0x887600ff, 0x6981a4}, {(int32_t)0x88760104, 0x6981b4},
    {(int32_t)0x88760118, 0x6981c8}, {(int32_t)0x88760122, 0x6981dc}, {(int32_t)0x88760136, 0x6981f0},
    {(int32_t)0x8876013c, 0x698204}, {(int32_t)0x8876013d, 0x698218}, {(int32_t)0x88760140, 0x698230},
    {(int32_t)0x8876014a, 0x698244}, {(int32_t)0x8876014f, 0x698258}, {(int32_t)0x88760154, 0x698268},
    {(int32_t)0x8876015e, 0x69827c}, {(int32_t)0x88760168, 0x698290}, {(int32_t)0x8876017c, 0x6982b4},
    {(int32_t)0x8876017e, 0x6982cc}, {(int32_t)0x88760180, 0x6982e4}, {(int32_t)0x88760183, 0x698308},
    {(int32_t)0x88760190, 0x69831c}, {(int32_t)0x8876019a, 0x698334}, {(int32_t)0x887601a4, 0x698354},
    {(int32_t)0x887601ae, 0x698374}, {(int32_t)0x887601b3, 0x698388}, {(int32_t)0x887601b8, 0x6983a0},
    {(int32_t)0x887601c2, 0x6983b8}, {(int32_t)0x887601cc, 0x6983cc}, {(int32_t)0x887601d6, 0x6983e8},
    {(int32_t)0x887601e0, 0x6983fc}, {(int32_t)0x887601ea, 0x698410}, {(int32_t)0x887601fe, 0x698438},
    {(int32_t)0x88760208, 0x698450}, {(int32_t)0x88760219, 0x698468}, {(int32_t)0x8876021c, 0x698488},
    {(int32_t)0x88760230, 0x6984a0}, {(int32_t)0x88760231, 0x6984b0}, {(int32_t)0x88760232, 0x6984cc},
    {(int32_t)0x88760233, 0x6984ec}, {(int32_t)0x88760234, 0x698504}, {(int32_t)0x88760235, 0x698528},
    {(int32_t)0x88760236, 0x69853c}, {(int32_t)0x88760237, 0x698554}, {(int32_t)0x88760238, 0x698570},
    {(int32_t)0x88760239, 0x698588}, {(int32_t)0x8876023a, 0x698598}, {(int32_t)0x8876023b, 0x6985b0},
    {(int32_t)0x8876023c, 0x6985c8}, {(int32_t)0x8876023d, 0x6985e0}, {(int32_t)0x8876023e, 0x6985f4},
    {(int32_t)0x8876023f, 0x69860c}, {(int32_t)0x88760240, 0x69861c}, {(int32_t)0x88760241, 0x698630},
    {(int32_t)0x88760242, 0x698648}, {(int32_t)0x88760243, 0x69865c}, {(int32_t)0x88760244, 0x698674},
    {(int32_t)0x88760245, 0x698690}, {(int32_t)0x88760246, 0x6986b0}, {(int32_t)0x88760247, 0x6986c4},
    {(int32_t)0x88760248, 0x6986d8}, {(int32_t)0x88760249, 0x6986e8}, {(int32_t)0x8876024a, 0x6986fc},
    {(int32_t)0x8876024b, 0x698708}, {(int32_t)0x8876024c, 0x698718}, {(int32_t)0x8876024d, 0x698730},
    {(int32_t)0x8876024e, 0x698744}, {(int32_t)0x8876024f, 0x69875c}, {(int32_t)0x88760250, 0x698770},
    {(int32_t)0x88760280, 0x69878c}, {(int32_t)0x88760294, 0x6987a0}, {(int32_t)0x887602a8, 0x6987b8},

};
static uint32_t ddw_error_text(int32_t hr) {
    for (size_t k = 0; k < sizeof ddw_texts / sizeof ddw_texts[0]; k++)
        if (ddw_texts[k].hr == hr) return ddw_texts[k].text;
    return 0;
}
int UI_THIS ddw_error(void *self, int32_t hr) {
    (void)self;
    uint32_t text = ddw_error_text(hr);
    if (text) ((int (*)(int, void *, int, int))fn(FN_PARSE_SAYS))(0, game_at(text), -1, -1);
    if (popup_7(0x6987f0, 0x6987e4, 0x10040, 0) == -1) return 0;
    return ((int (*)(void))fn(FN_DX_SETUP))();
}

// ---- The DirectX set-up search (0x628f30) ---------------------------------------------------------------------

typedef void *(STD *find_first_fn)(const char *, void *);
int UI_CDECL dx_setup_body(int32_t stale_found);
__asm__(".globl dx_setup_entry\n"
        "dx_setup_entry:\n"
        "    movl -0x348(%esp), %eax\n"  // the original's found handle, a frame word it sets only on a CD-ROM drive
        "    pushl %eax\n"
        "    call dx_setup_body\n"
        "    addl $4, %esp\n"
        "    ret\n");
int dx_setup_entry(void);

int UI_CDECL dx_setup_body(int32_t stale_found) {
    char path[0x104], cwd[0x104];
    uint8_t find_data[0x140];
    void *(*strcat_g)(char *, const void *) = fn(FN_STRCAT);
    int(STD * drive_type)(const char *) = imp(IMP_DRIVE_TYPE);
    int(STD * find_close)(void *) = imp(IMP_FIND_CLOSE);
    find_first_fn find_first = imp(IMP_FIND_FIRST);
    intptr_t found = stale_found;
    for (;;) {
        path[0] = 0;
        strcat_g(path, game_at(0x6973e4));
        for (int k = 0; k < 26; k++) {
            if (drive_type(path) == 5) {
                strcat_g(path, game_at(0x6973e8));
                found = (intptr_t)find_first(path, find_data);
                find_close((void *)found);
                if (found != -1) goto have;
                path[3] = 0;
            }
            path[0]++;
        }
        if (found != -1) goto have;
        if (popup_7(0x69740c, 0x6973fc, 0x10040, 0) == -1) return 0;
        if (*w32(0x9bc070) != 1) return 0;
    }
have:;
    void *lib = ((void *(STD *)(const char *))imp(IMP_LOAD_LIBRARY))(path);
    if (!lib) return 0;
    void *(STD * get_proc)(void *, const void *) = imp(IMP_GET_PROC);
    int(STD * dx_run)(void *, void *, uint32_t) = get_proc(lib, game_at(0x697414));
    if (!dx_run) return 0;
    int(STD * dx_version)(uint32_t *, uint32_t *) = get_proc(lib, game_at(0x697424));
    if (!dx_version) return 0;
    uint32_t version;
    int r;
    if (!dx_version(&version, NULL)) r = popup_7(0x697450, 0x69743c, 0x40, 0);
    else {
        ((int (*)(int, int))fn(FN_PARSE_NUM))(0, (int)(version & 0xffff));
        r = popup_7(0x697468, 0x697458, 0x40, 0);
    }
    if (r == -1 || r == 1) return 0;
    path[3] = 0;
    ((int(STD *)(int, char *))imp(IMP_GET_CWD))(0x104, cwd);
    int(STD * set_cwd)(const char *) = imp(IMP_SET_CWD);
    set_cwd(path);
    dx_run(*w32(0x9b8dd0) ? (void *)(uintptr_t)*w32(GAME_HWND) : NULL, NULL, 0x10018);
    ((int(STD *)(void *))imp(IMP_FREE_LIBRARY))(lib);
    set_cwd(cwd);
    return 1;
}

// ---- The page pool -----------------------------------------------------------------------------------------------

struct pool {
    uint8_t *block;
    int32_t size;
    uint32_t **arenas;  // count + 1 arena records (flags byte, block, cur, size, room)
    int32_t count;
};
static void *mem_get(int size) { return ((void *(*)(int))fn(FN_MEM_GET))(size); }
static void mem_free(void *p) { ((void (*)(void *))fn(FN_FREE))(p); }

// The block and the arenas freed and their words cleared (count and size stay).
static void pool_free_parts(struct pool *p) {
    if (p->block) {
        mem_free(p->block);
        p->block = NULL;
    }
    if (p->arenas) {
        for (int i = 0; i < p->count + 1; i++)
            if (p->arenas[i]) {
                mem_free(p->arenas[i]);
                p->arenas[i] = NULL;
            }
        if (p->arenas) mem_free(p->arenas);
        p->arenas = NULL;
    }
}

// 0x634fe0
static void UI_THIS pool_free(struct pool *p) {
    pool_free_parts(p);
    p->count = 0, p->size = 0;
}

// 0x634fb0
static void *UI_THIS pool_ctor(struct pool *p) {
    p->block = NULL, p->arenas = NULL, p->count = 0, p->size = 0;
    return p;
}

static void arena_set(uint32_t *a, uint32_t start, uint32_t room) {
    *(uint8_t *)a = 1;
    a[1] = start, a[2] = start, a[3] = room, a[4] = room;
}

// 0x635050
static int UI_THIS pool_init(struct pool *p, int n) {
    pool_free_parts(p);
    p->count = n;
    p->size = (n + 1) << 16;
    p->block = mem_get(p->size);
    if (!p->block) return 4;
    p->arenas = mem_get((n + 1) * 4);
    if (!p->arenas) {
        if (p->block) mem_free(p->block);
        p->block = NULL;
        return 4;
    }
    p->arenas[0] = mem_get(0x14);
    if (!p->arenas[0]) {
        pool_free(p);
        return 4;
    }
    uint32_t base = (uint32_t)(uintptr_t)p->block;
    uint32_t page = (base & 0xffff0000u) + 0x10000;
    arena_set(p->arenas[0], base, page - base);
    for (int i = 1; i < n; i++) {
        p->arenas[i] = mem_get(0x14);
        if (!p->arenas[i]) {
            pool_free(p);
            return 4;
        }
        arena_set(p->arenas[i], page, 0xffff);
        page += 0x10000;
    }
    p->arenas[n] = mem_get(0x14);
    if (!p->arenas[n]) {
        pool_free(p);
        return 4;
    }
    arena_set(p->arenas[n], page, (uint32_t)p->size - page + base);
    return 0;
}

// 0x634fc0
static void *UI_THIS pool_ctor_n(struct pool *p, int n) {
    ((int(UI_THIS *)(void *, int))fn(0x635050))(p, n);
    return p;
}

static void *arena_take(uint32_t *a, int n) { return ((void *(UI_THIS *)(void *, int))fn(FN_ARENA_TAKE))(a, n); }

// 0x635370
static void *UI_THIS pool_take_fresh(struct pool *p, int n) {
    if (!p->block) return NULL;
    for (int i = 0; i < p->count + 1; i++) {
        uint32_t *a = p->arenas[i];
        if (!(a[2] & 0xffff) && (int32_t)a[4] >= n) return arena_take(a, n);
    }
    return NULL;
}

// 0x6353c0
static void *UI_THIS pool_take(struct pool *p, int n) {
    if (!p->block) return NULL;
    for (int i = 0; i < p->count + 1; i++)
        if ((int32_t)p->arenas[i][4] >= n) return arena_take(p->arenas[i], n);
    return NULL;
}

// ---- The Windows file dialog's runs (0x634c30 save, 0x634cf0 load) ------------------------------------------------
//
// The wrapper (fileutil.c's struct game_windlg: the file name at 0, its title at 0x104, the filter at 0x30c, the
// default extension at 0x414 and the folder at 0x418): a set title becomes the file name, then GetSaveFileNameA or
// GetOpenFileNameA (through the thunks 0x6501f6 and 0x6501fc) is shown with an OPENFILENAME on the frame: the filter,
// the file and its title (0x104 bytes each), the folder and the extension when set, flags 0xe (0x180e to load), no
// owner. Answers the wrapper when the dialog does, else 0. Chiron provides no comdlg32, so nothing reaches them.
// Quirk kept: the filter index (0x18) is a frame word the original never sets; the entry hands it to the body.
static void *windlg_run(uint8_t *d, uint32_t stale_index, uint32_t flags, uint32_t thunk) {
    if (d[0x104]) {
        d[0] = 0;
        ((void *(*)(void *, const void *))fn(FN_STRCAT))(d, d + 0x104);
    }
    uint32_t ofn[0x4c / 4];
    ofn[0] = 0x4c, ofn[1] = 0, ofn[2] = 0, ofn[3] = (uint32_t)(uintptr_t)(d + 0x30c), ofn[4] = 0, ofn[5] = 0;
    ofn[6] = stale_index;
    ofn[7] = (uint32_t)(uintptr_t)d, ofn[8] = 0x104, ofn[9] = (uint32_t)(uintptr_t)(d + 0x104), ofn[10] = 0x104;
    ofn[11] = d[0x418] ? (uint32_t)(uintptr_t)(d + 0x418) : 0;
    ofn[12] = 0, ofn[13] = flags, ofn[14] = 0;
    ofn[15] = d[0x414] ? (uint32_t)(uintptr_t)(d + 0x414) : 0;
    ofn[16] = 0, ofn[17] = 0, ofn[18] = 0;
    return ((int(STD *)(void *))fn(thunk))(ofn) ? d : NULL;
}
void *UI_CDECL windlg_save_body(uint8_t *d, uint32_t stale) { return windlg_run(d, stale, 0xe, 0x6501f6); }
void *UI_CDECL windlg_load_body(uint8_t *d, uint32_t stale) { return windlg_run(d, stale, 0x180e, 0x6501fc); }
// 0x634f20: the folder (0x418): none clears it; longer than 0x104 bytes answers 3 and leaves it; else it is copied.
static int UI_THIS windlg_set_folder(uint8_t *d, const char *folder) {
    if (!folder) {
        d[0x418] = 0;
        return 0;
    }
    if (strlen(folder) > 0x104) return 3;
    d[0x418] = 0;
    ((void *(*)(void *, const void *))fn(FN_STRCAT))(d + 0x418, folder);
    return 0;
}
// 0x634f70: the reset: the filter's pointer (0x410) at the filter, and the filter's first two bytes, the name, the
// title, the text at 0x208, the extension and the folder emptied.
static void UI_THIS windlg_reset(uint8_t *d) {
    *(uint32_t *)(d + 0x410) = (uint32_t)(uintptr_t)(d + 0x30c);
    d[0x30d] = 0, d[0x30c] = 0, d[0] = 0, d[0x104] = 0, d[0x208] = 0, d[0x414] = 0, d[0x418] = 0;
}
// thiscall entries: the frame word below the entry's stack pointer that the original's filter index occupies.
#define WINDLG_ENTRY(name, body)                                                                                    \
    __asm__(".globl " #name "\n" #name ":\n"                                                                      \
            "    pushl -0x34(%esp)\n"                                                                              \
            "    pushl %ecx\n"                                                                                     \
            "    call " #body "\n"                                                                                 \
            "    addl $8, %esp\n"                                                                                  \
            "    ret\n");                                                                                          \
    void name(void);
WINDLG_ENTRY(windlg_save_entry, windlg_save_body)
WINDLG_ENTRY(windlg_load_entry, windlg_load_body)

// ---- The video player's chunk queue (0x63e540..0x63e85f) -------------------------------------------------------
//
// Four words: the first node, the last, the count and the most it may hold; a node (0x14 bytes) holds two words of
// the caller's (0, 4), a data block (8) and its size (0xc), and the next node (0x10). Nodes and blocks come from
// mem_get (0x5d4510) and go back with free. Quirks kept: a put that can't get its data block frees the *first* node
// (not the new one, which stays linked as the last) and counts one fewer; a node with no data block (size 0) keeps
// mem_get's bytes at 8 and 0xc, and put_out hands the caller that unset pointer.
struct jq_node {
    uint32_t a, b;
    uint8_t *data;
    uint32_t size;
    struct jq_node *next;
};
struct jq {
    struct jq_node *head, *tail;
    int32_t count, max;
};
static void *jq_get(uint32_t n) { return ((void *(*)(uint32_t))fn(FN_MEM_GET))(n); }
static void jq_free(void *p) { ((void (*)(void *))fn(FN_FREE))(p); }
static void jq_free_all(struct jq *q) {
    while (q->head) {
        struct jq_node *n = q->head, *next = n->next;
        if (n->data) jq_free(n->data), q->head->data = NULL;
        jq_free(q->head);
        q->head = next;
    }
}
static void UI_THIS jq_init(struct jq *q, int32_t max) {
    jq_free_all(q);
    q->tail = NULL, q->count = 0, q->max = max;
}
static void UI_THIS jq_close(struct jq *q) {
    jq_free_all(q);
    q->tail = NULL, q->count = 0;
}
// The node appended for a put: 0x14 when the queue is full, 4 when a node can't be had.
static int jq_append(struct jq *q, uint32_t a, uint32_t b, struct jq_node **out) {
    if (q->count == q->max) return 0x14;
    struct jq_node *n;
    if (!q->head) {
        if (!(q->head = jq_get(0x14))) return 4;
        n = q->head;
    } else {
        if (!(q->tail->next = jq_get(0x14))) return 4;
        n = q->tail->next;
    }
    q->tail = n;
    n->next = NULL, n->b = b, n->a = a;
    *out = n;
    return 0;
}
static int jq_data(struct jq *q, struct jq_node *n, uint32_t size) {
    if (!(n->data = jq_get(size))) {
        struct jq_node *first = q->head;
        if (!first) return 4;
        if (first->data) jq_free(first->data), first->data = NULL;
        q->head = q->head->next;
        jq_free(first);
        q->count--;
        return 4;
    }
    return 0;
}
static int UI_THIS jq_put(struct jq *q, const void *src, uint32_t size, uint32_t a, uint32_t b) {
    struct jq_node *n;
    int r = jq_append(q, a, b, &n);
    if (r) return r;
    if (size) {
        if (jq_data(q, n, size)) return 4;
        if (src) ((void *(*)(void *, const void *, uint32_t))fn(0x645930))(n->data, src, size);
        q->tail->size = size;
    }
    q->count++;
    return 0;
}
static int UI_THIS jq_put_out(struct jq *q, uint8_t **out, uint32_t size, uint32_t a, uint32_t b) {
    if (!out) return 3;
    *out = NULL;
    struct jq_node *n;
    int r = jq_append(q, a, b, &n);
    if (r) return r;
    if (size) {
        if (jq_data(q, n, size)) return 4;
        n->size = size;
    }
    q->count++;
    *out = q->tail->data;
    return 0;
}
static uint8_t *UI_THIS jq_peek(struct jq *q, uint32_t *a, uint32_t *b) {
    if (!q->head) return NULL;
    if (b) *b = q->head->b;
    if (a) *a = q->head->a;
    return q->head->data;
}
static void UI_THIS jq_drop(struct jq *q) {
    struct jq_node *n = q->head;
    if (!n) return;
    if (n->data) jq_free(n->data), n->data = NULL;
    q->head = q->head->next;
    jq_free(n);
    q->count--;
}

// ---- The network library's voice list add (0x633180) ------------------------------------------------------------
//
// The add of a list of StringStruct's ring (strings.c's list_add_m, compiled again) whose items are network voice
// receivers (soundeng.c's vrx, 0x60 bytes, constructed by 0x4c8960); the player record add (0x632cc0, jacknet_lib.c)
// calls it for each new player's voice. The list (thiscall): vtable 0, virtual base pointer 4, the head 8, the cursor
// 0xc, the count 0x10, the index 0x14 and its own arena 0x18. Nodes and items come from the list's arena, else the one
// its virtual base names, else mem_get; an arena with no room shows the game's message box and exits with code 3. The
// item gets its virtual base (pointer table 0x670fe0, base vtable 0x6693ac, the arena) before its constructor and its
// vtables (0x670f48, part 0x670f44) after. Answers 0, or 4 when a node or an item could not be had (a missing node is
// still stored: in an empty list as the head, else as the old last node's next, leaving the ring broken).
enum { VL_GLOBAL = 0x9b3374, VL_VB_VT = 0x6693ac };
// A block from the list's arena (the global then names it) or the heap (the global cleared); NULL from the heap only.
static uint8_t *vl_alloc(uint8_t *l, int size) {
    void *arena = *(void **)(l + 0x18);
    if (!arena) {
        const int32_t *vbtable = *(const int32_t **)(l + 4);
        arena = *(void **)(l + vbtable[1] + 8);
    }
    uint8_t *p;
    if (arena) {
        p = ((void *(__attribute__((thiscall)) *)(void *, int))fn(FN_ARENA_TAKE))(arena, size);
        if (!p) {
            ((int(STD *)(void *, const char *, const char *, uint32_t))imp(0x669318))(NULL, game_at(0x682700),
                                                                                    game_at(0x682724), 0);
            ((void (*)(int))fn(0x644dff))(3);
        }
        *w32(VL_GLOBAL) = (uint32_t)(uintptr_t)arena;
    } else {
        p = ((void *(*)(int))fn(FN_MEM_GET))(size);
        if (p) *w32(VL_GLOBAL) = 0;
    }
    return p;
}
static uint8_t *vl_node(uint8_t *l) {
    uint8_t *n = vl_alloc(l, 0x1c);
    if (!n) return NULL;
    *(uint32_t *)n = game_va(0x6693c8);
    *(uint32_t *)(n + 0x14) = game_va(VL_VB_VT);
    *(uint32_t *)(n + 0x18) = *w32(VL_GLOBAL);
    *w32(VL_GLOBAL) = 0;
    const int32_t *vt = *(const int32_t **)n;
    *(uint32_t *)(n + vt[1]) = game_va(0x6693c4);
    return n;
}
static uint8_t *vl_item(uint8_t *l) {
    uint8_t *it = vl_alloc(l, 0x60);
    if (!it) return NULL;
    *(uint32_t *)(it + 0x54) = game_va(0x670fe0);
    *(uint32_t *)(it + 0x58) = game_va(VL_VB_VT);
    *(uint32_t *)(it + 0x5c) = *w32(VL_GLOBAL);
    *w32(VL_GLOBAL) = 0;
    ((void *(__attribute__((thiscall)) *)(void *))fn(0x4c8960))(it);
    *(uint32_t *)it = game_va(0x670f48);
    const int32_t *vbtable = *(const int32_t **)(it + 0x54);
    *(uint32_t *)(it + 0x54 + vbtable[1]) = game_va(0x670f44);
    return it;
}
struct vl_node {
    uint32_t vt, id;
    uint8_t *item;
    struct vl_node *next, *prev;
};
static int UI_THIS voicelist_add(uint8_t *l, uint32_t id) {
    struct vl_node **head = (struct vl_node **)(l + 8), **cur = (struct vl_node **)(l + 0xc);
    int32_t *count = (int32_t *)(l + 0x10), *idx = (int32_t *)(l + 0x14);
    if (*count == 0) {
        *head = (struct vl_node *)vl_node(l);
        if (!*head) return 4;
        (*head)->id = id, (*head)->next = *head, (*head)->prev = *head;
        (*head)->item = vl_item(l);
        if (!(*head)->item) return 4;
        UI_VCALL(void(UI_THIS *)(void *, void *), l, 0, (*head)->item);
        *cur = *head;
    } else {
        struct vl_node *n = (struct vl_node *)vl_node(l);
        (*head)->prev->next = n;
        if (!n) return 4;
        n->prev = (*head)->prev;
        n->next = *head;
        (*head)->prev = n;
        *cur = n;
        n->id = id;
        n->item = vl_item(l);
        if (!n->item) return 4;
        UI_VCALL(void(UI_THIS *)(void *, void *), l, 0, n->item);
    }
    *idx = *count;
    (*count)++;
    return 0;
}

static const struct hook jackdd_hooks[] = {
    UI_HOOK(0x633180, voicelist_add, 0x6a, 0xff, 0x68, 0x64, 0x38, 0x66, 0x00),  // push -1; push 0x663864 (SEH frame)

    UI_HOOK(0x63e540, jq_init, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),          // push ebx; push esi; mov esi, ecx; xor ebx, ebx
    UI_HOOK(0x63e590, jq_close, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    UI_HOOK(0x63e5e0, jq_put, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x46, 0x08),     // push esi; mov esi, ecx; push edi; mov eax, [esi+8]
    UI_HOOK(0x63e6e0, jq_put_out, 0x55, 0x8b, 0x6c, 0x24, 0x08),             // push ebp; mov ebp, [esp+8]
    {0x63e7f0, (const uint8_t[]){0x8b, 0x01, 0x85, 0xc0, 0x75, 0x03}, 6, (void *)jq_peek, (void *)jq_peek, &(void *){0},
     &(struct hook_stats){"jq_peek"}, 0, HOOK_ENDS_IN_JCC8},                 // mov eax, [ecx]; test eax, eax; jne
    UI_HOOK(0x63e820, jq_drop, 0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x37),          // push esi; push edi; mov edi, ecx; mov esi, [edi]

    UI_HOOK(0x634c30, windlg_save_entry, 0x83, 0xec, 0x4c, 0x53, 0x56),  // sub esp, 0x4c; push ebx; push esi
    UI_HOOK(0x634cf0, windlg_load_entry, 0x83, 0xec, 0x4c, 0x53, 0x56),
    UI_HOOK(0x634f20, windlg_set_folder, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),  // push esi; push edi; mov edi, [esp+12]
    UI_HOOK(0x634f70, windlg_reset, 0x8d, 0x81, 0x0c, 0x03, 0x00, 0x00),       // lea eax, [ecx+0x30c]
    UI_HOOK(0x5f2c40, ddw_mode, 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c),
    UI_HOOK(0x628f30, dx_setup_entry, 0x81, 0xec, 0x48, 0x03, 0x00, 0x00),  // sub esp, 0x348
    UI_HOOK(0x634fb0, pool_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),
    UI_HOOK(0x634fc0, pool_ctor_n, 0x8b, 0x44, 0x24, 0x04, 0x56),
    UI_HOOK(0x634fe0, pool_free, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    UI_HOOK(0x635050, pool_init, 0x53, 0x55, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x635370, pool_take_fresh, 0x8b, 0x01, 0x53, 0x56, 0x57),
    UI_HOOK(0x6353c0, pool_take, 0x8b, 0x01, 0x53, 0x56, 0x85, 0xc0),
    UI_HOOK(0x635410, ddw_static_init, 0x33, 0xc0, 0x68, 0x50, 0x54, 0x63, 0x00),
    UI_HOOK(0x635450, ddw_release_static, 0xa1, 0x24, 0xe6, 0x9b, 0x00),
    UI_HOOK(0x6354d0, ddw_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),
    UI_HOOK(0x6354f0, ddw_set_mode_screen, 0x8b, 0x44, 0x24, 0x04, 0x6a, 0x01),
    UI_HOOK(0x635510, ddw_set_mode, 0x6a, 0xff, 0x68, 0x7b, 0x38, 0x66, 0x00),
    UI_HOOK(0x635750, ddw_release, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x0c),
    UI_HOOK(0x6357d0, ddw_lock, 0x83, 0xec, 0x6c, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x635840, ddw_unlock, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x0c),
    UI_HOOK(0x635870, ddw_error, 0x8b, 0x44, 0x24, 0x04, 0x3d, 0x9a, 0x01, 0x76, 0x88),
};

struct hook_module jackdd_module = {"jackdd", jackdd_hooks, UI_HOOK_COUNT(jackdd_hooks), NULL, NULL, -1};
