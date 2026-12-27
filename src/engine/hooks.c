#include "hooks.h"
#include "journal.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "code.h"
#include "game.h"

enum hook_mode hooks_mode = HOOKS_OFF;
int hooks_nested;

// Each module defines its hooks and sweep.
extern struct hook_module sprite_module;
extern struct hook_module bufdraw_module;
extern struct hook_module texture_module;
extern struct hook_module bufobj_module;
extern struct hook_module bufimg_module;
extern struct hook_module font_module;
extern struct hook_module win_module;
extern struct hook_module screen_module;
extern struct hook_module button_module;
extern struct hook_module scroll_module;
extern struct hook_module menu_module;
extern struct hook_module alphamenu_module;
extern struct hook_module pickwin_module;
extern struct hook_module filebox_module;
extern struct hook_module artload_module;
extern struct hook_module transitions_module;
extern struct hook_module picktech_module;
extern struct hook_module selpart_module;
extern struct hook_module prodpicker_module;
extern struct hook_module infowin_module;
extern struct hook_module maininterface_module;
extern struct hook_module famewin_module;
extern struct hook_module ratingwin_module;
extern struct hook_module monuwin_module;
extern struct hook_module tutwin_module;
extern struct hook_module prefwin_module;
extern struct hook_module statuswin_module;
extern struct hook_module councwin_module;
extern struct hook_module diplopop_module;
extern struct hook_module diplowin_module;
extern struct hook_module socialwin_module;
extern struct hook_module newtechwin_module;
extern struct hook_module designwin_module;
extern struct hook_module reportwin_module;
extern struct hook_module reportif_module;
extern struct hook_module battlewin_module;
extern struct hook_module setupwin_module;
extern struct hook_module setupdlg_module;
extern struct hook_module messagewin_module;
extern struct hook_module planwin_module;
extern struct hook_module datalink_module;
extern struct hook_module help_module;
extern struct hook_module basewin_module;
extern struct hook_module mapwin_module;
extern struct hook_module console_module;
extern struct hook_module worldwin_module;
extern struct hook_module netmsg_module;
extern struct hook_module popup_module;
extern struct hook_module savedlg_module;
extern struct hook_module filewidget_module;
extern struct hook_module fileutil_module;
extern struct hook_module replay_module;
extern struct hook_module prefs_module;
extern struct hook_module frontend_module;
extern struct hook_module turnflow_module;
extern struct hook_module vecmath_module, model_module, caviar_module, eavideo_module, netwrap_module, arena_module;
extern struct hook_module dlgwidget_module;
extern struct hook_module colortables_module;
extern struct hook_module winplumb_module;
extern struct hook_module listui_module;
extern struct hook_module checksum_module;
extern struct hook_module menuevt_module;
extern struct hook_module tasks_module;
extern struct hook_module graphicwin_module;
extern struct hook_module eacontainer_module;
extern struct hook_module netsetup_module;
extern struct hook_module debugwin_module;
extern struct hook_module ddsetup_module;
extern struct hook_module jackdd_module;
extern struct hook_module netopen_module;
extern struct hook_module jacksess_module;
extern struct hook_module smallfn_module;
extern struct hook_module jackvideo_module;
extern struct hook_module jacklobby_module;
extern struct hook_module smallfn_mocks_module;
extern struct hook_module toolrec_module;
extern struct hook_module toolrec_mocks_module;
extern struct hook_module popups_module;
extern struct hook_module helpers_module, helpers_mocks_module;
extern struct hook_module netlife_module;
extern struct hook_module uncalled_module, uncalled_mocks_module;
extern struct hook_module uilife_module;
extern struct hook_module uirec_module;
extern struct hook_module logicrec_module;
extern struct hook_module dialog_logs_module;
extern struct hook_module soundeng_module;
extern struct hook_module flic_module, palette_life_module;
extern struct hook_module textfile_module;
extern struct hook_module basepop_module;
extern struct hook_module scened_module;
extern struct hook_module vehanim_module;
extern struct hook_module numdlg_module;
extern struct hook_module multiwin_module;
extern struct hook_module credits_module, interlude_module, commlink_module;
extern struct hook_module movie_module;
extern struct hook_module jackalnet_module;
extern struct hook_module netgame_module, netgame_mocks_module;
extern struct hook_module jacknet_lib_module, jacknet_lib_late_module, jacknet_lib_mocks_module;
extern struct hook_module zlib_module;
extern struct hook_module bufshape_module;
extern struct hook_module nethandler_module, nethandler_mocks_module, netconsole_module, nethandler_late_module;
extern struct hook_module netturn_module, netturn_mocks_module, netturn_late_module;
extern struct hook_module winmain_module;
extern struct hook_module dialog_module;
extern struct hook_module strings_module;
extern struct hook_module edit_module;
extern struct hook_module vehdraw_module;
extern struct hook_module phrase_module, monuments_module, turn_module;
extern struct hook_module statinit_module, statinit_mocks_module, eacodec_module;
extern struct hook_module uilife2_module, uilife2_spies_module, uilife2_early_module;
extern struct hook_module tech_module, map_module, mapgen_module, base_module, production_module, upkeep_module, social_module,
    faction_module, strategy_module, build_module, veh_module, spot_module, council_module, path_module, score_module, move_module, combat_module, events_module, ai_module, setup_module, newgame_module, probe_module, save_module, rules_module, diplomacy_module, palette_module, buffer_module, text_module, unittext_module, startup_module, relations_module, sound_module, quiet_module;
static struct hook_module *const modules[] = {&tech_module, &map_module, &mapgen_module, &base_module, &production_module,
                                              &upkeep_module, &social_module, &faction_module, &strategy_module, &build_module, &veh_module, &vehdraw_module, &spot_module, &council_module, &path_module, &score_module, &move_module, &combat_module, &events_module, &ai_module, &setup_module, &probe_module, &save_module, &rules_module, &diplomacy_module, &palette_module, &buffer_module, &text_module, &sprite_module, &texture_module, &bufobj_module, &bufimg_module, &bufdraw_module, &font_module, &win_module, &screen_module, &button_module, &scroll_module, &menu_module, &alphamenu_module, &pickwin_module, &filebox_module, &picktech_module, &selpart_module, &prodpicker_module, &infowin_module, &famewin_module, &dialog_module, &strings_module, &edit_module, &monuwin_module, &tutwin_module, &prefwin_module, &statuswin_module, &councwin_module, &diplopop_module, &socialwin_module, &ratingwin_module, &newtechwin_module, &designwin_module, &reportwin_module, &reportif_module, &battlewin_module, &setupwin_module, &messagewin_module, &planwin_module, &datalink_module, &help_module, &basewin_module, &mapwin_module, &console_module, &worldwin_module, &transitions_module, &phrase_module, &monuments_module, &turn_module, &diplowin_module, &maininterface_module, &setupdlg_module, &netmsg_module, &numdlg_module, &multiwin_module, &artload_module, &unittext_module, &startup_module, &relations_module, &credits_module, &interlude_module, &popup_module, &savedlg_module, &replay_module, &prefs_module, &scened_module, &frontend_module, &commlink_module, &vehanim_module, &turnflow_module, &vecmath_module, &model_module, &flic_module, &palette_life_module, &filewidget_module, &fileutil_module, &textfile_module, &basepop_module, &dlgwidget_module, &colortables_module, &caviar_module, &winplumb_module, &listui_module, &uilife2_early_module, &soundeng_module, &checksum_module, &eavideo_module, &dialog_logs_module, &tasks_module, &arena_module, &jacknet_lib_module, &netgame_module, &nethandler_module, &netwrap_module, &menuevt_module, &graphicwin_module, &movie_module, &jackalnet_module, &jacknet_lib_late_module, &eacontainer_module, &netsetup_module, &netturn_module, &statinit_module, &eacodec_module, &debugwin_module, &zlib_module, &uilife_module, &uilife2_module, &smallfn_module, &uilife2_spies_module, &uirec_module, &helpers_module, &netlife_module, &uncalled_module, &bufshape_module, &ddsetup_module, &netopen_module, &jackdd_module, &jacksess_module, &jackvideo_module, &winmain_module, &logicrec_module, &jacklobby_module, &toolrec_module, &popups_module, &sound_module, &newgame_module, &statinit_mocks_module, &netgame_mocks_module, &nethandler_mocks_module, &netturn_mocks_module, &jacknet_lib_mocks_module, &netconsole_module, &quiet_module, &nethandler_late_module, &netturn_late_module, &helpers_mocks_module, &uncalled_mocks_module, &smallfn_mocks_module, &toolrec_mocks_module};

#define N_MODULES (sizeof(modules) / sizeof(modules[0]))

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

enum hook_mode hooks_mode_from_env(void) {
    const char *v = getenv("CHIRON_REIMPL");
    if (!v || !*v || !strcasecmp(v, "on")) return HOOKS_ON;
    if (!strcasecmp(v, "off")) return HOOKS_OFF;
    if (!strcasecmp(v, "shadow")) return HOOKS_SHADOW;
    fprintf(stderr, "chiron: CHIRON_REIMPL=%s not understood; use on, off or shadow\n", v);
    return HOOKS_ON;
}

// The functions installed so far, by address, with the entry the game's calls now reach: a shadow-only hook (quiet.c's,
// listed last) on a function another module already replaced is put in front of that module's entry rather than over the
// original's code (see hooks_apply).
static struct {
    uint32_t addr;
    void *target;
} taken[8192];
static int n_taken;

static void *taken_target(uint32_t addr) {
    for (int i = 0; i < n_taken; i++)
        if (taken[i].addr == addr) return taken[i].target;
    return NULL;
}

static int install(struct pe_image *exe, const struct hook *h, enum hook_mode mode, int skip) {
    void *before = h->shadow_only ? taken_target(h->addr) : NULL;
    if (before) {
        // Chained: the quiet hook's "original" is the other module's entry, so a rebuilt screen's function that draws is
        // kept idle in a check by the same quiet hook that kept the original's idle, and CHIRON_SKIP of that module
        // gives the quiet hook the original's code back as before.
        *h->original = before;
        code_put_rel32(code_at(exe, h->addr), 0xe9, (uint32_t)(uintptr_t)h->shadow);
        // A later shadow-only hook on the same function goes in front of this one (quiet.c's holds in front of
        // sound.c's recorder, which is in front of the sound engine's own hooks).
        for (int i = 0; i < n_taken; i++)
            if (taken[i].addr == h->addr) taken[i].target = h->shadow;
        return 0;
    }
    if (h->prologue_len < 5 || !code_matches(exe, h->addr, h->prologue, h->prologue_len)) return -1;
    uint8_t *t = code_stub_alloc(h->prologue_len + 5 + 4);
    if (!t) return -1;
    memcpy(t, h->prologue, h->prologue_len);
    if (h->ends_in_call == HOOK_ENDS_IN_JCC8) {
        // A short conditional jump at the end, made a near one aimed at the same target in the original.
        int n = h->prologue_len - 2;
        uint32_t target = h->addr + h->prologue_len + (uint32_t)(int32_t)(int8_t)h->prologue[n + 1];
        t[n] = 0x0f;
        code_put_rel32(t + n + 1, (uint8_t)(0x80 | (h->prologue[n] & 0x0f)), (uint32_t)(uintptr_t)code_at(exe, target));
        code_put_rel32(t + n + 6, 0xe9, (uint32_t)(uintptr_t)code_at(exe, h->addr + h->prologue_len));
    } else if (h->ends_in_call) {
        const uint8_t *call = h->prologue + h->prologue_len - 5;
        int32_t rel;
        memcpy(&rel, call + 1, 4);
        uint32_t target = h->addr + h->prologue_len + (uint32_t)rel;
        // (a trailing jump, as a thunk ends, is re-aimed the same way: the jump back after it is then never reached)
        code_put_rel32(t + h->prologue_len - 5, call[0] == 0xe9 ? 0xe9 : 0xe8, (uint32_t)(uintptr_t)code_at(exe, target));
    }
    if (h->ends_in_call != HOOK_ENDS_IN_JCC8)
        code_put_rel32(t + h->prologue_len, 0xe9, (uint32_t)(uintptr_t)code_at(exe, h->addr + h->prologue_len));
    *h->original = t;
    if (skip) return 1;
    void *target = mode == HOOKS_SHADOW ? h->shadow : h->ours;
    code_put_rel32(code_at(exe, h->addr), 0xe9, (uint32_t)(uintptr_t)target);
    if (n_taken < (int)(sizeof(taken) / sizeof(taken[0]))) taken[n_taken].addr = h->addr, taken[n_taken++].target = target;
    return 0;
}

// Whether a comma-separated list holds a word.
static int listed(const char *list, const char *word) {
    size_t n = strlen(word);
    for (const char *p = list; (p = strstr(p, word)); p += n)
        if ((p == list || p[-1] == ',') && (p[n] == 0 || p[n] == ',')) return 1;
    return 0;
}

static void on_signal(int sig) {
    hooks_summary();
    signal(sig, SIG_DFL);
    raise(sig);
}

void hooks_apply(struct pe_image *exe, enum hook_mode mode) {
    hooks_mode = mode;
    if (mode == HOOKS_OFF) {
        game_bind(exe);  // only pointers, so scenes can read the original's state (scene.c)
        return;
    }
    // In shadow mode some Windows calls go through the journal (journal.c); its wrappers
    // must be in the import table before game_bind reads it.
    if (mode == HOOKS_SHADOW) journal_install(exe);
    game_bind(exe);
    // CHIRON_SKIP lists modules (by name) and functions (by name or
    // address) to leave with the original's code, for bisecting: a skipped
    // function's trampoline is still made, so Chiron's own calls to the
    // original keep working, but the game's calls aren't redirected.
    const char *skip = getenv("CHIRON_SKIP");
    int installed = 0, total = 0, skipped = 0;
    // Two passes: every module's real hooks first, then the shadow-only ones in module order. A shadow-only hook goes
    // in front of whatever real hook is at its address, but a real hook installed after a shadow-only one would find
    // the shadow-only hook's jump instead of the original's bytes and be skipped, so the real ones must all be in place
    // first, whatever the modules' order.
    for (int pass = 0; pass < 2; pass++)
    for (size_t m = 0; m < N_MODULES; m++)
        for (int i = 0; i < modules[m]->count; i++) {
            const struct hook *h = &modules[m]->hooks[i];
            if (!!h->shadow_only != pass) continue;
            if (h->shadow_only && mode != HOOKS_SHADOW) continue;
            if (!h->shadow_only) total++;
            char addr[16];
            snprintf(addr, sizeof(addr), "0x%x", h->addr);
            int off = !h->shadow_only && skip &&
                      (listed(skip, modules[m]->name) || (h->stats && listed(skip, h->stats->name)) || listed(skip, addr));
            int r = install(exe, h, mode, off);
            if (r == 0) installed += !h->shadow_only;
            else if (r > 0) skipped++;
            else fprintf(stderr, "chiron: %s (0x%x) not replaced: unexpected code\n", h->stats ? h->stats->name : "(late hook)", h->addr);
        }
    if (skipped) fprintf(stderr, "chiron: %d functions left with the original (CHIRON_SKIP)\n", skipped);
    fprintf(stderr, "chiron: %d of %d game functions reimplemented%s\n", installed, total,
            mode == HOOKS_SHADOW ? ", shadowing the originals" : "");
    if (mode == HOOKS_SHADOW) {
        atexit(hooks_summary);
        signal(SIGTERM, on_signal);
        signal(SIGINT, on_signal);
    }
}

void hooks_shadow_tick(struct hook_module *m) {
    if (hooks_nested || hooks_sweeping || *game_turn == m->last_turn) return;
    m->last_turn = *game_turn;
    m->sweeps++;
    double start = now_ms();
    const char *outer = hooks_sweep_module;
    hooks_sweep_module = m->name;
    m->sweep();
    hooks_sweep_module = outer;
    double ms = now_ms() - start;
    m->sweep_ms_total += ms;
    if (ms > m->sweep_ms_max) m->sweep_ms_max = ms;
    if (m->also) hooks_shadow_tick(m->also);
}

void hooks_mismatch(struct hook_stats *s, const char *fmt, ...) {
    if (++s->mismatches > 10) return;
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "chiron: shadow mismatch in %s", s->name);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

int hooks_sweeping;
const char *hooks_sweep_module;
void (*hooks_hold_time)(int hold);
void *(*hooks_dc_state)(void *hdc, int *size);
int (*hooks_dc_same)(void *a, void *b);
int (*hooks_font_same)(void *a, void *b);
unsigned (*hooks_timer_mark)(void);
void (*hooks_timers_kill_from)(unsigned mark);
void *(*hooks_window_pixels)(void *hwnd, int *size);

// Two save buffers per nesting level: the memory before the original ran,
// and after.
enum { WRITES_DEPTH = 8 };
static struct {
    uint8_t *buf[2];
    size_t cap;
    int ui_start, ui_mid;  // the held UI calls before the original ran, and after
} saves[WRITES_DEPTH];
static int writes_depth, checking_depth;

// Held UI calls. ui_n counts them all; only the first UI_MAX are kept.
enum { UI_MAX = 64 };
static struct hook_ui_call ui_log[UI_MAX];
static int ui_n;

void hooks_ui_hold(const struct hook_ui_call *c) {
    if (ui_n < UI_MAX) ui_log[ui_n] = *c;
    ui_n++;
}

void hooks_ui_text(struct hook_ui_call *c, int i, const char *s) {
    if (!s) return;
    c->has_text |= 1u << i;
    snprintf(c->text[i], sizeof(c->text[i]), "%s", s);
}

void hooks_ui_release(void) {
    if (writes_depth) return;
    // Calls made here may start checks of their own, which hold and
    // release theirs, so each release replays from a copy of its own.
    int n = ui_n < UI_MAX ? ui_n : UI_MAX;
    if (!n) {
        ui_n = 0;
        return;
    }
    struct hook_ui_call *pending = malloc((size_t)n * sizeof(*pending));
    if (!pending) abort();
    memcpy(pending, ui_log, (size_t)n * sizeof(*pending));
    ui_n = 0;
    for (int i = 0; i < n; i++) pending[i].replay(&pending[i]);
    free(pending);
}

static int ui_same(const struct hook_ui_call *a, const struct hook_ui_call *b) {
    if (a->name != b->name || memcmp(a->arg, b->arg, sizeof(a->arg)) || a->has_text != b->has_text) return 0;
    for (int i = 0; i < HOOK_UI_TEXTS; i++)
        if ((a->has_text >> i & 1) && strcmp(a->text[i], b->text[i])) return 0;
    return 1;
}

static const char *ui_text(const struct hook_ui_call *c) { return c->has_text & 1 ? c->text[0] : c->has_text & 2 ? c->text[1] : ""; }

// The held calls of the original, [start, mid), against ours, [mid, ui_n).
static const char *ui_compare(int start, int mid, char *diff, size_t size) {
    int want = mid - start, got = ui_n - mid;
    for (int i = 0; i < want && i < got; i++) {
        if (mid + i >= UI_MAX) break;
        const struct hook_ui_call *o = &ui_log[start + i], *c = &ui_log[mid + i];
        if (!ui_same(c, o)) {
            snprintf(diff, size, "call %d to the UI: %s \"%s\" (%d, %d), original %s \"%s\" (%d, %d)", i + 1, c->name,
                     ui_text(c), c->arg[0], c->arg[1], o->name, ui_text(o), o->arg[0], o->arg[1]);
            return diff;
        }
    }
    if (got != want) {
        snprintf(diff, size, "made %d calls to the UI, original %d", got, want);
        return diff;
    }
    return NULL;
}

void hooks_writes_add(struct hook_writes *w, void *p, size_t size) {
    if (w->n >= (int)(sizeof(w->span) / sizeof(w->span[0]))) abort();
    w->span[w->n].p = p;
    w->span[w->n].size = size;
    w->n++;
}

void hooks_writes_dc(struct hook_writes *w, void *hdc) {
    int size;
    void *p = hooks_dc_state ? hooks_dc_state(hdc, &size) : NULL;
    if (p) hooks_writes_add(w, p, size);
}

void hooks_writes_window(struct hook_writes *w, void *hwnd) {
    int size;
    void *p = hooks_window_pixels ? hooks_window_pixels(hwnd, &size) : NULL;
    if (p) hooks_writes_add(w, p, (size_t)size);
}

static size_t writes_total(const struct hook_writes *w) {
    size_t total = 0;
    for (int i = 0; i < w->n; i++) total += w->span[i].size;
    return total;
}

static void writes_copy(const struct hook_writes *w, uint8_t *buf, int save) {
    for (int i = 0; i < w->n; i++) {
        if (save) memcpy(buf, w->span[i].p, w->span[i].size);
        else memcpy(w->span[i].p, buf, w->span[i].size);
        buf += w->span[i].size;
    }
}

void hooks_writes_begin(struct hook_writes *w) {
    if (writes_depth >= WRITES_DEPTH) abort();
    if (!writes_depth && ui_n) hooks_ui_release();
    w->depth = writes_depth++;
    saves[w->depth].ui_start = ui_n;
    size_t total = writes_total(w);
    if (total > saves[w->depth].cap) {
        for (int i = 0; i < 2; i++) {
            free(saves[w->depth].buf[i]);
            saves[w->depth].buf[i] = malloc(total);
            if (!saves[w->depth].buf[i]) abort();
        }
        saves[w->depth].cap = total;
    }
    // The clock is held before the state is saved: a timer firing between
    // the two would set its flag after the save, in the original's run only.
    if (!w->protect_only) {
        if (!checking_depth++ && hooks_mode == HOOKS_SHADOW) journal_start();
        if (hooks_hold_time) hooks_hold_time(1);
    }
    writes_copy(w, saves[w->depth].buf[0], 1);
}

void hooks_writes_abandon(struct hook_writes *w) {
    writes_copy(w, saves[w->depth].buf[0], 0);
    ui_n = saves[w->depth].ui_start;
    writes_depth--;
    if (!w->protect_only) {
        if (!--checking_depth) journal_abandon();
        if (hooks_hold_time) hooks_hold_time(0);
    }
}

int hooks_checking(void) { return checking_depth > 0; }

// The bytes go below where fn's entry stack pointer will be (this one less
// the return address the call pushes), and nothing writes there until fn
// does.
_Static_assert(HOOK_STALE_SIZE == 0x100, "hooks_stale_call copies 0x40 words");
__asm__(".text\n"
        ".globl hooks_stale_call\n"
        "hooks_stale_call:\n"
        "    pushl %esi\n"
        "    pushl %edi\n"
        "    movl 12(%esp), %eax\n"  // fn
        "    movl 16(%esp), %esi\n"  // s
        "    leal -0x104(%esp), %edi\n"
        "    movl $0x40, %ecx\n"
        "    cld\n"
        "    rep movsl\n"
        "    call *%eax\n"
        "    popl %edi\n"
        "    popl %esi\n"
        "    ret\n");

void hooks_writes_game(struct hook_writes *w) {
    hooks_writes_add(w, game_data, game_data_size);
    if (*game_map)
        hooks_writes_add(w, *game_map, (size_t)*game_map_half_width * *game_map_height * sizeof(struct map_tile));
    if (*game_abstract_map) hooks_writes_add(w, *game_abstract_map, (size_t)*game_abstract_area);
    hooks_writes_add(w, game_rand_state(), sizeof(uint32_t));
}
int hooks_protecting(void) { return writes_depth > 0; }

void hooks_writes_middle(struct hook_writes *w) {
    saves[w->depth].ui_mid = ui_n;
    if (checking_depth == 1) journal_middle();
    writes_copy(w, saves[w->depth].buf[1], 1);
    writes_copy(w, saves[w->depth].buf[0], 0);
}

const char *hooks_writes_end(struct hook_writes *w, int got, int want) {
    static char diff[640];
    const char *result = NULL;
    const uint8_t *orig = saves[w->depth].buf[1];
    // CHIRON_SHADOW_DIFFS=1 lists every range that differs, not just the first.
    static int list = -1;
    if (list < 0) list = getenv("CHIRON_SHADOW_DIFFS") != NULL;
    for (int i = 0; i < w->n && (!result || list); i++) {
        const uint8_t *mem = w->span[i].p;
        size_t size = w->span[i].size;
        if (memcmp(mem, orig, size))
            for (size_t j = 0; j < size; j++)
                if (mem[j] != orig[j]) {
                    if (!result) {
                        snprintf(diff, sizeof(diff), "wrote 0x%02x at %p, original 0x%02x", mem[j], (void *)(mem + j),
                                 orig[j]);
                        result = diff;
                        if (!list) break;
                    }
                    size_t k = j;
                    while (k < size && mem[k] != orig[k]) k++;
                    fprintf(stderr, "chiron:   differs at %p, %zu bytes\n", (void *)(mem + j), k - j);
                    j = k;
                }
        orig += size;
    }
    if (!result && got != want) {
        snprintf(diff, sizeof(diff), "= %d, original %d", got, want);
        result = diff;
    }
    if (!result) result = ui_compare(saves[w->depth].ui_start, saves[w->depth].ui_mid, diff, sizeof(diff));
    if (checking_depth == 1) {
        const char *calls = journal_end();
        if (!result) result = calls;
    }
    // Keep the original's held calls, for an outer check or for release.
    ui_n = hooks_sweeping ? saves[w->depth].ui_start : saves[w->depth].ui_mid;
    writes_copy(w, saves[w->depth].buf[hooks_sweeping ? 0 : 1], 0);
    writes_depth--;
    checking_depth--;
    if (hooks_hold_time) hooks_hold_time(0);
    return result;
}

// The summary can be asked for by two threads at once, the signal handler
// and exit; one prints it, and the other waits for it, as either may end
// the process when it returns.
static int summary_state;  // 0 not started, 1 printing, 2 printed

void hooks_summary(void) {
    if (hooks_mode != HOOKS_SHADOW) return;
    int expected = 0;
    if (!__atomic_compare_exchange_n(&summary_state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        for (int i = 0; i < 500 && __atomic_load_n(&summary_state, __ATOMIC_ACQUIRE) != 2; i++) usleep(10000);
        return;
    }
    fprintf(stderr, "chiron: shadow summary (function, calls from the game, mismatches, sweeps)\n");
    if (writes_depth) fprintf(stderr, "  (%d saved states still open)\n", writes_depth);
    for (size_t m = 0; m < N_MODULES; m++) {
        const struct hook_module *mod = modules[m];
        for (int i = 0; i < mod->count; i++) {
            const struct hook_stats *s = mod->hooks[i].stats;
            if (!s) continue;  // (a hook without stats has nothing to report)
            fprintf(stderr, "  %-16s %12llu %6llu %6u\n", s->name, s->calls, s->mismatches, mod->sweeps);
        }
        if (mod->sweeps)
            fprintf(stderr, "  (%s sweeps took %.1f ms on average, %.1f at most)\n", mod->name,
                    mod->sweep_ms_total / mod->sweeps, mod->sweep_ms_max);
    }
    __atomic_store_n(&summary_state, 2, __ATOMIC_RELEASE);
}
