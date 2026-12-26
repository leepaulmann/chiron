// The Jackal library's own DirectDraw set-up, 0x62c860..0x62d390: a driver chooser (a BasePop list of the drivers
// DirectDrawEnumerateA reports) and the full-screen open that follows it (the IDirectDraw2 interface, the display mode
// chosen by the video memory, the primary surface with one back buffer, the palette, the clipper, and the main Buffer
// set over the surfaces), with its release, the GDI device context's lock and unlock, and the clip list set from a
// rectangle. Nothing in the game calls any of it (the game's DirectDraw mode is the art loader's, 0x4bf4b0 and its kin
// in movie.c), so it is rebuilt here from terranx.exe 2.0's disassembly and checked by tests/scenes/ddsetup.scene, whose
// host step (`dd_life`, src/engine/lifestate.c) swaps DirectDrawCreate and DirectDrawEnumerateA in the import table for
// made-up objects whose methods record their calls, runs each function by its game address, and answers the chooser's
// list by clicks. The open's last step closes the main Buffer (0x9b7490) to set it over the surfaces, which a scene
// cannot undo, so the scene stops every open at an earlier step (the clipper's creation at the latest).
//
// Left with the original: 0x62d140 (`xor eax, eax; ret`) and 0x62d150 (`ret`), too short for a jump.
//
// Differences from the original that can't be seen: the chooser's exception frame is not reproduced, and its BasePop is
// a static object rather than on the stack (the chooser is modal and never re-entered).
#include <stdint.h>
#include <string.h>

#include "../engine/game.h"
#include "ui.h"

#define STD __attribute__((stdcall))

enum {
    COUNT = 0x9bc2cc,      // drivers listed
    GUIDS = 0x9bc2e0,      // their GUIDs (a heap copy, or NULL for the primary driver), one word each
    CANCELLED = 0x9bc4a8,  // the chooser was cancelled
    DD = 0x9bc494,         // the IDirectDraw2 interface
    PRIMARY = 0x9bc498,    // the primary surface's IDirectDrawSurface2
    BACK = 0x9bc49c,       // the back buffer's
    PALETTE = 0x9bc4a0,    // the IDirectDrawPalette (8-bit modes)
    CLIPPER = 0x9bc4a4,    // the IDirectDrawClipper
    DD_ON = 0x9bc478,      // set once the open is through
    VIDMEM = 0x9bc484,     // the memory a mode may use
    DC = 0x9bc48c,         // the primary surface's device context while locked
    DC_DEPTH = 0x9b3ab0,   // lock depth
    SCREEN = 0x9bc2d0,     // the screen's rectangle (left, top, right, bottom)
    CAPS = 0x9bc308,       // the driver's DDCAPS (0x16c bytes)
    HEL_CAPS = 0x9bc160,   // the emulation layer's
    MAIN_BUFFER = 0x9b7490,
    GAME_HWND = 0x9b7b28,
    PALETTE_ENTRIES = 0x9b8180,
    IMP_DD_CREATE = 0x669018, IMP_DD_ENUMERATE = 0x66901c, IMP_INTERSECT_RECT = 0x669338, IMP_EQUAL_RECT = 0x6692bc,
    IID_DD2 = 0x66fc38, IID_SURFACE2 = 0x66fc28,
    DDERR = 0x12,  // the open's answer for any refusal
};

static uint32_t *w32(uint32_t addr) { return (uint32_t *)game_at(addr); }
static void *imp(uint32_t slot) { return (void *)(uintptr_t)*w32(slot); }
typedef void(UI_THIS *method_fn)(void *);
static void call(uint32_t addr, void *o) { ((method_fn)(uintptr_t)game_va(addr))(o); }

// A COM call by vtable slot.
#define COM(obj, slot, type, ...) ((type)((*(void ***)(obj))[(slot)]))(obj, ##__VA_ARGS__)

// ---- The chooser ------------------------------------------------------------------------------------------------

// DirectDrawEnumerateA's callback (0x62c860): the driver's description added to the list (as item `count`), its GUID
// copied to the heap (NULL stays NULL); a failed copy leaves the count where it was.
static int STD dd_enum_driver(const void *guid, char *desc, const char *name, uint8_t *pop) {
    (void)name;
    ((int(UI_THIS *)(void *, char *, int))(uintptr_t)game_va(0x612a70))(pop + 0x21d0, desc, (int)*w32(COUNT));
    if (!guid) {
        uint32_t n = *w32(COUNT);
        w32(GUIDS)[n] = 0;
        *w32(COUNT) = n + 1;
        return 1;
    }
    void *block = ((void *(*)(size_t))game_at(0x5d4510))(0x10);
    uint32_t n = *w32(COUNT);
    w32(GUIDS)[n] = (uint32_t)(uintptr_t)block;
    if (block) {
        *w32(COUNT) = n + 1;
        memcpy(block, guid, 0x10);
    }
    return 1;
}

static void vtables(uint8_t *o, uint32_t win, uint32_t buf) {
    *(uint32_t *)o = game_va(win);
    *(uint32_t *)(o + 0x444) = game_va(buf);
}
// A dialog list member taken apart inline: its close, then the game's string list head put back.
static void list_end(uint8_t *m) {
    call(0x4066c0, m);
    uint32_t saved = *(uint32_t *)(m + 4);
    *(uint32_t *)game_at(0x9b3374) = saved;
    *(uint32_t *)m = game_va(0x6693ac);
}
// A button member taken apart inline: its close and its BaseButton destructor.
static void button_end(uint8_t *m) {
    vtables(m, 0x669754, 0x66974c);
    call(0x607da0, m);
    call(0x607040, m);
}
// The BasePop's destructor, inlined three ways as the original has it: `how` 0 after a cancel (the buttons inline),
// 1 after a pick (the buttons by their destructor), 2 after an answer out of the list (the combined widget and the two
// lists by their owners' destructors).
static void pop_end(uint8_t *pop, int how) {
    vtables(pop, 0x6698d4, 0x6698cc);
    call(0x600f00, pop);
    call(0x5fa870, pop + 0x3098);
    if (how < 2) {
        call(0x406910, pop + 0x2358);
        call(0x608e10, pop + 0x2d70);
        call(0x5d4dd0, pop + 0x2358);
        list_end(pop + 0x21a8);
        list_end(pop + 0x2178);
    } else {
        call(0x406af0, pop + 0x21d0);
        call(0x406820, pop + 0x2180);
        call(0x406820, pop + 0x2150);
    }
    call(0x5e3820, pop + 0x2118);
    if (how == 0) {
        button_end(pop + 0x15a8);
        button_end(pop + 0xa5c);
    } else {
        call(0x406880, pop + 0x15a8);
        call(0x406880, pop + 0xa5c);
    }
    call(0x5d45b0, pop + 0xa28);
    call(0x5d4dd0, pop);
}

// The chooser (0x62c8e0): a list popup (flags 0x42: a list and Cancel) of the drivers; the chosen driver's GUID copy, or
// NULL for the primary driver, for an answer out of the list or for a cancel (which also sets the cancelled word).
static void *UI_CDECL dd_choose(void) {
    static uint8_t pop[0x3230] __attribute__((aligned(16)));
    ((void *(UI_THIS *)(void *))(uintptr_t)game_va(0x600860))(pop);
    ((int(UI_THIS *)(void *, int, int))(uintptr_t)game_va(0x6015b0))(pop, 0x42, 0);
    *w32(COUNT) = 0;
    ((int(STD *)(uint32_t, void *))imp(IMP_DD_ENUMERATE))(game_va(0x62c860), pop);
    int r = ((int(UI_THIS *)(void *, int, int))(uintptr_t)game_va(0x602600))(pop, 0, 0);
    if (r == -1) {
        *w32(CANCELLED) = 1;
        pop_end(pop, 0);
        return NULL;
    }
    if (r >= 0 && r < (int)*w32(COUNT)) {
        void *guid = (void *)(uintptr_t)w32(GUIDS)[r];
        pop_end(pop, 1);
        return guid;
    }
    pop_end(pop, 2);
    return NULL;
}

// 0x62d0f0: the chooser alone; answers 0.
static int UI_CDECL dd_choose_only(void) {
    ((void *(*)(void))game_at(0x62c8e0))();
    return 0;
}

// ---- The open ---------------------------------------------------------------------------------------------------

// EnumDisplayModes' callback (0x62cd10): the widest mode (up to 1024) whose surfaces, front and back, fit twice over in
// the memory there is.
static int STD dd_enum_mode(const uint32_t *desc, uint32_t *best) {
    uint32_t need = (desc[5] + 1) * desc[4] * desc[2] * 2;
    if (need < *w32(VIDMEM) && desc[3] <= 0x400 && desc[3] > *best) *best = desc[3];
    return 1;
}

static int release_dd(void) {
    void *dd = (void *)(uintptr_t)*w32(DD);
    COM(dd, 2, uint32_t(STD *)(void *));
    *w32(DD) = 0;
    return DDERR;
}

// The open (0x62cd50, `bpp` bits a pixel): whatever was open released, the chooser, DirectDraw created on the chosen
// driver and its IDirectDraw2 taken, the current mode's size and the caps read for the memory a mode may use, the
// widest mode that fits, exclusive full-screen at it (3/4 as high), the primary surface with a back buffer and their
// IDirectDrawSurface2s (the first interfaces are never released, as in the original), an 8-bit palette from the game's
// entries, set on both surfaces whatever the depth, a clipper, and the main Buffer closed and set over the back buffer
// and the clipper. 0 when done or cancelled, 0x12 when DirectDraw refused a step (the interface released).
static int UI_CDECL dd_open(int bpp) {
    void *dd = (void *)(uintptr_t)*w32(DD);
    if (dd) {
        COM(dd, 2, uint32_t(STD *)(void *));
        *w32(DD) = 0;
    }
    *w32(MAIN_BUFFER + 0x58) = *w32(MAIN_BUFFER + 0x5c) = 0;
    *w32(PRIMARY) = *w32(BACK) = *w32(DD_ON) = *w32(CANCELLED) = 0;
    void *guid = ((void *(*)(void))game_at(0x62c8e0))();
    if (*w32(CANCELLED)) return 0;
    void *dd1;
    if (((uint32_t(STD *)(void *, void **, void *))imp(IMP_DD_CREATE))(guid, &dd1, NULL)) return DDERR;
    if (COM(dd1, 0, uint32_t(STD *)(void *, void *, void *), game_at(IID_DD2), game_at(DD))) {
        COM(dd1, 2, uint32_t(STD *)(void *));
        return DDERR;
    }
    COM(dd1, 2, uint32_t(STD *)(void *));
    // One surface description serves every step, as the original's frame does: the current mode's, then the
    // enumeration's filter, then the primary surface's (only the fields each step's flags name are read).
    uint32_t desc[0x6c / 4];
    desc[0] = 0x6c;
    dd = (void *)(uintptr_t)*w32(DD);
    if (COM(dd, 12, uint32_t(STD *)(void *, void *), desc)) return release_dd();
    *w32(CAPS) = *w32(HEL_CAPS) = 0x16c;
    if (COM(dd, 11, uint32_t(STD *)(void *, void *, void *), game_at(CAPS), game_at(HEL_CAPS))) return release_dd();
    *w32(VIDMEM) = (desc[5] + 1) * desc[4] * desc[2] + *w32(CAPS + 0x40);
    uint32_t best = 0;
    desc[0] = 0x6c, desc[1] = 0x1000;            // DDSD_PIXELFORMAT
    desc[0x48 / 4] = 0x20, desc[0x4c / 4] = 0x40;  // the pixel format's size, DDPF_RGB
    desc[0x54 / 4] = (uint32_t)bpp;
    if (COM(dd, 8, uint32_t(STD *)(void *, uint32_t, void *, void *, uint32_t), 0, desc, &best, game_va(0x62cd10)))
        return release_dd();
    if (!best) return release_dd();
    if (COM(dd, 20, uint32_t(STD *)(void *, uint32_t, uint32_t), *w32(GAME_HWND), 0x13)) return release_dd();
    int w = (int)best, h = w * 3 / 4;
    if (COM(dd, 21, uint32_t(STD *)(void *, int, int, int, int, int), w, h, bpp, 0, 0)) return release_dd();
    w32(SCREEN)[2] = best, w32(SCREEN)[0] = 0, w32(SCREEN)[1] = 0, w32(SCREEN)[3] = (uint32_t)h;
    void *surf;
    desc[0] = 0x6c, desc[1] = 0x21;  // DDSD_CAPS, DDSD_BACKBUFFERCOUNT
    desc[0x68 / 4] = 0x4218;         // primary, flip, complex, video memory
    desc[5] = 1;
    if (COM(dd, 6, uint32_t(STD *)(void *, void *, void **, void *), desc, &surf, NULL)) return release_dd();
    uint32_t caps = 4;  // the back buffer
    void *back;
    if (COM(surf, 12, uint32_t(STD *)(void *, void *, void **), &caps, &back)) return release_dd();
    COM(surf, 0, uint32_t(STD *)(void *, void *, void *), game_at(IID_SURFACE2), game_at(PRIMARY));
    COM(back, 0, uint32_t(STD *)(void *, void *, void *), game_at(IID_SURFACE2), game_at(BACK));
    dd = (void *)(uintptr_t)*w32(DD);
    if (bpp == 8 && COM(dd, 5, uint32_t(STD *)(void *, uint32_t, uint32_t, void *, void *), 4, *w32(PALETTE_ENTRIES),
                        game_at(PALETTE), NULL))
        return release_dd();
    void *p = (void *)(uintptr_t)*w32(PRIMARY);
    COM(p, 31, uint32_t(STD *)(void *, uint32_t), *w32(PALETTE));
    p = (void *)(uintptr_t)*w32(BACK);
    COM(p, 31, uint32_t(STD *)(void *, uint32_t), *w32(PALETTE));
    dd = (void *)(uintptr_t)*w32(DD);
    if (COM(dd, 4, uint32_t(STD *)(void *, uint32_t, void *, void *), 0, game_at(CLIPPER), NULL)) return release_dd();
    *w32(DD_ON) = 1;
    call(0x5d7470, game_at(MAIN_BUFFER));
    *w32(MAIN_BUFFER + 0x50) = 0;
    *w32(MAIN_BUFFER + 0x60) = 0;
    *w32(MAIN_BUFFER + 0x58) = *w32(BACK);
    *w32(MAIN_BUFFER + 0x5c) = *w32(CLIPPER);
    return 0;
}

// The release (0x62d100, from the library's close): the interface released and every word the open set cleared.
static int UI_CDECL dd_release(void) {
    void *dd = (void *)(uintptr_t)*w32(DD);
    if (dd) {
        COM(dd, 2, uint32_t(STD *)(void *));
        *w32(DD) = 0;
    }
    *w32(MAIN_BUFFER + 0x58) = *w32(MAIN_BUFFER + 0x5c) = 0;
    *w32(PRIMARY) = *w32(BACK) = *w32(DD_ON) = 0;
    return 0;
}

// The primary surface's device context taken (0x62d160) and given back (0x62d1a0), counted in depth; answers it.
static uint32_t UI_CDECL dd_get_dc(void) {
    ++*w32(DC_DEPTH);
    void *p = (void *)(uintptr_t)*w32(PRIMARY);
    if (p && !*w32(DC)) COM(p, 17, uint32_t(STD *)(void *, void *), game_at(DC));
    return *w32(DC);
}
static void UI_CDECL dd_release_dc(void) {
    --*w32(DC_DEPTH);
    void *p = (void *)(uintptr_t)*w32(PRIMARY);
    if (p && *w32(DC)) {
        COM(p, 26, uint32_t(STD *)(void *, uint32_t), *w32(DC));
        *w32(DC) = 0;
    }
}

// The back buffer's clip list: the part of `r` (0x62d1e0) or of the whole screen (0x62d2c0) within the screen, as one
// rectangle; nothing when they don't meet, and the clipper taken off when the part is the whole screen.
static void clip_to(const int32_t *r) {
    int32_t cut[4];
    if (!((int(STD *)(int32_t *, const void *, const int32_t *))imp(IMP_INTERSECT_RECT))(cut, game_at(SCREEN), r)) return;
    void *back = (void *)(uintptr_t)*w32(BACK);
    if (((int(STD *)(const void *, int32_t *))imp(IMP_EQUAL_RECT))(game_at(SCREEN), cut)) {
        COM(back, 28, uint32_t(STD *)(void *, uint32_t), 0);
        return;
    }
    // A RGNDATA: the header (size 0x20, RDH_RECTANGLES, one rectangle, its size 0x10, the bounds), then the rectangle.
    int32_t rgn[12] = {0x20, 1, 1, 0x10, cut[0], cut[1], cut[2], cut[3], cut[0], cut[1], cut[2], cut[3]};
    void *clip = (void *)(uintptr_t)*w32(CLIPPER);
    COM(clip, 7, uint32_t(STD *)(void *, void *, uint32_t), rgn, 0);
    COM(back, 28, uint32_t(STD *)(void *, uint32_t), *w32(CLIPPER));
}
static void UI_CDECL dd_clip_rect(const int32_t *r) {
    if (*w32(BACK) && r) clip_to(r);
}
static void UI_CDECL dd_clip_screen(void) {
    if (*w32(BACK)) clip_to((const int32_t *)game_at(SCREEN));
}

static const struct hook ddsetup_hooks[] = {
    UI_HOOK(0x62c860, dd_enum_driver, 0xa1, 0xcc, 0xc2, 0x9b, 0x00),  // mov eax, [0x9bc2cc]
    UI_HOOK(0x62c8e0, dd_choose, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // mov eax, fs:[0]
    UI_HOOK(0x62cd10, dd_enum_mode, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x84, 0xc4, 0x9b, 0x00),
    UI_HOOK(0x62cd50, dd_open, 0xa1, 0x94, 0xc4, 0x9b, 0x00),  // mov eax, [0x9bc494]
    UI_HOOK(0x62d0f0, dd_choose_only, 0xe8, 0xeb, 0xf7, 0xff, 0xff),  // call 0x62c8e0
    UI_HOOK(0x62d100, dd_release, 0xa1, 0x94, 0xc4, 0x9b, 0x00),
    UI_HOOK(0x62d160, dd_get_dc, 0x8b, 0x0d, 0xb0, 0x3a, 0x9b, 0x00),  // mov ecx, [0x9b3ab0]
    UI_HOOK(0x62d1a0, dd_release_dc, 0x8b, 0x15, 0xb0, 0x3a, 0x9b, 0x00),
    UI_HOOK(0x62d1e0, dd_clip_rect, 0xa1, 0x9c, 0xc4, 0x9b, 0x00),
    UI_HOOK(0x62d2c0, dd_clip_screen, 0xa1, 0x9c, 0xc4, 0x9b, 0x00),
};

struct hook_module ddsetup_module = {"ddsetup", ddsetup_hooks, UI_HOOK_COUNT(ddsetup_hooks), NULL, NULL, -1};
