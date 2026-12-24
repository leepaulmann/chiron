// The preferences file (Alpha Centauri.ini, section "Alpha Centauri"): its reads and writes, 0x59d980-0x59e5d0.
//
// Every read goes through GetPrivateProfileStringA into the game's line buffer (the pointer at 0x9b7d00, 0x100 bytes),
// after which the text reader's position (0x9b7cf0) is set to the line (0x9b7cf8), so that the text reader's
// number and binary parsers (text_item_number 0x5fd740, text_item_binary 0x5fd7a0) take the values from it. A read
// honours the file only when its "Prefs Format" says 12; otherwise (or when the caller asks for the defaults) the
// default is copied into the line. The defaults are built in the game's scratch text (0x9b86a0) as the original builds
// them, with _itoa and strcat, and that text is left there as the original leaves it.
//
// prefs_get (0x59d980; the survey's "format check"): a key's text, or its default. prefs_default (0x59da20) and
// prefs_default_2 (0x59daa0): the defaults of the two preference words, which hang on the "Laptop" key. prefs_get_2
// (0x59db40): a key's number (read without the format check). prefs_fac_load (0x59dbd0): in Alien Crossfire the
// factions' files chosen for the seven places. prefs_load (0x59dcf0): every setting into the game's words (0x94b350 to
// 0x94b49c, the language at 0x9bc054). prefs_put (0x59e510) and prefs_put_2 (0x59e530, a number in decimal or as
// binary digits): one key written. prefs_save (0x59e5d0): every setting written, the factions' files too when asked.
//
// The binary digits of a word are written from bit 31 down, the leading zeros left out down to bit 7, so at least
// eight digits; prefs_load's first one is appended to the "0" prefs_get_2 leaves in the scratch text, so its default
// starts with an extra zero (a quirk kept; the binary reader doesn't mind it).
//
// Shadow mode: no checks (the writes are a file, and the same code runs in on and shadow mode). quiet.c's holds on
// prefs_save, prefs_put and prefs_put_2 are chained in front of these (hooks_apply), so a check still holds them, and
// prefs_save's own calls of prefs_put_2 go through the game's address as the original's do. Checked by
// tests/scenes/prefs.scene, which runs each function from the script host and compares the file and the words.
//
// Differences from OpenSMACX/Thinker: Thinker names prefs_get, prefs_load, prefs_save, prefs_put and default_prefs;
// the rest are our names. prefs_load's _atoi calls whose answers it throws away are left out (they have no effects).
#include "prefs.h"

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "shadow.h"

// ---- The pure part --------------------------------------------------------------------------------------------------

void prefs_binary(char *out, uint32_t bits, const char *one, const char *zero) {
    int started = 0;
    for (int bit = 31; bit >= 0; bit--) {
        if (bits & (1u << bit)) {
            started = 1;
            strcat(out, one);
        } else if (started || bit < 8) {
            strcat(out, zero);
        }
    }
}

// ---- The game's data and code by address -------------------------------------------------------------------------

enum {
    INI_FILE = 0x6900cc,        // char *: the file
    INI_SECTION = 0x6900d0,     // char *: its section
    LINE = 0x9b7d00,            // char *: the line buffer the reads fill
    LINE_START = 0x9b7cf8,      // char *: the line
    LINE_POS = 0x9b7cf0,        // char *: where the text reader is in it
    LANGUAGE = 0x9bc054,
    IMP_GET_PROFILE = 0x669108, // GetPrivateProfileStringA, through the import table (the journal and shims sit there)
    IMP_PUT_PROFILE = 0x669104, // WritePrivateProfileStringA
    CRT_ATOI = 0x645da7,
    FACTION_FILES = 0x946ff0,   // faction 1's file name (faction_defs[1].filename); its search key 0x18 further on
    FACTION_REC = 0x59c,
    // The words the settings live in.
    P_DIFFICULTY = 0x94b350, P_FACTION = 0x94b354, P_MAP_TYPE = 0x94b35c, P_TOP_MENU = 0x94b360,
    P_PREFS = 0x94b464, P_MORE_PREFS = 0x94b468, P_ANNOUNCE = 0x94b46c, P_RULES = 0x94b470, P_SEMAPHORE = 0x94b474,
    P_TIME_CONTROLS = 0x94b478, P_CUSTOMIZE = 0x94b47c, P_CUSTOM_WORLD = 0x94b480, P_CUSTOM_WORLD_END = 0x94b49c,
    // The keys and texts (each function has its own copies).
    S_STAR = 0x6900c8, S_ZERO = 0x6900fc, S_PREFS_FORMAT = 0x690100, S_LAPTOP = 0x690110, S_LAPTOP_2 = 0x690118,
    S_FACTION = 0x690120, S_SPACE = 0x682820, S_LANGUAGE = 0x690128, S_DIFFICULTY = 0x690134, S_MAP_TYPE = 0x690140,
    S_TOP_MENU = 0x69014c, S_FACTION_2 = 0x690158, S_PREFERENCES = 0x690168, S_MORE_PREFERENCES = 0x69017c,
    S_EIGHT_ZEROS = 0x690190, S_SEMAPHORE = 0x69019c, S_CUSTOMIZE = 0x6901a8, S_RULES = 0x6901bc, S_ANNOUNCE = 0x6901cc,
    S_WORLD_FIRST = 0x6901d8, S_WORLD_NEXT = 0x6901dc, S_CUSTOM_WORLD = 0x6901e0, S_TIME_CONTROLS = 0x6901f0,
    S_PUT_ONE = 0x690200, S_PUT_ZERO = 0x690204,
    S_W_PREFS_FORMAT = 0x690208, S_W_DIFFICULTY = 0x690218, S_W_MAP_TYPE = 0x690224, S_W_TOP_MENU = 0x690230,
    S_W_FACTION = 0x69023c, S_W_PREFERENCES = 0x690244, S_W_MORE_PREFERENCES = 0x690250, S_W_SEMAPHORE = 0x690264,
    S_W_ANNOUNCE = 0x690270, S_W_RULES = 0x69027c, S_W_CUSTOMIZE = 0x690284, S_W_CUSTOM_WORLD = 0x690290,
    S_W_TIME_CONTROLS = 0x6902a0, S_W_FACTION_N = 0x6902b0, S_COMMA = 0x682e90,
    // The binary digits' texts of prefs_load's three defaults, the rules' and the announcements'.
    S_L1_ONE = 0x690160, S_L1_ZERO = 0x690164, S_L2_ONE = 0x690174, S_L2_ZERO = 0x690178, S_L3_ONE = 0x6901b4,
    S_L3_ZERO = 0x6901b8, S_L4_ONE = 0x6901c4, S_L4_ZERO = 0x6901c8,
    // The defaults (prefs_default, prefs_default_2 and the two constants 0x59db20, 0x59db30).
    DEFAULT_PREFS = 0xbbe1dd96, DEFAULT_PREFS_LAPTOP = 0xa3e1dd16, DEFAULT_PREFS_2 = 0x3a7168,
    DEFAULT_PREFS_2_LAPTOP = 0x327168, DEFAULT_RULES = 0x1a0e, DEFAULT_ANNOUNCE = 0x3c3a9,
    PREFS_FORMAT = 12,
};

static char *text(uint32_t addr) { return (char *)game_at(addr); }
static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static char *line(void) { return *(char **)game_at(LINE); }
static char *str(void) { return game_str_buffer; }

typedef uint32_t(__attribute__((stdcall)) * get_profile_fn)(const char *, const char *, const char *, char *, uint32_t,
                                                             const char *);
typedef int(__attribute__((stdcall)) * put_profile_fn)(const char *, const char *, const char *, const char *);

// A key read into the line buffer, its default when it is missing.
static void get_profile(const char *key, const char *def) {
    (*(get_profile_fn *)game_at(IMP_GET_PROFILE))(*(char **)game_at(INI_SECTION), key, def, line(), 0x100,
                                                  *(char **)game_at(INI_FILE));
}
static int put_profile(const char *key, const char *value) {
    return (*(put_profile_fn *)game_at(IMP_PUT_PROFILE))(*(char **)game_at(INI_SECTION), key, value,
                                                         *(char **)game_at(INI_FILE));
}
// The text reader put at the start of the line.
static void line_reset(void) { *(char **)game_at(LINE_POS) = *(char **)game_at(LINE_START); }
static int crt_atoi(const char *s) { return ((int (*)(const char *))game_at(CRT_ATOI))(s); }
// The scratch text set to a number, as _itoa and strcat build it.
static void str_number(int value) {
    char n[0x50];
    snprintf(n, sizeof n, "%d", value);
    str()[0] = 0;
    strcat(str(), n);
}
static void str_cat_number(int value) {
    char n[0x50];
    snprintf(n, sizeof n, "%d", value);
    strcat(str(), n);
}

// The key's text into the line, or the default when the caller asks for it or the file's format is not 12.
static void get_checked(const char *key, const char *def, int use_default) {
    if (!use_default) {
        get_profile(text(S_PREFS_FORMAT), text(S_ZERO));
        if (crt_atoi(line()) == PREFS_FORMAT) {
            get_profile(key, def);
            return;
        }
    }
    strcpy(line(), def);
}

// ---- Reads ----------------------------------------------------------------------------------------------------------

// prefs_get (0x59d980): the key's text (the line; the answer is the line's start).
static char *prefs_get(char *key, char *def, int use_default) {
    get_checked(key, def, use_default);
    line_reset();
    return *(char **)game_at(LINE_START);
}

// The defaults of the preference words: one value or another by whether the file's key (the "Laptop" key; prefs_load
// reads it through prefs_get_2) is set.
static uint32_t laptop_default(uint32_t key, uint32_t laptop, uint32_t plain) {
    str_number(0);
    get_profile(text(key), str());
    line_reset();
    return crt_atoi(*(char **)game_at(LINE_START)) ? laptop : plain;
}
// prefs_default (0x59da20) and prefs_default_2 (0x59daa0).
static uint32_t prefs_default(void) { return laptop_default(S_LAPTOP, DEFAULT_PREFS_LAPTOP, DEFAULT_PREFS); }
static uint32_t prefs_default_2(void) { return laptop_default(S_LAPTOP_2, DEFAULT_PREFS_2_LAPTOP, DEFAULT_PREFS_2); }

// prefs_get_2 (0x59db40): the key's number, or `def` when the caller asks for the defaults (no format check).
static int prefs_get_2(char *key, int def, int use_default) {
    str_number(def);
    if (use_default) strcpy(line(), str());
    else get_profile(key, str());
    line_reset();
    return crt_atoi(*(char **)game_at(LINE_START));
}

// prefs_fac_load (0x59dbd0): in Alien Crossfire, the files of the factions in places 1 to 7 ("Faction N"), each into
// the faction's file name and search key; the file's own when its format is 12.
static void prefs_fac_load(void) {
    for (int i = 1; i < 8; i++) {
        if (!*game_expansion) continue;
        char *name = text(FACTION_FILES + (uint32_t)(i - 1) * FACTION_REC);
        str()[0] = 0;
        strcat(str(), text(S_FACTION));
        strcat(str(), text(S_SPACE));
        str_cat_number(i);
        get_checked(str(), name, 0);
        line_reset();
        strcpy(name, line());
        strcpy(name + 0x18, line());
    }
}

// A number read without the format check, through the text reader.
static int read_number(uint32_t key, int def) {
    str_number(def);
    get_profile(text(key), str());
    line_reset();
    return game_text_item_number();
}

// A word read as binary digits, its default `bits` (appended to whatever the scratch text holds).
static int read_binary(uint32_t key, uint32_t bits, uint32_t one, uint32_t zero, int use_default) {
    prefs_binary(str(), bits, text(one), text(zero));
    get_checked(text(key), str(), use_default);
    line_reset();
    return game_text_item_binary();
}

// prefs_load (0x59dcf0): every setting into the game's words; with `use_default` the defaults (but the language,
// difficulty, map type, top menu, faction and customization are read from the file whatever it says).
static void prefs_load(int use_default) {
    str_number(0);
    get_profile(text(S_LANGUAGE), str());
    line_reset();
    *word(LANGUAGE) = crt_atoi(*(char **)game_at(LINE_START));  // (0x627100 sets it)
    *word(P_DIFFICULTY) = read_number(S_DIFFICULTY, 0);
    *word(P_MAP_TYPE) = read_number(S_MAP_TYPE, 0);
    *word(P_TOP_MENU) = read_number(S_TOP_MENU, 0);
    *word(P_FACTION) = read_number(S_FACTION_2, 1);

    str()[0] = 0;
    uint32_t prefs = prefs_get_2(text(S_LAPTOP), 0, 0) ? DEFAULT_PREFS_LAPTOP : DEFAULT_PREFS;
    if (*word(P_DIFFICULTY) < 2) prefs |= 0x20;
    *word(P_PREFS) = read_binary(S_PREFERENCES, prefs, S_L1_ONE, S_L1_ZERO, use_default);

    uint32_t more = prefs_get_2(text(S_LAPTOP_2), 0, 0) ? DEFAULT_PREFS_2_LAPTOP : DEFAULT_PREFS_2;
    str()[0] = 0;
    *word(P_MORE_PREFS) = read_binary(S_MORE_PREFERENCES, more, S_L2_ONE, S_L2_ZERO, use_default);

    get_checked(text(S_SEMAPHORE), text(S_EIGHT_ZEROS), use_default);
    line_reset();
    *word(P_SEMAPHORE) = game_text_item_binary();

    *word(P_CUSTOMIZE) = read_number(S_CUSTOMIZE, 0);

    str()[0] = 0;
    *word(P_RULES) = read_binary(S_RULES, DEFAULT_RULES, S_L3_ONE, S_L3_ZERO, use_default);
    str()[0] = 0;
    *word(P_ANNOUNCE) = read_binary(S_ANNOUNCE, DEFAULT_ANNOUNCE, S_L4_ONE, S_L4_ZERO, use_default);

    str()[0] = 0;
    for (int i = 0; i < 7; i++) strcat(str(), text(i ? S_WORLD_NEXT : S_WORLD_FIRST));
    get_checked(text(S_CUSTOM_WORLD), str(), use_default);
    line_reset();
    for (uint32_t p = P_CUSTOM_WORLD; p < P_CUSTOM_WORLD_END; p += 4) *word(p) = game_text_item_number();

    prefs_get_2(text(S_TIME_CONTROLS), 1, use_default);
    *word(P_TIME_CONTROLS) = game_text_item_number();
}

// ---- Writes ---------------------------------------------------------------------------------------------------------

// prefs_put (0x59e510): one key's text.
static int prefs_put(char *key, char *value) { return put_profile(key, value); }

// prefs_put_2 (0x59e530): one key's number, as binary digits when `binary` is set.
static int prefs_put_2(char *key, int value, int binary) {
    str()[0] = 0;
    if (binary) prefs_binary(str(), (uint32_t)value, text(S_PUT_ONE), text(S_PUT_ZERO));
    else str_cat_number(value);
    return put_profile(key, str());
}

static void put_number(uint32_t key, int value) {
    str_number(value);
    put_profile(text(key), str());
}
static void put_binary(uint32_t key, uint32_t value) {
    str()[0] = 0;
    prefs_binary(str(), value, text(S_PUT_ONE), text(S_PUT_ZERO));
    put_profile(text(key), str());
}
// prefs_put_2 by the game's address, as the original calls it (quiet.c holds it there in a check).
static void put_2(uint32_t key, int value, int binary) {
    ((int (*)(char *, int, int))game_at(0x59e530))(text(key), value, binary);
}

// prefs_save (0x59e5d0): every setting, and in Alien Crossfire, when `factions` is set, the factions' files.
static void prefs_save(int factions) {
    put_number(S_W_PREFS_FORMAT, PREFS_FORMAT);
    put_number(S_W_DIFFICULTY, *word(P_DIFFICULTY));
    put_number(S_W_MAP_TYPE, *word(P_MAP_TYPE));
    put_number(S_W_TOP_MENU, *word(P_TOP_MENU));
    put_number(S_W_FACTION, *word(P_FACTION));
    put_binary(S_W_PREFERENCES, (uint32_t)*word(P_PREFS));
    put_binary(S_W_MORE_PREFERENCES, (uint32_t)*word(P_MORE_PREFS));
    put_2(S_W_SEMAPHORE, *word(P_SEMAPHORE), 1);
    put_2(S_W_ANNOUNCE, *word(P_ANNOUNCE), 1);
    put_2(S_W_RULES, *word(P_RULES), 1);
    put_2(S_W_CUSTOMIZE, *word(P_CUSTOMIZE), 0);
    str()[0] = 0;
    for (uint32_t p = P_CUSTOM_WORLD; p < P_CUSTOM_WORLD_END; p += 4) {
        str_cat_number(*word(p));
        strcat(str(), text(S_COMMA));
    }
    put_profile(text(S_W_CUSTOM_WORLD), str());
    put_2(S_W_TIME_CONTROLS, *word(P_TIME_CONTROLS), 0);
    if (!factions) return;
    for (int i = 1; i < 8; i++) {
        if (!*game_expansion) continue;
        str()[0] = 0;
        strcat(str(), text(S_W_FACTION_N));
        strcat(str(), text(S_SPACE));
        str_cat_number(i);
        put_profile(str(), text(FACTION_FILES + (uint32_t)(i - 1) * FACTION_REC));
    }
}

// ---- Hooks ------------------------------------------------------------------------------------------------------------

// No checks: the shadow entry is the function itself (as src/ui/ui.h's UI_HOOK).
#define PREFS_HOOK(addr, name, ...)                                                                                 \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, \
     &(void *){0}, &(struct hook_stats){#name}}
#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
#define SUB_ESP_50 PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x50  // sub esp, 0x50
#define SUB_ESP_54 PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x54

static const struct hook prefs_hooks[] = {
    PREFS_HOOK(0x59d980, prefs_get, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x10),  // mov eax, [ebp+16]
    PREFS_HOOK(0x59da20, prefs_default, SUB_ESP_50),
    PREFS_HOOK(0x59daa0, prefs_default_2, SUB_ESP_50),
    PREFS_HOOK(0x59db40, prefs_get_2, SUB_ESP_50),
    PREFS_HOOK(0x59dbd0, prefs_fac_load, SUB_ESP_50),
    PREFS_HOOK(0x59dcf0, prefs_load, SUB_ESP_54),
    PREFS_HOOK(0x59e510, prefs_put, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0xcc, 0x00, 0x69, 0x00),  // mov eax, [0x6900cc]
    PREFS_HOOK(0x59e530, prefs_put_2, SUB_ESP_50),
    PREFS_HOOK(0x59e5d0, prefs_save, SUB_ESP_54),
};

struct hook_module prefs_module = {"prefs", prefs_hooks, HOOK_COUNT(prefs_hooks), NULL, NULL, -1};
