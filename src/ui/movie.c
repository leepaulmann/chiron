// The movie front end and its players: what the game shows when a secret project is completed (amovie_project, from the
// project's line of the movie list), at the opening, at the game's end and for the other movies it names (amovie_project_2,
// given a movie's name). Rebuilt from terranx.exe 2.0's disassembly.
//
// amovie_project_2 builds two players on its stack and tries, in turn, movies\<name>.wve with the EA player, the same under
// k:\game\ (only when the preference "Firaxis" is set: the developers' own drive), movies\<name>.avi with the MCI player,
// and that under k:\game\; then it takes both players down. Every movie of the game is a .wve.
//
// - The EA player (an object of 0xe68 bytes: the movie's section name, the DirectDraw objects, the EA library's handle and
//   the parameter block it is opened with, a Buffer and the closing text's typing delay). Its play (0x4bea50) opens
//   DirectDraw (0x4bf4b0: a full-screen display mode of 640x480 at 16, 24, 32 or 8 bits, a primary surface with one back
//   buffer and a clipper, both surfaces cleared), hides the cursor, opens the movie with the EA library (0x5cae80, whose
//   decoders are eavideo.c) and steps it (0x5cb610) every 30 ms until it ends. A press of Return, Escape or Space or a click
//   of either button stops it (0x5cb660); the library also asks the poll (0x4bf390) between frames. A movie that ran to its
//   end is followed by its text (0x4bef00), when the movie list (movlist.txt) has a section of the movie's name: three
//   fonts and their colours, the rectangle the text is centred in, the typing delay and how long it stays, then the lines
//   (a line that starts with '@' brings in the text of a label of the script). The text is typed into the primary surface a
//   letter at a time (0x4bee60, the Buffer's per-letter callback, which waits the delay after each), and stays for its time.
//   The release (0x4bf400) puts the display mode back and lets the DirectDraw objects go; after it the game's screen is
//   drawn again and the cursor shown. The sound mixer is paused (or, with the preference 8BitMovieSound, put in its 8-bit
//   mode) for the movie and put back after (soundeng.c).
// - The MCI player (a GraphicWin with an MCI movie device 0xa14 into it): the device opens the file as "avivideo" in a
//   child window, takes the movie's palette and plays with notification; the window runs its modal loop until the device's
//   notification clears its playing bit. Chiron's winmm has no MCI (mciSendCommandA answers MCIERR_DEVICE_NOT_INSTALLED),
//   so the device never opens: the window is made and shown, both opens fail, and amovie_project_2 takes it down.
//
// Hooked (UI_HOOK, no shadow checks: these open files, allocate and draw), and checked by tests/scenes/movie.scene:
// amovie_project, amovie_project_2, the MCI window's play (0x404070, reached through a .avi the scene makes; its opens fail),
// and the EA player's play, DirectDraw set-up, text, per-letter callback and release. quiet.c's holds of amovie_project and
// amovie_project_2 stay chained in front in shadow mode, so a check holds the movie and plays it after. Only amovie_project,
// amovie_project_2 and the per-letter callback are reached by the game from outside (by call or by pointer); the rest are
// reached through them, here as in the original, and hooked so that CHIRON_SKIP=movie gives the class back whole.
//
// The MCI device (0x5ffd80 to 0x600390: constructor, close, open, play, stop, the playing test, the window procedure the
// device's window is subclassed with, and the uncalled mouse forwarders 0x5ffe40/0x5ffe80, position query 0x6002f0 and
// paint 0x600330) is hooked too. With no MCI in Chiron's winmm, everything past the failed open is unreachable in a game,
// so mci.scene's `host mci_life` runs a scratch device through all of it with MCI's and the window calls answered by
// recorders in the import table (src/engine/lifestate.c), and compares the calls and the fields step by step.
//
// Written but not hooked (they are used by the hooked functions, or kept for the class's sake):
// - The EA library's poll (0x4bf390): the play hands it to the library, but the library never calls it for the game's
//   movies (a plant that stops the movie at the first call changed nothing; the play's own loop takes the keys).
// - The MCI device's destructor (0x4042c0), the MCI window's destructor (0x404310), deleting destructor (0x4043a0) and
//   playing test (0x4041c0, a vtable slot of its modal loop). The two destructors run on every movie, on objects of
//   amovie_project_2's stack, but what they do leaves no trace a scene sees, and only the original's amovie_project_2
//   calls them by address. The deleting destructor is reached only through the vtable; the playing test only past a
//   good open.
// - do_video (0x636300), the Jackal video player's step, which the task loop (0x5fcbb0) calls on every pass: it walks the
//   list of open video streams (0x9be640, ten slots, the count at 0x9be68c) and steps each one that is playing. Nothing
//   ever opens a stream: the stream class's constructor (0x636400) has no caller, call or pointer, and the only code that
//   puts a stream in the list (0x636740) is reached only from itself. So the count is always 0 and do_video returns at
//   once: no plant can show. Its callees (0x6365b0 to 0x638130: close, decode, read and play a frame, advance the audio)
//   and the rest of the class stay the original's, since none of it can run, and so does 0x6381e0; its frame queue
//   (0x63e540 to 0x63e85f, called only from 0x636300..0x637fff) is jackdd.c's, checked on a scratch queue.
// - The EA player's DirectDraw branch of the release (the preference DirectDraw set: the game's own display mode put back,
//   0x5f2c40) is written but walked by no scene: the preferences have DirectDraw off.
//
// Left with the original: the functions nothing calls (a byte scan finds no call, jump or pointer): the MCI window's
// constructor (0x404010, which amovie_project_2 inlines), the EA player's destructor (0x4043d0, likewise), a method twin of
// the per-letter callback (0x4bedc0); the MCI window's one-line vtable stubs (0x4041e0 to 0x4042b0); the EA player's
// constructor (0x4bea30, outside the range: a Buffer's constructor and one word cleared) is called by address.
//
// Odd things the original does that are kept: the play's message loop takes messages with PeekMessage and GetMessage and
// dispatches them only when GetMessage answers 0 (WM_QUIT); every other message is dropped, and the poll drops what it takes
// too. The DirectDraw set-up never releases the surface and back buffer it queried the second interfaces from, nor the
// clipper; the release keeps the back buffer's pointer and lets the first DirectDraw object's (released at once) stand
// until it clears it. The MCI window's second open (with k:\game\ in front of the name) builds that name in the game's
// string buffer but passes an empty name; the play's notification window is the device window's handle cut to 16 bits.
// The closing text waits in a busy loop on timeGetTime.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the DDBLTFX the set-up clears
// the surfaces with is zeroed (the original sets only its size and colour; Chiron's DirectDraw reads only those).
// Differences from OpenSMACX/Thinker: OpenSMACX names amovie_project and amovie_project_2 and has none of the bodies; the
// other names here are our own.
#include "movie.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/game.h"

// ---- Pure parts ---------------------------------------------------------------------------------------------

uint32_t movie_player_flags(uint32_t word, uint32_t flags) { return (word | 0xba11600u | 0x600000u) | (flags & 0x807fu); }

int movie_text_top(int top, int bottom, int height) { return top + (bottom - height - top) / 2; }

void movie_section(char *out, const char *path) {
    const char *slash = strrchr(path, '\\');
    out[0] = 0;
    strcat(out, slash ? slash + 1 : path);
    char *dot = strrchr(out, '.');
    if (dot) *dot = 0;
}

void movie_mci_geometry(const int32_t src[4], int32_t dest[4], int32_t *width, int32_t *height) {
    dest[0] = src[0], dest[1] = src[1];
    dest[2] = 2 * src[2] - src[0], dest[3] = 2 * src[3] - src[1];
    *width = (src[2] - src[0]) * 2, *height = (src[3] - src[1]) * 2;
}

// ---- The game's functions and data --------------------------------------------------------------------------

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret (*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)
#define STD __attribute__((stdcall))
#define IMPORT(type, addr) (*(__typeof__(type) *)game_at(addr))

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static const char *text(uint32_t addr) { return (const char *)game_at(addr); }

enum {
    MIXER = 0x90d978,        // the sound engine's mixer
    CURRENT_EA = 0x8cc254,   // the EA player playing, or 0
    EA_STOPPED = 0x8cc250,   // set when the player stopped the movie
    MCI_CURRENT = 0x9b8190,  // the MCI device playing, or 0
    MCI_HWND = 0x9b8194,     // the game's window, kept by the MCI open for its window procedure
    HWND = 0x9b7b28,         // the game's window
    SCREEN_W = 0x9b7b1c,
    SCREEN_H = 0x9b7b20,
    STRBUF = 0x9b86a0,
    SCRIPT_FILE = 0x691b00,  // char *: the script file a movie text's '@' label is read from
    MAIN_BUFFER = 0x9b7490,
    GAME_PALETTE = 0x94c590,
    STREAMS = 0x9be640,      // the Jackal video streams open, [10]
    STREAM_COUNT = 0x9be68c,

    // strings
    S_PROJECTS = 0x682748, S_MOVLIST = 0x682754, S_MOVIES = 0x68275c, S_WVE = 0x682764, S_FIRAXIS = 0x68276c,
    S_KGAME = 0x682774, S_WVE_2 = 0x682780, S_AVI = 0x682788, S_FIRAXIS_2 = 0x682790, S_KGAME_2 = 0x682798, S_AVI_2 = 0x6827a4,
    S_KGAME_3 = 0x6827ac, S_8BIT = 0x687aa0, S_8BIT_2 = 0x687ab0, S_MOVLIST_FILE = 0x687ac0, S_DIRECTDRAW = 0x687ac8,
    S_AVIVIDEO = 0x696e94,
    IID_DD2 = 0x66fc38, IID_SURFACE2 = 0x66fc28,

    // vtables
    VT_MCIWIN = 0x669458, VT_MCIWIN_BUF = 0x669450,
    SL_VTABLE = 0x6698c4, SL_PART_VTABLE = 0x6698c0, SL_BASE_VTABLE = 0x6693a4, SL_BASE_PART = 0x6693a0, SL_VBPTR = 0x66b0ec,
    SL_VB_VTABLE = 0x6693ac, SL_HEAD = 0x9b3374,

    // the game's code the players hand out
    EA_POLL = 0x4bf390, EA_LETTER = 0x4bee60, MCI_WNDPROC = 0x5ffec0,
    WIN_FLAGS = 0x404000,    // the MCI window's style word (a number that happens to be a code address)
};

// Imports, through the game's table so the journal sees them.
typedef struct {
    void *hwnd;
    uint32_t message, wparam, lparam, time;
    int32_t x, y;
} msg_t;
#define ShowCursor_ IMPORT(int(STD *)(int), 0x669354)
#define PeekMessage_ IMPORT(int(STD *)(msg_t *, void *, unsigned, unsigned, unsigned), 0x669358)
#define GetMessage_ IMPORT(int(STD *)(msg_t *, void *, unsigned, unsigned), 0x669350)
#define TranslateMessage_ IMPORT(int(STD *)(msg_t *), 0x66935c)
#define DispatchMessage_ IMPORT(int(STD *)(msg_t *), 0x669340)
#define Sleep_ IMPORT(void(STD *)(uint32_t), 0x66912c)
#define timeGetTime_ IMPORT(uint32_t(STD *)(void), 0x669368)
#define CharUpper_ IMPORT(char *(STD *)(char *), 0x66931c)
#define MoveWindow_ IMPORT(int(STD *)(void *, int, int, int, int, int), 0x669324)
#define ShowWindow_ IMPORT(int(STD *)(void *, int), 0x669320)
#define mciSendCommand_ IMPORT(uint32_t(STD *)(unsigned, unsigned, uint32_t, void *), 0x66937c)
#define DefWindowProc_ IMPORT(long(STD *)(void *, unsigned, uint32_t, long), 0x6692b0)
#define CallWindowProc_ IMPORT(long(STD *)(void *, void *, unsigned, uint32_t, long), 0x6692ac)
#define SetWindowLong_ IMPORT(long(STD *)(void *, int, long), 0x6692d8)
#define GetDC_ IMPORT(void *(STD *)(void *), 0x66927c)
#define ReleaseDC_ IMPORT(int(STD *)(void *, void *), 0x669280)
#define BitBlt_ IMPORT(int(STD *)(void *, int, int, int, int, void *, int, int, uint32_t), 0x669054)
#define GetPaletteEntries_ IMPORT(unsigned(STD *)(void *, unsigned, unsigned, uint8_t *), 0x6690a0)
// DirectDrawCreate, through the game's thunk (0x5d44fc: a jump through its import)
#define DirectDrawCreate_ GAME_FN(long(STD *)(void *, void **, void *), 0x5d44fc)

// The C runtime's and the toolkit's, by their game addresses (so hooks on them stay in front).
#define c_strcat CDECL_FN(char *, 0x645470, char *, const char *)
#define c_strrchr CDECL_FN(char *, 0x6458a0, const char *, int)
#define c_memset CDECL_FN(void *, 0x6465f0, void *, int, size_t)
#define op_delete CDECL_FN(void, 0x64557f, void *)
#define win_get_dc_ CDECL_FN(void *, 0x5ec690, void)
#define win_release_dc_ CDECL_FN(void, 0x5ec6f0, void)
#define text_open CDECL_FN(int, 0x5fd550, const char *, const char *)
#define text_get CDECL_FN(char *, 0x5fd570, void)
#define text_close CDECL_FN(void, 0x5fd530, void)
#define text_item CDECL_FN(char *, 0x5fd670, void)
#define text_item_number CDECL_FN(int, 0x5fd740, void)
#define filefind_get CDECL_FN(char *, 0x6005d0, const char *)
#define prefs_get CDECL_FN(int, 0x59db40, const char *, int, int)
#define do_all_non_input CDECL_FN(void, 0x5fcb20, void)
#define flush_input CDECL_FN(void, 0x5fd120, void)
#define win_update_screen CDECL_FN(void, 0x5f7320, int, int)
#define win_flip CDECL_FN(void, 0x5efd20, int)
#define set_video_mode CDECL_FN(void, 0x5f2c40, int, int, int, int)
#define ea_open CDECL_FN(void *, 0x5cae80, const char *, void *, void *)
#define ea_step CDECL_FN(int, 0x5cb610, void *)
#define ea_stop CDECL_FN(void, 0x5cb660, void *)
#define jackal_log CDECL_FN(void, 0x626250, const char *, const char *, uint32_t, int, int)
#define mixer_pause THIS_FN(void, 0x4c4fc0, void *)       // the sound engine's mixer (soundeng.c's mix_x48 ... mix_x70)
#define mixer_unpause THIS_FN(void, 0x4c4fd0, void *)
#define mixer_restore THIS_FN(int, 0x4c51c0, void *)
#define mixer_8bit THIS_FN(int, 0x4c51d0, void *)
#define mixer_device THIS_FN(void *, 0x4c5190, void *)
#define win_ctor THIS_FN(void *, 0x5d4cf0, void *)
#define win_close THIS_FN(void, 0x5d4e40, void *)
#define win_dtor THIS_FN(void, 0x5d4dd0, void *)
#define win_init THIS_FN(int, 0x5d4ef0, void *, int, int, int, int, int, uint32_t, uint32_t, int, int)
#define win_set_flag THIS_FN(void, 0x5d5250, void *, int)
#define buffer_ctor THIS_FN(void *, 0x5d7210, void *)
#define buffer_dtor THIS_FN(void, 0x5d7410, void *)
#define buffer_init THIS_FN(int, 0x5d7670, void *, int, int, int, void *)
#define buffer_fill_all THIS_FN(void, 0x5dfb50, void *, int)
#define buffer_set_font THIS_FN(void, 0x5dac70, void *, void *, void *, void *, void *)
#define buffer_color(addr) THIS_FN(void, addr, void *, int, int, int, int)
#define buffer_strings_height THIS_FN(int, 0x5dad70, void *, void *, int, int)
#define buffer_write_strings THIS_FN(int, 0x5db040, void *, void *, int, int, int, int)
#define buffer_write_raw THIS_FN(int, 0x5dbd00, void *, const char *, int, int, int)
#define palette_ctor THIS_FN(void *, 0x5fe2a0, void *)
#define palette_dtor THIS_FN(void, 0x5fe2e0, void *)
#define palette_init THIS_FN(int, 0x5fe330, void *)
#define palette_set THIS_FN(int, 0x5fe460, void *)
#define palette_update THIS_FN(int, 0x5fe6d0, void *)
#define font_ctor THIS_FN(void *, 0x618ea0, void *)
#define font_dtor THIS_FN(void, 0x618ee0, void *)
#define font_init THIS_FN(int, 0x618f40, void *, const char *, int, int)
#define strlist_ctor THIS_FN(void *, 0x401000, void *, int)
#define strlist_close THIS_FN(void, 0x401060, void *)
#define strlist_remove_all THIS_FN(void, 0x402970, void *)
#define stringlist_load THIS_FN(int, 0x608980, void *, const char *, const char *, int, int)
#define stringlist_add THIS_FN(int, 0x608ba0, void *, const char *)
#define ea_ctor THIS_FN(void *, 0x4bea30, void *)
#define stream_decode THIS_FN(int, 0x637910, void *, int)   // the Jackal stream's frame functions (unreached)
#define stream_read THIS_FN(int, 0x637c30, void *)
#define stream_play THIS_FN(int, 0x637d70, void *)

// ---- The objects ---------------------------------------------------------------------------------------------

// The parameter block the EA library is opened with (0x7b4 bytes, cleared first): only the words the front end sets.
struct ea_params {
    int32_t f0;
    uint32_t flags;     // 0x4
    int32_t mode;       // 0x8: 5
    void *dd, *dd2;     // 0xc, 0x10
    void *primary;      // 0x14
    void *back;         // 0x18
    GAME_PAD(0x1c, 0x54);
    void *sound;        // 0x54: the mixer's device
    int32_t f58;        // 0x58
    GAME_PAD(0x5c, 0xb0);
    uint32_t poll;      // 0xb0: the function the library asks between frames
    GAME_PAD(0xb4, 0x7b4);
};
GAME_AT(struct ea_params, sound, 0x54);
GAME_AT(struct ea_params, poll, 0xb0);
_Static_assert(sizeof(struct ea_params) == 0x7b4, "the EA library's parameter block");

struct movie_ea {
    char name[0x104];        // 0x0: the movie's section of the movie list (its file name, upper-cased)
    int32_t flags;           // 0x104: the caller's flags
    void *dd;                // 0x108: the DirectDraw object (released at once; the pointer stays)
    void *dd2;               // 0x10c: its second interface, while the player has the screen
    void *primary;           // 0x110: the primary surface's second interface
    void *back;              // 0x114: the back buffer's
    void *clipper;           // 0x118
    int32_t f11c, f120;      // 0x11c: cleared by the release
    void *handle;            // 0x124: the EA library's movie
    struct ea_params params; // 0x128
    struct game_buffer buf;  // 0x8dc: the closing text is typed into the primary surface through it
    int32_t delay;           // 0xe64: the milliseconds after each letter of the text
};
GAME_AT(struct movie_ea, flags, 0x104);
GAME_AT(struct movie_ea, dd2, 0x10c);
GAME_AT(struct movie_ea, handle, 0x124);
GAME_AT(struct movie_ea, params, 0x128);
GAME_AT(struct movie_ea, buf, 0x8dc);
GAME_AT(struct movie_ea, delay, 0xe64);
_Static_assert(sizeof(struct movie_ea) == 0xe68, "layout of the game's EA movie player");

// The MCI movie device (0x47c bytes).
struct movie_mci {
    uint32_t flags;          // 0x0: bit 0 playing
    uint16_t id;             // 0x4: the MCI device, 0 when none
    uint16_t pad6;
    void *hwnd;              // 0x8: the movie's window
    void *hpal;              // 0xc: the movie's palette
    uint8_t palette[0x454];  // 0x10: a Palette made from it
    void *old_proc;          // 0x464: the movie window's procedure before it was subclassed
    void *parent;            // 0x468: the Win it plays in
    int32_t x, y;            // 0x46c
    int32_t width, height;   // 0x474: the window's size
};
GAME_AT(struct movie_mci, old_proc, 0x464);
GAME_AT(struct movie_mci, width, 0x474);
_Static_assert(sizeof(struct movie_mci) == 0x47c, "layout of the game's MCI movie device");

// The MCI player's window: a GraphicWin with the device after it.
struct movie_mciwin {
    struct game_win win;     // 0x0
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    struct movie_mci mci;    // 0xa14
};
GAME_AT(struct movie_mciwin, buf, 0x444);
GAME_AT(struct movie_mciwin, mci, 0xa14);
_Static_assert(sizeof(struct movie_mciwin) == 0xe90, "layout of the game's MCI movie window");

// MCI's parameter blocks.
struct mci_window_parms { uint32_t callback; void *hwnd; uint32_t show; const char *text; };
struct mci_generic_parms { uint32_t callback; };
struct mci_play_parms { uint32_t callback, from, to; };
struct mci_status_parms { uint32_t callback, ret, item, track; };
struct mci_open_parms { uint32_t callback; uint32_t id; const char *type, *element, *alias; uint32_t style; void *parent; };
struct mci_rect_parms { uint32_t callback; int32_t rect[4]; };

enum { MCI_OPEN = 0x803, MCI_CLOSE = 0x804, MCI_PLAY = 0x806, MCI_STOP = 0x808, MCI_STATUS = 0x814, MCI_WINDOW = 0x841,
       MCI_PUT = 0x842, MCI_WHERE = 0x843 };

// ---- The MCI device (written, not hooked: see the header) ----------------------------------------------------

static void *UI_THIS mci_ctor(struct movie_mci *m) {
    palette_ctor(m->palette);
    m->id = 0;
    m->hwnd = NULL, m->hpal = NULL, m->parent = NULL;
    return m;
}

// Hides the movie's window, stops and closes the device if it is open; then forgets it all and resumes the mixer.
static void UI_THIS mci_close(struct movie_mci *m) {
    if (m->id) {
        struct mci_window_parms w;
        struct mci_generic_parms g;
        w.show = 0;
        mciSendCommand_(m->id, MCI_WINDOW, 0x40000, &w);
        mciSendCommand_(m->id, MCI_STOP, 0, &g);
        mciSendCommand_(m->id, MCI_CLOSE, 0, &w);
        m->id = 0;
        *word(MCI_CURRENT) = 0;
        m->flags &= ~1u;
    }
    m->id = 0;
    m->hwnd = NULL, m->hpal = NULL, m->parent = NULL;
    mixer_restore(game_at(MIXER));
}

// The window procedure the movie's window is given: keys and clicks go to the game's window's default handling, the
// device's notification clears the playing bit, and the rest goes to the window's own procedure.
static long STD mci_wndproc(void *hwnd, unsigned msg, uint32_t wp, long lp) {
    if (msg == 0x100) {
        DefWindowProc_(*(void **)game_at(MCI_HWND), 0x100, wp, lp);
        return 0;
    }
    if (msg == 0x201) {
        DefWindowProc_(*(void **)game_at(MCI_HWND), 0x201, wp, lp);
        return 0;
    }
    struct movie_mci *cur = *(struct movie_mci **)game_at(MCI_CURRENT);
    if (msg == 0x3b9 && cur) cur->flags &= ~1u;  // MM_MCINOTIFY
    cur = *(struct movie_mci **)game_at(MCI_CURRENT);
    if (cur) return CallWindowProc_(cur->old_proc, hwnd, msg, wp, lp);
    return DefWindowProc_(hwnd, msg, wp, lp);
}

// Opens `path` as "avivideo" in a child window of the game's window at (x, y) of the Win `parent`, takes the movie's
// palette and doubles its size. 0 when it opened, 1 when the mixer or MCI refused, 0x10 with no name or Win.
static int UI_THIS mci_open(struct movie_mci *m, const char *path, void *parent, int x, int y) {
    if (!path || !parent) return 0x10;
    m->parent = parent, m->y = y, m->x = x;
    if (mixer_8bit(game_at(MIXER))) return 1;
    struct mci_open_parms o;
    void *hwnd = *(void **)game_at(HWND);
    o.element = path;
    o.type = text(S_AVIVIDEO);
    o.style = 0x40000000;  // WS_CHILD
    o.parent = hwnd;
    *(void **)game_at(MCI_HWND) = hwnd;
    if (mciSendCommand_(0, MCI_OPEN, 0x32200, &o)) return 1;
    m->id = (uint16_t)o.id;
    struct mci_status_parms s;
    s.item = 0x4001;  // the window
    mciSendCommand_(m->id, MCI_STATUS, 0x100, &s);
    m->hwnd = (void *)(uintptr_t)s.ret;
    s.item = 0x4004;  // the palette
    mciSendCommand_(m->id, MCI_STATUS, 0x100, &s);
    m->hpal = (void *)(uintptr_t)s.ret;
    uint8_t entries[0x400];
    GetPaletteEntries_(m->hpal, 0, 0x100, entries);
    palette_init(m->palette);
    for (int i = 0; i < 0xec; i++) {  // entries 10 to 245, their colours only
        uint8_t *to = (uint8_t *)m + 0x38 + 4 * i;
        const uint8_t *from = entries + 0x28 + 4 * i;
        to[0] = from[0], to[1] = from[1], to[2] = from[2];
    }
    palette_update(m->palette);
    struct mci_rect_parms where, put;
    mciSendCommand_(m->id, MCI_WHERE, 0x20000, &where);
    int32_t width, height;
    movie_mci_geometry(where.rect, put.rect, &width, &height);
    mciSendCommand_(m->id, MCI_PUT, 0x50000, &put);
    m->old_proc = (void *)(uintptr_t)SetWindowLong_(m->hwnd, -4, (long)game_va(MCI_WNDPROC));
    m->width = width, m->height = height;
    MoveWindow_(m->hwnd, x, y, width, height, 0);
    return 0;
}

// Shows the movie's window and plays it with notification. 0 when it plays, else 1.
static int UI_THIS mci_play(struct movie_mci *m) {
    *(struct movie_mci **)game_at(MCI_CURRENT) = m;
    palette_set(m->palette);
    struct mci_window_parms w;
    w.show = 5;
    if (mciSendCommand_(m->id, MCI_WINDOW, 0x40000, &w)) return 1;
    struct mci_play_parms p;
    p.to = 0, p.from = 0;
    p.callback = (uint16_t)(uintptr_t)m->hwnd;
    if (mciSendCommand_(m->id, MCI_PLAY, 1, &p)) return 1;
    m->flags |= 1;
    return 0;
}

static void UI_THIS mci_stop(struct movie_mci *m) {
    if (!m->id) return;
    struct mci_window_parms w;
    struct mci_generic_parms g;
    w.show = 0;
    mciSendCommand_(m->id, MCI_WINDOW, 0x40000, &w);
    mciSendCommand_(m->id, MCI_STOP, 0, &g);
    mciSendCommand_(m->id, MCI_CLOSE, 0, &w);
    m->id = 0;
    *word(MCI_CURRENT) = 0;
    m->flags &= ~1u;
}

static int UI_THIS mci_playing(struct movie_mci *m) { return m->flags & 1; }

// The movie's position (status item 2). Nothing calls it.
static uint32_t UI_THIS mci_position(struct movie_mci *m) {
    struct mci_status_parms s;
    s.item = 2;
    mciSendCommand_(m->id, MCI_STATUS, 0x100, &s);
    return s.ret;
}

// Two mouse and key forwarders to the game's window's default handling, which nothing calls: a key down (only when
// `down` is set; the answer is 0 otherwise) and a left button down or double click, with the point packed as Windows does.
static long UI_CDECL mci_forward_key(int unused, uint32_t key, int down, int x, int y) {
    (void)unused;
    if (!down) return 0;
    return DefWindowProc_(*(void **)game_at(MCI_HWND), 0x100, key, (long)((uint32_t)(y & 0xffff) << 16 | (uint32_t)(x & 0xffff)));
}
static long UI_CDECL mci_forward_click(int unused, int dbl, int x, int y, uint32_t keys) {
    (void)unused;
    return DefWindowProc_(*(void **)game_at(MCI_HWND), dbl ? 0x203 : 0x201, keys,
                          (long)((uint32_t)(y & 0xffff) << 16 | (uint32_t)(x & 0xffff)));
}

// Copies the movie's window to its place in the game's window, when it plays in a Win. Nothing calls it.
static void UI_THIS mci_paint(struct movie_mci *m) {
    if (!m->parent) return;
    void *dc = GetDC_(m->hwnd);
    if (!dc) return;
    BitBlt_(win_get_dc_(), m->x, m->y, m->width, m->height, dc, 0, 0, 0xcc0020);
    win_release_dc_();
    ReleaseDC_(m->hwnd, dc);
}

// ---- The MCI window ------------------------------------------------------------------------------------------

// The device's destructor (0x4042c0): closed, and its Palette taken down.
static void UI_THIS mci_dtor(struct movie_mci *m) {
    mci_close(m);
    palette_dtor(m->palette);
}

// The window's destructor (0x404310), as amovie_project_2 inlines it too: the window's vtables, the device closed, the
// window closed, the device's destructor and the window's.
static void UI_THIS mciwin_dtor(struct movie_mciwin *w) {
    w->win.vtable = (void **)(uintptr_t)game_va(VT_MCIWIN);
    w->buf.vtable = (void **)(uintptr_t)game_va(VT_MCIWIN_BUF);
    mci_close(&w->mci);
    win_close(w);
    mci_dtor(&w->mci);
    win_dtor(w);
}

static void *UI_THIS mciwin_scalar_dtor(struct movie_mciwin *w, int flags) {
    mciwin_dtor(w);
    if (flags & 1) op_delete(w);
    return w;
}

// The modal loop's test (vtable slot): whether the movie still plays.
static int UI_THIS mciwin_playing(struct movie_mciwin *w) { return mci_playing(&w->mci) != 0; }

// Plays an .avi in a window over the whole screen (0x404070): the window made and shown, the device opened (again with
// k:\game\ in front when that fails: see the header), the movie window centred, the movie's palette set, played until the
// window's modal loop ends, the game's palette back, the windows hidden. 0, or what the open answered, or 0x10 with no name.
static int UI_THIS mciwin_play(struct movie_mciwin *w, const char *path) {
    if (!path) return 0x10;
    int h = *word(SCREEN_H), sw = *word(SCREEN_W);
    win_init(w, 0, 0, sw, h, 0, WIN_FLAGS, game_va(0x7ae820), 0, 0);
    win_set_flag(w, 0);
    UI_VCALL(void(UI_THIS *)(void *, int), w, 0x4, 0);
    do_all_non_input();
    int r = mci_open(&w->mci, path, w, 0, 0);
    if (r) {
        char local[0x104];
        local[0] = 0;
        char *sb = (char *)game_at(STRBUF);  // added to what the buffer holds, as the original does
        c_strcat(sb, text(S_KGAME_3));
        c_strcat(sb, path);
        r = mci_open(&w->mci, local, w, 0, 0);
        if (r) return r;
    }
    struct movie_mci *m = &w->mci;
    MoveWindow_(m->hwnd, (sw - m->width) / 2, (h - m->height) / 2, m->width, m->height, 0);
    palette_set(m->palette);
    mci_play(m);
    flush_input();
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), w, 0xe4, 0, 0, 0);
    mci_stop(m);
    palette_set(game_at(GAME_PALETTE));
    ShowWindow_(m->hwnd, 0);
    UI_VCALL(void(UI_THIS *)(void *), w, 0x8);
    do_all_non_input();
    return 0;
}

// ---- The EA player -------------------------------------------------------------------------------------------

// The release (0x4bf400): no player current; with the screen held, the display mode put back and the primary surface and
// second DirectDraw interface let go (and, with the preference DirectDraw, the game's own mode set again); the handles
// forgotten.
static void UI_THIS ea_release(struct movie_ea *e) {
    *word(CURRENT_EA) = 0;
    if (e->dd2) {
        UI_VCALL(long(STD *)(void *), e->dd2, 0x4c);  // RestoreDisplayMode
        UI_VCALL(long(STD *)(void *), e->primary, 0x8);
        e->primary = NULL;
        UI_VCALL(long(STD *)(void *), e->dd2, 0x8);
        e->dd2 = NULL;
        if (prefs_get(text(S_DIRECTDRAW), 1, 0)) {
            if (*word(SCREEN_W) >= 0x400) set_video_mode(0x400, 0x300, 8, 0);
            else set_video_mode(0x320, 0x258, 8, 0);
        }
    }
    e->dd = NULL, e->back = NULL, e->f11c = 0, e->f120 = 0, e->handle = NULL;
}

// The DirectDraw set-up (0x4bf4b0): the game's screen cleared, a full-screen mode of w x h (16, 24, 32 or 8 bits), a
// primary surface with a back buffer, their second interfaces, a clipper, both surfaces cleared. 0 when it has the screen;
// 1 when it had it already or DirectDraw refused, 0x12 when no mode or no clipper could be had.
static int UI_THIS ea_open_screen(struct movie_ea *e, int w, int h) {
    if (e->dd2) return 1;
    buffer_fill_all(game_at(MAIN_BUFFER), 0);
    win_flip(0);
    if (DirectDrawCreate_(NULL, &e->dd, NULL)) return 1;
    if (UI_VCALL(long(STD *)(void *, void *, uint32_t), e->dd, 0x50, *(void **)game_at(HWND), 0x11)) return 1;
    UI_VCALL(long(STD *)(void *, const void *, void **), e->dd, 0x0, game_at(IID_DD2), &e->dd2);
    UI_VCALL(long(STD *)(void *), e->dd, 0x8);
    static const int depths[] = {16, 24, 32, 8};
    int i = 0;
    while (i < 4 && UI_VCALL(long(STD *)(void *, int, int, int, int, int), e->dd2, 0x54, w, h, depths[i], 0, 0)) i++;
    if (i == 4) {
        ea_release(e);
        return 0x12;
    }
    uint32_t desc[0x6c / 4];
    c_memset(desc, 0, sizeof desc);
    desc[0] = 0x6c, desc[1] = 0x21;  // size; caps and back-buffer count
    desc[5] = 1;                     // one back buffer
    desc[0x68 / 4] = 0x218;          // primary, flipping, complex
    void *surf = NULL, *back = NULL;
    UI_VCALL(long(STD *)(void *, void *, void **, void *), e->dd2, 0x18, desc, &surf, NULL);
    uint32_t caps = 4;  // the back buffer
    if (UI_VCALL(long(STD *)(void *, uint32_t *, void **), surf, 0x30, &caps, &back)) {
        ea_release(e);
        return 1;
    }
    UI_VCALL(long(STD *)(void *, const void *, void **), surf, 0x0, game_at(IID_SURFACE2), &e->primary);
    UI_VCALL(long(STD *)(void *, const void *, void **), back, 0x0, game_at(IID_SURFACE2), &e->back);
    if (UI_VCALL(long(STD *)(void *, uint32_t, void **, void *), e->dd2, 0x10, 0, &e->clipper, NULL)) return 0x12;
    uint32_t fx[0x64 / 4] = {0};
    fx[0] = 0x64;
    fx[0x50 / 4] = 0;  // the fill colour
    UI_VCALL(long(STD *)(void *, void *, void *, void *, uint32_t, void *), e->primary, 0x14, NULL, NULL, NULL, 0x1000400, fx);
    UI_VCALL(long(STD *)(void *, void *, void *, void *, uint32_t, void *), e->back, 0x14, NULL, NULL, NULL, 0x1000400, fx);
    return 0;
}

// Whether a message stops the movie: Return, Escape or Space pressed, or either button.
static int stops(const msg_t *m) {
    if (m->message == 0x100) return m->wparam == 0xd || m->wparam == 0x1b || m->wparam == 0x20;
    return m->message == 0x201 || m->message == 0x204;
}

// The poll the EA library calls between frames (0x4bf390): takes one message, if any; 1 (and the movie marked stopped)
// when it stops the movie.
static int UI_CDECL ea_poll(void) {
    msg_t m;
    if (!PeekMessage_(&m, NULL, 0, 0, 0)) return 0;
    if (!GetMessage_(&m, NULL, 0, 0)) return 0;
    if (!stops(&m)) return 0;
    *word(EA_STOPPED) = 1;
    return 1;
}

// The Buffer's per-letter callback while the closing text is written (0x4bee60): writes `count` letters of `s` one at a
// time from x, waiting the player's delay after each, with the callback taken off meanwhile. Answers the x after the last.
static int UI_CDECL ea_letters(const char *s, int x, int y, int count) {
    struct movie_ea *e = *(struct movie_ea **)game_at(CURRENT_EA);
    if (!e) return 0;
    void **callback = (void **)((uint8_t *)&e->buf + 8);
    *callback = NULL;
    for (int i = 0; i < count; i++) {
        uint32_t t0 = timeGetTime_();
        x = buffer_write_raw(&e->buf, s + i, x, y, 1);
        while (timeGetTime_() - t0 < (uint32_t)e->delay) {
        }
    }
    *callback = (void *)(uintptr_t)game_va(EA_LETTER);
    return x;
}

// A movie's closing text (0x4bef00), from its section of the movie list (see the header).
static void UI_THIS ea_text(struct movie_ea *e) {
    uint8_t fonts[3][0x28];
    for (int i = 0; i < 3; i++) font_ctor(fonts[i]);
    uint8_t sl[0x40];
    memset(sl, 0, sizeof sl);
    uint32_t *head = game_at(SL_HEAD);
    *(uint32_t *)(sl + 4) = game_va(SL_VBPTR);
    *(uint32_t *)(sl + 0x28) = game_va(SL_VB_VTABLE);
    *(uint32_t *)(sl + 0x2c) = *head;
    *head = 0;
    strlist_ctor(sl, 0);
    const int32_t *vbtable = (const int32_t *)(uintptr_t)game_va(SL_VBPTR);
    uint32_t *part = (uint32_t *)(sl + 4 + vbtable[1]);
    *(uint32_t *)sl = game_va(SL_VTABLE);
    *part = game_va(SL_PART_VTABLE);
    if (text_open(text(S_MOVLIST_FILE), e->name)) {
        *(uint32_t *)sl = game_va(SL_VTABLE);
        *part = game_va(SL_PART_VTABLE);
        strlist_remove_all(sl);
        *(int32_t *)(sl + 0x14) = 0;
        strlist_close(sl + 0x1c);
    } else {
        char faces[3][0x80];
        int fg[3], shade[3], c3[3], c4[3];
        for (int i = 0; i < 3; i++) {
            faces[i][0] = 0;
            text_get();
            c_strcat(faces[i], text_item());
            int flags = text_item_number();
            int size = text_item_number();
            text_get();
            fg[i] = text_item_number() + 10;
            shade[i] = text_item_number() + 10;
            c3[i] = text_item_number();
            c4[i] = text_item_number();
            font_init(fonts[i], faces[i], size, flags);
        }
        text_get();
        int left = text_item_number();
        int top = text_item_number();
        int right = text_item_number() + left;
        int bottom = text_item_number() + top;
        text_get();
        e->delay = text_item_number();
        int hold = text_item_number();
        text_get();
        char *line = text_get();
        strlist_remove_all(sl);
        *(int32_t *)(sl + 0x14) = 0, *(int32_t *)(sl + 0x18) = 0;
        while (line && *line) {
            if (*line == '@') stringlist_load(sl, *(const char **)game_at(SCRIPT_FILE), line + 1, 0, 0);
            else stringlist_add(sl, line);
            line = text_get();
        }
        text_close();
        void *surfaces[2] = {e->primary, e->clipper};
        buffer_init(&e->buf, 640, 480, 4, surfaces);
        buffer_set_font(&e->buf, fonts[0], fonts[1], fonts[2], fonts[0]);
        buffer_color(0x5dacb0)(&e->buf, fg[0], shade[0], c3[0], c4[0]);
        buffer_color(0x5dace0)(&e->buf, fg[1], shade[1], c3[1], c4[1]);
        buffer_color(0x5dad10)(&e->buf, fg[2], shade[2], c3[2], c4[2]);
        buffer_color(0x5dad40)(&e->buf, fg[0], shade[0], c3[0], c4[0]);
        int width = right - left;
        int height = buffer_strings_height(&e->buf, sl, width, 0);
        void **callback = (void **)((uint8_t *)&e->buf + 8);
        *callback = (void *)(uintptr_t)game_va(EA_LETTER);
        buffer_write_strings(&e->buf, sl, left, movie_text_top(top, bottom, height), width, 0);
        *callback = NULL;
        uint32_t t0 = timeGetTime_();
        while (timeGetTime_() - t0 < (uint32_t)hold) {
        }
        *(uint32_t *)sl = game_va(SL_VTABLE);
        *part = game_va(SL_PART_VTABLE);
        strlist_remove_all(sl);
        *(int32_t *)(sl + 0x14) = 0;
        *(uint32_t *)sl = game_va(SL_BASE_VTABLE);
        *part = game_va(SL_BASE_PART);
        strlist_remove_all(sl);
        *(int32_t *)(sl + 0x14) = 0;
    }
    *(uint32_t *)(sl + 0x28) = game_va(SL_VB_VTABLE);
    *head = *(uint32_t *)(sl + 0x2c);
    for (int i = 2; i >= 0; i--) font_dtor(fonts[i]);
}

// Plays a .wve (0x4bea50; see the header). 0 when it played (or was stopped), 1 with no file or when DirectDraw refused.
static int UI_THIS ea_play(struct movie_ea *e, const char *path, int w, int h, uint32_t flags) {
    if (!path) return 1;
    ea_release(e);
    *(struct movie_ea **)game_at(CURRENT_EA) = e;
    movie_section(e->name, path);
    CharUpper_(e->name);
    e->flags = (int32_t)flags;
    if (!prefs_get(text(S_8BIT), 0, 0)) mixer_pause(game_at(MIXER));
    else mixer_8bit(game_at(MIXER));
    c_memset(&e->params, 0, sizeof e->params);
    if (ea_open_screen(e, w, h)) return 1;
    struct ea_params *p = &e->params;
    p->dd2 = e->dd2, p->dd = e->dd, p->primary = e->primary, p->back = e->back;
    p->mode = 5;
    p->poll = game_va(EA_POLL);
    p->sound = mixer_device(game_at(MIXER));
    p->f58 = 0;
    p->flags = movie_player_flags(p->flags, flags);
    if (ShowCursor_(0) >= 0)
        while (ShowCursor_(0) >= 0) {
        }
    *word(EA_STOPPED) = 0;
    e->handle = ea_open(path, *(void **)game_at(HWND), p);
    if (e->handle) {
        do {
            msg_t m;
            if (PeekMessage_(&m, NULL, 0, 0, 0)) {
                if (GetMessage_(&m, NULL, 0, 0)) {
                    if (stops(&m)) {
                        *word(EA_STOPPED) = 1;
                        ea_stop(e->handle);
                    }
                } else {
                    TranslateMessage_(&m);
                    DispatchMessage_(&m);
                }
            }
            Sleep_(30);
        } while (ea_step(e->handle));
    }
    if (!*word(EA_STOPPED)) ea_text(e);
    ea_release(e);
    do_all_non_input();
    win_update_screen(0, 0);
    win_flip(0);
    if (ShowCursor_(1) <= 0)
        while (ShowCursor_(1) <= 0) {
        }
    if (!prefs_get(text(S_8BIT_2), 0, 0)) mixer_unpause(game_at(MIXER));
    else mixer_restore(game_at(MIXER));
    return 0;
}

// ---- The front end -------------------------------------------------------------------------------------------

// The MCI window built as amovie_project_2 builds it (its constructor inlined), and taken down likewise.
static void mciwin_build(struct movie_mciwin *w) {
    win_ctor(w);
    mci_ctor(&w->mci);
    w->win.vtable = (void **)(uintptr_t)game_va(VT_MCIWIN);
    w->buf.vtable = (void **)(uintptr_t)game_va(VT_MCIWIN_BUF);
}

// Plays the movie of that name (amovie_project_2, 0x403be0; see the header).
static void UI_CDECL amovie_project_2(const char *name) {
    struct movie_ea ea;
    struct movie_mciwin mw;
    ea_ctor(&ea);
    mciwin_build(&mw);
    char base[0x104], path[0x104];
    base[0] = 0;
    c_strcat(base, text(S_MOVIES));
    c_strcat(base, name);
    path[0] = 0;
    c_strcat(path, base);
    c_strcat(path, text(S_WVE));
    char *found = filefind_get(path);
    if (found) {
        ea_play(&ea, found, 640, 480, 0xc);
    } else {
        found = NULL;
        if (prefs_get(text(S_FIRAXIS), 0, 0)) {
            path[0] = 0;
            c_strcat(path, text(S_KGAME));
            c_strcat(path, base);
            c_strcat(path, text(S_WVE_2));
            found = filefind_get(path);
        }
        if (found) {
            ea_play(&ea, found, 640, 480, 0xc);
        } else {
            path[0] = 0;
            c_strcat(path, base);
            c_strcat(path, text(S_AVI));
            found = filefind_get(path);
            if (!found && prefs_get(text(S_FIRAXIS_2), 0, 0)) {
                path[0] = 0;
                c_strcat(path, text(S_KGAME_2));
                c_strcat(path, base);
                c_strcat(path, text(S_AVI_2));
                found = filefind_get(path);
            }
            if (found) mciwin_play(&mw, found);
        }
    }
    mciwin_dtor(&mw);
    ea_release(&ea);
    buffer_dtor(&ea.buf);
}

// Plays a secret project's movie (amovie_project, 0x403ba0): its name is the project's line of the PROJECTS section of the
// movie list (the first line after the section's header for project 0). Nothing when the section can't be read.
static void UI_CDECL amovie_project(int project) {
    if (text_open(text(S_MOVLIST), text(S_PROJECTS))) return;
    text_get();
    for (int i = project; i > 0; i--) text_get();
    amovie_project_2(text_item());
}

// ---- The Jackal video player's step (written, not hooked: see the header) --------------------------------------

static void UI_CDECL do_video(void) {
    for (int i = 0; i < *word(STREAM_COUNT); i++) {
        uint8_t *s = *(uint8_t **)game_at(STREAMS + 4 * i);
        uint32_t flags = *(uint32_t *)(s + 0x4ac);
        if (!(flags & 0x8000)) continue;
        if (!(flags & 0x10)) {
            if (stream_play(s)) continue;
            jackal_log(text(0x69887c), text(0x698870), timeGetTime_(), 0, 0);
            if (!(s[0x4ac] & 0x10)) {
                stream_play(s);
                if (stream_decode(s, 0)) continue;
            }
        }
        jackal_log(text(0x6988a0), text(0x698894), timeGetTime_(), 0, 0);
        if (!(s[0x4ac] & 0x10) && stream_play(s))
            while (stream_decode(s, 0) && stream_play(s)) {
            }
        stream_read(s);
    }
}

// ---- Hooks ---------------------------------------------------------------------------------------------------

// Referenced so the compiler keeps the written-but-unhooked functions (see the header for why each is not hooked).
void *const movie_unhooked[] = {(void *)mci_wndproc, (void *)mci_open,          (void *)mci_play,
                                (void *)mci_stop,    (void *)mciwin_scalar_dtor, (void *)mciwin_playing,
                                (void *)ea_poll,     (void *)do_video};

// 0x5d44fc: the game's thunk for DirectDrawCreate, a jump through its import (0x669018), which the EA player's set-up
// calls (as does the Jackal video player, which nothing opens). Hooked by its bytes; movie.scene sees a plant in it.
// Its neighbour 0x5d4240, which sets the VGA palette through the DAC ports (out to 0x3c8/0x3c9, between cli and sti),
// has no caller and stays the original's: those instructions are privileged, so it faults in user mode.
static long STD ddraw_create_thunk(void *guid, void **out, void *outer) {
    return IMPORT(long(STD *)(void *, void **, void *), 0x669018)(guid, out, outer);
}

static const struct hook movie_hooks[] = {
    UI_HOOK(0x5d44fc, ddraw_create_thunk, 0xff, 0x25, 0x18, 0x90, 0x66, 0x00),                   // jmp [0x669018]
    UI_HOOK(0x403ba0, amovie_project, 0x55, 0x8b, 0xec, 0x68, 0x48, 0x27, 0x68, 0x00),           // push 0x682748
    UI_HOOK(0x403be0, amovie_project_2, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),   // mov eax, fs:0
    UI_HOOK(0x404070, mciwin_play, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x04, 0x01, 0x00, 0x00),        // sub esp, 0x104
    UI_HOOK(0x4bea50, ea_play, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c),                              // sub esp, 0x1c
    UI_HOOK(0x4bee60, ea_letters, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x8b, 0x1d, 0x54, 0xc2, 0x8c, 0x00),
    UI_HOOK(0x4bef00, ea_text, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x4b, 0x9d, 0x65, 0x00),
    UI_HOOK(0x4bf400, ea_release, 0x56, 0x57, 0x8b, 0xf1, 0x33, 0xff),                           // push esi; push edi; ...
    // The MCI device: checked by mci.scene (`host mci_life`, with MCI's calls answered by recorders).
    UI_HOOK(0x5ffd80, mci_ctor, 0x56, 0x8b, 0xf1, 0x8d, 0x4e, 0x10),                    // push esi; mov esi, ecx
    UI_HOOK(0x5ffdb0, mci_close, 0x83, 0xec, 0x18, 0x53, 0x56),                         // sub esp, 0x18
    UI_HOOK(0x5ffe40, mci_forward_key, 0x8b, 0x44, 0x24, 0x0c, 0x85, 0xc0),             // mov eax, [esp+0xc]
    UI_HOOK(0x5ffe80, mci_forward_click, 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c),
    UI_HOOK(0x5ffec0, mci_wndproc, 0x8b, 0x44, 0x24, 0x08, 0x3d, 0x00, 0x01, 0x00, 0x00),  // cmp eax, 0x100
    UI_HOOK(0x5fff90, mci_open, 0x81, 0xec, 0x64, 0x04, 0x00, 0x00),                    // sub esp, 0x464
    UI_HOOK(0x6001e0, mci_play, 0x83, 0xec, 0x1c, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x600270, mci_stop, 0x83, 0xec, 0x18, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x6002f0, mci_position, 0x83, 0xec, 0x18, 0x8d, 0x44, 0x24, 0x00),
    UI_HOOK(0x600320, mci_playing, 0x8b, 0x01, 0x83, 0xe0, 0x01),                       // mov eax, [ecx]; and eax, 1
    UI_HOOK(0x600330, mci_paint, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x86, 0x68, 0x04, 0x00, 0x00),
    UI_HOOK(0x4bf4b0, ea_open_screen, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xe0, 0x00, 0x00, 0x00),     // sub esp, 0xe0
};

struct hook_module movie_module = {"movie", movie_hooks, UI_HOOK_COUNT(movie_hooks), NULL, NULL, -1};
