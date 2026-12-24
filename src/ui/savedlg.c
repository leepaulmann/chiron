// The save and load dialogs (save_game 0x5a9eb0, load_game 0x5aaab0, the map loader 0x5ab600 and the map saver 0x5abb90), the
// map files they read and write (0x5a9b20, 0x5a9c10), the default save name's year (0x5a9db0), the autosaves (0x5abd20, and
// 0x5abd10 which removes the newest) and the scenario editor's undo files (save 0x5abf20, restore 0x5abe40, wipe 0x5abec0).
// The survey's names are guesses; these are confirmed from the disassembly, and the names are our own (neither OpenSMACX nor
// Thinker has these bodies).
//
// The dialogs are free functions that build two objects on their stacks: the Load / Save file box (filebox.c), used over the
// main screen, and the game's small wrapper of the Windows file dialog (the class of 0x634be0, 0x51c bytes at most), used when
// the main screen is not showing or the preferences ask for it (WindowsFileBox). Chiron binds no comdlg32 export, so the
// Windows dialog never opens here; the scenes reach the file box. Both objects are taken down at the end as the originals
// inline it: the file box's destructor body (the game's own out-of-line copy, 0x408170, does the same steps), then the Windows
// dialog's (an empty function). The file box's functions are called at their game addresses, so CHIRON_SKIP=filebox still
// gives that class back; so are save.c's (save_daemon, load_daemon, map_data, the header reader and writer), which keep their
// own checks, and the popups (x_pop and its kind), which quiet.c holds while shadow mode has state protected.
//
// Rebuilt as one module (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=savedlg gives every function back. The checks
// are the scenes tests/scenes/savedlg_*.scene; each hooked function's plant is listed in the hook table.
//
// What stays with the original, and why (each is written below but not hooked):
// - save_map (0x5abb90, the scenario editor's Save Map): it always uses the Windows dialog (GetSaveFileNameA), which Chiron
//   does not provide; no scene can reach past it.
// - the removal of the newest autosave (0x5abd10): reached only from the Console's quit path, which ends the game.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the year written into a save
// name is formatted with snprintf (the original's itoa writes the same digits); digits are told by '0'..'9' (the original's
// isdigit indexes the CRT's table with a sign-extended character, which for bytes past 0x7f reads before the table).
#include "savedlg.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/game.h"
#include "../engine/win.h"
#include "ui.h"

// ---- Pure parts --------------------------------------------------------------------------------------------

static int is_digit(char c) { return c >= '0' && c <= '9'; }

void savedlg_name_year(char *name, int year) {
    if (!*name) return;
    for (char *c = name; *c; c++) {
        if (strlen(c) < 4) return;
        if (!is_digit(c[0]) || !is_digit(c[1]) || !is_digit(c[2]) || !is_digit(c[3]) || is_digit(c[4])) continue;
        if (c != name && is_digit(c[-1])) continue;
        char digits[0x50] = {0};
        snprintf(digits, sizeof digits, "%d", year);
        memcpy(c, digits, 4);
    }
}

const char *savedlg_file_part(const char *path) {
    const char *p = strrchr(path, '\\');
    if (!p) p = strrchr(path, ':');
    return p ? p + 1 : path;
}

void savedlg_load_label(char *out, int code, int map) {
    static const char *const game_suffix[] = {"NONE", "NOT", "OLD", "ERROR", "SECURITY"};
    static const char *const map_suffix[] = {"NONE", "NOT", "OLD"};
    strcpy(out, "LOAD");
    if (map) strcat(out, code >= 1 && code <= 3 ? map_suffix[code - 1] : "ERROR");
    else if (code >= 1 && code <= 5) strcat(out, game_suffix[code - 1]);
}

// ---- The game's data and code ------------------------------------------------------------------------------

enum {
    CONSOLE = 0x9156b0,        // the main screen (its Win is a virtual base)
    UI_MODE = 0x68f21c,        // 0 in a game; 2 while the replay runs
    END_FLAG = 0x9b2068,       // set when the game is to end after an ironman save, an e-mail save or a refused load
    MAP_OWNER = 0x939284,      // the faction whose map the player sees
    FACTION_DEFS = 0x946a50,   // the factions' rules, 0x59c each
    FACTION_DEF_SIZE = 0x59c,
    GENDER = 0x9bbfec, PLURAL = 0x9bbff0,  // the grammar the next parse_says takes
    SCENARIO_NAME = 0x9b2178,  // the scenario's file name
    LAST_SAVE = 0x9a66c9,      // the last save's name
    NO_NAME_SCN = 0x945d84, NO_NAME_SAV = 0x945d88,  // what those become when the player kept the offered name
    SCENARIO_DIR = 0x9b2078, SCENARIO_DIR_CHANGED = 0x9b2074,
    GAME_STATE = 0x9a64c0, GAME_RULES = 0x9a649c, PREFS = 0x9a6490, TURN = 0x9a64d4, DIFFICULTY = 0x9a64c4,
    FACTIONS = 0x96c9e0, FACTION_SIZE = 0x20cc,
    NET = 0x93f660, PBEM = 0x93a95c,
    NET_NAME = 0x811d1c, NET_KIND = 0x811e20,
    NUM_VEHS = 0x9a64c8, NUM_BASES = 0x9a64cc,
    EXT_SAV = 0x691b34, EXT_SCN = 0x691b38, EXT_MAP = 0x691b3c,  // pointers to the extensions
    MAP_NAME = 0x94a2bc,       // the map's name (0x4b characters)
    MAP_TILES = 0x94a30c, MAP_SIZE = 0x949884,
    MAP_WINS = 0x7d3c3c,       // the eight map windows
    UNDO_COUNT = 0x690d7c,     // which undo file a restore reads next
    SETTINGS_FLAG = 0x6970dc,
    LOADGAME_PIC = 0x6846d8,   // each faction's picture for the load summary
    DIFFICULTY_NAMES = 0x96c85c,
};
#define TEXT(addr) ((char *)game_at(addr))
static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret(*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

static int save_daemon(const char *name) { return CDECL_FN(int, 0x5a94f0, const char *)(name); }
static int load_daemon(const char *name, int linearize) { return CDECL_FN(int, 0x5a9760, const char *, int)(name, linearize); }
static int map_data(void *fp, int write, int extended) { return CDECL_FN(int, 0x5a9280, void *, int, int)(fp, write, extended); }
static int crt_rename(const char *from, const char *to) { return CDECL_FN(int, 0x6469f7, const char *, const char *)(from, to); }
static int year_of(int turn) { return CDECL_FN(int, 0x5c89a0, int)(turn); }
static void year_append(char *s) { CDECL_FN(void, 0x5c89b0, char *)(s); }
// The preferences' string (or `def`), from the ini file.
static char *prefs_text(const char *key, const char *def) { return CDECL_FN(char *, 0x59d980, const char *, const char *, int)(key, def, 0); }

static char *faction_def(int f, uint32_t off) { return TEXT(FACTION_DEFS + FACTION_DEF_SIZE * (uint32_t)f + off); }
static int32_t faction_def_word(int f, uint32_t off) { return *(int32_t *)faction_def(f, off); }

static int console_visible(void) {
    uint8_t *c = game_at(CONSOLE);
    return win_is_visible((struct game_win *)(c + (*(int32_t **)c)[1]));
}

// The file box (filebox.c) at its game addresses, and its file widget's two set-ups.
enum { FILEBOX_SIZE = 0x6058, FB_WIDGET = 0xa14 };
static void fb_ctor(void *fb) { THIS_FN(void *, 0x407350, void *)(fb); }
static void fb_init(void *fb) { THIS_FN(void, 0x407410, void *)(fb); }
static void fb_close(void *fb) { THIS_FN(void, 0x407910, void *)(fb); }
static char *fb_save_run(void *fb) { return THIS_FN(char *, 0x407920, void *)(fb); }
static char *fb_load_run(void *fb) { return THIS_FN(char *, 0x407a80, void *)(fb); }
static void fb_dtor(void *fb) { THIS_FN(void, 0x408170, void *)(fb); }
static void fb_set_name(void *fb, const char *s) { THIS_FN(void, 0x6141c0, void *, const char *)((uint8_t *)fb + FB_WIDGET, s); }
static void fb_add_pattern(void *fb, const char *s) { THIS_FN(void, 0x614140, void *, const char *)((uint8_t *)fb + FB_WIDGET, s); }
static void fb_widget_dtor(void *fb) { THIS_FN(void, 0x613900, void *)((uint8_t *)fb + FB_WIDGET); }

// The Windows file dialog's wrapper.
enum { WINDLG_SIZE = 0x51c };
static void wd_ctor(void *d) { THIS_FN(void *, 0x634be0, void *)(d); }
static void wd_dtor(void *d) { THIS_FN(void, 0x634c20, void *)(d); }
static char *wd_save_run(void *d) { return THIS_FN(char *, 0x634c30, void *)(d); }
static char *wd_load_run(void *d) { return THIS_FN(char *, 0x634cf0, void *)(d); }
static void wd_set_filter(void *d, const char *pattern, const char *label) {
    THIS_FN(void, 0x634db0, void *, const char *, const char *)(d, pattern, label);
}
static void wd_set_ext(void *d, const char *ext) { THIS_FN(void, 0x634e80, void *, const char *)(d, ext); }
static void wd_set_name(void *d, const char *name) { THIS_FN(void, 0x634ed0, void *, const char *)(d, name); }

static void both_end(void *fb, void *wd) {
    fb_dtor(fb);
    wd_dtor(wd);
}

// An undo file's name, "saves\\auto\\Scenario Editor Undo " and the number, with no extension; the prefix is one of three
// copies of that string, one for each function, as the original reads it (wipe 0x6913a0, restore 0x69137c, save 0x6913c4).
static void undo_name(char *out, uint32_t prefix, int n) { snprintf(out, 0x100, "%s%d", TEXT(prefix), n); }

// The undo files removed, the oldest first (wipe_undo's body, which load_game also inlines).
static void undo_wipe_files(void) {
    for (int i = 9; i >= 1; i--) {
        game_str_buffer[0] = 0;
        undo_name(game_str_buffer, 0x6913a0, i);
        game_remove(game_str_buffer);
    }
}

// ---- The map files -----------------------------------------------------------------------------------------

// The map written to a file (0x5a9b20): the name, with the map extension when it has none, opened for writing; "TERRANMAP", the
// version 5 and the map's records. Answers 0, or the step that failed (1 open, 2 version, 3 records), and a file that failed is
// removed. As in the original, the file is closed even when it could not be opened (the CRT's fclose then faults).
static int map_file_write(const char *name) {
    char path[0x100];
    path[0] = 0;
    strcat(path, name);
    if (!strchr(path, '.')) {
        strcat(path, ".");
        strcat(path, *(char **)game_at(EXT_MAP));
    }
    int result = 1;
    void *f = game_env_open(path, TEXT(0x690da8));  // "wb"
    if (f) {
        result = 2;
        CDECL_FN(int, 0x57d240, const char *, void *)(TEXT(0x690dac), f);  // "TERRANMAP"
        int32_t version = 5;
        if (game_fwrite(&version, 4, 1, f)) {
            result = 3;
            if (!map_data(f, 1, 0)) result = 0;
        }
    }
    game_fclose(f);
    if (result) game_remove(path);
    return result;
}

// A map read from a file (0x5a9c10): a saved game (the .SAV extension) gives its map ("TERRAN", version 0x56 or later), a map
// file its own ("TERRANMAP", version 5 or later). Before the records the map windows that hold a drawn view drop it, and after
// them the game has no units or bases, every square forgets its owner and its two lowest flags, and the map's set-up is redone
// (0x59a220). Answers 0, or 1 (no file), 2 (not a map), 3 (too old), 4 (records unreadable).
static int map_file_read(const char *name) {
    int saved_game = 0;
    const char *dot = strchr(name, '.');
    if (dot && !game_stricmp(dot + 1, *(char **)game_at(EXT_SAV))) saved_game = 1;
    void *f = game_env_open(name, TEXT(0x690db8));  // "rb"
    if (!f) return 1;
    char header[0x108];
    int result = 2;
    CDECL_FN(int, 0x57d1f0, char *, void *)(header, f);
    if (!strcmp(header, TEXT(saved_game ? 0x690dbc : 0x690dc4))) {  // "TERRAN", "TERRANMAP"
        result = 3;
        int32_t version;
        if (game_fread(&version, 4, 1, f) && version >= (saved_game ? 0x56 : 5)) {
            for (int i = 1; i < 8; i++) {
                uint8_t *w = *(uint8_t **)game_at(MAP_WINS + 4 * (uint32_t)i);
                if (w && *(int32_t *)(w + 0x1dd74)) {
                    *(int32_t *)(w + 0x1dd74) = 0;
                    game_map_win_close(w);
                }
            }
            *word(0x939294) = 0;
            result = 4;
            if (!map_data(f, 0, saved_game)) {
                *word(NUM_BASES) = 0;
                *word(NUM_VEHS) = 0;
                *word(0x939288) = 0;
                *word(0x93928c) = -1;
                uint8_t *tile = *(uint8_t **)game_at(MAP_TILES);
                for (int i = 0; i < *word(MAP_SIZE); i++, tile += 0x2c) {
                    tile[4] = 0;
                    *(uint32_t *)(tile + 8) &= ~3u;
                }
                *word(0x689374) = -1;
                memcpy(game_at(0x68fb4c), game_at(0x68fb20), 11 * 4);
                THIS_FN(void, 0x59a220, void *)(game_at(0x945b00));
                result = 0;
            }
        }
    }
    game_fclose(f);
    return result;
}

// ---- Saving ------------------------------------------------------------------------------------------------

static void UI_CDECL savedlg_name_year_hook(char *name) { savedlg_name_year(name, year_of(*word(TURN))); }

static void UI_CDECL savedlg_auto_save(void);

// A network game closed down after an ironman save.
static void net_close_down(void) {
    static const uint32_t cleared[] = {0x93e8c0, 0x93e8c4, 0x93e8c8, 0x93e8cc, 0x93e8f0, 0x93e8ec, 0x93e8fc, 0x93e8f8, 0x93e90c,
                                       0x93e938, 0x93e930, 0x93e934, 0x93e95c, 0x93e958, 0x93e8e0, 0x93e8e4, 0x93e8e8, 0x93e954,
                                       0x93e950, 0x93e940, 0x93e93c, 0x93e944, 0x93e8d0, 0x93e8d4, 0x93e968, 0x93e964, 0x93e8d8,
                                       0x93e8dc, 0x93e908};
    game_net_daemon_hang_up(game_at(0x93cd90));
    for (size_t i = 0; i < sizeof cleared / sizeof cleared[0]; i++) *word(cleared[i]) = 0;
    *word(0x93e960) = 0xff;
    memset(game_at(0x93e910), 0, 8 * 4);
    game_lock_clear(game_at(0x93e230));
    game_alpha_net_close(game_at(0x93cd90));
    *word(NET) = 0;
}

// save_game (0x5a9eb0): the game, or the scenario (`scenario`), saved under a name the player chooses. The name offered is the
// last one (the scenario's, or the last save's, with its year brought up to date), or one made of the folder, the faction, the
// word for "Mission Year", the leader and the year. The player's choice "?" means that made-up name. The name kept for next
// time is the chosen one without its extension, or nothing when the player kept the offered name; a scenario's save marks the
// game as a scenario and clears each faction's word 0x2084; a game's is kept in the preferences as the latest save. A failed
// save says so; an e-mail game ends after its save; an ironman save writes the autosaves, closes a network game and says so.
// Answers 1 when nothing was saved (or it failed, or in an e-mail game), else 0.
static int UI_CDECL savedlg_save_game(int scenario) {
    _Alignas(16) uint8_t wd[WINDLG_SIZE];
    _Alignas(16) uint8_t fb[FILEBOX_SIZE];
    wd_ctor(wd);
    fb_ctor(fb);
    if (console_visible() && !*word(UI_MODE)) fb_init(fb);

    int f = *word(MAP_OWNER);
    char *buf = game_str_buffer;
    buf[0] = 0;
    strcat(buf, scenario ? "scenarios\\" : "saves\\");
    *word(PLURAL) = 0;
    *word(GENDER) = faction_def_word(f, 0);
    strcat(buf, faction_def(f, 0x34));
    strcat(buf, " ");
    strcat(buf, game_label(0xb4));
    strcat(buf, " ");
    *word(GENDER) = faction_def_word(f, 0x2fc);
    *word(PLURAL) = faction_def_word(f, 0x300);
    strcat(buf, faction_def(f, 0x2e4));
    strcat(buf, ", ");
    year_append(buf);

    char name[0x100];
    strcpy(name, TEXT(scenario ? SCENARIO_NAME : LAST_SAVE));
    savedlg_name_year_hook(name);
    const char *offered = strlen(name) ? name : buf;
    wd_set_name(wd, offered);
    fb_set_name(fb, offered);
    char *ext = *(char **)game_at(scenario ? EXT_SCN : EXT_SAV);
    wd_set_ext(wd, ext);
    name[0] = 0;
    strcat(name, "*.");
    strcat(name, ext);
    wd_set_filter(wd, name, game_label(scenario ? 0x272 : 0x19d));
    name[0] = 0;
    strcat(name, ".");
    strcat(name, ext);
    fb_add_pattern(fb, name);

    int windows = game_prefs_get_2("WindowsFileBox", 0, 0);
    game_prefs_put_2("WindowsFileBox", windows, 0);
    char *chosen = console_visible() && !*word(UI_MODE) && !windows ? fb_save_run(fb) : wd_save_run(wd);
    game_do_all_draws();
    if (!chosen) {
        both_end(fb, wd);
        return 1;
    }

    char path[0x100], base[0x100];
    strcpy(path, chosen);
    if (!strcmp(path, "?")) strcpy(path, buf);
    strcpy(base, path);
    char *dot = strchr(base, '.');
    if (dot) *dot = 0;
    int kept = !game_stricmp(savedlg_file_part(base), savedlg_file_part(buf));
    if (scenario) {
        strcpy(TEXT(SCENARIO_NAME), kept ? TEXT(NO_NAME_SCN) : base);
        *word(GAME_STATE) |= 0x10;
        for (int i = 0; i < 8; i++) *word(FACTIONS + FACTION_SIZE * (uint32_t)i + 0x2084) = 0;
    } else {
        strcpy(TEXT(LAST_SAVE), kept ? TEXT(NO_NAME_SAV) : base);
        game_prefs_put("Latest Save", base);
    }

    if (save_daemon(path)) {
        game_parse_says(0, path, -1, -1);
        game_x_pop("SAVEFAILED", 0);
        game_do_all_draws();
        both_end(fb, wd);
        return 1;
    }
    if (*word(PBEM)) {
        *word(END_FLAG) = 1;
        both_end(fb, wd);
        return 1;
    }
    if (!scenario && (*word(GAME_RULES) & 0x400)) {
        savedlg_auto_save();
        *word(END_FLAG) = 1;
        if (*word(NET)) net_close_down();
        game_x_pop("IRONMAN", 0);
        game_do_all_draws();
    }
    both_end(fb, wd);
    return 0;
}

// The autosaves (0x5abd20), at each turn's end and after an ironman save: none in an e-mail game played without a network. In
// an ironman game (outside the scenario editor) the old ones are removed and the game saved as autosave 1. Otherwise every
// tenth turn the 30-turn copy is dropped and the 20 and 10 move up to 30 and 20 before the game is saved as 10; then each
// turn the 5 is dropped, 4..1 move up one, and the game is saved as 1.
static void UI_CDECL savedlg_auto_save(void) {
    if (*word(PBEM) && !*word(NET)) return;
    if ((*word(GAME_RULES) & 0x400) && !(*word(GAME_STATE) & 0x40)) {
        // Autosaves 30, 20, 10, 5, 4, 3 and 2.
        static const uint32_t old[] = {0x690f90, 0x690fbc, 0x690fe8, 0x691014, 0x691040, 0x69106c, 0x691098};
        for (int i = 0; i < 7; i++) game_remove(TEXT(old[i]));
        save_daemon(TEXT(0x691354));  // autosave 1, the extension added
        return;
    }
    if (*word(TURN) % 10 == 0) {
        game_remove(TEXT(0x6910c4));                // 30
        crt_rename(TEXT(0x69111c), TEXT(0x6910f0));  // 20 to 30
        crt_rename(TEXT(0x691174), TEXT(0x691148));  // 10 to 20
        save_daemon(TEXT(0x6911a0));                // 10
    }
    game_remove(TEXT(0x6911c8));                // 5
    crt_rename(TEXT(0x691220), TEXT(0x6911f4));  // 4 to 5
    crt_rename(TEXT(0x691278), TEXT(0x69124c));  // 3 to 4
    crt_rename(TEXT(0x6912d0), TEXT(0x6912a4));  // 2 to 3
    crt_rename(TEXT(0x691328), TEXT(0x6912fc));  // 1 to 2
    save_daemon(TEXT(0x691354));                // 1
}

// The newest autosave removed (0x5abd10, the quit path's; not hooked, see the header).
__attribute__((unused)) static void UI_CDECL savedlg_remove_autosave(void) { game_remove(TEXT(0x690f64)); }

// save_map (0x5abb90, the editor's Save Map; not hooked, see the header): the Windows dialog asks for a name (the map's, in the
// map extension); "?" means the game's text buffer. The name without its extension becomes the map's name and the latest map in
// the preferences, and the map is written.
__attribute__((unused)) static void UI_CDECL savedlg_save_map(void) {
    _Alignas(16) uint8_t wd[WINDLG_SIZE];
    wd_ctor(wd);
    wd_set_name(wd, TEXT(MAP_NAME));
    char *ext = *(char **)game_at(EXT_MAP);
    wd_set_ext(wd, ext);
    char pattern[0x200];
    pattern[0] = 0;
    strcat(pattern, "*.");
    strcat(pattern, ext);
    wd_set_filter(wd, pattern, game_label(0x19e));
    char *chosen = wd_save_run(wd);
    game_do_all_draws();
    if (chosen) {
        char path[0x100], base[0x200];
        strcpy(path, chosen);
        if (!strcmp(path, "?")) strcpy(path, game_str_buffer);
        strcpy(base, path);
        char *dot = strchr(base, '.');
        if (dot) *dot = 0;
        strncpy(TEXT(MAP_NAME), base, 0x4b);
        game_prefs_put("Latest Map", base);
        map_file_write(path);
    }
    wd_dtor(wd);
}

// ---- Loading -----------------------------------------------------------------------------------------------

// The load summary's lines: the difficulty, the faction's names, the leader, and the word for "Mission Year" with the year.
static void load_summary_says(void) {
    game_parse_say(0, *word(DIFFICULTY_NAMES + 4 * (uint32_t)*word(DIFFICULTY)), -1, -1);
    int f = *word(MAP_OWNER);
    *word(PLURAL) = 0;
    *word(GENDER) = faction_def_word(f, 0);
    game_parse_says(1, faction_def(f, 0x4c), -1, -1);
    *word(PLURAL) = 0;
    *word(GENDER) = faction_def_word(f, 0);
    game_parse_says(2, faction_def(f, 0x34), -1, -1);
    *word(GENDER) = faction_def_word(f, 0x2fc);
    *word(PLURAL) = faction_def_word(f, 0x300);
    game_parse_says(3, faction_def(f, 0x2e4), -1, -1);
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, game_label(0));
    strcat(game_str_buffer, " ");
    year_append(game_str_buffer);
    game_parse_says(4, game_str_buffer, -1, -1);
}

static void load_failed(const char *name, int code, int map) {
    game_parse_says(0, (char *)name, -1, -1);
    game_parse_num(0, code);
    savedlg_load_label(game_str_buffer, code, map);
    game_x_pop(game_str_buffer, 0);
    game_do_all_draws();
}

// load_game (0x5aaab0): a game, or a scenario (`scenario`), chosen in the file box (or the Windows dialog, when the preferences
// ask) and loaded (`linearize` passed on). The name offered is the latest in the preferences, else the folder's pattern; the
// chosen one, without its extension, becomes the latest unless it is an autosave. In a network game a load sends its name. A
// scenario then reloads the faction pictures, clears the editor's flags, shows or hides the editor's menu, and keeps its folder
// as the scenario folder. Outside network and e-mail games a game with a password on any faction but the first is refused (5).
// A failed load says why. A plain game shows its summary: the player who backs out of it chooses again (the file box set up
// again over its destroyed widget, as the original does); one who accepts it loses the editor's undo files. Answers 1 when
// nothing was chosen, else what the load answered.
static int UI_CDECL savedlg_load_game(int scenario, int linearize) {
    _Alignas(16) uint8_t wd[WINDLG_SIZE];
    _Alignas(16) uint8_t fb[FILEBOX_SIZE];
    wd_ctor(wd);
    fb_ctor(fb);
    int result;
again:
    fb_init(fb);
    char pattern[0x100], filter[0x100], name[0x100], base[0x150], old_dir[0x200];
    pattern[0] = 0;
    filter[0] = 0;
    strcat(pattern, scenario ? "scenarios\\*." : "saves\\*.");
    strcat(filter, "*.");
    char *ext = *(char **)game_at(scenario ? EXT_SCN : EXT_SAV);
    strcat(pattern, ext);
    strcat(filter, ext);
    strncpy(name, prefs_text(scenario ? "Latest Scenario" : "Latest Save", pattern), 0xff);
    if (!strlen(name)) strcpy(name, pattern);
    wd_set_name(wd, name);
    wd_set_ext(wd, ext);
    wd_set_filter(wd, filter, game_label(scenario ? 0x272 : 0x19d));
    pattern[0] = 0;
    strcat(pattern, ".");
    strcat(pattern, ext);
    fb_set_name(fb, name);
    fb_add_pattern(fb, pattern);
    int windows = game_prefs_get_2("WindowsFileBox", 0, 0);
    game_prefs_put_2("WindowsFileBox", windows, 0);
    char *chosen = windows ? wd_load_run(wd) : fb_load_run(fb);
    game_do_all_draws();
    if (!chosen) {
        both_end(fb, wd);
        return 1;
    }

    strcpy(name, chosen);
    strcpy(base, chosen);
    char *dot = strchr(base, '.');
    if (dot) *dot = 0;
    if (!strstr(base, "auto\\")) game_prefs_put(scenario ? "Latest Scenario" : "Latest Save", base);
    strcpy(old_dir, TEXT(SCENARIO_DIR));
    result = load_daemon(name, linearize);
    if (*word(NET) && !result) {
        TEXT(NET_NAME)[0] = 0;
        strcat(TEXT(NET_NAME), base);
        *word(NET_KIND) = (scenario != 0) + 2;
    }
    if (scenario) {
        for (int i = 1; i < 8; i++) game_load_faction_art(i);
        CDECL_FN(void, 0x453f70, void)();
        uint32_t state = (uint32_t)*word(GAME_STATE) & 0xf79fcf16u;
        *word(GAME_STATE) = (int32_t)state;
        void *menu = game_at(0x7b0cb8);
        if ((state & 0x80) && (state & 0x40)) UI_VCALL(void(UI_THIS *)(void *, int), menu, 4, 0);
        else UI_VCALL(void(UI_THIS *)(void *), menu, 8);
        char *dir = TEXT(SCENARIO_DIR);
        strcpy(dir, base);
        char *slash = strrchr(dir, '\\');
        if (slash) slash[1] = 0;
        else if (strlen(dir)) strcat(dir, "\\");
        game_prefs_use();
    }
    *word(SCENARIO_DIR_CHANGED) = strcmp(TEXT(SCENARIO_DIR), old_dir);
    CDECL_FN(void, 0x6003b0, char *)(TEXT(SCENARIO_DIR));
    int setup = scenario | (*word(GAME_STATE) & 0x10);
    if (!*word(NET) && !*word(PBEM)) {
        for (int i = 1; i < 8; i++)
            if (*word(FACTIONS + FACTION_SIZE * (uint32_t)i + 0x2088)) {
                game_x_pop2(*(char **)game_at(0x691b0c), "PASSWORDEDLOADATTEMPT", 0);
                if (!*word(UI_MODE)) *word(END_FLAG) = 1;
                both_end(fb, wd);
                return 5;
            }
    }
    if (result) {
        load_failed(name, result, 0);
    } else if (!setup) {
        for (int i = 1; i < 8; i++) game_load_faction_art(i);
        CDECL_FN(void, 0x453f70, void)();
        load_summary_says();
        int f = *word(MAP_OWNER);
        int answer = game_x_pops_11("LOADGAME", 0x40, *(void **)game_at(LOADGAME_PIC + 4 * (uint32_t)f), NULL);
        game_do_all_draws();
        if (answer < 0) {
            fb_close(fb);
            fb_widget_dtor(fb);
            goto again;
        }
        undo_wipe_files();
    }
    if (~*word(PREFS) & 0x20000000) *word(SETTINGS_FLAG) |= 4;
    else *word(SETTINGS_FLAG) &= ~4;
    both_end(fb, wd);
    return result;
}

// The map loader (0x5ab600, the editor's Load Map and the Start Game map file): always the file box, over map files and saved
// games, offering the latest map from the preferences (else the maps folder's pattern). The chosen name, without its
// extension, becomes the latest map, and the map is read. In a network game a read map sends its name; otherwise a failed read
// says why. Answers 1 when nothing was chosen, else what the read answered.
static int UI_CDECL savedlg_load_map(void) {
    _Alignas(16) uint8_t wd[WINDLG_SIZE];
    _Alignas(16) uint8_t fb[FILEBOX_SIZE];
    wd_ctor(wd);
    fb_ctor(fb);
    fb_init(fb);
    char pattern[0x100], name[0x200], def[0x100], base[0x200];
    pattern[0] = 0;
    strcat(pattern, ".");
    strcat(pattern, *(char **)game_at(EXT_MAP));
    fb_add_pattern(fb, pattern);
    pattern[0] = 0;
    strcat(pattern, ".");
    strcat(pattern, *(char **)game_at(EXT_SAV));
    fb_add_pattern(fb, pattern);
    def[0] = 0;
    strcat(def, "maps\\*.");
    strcat(def, *(char **)game_at(EXT_MAP));
    strncpy(name, prefs_text("Latest Map", def), 0xff);
    if (!strlen(name)) strcpy(name, def);
    fb_set_name(fb, name);
    char *chosen = fb_load_run(fb);
    game_do_all_draws();
    if (!chosen) {
        both_end(fb, wd);
        return 1;
    }
    strcpy(name, chosen);
    strcpy(base, chosen);
    char *dot = strchr(base, '.');
    if (dot) *dot = 0;
    game_prefs_put("Latest Map", base);
    int result = map_file_read(name);
    if (*word(NET) && !result) {
        TEXT(NET_NAME)[0] = 0;
        strcat(TEXT(NET_NAME), base);
        *word(NET_KIND) = 1;
    } else if (result) {
        load_failed(name, result, 1);
    }
    both_end(fb, wd);
    return result;
}

// ---- The editor's undo files -------------------------------------------------------------------------------

// An undo step taken (0x5abf20, before each of the editor's changes, when the preferences' bit 2 asks): undo 9 is removed, and
// then each file is renamed down by one, 9 to 8 and on to 2 to 1; the original passes rename its arguments that way round, so
// a rename succeeds only where the lower number is missing, and the files mostly stay where they are. Last the game is saved
// as undo 1, which save_daemon gives the extension the other undo functions never add: their names are without one.
static void UI_CDECL savedlg_undo_save(void) {
    if (!(*word(PREFS) & 2)) return;
    *word(UNDO_COUNT) = 1;
    char newer[0x100], older[0x100];
    older[0] = 0;
    for (int i = 9; i >= 1; i--) {
        newer[0] = 0;
        undo_name(newer, 0x6913c4, i);
        if (!strlen(older)) game_remove(newer);
        else crt_rename(older, newer);
        strcpy(older, newer);
    }
    save_daemon(older);
}

// An undo file read back (0x5abe40): going forward (`dir` below 0, the editor's Redo) the count steps back first, to 1 at
// least; the file of the count is loaded, and going back (`dir` above 0, Undo) the count then steps on, to 9 at most.
static void UI_CDECL savedlg_undo_restore(int dir) {
    if (dir < 0 && *word(UNDO_COUNT) > 1) --*word(UNDO_COUNT);
    game_str_buffer[0] = 0;
    undo_name(game_str_buffer, 0x69137c, *word(UNDO_COUNT));
    if (dir > 0 && *word(UNDO_COUNT) < 9) ++*word(UNDO_COUNT);
    load_daemon(game_str_buffer, 0);
}

// wipe_undo (0x5abec0, when a new game is set up): the undo files removed.
static void UI_CDECL savedlg_wipe_undo(void) { undo_wipe_files(); }

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec
#define SEH_START PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00  // push ebp; mov ebp, esp; mov eax, fs:[0]

// Each hooked function with the plant (a wrong value) that changed snaps of the savedlg scenes.
static const struct hook savedlg_hooks[] = {
    // Version 4 written: the map loader refuses the file (savedlg_map, map-loaded and on).
    UI_HOOK(0x5a9b20, map_file_write, PROLOGUE, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),  // ...; sub esp, 0x100
    // A map file needing version 6: the load fails (savedlg_map, map-loaded and on).
    UI_HOOK(0x5a9c10, map_file_read, PROLOGUE, 0x81, 0xec, 0x08, 0x01, 0x00, 0x00),
    // The year one too high: the last save's name offered with it (savedlg_save, save-last).
    UI_HOOK(0x5a9db0, savedlg_name_year_hook, PROLOGUE, 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00),
    // The made-up name built with the label 0xb5 (savedlg_save, save-open, save-made-up and on).
    UI_HOOK(0x5a9eb0, savedlg_save_game, SEH_START),
    // The summary's CANCEL ends the load in place of opening the box again (savedlg_load, load-again and on).
    UI_HOOK(0x5aaab0, savedlg_load_game, SEH_START),
    // "Latest Map" stored as "maps\\x": the next box opens on another name (savedlg_map, map-again, map-third).
    UI_HOOK(0x5ab600, savedlg_load_map, SEH_START),
    // Not hooked (see the header): the Windows dialog only.
    // UI_HOOK(0x5abb90, savedlg_save_map, PROLOGUE, 0x6a, 0xff, 0x68, 0x2a, 0x22, 0x66, 0x00),
    // Not hooked (see the header): the quit path only.
    // UI_HOOK(0x5abd10, savedlg_remove_autosave, 0x68, 0x64, 0x0f, 0x69, 0x00),
    // The tenth turn's copy skipped: autosave 10 read from the game's folder (savedlg_auto, auto-10 and on).
    UI_HOOK(0x5abd20, savedlg_auto_save, 0xa1, 0x5c, 0xa9, 0x93, 0x00),  // mov eax, [0x93a95c]
    // Undo 2 read whatever the count (savedlg_undo, undo-3 and on).
    UI_HOOK(0x5abe40, savedlg_undo_restore, PROLOGUE, 0x83, 0xec, 0x50),
    // Nothing removed: the last restore finds undo 1 (savedlg_undo, wiped and on).
    UI_HOOK(0x5abec0, savedlg_wipe_undo, PROLOGUE, 0x83, 0xec, 0x50),
    // The count set to 2: the first restore reads undo 2 (savedlg_undo, undo-2 and on).
    UI_HOOK(0x5abf20, savedlg_undo_save, PROLOGUE, 0x81, 0xec, 0x50, 0x02, 0x00, 0x00),
};

struct hook_module savedlg_module = {"savedlg", savedlg_hooks, UI_HOOK_COUNT(savedlg_hooks), NULL, NULL, -1};
