// What the script host (CHIRON_SCRIPT, user32_msg.c) does for scenes beyond
// clicks and keys: write the game's state at a "snap" step, and open screens
// by name with an "open" step. tools/snapcheck.py compares the results.
//
// State file. A snap step writes NAME.state next to the frame NAME.bmp, one
// line per region:
//     REGION ADDR SIZE RECSIZE TOTAL CHUNK0,CHUNK1,...
// ADDR (the game's own address), SIZE and RECSIZE (bytes in one record of a
// table, or the whole size for a block) are in hex; TOTAL is an FNV-1a hash
// of the whole region; the chunks are hashes of each 64 bytes, so a
// difference can be placed to a record and, within it, an offset. Regions:
// factions, faction_defs, bases, vehs, protos, map (the squares), globals (the
// data around the turn counter, with the ranges that vary with timing taken
// out, see globals_skip), and any a scene adds with "state NAME ADDR SIZE"
// (a screen object's fields, say). Tables are read through the pointers
// game.c binds, never copied.
#include <SDL.h>
#include <limits.h>
#include <sys/stat.h>
#include <dirent.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../loader/modules.h"
#include "game.h"
#include "code.h"
#include "hooks.h"
#include "screen.h"
#include "sound.h"
#include "strlist.h"

enum { CHUNK = 64, MAX_EXTRA = 64, PREF_BASE = 0x400000 };

static uint32_t fnv(const uint8_t *p, size_t n, uint32_t h) {
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

struct region {
    char name[32];
    uint32_t addr;
    size_t size;
};
static struct region extra[MAX_EXTRA];
static int nextra;
// What the last "open" call answered (-2 before any), written to every state file as the region open_result: a screen that
// answers a choice (the research picker) shows it there.
static int32_t open_result = -2;

// "state NAME ADDR SIZE": add a region to every later snap.
void scene_add_state(const char *name, uint32_t addr, uint32_t size) {
    for (int i = 0; i < nextra; i++)
        if (!strcmp(extra[i].name, name)) {
            extra[i].addr = addr, extra[i].size = size;
            return;
        }
    if (nextra == MAX_EXTRA) return;
    snprintf(extra[nextra].name, sizeof(extra[0].name), "%s", name);
    extra[nextra].addr = addr, extra[nextra].size = size;
    nextra++;
}

// Regions of an object that lives only while a screen runs (a window built on the stack, which no fixed address
// names): the screen registers the pieces it wants compared when it opens and clears them when it ends
// (scene_live_state(name, NULL, 0)). They are written with the others at every snap.
static struct {
    char name[32];
    const void *p;
    size_t size;
} live[MAX_EXTRA];

void scene_live_state(const char *name, const void *p, size_t size) {
    int slot = -1;
    for (int i = 0; i < MAX_EXTRA; i++) {
        if (!strcmp(live[i].name, name)) {
            slot = i;
            break;
        }
        if (slot < 0 && !live[i].name[0]) slot = i;
    }
    if (slot < 0) return;
    snprintf(live[slot].name, sizeof(live[slot].name), "%s", name);
    live[slot].p = p, live[slot].size = p ? size : 0;
}

static void write_region(FILE *f, const char *name, const uint8_t *p, uint32_t addr, size_t size, size_t rec) {
    fprintf(f, "%s %x %zx %zx %08x ", name, addr, size, rec, fnv(p, size, 2166136261u));
    for (size_t o = 0; o < size; o += CHUNK)
        fprintf(f, "%s%08x", o ? "," : "", fnv(p + o, size - o < CHUNK ? size - o : CHUNK, 2166136261u));
    fputc('\n', f);
}

// The block of game globals that settings and turn state live in (the turn,
// the unit and base counts, the human factions, the game's rules and
// options) is hashed from GLOBALS_START to GLOBALS_END. Parts of it change
// with wall-clock time or with what the player's screen is doing rather than
// with the game, and are zeroed in the copy that is hashed: see the list.
enum { GLOBALS_START = 0x9a6000, GLOBALS_END = 0x9a7000 };
static const struct {
    uint32_t from, to;
} globals_skip[] = {
    // Same value throughout a run but different in every run, with the same
    // save loaded (two Chiron runs, "on" and "on_b", differ in exactly these
    // 64-byte chunks at every snap and nowhere else): not game state.
    {0x9a6000, 0x9a6480},
    {0x9a6800, 0x9a68c0},
};

void scene_write_state(const char *frame_path) {
    char path[600];
    snprintf(path, sizeof(path), "%s", frame_path);
    char *dot = strrchr(path, '.');
    if (dot) *dot = 0;
    strcat(path, ".state");
    uint8_t *exe = modules_get_handle(NULL);
    FILE *f = exe && game_factions ? fopen(path, "w") : NULL;
    if (!f) return;
#define TABLE(name, ptr, count, type) \
    write_region(f, name, (const uint8_t *)(ptr), (uint32_t)((uint8_t *)(ptr) - exe) + PREF_BASE, (count) * sizeof(type), sizeof(type))
    TABLE("factions", game_factions, FACTION_COUNT, struct faction_data);
    TABLE("faction_defs", game_faction_defs, FACTION_COUNT, struct faction_def);
    TABLE("bases", game_bases, BASE_COUNT, struct base);
    TABLE("vehs", game_vehs, VEH_COUNT + 1, struct veh);
    TABLE("protos", game_protos, PROTO_COUNT, struct unit_proto);
    if (game_map && *game_map && *game_map_area > 0) TABLE("map", *game_map, (size_t)*game_map_area, struct map_tile);
#undef TABLE
    static uint8_t globals[GLOBALS_END - GLOBALS_START];
    memcpy(globals, game_at(GLOBALS_START), sizeof(globals));
    for (size_t i = 0; i < sizeof(globals_skip) / sizeof(globals_skip[0]); i++)
        if (globals_skip[i].to > globals_skip[i].from)
            memset(globals + globals_skip[i].from - GLOBALS_START, 0, globals_skip[i].to - globals_skip[i].from);
    write_region(f, "globals", globals, GLOBALS_START, sizeof(globals), sizeof(globals));
    write_region(f, "open_result", (const uint8_t *)&open_result, 0, sizeof(open_result), sizeof(open_result));
    for (int i = 0; i < nextra; i++)
        write_region(f, extra[i].name, game_at(extra[i].addr), extra[i].addr, extra[i].size, extra[i].size);
    for (int i = 0; i < MAX_EXTRA; i++)
        if (live[i].p) write_region(f, live[i].name, live[i].p, (uint32_t)(uintptr_t)live[i].p, live[i].size, live[i].size);
    fclose(f);
}

// ---- "open NAME": call a screen's entry point ------------------------------------
//
// Some screens no click reaches (the Hall of Fame after a game's end, say).
// The step only queues the call; the script host runs it from the game
// thread's message pump (scene_poll), where the game itself would make such
// a call, and never while shadow mode has state protected. A screen that
// loops until the player closes it keeps pumping messages, so later steps of
// the script go on running inside it. Add a screen as one line of the table:
// its name, the game's address of its entry point (cdecl), and the integer
// arguments to give it.
static int fill_protos(int faction, int b, int c, int d);
struct open_entry {
    const char *name;
    uint32_t addr;
    int args[4];
    uint32_t self;  // non-zero: a thiscall method of the object at this address (the integer arguments follow it)
    int repeat;     // how many times to call it (0 is once)
    uint32_t unsuspend;  // non-zero: the address of a word that is cleared during the calls and set to 1 again after them
    int discard;         // the function answers nothing (a void one): the answer is not kept
    int (*host)(int, int, int, int);  // a step of the host's own, run instead of calling the game
};
// A scene's own step: the techs 0 up to `count` given to a faction by setting their bits (no New Tech window), so that a base has more to
// build than a screenful. (Both modes do the same, and the faction's table is part of the state compared.)
static int give_techs(int faction, int count, int unused, int unused2) {
    (void)unused, (void)unused2;
    for (int t = 0; t < count && t < TECH_COUNT; t++) game_tech_achieved[t] |= (uint8_t)(1u << (faction & 7));
    return count;
}
// A scene's own step: the Social Engineering window's two bubble helpers (src/ui/socialwin.c), which take a text and a point of the
// screen: `which` 0 the window's own (bubble_me_elmo2), 1 the main screen's. The text is one of the game's own (the tutorial note's
// label).
static int social_bubble(int which, int x, int y, int unused) {
    (void)unused;
    typedef void(__attribute__((thiscall)) * bubble_call)(void *, const char *, int, int);
    ((bubble_call)game_at(which ? 0x4b1b70 : 0x4b1b30))(game_at(0x8a6270), game_at(0x6874bc), x, y);
    return which;
}
// MainInterface (src/ui/maininterface.c): a scene's own steps. iface_ticker puts one of the game's own texts (the tutorial note's
// label) in the message ticker, as `kind` (0x45c0b0), or for five seconds (`kind` -1, 0x45c0f0); iface_clock runs one of the two
// clocks' callback (0x45c200: `which` 0 the four-second one, 1 the alert's blink) on the window.
static int iface_ticker(int kind, int unused, int unused2, int unused3) {
    (void)unused, (void)unused2, (void)unused3;
    if (kind < 0)
        ((void(__attribute__((thiscall)) *)(void *, const char *, int, int, int, int))game_at(0x45c0f0))(game_at(0x7ae820), game_at(0x6874bc), 0, 0, 0, 0);
    else ((void(__attribute__((thiscall)) *)(void *, const char *, int))game_at(0x45c0b0))(game_at(0x7ae820), game_at(0x6874bc), kind);
    return kind;
}
static int iface_clock(int which, int unused, int unused2, int unused3) {
    (void)unused, (void)unused2, (void)unused3;
    ((void (*)(int, void *))game_at(0x45c200))(which, game_at(0x7ae820));
    return which;
}
// DesignWin control (group B): a scene's own step for the workshop's two help-bubble helpers (src/ui/designwin.c), which take a text and a
// point of the screen: `which` 0 the window's own (bubble_me_elmo2), 1 the main screen's (bubble_me_elmo2_2). The text is one of the
// game's own (the label of the name question).
static int design_bubble(int which, int x, int y, int unused) {
    (void)unused;
    typedef void(__attribute__((thiscall)) * bubble_call)(void *, const char *, int, int);
    ((bubble_call)game_at(which ? 0x4396b0 : 0x439670))(game_at(0x71f2b0), game_at(0x6838f4), x, y);
    return which;
}
// A scene's own step: the Monuments window's records (see monuwin.c). Faction 1's table (0x94ca08, 0x4f4 bytes a faction) gets
// the kinds of `used_mask` (bit k for kind k, 0 to 20) in use, in an order of dates that is not the order of the kinds; the kinds
// of `first_mask` are the first to have it (else the faction that had it before is 2 to 4, whose own record of that kind has a
// date too); `variant` bit 0 leaves the second number of every kind unset (-1), bit 1 the "what" of kind 2, bit 2 that of kinds
// 13 and 14; `shown` is the kind the window shows. (Both modes do the same, and the table is part of the state compared.)
static int give_monuments(int used_mask, int first_mask, int variant, int shown) {
    uint8_t *table = game_at(0x94ca08);
    for (int f = 1; f <= 7; f++)
        for (int k = 0; k < 21; k++) {
            int32_t *m = (int32_t *)(table + 0x4f4 * f + 0x38 * k);
            int own = f == 1;
            memset(m, 0, 0x38);
            m[0] = own ? 60 + 5 * ((k * 7) % 15) : 30 + 4 * f + k;  // when
            if (!own) continue;
            m[1] = (variant & 1) ? -1 : k + 1;  // extra
            m[2] = k == 1 ? 7 : k == 2 ? ((variant & 2) ? -1 : 4) : k == 5 ? 2 : k == 6 ? 3
                 : (k == 13 || k == 14) ? ((variant & 4) ? -1 : 2 + k % 3) : k >= 15 ? 2 + (k - 15) % 6 : 0;  // what
            m[3] = 2 + k % 3;                // other
            m[4] = (used_mask >> k) & 1;     // used
            m[5] = (first_mask >> k) & 1;    // first
        }
    *(int32_t *)(table + 0x4f4 + 0x498) = shown;
    memset(table + 0x4f4 + 0x4ac, 0, 0x48);
    strcpy((char *)table + 0x4f4 + 0x4ac, "Zetaport");
    strcpy((char *)table + 0x4f4 + 0x4c4, "Betatown");
    strcpy((char *)table + 0x4f4 + 0x4dc, "Gammaville");
    return used_mask;
}
// A scene's own step: a tutorial note (src/ui/tutwin.c) asked for the way the game asks for one, with tut_map. The note is about
// the square of the first unit; `kind` says what with (0 the square's terrain, 1 a unit and, `dx` and `dy` squares away, a second
// point, 2 a picture and no unit, 3 a base), `mode` how it is placed (0 to 6; see tutwin_place). The labels and the picture are the
// ones the game's own code uses for such notes. The call is modal: it returns when the note has been answered.
static int tut_note(int kind, int mode, int dx, int dy) {
    int x = game_vehs[0].x, y = game_vehs[0].y;
    switch (kind) {
    case 0: return game_tut_map(game_tut_win, game_at(0x68ed18), x, y, -1, NULL, mode, -1, -1);
    case 1: return game_tut_map(game_tut_win, game_at(0x68fd20), x, y, 0, NULL, mode, x + dx, y + dy);
    case 2: return game_tut_map(game_tut_win, game_at(0x687c5c), x, y, -1, game_sprite_farm, mode, -1, -1);
    case 3: return game_tut_map(game_tut_win, game_at(0x68fd20), x, y, -2, NULL, mode, -1, -1);
    case 4:  // the view first moved away from the square, which the note brings back (and a second square, in view only then)
        game_map_win_set_center(game_map_wins[0], x + 9, y + 5, 1);
        return game_tut_map(game_tut_win, game_at(0x68fd20), x, y, 0, NULL, mode, x + dx, y + dy);
    }
    return -1;
}
// The tutorial window's helpers that take a rectangle of one of the game's screens (src/ui/tutwin.c): `which` picks the screen
// (0 base, 1 interface, 2 social, 3 design) and `what` the function: 0 the rectangle's centre as a point on that screen (the *_rect
// function), 1 the same without the screen (the plain centre), 2 a note pointing at that centre (the do_* function; modal, and
// answers the note's own answer). The rectangle is made up. The answer is the point as x * 10000 + y for the first two.
static int tut_rect(int which, int what, int unused, int unused2) {
    static const uint32_t rect_fn[4] = {0x4bc5f0, 0x4bc5a0, 0x4bc640, 0x4bc690}, do_fn[4] = {0x4ba870, 0x4ba8f0, 0x4ba970, 0x4ba9f0};
    int32_t rect[4] = {13, 22, 97, 61}, x = -1, y = -1;
    typedef void(__attribute__((thiscall)) * rect_call)(void *, int32_t *, int32_t *, int32_t *);
    typedef int(__attribute__((thiscall)) * do_call)(void *, int32_t *, char *, int);
    if (what == 0) ((rect_call)game_at(rect_fn[which & 3]))(NULL, rect, &x, &y);
    else if (what == 1) ((rect_call)game_at(0x4ba830))(NULL, rect, &x, &y);
    else return ((do_call)game_at(do_fn[which & 3]))(game_tut_win, rect, game_at(0x68ed18), 0);
    return x * 10000 + y;
}
// The three functions that draw a note's picture (the terrain, a unit, a base), called the way the popup calls them: with the
// picture, the window to draw in, an id and a position. The popup's own Buffer is not copied to the screen until the popup redraws,
// so the window given here is a made-up one whose Buffer (0x444 in) is the main Buffer, which is then flipped to the screen, and the
// picture is seen. `which` is 0 terrain (of the first unit's square, which the note's fields hold while it is up, and are put there
// here), 1 unit, 2 base (id -2 is the first).
static int tut_draw(int which, int id, int x, int y) {
    static const uint32_t draw_fn[3] = {0x4bdf20, 0x4bdf70, 0x4bdfa0};
    typedef int(__attribute__((cdecl)) * draw_call)(void *, void *, int, int, int);
    *(int32_t *)game_at(0x8cc1e4) = game_vehs[0].x, *(int32_t *)game_at(0x8cc1e8) = game_vehs[0].y;
    int answer = ((draw_call)game_at(draw_fn[which % 3]))(NULL, (uint8_t *)game_at(0x8ea3a4) - 0x444, id, x, y);
    win_flip(NULL);
    return answer;
}
// A note at a point of the screen (tut_win, as the tour's helpers call it, with the map window and no picture): `mode` as for
// tut_note, `second` non-zero for a second arrow to the point (300, 200). Modal.
static int tut_at(int x, int y, int mode, int second) {
    typedef int(__attribute__((thiscall)) * win_call)(void *, void *, char *, int, int, void *, int, int, int);
    void *map = game_map_wins[0];
    return ((win_call)game_at(0x4bdfe0))(game_tut_win, (uint8_t *)map + ((int32_t *)*(void **)map)[1], game_at(0x68ed18), x, y, NULL, mode,
                                          second ? 300 : -1, second ? 200 : -1);
}
// TutWin_on_button_clicked(id), called by hand: the notes' own buttons answer 0 (Continue and Close) or -2 (End Tour) and never a
// positive id (only the tour's notes have such buttons), so the branches for them are reached this way, with the object's fields
// put where the branch wants them by pokes.
static int tut_click(int id, int unused, int unused2, int unused3) {
    typedef int(__attribute__((thiscall)) * click_call)(void *, int);
    return ((click_call)game_at(0x4bdcc0))(game_tut_win, id);
}
// TutWin_UNK3: the window the arrows lie over set to the map window (on) or to none.
static int tut_set_win(int on, int unused, int unused2, int unused3) {
    typedef void(__attribute__((thiscall)) * set_call)(void *, void *);
    void *map = game_map_wins[0];
    ((set_call)game_at(0x4bddd0))(game_tut_win, on ? (uint8_t *)map + ((int32_t *)*(void **)map)[1] : NULL);  // (its Win part)
    return on;
}
// The tutorial's tours (src/ui/tutwin.c), as a note that offers one starts them: the tour word (0x8cc228) set to `tour` and TutWin's
// tour called (0 the first turn's map tour, 1 the base screen's, 2 to 4 the map tour's squares, 3 with the terraformer's note when the
// selected unit is one, 5 social engineering, 6 drones, 7 the design workshop). Each note is modal; the call returns when the tour ends.
static int tut_tour(int tour, int unused, int unused2, int unused3) {
    (void)unused, (void)unused2, (void)unused3;
    *(int32_t *)game_at(0x8cc228) = tour;
    game_tutwin_tour(game_tut_win);
    return 0;
}
// A scene's own step: the votes the factions have in the Council (src/ui/councwin.c). The pop size of the first base of faction n
// (1 to 7) is the n-th digit of `digits` counted from the left, so that who may stand for governor (fewer than two others have more
// votes) and how many votes each leader shows can be chosen. (Both modes do the same; the bases are part of the state compared.)
static int give_votes(int digits, int unused, int unused2, int unused3) {
    (void)unused, (void)unused2, (void)unused3;
    int pop[8] = {0};
    for (int f = 7; f >= 1; f--) pop[f] = digits % 10, digits /= 10;
    for (int f = 1; f <= 7; f++)
        for (int b = 0; b < *game_base_count; b++)
            if (game_bases[b].faction == f) {
                game_bases[b].pop_size = (int8_t)pop[f];
                break;
            }
    return 0;
}
// A scene's own step: the tutorial's notes switched off (bit 0x20 of the preferences), so that none comes up over a window the scene
// has opened. (Both modes do the same; the word is part of the globals compared.)
static int tutorial_off(int unused, int unused2, int unused3, int unused4) {
    (void)unused, (void)unused2, (void)unused3, (void)unused4;
    *(uint32_t *)game_at(0x9a6490) &= ~0x20u;
    return 0;
}
// DesignWin drawing (group A): the model viewer's drawing of what the model builds made (construct_*, which only build) put into the
// window's Buffer at a point of the window (x, y), at the scale n (the viewer inside the object at 0x71f2b0, 0x1279c in; the Buffer 0x444 in).
static int dwa_model_draw(int x, int y, int n, int unused) {
    (void)unused;
    game_model_draw(game_at(0x71f2b0 + 0x1279c), game_at(0x71f2b0 + 0x444), x, y, n);
    return 0;
}
// end of DesignWin drawing (group A)
// MapWin's mouse handlers on the main map (src/ui/mapwin.c), called directly as the Console's virtual table never reaches
// some of them: the Console's map's Win part (0x9156b0 + 0x21a6c) is their `this`. A button of the window (on_button_clicked),
// a press on the frame's button `button` (on_nc_left_down; the strip is placed from the right edge of the Console's window, its
// Win base at 0x9156b0 + 0x23d94), and the frame's hit test (on_nc_hittest: on the strip, `where` 0, or on the caption, 1),
// whose answer is kept.
enum { MW_CONSOLE_WIN_PART = 0x93711c, MW_CONSOLE_WIN = 0x939444 };
static int mw_strip_left(void) {
    const uint8_t *win = game_at(MW_CONSOLE_WIN);
    return *(const int32_t *)(win + 0x154) - *(const int32_t *)(win + 0x14c) - 0x5b;
}
static int mw_button(int id, int unused, int unused2, int unused3) {
    (void)unused, (void)unused2, (void)unused3;
    ((void(__attribute__((thiscall)) *)(void *, int))game_at(0x46f8c0))(game_at(MW_CONSOLE_WIN_PART), id);
    return id;
}
static int mw_nc_down(int button, int unused, int unused2, int unused3) {
    (void)unused, (void)unused2, (void)unused3;
    int x = mw_strip_left() + 0x15 * (3 - button) + 5;
    ((void(__attribute__((thiscall)) *)(void *, int, int))game_at(0x46f700))(game_at(MW_CONSOLE_WIN_PART), x, 20);
    return x;
}
static int mw_nc_hit(int where, int unused, int unused2, int unused3) {
    (void)unused, (void)unused2, (void)unused3;
    int x = where ? 100 : mw_strip_left() + 10, y = where ? 5 : 20;
    return ((int(__attribute__((thiscall)) *)(void *, int, int))game_at(0x46f660))(game_at(MW_CONSOLE_WIN_PART), x, y);
}
// end of MapWin's mouse handlers
// The trade window (src/ui/diplowin.c, the object at 0x73acd8) drawn again by its vtable's redraw (slot 0xf8), as its handlers do.
static int diplo_redraw(int unused, int unused2, int unused3, int unused4) {
    (void)unused, (void)unused2, (void)unused3, (void)unused4;
    void *w = game_at(0x73acd8);
    ((void(__attribute__((thiscall)) *)(void *))((*(void ***)w)[0xf8 / 4]))(w);
    return 0;
}
static int net_lobby(int, int, int, int);
static const struct open_entry open_table[] = {
    {"mw_zoom_in", 0, {1}, 0, 0, 0, 0, mw_button},
    {"mw_zoom_out", 0, {2}, 0, 0, 0, 0, mw_button},
    {"mw_nc_zoom_in", 0, {1}, 0, 0, 0, 0, mw_nc_down},
    {"mw_nc_zoom_out", 0, {2}, 0, 0, 0, 0, mw_nc_down},
    {"mw_nc_hit_strip", 0, {0}, 0, 0, 0, 0, mw_nc_hit},
    {"mw_nc_hit_caption", 0, {1}, 0, 0, 0, 0, mw_nc_hit},
    {"status_redraw", 0x4b9ea0, {0}, 0x8c5568},  // StatusWin_redraw: the panel drawn again
    {"map_redraw", 0x46a550, {1}, 0x9156b0, 0, 0, 1},  // MapWin_draw_map(1) of the Console's map: the whole view drawn again and put on screen
    {"status_on_redraw", 0x4b8890, {0}, 0x8c5568},
    {"status_resize", 0x4b4990, {0}, 0x8c5568},  // StatusWin_UNK1: the fonts made again
    {"status_left", 0x4b89c0, {0}, 0x8c5568},  // the arrows
    {"status_right", 0x4b8bd0, {0}, 0x8c5568},
    {"status_activate", 0x4b8df0, {0}, 0x8c5568},
    {"status_reset", 0x4b8970, {0}, 0x8c5568},
    {"status_reset_active", 0x4b6530, {0}, 0x8c5568},
    {"status_title_0", 0x4b4a20, {0}, 0x8c5568},  // StatusWin_set_title(flags)
    {"status_title_1", 0x4b4a20, {1}, 0x8c5568},
    {"status_title_2", 0x4b4a20, {2}, 0x8c5568},
    {"status_title_4", 0x4b4a20, {4}, 0x8c5568},
    {"status_title_8", 0x4b4a20, {8}, 0x8c5568},
    {"status_title_10", 0x4b4a20, {0x10}, 0x8c5568},
    {"status_hide", 0x4b4cd0, {0}, 0x8c5568},  // StatusWin_UNK2 (hides the destination window)
    {"status_flag", 0x4b9e90, {0}, 0x8c5568},  // StatusWin_UNK4
    {"status_close", 0x4b9f80, {0}, 0x8c5568},
    {"status_active_v0", 0x4b4cf0, {0, -1, 0}, 0x8c5568},  // draw_active(unit 0, no base, no hit rectangle)
    {"status_active_v0r", 0x4b4cf0, {0, -1, 1}, 0x8c5568},
    {"status_active_b0", 0x4b4cf0, {-1, 0, 0}, 0x8c5568},
    {"status_active_b0r", 0x4b4cf0, {-1, 0, 1}, 0x8c5568},
    {"status_active_none", 0x4b4cf0, {-1, -1, 0}, 0x8c5568},
    {"status_dblclick", 0x4b8990, {190, 640}, 0x8c5568},
    {"tut_off", 0, {0}, .host = tutorial_off},
    // The Council's window (src/ui/councwin.c), opened the way the game opens it, with council(faction, proposal, candidate) for the
    // player (faction 1), and its methods called by hand (on the window at 0x6fec80, or on its interface part, 0xa14 into it).
    {"council_gov", 0x428350, {1, 0, 1, 0}, .discard = 1},  // the election of a governor, the player standing
    {"council_gov_2", 0x428350, {1, 0, 2, 0}, .discard = 1},
    {"council_p1", 0x428350, {1, 1, 2, 0}, .discard = 1},   // the Supreme Leader (the candidate named)
    {"council_p2", 0x428350, {1, 2, 0, 0}, .discard = 1},   // the proposals with a yea and a nay
    {"council_p3", 0x428350, {1, 3, 0, 0}, .discard = 1},
    {"council_p5", 0x428350, {1, 5, 0, 0}, .discard = 1},
    {"council_p8", 0x428350, {1, 8, 0, 0}, .discard = 1},
    {"council_call", 0x428350, {2, 2, 0, 0}, .discard = 1},  // faction 2 calls the Council (the popup that says so, then the window)
    // game_interlude(id, text, voice, unk) (0x5230e0), which shows a chapter of the story through the interlude player (src/ui/interlude.c)
    // when it is due: once a game for each id, ids below 0x20 for a faction that is not alien (the text INTERLUDE<id> of the script),
    // 0x20 and up for an alien one (INTERLUDE<id - 0x20> of INTERLUDEA). 21 is one of the two whose text stands lower.
    {"interlude_0", 0x5230e0, {0, 0, 0, 0}, .discard = 1},
    {"interlude_21", 0x5230e0, {21, 0, 0, 0}, .discard = 1},
    {"interlude_a1", 0x5230e0, {0x21, 0, 0, 0}, .discard = 1},
    // amovie_project(project) (0x403ba0, src/ui/movie.c): the secret project's movie, its name the project's line of the movie
    // list (12 the Supercollider, the shortest), played with the EA player and followed by its text.
    {"amovie_12", 0x403ba0, {12, 0, 0, 0}, .discard = 1},
    // help_topic(category, entry) (0x44cb60) and help_project(project) (0x44c9e0, src/ui/help.c): the Datalinks at a page.
    {"help_topic_10_3", 0x44cb60, {10, 3, 0, 0}, .discard = 1},
    {"help_project_5", 0x44c9e0, {5, 0, 0, 0}, .discard = 1},
    // The same with a notice first (the third argument: 1 INTERLUDE, 2 to 4 EPILOGUE to EPILOGUE3) and, for interlude_3t, faction
    // 2's leader's name (0x9475bc) as the text of variable 5 and the second base left out (the fourth argument).
    {"interlude_1n", 0x5230e0, {1, 0, 1, 0}, .discard = 1},
    {"interlude_2e", 0x5230e0, {2, 0, 2, 0}, .discard = 1},
    {"interlude_3t", 0x5230e0, {3, 0x9475bc, 4, 1}, .discard = 1},
    {"interlude_4", 0x5230e0, {4, 0, 0, 0}, .discard = 1},
    {"interlude_a2", 0x5230e0, {0x22, 0, 0, 0}, .discard = 1},
    {"interlude_a4", 0x5230e0, {0x24, 0, 0, 0}, .discard = 1},
    {"votes_all", 0, {1111111, 0, 0, 0}, .host = give_votes},     // everyone equal: all seven may stand
    {"votes_two", 0, {7654321, 0, 0, 0}, .host = give_votes},     // distinct: the two with the most may stand
    {"votes_three", 0, {7665432, 0, 0, 0}, .host = give_votes},   // a tie for second: three may stand
    {"votes_me_low", 0, {1765432, 0, 0, 0}, .host = give_votes},  // the player (faction 1) is not among the ones that may stand
    {"votes_four", 0, {7777321, 0, 0, 0}, .host = give_votes},    // four of equal strength
    {"votes_pivot", 0, {4552100, 0, 0, 0}, .host = give_votes},   // two others have more than the player: it may not stand, but its votes could decide between them
    {"cw_set_vote", 0x424720, {1, -1, 0, 0}, 0x6fec80},     // set_vote(1, -1): the player votes yea
    {"cw_set_vote_n", 0x424720, {1, -2, 0, 0}, 0x6fec80},
    {"cw_set_vote_a", 0x424720, {1, -3, 0, 0}, 0x6fec80},
    {"cw_set_vote_c", 0x424720, {1, 2, 0, 0}, 0x6fec80},    // the player votes for faction 2
    {"cw_set_vote_ai", 0x424720, {2, 3, 0, 0}, 0x6fec80},   // a vote by an AI faction
    {"cw_resolve_check", 0x424410, {0, 0, 0, 0}, 0x6fec80},  // make_resolution(0)
    {"cw_resolve", 0x424410, {1, 0, 0, 0}, 0x6fec80},        // make_resolution(1)
    {"cw_redraw", 0x426aa0, {0}, 0x6fec80},
    {"cw_draw_info", 0x426470, {0}, 0x6fec80},
    {"cw_draw_all", 0x425d90, {0}, 0x6fec80},
    {"cw_draw_1", 0x425db0, {1, 0, 0, 0}, 0x6fec80},
    {"cw_draw_2", 0x425db0, {2, 0, 0, 0}, 0x6fec80},
    {"cw_draw_3", 0x425db0, {3, 0, 0, 0}, 0x6fec80},
    {"cw_draw_0", 0x425db0, {0, 0, 0, 0}, 0x6fec80},
    {"cw_draw_7", 0x425db0, {7, 0, 0, 0}, 0x6fec80},
    {"cw_click_1", 0x424870, {1, 0, 0, 0}, 0x6fec80},  // the window's own button handler, called with the ids of the buttons
    {"cw_click_2", 0x424870, {2, 0, 0, 0}, 0x6fec80},
    {"cw_click_3", 0x424870, {3, 0, 0, 0}, 0x6fec80},
    {"cw_click_4", 0x424870, {4, 0, 0, 0}, 0x6fec80},
    {"cw_click_5", 0x424870, {5, 0, 0, 0}, 0x6fec80},
    {"cw_click_m2", 0x424870, {-2, 0, 0, 0}, 0x6fec80},
    {"cw_click_m1", 0x424870, {-1, 0, 0, 0}, 0x6fec80},
    {"cw_key_return", 0x425ba0, {0, 0xd, 0, 0}, 0x6fec80},
    {"cw_key_escape", 0x425ba0, {0, 0x1b, 0, 0}, 0x6fec80},
    {"cw_key_x", 0x425ba0, {0, 0x78, 0, 0}, 0x6fec80},
    {"cw_leave", 0x426ec0, {0, 0, 0, 0}, 0x6fec80},
    {"cw_group", 0x426eb0, {0, 0, 0, 0}, 0x6fec80},
    {"cw_passover", 0x426f80, {0, 0, 0, 0}, 0x6fec80},
    {"cw_text_draw", 0x426f90, {0, 0, 0, 0}, 0x6fec80},
    {"cw_arrived_1", 0x4271c0, {1, 0, 0, 0}, 0x6fec80},
    {"cw_arrived_2", 0x4271c0, {2, 0, 0, 0}, 0x6fec80},
    {"cw_is_visible", 0x427150, {0, 0, 0, 0}, 0x6fec80},
    {"cw_show", 0x427130, {0, 0, 0, 0}, 0x6fec80},
    {"cw_status_off", 0x426fa0, {0, 0, 0, 0}, 0x6ff694},  // the interface part's calls (the part is 0xa14 into the window)
    {"cw_status_on", 0x426fa0, {1, 0, 0, 0}, 0x6ff694},
    {"cw_iface_1", 0x4270f0, {1, 0, 0, 0}, 0x6ff694},  // the interface's forwarding of a button click, and its calls that do nothing
    {"cw_iface_2", 0x4270f0, {2, 0, 0, 0}, 0x6ff694},
    {"cw_iface_5", 0x4270f0, {5, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s0", 0x427060, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s1", 0x427070, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s2", 0x427080, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s3", 0x427090, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s4", 0x4270a0, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s5", 0x4270b0, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s6", 0x4270c0, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s7", 0x4270d0, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s8", 0x4270e0, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s9", 0x427110, {0, 0, 0, 0}, 0x6ff694},
    {"cw_iface_s10", 0x427120, {0, 0, 0, 0}, 0x6ff694},
    {"cw_close", 0x427160, {0}, 0x6fec80},
    {"splash_close", 0x589b20, {0}, .discard = 1},  // the title window taken down and input given to the Console (frontend.c)
    {"hall_of_fame", 0x44ae50, {0}},
    // The sound engine's version warning (0x4c9080, cdecl text, text2): its label is in no script file, so nothing shows.
    {"version_warning", 0x4c9080, {0x687b58, 0x687b3c, 0, 0}, .discard = 1},  // void hall_of_fame(int final): 0 only shows the list
    {"purge_rivals", 0x588f90, {0}, 0, 0, 0, 1},  // purge_rivals() (src/ui/setupdlg.c): config_game's last step, which no scene reaches with a turn 0 and a faction to purge (a scene pokes both)
    // Console_give_veh(veh): the one order whose key (Ctrl+Shift+U) the script host cannot send without the game
    // taking it for the quit question.
    {"console_give_veh", 0x4d26a0, {0}, 0x9156b0, 0, 0, 1},
    // Console_convoy(veh) for any unit a scene wants it on (the o key only reaches a supply unit), and
    // Console_oblit(veh): its popup is answered with a key, whose follow-up character ends the turn, so a scene
    // calls it where no later step needs the mouse.
    {"console_convoy", 0x4d8fa0, {0}, 0x9156b0, 0, 0, 1},
    {"console_oblit", 0x4d5d30, {0}, 0x9156b0, 0, 0, 1},
    // Console_go_to(veh, mode, now) for the modes no key reaches from a scene: a base's go-to (mode -1, base 0, from the
    // base screen in play) and the map's (mode -2, no unit).
    {"console_goto_base", 0x4d61a0, {0, -1, 0}, 0x9156b0, 0, 0, 1},
    // The Console's methods that no game code calls (console_unhooked.scene): the map cursor of a pick on and off, the
    // cursor moved to a square or a step, the group cleared, the preference pages opened.
    {"con_cursor_on", 0x510400, {4}, 0x9156b0},
    {"con_cursor_off", 0x510520, {0}, 0x9156b0},
    {"con_cursor_to", 0x510c90, {10, 10}, 0x9156b0},
    {"con_move_cursor", 0x5148b0, {2}, 0x9156b0},
    {"con_move_cursor_5", 0x5148b0, {5}, 0x9156b0},
    {"con_clear_group", 0x50f650, {0}, 0x9156b0},
    {"con_prefs_0", 0x514ef0, {0}, 0, 0, 0, 1},
    {"con_prefs_1", 0x514f00, {0}, 0, 0, 0, 1},
    {"con_prefs_3", 0x514f10, {0}, 0, 0, 0, 1},
    {"con_prefs_2", 0x514f20, {0}, 0, 0, 0, 1},
    {"con_prefs_4", 0x514f30, {0}, 0, 0, 0, 1},
    {"con_prefs_5", 0x514f40, {0}, 0, 0, 0, 1},
    {"console_goto_map", 0x4d61a0, {-1, -2, 0}, 0x9156b0, 0, 0, 1},
    // Console_disband_2(x, y): the same, at a square the scene names (out of unit mode the D key reaches it, but a
    // scene that has just answered another popup with a key finds the turn rolled and the key lost).
    {"console_disband_2", 0x4d2de0, {63, 29}, 0x9156b0, 0, 0, 1},
    {"info_tick", 0x459150, {10, 0, 0, 0}, 0x7ad2a0, 0, 0x7ad34c},  // InfoWin_timer_proc(10): one tick of the info panel's clock, made by hand (a scene stops the real clock with the panel's `suspended` word, which is lifted for the call)
    {"info_tick20", 0x459150, {10, 0, 0, 0}, 0x7ad2a0, 19, 0x7ad34c},  // twenty of them
    {"info_daemon", 0x459260, {10, 0, 0, 0}, 0, 9, 0x7ad34c, 1},  // InfoWin_timer_daemon(10), the clock's callback: ten ticks
    {"info_reset", 0x459280, {0}, 0x7ad2a0, 0, 0x7ad34c},  // InfoWin_reset: ticks once if the panel is held
    {"info_state_a", 0x458f10, {3, 1, 0, 0}, 0x7ad2a0},  // InfoWin_set_state(3, 1)
    {"info_state_b", 0x458f10, {5, 0, 0, 0}, 0x7ad2a0},  // InfoWin_set_state(5, 0)
    {"info_state_c", 0x458f10, {-1, 1, 0, 0}, 0x7ad2a0},  // InfoWin_set_state(-1, 1)
    {"info_state_0", 0x458f10, {0, 0, 0, 0}, 0x7ad2a0},  // InfoWin_set_state(0, 0): the shown box (`page`, 0x7ad320) drawn afresh in mode 0 with nothing typed yet (the redraw clears the scrolls set_state set)
    {"info_unk2", 0x4588b0, {0}, 0x7ad2a0},  // an InfoWin function nothing calls: the box redrawn from the start
    {"info_unk4", 0x458d60, {0}, 0, 0, 0, 1},  // another that nothing calls: registers the panel's strip
    {"tech_pick", 0x5beb70, {1, 1, -1, 0}},  // int tech_pick(faction, unk, other, label): the research picker for faction 1 (the player in the scenes' save); unk is set because the save plays blind research, which has no picker
    {"prefs_redraw_option", 0x491810, {0}, 0x8578d8},  // PrefWin_redraw_option: a function of the Preferences window nothing calls (the options' frame drawn)
    {"prefs_redraw_volume", 0x491860, {0}, 0x8578d8},  // and another (the sliders' frame, when the audio page is shown)
    {"prefs_key_up", 0x48fcd0, {0, 0x26}, 0x8578d8},  // PrefWin_on_key_click(0, VK_UP): the Preferences window's Up key (an arrow key of the host goes to the focused box, so the call is made here)
    {"prefs_key_down", 0x48fcd0, {0, 0x28}, 0x8578d8},  // and its Down key
    // The main screen's interface rebuilt as after a change of screen size (0x58f450 with 1: its windows closed, MapWin's
    // system shut down, the screen set up again and the desktop laid out anew, MapWin's system set up with its reset).
    {"interface_rebuild", 0x58f450, {1, 0}},
    // 0x470fa0(x, y): the first spare map window that is off opened on the square, framed, 400 pixels square (nothing in
    // the executable calls it; wintrack.scene drags its frame, the only framed window a scene can show)
    {"map_win_open", 0x470fa0, {20, 20}, 0, 0, 0, 1},
    // The plan window (src/ui/planwin.c): methods of the object at 0x834d70 (its GraphicWin base, which the redraw and show take, is at 0x856dc0)
    {"plan_init", 0x48bc60, {0}, 0x834d70, 0, 0, 1},
    {"plan_show", 0x5ed9d0, {0}, 0x856dc0, 0, 0, 1},
    {"plan_redraw", 0x48af30, {0}, 0x856dc0, 0, 0, 1},
    {"plan_clear", 0x48af20, {0}, 0x834d70, 0, 0, 1},
    {"plan_add2", 0x48ae90, {0, 0, 10}, 0x834d70, 0, 0, 1},
    {"plan_drawb", 0x48bab0, {0, 0, 12}, 0x834d70, 0, 0, 1},
    {"plan_blink", 0x48bc20, {0}, 0x834d70, 0, 0, 1},
    {"plan_close", 0x48bc50, {0}, 0x834d70, 0, 0, 1},
    {"plan_unk1", 0x48b3c0, {0}, 0x834d70, 0, 0, 1},
    {"plan_back", 0x48b3f0, {0}, 0x834d70, 0, 0, 1},
    // The comm window (src/ui/diplopop.c): DiploPop_start(faction) on the object at 0x733990, as diplomacy opens it when a faction
    // talks to the player (it is not modal: the window stays up, the main loop running, until stop takes it down, as diplomacy_ends
    // does), and its methods called by hand (on the window, or on its interface part, 0xa14 into it).
    {"diplo_pop_2", 0x43f2b0, {2}, 0x733990, 0, 0, 1},
    {"diplo_pop_3", 0x43f2b0, {3}, 0x733990, 0, 0, 1},
    {"diplo_pop_stop", 0x43f5c0, {0}, 0x733990, 0, 0, 1},
    {"diplo_pop_pair", 0x43fa90, {0}, 0x733990, 0, 0, 1},       // draw_pair, as diplomacy_caption calls it (into the interface's Buffer only)
    {"dp_iface_code1", 0x440620, {0, 0, 0x3e9}, 0x7343a4, 0, 0, 1},  // the interface's group call with a code other than the world's and the map's
    {"dp_iface_btn2", 0x440550, {2}, 0x7343a4, 0, 0, 1},  // the interface's button call: the map button
    {"social_open", 0x5b5620, {1}, 0, 0, 0, 1},  // social_select(1): the Social Engineering window (src/ui/socialwin.c), modal
    {"social_open_2", 0x5b5620, {2}, 0, 0, 0, 1},  // for faction 2: another faction's models and effects
    // The new-technology window (src/ui/newtechwin.c): exec(tech, flag) is modal, and the handlers are called by hand for what no click reaches
    {"newtech_open", 0x483f90, {0, 1}, 0x811e40, 0, 0, 1},  // tech 0, found by the faction itself (the heading follows the flag)
    {"newtech_open_b", 0x483f90, {0x58, 0}, 0x811e40, 0, 0, 1},  // tech 0x58, whose name line carries a number, found by another
    {"newtech_open_c", 0x483f90, {20, 1}, 0x811e40, 0, 0, 1},  // a tech of another category
    {"newtech_group_1", 0x483eb0, {0, 1}, 0x811e40},  // the lowest pane's list chosen by the group: the short help
    {"newtech_group_2", 0x483eb0, {0, 2}, 0x811e40},  // the long help
    {"newtech_group_0", 0x483eb0, {0, 0}, 0x811e40},  // an id it ignores
    {"newtech_click", 0x483e90, {5, 6}, 0x811e40},  // a click on the window (nothing)
    {"newtech_key", 0x483ea0, {0, 0xd}, 0x811e40},  // a key (nothing)
    {"newtech_redraw", 0x483950, {0}, 0x811e40},
    {"design_open", 0x583cb0, {1, -1, 0, 0}, 0, 0, 0, 1},  // design_new_veh(1, -1): the design workshop (src/ui/designwin.c) for faction 1, a new design (-1: the first one the faction has), modal; the way the base screen's Production list and the Console's designer open it (the menu's HQ, Design Workshop reaches it by design_workshop)
    {"design_open_2", 0x583cb0, {2, -1, 0, 0}, 0, 0, 0, 1},  // the same for faction 2: another faction's parts and prototypes
    {"design_stub", 0x4345c0, {0}, 0x71f2b0},  // UNK1: does nothing
    {"design_matches", 0x4345d0, {1}, 0x71f2b0},  // UNK2(1): whether the design is prototype 1's (answers nothing the script can see)
    {"design_remember", 0x434650, {0}, 0x71f2b0},  // UNK3: the design copied into the scratch prototype (faction 0's slot 63)
    {"design_show", 0x43d0c0, {0}, 0x71f2b0},  // show(0): the sub interface's mode is set while the window is not up
    {"design_hide", 0x43d0f0, {0}, 0x71f2b0},
    {"design_close", 0x43c1a0, {0}, 0x71f2b0},  // close: the design, the buttons, the fonts and the timer put back as init starts with them
    {"design_shutdown", 0x43e960, {0}, 0x71f2b0},  // shutdown (what tech_achieved calls): hides, stops the timer, clears the state word (while the window is not up it hides nothing)
    {"design_timer", 0x43c170, {0}, 0, 0, 0, 1},  // the timer's function by hand (the vehicle drawn and put to the screen)
    {"design_iface_ldown", 0x43d330, {0, 0}, 0x71fcc4},  // the sub interface (0xa14 in the object): its handlers that do nothing
    {"design_iface_rdown", 0x43d340, {0, 0}, 0x71fcc4},
    {"design_iface_selected", 0x43d400, {0, 0}, 0x71fcc4},
    {"design_iface_ldouble", 0x43d410, {0, 0}, 0x71fcc4},
    {"design_iface_rdouble", 0x43d420, {0, 0}, 0x71fcc4},
    {"design_iface_toggled", 0x43d470, {0, 0}, 0x71fcc4},
    {"design_iface_pressed", 0x43d450, {23}, 0x71fcc4},  // button_pressed(23): the stack's "previous" arrow (the host's clicks reach button_clicked, not this)
    {"design_iface_clicked", 0x43d430, {24}, 0x71fcc4},  // button_clicked(24): the "next" arrow
    {"design_iface_group", 0x43d480, {0, 0, 0}, 0x71fcc4},
    {"design_iface_leave", 0x43d3c0, {0, 0}, 0x71fcc4},  // the mouse left the main screen (the host sends no such event)
    // DesignWin drawing (group A): the drawing functions called by hand on the window (the object at 0x71f2b0), with a design poked in first
    {"dwa_redraw", 0x4379a0, {0}, 0x71f2b0, 0, 0, 1},  // on_redraw: the whole window drawn again (but not put to the screen)
    {"dwa_flush", 0x5d5a70, {0}, 0x71f2b0, 0, 0, 1},  // the window's redraw (GraphicWin_redraw: on_redraw, then the screen updated; on_redraw drops the abilities the parts forbid first)
    {"dwa_update", 0x5d56b0, {0}, 0x71f2b0, 0, 0, 1},  // GraphicWin_update_3: what the by-hand drawing wrote in the window's Buffer put to the screen
    {"dwa_info", 0x4346a0, {0}, 0x71f2b0, 0, 0, 1},  // draw_info (the numbers panel; it may move `proto` to a free slot)
    {"dwa_chassis", 0x434bc0, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_weapon", 0x434f40, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_armor", 0x435400, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_reactor", 0x435800, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_special_1", 0x435b30, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_special_2", 0x435de0, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_vehicle", 0x436090, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_stack", 0x43d510, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_flash", 0x43dd50, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_setup_empty", 0x43e490, {-1, 0}, 0x71f2b0, 0, 0, 1},  // setup_veh(-1, 0): the first unused slot of the faction's sorted list, an empty design
    {"dwa_setup_best", 0x43e490, {-1, 1}, 0x71f2b0, 0, 0, 1},  // setup_veh(-1, 1): the faction's best land chassis, weapon and armor, improved by consider_designs
    {"dwa_setup_basic", 0x43e490, {2, 0}, 0x71f2b0, 0, 0, 1},  // setup_veh(2, 0): a basic prototype
    {"dwa_setup_psi", 0x43e490, {0xf, 0}, 0x71f2b0, 0, 0, 1},  // setup_veh(15, 0): basic prototype 15 (never used: the first free slot is taken instead)
    {"dwa_setup_own", 0x43e490, {0x40, 0}, 0x71f2b0, 0, 0, 1},  // setup_veh(64, 0): faction 1's first slot
    {"dwa_setup_own2", 0x43e490, {0x41, 0}, 0x71f2b0, 0, 0, 1},  // setup_veh(65, 0): its second
    {"dwa_center_a", 0x43d490, {0x40, 1}, 0x71f2b0, 0, 0, 1},  // center_stack(64, 1): the stack moved to hold it, then drawn
    {"dwa_center_b", 0x43d490, {0x7f, 0}, 0x71f2b0, 0, 0, 1},  // center_stack(127, 0): a prototype that is not in the list
    {"dwa_center_c", 0x43d490, {0x41, 1}, 0x71f2b0, 0, 0, 1},  // center_stack(65, 1): the second own design (sorted after the empty slots when it is obsolete)
    {"dwa_center_d", 0x43d490, {1, 1}, 0x71f2b0, 0, 0, 1},  // center_stack(1, 1): a basic design (the end of the list when it is obsolete)
    {"dwa_stop_timer", 0x616730, {0}, 0x731a24, 0, 0, 1},  // Time_stop on the window's timer (the object's `timer`, 0x12774 in): the vehicle then turns only when the scene draws it
    {"dwa_model_draw", 0, {280, 150, 6, 0}, .host = dwa_model_draw},  // the model the viewer holds drawn into the window (put to the screen by dwa_update)
    {"dwa_construct_vehicle", 0x43bf50, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_construct_chassis", 0x43c070, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_construct_weapon", 0x43c0a0, {0}, 0x71f2b0, 0, 0, 1},
    {"dwa_construct_armor", 0x43c0f0, {1}, 0x71f2b0, 0, 0, 1},
    {"dwa_construct_armor_0", 0x43c0f0, {0}, 0x71f2b0, 0, 0, 1},  // the same with the flag 0 (what the vehicle build uses)
    {"dwa_construct_reactor", 0x43c130, {0}, 0x71f2b0, 0, 0, 1},
    // end of DesignWin drawing (group A)
    // DesignWin control (group B): the window opened for a basic prototype (the Scout Patrol: setup_veh's basic branch) and for one of faction 1's
    // own (slot 0), and without the modal loop (-2: the way the Console opens it for a tech's designs); the handlers no click reaches (the
    // mouse leaving the window, the bubble helpers, the dead select and delete functions), and the buttons' and keys' handlers by hand.
    {"design_open_basic", 0x583cb0, {1, 0, 0, 0}, 0, 0, 0, 1},
    {"design_open_own", 0x583cb0, {1, 64, 0, 0}, 0, 0, 0, 1},
    {"design_open_own_3", 0x583cb0, {1, 67, 0, 0}, 0, 0, 0, 1},
    {"design_open_noloop", 0x583cb0, {1, -2, 0, 0}, 0, 0, 0, 1},
    // design_workshop(1, flag) (0x583e30): the HQ's list of faction 1's designs (with flag 0, or with 1 when no slot is free for a
    // new design; with a free slot, flag 1 opens the workshop on it), modal. `fill_protos` first fills every free slot of faction 1's
    // with a design (copies of the basic designs 0 to 4 in turn, some built, some obsolete), so that the list has its full 64 rows.
    {"design_workshop", 0x583e30, {1, 0, 0, 0}, 0, 0, 0, 0},
    {"design_workshop_new", 0x583e30, {1, 1, 0, 0}, 0, 0, 0, 0},
    {"fill_protos", 0, {1, 0, 0, 0}, .host = fill_protos},
    {"design_mouse_leave", 0x437be0, {0, 0}, 0x71f2b0},
    {"design_mouse_move", 0x437ba0, {300, 300}, 0x71f2b0},
    {"design_bubble_win", 0, {0, 300, 300, 0}, .host = design_bubble},
    {"design_bubble_main", 0, {1, 150, 100, 0}, .host = design_bubble},  // (at a point outside the window, which covers the middle of the screen)
    {"design_select_special_1", 0x43be10, {0}, 0x71f2b0},
    {"design_select_special_2", 0x43be20, {0}, 0x71f2b0},
    {"design_delete_abil_1", 0x439eb0, {1}, 0x71f2b0},
    {"design_delete_abil_all", 0x439eb0, {0x1fffffff}, 0x71f2b0},
    {"design_check_abil", 0x439c00, {0}, 0x71f2b0},
    {"design_suggest_20000", 0x439d30, {0x20000}, 0x71f2b0},  // suggest_abil(0x20000): added when the preference is on, the tech is had and the parts allow it
    {"design_suggest_2", 0x439d30, {2}, 0x71f2b0},
    {"design_button_m2", 0x438460, {-2}, 0x71f2b0},  // on_button_clicked(-2): the window ended with no design (CANCEL has id 8)
    {"design_button_m1", 0x438460, {-1}, 0x71f2b0},  // and -1: DONE's twin
    {"design_button_0", 0x438460, {0}, 0x71f2b0},
    {"design_button_1", 0x438460, {1}, 0x71f2b0},
    {"design_button_2", 0x438460, {2}, 0x71f2b0},
    {"design_button_3", 0x438460, {3}, 0x71f2b0},
    {"design_button_5", 0x438460, {5}, 0x71f2b0},
    {"design_button_6", 0x438460, {6}, 0x71f2b0},
    {"design_button_7", 0x438460, {7}, 0x71f2b0},
    {"design_button_9", 0x438460, {9}, 0x71f2b0},
    {"design_button_50", 0x438460, {50}, 0x71f2b0},  // an id the table does not know: a role of -1
    {"design_key_m", 0x439a20, {'m', 0}, 0x71f2b0},  // on_key_click(char, key code): the letters that press buttons 6 and 7
    {"design_key_u", 0x439a20, {'U', 0}, 0x71f2b0},
    {"design_key_num9", 0x439a20, {0, 105}, 0x71f2b0},  // the keypad's keys
    {"design_key_num3", 0x439a20, {0, 99}, 0x71f2b0},
    {"design_key_num1", 0x439a20, {0, 97}, 0x71f2b0},
    {"design_key_num7", 0x439a20, {0, 103}, 0x71f2b0},
    {"design_key_num4", 0x439a20, {0, 100}, 0x71f2b0},
    {"design_key_num6", 0x439a20, {0, 102}, 0x71f2b0},
    {"give_techs_all", 0, {1, 99}, .host = give_techs},  // every tech for faction 1: every social model can be chosen
    {"social_build", 0x4b2740, {-1}, 0x8a6270},  // SocialWin_init(-1): made, not shown (as the tutorial's tour makes it)
    {"social_show", 0x4b2690, {0}, 0x8a6270},  // show: the sub interface's mode set while the window is not up
    {"social_hide", 0x4b26b0, {0}, 0x8a6270},
    {"social_close", 0x4b26d0, {0}, 0x8a6270},
    {"social_unk2", 0x4aef00, {0}, 0x8a6270},  // two functions that do nothing
    {"social_unk3", 0x4b1790, {0}, 0x8a6270},
    {"social_status_on", 0x4b2120, {1}, 0x8a6c84},  // the sub interface (0xa14 in the object): shown, and hidden
    {"social_status_off", 0x4b2120, {0}, 0x8a6c84},
    {"social_iface_ldown", 0x4b2400, {0, 0}, 0x8a6c84},  // its handlers that do nothing
    {"social_iface_rdown", 0x4b2410, {0, 0}, 0x8a6c84},
    {"social_iface_selected", 0x4b2440, {0, 0}, 0x8a6c84},
    {"social_iface_ldouble", 0x4b2450, {0, 0}, 0x8a6c84},
    {"social_iface_rdouble", 0x4b2460, {0, 0}, 0x8a6c84},
    {"social_iface_toggled", 0x4b2670, {0, 0}, 0x8a6c84},
    {"social_iface_group", 0x4b2680, {0, 0, 0}, 0x8a6c84},
    {"social_iface_left", 0x4b2210, {0, 0}, 0x8a6c84},
    {"social_iface_move", 0x4b2420, {0, 0}, 0x8a6c84},
    {"social_iface_leave", 0x4b2430, {0, 0}, 0x8a6c84},
    {"basewin_iface_leave", 0x41e3e0, {0, 0}, 0x6a803c, .discard = 1},  // BaseWin's sub interface: the mouse left the main screen (the host sends no such event)
    {"social_left_click", 0x4b1b20, {0, 0}, 0x8a6270},
    {"social_leave", 0x4b1fc0, {0, 0}, 0x8a6270},  // the mouse left the window (the host sends no such event when it goes out of the window)
    {"social_bubble_win", 0, {0, 300, 300, 0}, .host = social_bubble},  // the bubble helpers: a bubble at a point
    {"social_bubble_main", 0, {1, 400, 400, 0}, .host = social_bubble},
    {"social_immune_a", 0x4b0fa0, {3, 1, 0}, 0x8a6270},  // SocialWin_immune(category, model, effect)
    {"social_immune_b", 0x4b0fa0, {2, 1, 0}, 0x8a6270},
    {"social_immune_c", 0x4b0fa0, {3, 3, 0}, 0x8a6270},
    // MainInterface (maininterface.c): its methods on the window (0x7ae820) or on the main screen's sub interface (0x7af234)
    {"iface_redraw", 0x45bc50, {0}, 0x7ae820, 0, 0, 1},           // the window's redraw (the panel by its mode)
    {"iface_editor_draw", 0x45b550, {0}, 0x7ae820, 0, 0, 1},      // the scenario editor's box
    {"iface_redraw_complete", 0x45c3a0, {0}, 0x7ae820, 0, 0, 1},  // the end-turn button
    {"iface_set_date", 0x45be80, {0}, 0x7ae820, 0, 0, 1},         // the date box
    {"iface_restore_back", 0x45c290, {1}, 0x7ae820, 0, 0, 1},     // the panel's background
    // The bar's own key and mouse-move handlers (Menu_on_key_click 0x5fbf00, Menu_on_mouse_move 0x5fc680), which the
    // AlphaMenu inherits but the game never calls (keys go to the PullDown that is down): menu_keys.scene. The moves are
    // in the bar's own coordinates (title i at y 6 + 18i).
    {"menu_key_g", 0x5fbf00, {'g', 'G'}, 0x9380dc},
    {"menu_key_m", 0x5fbf00, {'M', 'M' | 0x40000}, 0x9380dc},
    {"menu_key_q", 0x5fbf00, {'q', 'Q'}, 0x9380dc},
    {"menu_key_right", 0x5fbf00, {0, 39}, 0x9380dc},
    {"menu_key_left", 0x5fbf00, {0, 37}, 0x9380dc},
    {"menu_key_pad4", 0x5fbf00, {0, 100}, 0x9380dc},
    {"menu_key_pad6", 0x5fbf00, {0, 102}, 0x9380dc},
    {"menu_key_esc", 0x5fbf00, {27, 27}, 0x9380dc},
    {"menu_key_alt", 0x5fbf00, {0, 0x12 | 0x40000}, 0x9380dc},
    {"menu_key_return", 0x5fbf00, {13, 13}, 0x9380dc},
    {"menu_move_2", 0x5fc680, {40, 47}, 0x9380dc, 0, 0, 1},
    {"menu_move_5", 0x5fc680, {40, 101}, 0x9380dc, 0, 0, 1},
    {"iface_btn_1003", 0x45d170, {1003}, 0x7af234, 0, 0, 1},      // the panel's button handler: the menu bar's popup
    {"iface_btn_1004", 0x45d170, {1004}, 0x7af234, 0, 0, 1},      // the multiplayer window
    {"iface_btn_1008", 0x45d170, {1008}, 0x7af234, 0, 0, 1},      // the status strip's unit down its stack
    {"iface_btn_1010", 0x45d170, {1010}, 0x7af234, 0, 0, 1},      // the stack's last unit to the top
    {"iface_group_size", 0x45ccb0, {3, 0, 1038, 0}, 0x7af234, 0, 0, 1},   // the group handler: the editor's brush size 2
    {"iface_group_brush", 0x45ccb0, {2, 0, 1013, 0}, 0x7af234, 0, 0, 1},  // an editor brush below 0x11
    {"iface_group_brush2", 0x45ccb0, {2, 0, 1020, 0}, 0x7af234, 0, 0, 1}, // and one counted over the editor's entries
    {"iface_group_world_on", 0x45ccb0, {1, 0, 1006, 0}, 0x7af234, 0, 0, 1},  // the world windows shown
    {"iface_group_world_off", 0x45ccb0, {1, 0, 1005, 0}, 0x7af234, 0, 0, 1}, // and hidden
    {"iface_leave", 0x45c9c0, {0, 0}, 0x7ae820, 0, 0, 1},         // the window's mouse-leave handler (the host sends no such event)
    {"iface_off", 0x45ca40, {0}, 0x7af234, 0, 0, 1},              // the main screen's sub interface goes behind
    {"iface_on", 0x45ca40, {1}, 0x7af234, 0, 0, 1},               // and comes back
    {"iface_ticker", 0, {0, 0, 0, 0}, .host = iface_ticker},      // a line in the ticker
    {"iface_ticker_1", 0, {1, 0, 0, 0}, .host = iface_ticker},
    {"iface_ticker_short", 0, {-1, 0, 0, 0}, .host = iface_ticker},
    {"iface_clock_0", 0, {0, 0, 0, 0}, .host = iface_clock},      // the clocks' callback
    {"iface_clock_1", 0, {1, 0, 0, 0}, .host = iface_clock},
    {"give_techs", 0, {1, 40}, .host = give_techs},  // the techs 0 to 39 for faction 1: more than a screenful to build
    {"give_techs_2", 0, {2, 20}, .host = give_techs},  // the techs 0 to 19 for faction 2 (an AI that then has techs to offer the player), and for faction 3
    {"give_techs_3", 0, {3, 20}, .host = give_techs},
    {"hall_of_fame_new", 0x44ae50, {1}},  // hall_of_fame(1): as at a game's end, the loaded game is added to the list, with a picture of the screen
    // The reports (src/ui/reportwin.c, reportif.c), opened with F2: methods no click reaches, called by hand on the two objects.
    {"report_done", 0x4a3930, {0}, 0x885f38, .discard = 1},             // ReportIf's done: the report closed (as Return does)
    // ReportWin's on_selected (slot 0xd4, 0x49d490), which the energy report's panel lists would call: a facility, a base,
    // and the window's own list's last row
    {"report_select_fac", 0x49d490, {3, 0}, 0x876478},
    {"report_select_base", 0x49d490, {0x400, 0}, 0x876478},
    {"report_select_last", 0x49d490, {0x5f5e0fe, 0}, 0x876478},
    {"debug_win_show", 0x5ed9d0, {0}, 0x9b22f0, 0, 0, 1},  // the network debug window shown, as typing "mdebug" does (debugwin.c)
    {"debug_win_hide", 0x5edcd0, {0}, 0x9b22f0, 0, 0, 1},  // and hidden
    {"win_flip_iface", 0x5d5890, {0}, 0x7ae820},  // GraphicWin_soft_update_2: the main interface's Buffer put on screen as it is
    {"report_scroll", 0x498110, {2, 0, 9, 3}, 0x876478, .discard = 1},  // ReportWin's set_scroll(pos, lo, hi, page)
    {"report_scrolled", 0x498180, {0, 1}, 0x876478, .discard = 1},      // ReportWin's on_scrolled(id, pos): the report redrawn
    {"report_scrolling", 0x498200, {0, 0}, 0x876478, .discard = 1},     // on_scrolling(id, pos)
    {"report_leave", 0x498100, {0, 0}, 0x876478, .discard = 1},         // on_mouse_leave (the host sends no mouse-leave event)
    // The ratings window (src/ui/ratingwin.c): the game's open function (0x496610, rating_open(level): a modal window whose list has
    // level+1 leaders, level clamped to -1..24), the one the retire code calls with a faction (0x496670), and the window's pages and
    // methods by hand.
    {"rating_open", 0x496610, {5}, .discard = 1},
    {"rating_open_many", 0x496610, {30}, .discard = 1},  // clamped to 24
    {"rating_open_none", 0x496610, {-9}, .discard = 1},  // clamped to -1: no leaders in the list
    {"rating_retire", 0x496670, {1}, .discard = 1},      // the level the faction's own rating gives
    {"rating_page_list", 0x496540, {-1, 0}, 0x872cb0},   // on_selected(page, 0)
    {"rating_page_0", 0x496540, {0, 0}, 0x872cb0},
    {"rating_page_1", 0x496540, {1, 0}, 0x872cb0},
    {"rating_page_2", 0x496540, {2, 0}, 0x872cb0},
    {"rating_page_3", 0x496540, {3, 0}, 0x872cb0},
    {"rating_page_8", 0x496540, {8, 0}, 0x872cb0},
    {"rating_button_other", 0x496560, {5}, 0x872cb0},    // on_button_clicked(id) with an id that is not the buttons'
    {"monument_list", 0x476a50, {0}, .discard = 1},  // monument(0): the Monuments window on its list (the records are given first)
    {"monument_zoom", 0x476a50, {1}, .discard = 1},  // monument(1): the same, at the monument last shown, zoomed
    {"mon_14a", 0, {0x3fff, 0x1555, 0, 0}, .host = give_monuments},  // kinds 0 to 13, the even ones the faction's first
    {"mon_14b", 0, {0x3fff, 0x2aaa, 0, 1}, .host = give_monuments},  // the same, the odd ones the first, kind 1 shown
    {"mon_14c", 0, {0x3fff, 0x1555, 7, 13}, .host = give_monuments},  // the first again, nothing set that may be -1, kind 13 shown
    {"mon_14d", 0, {0x7ffe, 0x2aaa, 7, 14}, .host = give_monuments},  // kinds 1 to 14, the odd ones first, nothing set that may be -1
    {"mon_14e", 0, {0x3fff, 0x1555, 1, 2}, .host = give_monuments},  // kinds 0 to 13, the even ones first, the second number unset
    {"mon_14f", 0, {0x3fff, 0x2aaa, 1, 2}, .host = give_monuments},  // the odd ones first, the second number unset
    {"mon_six", 0, {0x3f, 0x15, 0, 2}, .host = give_monuments},  // kinds 0 to 5: six, so more than four
    {"mon_few", 0, {0x4021, 0, 0, 5}, .host = give_monuments},  // kinds 0, 5 and 14 only: a short list, over the first picture
    {"mon_win_1", 0, {0x8001, 0, 0, 15}, .host = give_monuments},  // kind 0 and one win
    {"mon_win_2", 0, {0x18001, 0, 0, 16}, .host = give_monuments},  // and two
    {"mon_win_3", 0, {0x38001, 0, 0, 17}, .host = give_monuments},
    {"mon_win_4", 0, {0x78001, 0, 0, 18}, .host = give_monuments},
    {"mon_win_5", 0, {0xf8001, 0, 0, 19}, .host = give_monuments},
    {"mon_win_6", 0, {0x1f8001, 0, 0, 20}, .host = give_monuments},
    {"mon_win_gap", 0, {0x28001, 0, 0, 17}, .host = give_monuments},  // wins 15 and 17 with 16 unused
    {"tut_tour0", 0, {0}, .host = tut_tour},  // the tutorial's tours by the tour word (see tut_tour)
    {"tut_tour1", 0, {1}, .host = tut_tour},
    {"tut_tour2", 0, {2}, .host = tut_tour},
    {"tut_tour3", 0, {3}, .host = tut_tour},
    {"tut_tour5", 0, {5}, .host = tut_tour},
    {"tut_tour6", 0, {6}, .host = tut_tour},
    {"tut_tour7", 0, {7}, .host = tut_tour},
    {"tut_terrain", 0, {0, 0}, .host = tut_note},   // the tutorial's note on the first unit's square, mode 0
    {"tut_terrain_m2", 0, {0, 2}, .host = tut_note},  // the modes that place it to one side or the other and high or low, and ask for a Cancel button
    {"tut_terrain_m3", 0, {0, 3}, .host = tut_note},
    {"tut_terrain_m4", 0, {0, 4}, .host = tut_note},
    {"tut_terrain_m5", 0, {0, 5}, .host = tut_note},
    {"tut_terrain_m6", 0, {0, 6}, .host = tut_note},
    {"tut_terrain_held", 0, {0, 0x102}, .host = tut_note},   // mode 2 with a bit in the second byte: the note is held (the flag at 0x8cc244; the button then sets the one at 0x8cc248)
    {"tut_terrain_bits", 0, {0, 0x10002}, .host = tut_note},  // mode 2 with a bit above the low half: the button's answer adds it to the word at 0x9a64bc
    {"tut_terrain_both", 0, {0, 0x20102}, .host = tut_note},
    {"tut_terrain_held0", 0, {0, 0x100}, .host = tut_note},   // the same on mode 0, whose Close button answers with a positive id
    {"tut_terrain_bits0", 0, {0, 0x10000}, .host = tut_note},
    {"tut_terrain_both0", 0, {0, 0x20100}, .host = tut_note},
    {"tut_unit", 0, {1, 0, 3, 0}, .host = tut_note},   // a unit, with a second arrow to a square three to the right
    {"tut_unit_far", 0, {1, 0, 60, 0}, .host = tut_note},  // the second square off the screen: no second arrow
    {"tut_picture", 0, {2, 1}, .host = tut_note},   // a note with a picture of its own (the farm's), mode 1 (goes on to a tour)
    {"tut_base", 0, {3, 0}, .host = tut_note},   // a note about a base
    {"tut_scrolled", 0, {4, 0, 2, 0}, .host = tut_note},   // the view moved away first: the map is brought back to the square, and a second square is in view
    {"tut_at_low_right", 0, {900, 600, 0, 0}, .host = tut_at},   // notes at points of the screen: low and right, low and left, high and right, with a second arrow
    {"tut_at_low_left", 0, {100, 600, 0, 0}, .host = tut_at},
    {"tut_at_high_right", 0, {900, 100, 0, 0}, .host = tut_at},
    {"tut_at_second", 0, {500, 300, 0, 1}, .host = tut_at},
    {"tut_at_m3_low", 0, {500, 500, 3, 0}, .host = tut_at},   // modes 3, 4 and 5 with the point below their height limits
    {"tut_at_m4_low", 0, {500, 400, 4, 0}, .host = tut_at},
    {"tut_at_m5_low", 0, {800, 400, 5, 0}, .host = tut_at},
    {"tut_click_1", 0, {1}, .host = tut_click},  // the button handler given a positive id, and the ids around the ones the notes' buttons give
    {"tut_click_2", 0, {2}, .host = tut_click},
    {"tut_click_0", 0, {0}, .host = tut_click},
    {"tut_click_m1", 0, {-1}, .host = tut_click},
    {"tut_click_m2", 0, {-2}, .host = tut_click},
    {"tut_click_m3", 0, {-3}, .host = tut_click},
    {"tut_reset", 0x4bdde0, {0}, 0x8c6e68, 0, 0, 1},  // TutWin_reset: takes the note down if one is up
    {"tut_clear", 0x4ba720, {0}, 0x8c6e68, 0, 0, 1},  // the forgetting of the note's fields (TutWin_UNK1)
    {"tut_setwin", 0x4bddd0, {0}, 0x8c6e68, 0, 0, 1},  // the window the arrows lie over, set to none (TutWin_UNK3)
    {"tut_setwin_map", 0, {1}, .host = tut_set_win},  // and to the map window
    {"tut_move", 0x4bddb0, {0, 0}, 0x8c6e68, 0, 0, 1},  // the window was moved or redrawn: the arrows' window redrawn
    {"tut_arrow", 0x4bdea0, {0}, 0x8c6e68, 0, 0, 1},  // the arrows drawn again
    {"tut_key_x", 0x4ba770, {0, 0x78}, 0x8c6e68, 0, 0, 1},  // a key (the letter x) given to the note
    {"tut_key_esc", 0x4ba770, {0, 0x1b}, 0x8c6e68, 0, 0, 1},  // Escape given to the note: the answer is cleared too
    {"tut_check_1", 0x4ba5f0, {1}},  // the test of whether the note for bit 1 is due (marks it shown if so)
    {"tut_check_4", 0x4ba5f0, {4}},
    {"tut_check2_1", 0x4ba650, {1}},
    {"tut_check2_8", 0x4ba650, {8}},
    {"tut_rect_base", 0, {0, 0}, .host = tut_rect},  // a rectangle's centre as a point on the base screen
    {"tut_rect_iface", 0, {1, 0}, .host = tut_rect},
    {"tut_rect_soc", 0, {2, 0}, .host = tut_rect},
    {"tut_rect_des", 0, {3, 0}, .host = tut_rect},
    {"tut_centre", 0, {0, 1}, .host = tut_rect},  // a rectangle's centre
    {"tut_do_base", 0, {0, 2}, .host = tut_rect},  // a note pointing at a rectangle of the base screen
    {"tut_do_iface", 0, {1, 2}, .host = tut_rect},
    {"tut_do_soc", 0, {2, 2}, .host = tut_rect},
    {"tut_do_des", 0, {3, 2}, .host = tut_rect},
    {"tut_draw_terrain", 0, {0, 0, 150, 60}, .host = tut_draw},  // the three picture callbacks, called with a note up
    {"tut_draw_veh", 0, {1, 0, 150, 60}, .host = tut_draw},
    {"tut_draw_base", 0, {2, -2, 150, 60}, .host = tut_draw},
    // The reports (src/ui/reportif.c): ReportIf's on_redraw, the panel drawn again (only the satellite attack calls it).
    {"report_if_redraw", 0x4a3fc0, {0}, 0x885f38, .discard = 1},
    // ReportIf's report(0, 1, 2): the intelligence report (which no click or key opens) on faction 2, for faction 1.
    {"report_intel", 0x4a3950, {0, 1, 2}, 0x885f38, .discard = 1},
    // report_intel(2): the intelligence report on faction 2 opened as the Commlink and the diplomacy popup open it.
    {"intel_open", 0x4acbd0, {2}, .discard = 1},
    // The trade window (src/ui/diplowin.c): diplo_win_open(us, them), the cdecl entry the comm code calls. Modal; outside a network
    // game it opens with a few offers made up with rand().
    {"diplo_open", 0x444d90, {1, 2}, .discard = 1},
    {"diplo_open_3", 0x444d90, {1, 3}, .discard = 1},
    {"diplo_redraw", 0, {0}, .host = diplo_redraw},
    // the trade window's records' helpers (setup_game's calls) and its chat box's colour callback
    {"diplo_clear_offers", 0x441250, {0}, .discard = 1},
    {"diplo_clear_chat", 0x440f80, {0}, .discard = 1},
    {"diplo_line_color_3", 0x4412a0, {3}, .discard = 1},
    {"diplo_line_color_5", 0x4412a0, {5}, .discard = 1},
    // MultiWin (the Commlink panel): the mouse left the panel (the host sends no such event).
    {"multiwin_leave", 0x477ee0, {0, 0}, 0x7fd648, .discard = 1},
    // The network game's set-up window (src/ui/netsetup.c): its exec (0x482490), modal until Escape or a button; run after
    // `host net_sends 0`, which keeps its packets from the network library.
    {"net_lobby", 0, {0}, .host = net_lobby},
    {"tech_selection", 0x5be380, {1, 0, 0, 0}},  // int tech_selection(faction): faction 1 chooses its next research (after the tutorial note and the research priorities; blind research has no picker), the choice in open_result and the faction's record
    // The autosaves and the editor's undo files (src/ui/savedlg.c): auto_save(), the undo step taken (undo_save), read back going
    // back (undo_restore(1)) and forward (undo_back: undo_restore(-1)), and wipe_undo(). Only in a run's own user folder.
    {"auto_save", 0x5abd20, {0}, .discard = 1},
    {"undo_save", 0x5abf20, {0}, .discard = 1},
    {"undo_restore", 0x5abe40, {1}, .discard = 1},
    {"undo_back", 0x5abe40, {-1}, .discard = 1},
    {"wipe_undo", 0x5abec0, {0}, .discard = 1},
    // The replay's records (src/ui/replay.c): replay_base(kind, x, y, faction) at the current turn: bases founded on three squares,
    // one changing hands and one destroyed.
    {"replay_found_a", 0x5ade80, {0, 10, 10, 1}, .discard = 1},
    {"replay_found_b", 0x5ade80, {0, 20, 30, 2}, .discard = 1},
    {"replay_found_c", 0x5ade80, {0, 40, 20, 3}, .discard = 1},
    {"replay_capture", 0x5ade80, {1, 20, 30, 1}, .discard = 1},
    {"replay_destroy", 0x5ade80, {2, 40, 20, 3}, .discard = 1},
    // The Commlink's front (src/ui/commlink.c): communicate_with(faction), the call the panel's rows make; comm_blocked(1, faction |
    // 0x10), the notice for a faction never reached; battle_routine(base), the talks' base lists' callback that draws the planet
    // window's lines to the base (the factions from 0x93f7bc and 0x93f810); diplomacy_ends(1, 2).
    {"comm_call_2", 0x558c60, {2}, .discard = 1},
    {"comm_call_3", 0x558c60, {3}, .discard = 1},
    {"comm_blocked_2", 0x5589e0, {1, 0x12}},
    {"comm_blocked_6", 0x5589e0, {1, 0x16}},
    {"battle_routine_0", 0x54b140, {0}, .discard = 1},
    {"diplo_ends", 0x53e470, {1, 2}, .discard = 1},
};

// ---- Steps for the status panel (src/ui/statuswin.c) ----
// The panel shows the square (sw->x, sw->y) and the units there; a click or the mouse can't reach most kinds of square, so a scene
// puts the game there with "host NAME a b c d": `status_look dx dy` moves the panel to the square (dx, dy) from the first unit's and
// redraws it, `status_tile dx dy offset value` writes a word of that square (offset 0, 4, 8 or 12 of the map record), `status_stack
// count proto faction damage` makes `count` more units on the first unit's square (copies of it), `status_base dx dy faction size` a
// base on that square, `status_draw a b c d` calls the panel's battle entry (five arguments, which an open entry can't carry). Both
// modes do the same, and the tables are part of the state compared.
static struct map_tile *status_tile_at(int dx, int dy) {
    int x = game_vehs[0].x + dx, y = game_vehs[0].y + dy;
    return &(*game_map)[(x >> 1) + y * *game_map_half_width];
}
static int status_look(int dx, int dy, int unused, int unused2) {
    (void)unused, (void)unused2;
    typedef void(__attribute__((thiscall)) * set_loc_call)(void *, int, int);
    typedef void(__attribute__((thiscall)) * redraw_call)(void *);
    ((set_loc_call)game_at(0x4b9f90))(game_at(0x8c5568), game_vehs[0].x + dx, game_vehs[0].y + dy);
    ((redraw_call)game_at(0x4b9ea0))(game_at(0x8c5568));
    return 0;
}
static int status_tile(int dx, int dy, int offset, int value) {
    // (offset bit 8: set the bits of the value and keep the rest; bit 9: clear them; bit 10: set one byte only)
    uint32_t *w = (uint32_t *)((uint8_t *)status_tile_at(dx, dy) + (offset & 0xff));
    if (offset & 0x100) *w |= (uint32_t)value;
    else if (offset & 0x200) *w &= ~(uint32_t)value;
    else if (offset & 0x400) *(uint8_t *)w = (uint8_t)value;
    else *w = (uint32_t)value;
    return value;
}
static int status_stack(int count, int proto, int faction, int damage) {
    int first = *game_veh_count;
    for (int i = 0; i < count; i++) {
        int id = first + i;
        game_vehs[id] = game_vehs[0];
        game_vehs[id].proto = (int16_t)proto;
        game_vehs[id].faction = (uint8_t)faction;
        game_vehs[id].damage = (uint8_t)damage;
        game_vehs[id].prev_in_stack = i + 1 < count ? (int16_t)(id + 1) : -1;  // (the game walks the stack from its top by +0x32)
        game_vehs[id].next_in_stack = i > 0 ? (int16_t)(id - 1) : -1;
    }
    if (count) *game_veh_count = first + count;
    status_tile_at(0, 0)->bits |= MAP_UNIT;
    return first;
}
static int status_base(int dx, int dy, int faction, int size) {
    int id = *game_base_count;
    struct base *b = &game_bases[id];
    memset(b, 0, sizeof(*b));
    b->x = (int16_t)(game_vehs[0].x + dx);
    b->y = (int16_t)(game_vehs[0].y + dy);
    b->faction = b->faction_former = (uint8_t)faction;
    b->pop_size = (int8_t)size;
    b->visibility = 0xff;
    strcpy(b->name, "Testbase");
    b->queue[0] = 0;
    *game_base_count = id + 1;
    status_tile_at(dx, dy)->bits |= MAP_BASE;
    return id;
}
static int status_draw(int a, int b, int c, int d) {
    typedef void(__attribute__((thiscall)) * draw_call)(void *, int, int, int, int, int);
    ((draw_call)game_at(0x4b8830))(game_at(0x8c5568), a, b, c, d, 0);
    return 0;
}
// `make_veh proto faction`: one unit of basic design `proto` for `faction` made on the first unit's square, on top of
// its stack and ready for orders (some unit orders — the supply convoy, an artillery duel — need a unit the autosave's
// scout is not). It answers the new unit's id.
static int make_veh(int proto, int faction, int u1, int u2) {
    (void)u1, (void)u2;
    int id = *game_veh_count;
    if (id >= 2048) return -1;
    game_vehs[id] = game_vehs[0];
    struct veh *v = &game_vehs[id];
    v->proto = (int16_t)proto;
    v->faction = (uint8_t)faction;
    v->state &= ~(2u | 0x200u | 0x4000u);
    v->flags = 0;
    v->damage = 0;
    v->lurking = 0;
    v->order = 0;
    v->order_auto_type = 0;
    v->waypoint_count = 0;
    v->order_turns = 0;
    v->moves_spent = 0;
    v->iter_count = 0;
    v->home_base = -1;
    int top = 0;
    while (game_vehs[top].prev_in_stack >= 0) top = game_vehs[top].prev_in_stack;
    game_vehs[top].prev_in_stack = (int16_t)id;
    v->prev_in_stack = -1;
    v->next_in_stack = (int16_t)top;
    *game_veh_count = id + 1;
    typedef void(__attribute__((thiscall)) * redraw_call)(void *);
    ((redraw_call)game_at(0x4b9ea0))(game_at(0x8c5568));  // the panel drawn again, so the new unit is in the strip
    return id;
}
// `veh_init proto faction dx dy`: a unit of basic design `proto` for `faction` made by the game's own veh_init on the square
// (dx, dy) from the first unit's, alone there or on top of what stands there (orders that need a unit away from the base:
// a colony pod founding one, a unit over a square's improvements). It answers the new unit's id.
static int host_veh_init(int proto, int faction, int dx, int dy) {
    int id = game_veh_init(proto, faction, game_vehs[0].x + dx, game_vehs[0].y + dy);
    typedef void(__attribute__((thiscall)) * redraw_call)(void *);
    ((redraw_call)game_at(0x4b9ea0))(game_at(0x8c5568));
    return id;
}
// `veh_goto x y`: the newest unit (make_veh's) on a go-to to (x, y) (order 0x18, the one waypoint), so that its route
// line shows with the map's drawing flag 0x800000 (MapWin's draw_base_dest); the scout itself would not do, since the
// Console puts the unit it waits on back to no orders.
static int veh_goto(int x, int y, int u1, int u2) {
    (void)u1, (void)u2;
    struct veh *v = &game_vehs[*game_veh_count - 1];
    v->order = 0x18;
    v->waypoint_count = 0;
    v->waypoint_x[0] = (int16_t)x;
    v->waypoint_y[0] = (int16_t)y;
    return *game_veh_count - 1;
}
// `make_proto src faction weapon built`: a design of `faction`'s own (the first free of its 64) copied from design `src`
// with weapon `weapon`, active and, when `built` is set, built; obsolete for no one, named "Test" and its id. It answers the
// design's id (upgrade's offers need a better design of the faction's own).
static int make_proto(int src, int faction, int weapon, int built) {
    for (int i = 0; i < 64; i++) {
        int id = faction * 64 + i;
        struct unit_proto *p = &game_protos[id];
        if (p->flags & PROTO_FLAG_ACTIVE) continue;
        *p = game_protos[src];
        p->weapon = (uint8_t)weapon;
        p->flags = (uint16_t)(PROTO_FLAG_ACTIVE | (built ? PROTO_FLAG_BUILT : 0));
        p->obsolete_factions = 0;
        snprintf(p->name, sizeof p->name, "Test %d", id);
        return id;
    }
    return -1;
}
// `fill_protos faction` (an open step): every free design slot of the faction's filled, slot k with a copy of basic design k % 5 (its
// own weapon), built when k % 3 is 0 and obsolete for the faction when k % 7 is 1. Answers how many were filled.
static int fill_protos(int faction, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    int n = 0;
    for (int k = 0; k < 64; k++) {
        struct unit_proto *p = &game_protos[faction * 64 + k];
        if (p->flags & PROTO_FLAG_ACTIVE) continue;
        int id = make_proto(k % 5, faction, game_protos[k % 5].weapon, k % 3 == 0);
        if (id < 0) break;
        if (k % 7 == 1) game_protos[id].obsolete_factions |= (uint8_t)(1u << faction);
        n++;
    }
    return n;
}
// `veh_byte offset value`: a byte of the Console's selected unit (the word at 0x93928c) set, as upgrade's refusal of a
// unit that has moved needs (moves spent, 0x28).
static int veh_byte(int off, int value, int c, int d) {
    (void)c, (void)d;
    int veh = *(int32_t *)game_at(0x93928c);
    if (veh < 0 || off < 0 || off >= (int)sizeof(struct veh)) return -1;
    ((uint8_t *)&game_vehs[veh])[off] = (uint8_t)value;
    return 0;
}
// `ai_upgrade proto faction credits`: a unit of design `proto` for (AI) `faction` made on the first unit's square
// (make_veh), the faction given `credits` energy, and upgrade (0x4d06c0) called for it: the AI's path, which only
// strategy reaches in play. It answers upgrade's answer.
static int make_veh(int proto, int faction, int u1, int u2);
static int ai_upgrade(int proto, int faction, int credits, int d) {
    (void)d;
    int v = make_veh(proto, faction, 0, 0);
    if (v < 0) return -1;
    game_factions[faction].energy_credits = credits;
    return game_console_upgrade(game_console, v);
}
// `map_center dx dy`: the main map centred on the square that far from the first unit's (MapWin_set_center, no scrolling),
// so that a later click at the map's middle lands on that square whatever an earlier click did to the view.
static int map_center(int dx, int dy, int u1, int u2) {
    (void)u1, (void)u2;
    typedef void(__attribute__((thiscall)) * center_call)(void *, int, int, int);
    ((center_call)game_at(0x46b1f0))(game_at(0x9156b0), game_vehs[0].x + dx, game_vehs[0].y + dy, 0);
    return 0;
}
// `alt_set dx dy delta`: the altitude of the square that far from the first unit's raised (or lowered) by `delta` through the
// game's alt_set (0x591290), as terraforming does: a change calls delete_landmark, which has each map window that is on
// forget the corner heights round the square (MapWin's clear_alt), so that the next drawing works them out again.
static int alt_change(int dx, int dy, int delta, int u) {
    (void)u;
    int x = game_vehs[0].x + dx, y = game_vehs[0].y + dy;
    int alt = (*(uint8_t *)status_tile_at(dx, dy) >> 5) + delta;
    ((void (*)(int, int, int))game_at(0x591290))(x, y, alt);
    return alt;
}
// ---- Steps for the battle window (src/ui/battlewin.c) ----
// The window's methods called by hand, each with the arguments its own number of stack bytes wants (an open entry passes three):
// `bw_status open`, `bw_button id`, `bw_group group a b`, `bw_down x y`, `bw_noop which a b` (which: 0 left_click, 1 right_click, 2
// right_down, 3 mouse_move, 4 mouse_leave, 5 selected), and `bw_plain which` (0 init, 1 clear, 2 pulse_timer, 3 stop_timer, 4 the
// timer's callback, 5 the atexit handler is not called).
typedef void(__attribute__((thiscall)) * bw_call0)(void *);
typedef void(__attribute__((thiscall)) * bw_call1)(void *, int);
typedef void(__attribute__((thiscall)) * bw_call2)(void *, int, int);
typedef void(__attribute__((thiscall)) * bw_call3)(void *, int, int, int);
static int bw_status(int open, int u1, int u2, int u3) {
    (void)u1, (void)u2, (void)u3;
    ((bw_call1)game_at(0x422cc0))(game_at(0x6eeed8), open);
    return 0;
}
static int bw_button(int id, int u1, int u2, int u3) {
    (void)u1, (void)u2, (void)u3;
    ((bw_call1)game_at(0x422dc0))(game_at(0x6eeed8), id);
    return 0;
}
static int bw_group(int g, int a, int b, int u) {
    (void)u;
    ((bw_call3)game_at(0x422de0))(game_at(0x6eeed8), g, a, b);
    return 0;
}
static int bw_down(int x, int y, int u1, int u2) {
    (void)u1, (void)u2;
    ((bw_call2)game_at(0x422e30))(game_at(0x6eeed8), x, y);
    return 0;
}
static int bw_noop(int which, int a, int b, int u) {
    static const uint32_t addrs[] = {0x422e10, 0x422e20, 0x422e70, 0x422e80, 0x422e90, 0x422ea0};
    (void)u;
    if (which >= 0 && which < 6) ((bw_call2)game_at(addrs[which]))(game_at(0x6eeed8), a, b);
    return 0;
}
static int bw_plain(int which, int u1, int u2, int u3) {
    static const uint32_t addrs[] = {0x4219e0, 0x422c50, 0x421b20, 0x421b40};
    (void)u1, (void)u2, (void)u3;
    if (which >= 0 && which < 4) ((bw_call0)game_at(addrs[which]))(game_at(0x6eeed8));
    else if (which == 4) ((void(__attribute__((cdecl)) *)(void))game_at(0x422eb0))();
    return 0;
}
// `bw_report a b odds_a odds_b`: the battle report (0x421b50) for units a and b (a negative number counts back from the newest
// unit, -1 being the newest), with the battle window's mode set on top first as the combat code does (the report draws only
// then) and the frame cleared; its flags argument and a narrow screen come from `bw_report_flags flags narrow` (narrow: the
// screen width word reads 800 during the call, for the report's 800x600 layout).
static int bw_report_flags_value, bw_report_narrow;
static int bw_report_flags(int flags, int narrow, int u1, int u2) {
    (void)u1, (void)u2;
    bw_report_flags_value = flags, bw_report_narrow = narrow;
    return 0;
}
static int bw_report(int a, int b, int odds_a, int odds_b) {
    typedef void(__attribute__((thiscall)) * report_call)(void *, int, int, int, int, int);
    if (a < 0) a += *game_veh_count;
    if (b < 0) b += *game_veh_count;
    game_set_iface_mode(game_at(0x6eeed8));
    ((bw_call0)game_at(0x422c50))(game_at(0x6eeed8));
    int32_t *width = game_at(0x9b7b1c), held = *width;
    if (bw_report_narrow) *width = 800;
    ((report_call)game_at(0x421b50))(game_at(0x6eeed8), a, b, odds_a, odds_b, bw_report_flags_value);
    *width = held;
    return 0;
}
// MessageWin (src/ui/messagewin.c): steps that put lines in the message list and take them out, calling the game's own functions at
// their original addresses (so both modes run their own code). The texts are the host's: `text` picks one of a few made-up lines.
static const char *mw_text(int i) {
    static const char *const t[] = {"Message one", "Message two, a longer line that says a good deal more than the first", "Base report", "Square report", "Message five"};
    return t[(unsigned)i % (sizeof t / sizeof t[0])];
}
// mw_message TEXT FLAGS: MessageWin_add_message(text, flags).
static int mw_message(int text, int flags, int c, int d) {
    (void)c, (void)d;
    typedef void(__attribute__((thiscall)) * call)(void *, const char *, int);
    ((call)game_at(0x471530))(game_at(0x7f67f8), mw_text(text), flags);
    return text;
}
// mw_many N FIRST: N messages, each its own text ("Line FIRST+i") with flags 0, to run the list past its 100 lines.
static int mw_many(int n, int first, int c, int d) {
    (void)c, (void)d;
    typedef void(__attribute__((thiscall)) * call)(void *, const char *, int);
    static char line[200][24];
    for (int i = 0; i < n && i < 200; i++) {
        snprintf(line[i], sizeof line[i], "Line %d", first + i);
        ((call)game_at(0x471530))(game_at(0x7f67f8), line[i], 0);
    }
    return n;
}
// mw_base BASE TEXT: MessageWin_add_base(base, text, 0).
static int mw_base(int base, int text, int c, int d) {
    (void)c, (void)d;
    typedef void(__attribute__((thiscall)) * call)(void *, int, const char *, int);
    ((call)game_at(0x4713b0))(game_at(0x7f67f8), base, mw_text(text), 0);
    return base;
}
// mw_current TEXT: the line for the base being looked at (0x471470).
static int mw_current(int text, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    typedef void(__attribute__((thiscall)) * call)(void *, int, const char *, int);
    ((call)game_at(0x471470))(game_at(0x7f67f8), 0, mw_text(text), 0);
    return text;
}
// mw_tile X Y TEXT: the line for a map square (0x4714d0).
static int mw_tile(int x, int y, int text, int d) {
    (void)d;
    typedef void(__attribute__((thiscall)) * call)(void *, int, int, const char *, int);
    ((call)game_at(0x4714d0))(game_at(0x7f67f8), x, y, mw_text(text), 0);
    return x;
}
// mw_clear: MessageWin_clear.
static int mw_clear(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    typedef void(__attribute__((thiscall)) * call)(void *);
    ((call)game_at(0x4717a0))(game_at(0x7f67f8));
    return 0;
}
// mw_select ID: MessageWin_on_selected(id, 0): the menu of what to do with the line (modal: the script goes on inside it).
static int mw_select(int id, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    typedef void(__attribute__((thiscall)) * call)(void *, int, int);
    ((call)game_at(0x4718c0))(game_at(0x7f67f8), id, 0);
    return id;
}
// mw_select_tile DX DY: the same for a square's line, the square that far from the first unit's (the id is the square's number with
// bit 31, as MessageWin_add_tile makes it).
static int mw_select_tile(int dx, int dy, int c, int d) {
    (void)c, (void)d;
    int x = game_vehs[0].x + dx, y = game_vehs[0].y + dy;
    return mw_select((int)((uint32_t)(*game_map_width * y + x) | 0x80000000u), 0, 0, 0);
}
// The plan window (PlanWin, see src/ui/planwin.c): `plan_line dx1 dy1 dx2 dy2` adds a line (colour 10) between the squares that far from the
// first unit's, and `plan_draw dx1 dy1 dx2 dy2` draws one (colour 12); both are five-argument calls an open entry can't carry. They call
// A hash of a Buffer's pixels (0 if it has none).
static uint32_t buffer_hash(const struct game_buffer *buf) {
    int rows = buf->neg_height < 0 ? -buf->neg_height : buf->neg_height;
    return buf->bits ? fnv(buf->bits, (size_t)buf->pitch * (size_t)rows, 2166136261u) : 0;
}
// the game's own functions, so both modes run their own code.
static int plan_line(int dx1, int dy1, int dx2, int dy2) {
    typedef void(__attribute__((thiscall)) * line_call)(void *, int, int, int, int, int);
    int x = game_vehs[0].x, y = game_vehs[0].y;
    ((line_call)game_at(0x48ae40))(game_at(0x834d70), x + dx1, y + dy1, x + dx2, y + dy2, 10);
    return 0;
}
static int plan_draw(int dx1, int dy1, int dx2, int dy2) {
    typedef void(__attribute__((thiscall)) * line_call)(void *, int, int, int, int, int);
    int x = game_vehs[0].x, y = game_vehs[0].y;
    ((line_call)game_at(0x48bb80))(game_at(0x834d70), x + dx1, y + dy1, x + dx2, y + dy2, 12);
    return 0;
}
// `plan_mono dx dy force`: PlanWin_monocenter on the square that far from the first unit's.
static int plan_mono(int dx, int dy, int force, int d) {
    (void)d;
    typedef void(__attribute__((thiscall)) * mono_call)(void *, int, int, int);
    ((mono_call)game_at(0x48b8e0))(game_at(0x834d70), game_vehs[0].x + dx, game_vehs[0].y + dy, force);
    return 0;
}
// `plan_drawn dx1 dy1 dx2 dy2`: a line drawn by hand between those squares (draw_line, colour 12) and one between the last two bases
// (draw_line_base, colour 13), then the window's Buffer copied to the class's (unk1), all in one step, so that no redraw comes between
// (the main screen's blink timer redraws the window, copying the class's Buffer over the hand-drawn lines).
// The window lies under the main map's, so what they draw never reaches the screen: a hash of the window's Buffer after each
// draw, and of the class's Buffer after the copy, goes into a state region `plan_drawn`.
static uint32_t plan_drawn_hash[3];
static int plan_drawn(int dx1, int dy1, int dx2, int dy2) {
    const struct game_buffer *win = (const struct game_buffer *)((uint8_t *)game_at(0x856dc0) + 0x444);
    const struct game_buffer *back = (const struct game_buffer *)game_at(0x8567e0);
    plan_draw(dx1, dy1, dx2, dy2);
    plan_drawn_hash[0] = buffer_hash(win);
    typedef void(__attribute__((thiscall)) * base_call)(void *, int, int, int);
    ((base_call)game_at(0x48bab0))(game_at(0x834d70), *game_base_count - 2, *game_base_count - 1, 13);
    plan_drawn_hash[1] = buffer_hash(win);
    ((void(__attribute__((thiscall)) *)(void *))game_at(0x48b3c0))(game_at(0x834d70));
    plan_drawn_hash[2] = buffer_hash(back);
    scene_live_state("plan_drawn", plan_drawn_hash, sizeof plan_drawn_hash);
    return 0;
}
// `plan_view x1 x2 x3 x4`: PlanWin_find_view on two lines with those columns (as given, so the map's wrap is reached) and rows 0, 2, 4
// and 6 below the first unit's.
static int plan_view(int x1, int x2, int x3, int x4) {
    typedef void(__attribute__((thiscall)) * view_call)(void *, int, int, int, int, int, int, int, int);
    int y = game_vehs[0].y;
    ((view_call)game_at(0x48b450))(game_at(0x834d70), x1, y, x2, y + 2, x3, y + 4, x4, y + 6);
    return 0;
}
// `plan_opti dx1 dy1 dx2 dy2` and `plan_optif ...`: PlanWin_opticenter on the squares that far from the first unit's, unforced and forced.
static int plan_opti_(int dx1, int dy1, int dx2, int dy2, int force) {
    typedef void(__attribute__((thiscall)) * opti_call)(void *, int, int, int, int, int);
    int x = game_vehs[0].x, y = game_vehs[0].y;
    ((opti_call)game_at(0x48b630))(game_at(0x834d70), x + dx1, y + dy1, x + dx2, y + dy2, force);
    return 0;
}
static int plan_opti(int a, int b, int c, int d) { return plan_opti_(a, b, c, d, 0); }
static int plan_optif(int a, int b, int c, int d) { return plan_opti_(a, b, c, d, 1); }
// `worldwin WHICH a b c`: a call of the world map's (WorldWin, 0x8e9f60) methods by the game's addresses, each with its own
// arguments: 0 open (the world map shown in the panel), 1 close (the spare map window shown instead), 2 show_all, 3 hide_all,
// 4 redraw_update and 5 follow (drawn again and put on screen), 6 click at the window's pixel (a, b) with `shift` c (as a
// Shift-click), 7 pixel_to_square of (a, b) (the answer and the square are printed), 8 the second view box (0x4c47f0, drawn
// only while the word 0x90d930 is set) and 9 the terrain redraw (0x4c4230) with `resize` a, both uncalled in the game.
static int host_worldwin(int which, int a, int b, int c) {
    typedef void(__attribute__((thiscall)) * m0)(void *);
    typedef void(__attribute__((thiscall)) * m2)(void *, int, int);
    typedef void(__attribute__((thiscall)) * m4)(void *, int, int, int, int);
    typedef int(__attribute__((thiscall)) * p2s)(void *, int, int, int32_t *, int32_t *);
    static const uint32_t addr[] = {0x4c3990, 0x4c3950, 0x4c39d0, 0x4c3a40, 0x4c45f0, 0x4c3ea0, 0x4c3d40, 0x4c43f0, 0x4c47f0, 0x4c4230};
    if (which < 0 || which > 9) return -1;
    void *ww = game_at(0x8e9f60), *f = game_at(addr[which]);
    if (which >= 8) {
        // The two that nothing calls draw only into Buffers: the window's (0x444), the bases' (0xa1c) and the terrain's
        // (0xfa4), hashed after the call into a state region `ww_bufs`. Before the full redraw (9) the window's and the
        // terrain's pixels are filled with 0x55, so that what the redraw writes shows even where it draws the same
        // picture they held.
        static uint32_t ww_bufs[3];
        typedef void(__attribute__((thiscall)) * m1)(void *, int);
        static const uint32_t off[3] = {0x444, 0xa1c, 0xfa4};
        if (which == 9)
            for (int k = 0; k < 3; k += 2) {
                struct game_buffer *buf = (struct game_buffer *)((uint8_t *)ww + off[k]);
                int rows = buf->neg_height < 0 ? -buf->neg_height : buf->neg_height;
                if (buf->bits) memset(buf->bits, 0x55, (size_t)buf->pitch * (size_t)rows);
            }
        if (which == 8) ((m0)f)(ww);
        else ((m1)f)(ww, a);
        for (int k = 0; k < 3; k++) ww_bufs[k] = buffer_hash((const struct game_buffer *)((uint8_t *)ww + off[k]));
        scene_live_state("ww_bufs", ww_bufs, sizeof ww_bufs);
        return 0;
    }
    if (which <= 3) ((m0)f)(ww);
    else if (which <= 5) ((m2)f)(ww, a, b);
    else if (which == 6) ((m4)f)(ww, a, b, 0, c);
    else {
        int32_t x = -1, y = -1;
        int r = ((p2s)f)(ww, a, b, &x, &y);
        int32_t *w = ww;  // the window's size, the planet picture's size and its place, the map's size
        fprintf(stderr, "chiron: script: worldwin pixel (%d, %d): %d, square (%d, %d); window %d x %d, planet %d x %d at (%d, %d), map %d x %d\n",
                a, b, r, x, y, w[0x4c4 / 4], -w[0x4c8 / 4], w[0xa14 / 4], w[0xa18 / 4], w[0x239c4 / 4], w[0x239c8 / 4],
                *(int32_t *)game_at(0x949870), *(int32_t *)game_at(0x949874));
        return r;
    }
    return 0;
}
// `set_word ADDR VALUE`: a word of the game's memory set to any value (a poke takes no negative number), as the base screen's
// expenses scene needs for a base's loss of nutrients, minerals or energy.
static int set_word(int addr, int value, int c, int d) {
    (void)c, (void)d;
    *(int32_t *)game_at((uint32_t)addr) = value;
    return 0;
}
// `peek ADDR`: answers the word of the game's memory at ADDR, which the log shows (for working out a scene's steps).
static int peek_word(int addr, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    return *(int32_t *)game_at((uint32_t)addr);
}
// `flips 1`: from now on, each copy to the window while a transition runs (the busy word 0x9b7ad8 set) adds what it
// wrote (the rectangle's pixels, row by row) to a hash, written at every snap as the region flips (the hash and the
// number of rows). The window transitions (src/ui/transitions.c) draw their frames in a busy wait that no scene step can
// fall inside; the hash compares every frame of them all the same. A frame also shows what lies under the sliding
// window, the map with its blinking unit cursor: `flips_mask X0 Y0 X1 Y1` leaves a rectangle of the screen (corners
// included, as a scene's mask line) out of the hash, and a row that lies wholly in masks is not counted either (a blink's
// copy, which comes at a different moment in each run).
extern void (*gdi_window_drawn)(int x, int y, const uint8_t *row, int pixels, int size);
static struct {
    uint32_t hash, rows;
} flips = {2166136261u, 0};
static struct {
    int x0, y0, x1, y1;
} flip_masks[8];
static int nflip_masks;
// `flips_when ADDR VALUE` adds another time to hash the copies: while the word at ADDR is not VALUE (the move animation's
// moving square, 0x68e564, is -1 outside it, and the explosion's busy word, 0x915620, 0), up to four of them.
static struct {
    uint32_t addr;
    int32_t idle;
} flip_whens[4];
static int nflip_whens;
static int flip_on(void) {
    if (*(int32_t *)game_at(0x9b7ad8)) return 1;
    for (int i = 0; i < nflip_whens; i++)
        if (*(int32_t *)game_at(flip_whens[i].addr) != flip_whens[i].idle) return 1;
    return 0;
}
static void flip_drawn(int x, int y, const uint8_t *row, int pixels, int size) {
    if (!flip_on()) return;
    int seen = 0;
    for (int i = 0; i < pixels; i++) {
        int masked = 0;
        for (int m = 0; m < nflip_masks && !masked; m++)
            masked = x + i >= flip_masks[m].x0 && x + i <= flip_masks[m].x1 && y >= flip_masks[m].y0 && y <= flip_masks[m].y1;
        if (!masked) flips.hash = fnv(row + i * size, (size_t)size, flips.hash), seen = 1;
    }
    if (!seen) return;  // a row wholly masked is not counted either
    flips.rows++;
}
// A frame of GDI drawing into DirectDraw's primary surface (the movie player's closing text, a letter at a time): all its
// pixels, counted as rows.
extern void (*ddraw_gdi_frame)(const uint8_t *pixels, int width, int height, int stride);
static void flip_ddraw(const uint8_t *pixels, int width, int height, int stride) {
    for (int y = 0; y < height; y++) flips.hash = fnv(pixels + (size_t)y * stride, (size_t)width * 4, flips.hash);
    flips.rows += (uint32_t)height;
}
static int host_flips(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    gdi_window_drawn = flip_drawn;
    ddraw_gdi_frame = flip_ddraw;
    scene_live_state("flips", &flips, sizeof(flips));
    return 0;
}
static int host_flips_when(int addr, int idle, int c, int d) {
    (void)c, (void)d;
    if (nflip_whens == 4) return -1;
    flip_whens[nflip_whens].addr = (uint32_t)addr, flip_whens[nflip_whens].idle = idle;
    return ++nflip_whens;
}
static int host_flips_mask(int x0, int y0, int x1, int y1) {
    if (nflip_masks == 8) return -1;
    flip_masks[nflip_masks].x0 = x0, flip_masks[nflip_masks].y0 = y0, flip_masks[nflip_masks].x1 = x1, flip_masks[nflip_masks].y1 = y1;
    return ++nflip_masks;
}
// `iface_unregister ADDR`: the interface's panel removal (0x45d2e0, a thiscall method of no arguments, which only the
// diplomacy window's exit calls) made on the object at ADDR, which takes it out of the per-mode panel table (0x7ae7f0).
// `ea_frames ON HOLD`: from now on (ON 1) every flip of DirectDraw's primary surface (the EA movie player shows each frame
// so, eacontainer.c) adds the surface's rows to a hash, with the player's words that don't depend on the clock (the
// front end's player at 0x8cc254, its parameter block at +0x128 and the context it points at: flags, pixel format, size,
// frame count, state; the frame's place, mode, failures, sound format, the sound buffer's size and kind), written at every
// snap as the region `eaframes` (the hash and the number of frames). With HOLD, the movie thread waits in the HOLDth flip
// until a stop is asked (the state word 4, as the front end's Escape sets it; at most 20 s), so a stop lands after a known
// frame. `ea_frames 0` stops counting. A frame the player drops (more than 2 frames behind the sound) changes the hash, so
// this suits machines that keep up.
extern void (*ddraw_flip_frame)(const uint8_t *bits, int width_bytes, int height, int pitch);
static struct {
    uint32_t hash, frames;
} ea_frames = {2166136261u, 0};
static uint32_t ea_frames_hold;
static void ea_frame_drawn(const uint8_t *bits, int width_bytes, int height, int pitch) {
    for (int y = 0; y < height; y++) ea_frames.hash = fnv(bits + (size_t)y * (size_t)pitch, (size_t)width_bytes, ea_frames.hash);
    ea_frames.frames++;
    uint8_t *e = *(uint8_t **)game_at(0x8cc254);
    volatile uint8_t *p = e ? e + 0x128 : NULL, *c = p ? *(uint8_t *volatile *)p : NULL;
    if (p && c) {
        static const uint16_t pw[][2] = {{0x4, 0xc}, {0x2c, 0x4c}, {0x60, 0x80}, {0x90, 0x94}, {0x98, 0x9c}};
        static const uint16_t cw[][2] = {{0x4, 0x1c}, {0x2c, 0x64}, {0x364, 0x36c}, {0x3bc, 0x3d8}};
        for (size_t i = 0; i < sizeof pw / sizeof pw[0]; i++)
            ea_frames.hash = fnv((const uint8_t *)p + pw[i][0], pw[i][1] - pw[i][0], ea_frames.hash);
        for (size_t i = 0; i < sizeof cw / sizeof cw[0]; i++)
            ea_frames.hash = fnv((const uint8_t *)c + cw[i][0], cw[i][1] - cw[i][0], ea_frames.hash);
        if (ea_frames_hold && ea_frames.frames == ea_frames_hold)
            for (int i = 0; i < 2000 && *(volatile int32_t *)(p + 0x98) != 4; i++) SDL_Delay(10);
    }
}
static int host_ea_frames(int on, int hold, int c, int d) {
    (void)c, (void)d;
    ea_frames_hold = (uint32_t)(hold > 0 ? hold : 0);
    ea_frames.frames = 0;
    ddraw_flip_frame = on ? ea_frame_drawn : NULL;
    scene_live_state("eaframes", &ea_frames, sizeof(ea_frames));
    return 0;
}
static int host_iface_unregister(int addr, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    ((void(__attribute__((thiscall)) *)(void *))game_at(0x45d2e0))(game_at((uint32_t)addr));
    return 0;
}
// ---- Steps for the unit renderer (src/engine/vehdraw.c) ----
// `vd_byte off value`: byte `off` of the newest unit set (its facing is byte 0x29, -1 for none).
static int vd_byte(int off, int value, int c, int d) {
    (void)c, (void)d;
    if (*game_veh_count < 1 || off < 0 || off >= (int)sizeof(struct veh)) return -1;
    ((uint8_t *)&game_vehs[*game_veh_count - 1])[off] = (uint8_t)value;
    return 0;
}
static uint32_t vd_fnv(uint32_t h, const void *p, size_t n) {
    for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 16777619u;
    return h;
}
// The Console's Buffer, where the vd_ draws go (at (200, 200)).
static struct game_buffer *vd_buffer(void) {
    uint8_t *mw = game_at(0x9156b0);
    return (struct game_buffer *)(mw + *(int32_t *)(*(uint8_t **)mw + 4) + 0x444);
}
// A hash of what a draw leaves: the pixels of the Buffer from (100, 100) to (360, 360), the map's Model (0x8cc828; its fields
// apart from its heap pointers, and the blocks of the part slots in use), the camera's and the light's globals and the clock.
// The parts are printed too.
static int vd_hash(const char *what) {
    struct game_buffer *b = vd_buffer();
    uint8_t *px = b->bits ? b->bits : b->base;
    uint32_t hp = 2166136261u, hm = 2166136261u, hg = 2166136261u;
    int h = b->neg_height < 0 ? -b->neg_height : b->neg_height;
    if (px && b->pitch > 0)
        for (int y = 100; y < 360 && y < h; y++) hp = vd_fnv(hp, px + (size_t)y * (size_t)b->pitch + 100, b->width > 360 ? 260 : 0);
    uint8_t *m = game_at(0x8cc828);
    for (int off = 0; off < 0x13d0; off += 4) {
        // Heap pointers, which differ between the modes' heaps: the second word of each of 200 pairs from 0x10c, the part
        // slots' and 200 more from 0x10ac.
        if ((off >= 0x110 && off < 0x74c && !(off & 7)) || (off >= 0x74c && off < 0x74c + 200 * 12) ||
            (off >= 0x10ac && off < 0x13cc))
            continue;
        hm = vd_fnv(hm, m + off, 4);
    }
    void *const *slots = (void *const *)(m + 0x74c);
    static const size_t sizes[3] = {1, 12, 36};
    int parts = *(int32_t *)(m + 0x13cc);  // the slots past the parts in use hold stale heap bytes
    for (int i = 0; i < 600 && i < 3 * parts; i++)
        if (slots[i]) hm = vd_fnv(hm, slots[i], sizes[i % 3]);
    static const uint32_t globals[][2] = {{0x8cc820, 4}, {0x8cc258, 12}, {0x8cdcf8, 4}, {0x8cc268, 0x2c}, {0x8cdd00, 12},
                                          {0x8cc888, 24}, {0x8cdbf4, 4}, {0x8e9f50, 4}};
    for (size_t i = 0; i < sizeof globals / sizeof globals[0]; i++) hg = vd_fnv(hg, game_at(globals[i][0]), globals[i][1]);
    fprintf(stderr, "chiron: script: %s: pixels %08x model %08x globals %08x\n", what, hp, hm, hg);
    return (int)(hp ^ hm * 3 ^ hg * 7);
}
// The hashed square of the Buffer cleared to colour 0 before a draw, so that only the unit is in it.
static void vd_clear(void) {
    struct game_buffer *b = vd_buffer();
    uint8_t *px = b->bits ? b->bits : b->base;
    int h = b->neg_height < 0 ? -b->neg_height : b->neg_height;
    if (px && b->width > 360 && b->pitch > 0)
        for (int y = 100; y < 360 && y < h; y++) memset(px + (size_t)y * (size_t)b->pitch + 100, 0, 260);
}
// `vd_move facing steps step zoom`: the move animation's camera (0x4bfe00, flags 2) for the newest unit around its square, then
// its mid-move draw (0x4c0f50) at `step` into the Console's Buffer at (200, 200). It answers vd_hash's hash: the map is drawn
// over before a snap would see it, so the modes' logs are compared.
static int vd_move(int facing, int steps, int step, int zoom) {
    int veh = *game_veh_count - 1;
    *game_veh_lift_x = game_vehs[veh].x, *game_veh_lift_y = game_vehs[veh].y;
    ((void (*)(int, int, int, int))game_at(0x4bfe00))(veh, facing, steps, 2);
    vd_clear();
    ((void (*)(void *, int, int, int, int))game_at(0x4c0f50))(vd_buffer(), 200, 200, step, zoom);
    return vd_hash("vd_move");
}
// `vd_turn facing speed step zoom`: the turn before a move (0x4bf8d0, flags 2) of the newest unit on its square to `facing`, at
// `speed`, then a frame of it (0x4bfc70) at `step`, answered as vd_move's (the frame count the turn answers is logged).
static int vd_turn(int facing, int speed, int step, int zoom) {
    int veh = *game_veh_count - 1;
    *game_veh_lift_x = game_vehs[veh].x, *game_veh_lift_y = game_vehs[veh].y;
    int frames = ((int (*)(int, int, int, int))game_at(0x4bf8d0))(veh, facing, speed, 2);
    fprintf(stderr, "chiron: script: vd_turn: %d frames\n", frames);
    vd_clear();
    ((void (*)(void *, int, int, int, int))game_at(0x4bfc70))(vd_buffer(), 200, 200, step, zoom);
    return vd_hash("vd_turn");
}
// `vd_stand flags zoom tilt`: the newest unit's standing draw (0x4c12a0) into the Console's Buffer at (200, 200), answered as
// vd_move's.
static int vd_stand(int flags, int zoom, int tilt, int d) {
    (void)d;
    vd_clear();
    ((void (*)(void *, int, int, int, int, int, int))game_at(0x4c12a0))(vd_buffer(), *game_veh_count - 1, 200, 200, flags, zoom,
                                                                       tilt);
    return vd_hash("vd_stand");
}
// `vd_own flags num den tilt`: the newest unit's third standing draw (0x4c1740, which nothing calls) into the Console's Buffer
// at (200, 200), scaled num / den. Its hash (vd_hash's) is logged and folded into a state region `vd_own` (with the draw's own
// Buffer 0x8cc298, which it sets up once), so that every later snap carries it.
static int vd_own(int flags, int num, int den, int tilt) {
    static uint32_t h[2];
    vd_clear();
    ((void (*)(void *, int, int, int, int, int, int, int))game_at(0x4c1740))(vd_buffer(), *game_veh_count - 1, 200, 200, flags,
                                                                            num, den, tilt);
    h[0] = h[0] * 0x01000193u ^ (uint32_t)vd_hash("vd_own");
    h[1] = buffer_hash((const struct game_buffer *)game_at(0x8cc298));
    scene_live_state("vd_own", h, sizeof h);
    return (int)h[0];
}
// ---- Steps for the map's animations (src/engine/vehanim.c) ----
// A unit by number, a negative one counting back from the newest (-1 the newest).
static int anim_veh(int v) { return v < 0 ? *game_veh_count + v : v; }
// `scoot veh dir flags`: the move animation (veh_scoot, 0x55a150, by the game's address) of unit `veh` from its square towards
// direction `dir` (8 or more: modulo 8, the moving square left at the start), with veh_scoot's flags (1 the turn alone, 0x4000
// the squares redrawn and the facing set). The unit stays where it is.
static int anim_scoot(int veh, int dir, int flags, int d) {
    (void)d;
    veh = anim_veh(veh);
    if (veh < 0 || veh >= *game_veh_count) return -1;
    ((void (*)(int, int, int, int, int))game_at(0x55a150))(veh, game_vehs[veh].x, game_vehs[veh].y, dir, flags);
    return game_vehs[veh].unk_29;
}
// `boom_units a b`: the battle's attacker and defender (0x689f28, 0x689f2c) that boom reads, as units (`anim_veh`; -1000
// for none).
static int anim_boom_units(int a, int b, int c, int d) {
    (void)c, (void)d;
    *game_veh_draw_att = a == -1000 ? -1 : anim_veh(a);
    *game_veh_draw_def = b == -1000 ? -1 : anim_veh(b);
    return 0;
}
// `cursor_at dx dy`: the player's map cursor (0x9392c0 and 0x939340, by the player's number at 0x9392b8) put on the square
// (dx, dy) from the first unit's without a redraw, so that its blink stays out of the way of a frame hash.
static int anim_cursor_at(int dx, int dy, int c, int d) {
    (void)c, (void)d;
    int pl = *(int32_t *)game_at(0x9392b8);
    *(int32_t *)game_at(0x9392c0 + 4 * (uint32_t)pl) = game_vehs[0].x + dx;
    *(int32_t *)game_at(0x939340 + 4 * (uint32_t)pl) = game_vehs[0].y + dy;
    return pl;
}
// `boom dx dy flags`: an explosion (boom, 0x504aa0, by the game's address) on the square (dx, dy) from the first unit's.
static int anim_boom(int dx, int dy, int flags, int d) {
    (void)d;
    return ((int (*)(int, int, int))game_at(0x504aa0))(game_vehs[0].x + dx, game_vehs[0].y + dy, flags);
}
// `draw_tile WHICH dx dy arg`: one of MapWin's square redraws (src/ui/mapwin.c) called by the game's address for the square
// (dx, dy) from the first unit's, after a scene has changed what stands there without a redraw (status_tile, status_stack):
// 0 the cdecl draw_tile (0x46af40, flag `arg`), 1 draw_tiles (0x46b140, flag `arg`), 2 draw_tile_fixup (0x46af90; arg bit 0
// `wide`, the rest the flag), 3 draw_tile_fixup_2 (0x46b040; the second square three squares east, or none with arg bit 1; bit 0
// `wide`, arg >> 2 the flag), 4 the Console's method draw_tile (0x46a4a0, flag `arg`), 5 the Console's draw_cursor (0x46ad60), 6 the Console's
// main_caption (0x46fb10) with a text put in the game's string buffer (0x9b86a0), 7 the Console's on_redraw
// (0x46b1d0, the Win part's virtual slot).
static int host_draw_tile(int which, int dx, int dy, int arg) {
    int x = game_vehs[0].x + dx, y = game_vehs[0].y + dy;
    typedef void(__attribute__((thiscall)) * tile_method)(void *, int, int, int);
    typedef void(__attribute__((thiscall)) * cursor_method)(void *);
    switch (which) {
    case 0: ((void (*)(int, int, int))game_at(0x46af40))(x, y, arg); break;
    case 1: ((void (*)(int, int, int))game_at(0x46b140))(x, y, arg); break;
    case 2: ((void (*)(int, int, int, int))game_at(0x46af90))(x, y, arg & 1, arg >> 1); break;
    case 3:
        ((void (*)(int, int, int, int, int, int))game_at(0x46b040))(x, y, arg & 2 ? -1 : x + 6, y, arg & 1, arg >> 2);
        break;
    case 4: ((tile_method)game_at(0x46a4a0))(game_at(0x9156b0), x, y, arg); break;
    case 5: ((cursor_method)game_at(0x46ad60))(game_at(0x9156b0)); break;
    case 6:
        strcpy(game_at(0x9b86a0), "Caption of the scene");
        ((cursor_method)game_at(0x46fb10))(game_at(0x9156b0));
        break;
    case 7: ((cursor_method)game_at(0x46b1d0))((uint8_t *)game_at(0x9156b0) + 0x21a6c); break;
    default: return -1;
    }
    return 0;
}
// `mfile 0`: the game's mapped-file object (src/engine/fileutil.c) run through its life on a scratch file in the run's user
// folder, by the game's addresses: constructed; created at 300 bytes, filled, cut at 200 (finish), released and closed;
// opened for reading and writing and a byte changed, released; opened for reading, closed twice; a missing file opened. The
// object's fields (handles as unset, invalid or set), the answers and a hash of each view go into a state region `mfile`.
static uint32_t mfile_state[32];
static int mfile_n;
static void mfile_note(uint32_t v) {
    if (mfile_n < 32) mfile_state[mfile_n++] = v;
}
static uint32_t mfile_handle(void *h) { return !h ? 0 : h == (void *)-1 ? 1 : 2; }
static void mfile_fields(struct game_mfile *f) {
    mfile_note(f->view ? 1 : 0);
    mfile_note(mfile_handle(f->handle));
    mfile_note(f->mapping ? 1 : 0);
    mfile_note(f->size);
}
static uint32_t mfile_hash(const uint8_t *p, uint32_t n) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; p && i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static int host_mfile(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static const char name[] = "mfscene.tmp";
    struct game_mfile f;
    memset(&f, 0x5a, sizeof f);
    mfile_n = 0;
    game_mfile_ctor(&f);
    mfile_fields(&f);
    uint8_t *p = game_mfile_create(&f, name, 300, 1);
    mfile_note(p ? 1 : 0);
    mfile_fields(&f);
    mfile_note(mfile_hash(p, 300));
    if (p)
        for (int i = 0; i < 300; i++) p[i] = (uint8_t)(i * 7 + 3);
    game_mfile_finish(&f, p ? p + 200 : NULL);
    game_mfile_release(&f);
    mfile_fields(&f);
    game_mfile_close(&f);
    p = game_mfile_open_rw(&f, name, 0);
    mfile_note(p ? 1 : 0);
    mfile_fields(&f);
    mfile_note(mfile_hash(p, f.size));
    if (p) p[5] = 0xaa;
    game_mfile_release(&f);
    mfile_fields(&f);
    p = game_mfile_open(&f, name, 1);
    mfile_note(p ? 1 : 0);
    mfile_fields(&f);
    mfile_note(mfile_hash(p, f.size));
    game_mfile_close(&f);
    mfile_fields(&f);
    game_mfile_close(&f);
    mfile_fields(&f);
    p = game_mfile_open(&f, "mfscene.none", 1);
    mfile_note(p ? 1 : 0);
    mfile_fields(&f);
    scene_live_state("mfile", mfile_state, sizeof mfile_state);
    return mfile_n;
}
// `pal_cycle 0`: the Palette's colour cycles (src/engine/palette.c) set up and started on a scratch Palette by the game's
// addresses (the constructor 0x5fe2a0, init_cycle 0x5fe700, start_cycle 0x5fe8b0): refused ranges and ids, two cycles, one
// replaced, a start with no such cycle. The answers, each slot (id, range, a hash of the colours kept) and each slot's Time
// object (flags, whether it has a timer, callbacks, argument, delay, resolution) go into a state region `pal_cycle`; the
// Palette is then closed (0x5fe500), which stops and frees its cycles, within the step, so no cycle ever steps.
static uint32_t pal_state[64];
static int host_pal_cycle(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static struct palette pal __attribute__((aligned(16)));
    typedef int(__attribute__((thiscall)) * cyc_init)(void *, int, int, int, int);
    typedef int(__attribute__((thiscall)) * cyc_start)(void *, int);
    typedef void *(__attribute__((thiscall)) * pal_call)(void *);
    cyc_init init = (cyc_init)game_at(0x5fe700);
    cyc_start start = (cyc_start)game_at(0x5fe8b0);
    int n = 0;
    memset(pal_state, 0, sizeof pal_state);
    ((pal_call)game_at(0x5fe2a0))(&pal);
    pal_state[n++] = (uint32_t)init(&pal, -1, 20, 5, 100);
    pal_state[n++] = (uint32_t)init(&pal, 7, 5, 5, 100);
    pal_state[n++] = (uint32_t)init(&pal, 7, 240, 10, 100);
    pal_state[n++] = (uint32_t)init(&pal, 7, 20, 8, 150);
    pal_state[n++] = (uint32_t)init(&pal, 9, 0x130, 4, 60);
    pal_state[n++] = (uint32_t)init(&pal, 7, 30, 6, 90);
    pal_state[n++] = (uint32_t)start(&pal, 7);
    pal_state[n++] = (uint32_t)start(&pal, 8);
    for (int s = 0; s < 5; s++) {
        struct palette_cycle *cy = &pal.cycle[s];
        pal_state[n++] = (uint32_t)cy->id;
        pal_state[n++] = (uint32_t)cy->start | (uint32_t)cy->count << 8 | (cy->timer ? 1u << 16 : 0) | (cy->saved ? 1u << 17 : 0);
        uint32_t h = 2166136261u;
        for (int i = 0; cy->saved && i < cy->count * 4; i++) h = (h ^ ((uint8_t *)cy->saved)[i]) * 16777619u;
        pal_state[n++] = h;
        struct game_time *t = cy->timer;
        if (!t) continue;
        pal_state[n++] = t->flags | (t->id ? 0x80000000u : 0);
        pal_state[n++] = (uint32_t)((uintptr_t)t->cb ^ (uintptr_t)t->cb2);
        pal_state[n++] = (uint32_t)t->arg2 ^ (uint32_t)(uintptr_t)t->arg;
        pal_state[n++] = t->delay ^ (uint32_t)t->resolution << 20;
    }
    ((pal_call)game_at(0x5fe500))(&pal);
    scene_live_state("pal_cycle", pal_state, sizeof pal_state);
    return n;
}
// `model_life 0`: the Model's constructor (0x616da0) and close (0x617020), and CaviarData's constructor (0x616bc0) and
// close (0x616c60), which the game reaches only from window constructors, destructors and exit handlers, run on scratch
// objects by the game's addresses: a Model constructed, reset (its slots' blocks allocated), closed; a CaviarData
// constructed, loaded from AA.cvr (0x616bd0) and closed. The fields (pointers as set or not) go into a state region
// `model_life`.
static uint32_t model_life_state[24];
static int host_model_life(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    enum { M_SIZE = 0x13d0, M_SLOTS = 0x74c, M_COUNT = 0x13cc, M_DEPTH = 0x108, M_FLAGS = 4 };
    static uint8_t m[M_SIZE] __attribute__((aligned(16)));
    typedef void *(__attribute__((thiscall)) * call0)(void *);
    typedef int(__attribute__((thiscall)) * load_call)(void *, const char *);
    int n = 0;
    memset(model_life_state, 0, sizeof model_life_state);
    memset(m, 0x77, sizeof m);
    uint32_t *w = (uint32_t *)m;
    model_life_state[n++] = ((call0)game_at(0x616da0))(m) == m;
    uint32_t set = 0;
    for (int i = 0; i < 600; i++) set += *(uint32_t *)(m + M_SLOTS + 4 * i) != 0;
    model_life_state[n++] = set;
    model_life_state[n++] = w[0], model_life_state[n++] = w[M_DEPTH / 4], model_life_state[n++] = w[M_COUNT / 4];
    ((call0)game_at(0x616de0))(m);
    w[M_FLAGS / 4] |= 0x30;
    ((call0)game_at(0x617020))(m);
    set = 0;
    for (int i = 0; i < 600; i++) set += *(uint32_t *)(m + M_SLOTS + 4 * i) != 0;
    model_life_state[n++] = set;
    model_life_state[n++] = w[0], model_life_state[n++] = w[M_FLAGS / 4], model_life_state[n++] = w[M_COUNT / 4];
    int32_t cd[3] = {0x55, 0x55, 0x55};
    model_life_state[n++] = ((call0)game_at(0x616bc0))(cd) == cd;
    model_life_state[n++] = (uint32_t)cd[0], model_life_state[n++] = (uint32_t)cd[1], model_life_state[n++] = (uint32_t)cd[2];
    model_life_state[n++] = (uint32_t)((load_call)game_at(0x616bd0))(cd, "AA.cvr");
    model_life_state[n++] = (uint32_t)cd[1], model_life_state[n++] = cd[2] != 0;
    ((call0)game_at(0x616c60))(cd);
    model_life_state[n++] = (uint32_t)cd[1], model_life_state[n++] = (uint32_t)cd[2];
    scene_live_state("model_life", model_life_state, sizeof model_life_state);
    return n;
}
// `ri_spot K`: ReportIf's own left click in its panel (0x4a5f40, on ReportIf 0x885f38) at the middle of the K-th spot of the
// panel's spot list (+0x1e1bc), as no scene's click reaches it (the panel's tabs are buttons). Answers the spot's id.
static int host_ri_spot(int k, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    uint8_t *ri = game_at(0x885f38);
    struct game_spot *spot = (struct game_spot *)(ri + 0x1e1bc);
    if (k < 0 || k >= spot->count) return -1;
    const int32_t *r = spot->rects[k].rect;
    typedef void(__attribute__((thiscall)) * click_call)(void *, int, int);
    ((click_call)game_at(0x4a5f40))(ri, (r[0] + r[2]) / 2, (r[1] + r[3]) / 2);
    return spot->rects[k].id;
}
// `bw_call WHICH a b c`: one of the base screen's small methods (src/ui/basewin.c) the rest of the game calls, by the game's
// address on the screen (0x6a7628): 0 check_base(a) (0x41a7a0), 1 check_loc (0x41a7e0) of the square (a, b) from the screen's
// base with range c, 2 base_killed(a) (0x41a620), 3 focus (0x415dd0), 4 gov_activate (0x415f00, cdecl).
static int host_bw_call(int which, int a, int b, int c) {
    void *bw = game_at(0x6a7628);
    struct base *base = &game_bases[*(int32_t *)((uint8_t *)bw + 0x40b0c)];
    typedef void(__attribute__((thiscall)) * m0)(void *);
    typedef void(__attribute__((thiscall)) * m1)(void *, int);
    typedef void(__attribute__((thiscall)) * m3)(void *, int, int, int);
    switch (which) {
    case 0: ((m1)game_at(0x41a7a0))(bw, a); break;
    case 1: ((m3)game_at(0x41a7e0))(bw, base->x + a, base->y + b, c); break;
    case 2: ((m1)game_at(0x41a620))(bw, a); break;
    case 3: ((m0)game_at(0x415dd0))(bw); break;
    case 4: ((void (*)(void))game_at(0x415f00))(); break;
    default: return -1;
    }
    return *(int32_t *)((uint8_t *)bw + 0x40b0c);
}
// ---- Steps for the map's unit and base drawing (veh_draw, base_draw in src/engine/vehdraw.c) ----
// Each draw goes into the Console's Buffer at (MD_X, MD_Y), cleared first over the hashed box, by the game's address (so the
// mode's code runs), and its pixels, answer and globals are hashed into a slot of a state region `md_PASS` that snapcheck
// compares. The step changes the drawn unit's or base's fields for each draw and puts them back after.
enum { MD_X = 300, MD_Y = 300, MD_X0 = 150, MD_Y0 = 150, MD_X1 = 650, MD_Y1 = 550, MD_SLOTS = 2048 };
static uint32_t md_state[9][MD_SLOTS];
static int md_n;
static void md_clear(void) {
    struct game_buffer *b = vd_buffer();
    uint8_t *px = b->bits ? b->bits : b->base;
    int h = b->neg_height < 0 ? -b->neg_height : b->neg_height;
    if (px && b->width > MD_X1 && b->pitch > 0)
        for (int y = MD_Y0; y < MD_Y1 && y < h; y++) memset(px + (size_t)y * (size_t)b->pitch + MD_X0, 0, MD_X1 - MD_X0);
}
static void md_record(int pass, int answer) {
    struct game_buffer *b = vd_buffer();
    uint8_t *px = b->bits ? b->bits : b->base;
    int h = b->neg_height < 0 ? -b->neg_height : b->neg_height;
    uint32_t hp = vd_fnv(2166136261u, &answer, 4);
    if (px && b->width > MD_X1 && b->pitch > 0)
        for (int y = MD_Y0; y < MD_Y1 && y < h; y++) hp = vd_fnv(hp, px + (size_t)y * (size_t)b->pitch + MD_X0, MD_X1 - MD_X0);
    // The sprite scale, the fonts each draw took, the font caches' sizes, flags and order, the clock.
    static const uint32_t globals[][2] = {{0x696d18, 8}, {0x93fae0, 4}, {0x93fc24, 4}, {0x93fb88 + 0x78, 0x24},
                                          {0x93fae8 + 0x78, 0x24}, {0x8e9f50, 4}};
    for (size_t i = 0; i < sizeof globals / sizeof globals[0]; i++) hp = vd_fnv(hp, game_at(globals[i][0]), globals[i][1]);
    if (md_n < MD_SLOTS) md_state[pass][md_n] = hp;
    md_n++;
}
static int md_veh(int pass, int veh, int zoom, int flags, int c) {
    md_clear();
    int r = ((int (*)(void *, int, int, int, int, int, int))game_at(0x5594f0))(vd_buffer(), veh, MD_X, MD_Y, zoom, flags, c);
    md_record(pass, r);
    return r;
}
static int md_base(int pass, int base, int zoom, int flags) {
    md_clear();
    int r = ((int (*)(void *, int, int, int, int, int))game_at(0x55af20))(vd_buffer(), base, MD_X, MD_Y, zoom, flags);
    md_record(pass, r);
    return r;
}
static void md_publish(int pass) {
    static const char *names[9] = {"md_0", "md_1", "md_2", "md_3", "md_4", "md_5", "md_6", "md_7", "md_8"};
    fprintf(stderr, "chiron: script: md pass %d: %d draws\n", pass, md_n);
    // Each draw's hash also goes to md.txt in the user folder, to find a differing draw by its index.
    const char *dir = getenv("CHIRON_USER_DIR");
    char path[512];
    FILE *f = dir && snprintf(path, sizeof path, "%s/md.txt", dir) < (int)sizeof path ? fopen(path, "a") : NULL;
    if (f) {
        for (int i = 0; i < md_n && i < MD_SLOTS; i++) fprintf(f, "%d %d %08x\n", pass, i, md_state[pass][i]);
        fclose(f);
    }
    scene_live_state(names[pass], md_state[pass], sizeof md_state[pass]);
}
// `md_units PASS`: draws of the newest unit, made with its design and faction changed. Pass 0: each basic design (0..20) and
// each of faction 1's own as each faction, at zoom 0 with the stack flag and without. Pass 1: four designs (land, sea, air,
// native, a flat picture) at zooms -12..12 with every flag. Pass 2: its orders, damage and states, as the player's unit
// and another faction's, with the whole map shown or not, in the editor or not, as the moving unit or not.
static int md_units(int pass, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (pass < 0 || pass > 2 || *game_veh_count < 1) return -1;
    int veh = *game_veh_count - 1;
    struct veh *v = &game_vehs[veh], save = *v;
    uint32_t state_save = *game_state;
    uint8_t human_save = *game_human_factions;
    int32_t *hidden = game_at(0x689f30), hidden_save = *hidden;
    memset(md_state[pass], 0, sizeof md_state[pass]);
    md_n = 0;
    if (pass == 0) {
        int protos[64], n = 0;
        for (int p = 0; p <= 20; p++) protos[n++] = p;
        for (int p = 64; p < 128 && n < 64; p++)
            if (game_protos[p].name[0]) protos[n++] = p;
        for (int i = 0; i < n; i++)
            for (int f = 0; f < 8; f++) {
                v->proto = (int16_t)protos[i], v->faction = (uint8_t)f;
                md_veh(pass, veh, 0, 2, 0);
                md_veh(pass, veh, -4, 0x41, 0);
            }
    } else if (pass == 1) {
        static const int protos[] = {2, 13, 12, 8, 9, 10, 15, 17};
        static const int zooms[] = {-12, -9, -8, -4, 0, 6, 12};
        static const int flags[] = {0, 1, 2, 3, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x102, 0x108, 0x300, 0x400, 0x500,
                                    0x800, 0x900, 0x1000, 0x1002, 0x42, 0x82};
        for (size_t i = 0; i < sizeof protos / sizeof protos[0]; i++) {
            v->proto = (int16_t)protos[i];
            v->faction = (uint8_t)(protos[i] >= 8 && protos[i] <= 10 ? 0 : save.faction);
            for (size_t z = 0; z < sizeof zooms / sizeof zooms[0]; z++)
                for (size_t k = 0; k < sizeof flags / sizeof flags[0]; k++) md_veh(pass, veh, zooms[z], flags[k], (int)(k % 4));
        }
    } else {
        static const uint32_t states[] = {0, 0x4000, 0x1000200, 0x200, 0x40000, 0x60000, 0x8000000, 0x8000200, 0x40200};
        static const uint8_t orders[] = {0, 1, 2, 3, 5, 8, 0x10, 0x14, 0x19, 29, 30, 0xff};
        static const int damage[] = {0, 1, 3, 4, 6, 7, 9, 10, 11};
        int player = *game_current_faction;
        for (int who = 0; who < 3; who++) {  // the player's, another faction's, the other's probe team
            v->faction = (uint8_t)(who ? 2 : player);
            v->proto = (int16_t)(who == 2 ? 6 : save.proto);
            for (int g = 0; g < 4; g++) {
                *game_state = (state_save & ~0x10c0u) | (g & 1 ? 0x80u : 0) | (g & 2 ? 0x1040u : 0);
                *game_human_factions = (uint8_t)(g == 3 ? human_save & ~(1u << player) : human_save);
                for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
                    v->state = save.state & ~0x9064200u;
                    v->state |= states[i];
                    v->order_auto_type = (uint8_t)(i & 1 ? 0xa : 0xb);
                    v->status_icon = (uint8_t)"F1-[]aZ"[i % 7];
                    md_veh(pass, veh, 0, 2, 0);
                }
                v->state = save.state;
                for (size_t i = 0; i < sizeof orders / sizeof orders[0]; i++) {
                    v->order = orders[i];
                    md_veh(pass, veh, -2, 0, 0);
                }
                v->order = save.order;
                for (size_t i = 0; i < sizeof damage / sizeof damage[0]; i++) {
                    v->damage = (uint8_t)damage[i];
                    v->moves_spent = (uint8_t)(i & 1 ? 0 : 255);
                    md_veh(pass, veh, 2, 2, 0);
                }
                v->damage = save.damage, v->moves_spent = save.moves_spent;
            }
        }
        *game_state = state_save, *game_human_factions = human_save;
        *v = save;
        // The stack's pick: with each of its units the moving one (which the pick leaves out), as the player's or another
        // faction's, and with the drawn unit the active one, blinking or not.
        int top = veh;
        while (game_vehs[top].prev_in_stack >= 0) top = game_vehs[top].prev_in_stack;
        for (int f = 0; f < 2; f++) {
            v->faction = (uint8_t)(f ? 2 : save.faction);
            *hidden = -1;
            md_veh(pass, veh, 0, 3, 0);
            for (int u = top, n = 0; u >= 0 && n < 64; u = game_vehs[u].next_in_stack, n++) {
                *hidden = u;
                md_veh(pass, veh, 0, 3, 0);
                md_veh(pass, veh, 0, 1, 0);
            }
        }
        *hidden = -1;
        v->faction = save.faction;
        int32_t *sel = game_at(0x93928c), *blink_a = game_at(0x939288), *blink_b = game_at(0x939294);
        int32_t sel_save = *sel, a_save = *blink_a, b_save = *blink_b;
        for (int k = 0; k < 8; k++) {
            *sel = k & 1 ? veh : top;
            *blink_a = k & 2 ? 1 : 0, *blink_b = k & 4 ? 1 : 0;
            v->state = k == 7 ? save.state | 0x4000 : save.state & ~0x4200u;
            md_veh(pass, veh, 0, 3, 0);
        }
        *sel = sel_save, *blink_a = a_save, *blink_b = b_save;
    }
    *v = save;
    *game_state = state_save, *game_human_factions = human_save, *hidden = hidden_save;
    md_publish(pass);
    return 0;
}
// `md_bases PASS BASE SECOND`: draws of base BASE (-1 the newest, -2 the player's first; in region md_PASS, or md_PASS+3 with
// SECOND set) with its size, facilities, riot and founding faction changed (pass 3), at zooms
// -12..12 with every flag (pass 4), and its label's branches: a unit in it or next to it, a pact, the map revealed (pass 5).
static int md_bases(int pass, int base, int second, int d) {
    (void)d;
    if (base == -1) base = *game_base_count - 1;
    if (base == -2)
        for (base = 0; base < *game_base_count && game_bases[base].faction != *game_current_faction; base++) {}
    if (pass < 3 || pass > 5 || base < 0 || base >= *game_base_count) return -1;
    int region = pass + (second ? 3 : 0);
    struct base *b = &game_bases[base], save = *b;
    struct map_tile *t = &(*game_map)[*game_map_half_width * b->y + (b->x >> 1)];
    struct map_tile tsave = *t;
    int32_t cdf_save = game_secret_projects[5];
    uint32_t state_save = *game_state;
    int player = *game_current_faction;
    uint32_t pact_save = game_factions[b->faction].diplo_status[player], flags_save = game_factions[player].flags;
    memset(md_state[region], 0, sizeof md_state[region]);
    md_n = 0;
    if (pass == 3) {
        static const int pops[] = {1, 3, 4, 6, 7, 9, 10, 12, 15, 25, -1};
        for (size_t i = 0; i < sizeof pops / sizeof pops[0]; i++)
            for (int fac = 0; fac < 16; fac++) {
                b->pop_size = (int8_t)pops[i];
                memcpy(b->facilities_built, save.facilities_built, sizeof b->facilities_built);
                b->facilities_built[0] = (uint8_t)((b->facilities_built[0] & ~0x32u) | (fac & 1 ? 0x02 : 0) |
                                                   (fac & 2 ? 0x10 : 0) | (fac & 4 ? 0x20 : 0));
                b->state = fac & 8 ? save.state | 2 : save.state & ~2u;
                b->faction_former = (uint8_t)(fac & 8 ? (i % 3) : save.faction_former);
                md_base(region, base, 0, 0);
            }
        *b = save;
        for (int f = 0; f < 8; f++) {
            b->faction = (uint8_t)f, b->state |= 2;
            md_base(region, base, 0, 0);
            game_secret_projects[5] = base;
            md_base(region, base, 0, 0);
            game_secret_projects[5] = cdf_save;
        }
    } else if (pass == 4) {
        static const int zooms[] = {-12, -9, -8, -4, 0, 6, 12};
        static const int flags[] = {0, 8, 0x40, 0x100, 0x108, 0x200, 0x300, 0x800, 0x900, 0x840};
        for (size_t z = 0; z < sizeof zooms / sizeof zooms[0]; z++)
            for (size_t k = 0; k < sizeof flags / sizeof flags[0]; k++) md_base(region, base, zooms[z], flags[k]);
    } else {
        for (int g = 0; g < 32; g++) {
            *game_state = g & 1 ? state_save | 0x80 : state_save & ~0x80u;
            game_factions[b->faction].diplo_status[player] = g & 2 ? pact_save | 1 : pact_save & ~1u;
            game_factions[player].flags = g & 4 ? flags_save | 0x200 : flags_save & ~0x200u;
            t->bits = g & 8 ? tsave.bits | MAP_UNIT : tsave.bits & ~(uint32_t)MAP_UNIT;
            t->owner_site = (uint8_t)((tsave.owner_site & 0xf0) | (g & 16 ? player : 0xf));
            md_base(region, base, 0, 0);
            md_base(region, base, -6, 0);
        }
    }
    *b = save, *t = tsave;
    game_secret_projects[5] = cdf_save;
    *game_state = state_save;
    game_factions[save.faction].diplo_status[player] = pact_save, game_factions[player].flags = flags_save;
    md_publish(region);
    return 0;
}
// ---- The FLIC player (src/engine/flic.c) ----
// `flic_play NAME MODE KEY OFFSET` plays a movie frame by frame with a player of the host's own, by the game's addresses (so the
// mode's code runs), into the Console's Buffer at (FL_X, FL_Y), and hashes what each step leaves into a slot of the state region
// `flic` (and of flic.txt in the user folder): the step's answer, the pixels under the movie, the player's saved background and
// its fields (the file pointer only as set or not, the Palette without its serial number). NAME is the game's address of a file
// name, 1 to 7 that faction's leader portrait (its file name and ".flc", as the comm window builds it), or 0 for none. MODE bit 0
// loads it transparent; KEY and OFFSET go into the player after the load (which clears them). The target is filled with one
// pattern before the load (the background the player saves) and another after, so that a pixel taken from the background shows
// (and a third before the step's first record, since what the game left there differs between runs).
// The step plays the movie's frames and three more (past the ring frame), rewinding half-way, and asks a frame of a player that
// is not loaded before and after.
enum { FL_X = 120, FL_Y = 120, FL_MAX_W = 400, FL_MAX_H = 400, FL_SLOTS = 1024, FL_SIZE = 0xae4 };
static uint8_t fl_obj[FL_SIZE] __attribute__((aligned(8)));
static int fl_built, fl_n;
static uint32_t fl_state[FL_SLOTS];
static void fl_fill(int seed) {
    struct game_buffer *b = vd_buffer();
    uint8_t *px = b->bits ? b->bits : b->base;
    int h = b->neg_height < 0 ? -b->neg_height : b->neg_height;
    if (!px || b->pitch <= 0) return;
    for (int y = FL_Y; y < FL_Y + FL_MAX_H && y < h; y++)
        for (int x = FL_X; x < FL_X + FL_MAX_W && x < b->width; x++) px[(size_t)y * (size_t)b->pitch + x] = (uint8_t)(x * 7 + y * 13 + seed);
}
static void fl_record(int answer) {
    struct game_buffer *b = vd_buffer(), *back = (struct game_buffer *)(fl_obj + 4);
    uint8_t *px = b->bits ? b->bits : b->base;
    int h = b->neg_height < 0 ? -b->neg_height : b->neg_height;
    uint32_t hp = vd_fnv(2166136261u, &answer, 4);
    if (px && b->pitch > 0)
        for (int y = FL_Y; y < FL_Y + FL_MAX_H && y < h; y++)
            hp = vd_fnv(hp, px + (size_t)y * (size_t)b->pitch + FL_X, b->width > FL_X + FL_MAX_W ? FL_MAX_W : 0);
    uint8_t *bp = back->bits ? back->bits : back->base;
    int bh = back->neg_height < 0 ? -back->neg_height : back->neg_height;
    if (bp && back->pitch > 0)
        for (int y = 0; y < bh; y++) hp = vd_fnv(hp, bp + (size_t)y * (size_t)back->pitch, (size_t)back->width);
    int file = *(void **)(fl_obj + 0x5b8) != NULL;
    hp = vd_fnv(hp, &file, 4);
    hp = vd_fnv(hp, fl_obj, 1);                    // the key
    hp = vd_fnv(hp, fl_obj + 0x58c, 0x1c);         // the rectangle, size, offset
    hp = vd_fnv(hp, fl_obj + 0x5ac, 0xc);          // place, flags
    hp = vd_fnv(hp, fl_obj + 0x5bc, 0x400);        // the Palette's colours
    for (int s = 0; s < 5; s++) hp = vd_fnv(hp, fl_obj + 0x5bc + 0x404 + 16 * s, 4), hp = vd_fnv(hp, fl_obj + 0x5bc + 0x40c + 16 * s, 2);
    hp = vd_fnv(hp, fl_obj + 0xa10, FL_SIZE - 0xa10);  // the frame, the headers
    if (fl_n < FL_SLOTS) fl_state[fl_n] = hp;
    fl_n++;
}
static int flic_play(int name, int mode, int key, int offset) {
    typedef void(__attribute__((thiscall)) * fn0)(void *);
    typedef int(__attribute__((thiscall)) * fn_frame)(void *, int, int);
    typedef int(__attribute__((thiscall)) * fn_load)(void *, void *, const char *, int, int, int);
    // The target holds whatever the game last drew there (the map, the unit cursor's blink), which differs from run to run,
    // so it gets a pattern of its own before anything is recorded.
    fl_fill(0x33);
    if (!fl_built) ((fn0)game_at(0x629d60))(fl_obj), fl_built = 1, fl_record(0);  // the new player as built
    int start = fl_n;
    char file[64];
    const char *path = NULL;
    if (name >= 0x400000) {
        path = game_at((uint32_t)name);
    } else if (name > 0 && name < 8) {
        snprintf(file, sizeof file, "%s%s", game_faction_defs[name].filename, (const char *)game_at(0x683958));
        path = file;
    }
    ((fn0)game_at(0x629df0))(fl_obj);
    fl_record(((fn_frame)game_at(0x62a070))(fl_obj, FL_X, FL_Y));
    fl_fill(0);
    int r = ((fn_load)game_at(0x629e50))(fl_obj, vd_buffer(), path, FL_X, FL_Y, mode & 1);
    fl_record(r);
    if (!r) {
        fl_obj[0] = (uint8_t)key;
        *(int32_t *)(fl_obj + 0x5a4) = offset;
        fl_fill(0x55);
        int frames = *(uint16_t *)(fl_obj + 0xa1a);
        for (int i = 0; i < frames + 3; i++) {
            if (i == frames / 2) fl_record(((int(__attribute__((thiscall)) *)(void *))game_at(0x62a280))(fl_obj));
            fl_record(((fn_frame)game_at(0x62a070))(fl_obj, FL_X, FL_Y));
        }
        ((fn0)game_at(0x629df0))(fl_obj);
        fl_record(((fn_frame)game_at(0x62a070))(fl_obj, FL_X, FL_Y));
    }
    fprintf(stderr, "chiron: script: flic_play %s: load %d, %d steps\n", path ? path : "(none)", r, fl_n - start);
    const char *dir = getenv("CHIRON_USER_DIR");
    char out[512];
    FILE *f = dir && snprintf(out, sizeof out, "%s/flic.txt", dir) < (int)sizeof out ? fopen(out, "a") : NULL;
    if (f) {
        for (int i = start; i < fl_n && i < FL_SLOTS; i++) fprintf(f, "%s %d %08x\n", path ? path : "-", i, fl_state[i]);
        fclose(f);
    }
    scene_live_state("flic", fl_state, sizeof fl_state);
    return r;
}
// ---- The EA movie library (src/engine/eavideo.c, eacontainer.c) ----
// `eav_play N MODE`: plays the Nth movie of the movies folder (the .wve files sorted by name, case ignored) with a player of the
// host's own in its "direct buffer" mode (player flag 0x800: the frames go to two buffers of the host's, so no DirectDraw surface
// is needed), all by the game's addresses: the file opened and the first chunks read ahead (0x5cb050), the screen set up
// (stream_setup 0x5cbe30: the colour tables of the format given), then, without the play thread and its timing, the queues
// drained in turn: each queued sound chunk (decoded by the chunk reader, 0x5ca310, with eavideo.c's ADPCM decoder) hashed, each
// queued video chunk decoded by the frame pump (0x5cc940) and the buffers swapped (0x5cbbc0), and the next chunks read ahead
// (0x5ca970) until the end; then the file closed (0x5cae00) and the set-up let go (0x5cc710). MODE bit 0 makes the target 32-bit,
// bit 1 YUY2 (the overlay's path), bit 2 clears every frame's field bit (the 16-bit fast writer; ignored with bit 0, since the
// original's 32-bit decoder for it writes over its own frame), bit 3 the 5:5:5 format, bit 4 plays the movie
// whole with 0x5cb220 instead (one slot after the tables: the words that do not hang on the timing). Slot 0 of the region `eav` hashes the
// tables, then one slot per video frame (the buffer it went to, its pixels, the context without its pointers and the frame's
// size) and per sound chunk (its samples, bytes, video sequence and chunk number), folded into the last slot past the end; the
// slots also go to eav.txt in the user folder.
int path_to_host(const char *winpath, char *out, size_t outlen);
enum { EAV_SLOTS = 4096, EAV_MAX = 640 * 480 * 4 };
static uint8_t eav_target[2][EAV_MAX + 0x10000] __attribute__((aligned(16)));
static uint8_t eav_player[0x800] __attribute__((aligned(16))), eav_ctx[0x700] __attribute__((aligned(16)));
static uint32_t eav_state[EAV_SLOTS];
static int eav_n;
static void eav_slot(uint32_t h) {
    eav_state[eav_n < EAV_SLOTS ? eav_n : EAV_SLOTS - 1] ^= h;
    if (eav_n < EAV_SLOTS) eav_n++;
}
int scene_ea_codec(int seed, int rounds, int c, int d);  // codecstate.c
int scene_mci_life(int a, int b, int c, int d);         // lifestate.c
int scene_start_probe(int a, int b, int c, int d);      // startprobe.c
int scene_text_life(int a, int b, int c, int d);        // lifestate.c
int scene_widget_life(int a, int b, int c, int d);      // lifestate.c
int scene_class_life(int a, int b, int c, int d);       // lifestate.c
int scene_menu_life(int a, int b, int c, int d);        // lifestate.c
int scene_pump_life(int a, int b, int c, int d);        // lifestate.c
int scene_dd_life(int a, int b, int c, int d);          // lifestate.c
int scene_caviar_life(int a, int b, int c, int d);      // lifestate.c
int scene_net_open(int a, int b, int c, int d);         // lifestate.c
int scene_ddw_life(int a, int b, int c, int d);        // jackdd_life.c
int scene_pool_life(int a, int b, int c, int d);       // jackdd_life.c
int scene_cvr_life(int a, int b, int c, int d);        // cvrstate.c
int scene_jq_life(int a, int b, int c, int d);         // jackdd_life.c
int scene_vl_life(int a, int b, int c, int d);         // jackdd_life.c
int scene_sess_life(int a, int b, int c, int d);       // jacksess_life.c
int scene_vp_life(int a, int b, int c, int d);         // jackvideo_life.c
int scene_lobby_life(int a, int b, int c, int d);      // jacklobby_life.c
int scene_cursor_life(int a, int b, int c, int d);     // jacklobby_life.c
static int eav_cmp(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }
// A hash of the context without the words that hold heap addresses: the parameter block, the rings and their write
// positions, the queues' pointers, the sound thread, the frame's data pointer and the frame buffers.
static uint32_t eav_ctx_hash(uint32_t h) {
    uint8_t copy[0x660];
    memcpy(copy, eav_ctx, sizeof copy);
    static const uint32_t ptrs[] = {0x0, 0x1c, 0x20, 0x24, 0x28, 0x3b4, 0x5f8, 0x638, 0x63c, 0x640, 0x644, 0x648, 0x64c, 0x650};
    for (size_t i = 0; i < sizeof ptrs / sizeof ptrs[0]; i++) memset(copy + ptrs[i], 0, 4);
    for (int i = 0; i < 24; i++) memset(copy + 0x64 + 16 * i, 0, 4), memset(copy + 0x1e4 + 16 * i, 0, 4);
    return vd_fnv(h, copy + 4, sizeof copy - 4);
}
static int eav_play(int index, int mode, int c, int d) {
    (void)c, (void)d;
    char host[4096], *names[256];
    int n = 0;
    if (path_to_host("movies", host, sizeof host)) return -1;
    DIR *dir = opendir(host);
    struct dirent *e;
    while (dir && (e = readdir(dir)) && n < 256) {
        size_t l = strlen(e->d_name);
        if (l > 4 && !strcasecmp(e->d_name + l - 4, ".wve")) names[n++] = strdup(e->d_name);
    }
    if (dir) closedir(dir);
    qsort(names, (size_t)n, sizeof names[0], eav_cmp);
    char file[600];
    snprintf(file, sizeof file, "movies\\%s", index >= 0 && index < n ? names[index] : "");
    for (int i = 0; i < n; i++) free(names[i]);
    memset(eav_state, 0, sizeof eav_state);
    eav_n = 0;
    memset(eav_player, 0, sizeof eav_player);
    memset(eav_ctx, 0, sizeof eav_ctx);
    memset(eav_target, 0x5a, sizeof eav_target);
    uint8_t *pl = eav_player, *cx = eav_ctx;
    memcpy(eav_ctx, &pl, 4);
    memcpy(eav_player, &cx, 4);
    int32_t *fmt = (int32_t *)(eav_player + 0x2c);
    int wide = mode & 1;
    uint32_t masks[3] = {wide ? 0xff0000 : mode & 8 ? 0x7c00 : 0xf800, wide ? 0xff00 : mode & 8 ? 0x3e0 : 0x7e0, wide ? 0xff : 0x1f};
    typedef int __attribute__((fastcall)) (*bits_fn)(uint32_t);
    for (int i = 0; i < 3; i++) {
        fmt[i] = ((bits_fn)game_at(0x5cc430))(masks[i]);
        fmt[3 + i] = __builtin_ctz(masks[i]);
    }
    fmt[6] = (int32_t)(masks[0] | masks[1] | masks[2]);
    fmt[7] = wide ? 32 : mode & 8 ? 15 : 16;
    *(uint32_t *)(eav_player + 4) = 0x800 | (wide ? 0x40 : 0);
    uint8_t *t0 = eav_target[0], *t1 = eav_target[1];
    memcpy(eav_player + 0x4c, &t0, 4);
    memcpy(eav_player + 0x50, &t1, 4);
    typedef int __attribute__((fastcall)) (*open_fn)(const char *, void *);
    typedef int __attribute__((fastcall)) (*ctx_fn)(void *);
    typedef void __attribute__((fastcall)) (*frame_fn)(void *, void *);
    if (((open_fn)game_at(0x5cb050))(file, eav_ctx)) {
        fprintf(stderr, "chiron: script: eav_play %s: the file does not open\n", file);
        return -1;
    }
    ((ctx_fn)game_at(0x5cbe30))(eav_ctx);
    *(uint32_t *)(eav_ctx + 0x4c) = mode & 2 ? 2 : 1;
    eav_slot(vd_fnv(2166136261u, game_at(0x9c5000), 0x9c9ac8 - 0x9c5000));
    int frames = 0, sounds = 0;
    volatile int32_t *w = (volatile int32_t *)eav_ctx;
    if (mode & 16) {
        // The whole-movie play (0x5cb220) on this thread, paced on the sound thread's made-up clock: only what does not
        // hang on the timing is hashed (the state word, whether the sound buffer is still held, the end-of-file word).
        ((ctx_fn)game_at(0x5cb220))(eav_player);
        int32_t words[3] = {*(int32_t *)(eav_player + 0x98), *(void **)(eav_player + 0x5c) != NULL, w[0x398 / 4]};
        eav_slot(vd_fnv(2166136261u, words, sizeof words));
        ((ctx_fn)game_at(0x5cae00))(eav_ctx);
        ((ctx_fn)game_at(0x5ce450))(eav_ctx);
        ((ctx_fn)game_at(0x5cc710))(eav_ctx);
        fprintf(stderr, "chiron: script: eav_play %s whole: state %d, eof %d\n", file, words[0], words[2]);
        scene_live_state("eav", eav_state, sizeof eav_state);
        return 0;
    }
    for (int pass = 0; pass < 200000; pass++) {
        int busy = 0;
        int32_t *srec;
        while ((srec = (int32_t *)(eav_ctx + 0x64 + w[0x370 / 4] % 24 * 16))[0]) {
            uint32_t bytes = (uint32_t)srec[1] < 0x40000 ? (uint32_t)srec[1] : 0x40000;
            uint32_t hp = vd_fnv(2166136261u, (const void *)(uintptr_t)srec[0], bytes);
            eav_slot(vd_fnv(hp, srec + 1, 12));
            srec[0] = srec[1] = 0;
            w[0x370 / 4]++, w[0x384 / 4]--;
            sounds++, busy = 1;
        }
        int32_t *rec = (int32_t *)(eav_ctx + 0x1e4 + w[0x378 / 4] % 24 * 16);
        if (rec[0]) {
            uint8_t *body = (uint8_t *)(uintptr_t)rec[0];
            if (mode & 4 && !wide && rec[3] == 4) body[7] &= ~2;
            uint8_t *target = *(uint8_t **)(eav_player + 0x4c);
            ((frame_fn)game_at(0x5cc940))(eav_ctx, rec);
            int fw = *(int32_t *)(eav_player + 0x64), fh = *(int32_t *)(eav_player + 0x60);
            size_t px = fw > 0 && fh > 0 && fw <= 640 && fh <= 480 ? (size_t)fw * (size_t)fh * (wide ? 4 : 2) + 64 : 64;
            int which = target == eav_target[1];
            uint32_t hp = vd_fnv(2166136261u, &which, sizeof which);
            hp = vd_fnv(hp, target, px);
            hp = eav_ctx_hash(hp);
            hp = vd_fnv(hp, eav_player + 0x60, 0x20);
            eav_slot(hp);
            rec[0] = rec[1] = 0;
            w[0x378 / 4]++, w[0x380 / 4]--;
            ((ctx_fn)game_at(0x5cbbc0))(eav_ctx);
            frames++, busy = 1;
        }
        ((ctx_fn)game_at(0x5ca970))(eav_ctx);
        if (!busy && w[0x3a0 / 4] == -1 && !rec[0] && !((int32_t *)(eav_ctx + 0x64 + w[0x370 / 4] % 24 * 16))[0]) break;
    }
    // The YUY2 mode's overlay is the host's buffer: back to mode 1, or the teardown hides an overlay that isn't there.
    *(uint32_t *)(eav_ctx + 0x4c) = 1;
    ((ctx_fn)game_at(0x5cae00))(eav_ctx);
    ((ctx_fn)game_at(0x5ce450))(eav_ctx);
    ((ctx_fn)game_at(0x5cc710))(eav_ctx);
    // A last slot: the context and the parameter block as the clean-up leaves them, each pointer as whether it is set.
    {
        uint8_t cc[0x660], pp[0x7b4];
        memcpy(cc, eav_ctx, sizeof cc);
        memcpy(pp, eav_player, sizeof pp);
        static const uint32_t cptr[] = {0x0, 0x1c, 0x20, 0x24, 0x28, 0x3b4, 0x5f8, 0x638, 0x63c, 0x640, 0x644, 0x648, 0x64c, 0x650};
        static const uint32_t pptr[] = {0x0, 0x1c, 0x20, 0x24, 0x28, 0x4c, 0x50, 0x54, 0x58, 0x5c, 0x9c, 0xa0, 0xa8, 0xac, 0xb0};
        uint32_t v;
        for (size_t i = 0; i < sizeof cptr / sizeof cptr[0]; i++) memcpy(&v, cc + cptr[i], 4), v = v != 0, memcpy(cc + cptr[i], &v, 4);
        for (int i = 0; i < 48; i++) memcpy(&v, cc + 0x64 + 16 * i, 4), v = v != 0, memcpy(cc + 0x64 + 16 * i, &v, 4);
        for (size_t i = 0; i < sizeof pptr / sizeof pptr[0]; i++) memcpy(&v, pp + pptr[i], 4), v = v != 0, memcpy(pp + pptr[i], &v, 4);
        eav_slot(vd_fnv(vd_fnv(2166136261u, cc, sizeof cc), pp, sizeof pp));
    }
    fprintf(stderr, "chiron: script: eav_play %s mode %d: %d frames, %d sound chunks\n", file, mode, frames, sounds);
    const char *udir = getenv("CHIRON_USER_DIR");
    char out[512];
    FILE *f = udir && snprintf(out, sizeof out, "%s/eav.txt", udir) < (int)sizeof out ? fopen(out, "a") : NULL;
    if (f) {
        for (int i = 0; i < eav_n; i++) fprintf(f, "%s %d %d %08x\n", file, mode, i, eav_state[i]);
        fclose(f);
    }
    scene_live_state("eav", eav_state, sizeof eav_state);
    return frames;
}
// `menu ID`: a menu command given as the menu bar gives it, through the main menu's callback (Console menu_daemon,
// 0x51d720, which passes it to menu_proc), for the commands whose menu lines a scene cannot easily reach.
// `cursor_state`: the mouse cursor as the host's USER32 has it (the id of the system cursor set, a bitmap
// cursor's size and hot spot, and the ShowCursor count), put in a region `cursor` written at every later snap, so
// that the cursor a window asks for (winplumb.c's update_cursor, which no frame shows) is compared.
extern int32_t user32_cursor_info[2];
static int host_cursor_state(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    scene_live_state("cursor", user32_cursor_info, sizeof(user32_cursor_info));
    return 0;
}
// `win_pixels ADDR`: the pixels of a GraphicWin's Buffer (the window object at the game's address ADDR, its Buffer at 0x444) put in a
// region `win_pixels` written at every later snap, for a window whose drawing no snap sees (the network debug window, whose parent
// the Console window is never shown, debugwin.scene).
static int host_win_pixels(int a, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    const struct game_buffer *buf = (const struct game_buffer *)((uint8_t *)game_at((uint32_t)a) + 0x444);
    int rows = buf->neg_height < 0 ? -buf->neg_height : buf->neg_height;
    scene_live_state("win_pixels", buf->bits, buf->bits ? (size_t)buf->pitch * (size_t)rows : 0);
    return 0;
}
// `gw_call WHICH a b c`: methods that no game path reaches, called by the game's addresses on the network debug window
// (0x9b22f0, whose Buffer `win_pixels` hashes). GraphicWin's (graphicwin.c): 0 the window given a sprite frame (flag
// 0x20000000) and the frame defaults handed to every framed window (0x5d6f50), then redrawn (0x5d5a70, which lays the frame
// over with 0x5d6ac0); 1 the frame laid over again clipped to the screen rectangle (a, b)-(a+100, b+100); 2 the frame flag
// taken off again; 3 WM_SIZE (0x5d6210) with type a and size (b, c) (`win_pixels` must be run again after it, since the
// Buffer is made again); 4 WM_SETCURSOR (0x5d6330) with (a, b, c); 5 the rectangles set again (0x5d63e0), first with a frame
// given for the call (four scratch Buffers for its strips, whose sizes and pixels are hashed), then after the inner and outer
// ones are spoilt; 6 a PCX loaded into the Buffer (0x5d5500: ac_logo_sm.pcx, colours from a for b). The Buffer's, each
// on a Buffer first filled with one colour: 7 the vertical text writer (0x5db450, text.c) at x a in a rectangle b high (c 1
// one letter, 2 no rectangle); 8 the shaded polygon (0x5deb20, bufshape.c) of shape a, shades plus b, flag c; 9 the pie
// (0x5defe0, bufshape.c), part a of b, shadow c deep; 10 the picture methods (0x5d7a10, 0x5d7a30, 0x5d7ae0, bufimg.c),
// colours from a for b. Each call adds a hash of the answer, the window's rectangles, flags and frame fields (as set or not)
// and its Buffer's pixels and size to slot WHICH of a state region `gw`.
static uint32_t gw_state[11];
static int host_gw_call(int which, int a, int b, int c) {
    uint8_t *w = game_at(0x9b22f0);
    struct game_win *win = (struct game_win *)w;
    typedef int(__attribute__((thiscall)) * c0)(void *);
    typedef int(__attribute__((thiscall)) * c1)(void *, const int32_t *);
    typedef int(__attribute__((thiscall)) * c3)(void *, int, int, int);
    typedef int(__attribute__((thiscall)) * c4)(void *, const char *, void *, int, int);
    int answer = 0;
    // The drawing calls start from a Buffer filled with one colour, since the window's Time redraws it every second at a
    // phase that differs between runs.
    if (which >= 7) ((int(__attribute__((thiscall)) *)(void *, int))game_at(0x5dfb50))(w + 0x444, 0xf0);
    switch (which) {
    case 0:
        win->flags |= 0x20000000;
        ((c0)game_at(0x5d6f50))(NULL);
        ((c0)game_at(0x5d5a70))(w);
        break;
    case 1: {
        int32_t r[4] = {a, b, a + 100, b + 100};
        ((c1)game_at(0x5d6ac0))(w, r);
        break;
    }
    case 2:
        win->flags &= ~0x20000000u;
        break;
    case 3:
        ((c3)game_at(0x5d6210))(w, a, b, c);
        break;
    case 4:
        answer = ((c3)game_at(0x5d6330))(w, a, b, c);
        break;
    case 5: {
        // set_rects does something only for a window with a frame: for the call the window is given one (flag 2 of its
        // second word) with four scratch Buffers for the frame's strips, whose sizes and pixels make the answer; then
        // the inner and outer rectangles are spoilt and the rectangles set again without the frame.
        static uint8_t strips[4][sizeof(struct game_buffer)] __attribute__((aligned(16)));
        void **slots[4] = {&win->nc_buf_b4, &win->nc_buf_b8, &win->nc_buf_bc, &win->nc_buf_c0};
        void *saved[4];
        uint32_t flags2 = win->flags2;
        for (int k = 0; k < 4; k++) {
            memset(strips[k], 0, sizeof strips[k]);
            ((c0)game_at(0x5d7210))(strips[k]);
            saved[k] = *slots[k], *slots[k] = strips[k];
        }
        win->flags2 |= 2;
        ((c0)game_at(0x5d63e0))(w);
        win->flags2 = flags2;
        for (int k = 0; k < 4; k++) {
            const struct game_buffer *sb = (const struct game_buffer *)strips[k];
            int rows = sb->neg_height < 0 ? -sb->neg_height : sb->neg_height;
            answer = answer * 31 + sb->width * 1000 + rows;
            for (size_t i = 0; sb->bits && i < (size_t)sb->pitch * (size_t)rows; i++) answer = answer * 31 + ((const uint8_t *)sb->bits)[i];
            *slots[k] = saved[k];
            ((c0)game_at(0x5d7470))(strips[k]);
        }
        for (int i = 0; i < 4; i++) win->inner[i] = 77 + i, win->outer[i] = 99 - i;
        ((c0)game_at(0x5d63e0))(w);
        break;
    }
    case 6:
        answer = ((c4)game_at(0x5d5500))(w, "ac_logo_sm.pcx", NULL, a, b);
        break;
    case 7: {
        // The Buffer's vertical writer (0x5db450, text.c) on the debug window's Buffer: "Chiron" (or "W" when c is 1) down a
        // rectangle of height b at (a, 10).
        int32_t r[4] = {a, 10, a + 30, 10 + b};
        typedef int(__attribute__((thiscall)) * vert_fn)(void *, const char *, const int32_t *);
        answer = ((vert_fn)game_at(0x5db450))(w + 0x444, c == 1 ? "W" : "Chiron", c == 2 ? NULL : r);
        break;
    }
    case 8: {
        // The shaded polygon (0x5deb20, bufshape.c): shape a (with the shades plus b, the flag c), then the polygon's globals
        // (pointers from the pixels' base) and the x87 control word it leaves, which is put back afterwards.
        static const int32_t shapes[5][12] = {{20, 10, 120, 40, 40, 140},
                                              {10, 20, 130, 20, 110, 120, 30, 100},
                                              {-20, -10, 100, 5, 160, 80, 60, 170, 5, 90},
                                              {10, 50, 60, 50, 90, 50},
                                              {70, 30, 76, 31, 74, 200}};
        static const int counts[5] = {3, 4, 5, 3, 3};
        static const int32_t base_shades[5][6] = {{0, 200, 100}, {10, 250, 30, 128}, {0, 90, 255, 40, 180}, {5, 6, 7}, {0, 2000, 30000}};
        static int32_t shades[6];
        int k = a < 0 || a > 4 ? 0 : a;
        for (int i = 0; i < 6; i++) shades[i] = base_shades[k][i] + b;
        uint16_t cw0, cw1;
        __asm__ volatile("fnstcw %0" : "=m"(cw0));
        typedef int(__attribute__((thiscall)) * poly_fn)(void *, const int32_t *, const int32_t *, int, int, int);
        answer = ((poly_fn)game_at(0x5deb20))(w + 0x444, shapes[k], shades, counts[k], 0x77, c);
        __asm__ volatile("fnstcw %0" : "=m"(cw1));
        __asm__ volatile("fldcw %0" : : "m"(cw0));
        int32_t base = *(int32_t *)game_at(0x9b3a00);
        answer ^= cw1 << 8;
        for (uint32_t g = 0x9b37d0; g < 0x9b37d8; g += 4) answer = answer * 31 + *(int32_t *)game_at(g);
        for (uint32_t g = 0x9b39c0; g < 0x9b3a4c; g += 4) {
            int32_t v = *(int32_t *)game_at(g);
            if (g == 0x9b3a00 || g == 0x9b3a10) continue;  // the base, and another fill's word (0x9b3a10) in the block
            if (g == 0x9b3a24 || g == 0x9b39f4 || g == 0x9b3a48) {
                // Row pointers, from the pixels' base; one left from an earlier Buffer (a flat polygon draws no rows, and
                // its unlock clears the base) only as far.
                v -= base;
                if ((uint32_t)v >= 0x100000) v = -1;
            }
            answer = answer * 31 + v;
        }
        break;
    }
    case 9: {
        // The pie (0x5defe0, bufshape.c): part a of b in the rectangle (10, 20)-(130, 100), the shadow c deep, colours 0x30
        // and 0x60; the rectangle must come back as it was, and the control word is put back afterwards.
        int32_t r[4] = {10, 20, 130, 100};
        uint16_t cw0;
        __asm__ volatile("fnstcw %0" : "=m"(cw0));
        typedef int(__attribute__((thiscall)) * pie_fn)(void *, int32_t *, int, int, int, int, int, int);
        answer = ((pie_fn)game_at(0x5defe0))(w + 0x444, r, 0x30, 0x60, a, b, c, 0);
        __asm__ volatile("fldcw %0" : : "m"(cw0));
        answer = answer * 31 + r[0] + r[1] * 7 + r[2] * 13 + r[3] * 17;
        break;
    }
    case 10: {
        // The Buffer's picture methods (0x5d7a10, 0x5d7a30, 0x5d7ae0, bufimg.c): a record holding a PCX
        // (ac_logo_sm.pcx, mapped by an mfile), one holding nothing and none, then the name, a missing one and none; the answers in turn.
        struct game_mfile f;
        game_mfile_ctor(&f);
        const char *name = "ac_logo_sm.pcx";
        uint32_t full[5] = {0, 0, 0, (uint32_t)(uintptr_t)game_mfile_open(&f, name, 0), f.size}, empty[5] = {0};
        typedef int(__attribute__((thiscall)) * pic_fn)(void *, const void *, int, int, int);
        void *buf = w + 0x444;
        answer = ((pic_fn)game_at(0x5d7a10))(buf, full, 0, 0, 0);
        answer = answer * 7 + ((pic_fn)game_at(0x5d7a10))(buf, empty, 0, 0, 0);
        answer = answer * 7 + ((pic_fn)game_at(0x5d7a10))(buf, NULL, 0, 0, 0);
        answer = answer * 7 + ((pic_fn)game_at(0x5d7ae0))(buf, full, 0, a, b);
        answer = answer * 7 + ((pic_fn)game_at(0x5d7ae0))(buf, empty, 0, a, b);
        answer = answer * 7 + ((pic_fn)game_at(0x5d7ae0))(buf, NULL, 0, a, b);
        answer = answer * 11 + ((pic_fn)game_at(0x5d7a30))(buf, name, 0, 0, 0);
        answer = answer * 11 + ((pic_fn)game_at(0x5d7a30))(buf, "nosuchfile.pcx", 0, 0, 0);
        answer = answer * 11 + ((pic_fn)game_at(0x5d7a30))(buf, NULL, 0, 0, 0);
        game_mfile_close(&f);
        break;
    }
    default:
        return 0;
    }
    uint32_t h = 2166136261u;
#define GW_MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    GW_MIX(answer), GW_MIX(win->flags);
    for (int i = 0; i < 4; i++) GW_MIX(win->inner[i]), GW_MIX(win->outer[i]);
    for (int k = 0; k < 15; k++) GW_MIX(*(uint32_t *)(w + 0x9cc + 4 * k) != 0);
    const struct game_buffer *buf = (const struct game_buffer *)(w + 0x444);
    int rows = buf->neg_height < 0 ? -buf->neg_height : buf->neg_height;
    GW_MIX(buf->width), GW_MIX(buf->neg_height);
    for (size_t i = 0; buf->bits && i < (size_t)buf->pitch * (size_t)rows; i++) GW_MIX(((const uint8_t *)buf->bits)[i]);
#undef GW_MIX
    if (which >= 0 && which < 11) gw_state[which] = gw_state[which] * 31 + h;  // a running hash, so every call counts
    {
        const char *udir = getenv("CHIRON_USER_DIR");
        char out[512];
        FILE *f = udir && snprintf(out, sizeof out, "%s/gw.txt", udir) < (int)sizeof out ? fopen(out, "a") : NULL;
        if (f) fprintf(f, "%d %d %d %d answer %d hash %08x\n", which, a, b, c, answer, h), fclose(f);
    }
    scene_live_state("gw", gw_state, sizeof gw_state);
    return answer;
}
// `life_cw 0`: functions the game reaches only at exit, as a dialog ends or not at all, run by the game's addresses on
// scratch objects built by their classes' constructors: the network debug window's close (0x5c98e0), destructor (0x5c9e00),
// deleting destructor (0x5c9e80) and Buffer-part thunk (0x5c9eb0) (debugwin.c); the number dialog's constructor (0x5c8da0),
// query slot (0x5c9410) and close (0x5c9330) (numdlg.c); GraphicWin's Buffer-part deleter (0x5d7160) and the Win method
// 0x5ec680 (graphicwin.c); the screen metrics (0x5efd00, winplumb.c; the words are put back after); the DirectDraw error
// text (0x5cf120) the sound helpers 0x5ce450, 0x5ce620 and 0x5ce2f0 (on a scratch context with made-up
// DirectSound objects) and the overlay functions 0x5cc860, 0x5cdad0 and 0x5cbae0 (on a made-up DirectDraw) (eacontainer.c); and the deleting destructor 0x5e3610 of the Buffer class's vtable
// 0x66fdbc (bufobj.c, on a Buffer from 0x5d7210). After each step a fingerprint of the object goes into a state region
// `life_cw` (and life_cw.txt in the user folder): every word that is small, negative or inside the image exactly, any other
// (a heap pointer) by whether it is set.
static uint32_t life_cw_state[64];
// A made-up COM object for life_cw: slot 2 (Release) counts its calls, in turn order (each call shifts the count).
static uint32_t life_com_releases;
static long __attribute__((stdcall)) life_com_release(void *self) {
    life_com_releases = life_com_releases * 3 + 1 + (uint32_t)((uintptr_t)self & 0xc) / 4;
    return 0;
}
static void *life_com_slots[3] = {NULL, NULL, (void *)life_com_release};
#define life_com_vtable life_com_slots

// A made-up DirectDraw for life_cw's overlay steps: three objects (the DirectDraw, a surface and its second interface)
// share one vtable whose slots used by the overlay code hash their arguments (blocks by content, objects by which one)
// into ddm_hash and answer ddm_res[slot / 4].
static uint32_t ddm_hash;
static long ddm_res[0x40];
static void **ddm_objs[3];
static void ddm_add(uint32_t v) { ddm_hash = (ddm_hash ^ v) * 16777619u; }
static void ddm_add_block(const void *p, size_t n) {
    for (size_t k = 0; k < n; k++) ddm_add(((const uint8_t *)p)[k]);
}
static uint32_t ddm_which(void *o) {
    for (uint32_t k = 0; k < 3; k++)
        if (o == &ddm_objs[k]) return k + 1;
    return 0x100;
}
#define DDM_STD __attribute__((stdcall))
static long DDM_STD ddm_qi(void *self, const void *iid, void **out) {
    ddm_add(0x10 + ddm_which(self)), ddm_add_block(iid, 16);
    if (ddm_res[0] == 0) *out = &ddm_objs[2];
    return ddm_res[0];
}
static long DDM_STD ddm_release(void *self) { return ddm_add(0x20 + ddm_which(self)), 0; }
static long DDM_STD ddm_create(void *self, const uint32_t *desc, void **out, void *outer) {
    ddm_add(0x30 + ddm_which(self)), ddm_add_block(desc, 0x6c), ddm_add((uint32_t)(uintptr_t)outer);
    if (ddm_res[6] == 0) *out = &ddm_objs[1];
    return ddm_res[6];
}
static long DDM_STD ddm_restore(void *self) { return ddm_add(0x40 + ddm_which(self)), ddm_res[0x6c / 4]; }
static long DDM_STD ddm_set_key(void *self, uint32_t flags, const uint32_t *key) {
    ddm_add(0x50 + ddm_which(self)), ddm_add(flags), ddm_add_block(key, 8);
    return ddm_res[0x74 / 4];
}
static long DDM_STD ddm_update(void *self, const int32_t *src, void *dest, const int32_t *dst, uint32_t flags,
                               const uint32_t *fx) {
    ddm_add(0x60 + ddm_which(self)), ddm_add_block(src, 16), ddm_add(ddm_which(dest)), ddm_add_block(dst, 16);
    ddm_add(flags), ddm_add_block(fx, 0x38);
    return ddm_res[0x84 / 4];
}
static void *ddm_vtable[0x40];

static uint32_t life_fingerprint(const void *obj, size_t size) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i + 4 <= size; i += 4) {
        uint32_t v;
        memcpy(&v, (const uint8_t *)obj + i, 4);
        if (!(v < 0x10000 || v >= 0xffff0000u || (v >= 0x400000 && v < 0xa00000))) v = 1;
        h = (h ^ v) * 16777619u;
    }
    return h;
}
static int host_life_cw(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static uint8_t dw[0xa68] __attribute__((aligned(16)));
    static uint8_t nd[0x51b0] __attribute__((aligned(16)));
    typedef void *(__attribute__((thiscall)) * call0)(void *);
    typedef void *(__attribute__((thiscall)) * call1)(void *, int);
    typedef int(__attribute__((thiscall)) * call2)(void *, int, int);
    int n = 0;
    memset(life_cw_state, 0, sizeof life_cw_state);
    memset(dw, 0x55, sizeof dw);
    ((call0)game_at(0x5c97f0))(dw);
    *(uint32_t *)(dw + 0xa3c) = 0x93cd90;
    life_cw_state[n++] = life_fingerprint(dw, sizeof dw);
    ((call0)game_at(0x5c98e0))(dw);
    life_cw_state[n++] = life_fingerprint(dw, sizeof dw);
    *(uint32_t *)(dw + 0xa3c) = 0x93cd90;
    life_cw_state[n++] = ((call1)game_at(0x5c9eb0))(dw + 0x444, 0) == dw;
    life_cw_state[n++] = life_fingerprint(dw, sizeof dw);
    memset(dw, 0x55, sizeof dw);
    ((call0)game_at(0x5c97f0))(dw);
    *(uint32_t *)(dw + 0xa3c) = 0x93cd90;
    life_cw_state[n++] = ((call1)game_at(0x5c9e80))(dw, 0) == dw;
    life_cw_state[n++] = life_fingerprint(dw, sizeof dw);
    memset(dw, 0x55, sizeof dw);
    ((call0)game_at(0x5c97f0))(dw);
    *(uint32_t *)(dw + 0xa3c) = 0x93cd90;
    ((call0)game_at(0x5c9e00))(dw);
    life_cw_state[n++] = life_fingerprint(dw, sizeof dw);
    memset(nd, 0x55, sizeof nd);
    life_cw_state[n++] = ((call0)game_at(0x5c8da0))(nd) == nd;
    life_cw_state[n++] = life_fingerprint(nd, sizeof nd);
    life_cw_state[n++] = (uint32_t)((call2)game_at(0x5c9410))(nd, 3, 4);
    *(uint32_t *)(nd + 0xa64) = 0x9b3390;
    ((call0)game_at(0x5c9330))(nd);
    life_cw_state[n++] = life_fingerprint(nd, sizeof nd);
    memset(dw, 0x55, sizeof dw);
    ((call0)game_at(0x5d4cf0))(dw);
    life_cw_state[n++] = ((call1)game_at(0x5d7160))(dw + 0x444, 0) == dw;
    life_cw_state[n++] = life_fingerprint(dw, sizeof dw);
    typedef int(__attribute__((thiscall)) * call9)(void *, int, int, int, int, int, int, int, int, int);
    life_cw_state[n++] = (uint32_t)((call9)game_at(0x5ec680))(dw, 1, 2, 3, 4, 5, 6, 7, 8, 9) + 0x100;
    int32_t *screen = game_at(0x9b7b1c), saved_w = screen[0], saved_h = screen[1];
    screen[0] = screen[1] = 7;
    ((void (*)(void))game_at(0x5efd00))();
    life_cw_state[n++] = (uint32_t)screen[0] ^ (uint32_t)screen[1] << 16;
    screen[0] = saved_w, screen[1] = saved_h;
    typedef const char *(__attribute__((fastcall)) * err_fn)(int32_t);
    const int32_t *errs = game_at(0x694e28);
    int32_t codes[4] = {errs[0], errs[2 * 7], errs[2 * 40], 0x12345};
    for (int k = 0; k < 4; k++) {
        const char *t = ((err_fn)game_at(0x5cf120))(codes[k]);
        uint32_t th = 2166136261u;
        for (; t && *t; t++) th = (th ^ (uint8_t)*t) * 16777619u;
        life_cw_state[n++] = th;
    }
    // The EA player's sound helpers (eacontainer.c) on a scratch context whose parameter block (at 0) holds made-up
    // DirectSound objects that count their Release calls: the sound objects' release (0x5ce450) owning both, one or
    // none, the buffer's release (0x5ce620) and the thread's stop with no thread (0x5ce2f0).
    {
        typedef int(__attribute__((fastcall)) * ctx_fn)(void *);
        static uint8_t ctx[0x400], params[0x100];
        static void *objs[3];
        for (int round = 0; round < 3; round++) {
            memset(ctx, 0, sizeof ctx), memset(params, 0, sizeof params);
            *(void **)ctx = params;
            *(uint32_t *)(params + 4) = round == 2 ? 0 : 0x800000;
            for (int k = 0; k < 3; k++) objs[k] = &life_com_vtable, *(void **)(params + 0x54 + 4 * k) = &objs[k];
            *(int32_t *)(ctx + 0x3c8) = round == 0, *(int32_t *)(ctx + 0x3cc) = 1;
            life_com_releases = 0;
            int r = ((ctx_fn)game_at(0x5ce450))(ctx);
            r = r * 3 + ((ctx_fn)game_at(0x5ce620))(ctx);
            r = r * 3 + ((ctx_fn)game_at(0x5ce2f0))(ctx);
            life_cw_state[n++] = (uint32_t)r ^ life_com_releases << 8 ^ (uint32_t)(*(void **)(params + 0x54) != NULL) << 20 ^
                                 (uint32_t)(*(void **)(params + 0x58) != NULL) << 21 ^
                                 (uint32_t)(*(void **)(params + 0x5c) != NULL) << 22;
        }
    }
    // The overlay functions (eacontainer.c) on the made-up DirectDraw: the overlay surface's creation (0x5cc860) and the
    // offscreen one's (0x5cdad0) with every step answering yes, then each step failing in turn, and the overlay's update
    // (0x5cbae0) shown and hidden, with yes, an invalid argument, a lost surface and another failure.
    {
        ddm_vtable[0] = (void *)ddm_qi, ddm_vtable[2] = (void *)ddm_release, ddm_vtable[6] = (void *)ddm_create;
        ddm_vtable[0x6c / 4] = (void *)ddm_restore, ddm_vtable[0x74 / 4] = (void *)ddm_set_key;
        ddm_vtable[0x84 / 4] = (void *)ddm_update;
        for (int k = 0; k < 3; k++) ddm_objs[k] = ddm_vtable;
        typedef int(__attribute__((fastcall)) * make_fn)(void *, void **, int32_t, int32_t, uint32_t);
        typedef int(__attribute__((fastcall)) * show_fn)(void *, int);
        static const int fail_slot[4] = {-1, 6, 0, 0x74 / 4};
        for (int which = 0; which < 2; which++)
            for (int round = 0; round < 4; round++) {
                memset(ddm_res, 0, sizeof ddm_res), ddm_hash = 2166136261u;
                if (fail_slot[round] >= 0) ddm_res[fail_slot[round]] = (long)0x88760000 + round;
                void *out = (void *)1;
                int r = ((make_fn)game_at(which ? 0x5cdad0 : 0x5cc860))(&ddm_objs[0], &out, 320 + round, 200 - round,
                                                                       0x32595559);
                life_cw_state[n++] = ddm_hash ^ (uint32_t)r << 24 ^ ddm_which(out) << 28;
            }
        static uint8_t ctx[0x100], params[0x100];
        static const long answers[4] = {0, (long)0x80070057, (long)0x887601c2, (long)0x88760005};
        for (int round = 0; round < 8; round++) {
            memset(ctx, 0, sizeof ctx), memset(params, 0, sizeof params);
            *(void **)ctx = params;
            int32_t *ci = (int32_t *)ctx, *pi = (int32_t *)params;
            ci[0xc / 4] = 640, ci[0x10 / 4] = 480 - round, ci[0x14 / 4] = 10 + round, ci[0x18 / 4] = 20, ci[0x4c / 4] = 4;
            pi[0x60 / 4] = 240, pi[0x64 / 4] = 320;
            *(void **)(params + 0x1c) = &ddm_objs[1], *(void **)(params + 0x14) = &ddm_objs[0];
            memset(ddm_res, 0, sizeof ddm_res), ddm_hash = 2166136261u;
            ddm_res[0x84 / 4] = answers[round / 2];
            int r = ((show_fn)game_at(0x5cbae0))(ctx, round & 1);
            life_cw_state[n++] = ddm_hash ^ (uint32_t)r << 24 ^ (uint32_t)ci[0x4c / 4] << 28;
        }
    }
    static uint8_t bf[sizeof(struct game_buffer)] __attribute__((aligned(16)));
    memset(bf, 0x55, sizeof bf);
    ((call0)game_at(0x5d7210))(bf);
    life_cw_state[n++] = ((call1)game_at(0x5e3610))(bf, 0) == bf;
    life_cw_state[n++] = life_fingerprint(bf, sizeof bf);
    const char *udir = getenv("CHIRON_USER_DIR");
    char out[512];
    FILE *f = udir && snprintf(out, sizeof out, "%s/life_cw.txt", udir) < (int)sizeof out ? fopen(out, "a") : NULL;
    if (f) {
        for (int i = 0; i < n; i++) fprintf(f, "%d %08x\n", i, life_cw_state[i]);
        fclose(f);
    }
    scene_live_state("life_cw", life_cw_state, sizeof life_cw_state);
    return n;
}
// `menu_state`: the Console's menu bar (0x9380dc) as it is now, put in a region `menu_state` written at every later snap: for
// each title its id, flags, text and key, and its PullDown's counts, width and selection and each line's id, flags, text, tail
// and key (strings by a hash, so that heap addresses don't count). Run it before each snap that should compare the bar's lines.
enum { MS_TITLES = 15, MS_LINES = 64, MS_TITLE_WORDS = 8 + 5 * MS_LINES };
static uint32_t menu_state[MS_TITLES][MS_TITLE_WORDS];
static uint32_t str_hash(const char *s) { return s ? fnv((const uint8_t *)s, strlen(s), 2166136261u) : 0; }
static int host_menu_state(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    const struct game_menu *m = game_at(0x9380dc);
    memset(menu_state, 0, sizeof(menu_state));
    for (int i = 0; i < MS_TITLES; i++) {
        const struct game_menu_entry *e = &m->entries[i];
        uint32_t *o = menu_state[i];
        o[0] = (uint32_t)e->id, o[1] = e->flags, o[2] = str_hash(e->text), o[3] = str_hash(e->hotkey);
        if (e->id == -1 || !e->pd) continue;
        const struct game_pulldown *p = e->pd;
        o[4] = (uint32_t)p->count, o[5] = (uint32_t)p->shown, o[6] = (uint32_t)p->width, o[7] = (uint32_t)p->sel;
        for (int j = 0; j < MS_LINES; j++) {
            const struct game_pd_item *it = &p->items[j];
            uint32_t *l = o + 8 + 5 * j;
            l[0] = (uint32_t)it->id, l[1] = it->flags, l[2] = str_hash(it->text), l[3] = str_hash(it->tail), l[4] = str_hash(it->hotkey);
        }
    }
    scene_live_state("menu_state", menu_state, sizeof(menu_state));
    return 0;
}
// `menu_update 0`: the Console's menu_update (0x51d740), the bar's lines set again for the Console's unit (or none), as the game
// does when the unit or an option changes; for a scene that pokes the options the update reads.
static int host_menu_update(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    ((void(__attribute__((thiscall)) *)(void *))game_at(0x51d740))(game_at(0x9156b0));
    return 0;
}
static int host_menu(int id, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    ((void (*)(int))game_at(0x51d720))(id);
    return 0;
}
// `netmsg WHICH KIND DELAY PIC`: a notice ("ELIMINATED", the comms window's own) put up by netmsg_pop in the main NetMsg (WHICH 0,
// 0x805338) or the other one (1, 0x7fff80), of KIND (0 waits for the player in a single player game; 1 does not) and DELAY (ms), with
// a picture (an event's) when PIC is set. `netmsg_close WHICH` takes the notice down with netmsg_close.
static int host_netmsg(int which, int kind, int delay, int pic) {
    game_netmsg_pop(game_at(which ? 0x7fff80 : 0x805338), game_at(0x686770), delay, kind, pic ? game_at(0x68eb64) : NULL);
    return which;
}
static int host_netmsg_close(int which, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    game_netmsg_close(game_at(which ? 0x7fff80 : 0x805338));
    return which;
}
// `net_sends 0`: the network library's send (0x630080) replaced, for the rest of the run, by a recorder, so that the network
// game's set-up window (src/ui/netsetup.c) can be opened in a scene: without a DirectPlay session the original's send puts up a
// Windows message box. Each packet is counted and hashed into a state region `net_sends`: its type word, size, target and flag,
// and, for a packet longer than 0x20 bytes, its bytes from 0x10 on (the words between, and a short packet's tail, are often stack
// leftovers). The recorder answers 0, as the send without a session does.
// Each packet has a 64-byte slot of its own (a chunk of the state), so that a difference names the packet (slot 0 is the count).
static struct {
    uint32_t count, pad[15];
    struct {
        uint32_t hash, size, pad[14];
    } slot[127];
} net_sends;
static int __attribute__((thiscall)) net_send_rec(void *d, const uint8_t *packet, int size, int to, int flag) {
    (void)d;
    uint32_t h = 2166136261u;
    uint32_t head[4] = {*(const uint16_t *)packet, (uint32_t)size, (uint32_t)to, (uint32_t)flag};
    h = fnv((const uint8_t *)head, sizeof head, h);
    if (size > 0x20) h = fnv(packet + 0x10, (size_t)size - 0x10, h);
    net_sends.slot[net_sends.count % 127].hash ^= h;
    net_sends.slot[net_sends.count % 127].size = (uint32_t)size;
    fprintf(stderr, "chiron: net send %u: type 0x%x size 0x%x to %d flag %d hash %08x\n", net_sends.count, head[0], size, to, flag, h);
    net_sends.count++;
    return 0;
}
static int net_lobby(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    return ((int(__attribute__((thiscall)) *)(void *))game_at(0x482490))(game_at(0x80a6f8));
}
// `net_call WHICH a b`: calls a function of the network set-up window (netsetup.c) by its game address while the window is up:
// 0 its redraw, 1 a chat line from seat a ("scene"), 2 record a filled from faction b (-1 Random), 3 the faction list sent to a
// (0x47b020), 4 the records sent to a (0x47b0f0), 5 record a sent (0x47b1d0), 6 the options sent to a (0x47b260), 7 the setup sent
// to a (0x47b2e0), 8 the seat colour of seat a (into the log), 9 the players menu (0x47e010), which no line of the window opens,
// 10 the key handler (0x483310) with key a (13 sends the chat line), 11 the chat list's colour callback (0x4832d0) for seat a.
static int host_net_call(int which, int a, int b, int d) {
    (void)d;
    void *w = game_at(0x80a6f8);
    typedef int(__attribute__((thiscall)) * m0)(void *);
    typedef int(__attribute__((thiscall)) * m1)(void *, int);
    typedef int(__attribute__((thiscall)) * m2)(void *, intptr_t, int);
    uint8_t *rec = (uint8_t *)game_at(0x90db98) + 0x17c * a;
    switch (which) {
    case 0: return ((m0)game_at(0x481ad0))(w);
    case 1: return ((m2)game_at(0x483420))(w, (intptr_t) "scene", a);
    case 2: return ((m2)game_at(0x481da0))(w, (intptr_t)rec, b);
    case 3: return ((int (*)(int))game_at(0x47b020))(a);
    case 4: return ((int (*)(int))game_at(0x47b0f0))(a);
    case 5: return ((int (*)(int, void *))game_at(0x47b1d0))(a, rec);
    case 6: return ((int (*)(int, int))game_at(0x47b260))(0, a);
    case 7: return ((int (*)(int, int))game_at(0x47b2e0))(0, a);
    case 9: return ((m0)game_at(0x47e010))(w);
    case 8: fprintf(stderr, "chiron: net_call colour %d: %d\n", a, ((m1)game_at(0x47b380))(w, a)); return 0;
    case 10: return ((m1)game_at(0x483310))(w, a);
    case 11: ((void (*)(int))game_at(0x4832d0))(a); return 0;
    }
    return 0;
}
// `dw_call WHICH a b`: calls a method of the trade window (src/ui/diplowin.c, 0x73acd8) by its game address, as the comm code of
// a network or e-mail game does: 0 propose (0x442740), 1 propose_armed (0x4426f0), 2 clear_selections (0x4413b0), 3 clear_side(a)
// (0x4413c0), 4 reset (0x4429c0), 5 the vtable's hide (0x443c50), 6 chat_line("scene line N", faction a) with N = b (0x4412f0),
// 7 the chat replay of the pair (a, b) (0x441100, cdecl).
static int host_dw_call(int which, int a, int b, int d) {
    (void)d;
    void *w = game_at(0x73acd8);
    typedef void(__attribute__((thiscall)) * m0)(void *);
    typedef void(__attribute__((thiscall)) * m1)(void *, int);
    typedef void(__attribute__((thiscall)) * m2)(void *, const char *, int);
    static char line[32];
    switch (which) {
    case 0: ((m0)game_at(0x442740))(w); break;
    case 1: ((m0)game_at(0x4426f0))(w); break;
    case 2: ((m0)game_at(0x4413b0))(w); break;
    case 3: ((m1)game_at(0x4413c0))(w, a); break;
    case 4: ((m0)game_at(0x4429c0))(w); break;
    case 5: ((m0)game_at(0x443c50))(w); break;
    case 6:
        snprintf(line, sizeof line, "scene line %d", b);
        ((m2)game_at(0x4412f0))(w, line, a);
        break;
    case 7: ((void (*)(int, int))game_at(0x441100))(a, b); break;
    }
    return 0;
}
// `dw_chat_state 0`: the trade window's chat as a state region `dw_chat`, since the chat box (drawn in the interface's panel, which
// only a network game puts up) shows nothing in a scene: for the box's own list (0x747bd0) and the chat record of the pair (1, 2)
// (0x737eb8), the count and, for each of the first 16 lines, the node's id, a hash of the text and the item's kind word. Run it
// before each snap that should compare the chat.
static uint32_t dw_chat[2][1 + 16 * 3];
static int host_dw_chat_state(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    memset(dw_chat, 0, sizeof dw_chat);
    const uint32_t lists[2] = {0x747bd0, 0x737eb8};
    for (int k = 0; k < 2; k++) {
        const uint32_t *l = game_at(lists[k]);
        int count = (int32_t)l[4];
        dw_chat[k][0] = (uint32_t)count;
        const struct game_strnode *n = (const struct game_strnode *)(uintptr_t)l[2];
        for (int i = 0; i < count && i < 16 && n; i++, n = n->next) {
            const struct game_list_item *it = n->item;
            dw_chat[k][1 + 3 * i] = (uint32_t)n->id;
            dw_chat[k][2 + 3 * i] = it ? str_hash(it->text) : 0;
            dw_chat[k][3 + 3 * i] = it ? (uint32_t)it->lines : 0;
        }
    }
    scene_live_state("dw_chat", dw_chat, sizeof dw_chat);
    return 0;
}
// `net_chat_state 0`: the network set-up window's chat list (its StringBox's own list, 0x80dfa8), which never shows in a scene, as a
// state region `net_chat`: the count and, for each of the first 16 lines, the node's id, a hash of the text and the item's kind.
static uint32_t net_chat[1 + 16 * 3];
static int host_net_chat_state(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    memset(net_chat, 0, sizeof net_chat);
    const uint32_t *l = game_at(0x80dfa8);
    int count = (int32_t)l[4];
    net_chat[0] = (uint32_t)count;
    const struct game_strnode *n = (const struct game_strnode *)(uintptr_t)l[2];
    for (int i = 0; i < count && i < 16 && n; i++, n = n->next) {
        const struct game_list_item *it = n->item;
        net_chat[1 + 3 * i] = (uint32_t)n->id;
        net_chat[2 + 3 * i] = it ? str_hash(it->text) : 0;
        net_chat[3 + 3 * i] = it ? (uint32_t)it->lines : 0;
    }
    scene_live_state("net_chat", net_chat, sizeof net_chat);
    return 0;
}
// `mw_draw TICK`: the Commlink panel (src/ui/multiwin.c) drawn by its game address (0x479330) with the network timer's tick
// argument, as the Console's network timer (0x50ef10, every half second) draws it; in a network game the draw shows the clock line
// (0x478be0), which the tick moves on.
static int host_mw_draw(int tick, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    ((void(__attribute__((thiscall)) *)(void *, int))game_at(0x479330))(game_at(0x7fd648), tick);
    return 0;
}
static int host_net_sends(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    // (Written over whatever is there: jacknet_lib's hook of the send is a jmp too.)
    code_put_rel32(game_at(0x630080), 0xe9, (uint32_t)(uintptr_t)net_send_rec);
    scene_live_state("net_sends", &net_sends, sizeof net_sends);
    return 0;
}
// The run's own user folder (CHIRON_USER_DIR), or NULL when none is set or it is the developer's own folder
// (~/.local/share/chiron/user): the steps that write files (map_write, undo_file) write nothing then.
static const char *scratch_user_dir(void) {
    const char *user = getenv("CHIRON_USER_DIR"), *home = getenv("HOME");
    char path[1024], real_user[PATH_MAX], real_dev[PATH_MAX];
    if (!user || !*user || !realpath(user, real_user)) return NULL;
    if (home) {
        snprintf(path, sizeof path, "%s/.local/share/chiron/user", home);
        if (realpath(path, real_dev) && !strcmp(real_dev, real_user)) return NULL;
    }
    return user;
}
// `map_write 0`: the map written as maps\\scene.MP by the game's map writer (0x5a9b20, src/ui/savedlg.c), for the map loader to
// read back.
static int map_write(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    if (!scratch_user_dir()) return -1;
    static char name[] = "maps\\scene";
    return ((int (*)(char *))game_at(0x5a9b20))(name);
}
// `undo_file N`: the scene's save (saves/scene.SAV) copied as saves/auto/"Scenario Editor Undo N", with no extension: the names
// the editor's undo code renames, removes and loads (src/ui/savedlg.c; only its save adds the extension).
static int undo_file(int n, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    const char *user = scratch_user_dir();
    if (!user || n < 1 || n > 9) return -1;
    char path[1024];
    snprintf(path, sizeof path, "%s/saves/scene.SAV", user);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    snprintf(path, sizeof path, "%s/saves/auto", user);
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/saves/auto/Scenario Editor Undo %d", user, n);
    FILE *o = fopen(path, "wb");
    int copied = 0;
    char buf[65536];
    size_t got;
    while (o && (got = fread(buf, 1, sizeof buf, f)) > 0) copied += (int)fwrite(buf, 1, got, o);
    if (o) fclose(o);
    fclose(f);
    return copied;
}
// `copy_saves N`: N copies of the scene's save (saves/scene.SAV in the run's user folder) as saves/copy00.SAV and on, so that the
// file box's list (src/ui/filebox.c) is longer than it shows and scrolls. Only with CHIRON_USER_DIR set, the scratch folder
// snapcheck makes for each run, and never when that is the developer's own folder (~/.local/share/chiron/user): nothing is
// written then.
static int copy_saves(int n, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    const char *user = getenv("CHIRON_USER_DIR"), *home = getenv("HOME");
    if (!user || !*user || n <= 0 || n > 100) return 0;
    char path[1024], real_user[PATH_MAX], real_dev[PATH_MAX];
    if (!realpath(user, real_user)) return 0;
    if (home) {
        snprintf(path, sizeof path, "%s/.local/share/chiron/user", home);
        if (realpath(path, real_dev) && !strcmp(real_dev, real_user)) return 0;
    }
    snprintf(path, sizeof path, "%s/saves/scene.SAV", user);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *data = size > 0 ? malloc((size_t)size) : NULL;
    int ok = data && fread(data, 1, (size_t)size, f) == (size_t)size;
    fclose(f);
    int made = 0;
    for (int i = 0; ok && i < n; i++) {
        snprintf(path, sizeof path, "%s/saves/copy%02d.SAV", user, i);
        FILE *o = fopen(path, "wb");
        if (!o) break;
        if (fwrite(data, 1, (size_t)size, o) == (size_t)size) made++;
        fclose(o);
    }
    free(data);
    return made;
}
// `art_hash`: hashes of everything the art loader fills, through the pixel pointers, as regions art_* of every later
// snap (src/engine/artstate.c). Answers the number of objects hashed.
int artstate_hash(void);
static int host_art_hash(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    return artstate_hash();
}
// `tmp_hash`: a hash of each cache file of the colour tables (src/ui/colortables.c) as the game sees it (the user
// folder's copy over the game folder's), size and bytes, as the region tmp_files of every later snap: the fixed tables'
// files, colorvals.tmp, the 13 explosions files, territory, body and armor files, then each faction's <name>vals.tmp
// and <name>.tmp (faction 0 to 7, names from the faction table). A missing file hashes as 0. Answers the files found.
// A <name>.tmp holds 0xc000 bytes of memory from the faction's own body gradient on, which runs past the last faction's
// into objects with heap pointers: only its bytes up to the end of the gradients are hashed (the size counts whole).
int path_to_host(const char *winpath, char *out, size_t outlen);
static uint32_t tmp_hashes[64];
static int host_tmp_hash(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static const char *const fixed[] = {"palcheck.tmp", "shadow.tmp", "spotlight.tmp", "reddish.tmp", "redtint.tmp",
                                        "bluetint.tmp", "fade.tmp", "colorvals.tmp", "territory.tmp", "bodygrads.tmp",
                                        "armorgrads.tmp", "armorgrads_trans.tmp"};
    char names[64][64];
    long limit[64];
    int n = 0;
    for (int i = 0; i < 64; i++) limit[i] = -1;
    for (size_t i = 0; i < sizeof(fixed) / sizeof(fixed[0]); i++) snprintf(names[n++], 64, "%s", fixed[i]);
    for (int j = 0; j < 13; j++) snprintf(names[n++], 64, "explosions%d.tmp", j);
    for (int f = 0; f < 8; f++) {
        const char *stem = game_at(0x946a54 + 0x59c * f);
        snprintf(names[n++], 64, "%.40svals.tmp", stem);
        limit[n] = 0x100 + (8 - f) * 0x1800;
        snprintf(names[n++], 64, "%.40s.tmp", stem);
    }
    int found = 0;
    for (int i = 0; i < n; i++) {
        char host[4096];
        tmp_hashes[i] = 0;
        FILE *fp = path_to_host(names[i], host, sizeof(host)) ? NULL : fopen(host, "rb");
        if (!fp) continue;
        uint32_t h = 2166136261u;
        long size = 0;
        int ch;
        while ((ch = fgetc(fp)) != EOF) {
            if (limit[i] < 0 || size < limit[i]) h = (h ^ (uint32_t)ch) * 16777619u;
            size++;
        }
        fclose(fp);
        tmp_hashes[i] = (h ^ (uint32_t)size) | 1;
        found++;
    }
    scene_live_state("tmp_files", tmp_hashes, (size_t)n * 4);
    return found;
}
// ---- The movie front end (src/ui/movie.c) ----
// `amovie N` calls amovie_project_2 (0x403be0) by the game's address with one of these names: 0 the Supercollider's movie,
// 1 a name with no .wve but a .avi (which a scene's `file movies/scene.avi 16` line makes in the user folder; Chiron has no
// MCI, so the window is made and both opens fail), 2 a name with no file at all, 3 the logo (a movie with no text).
static int host_amovie(int which, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    static char names[][16] = {"supercollider", "scene", "nosuchmovie", "logo"};
    if (which < 0 || which >= (int)(sizeof names / sizeof names[0])) return -1;
    ((void (*)(char *))game_at(0x403be0))(names[which]);
    return which;
}
// `credits_at POS`: the credits screen (src/ui/credits.c) held still at a step of its scroll: its Time (the one the game lets
// alone post while the screen is up, 0x9b90d0) stopped, the scroll set to POS - 1 and one step made through the Time's
// function (0x428dd0), so that the text stands where POS steps put it whatever the clock did before; a POS past the end of
// the text closes the screen. Answers -1 when the credits are not up.
static int credits_at(int pos, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    struct game_time *t = *(struct game_time **)game_at(0x9b90d0);
    if (!t || (uint32_t)(uintptr_t)t->cb != game_va(0x428dd0)) return -1;
    void *credits = t->arg;
    time_stop(t);
    *(int32_t *)((uint8_t *)credits + 0xa14) = pos - 1;
    ((void (*)(void *))game_at(0x428dd0))(credits);
    return pos;
}
// The popup front ends (src/ui/popups.c), called at their game addresses with the game's own labels and pictures (addresses of
// its strings). `pf_popp label picture flags alien`: a message from the game's script; `alien` 1 makes the player an alien
// faction in an Alien Crossfire game for the call (its own script file), 2 the rival in the talks (faction 2). `pf_popb label
// flags sound picture`: a base message about the first base (made the current one). `pf_popt label` the tutorial's style,
// `pf_parse_it label` a label's text into the message buffer, `pf_pick small` the PICKUNIT list of the first unit's stack and
// `pf_unit label` a message with the first unit's picture.
static int pf_popp(int label, int picture, int flags, int alien) {
    int me = *game_current_faction, rival = *game_diplo_second, exp = *game_expansion;
    int who = alien == 1 ? me : 2;
    uint32_t rules = game_faction_defs[who].rule_flags;
    if (alien) {
        *game_expansion = 1;
        game_faction_defs[who].rule_flags |= RULE_FLAG_ALIEN;
        if (alien == 2) *game_diplo_second = 2;
    }
    int r = game_popp(*game_script_file, game_at(label), flags, picture ? game_at(picture) : NULL, 0);
    if (alien) {
        *game_expansion = exp;
        game_faction_defs[who].rule_flags = rules;
        *game_diplo_second = rival;
    }
    return r;
}
static int pf_popb(int label, int flags, int sound, int picture) {
    *game_current_base_id = 0;
    *game_current_base = &game_bases[0];
    return game_popb(game_at(label), flags, sound, picture ? game_at(picture) : NULL, NULL);
}
static int pf_popt(int label, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    game_popt(*(char **)game_at(0x691b14), game_at(label), -1, 0, 0);  // the pop-up script, as the tech picker's
    return 0;
}
static int pf_parse_it(int label, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    return game_parse_it(*game_script_file, game_at(label));
}
static int pf_pick(int small, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    return ((int (*)(int, char *, int))game_at(0x48d0d0))(0, game_at(0x68894c), small);
}
static int pf_unit(int label, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    return ((int (*)(char *, char *, int, int))game_at(0x48c360))(*game_script_file, game_at(label), 0, 0);
}
// The Popup's two one-line messages (src/ui/popup.c): `pf_pop2 label picture target warn` (the ticker, and with `warn` 1 the
// warnings word's bit 0x20000 set for the call, the popup with its picture) and `pf_pop3 label` (the ticker only).
static int pf_pop2(int label, int picture, int target, int warn) {
    int32_t saved = *game_warnings;
    if (warn) *game_warnings |= 0x20000;
    else *game_warnings &= ~0x20000;
    int r = game_pop2(game_at(label), picture ? game_at(picture) : NULL, target);
    *game_warnings = saved;
    return r;
}
static int pf_pop3(int label, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    return game_pop3(game_at(label), NULL, 0, 0, 0);
}
// The popup core (src/ui/basepop.c), called at its game addresses on the questions' popup (0x9bc074), as the game's
// own code fills its popups: `bp_pop label flags items width` inits it with the flags (1 check boxes, 2 a list, 4 edit
// boxes, 0x40 a Cancel button), starts it from the script label at `label` (keeping what init set), sets the widget's
// width (0 leaves the label's), adds four lines of text with 0 to 3 '^' marks and two buttons (the game's labels 0x10
// to 0x15), `items` items (labels 0x20 on) when the label adds none, and runs it. The answer, the button that ended it
// and the answer word are state `bp`. Close it by a button.
static struct {
    int32_t answer, result, check;
} bp_state;
static int bp_pop(int label, int flags, int items, int width) {
    typedef void(__attribute__((thiscall)) * m1)(void *, void *);
    uint8_t *pop = *(uint8_t **)game_at(0x9bc074);
    scene_live_state("bp", &bp_state, sizeof(bp_state));
    ((int(__attribute__((thiscall)) *)(void *, int, int))game_at(0x6015b0))(pop, flags, 0);
    if (((int(__attribute__((thiscall)) *)(void *, char *, char *, int, char *, int, void *))game_at(0x601bf0))(
            pop, *game_script_file, game_at((uint32_t)label), -1, NULL, flags | 0x80, NULL))
        return -3;
    if (width) ((void(__attribute__((thiscall)) *)(void *, int))game_at(0x601b20))(pop, width);
    static char lines[4][0x100];
    for (int i = 0; i < 4; i++) {
        snprintf(lines[i], sizeof(lines[i]), "%.*s%s", i, "^^^", game_label(0x10 + i));
        ((m1)game_at(0x601980))(pop, lines[i]);
    }
    ((m1)game_at(0x6019f0))(pop, game_label(0x14));
    ((m1)game_at(0x6019f0))(pop, game_label(0x15));
    uint8_t *w = pop + 0x21d0;
    int32_t *count = (int32_t *)(w + (*(int32_t **)w)[2] + 0xcc);
    if (!*count)
        for (int i = 0; i < items; i++) ((int(__attribute__((thiscall)) *)(void *, char *, int))game_at(0x612a70))(w, game_label(0x20 + i), i);
    int r = ((int(__attribute__((thiscall)) *)(void *, int, int))game_at(0x602600))(pop, 0, 0);
    bp_state.answer = r, bp_state.result = *(int32_t *)(pop + 0x3100), bp_state.check = *(int32_t *)(pop + 0xa40);
    ((void(__attribute__((thiscall)) *)(void *))game_at(0x600f00))(pop);
    return r;
}

// The script popups' front ends (src/ui/popups.c) and the script menu, called at their game addresses: `xp WHICH LABEL A B`,
// with WHICH one of the calls below (A the flags, B a number asked for; for the script menu, 16, the point (A, B) and the
// label with "1" after it, as QUEUE1), the answer put in a region `xp` of every later snap with a hash of the asked text
// and of the text reader's line. `xp_alien M` makes the player an alien faction in an Alien Crossfire game (M 1) or
// faction 2 the alien rival in the talks (M 2) for the later calls, and puts things back with M 0, as pf_popp does for
// one call. Close each message by its button.
static struct {
    int32_t which, answer;
    uint32_t text, line;
} xp_state;
static char xp_buf[0x100] = "Chiron";
static struct {
    int32_t mode, exp, rival, who;
    uint32_t rules;
} xp_saved;
static int xp_alien(int mode, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (xp_saved.mode) {
        *game_expansion = xp_saved.exp;
        game_faction_defs[xp_saved.who].rule_flags = xp_saved.rules;
        *game_diplo_second = xp_saved.rival;
        xp_saved.mode = 0;
    }
    if (!mode) return 0;
    int who = mode == 1 ? *game_current_faction : 2;
    xp_saved.mode = mode, xp_saved.exp = *game_expansion, xp_saved.rival = *game_diplo_second, xp_saved.who = who;
    xp_saved.rules = game_faction_defs[who].rule_flags;
    *game_expansion = 1;
    game_faction_defs[who].rule_flags |= RULE_FLAG_ALIEN;
    if (mode == 2) *game_diplo_second = 2;
    return mode;
}
static int xp_call(int which, int label_addr, int a, int b) {
    char *label = game_at((uint32_t)label_addr), *script = *game_script_file;
    typedef int (*f2)(void *, int);
    typedef int (*f3)(void *, void *, int);
    typedef int (*f4)(void *, int, int, int);
    typedef int (*f5)(void *, void *, int, int, int);
    typedef int (*f6)(void *, void *, int, int, int, int);
    typedef int (*f9)(void *, void *, int, int, int, int, int, int, int);
    scene_live_state("xp", &xp_state, sizeof(xp_state));
    int r;
    switch (which) {
    case 0: r = ((f2)game_at(0x5bf310))(label, 0); break;
    case 1: r = ((f3)game_at(0x5bf330))(script, label, 0); break;
    case 2: r = ((f4)game_at(0x5bf390))(label, -1, a, 0); break;
    case 3: r = ((f5)game_at(0x5bf3c0))(script, label, -1, a, 0); break;
    case 4: r = ((int (*)(void *, int, int))game_at(0x5bf3f0))(label, a, 0); break;
    case 5: r = ((int (*)(void *, void *, int, int))game_at(0x5bf420))(script, label, a, 0); break;
    case 6: r = ((f6)game_at(0x5bf480))(script, label, -1, 0, a, 0); break;
    case 7: r = ((int (*)(void *, int, int))game_at(0x5bf5d0))(label, 0, 0); break;
    case 8: r = ((f4)game_at(0x5bf7d0))(label, a, 0, 0); break;
    case 9: r = ((f5)game_at(0x5bf830))(script, label, a, 0, 0); break;
    case 10: r = ((f9)game_at(0x5bf930))(script, label, -1, 0, a, 0, 1, 1, 0); break;
    case 11: r = ((int (*)(void *, int, void *, int, int))game_at(0x5bfab0))(label, 0x17, xp_buf, a, 0); break;
    case 12: r = ((f6)game_at(0x5bfbc0))(script, label, 0x17, (int)(intptr_t)xp_buf, a, 0); break;
    case 13: r = ((int (*)(void *, int, int))game_at(0x5bfd10))(label, b, 0); break;
    case 14: r = ((int (*)(void *, void *, int, int))game_at(0x5bfd70))(script, label, b, 0); break;
    case 15:
        r = ((int (*)(void *, void *))game_at(0x5beca0))(script, label);
        if (!r) game_text_get();
        break;
    case 16:  // the label with "1" after it in the game's scratch text, as the base screen's queue menu builds it
        strcpy(game_str_buffer, label);
        strcat(game_str_buffer, "1");
        r = ((int (*)(char *, int, int, int))game_at(0x59d690))(game_str_buffer, a, b, 0);
        break;
    default: return -2;
    }
    xp_state.which = which, xp_state.answer = r;
    xp_state.text = fnv((const uint8_t *)game_parse_text, 0x100, 2166136261u) ^ fnv((const uint8_t *)xp_buf, sizeof xp_buf, 0);
    xp_state.line = *game_text_line ? fnv((const uint8_t *)*game_text_line, 0x100, 2166136261u) : 0;
    return r;
}
// The preferences file's functions (src/engine/prefs.c), called at their game addresses: `prefs WHICH A B C` with WHICH
// 0 prefs_save(A), 1 prefs_load(A), 2 prefs_put(key A, the number B as text), 3 prefs_put_2(key A, B, binary C),
// 4 prefs_get(key A, default B as text, use_default C), 5 prefs_get_2(key A, B, C), 6 prefs_fac_load, 7 and 8 the two
// default preference words; keys are addresses of the game's strings. A region `prefs` of every later snap holds the
// answer (a string's by a hash), a hash of the line buffer and of every key and value in the file's section, read back
// through GetPrivateProfileStringA (in the run's own user folder, which snapcheck makes).
static struct {
    int32_t which, answer;
    uint32_t line, ini, keys;
} prefs_state;
typedef uint32_t(__attribute__((stdcall)) * profile_get_fn)(const char *, const char *, const char *, char *, uint32_t,
                                                             const char *);
static void prefs_hash_ini(void) {
    profile_get_fn get = *(profile_get_fn *)game_at(0x669108);
    const char *section = *(char **)game_at(0x6900d0), *file = *(char **)game_at(0x6900cc);
    static char keys[8192], value[0x400];
    get(section, NULL, "", keys, sizeof keys, file);
    uint32_t h = 2166136261u, n = 0;
    for (const char *k = keys; *k; k += strlen(k) + 1, n++) {
        get(section, k, "", value, sizeof value, file);
        h = fnv((const uint8_t *)k, strlen(k) + 1, h);
        h = fnv((const uint8_t *)value, strlen(value) + 1, h);
    }
    prefs_state.ini = h, prefs_state.keys = n;
}
static int host_prefs(int which, int a, int b, int c) {
    char *key = game_at((uint32_t)a);
    char num[16];
    snprintf(num, sizeof num, "%d", b);
    scene_live_state("prefs", &prefs_state, sizeof(prefs_state));
    int r = 0;
    switch (which) {
    case 0: ((void (*)(int))game_at(0x59e5d0))(a); break;
    case 1: ((void (*)(int))game_at(0x59dcf0))(a); break;
    case 2: r = ((int (*)(char *, char *))game_at(0x59e510))(key, num); break;
    case 3: r = ((int (*)(char *, int, int))game_at(0x59e530))(key, b, c); break;
    case 4: {
        char *s = ((char *(*)(char *, char *, int))game_at(0x59d980))(key, num, c);
        r = s ? (int)fnv((const uint8_t *)s, strlen(s), 2166136261u) : 0;
        break;
    }
    case 5: r = ((int (*)(char *, int, int))game_at(0x59db40))(key, b, c); break;
    case 6: ((void (*)(void))game_at(0x59dbd0))(); break;
    case 7: r = ((int (*)(void))game_at(0x59da20))(); break;
    case 8: r = ((int (*)(void))game_at(0x59daa0))(); break;
    default: break;
    }
    prefs_state.which = which, prefs_state.answer = r;
    prefs_state.line = *game_text_line ? fnv((const uint8_t *)*game_text_line, 0x100, 2166136261u) : 0;
    prefs_hash_ini();
    fprintf(stderr, "chiron: script: prefs %d: answer %d, line %08x, ini %08x (%u keys)\n", which, r, prefs_state.line,
            prefs_state.ini, prefs_state.keys);
    return r;
}
// `snd WHICH a b c`: a call into the sound front end by its game address (sound_log_call's list in sound.c), with the
// calls it makes into the sound engine logged into a state region `sound` (their count and a hash of each call's
// function, object, arguments and answer, and of the front end's words after it), the engine's "playing" questions
// answered no and the clock held at the time `snd_time T` set (ms). The front end's choices that hang on the clock
// (the voice lines' ramp, the moods' timers) are so the same in both runs.
static struct sound_log snd_log;
static uint32_t snd_time = 100000;
static int host_snd(int which, int a, int b, int c) {
    sound_log_install();
    scene_live_state("sound", &snd_log, sizeof(snd_log));
    int r = sound_log_call(&snd_log, which, a, b, c, snd_time);
    fprintf(stderr, "chiron: script: snd %d: %u calls, hash %08x, state %08x\n", which, snd_log.calls, snd_log.hash,
            snd_log.state);
    return r;
}
static int host_snd_time(int t, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    snd_time = (uint32_t)t;
    return t;
}
// `time_controls 0`: the time controls list (TIMECONTROLS, put into a popup by 0x589330, src/ui/frontend.c) shown as the
// Console's time controls (0x515900) show it in a network game: a Popup on the stack, the list, the current setting picked, and
// the popup run until a button or line is clicked; the answer is returned (and logged). The Popup is taken down as 0x515900's
// exit does.
static int host_time_controls(int a, int b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    static uint8_t pop[0x5400] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    ((void (*)(void *))game_at(0x589330))(pop);
    *(int32_t *)(pop + 0xa44) = *(int32_t *)game_at(0x9a64e0);
    int r = game_base_pop_exec_3(pop, 0, 0);
    *(uint32_t *)pop = game_va(0x6695c8);
    *(uint32_t *)(pop + 0x444) = game_va(0x6695c0);
    game_popup_close(pop);
    ((void(__attribute__((thiscall)) *)(void *))game_at(0x406e60))(pop + 0x3230);
    game_base_pop_dtor(pop);
    return r;
}
static const struct {
    const char *name;
    int (*fn)(int, int, int, int);
} host_table[] = {{"snd", host_snd}, {"cursor_state", host_cursor_state}, {"win_pixels", host_win_pixels}, {"gw_call", host_gw_call}, {"life_cw", host_life_cw}, {"snd_time", host_snd_time}, {"art_hash", host_art_hash}, {"tmp_hash", host_tmp_hash}, {"menu", host_menu}, {"menu_state", host_menu_state}, {"menu_update", host_menu_update}, {"map_center", map_center}, {"alt_set", alt_change}, {"flips", host_flips}, {"flips_mask", host_flips_mask}, {"flips_when", host_flips_when}, {"ea_frames", host_ea_frames}, {"scoot", anim_scoot}, {"boom", anim_boom}, {"boom_units", anim_boom_units}, {"cursor_at", anim_cursor_at}, {"draw_tile", host_draw_tile}, {"bw_call", host_bw_call}, {"mfile", host_mfile}, {"pal_cycle", host_pal_cycle}, {"model_life", host_model_life}, {"ri_spot", host_ri_spot}, {"iface_unregister", host_iface_unregister}, {"status_look", status_look}, {"status_tile", status_tile}, {"status_stack", status_stack}, {"status_base", status_base}, {"status_draw", status_draw}, {"mci_life", scene_mci_life}, {"text_life", scene_text_life}, {"widget_life", scene_widget_life}, {"class_life", scene_class_life}, {"menu_life", scene_menu_life}, {"pump_life", scene_pump_life}, {"dd_life", scene_dd_life}, {"caviar_life", scene_caviar_life}, {"net_open", scene_net_open}, {"ddw_life", scene_ddw_life}, {"pool_life", scene_pool_life}, {"cvr_life", scene_cvr_life}, {"jq_life", scene_jq_life}, {"vl_life", scene_vl_life}, {"sess_life", scene_sess_life}, {"vp_life", scene_vp_life}, {"lobby_life", scene_lobby_life}, {"cursor_life", scene_cursor_life},
    {"make_veh", make_veh}, {"veh_init", host_veh_init}, {"veh_goto", veh_goto},
    {"make_proto", make_proto}, {"veh_byte", veh_byte}, {"ai_upgrade", ai_upgrade}, {"worldwin", host_worldwin},
    {"bw_status", bw_status}, {"bw_button", bw_button}, {"bw_group", bw_group}, {"bw_down", bw_down}, {"bw_noop", bw_noop}, {"bw_plain", bw_plain}, {"bw_report", bw_report}, {"bw_report_flags", bw_report_flags},
    // The popup front ends (popups.c)
    {"pf_popp", pf_popp}, {"pf_popb", pf_popb}, {"pf_popt", pf_popt}, {"pf_parse_it", pf_parse_it}, {"pf_pick", pf_pick}, {"pf_unit", pf_unit},
    {"pf_pop2", pf_pop2}, {"pf_pop3", pf_pop3}, {"bp_pop", bp_pop},
    // the script popups' front ends and the preferences
    {"xp", xp_call}, {"xp_alien", xp_alien}, {"prefs", host_prefs},
    // MessageWin
    {"mw_message", mw_message},
    {"mw_many", mw_many},
    {"mw_base", mw_base},
    {"mw_current", mw_current},
    {"mw_tile", mw_tile},
    {"mw_clear", mw_clear},
    {"mw_select", mw_select},
    {"mw_select_tile", mw_select_tile},
    // PlanWin
    {"plan_line", plan_line}, {"plan_draw", plan_draw}, {"plan_mono", plan_mono}, {"plan_drawn", plan_drawn}, {"plan_view", plan_view},
    {"plan_opti", plan_opti}, {"plan_optif", plan_optif},
    // BaseWin's expenses
    {"set_word", set_word}, {"peek", peek_word},
    // vehdraw
    {"vd_byte", vd_byte}, {"vd_move", vd_move}, {"vd_stand", vd_stand}, {"vd_own", vd_own}, {"vd_turn", vd_turn}, {"md_units", md_units}, {"md_bases", md_bases},
    // the FLIC player
    {"flic_play", flic_play},
    // the EA movie decoders
    {"eav_play", eav_play}, {"ea_codec", scene_ea_codec},
    // NetMsg
    {"netmsg", host_netmsg}, {"netmsg_close", host_netmsg_close},
    // the network game's set-up window (netsetup.c)
    {"net_sends", host_net_sends},
    // WinMain's start-up, recorded by startprobe.c
    {"start_probe", scene_start_probe},
    {"net_call", host_net_call},
    // the trade window's and the Commlink panel's network paths (diplowin.c, multiwin.c)
    {"dw_call", host_dw_call}, {"dw_chat_state", host_dw_chat_state}, {"net_chat_state", host_net_chat_state}, {"mw_draw", host_mw_draw},
    // the credits
    {"credits_at", credits_at},
    {"amovie", host_amovie},
    // the file box
    {"copy_saves", copy_saves}, {"map_write", map_write}, {"undo_file", undo_file},
    // the front end
    {"time_controls", host_time_controls}};
static int host_pending = -1, host_args[4];

void scene_host(const char *name, int a, int b, int c, int d) {
    for (size_t i = 0; i < sizeof(host_table) / sizeof(host_table[0]); i++)
        if (!strcmp(host_table[i].name, name)) {
            host_pending = (int)i;
            host_args[0] = a, host_args[1] = b, host_args[2] = c, host_args[3] = d;
            return;
        }
    fprintf(stderr, "chiron: script: no host step \"%s\"\n", name);
}

static const struct open_entry *pending;

// "poke ADDR VALUE": set a word of the game's memory. Like an "open" it is only queued, and made from the game thread's
// message pump, never while shadow mode has state protected.
#define MAX_POKES 64
static struct {
    uint32_t addr, value;
    int or_in;  // set the bits of `value` and keep the rest
} pokes[MAX_POKES];
static int npokes;

void scene_poke(uint32_t addr, uint32_t value, int or_in) {
    if (npokes < MAX_POKES) pokes[npokes].addr = addr, pokes[npokes].value = value, pokes[npokes++].or_in = or_in;
}

void scene_open(const char *name) {
    for (size_t i = 0; i < sizeof(open_table) / sizeof(open_table[0]); i++)
        if (!strcmp(open_table[i].name, name)) {
            pending = &open_table[i];
            return;
        }
    fprintf(stderr, "chiron: script: no screen \"%s\" to open\n", name);
}

void scene_poll(void) {
    if (npokes && !hooks_protecting() && game_at(PREF_BASE)) {
        for (int i = 0; i < npokes; i++) {
            fprintf(stderr, "chiron: script: poke 0x%x = %u\n", pokes[i].addr, pokes[i].value);
            if (pokes[i].or_in) *(uint32_t *)game_at(pokes[i].addr) |= pokes[i].value;
            else *(uint32_t *)game_at(pokes[i].addr) = pokes[i].value;
        }
        npokes = 0;
    }
    if (host_pending >= 0 && !hooks_protecting() && game_at(PREF_BASE)) {
        int i = host_pending;
        host_pending = -1;
        fprintf(stderr, "chiron: script: host %s\n", host_table[i].name);
        int answer = host_table[i].fn(host_args[0], host_args[1], host_args[2], host_args[3]);
        fprintf(stderr, "chiron: script: host %s answered %d\n", host_table[i].name, answer);
    }
    if (!pending || hooks_protecting() || !game_at(PREF_BASE)) return;
    const struct open_entry *e = pending;
    pending = NULL;
    fprintf(stderr, "chiron: script: opening %s\n", e->name);
    typedef int (*fn4)(int, int, int, int);
    typedef int(__attribute__((thiscall)) * method)(void *self, int, int, int);
    if (e->unsuspend) *(uint32_t *)game_at(e->unsuspend) = 0;
    for (int n = 0; n <= e->repeat; n++)
        if (e->host) open_result = e->host(e->args[0], e->args[1], e->args[2], e->args[3]);
        else if (e->self) ((method)game_at(e->addr))(game_at(e->self), e->args[0], e->args[1], e->args[2]);  // (a method that answers nothing)
        else if (e->discard) ((fn4)game_at(e->addr))(e->args[0], e->args[1], e->args[2], e->args[3]);
        else open_result = ((fn4)game_at(e->addr))(e->args[0], e->args[1], e->args[2], e->args[3]);
    if (e->unsuspend) *(uint32_t *)game_at(e->unsuspend) = 1;
    fprintf(stderr, "chiron: script: %s answered %d\n", e->name, open_result);
}
