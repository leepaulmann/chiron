// The game's WinMain (0x45f950), which the C runtime's start-up calls and whose answer it exits with: the command line kept,
// a few start-up words set, the screen mode chosen from the preferences (with DirectDraw, 1024 by 768 when the screen is at
// least 1024 wide or the preferences name a width that big, else 800 by 600, in 8 bits), a check of the DirectX version
// ("10.10"), the main window made with the game's title, the drawing set up, the sound started with the 3-D and EAX options
// the preferences ask for (and written back to them), unless Shift is held, the font arialn.ttf loaded into the game's
// static Font at 0x7d3948, and then the game run (0x52aa30, which returns when the player quits) and the font and the window
// shut down. A failed check, window or drawing set-up answers 0.
//
// Not a screen class but a single function, with a module of its own (winmain_module). No scene sees its work directly (the
// host's screen does not follow the mode asked for while DirectDraw is off in the preferences, and the words it writes are
// overwritten or unread before the first snap), so it is checked by the start-up probe (src/engine/startprobe.c): with
// CHIRON_START_PROBE set the host records, in both modes alike, every call it makes with its arguments and answers, and at
// run_game's entry the words it wrote, for the state region `start_probe`. winmain.scene runs it with the preferences as they
// are (and words on the command line); winmain_dd, winmain_dd1024, winmain_ddscreen and winmain_ddmetrics have the probe
// answer the DirectDraw, video mode, DirectSound3D and EAX preferences and Shift so that each branch is taken. The failure
// paths (a failed DirectX check, Jackal start or drawing set-up, which answer 0 and end the program) and the shutdowns after
// run_game are compared by hand from the probe's stderr lines and the exit status (CHIRON_START_PROBE 0x100, 0x200, 0x400),
// since the program ends before any snap. The start-up Font is set up through its game address, as the original calls it,
// so that the probe sees the call.
//
// Odd things the original does that are kept: the window procedure word (0x696ecc) is set to 0x604e40 and then, after a test of
// a constant address that cannot fail, to 0x404fb0; with DirectDraw off in the preferences the width, height and depth given to
// the window are the word that holds the command line's address (the original's local for them is that argument's slot, never
// set on that path).
// Differences from OpenSMACX/Thinker: they have none of this function's body; the names here are our own.
#include <stdint.h>
#include <string.h>

#include "../engine/game.h"
#include "ui.h"

enum {
    COMMAND_LINE = 0x7d3970,  // char[]: the command line, kept
    START_WORD = 0x9a6488,    // set to 1
    START_WORD_2 = 0x9469fc,  // cleared
    WNDPROC = 0x696ecc,       // the main window's procedure
    WNDPROC_DEFAULT = 0x604e40,
    WNDPROC_GAME = 0x404fb0,
    WIN_FLAGS = 0x6970dc,     // 4 set
    APP = 0x94c590,           // the application object the window is made for
    FONT = 0x7d3948,          // the game's static Font, which the window is given and arialn.ttf is loaded into
    HWND_WORD = 0x9b7b28,     // the main window's handle, for the sound
    FACE = 0x691b2c,          // char *: the face of the game's own font
    S_VIDEO_MODE = 0x6853c0, S_DIRECTDRAW = 0x6853cc, S_TITLE = 0x6853d8, S_DS3D = 0x6853f4, S_DS3D_2 = 0x6853fc, S_EAX = 0x685404,
    S_EAX_2 = 0x685408, S_FONT_FILE = 0x68540c, S_DX_VERSION = 0x685418,
};
// The game's functions it calls: the DirectX version check, the window's creation, the drawing set-up, the sound's start, the
// game itself, and the font's and the window's shutdown.
enum { DX_CHECK = 0x62d570, MAKE_WINDOW = 0x62d3a0, DRAW_SETUP = 0x6185a0, SOUND_START = 0x4c5ce0, RUN_GAME = 0x52aa30,
       FONT_SHUTDOWN = 0x618d20, WINDOW_SHUTDOWN = 0x62d500, FONT_INIT_2 = 0x6190d0 };
enum { VK_SHIFT = 0x10 };

static char *text(uint32_t addr) { return game_at(addr); }
static int32_t *at(uint32_t addr) { return game_at(addr); }
typedef int (*fn0)(void);

static int __attribute__((stdcall)) winmain(void *instance, void *previous, char *command_line, int show) {
    (void)instance, (void)previous, (void)show;
    char *kept = text(COMMAND_LINE);
    kept[0] = 0;
    if (command_line) strcat(kept, command_line);
    *at(START_WORD) = 1;
    *at(START_WORD_2) = 0;
    *at(WNDPROC) = (int32_t)game_va(WNDPROC_DEFAULT);
    *at(WNDPROC) = (int32_t)game_va(WNDPROC_GAME);
    *at(WIN_FLAGS) |= 4;

    int w = game_prefs_get_2(text(S_VIDEO_MODE), 0, 0);
    int dd = game_prefs_get_2(text(S_DIRECTDRAW), 1, 0);
    int h, depth;
    if (dd) {
        if (!w) w = game_get_system_metrics(0);
        if (w >= 0x400) w = 0x400, h = 0x300;
        else w = 0x320, h = 0x258;
        depth = 8;
    } else {
        w = h = depth = (int)(intptr_t)command_line;
    }
    if (((int (*)(const char *))game_at(DX_CHECK))(text(S_DX_VERSION))) return 0;
    if (((int (*)(void *, void *, const char *, int, int, int, int))game_at(MAKE_WINDOW))(game_at(APP), game_at(FONT), text(S_TITLE),
                                                                                         dd ? 4 : 0, w, h, depth))
        return 0;
    if (((fn0)game_at(DRAW_SETUP))()) return 0;

    int sound = 0xa;
    if (game_prefs_get_2(text(S_DS3D), 1, 0)) {
        sound = 0x2a;
        game_prefs_put_2(text(S_DS3D_2), 1, 0);
        if (game_prefs_get_2(text(S_EAX), 1, 0)) {
            sound = 0x6a;
            game_prefs_put_2(text(S_EAX_2), 1, 0);
        }
    }
    if (!(((uint16_t)game_get_async_key_state(VK_SHIFT) >> 8) & 0xff)) ((void (*)(int, int))game_at(SOUND_START))(*at(HWND_WORD), sound);
    ((int(__attribute__((thiscall)) *)(void *, const char *, const char *, int, int))game_at(FONT_INIT_2))(
        game_at(FONT), text(S_FONT_FILE), *(char **)game_at(FACE), 0xc, 0);
    ((fn0)game_at(RUN_GAME))();
    ((fn0)game_at(FONT_SHUTDOWN))();
    ((fn0)game_at(WINDOW_SHUTDOWN))();
    return 1;
}

static const struct hook winmain_hooks[] = {
    UI_HOOK(0x45f950, winmain, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),  // push ebp; mov ebp, esp; mov eax, [ebp+0x10]
};

struct hook_module winmain_module = {"winmain", winmain_hooks, UI_HOOK_COUNT(winmain_hooks), NULL, NULL, -1};
