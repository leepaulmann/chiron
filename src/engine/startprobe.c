// The start-up probe: a record of what the game's WinMain (0x45f950) does, for scenes to compare between the original's code
// and Chiron's (src/ui/winmain.c). WinMain runs once, before any scene step, and what it writes is overwritten or unread by the
// first snap, so the host watches it as it runs. With CHIRON_START_PROBE set (tools/snapcheck.py passes a scene's
// `startprobe V` line), the host puts recorders, after hooks_apply and in every mode alike, at the entries of the functions
// WinMain calls: the preference reads and writes, the DirectX check, the Jackal start, the drawing set-up, the sound start and
// the start-up Font's init; and, before the imports are bound, in the import slots of GetSystemMetrics and GetAsyncKeyState.
// Each recorder puts the entry's first bytes back (the original's code, or the jump to Chiron's), calls it, writes its own
// jump again and logs the call (function, arguments, answer); calls made inside another recorded call are not logged. At
// run_game's entry (0x52aa30) the probe takes a snapshot of the words WinMain writes itself (the command line kept at
// 0x7d3970, 0x9a6488, 0x9469fc, the window procedure word 0x696ecc and the flags 0x6970dc), takes every recorder away and
// goes on into run_game; the two shutdowns after it (0x618d20, 0x62d500) are then logged to stderr only, at exit. The scene
// step `host start_probe 0` adds the log as the state region `start_probe`, and each logged call is also printed to stderr.
//
// V's bits force answers, the same in both modes, so that WinMain's other paths are taken:
//   0x2 the DirectDraw preference answers 1 (the Jackal start is then called without its display-mode bit 4, so that the
//       host's display is never switched; the log has the flags as WinMain gave them);
//   0x4 the video mode preference answers 800, 0x8 1280, 0x800 0 (the screen's width is then asked);
//   0x10 DirectSound3D answers 0, 0x20 DirectSound3D 1 and EAX 0, 0x40 both 1;
//   0x80 Shift is held (GetAsyncKeyState(VK_SHIFT) answers 0x8000);
//   0x100 the DirectX check, 0x200 the Jackal start, 0x400 the drawing set-up answer 1 (a failure: WinMain then answers 0 and
//       the program exits before any snap; compare the stderr lines and the exit status by hand).
#include "startprobe.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code.h"

void scene_live_state(const char *name, const void *p, size_t size);  // scene.c

enum {
    PREFS_GET_2 = 0x59db40, PREFS_PUT_2 = 0x59e530, DX_CHECK = 0x62d570, JACKAL_START = 0x62d3a0, DRAW_SETUP = 0x6185a0,
    SOUND_START = 0x4c5ce0, FONT_INIT_2 = 0x6190d0, RUN_GAME = 0x52aa30, FONT_SHUTDOWN = 0x618d20, WINDOW_SHUTDOWN = 0x62d500,
    IMP_GET_ASYNC_KEY_STATE = 0x669330, IMP_GET_SYSTEM_METRICS = 0x669334,
    S_VIDEO_MODE = 0x6853c0, S_DIRECTDRAW = 0x6853cc, S_DS3D = 0x6853f4, S_EAX = 0x685404,
};
enum { T_PREFS_GET, T_PREFS_PUT, T_DX, T_JACKAL, T_DRAW, T_SOUND, T_FONT, T_RUN_GAME, T_FONT_DOWN, T_WINDOW_DOWN, N_TARGETS };
static const uint32_t target_addr[N_TARGETS] = {PREFS_GET_2,  PREFS_PUT_2, DX_CHECK, JACKAL_START,  DRAW_SETUP,
                                                SOUND_START, FONT_INIT_2, RUN_GAME, FONT_SHUTDOWN, WINDOW_SHUTDOWN};

#define MAX_CALLS 32
// The state region: the calls in order, then the snapshot taken at run_game's entry.
static struct {
    uint32_t count;
    struct {
        uint32_t fn, args[7], answer;
    } call[MAX_CALLS];
    char command_line[0x100];
    uint32_t start_word, start_word_2, wndproc, win_flags, reached_run_game;
} probe;

static struct pe_image *image;
static unsigned variant;
static int phase;  // 1 from the install until run_game's entry
static int depth;  // recorded calls under way
static uint8_t saved[N_TARGETS][5];
static void *recorder[N_TARGETS];
static void *real_async_key_state, *real_system_metrics;

static void *at(uint32_t addr) { return code_at(image, addr); }
static void unpatch(int t) { memcpy(at(target_addr[t]), saved[t], 5); }
static void patch(int t) { code_put_rel32(at(target_addr[t]), 0xe9, (uint32_t)(uintptr_t)recorder[t]); }

static void log_call(uint32_t fn, int n, const uint32_t *args, uint32_t answer) {
    fprintf(stderr, "chiron: startprobe call 0x%x (", fn);
    for (int i = 0; i < n; i++) fprintf(stderr, "%s0x%x", i ? ", " : "", args[i]);
    fprintf(stderr, ") = 0x%x\n", answer);
    if (probe.count < MAX_CALLS) {
        probe.call[probe.count].fn = fn;
        memcpy(probe.call[probe.count].args, args, n * 4);
        probe.call[probe.count].answer = answer;
    }
    probe.count++;
}

// Around each recorded call: the entry's own bytes back for the call, the recorder's jump again after it.
#define BEGIN(t) unpatch(t), depth++
#define END(t) depth--, patch(t)

static int prefs_get_2_rec(char *key, int value, int flag) {
    BEGIN(T_PREFS_GET);
    int r = ((int (*)(char *, int, int))at(PREFS_GET_2))(key, value, flag);
    END(T_PREFS_GET);
    uint32_t k = (uint32_t)(uintptr_t)key - (uint32_t)(uintptr_t)at(0);
    if (depth) return r;
    if (k == S_DIRECTDRAW && (variant & 0x2)) r = 1;
    if (k == S_VIDEO_MODE && (variant & 0x4)) r = 800;
    if (k == S_VIDEO_MODE && (variant & 0x8)) r = 1280;
    if (k == S_VIDEO_MODE && (variant & 0x800)) r = 0;
    if (k == S_DS3D && (variant & 0x10)) r = 0;
    if (k == S_DS3D && (variant & 0x60)) r = 1;
    if (k == S_EAX && (variant & 0x20)) r = 0;
    if (k == S_EAX && (variant & 0x40)) r = 1;
    log_call(PREFS_GET_2, 3, (uint32_t[]){k, value, flag}, r);
    return r;
}

static void prefs_put_2_rec(char *key, int value, int flag) {
    BEGIN(T_PREFS_PUT);
    ((void (*)(char *, int, int))at(PREFS_PUT_2))(key, value, flag);
    END(T_PREFS_PUT);
    if (!depth) log_call(PREFS_PUT_2, 3, (uint32_t[]){(uint32_t)(uintptr_t)key - (uint32_t)(uintptr_t)at(0), value, flag}, 0);
}

static int dx_check_rec(const char *version) {
    BEGIN(T_DX);
    int r = ((int (*)(const char *))at(DX_CHECK))(version);
    END(T_DX);
    if ((variant & 0x100) && !depth) r = 1;
    if (!depth) log_call(DX_CHECK, 1, (uint32_t[]){(uint32_t)(uintptr_t)version - (uint32_t)(uintptr_t)at(0)}, r);
    return r;
}

static int jackal_start_rec(void *a, void *b, void *c, uint32_t flags, int w, int h, int bpp) {
    BEGIN(T_JACKAL);
    int r = ((int (*)(void *, void *, void *, uint32_t, int, int, int))at(JACKAL_START))(a, b, c, flags & ~4u, w, h, bpp);
    END(T_JACKAL);
    if ((variant & 0x200) && !depth) r = 1;
    uint32_t base = (uint32_t)(uintptr_t)at(0);
    if (!depth)
        log_call(JACKAL_START, 7,
                 (uint32_t[]){(uint32_t)(uintptr_t)a - base, (uint32_t)(uintptr_t)b - base, (uint32_t)(uintptr_t)c - base, flags,
                              (uint32_t)w, (uint32_t)h, (uint32_t)bpp},
                 r);
    return r;
}

static int draw_setup_rec(void) {
    BEGIN(T_DRAW);
    int r = ((int (*)(void))at(DRAW_SETUP))();
    END(T_DRAW);
    if ((variant & 0x400) && !depth) r = 1;
    if (!depth) log_call(DRAW_SETUP, 0, NULL, r);
    return r;
}

static int sound_start_rec(int hwnd, int flags) {
    BEGIN(T_SOUND);
    int r = ((int (*)(int, int))at(SOUND_START))(hwnd, flags);
    END(T_SOUND);
    // The window handle is a host pointer, different in each run: logged as its difference from the main window's word.
    if (!depth) log_call(SOUND_START, 2, (uint32_t[]){(uint32_t)hwnd ^ *(uint32_t *)at(0x9b7b28), (uint32_t)flags}, 0);
    return r;
}

static int __attribute__((thiscall)) font_init_2_rec(void *font, const char *file, const char *face, int size, int flags) {
    BEGIN(T_FONT);
    int r = ((int(__attribute__((thiscall)) *)(void *, const char *, const char *, int, int))at(FONT_INIT_2))(font, file, face,
                                                                                                             size, flags);
    END(T_FONT);
    uint32_t base = (uint32_t)(uintptr_t)at(0);
    if (!depth)
        log_call(FONT_INIT_2, 5,
                 (uint32_t[]){(uint32_t)(uintptr_t)font - base, (uint32_t)(uintptr_t)file - base, (uint32_t)(uintptr_t)face - base,
                              (uint32_t)size, (uint32_t)flags},
                 (uint32_t)r);
    return r;
}

static int16_t __attribute__((stdcall)) async_key_state_rec(int key) {
    int16_t r = ((int16_t(__attribute__((stdcall)) *)(int))real_async_key_state)(key);
    if (phase && !depth) {
        if (key == 0x10 && (variant & 0x80)) r = (int16_t)0x8000;
        log_call(IMP_GET_ASYNC_KEY_STATE, 1, (uint32_t[]){(uint32_t)key}, (uint16_t)r);
    }
    return r;
}

static int __attribute__((stdcall)) system_metrics_rec(int index) {
    int r = ((int(__attribute__((stdcall)) *)(int))real_system_metrics)(index);
    if (phase && !depth) log_call(IMP_GET_SYSTEM_METRICS, 1, (uint32_t[]){(uint32_t)index}, (uint32_t)r);
    return r;
}

static void shutdown_rec(int t) {
    BEGIN(t);
    ((void (*)(void))at(target_addr[t]))();
    END(t);
    fprintf(stderr, "chiron: startprobe call 0x%x () at exit\n", target_addr[t]);
}
static void font_shutdown_rec(void) { shutdown_rec(T_FONT_DOWN); }
static void window_shutdown_rec(void) { shutdown_rec(T_WINDOW_DOWN); }

// run_game's entry: the snapshot, every recorder taken away (the two shutdowns' put in), then on into run_game itself.
void startprobe_at_run_game(void) {
    memcpy(probe.command_line, at(0x7d3970), sizeof probe.command_line);
    probe.start_word = *(uint32_t *)at(0x9a6488);
    probe.start_word_2 = *(uint32_t *)at(0x9469fc);
    probe.wndproc = *(uint32_t *)at(0x696ecc);
    probe.win_flags = *(uint32_t *)at(0x6970dc);
    probe.reached_run_game = 1;
    fprintf(stderr, "chiron: startprobe run_game: \"%.*s\" words 0x%x 0x%x 0x%x 0x%x\n", (int)sizeof probe.command_line,
            probe.command_line, probe.start_word, probe.start_word_2, probe.wndproc, probe.win_flags);
    phase = 0;
    for (int t = 0; t <= T_RUN_GAME; t++) unpatch(t);
    patch(T_FONT_DOWN);
    patch(T_WINDOW_DOWN);
}
void startprobe_run_game_entry(void);
uint32_t startprobe_run_game_addr;
__asm__(".text\n.globl startprobe_run_game_entry\nstartprobe_run_game_entry:\n"
        "  pushal\n  call startprobe_at_run_game\n  popal\n  jmp *startprobe_run_game_addr\n");

static unsigned probe_variant(void) {
    const char *v = getenv("CHIRON_START_PROBE");
    return v && *v ? (unsigned)strtoul(v, NULL, 0) | 1 : 0;
}

void startprobe_imports(struct pe_image *exe) {
    if (!(variant = probe_variant())) return;
    image = exe;
    phase = 1;
    real_async_key_state = *(void **)at(IMP_GET_ASYNC_KEY_STATE);
    real_system_metrics = *(void **)at(IMP_GET_SYSTEM_METRICS);
    *(void **)at(IMP_GET_ASYNC_KEY_STATE) = (void *)async_key_state_rec;
    *(void **)at(IMP_GET_SYSTEM_METRICS) = (void *)system_metrics_rec;
}

void startprobe_install(struct pe_image *exe) {
    if (!variant) return;
    void *recs[N_TARGETS] = {(void *)prefs_get_2_rec, (void *)prefs_put_2_rec, (void *)dx_check_rec,      (void *)jackal_start_rec,
                             (void *)draw_setup_rec,  (void *)sound_start_rec, (void *)font_init_2_rec,  (void *)startprobe_run_game_entry,
                             (void *)font_shutdown_rec, (void *)window_shutdown_rec};
    memcpy(recorder, recs, sizeof recs);
    startprobe_run_game_addr = (uint32_t)(uintptr_t)at(RUN_GAME);
    for (int t = 0; t < N_TARGETS; t++) memcpy(saved[t], at(target_addr[t]), 5);
    for (int t = 0; t <= T_RUN_GAME; t++) patch(t);
    fprintf(stderr, "chiron: startprobe 0x%x installed\n", variant);
}

int scene_start_probe(int a, int b, int c, int d) {
    scene_live_state("start_probe", &probe, sizeof probe);
    return 0;
}
