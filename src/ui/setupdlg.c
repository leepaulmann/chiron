// The Start Game setup dialogs: the chain of pop-up lists and popups a new game walks before its map is built. map_menu
// (MAPMENU: a random map, a customized one, the Planet maps, a map file) runs size_of_planet (WORLDSIZE, or a custom size),
// custom_planet (ocean, erosion, life and clouds, each a list with three pictures) and config_game (difficulty, the rules,
// the faction, its names), which then builds the world and sets the game up. Quick Start runs the same functions with the
// choices saved in the preferences, and the scenario menu runs config_game and size_of_planet in their other modes.
// purge_rivals is the step config_game takes after the world is built in an Alien Crossfire game.
//
// These are not methods of one class but free functions that build a SetupWin (setupwin.c) and a Popup on their stacks;
// they are kept together as one module (see "Rebuilding a screen" in CLAUDE.md), so CHIRON_SKIP=setupdlg gives them all back.
// What they show, in what order, and what they write are the original's. The SetupWin's constructor, destructor and do_menu_2
// (setupwin.c leaves them with the original) are called at their game addresses; the Popup is taken down member by member
// as the originals inline it (console.c's popup_end). The two objects are taken down in the order each original path does,
// since each puts back the game's string list head (0x9b3374) that it saved when built.
//
// Checked by the scenes tests/scenes/setupdlg_*.scene (map: the map menu, world size, custom size and planet lists; config:
// the Planet maps, difficulty, rules and rules dialog; faction: the faction picker's paths, the names popups and the game
// started; quick: Quick Start; purge: purge_rivals called by the script host on a loaded first turn). The callees these
// functions reach that are still the original's are called at their addresses: the SetupWin's constructor, destructor and
// list (setupwin.c leaves them unhooked), the faction picker's init, show and selection callback, the faction file reader,
// the rules dialog, the map file loaders, the climate, world_build, the game's set-up, the landing message, and time controls.
//
// Differences from the original that can't be seen: the exception frames are not reproduced. Differences from
// OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "setupdlg.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/scroll.h"
#include "../engine/win.h"

// ---- The pure parts -----------------------------------------------------------------------------------------

int setupdlg_random_ocean(int r) {
    int v = (r % 7 + 1) / 2;
    if (v < 0) v = 0;
    else if (v > 2) v = 2;
    return 2 - v;
}

int setupdlg_random_erosion(int r) { return (r % 6 + 5) / 5; }

int setupdlg_clamp_side(int v) { return v < 0x10 ? 0x10 : v > 0x100 ? 0x100 : v; }

static char digit_of(int setting) {
    int v = setting + 1;
    if (v < 1) v = 1;
    else if (v > 3) v = 3;
    return (char)('0' + v);
}

void setupdlg_planet_pcx(char *name, int setting, int index, int ocean, int clouds, int life) {
    // The original fills the three digits in a different order for each setting; the result is the same.
    name[1] = setting == 1 ? (char)('1' + index) : digit_of(ocean);
    name[3] = setting == 6 ? (char)('1' + index) : digit_of(life);
    name[5] = setting == 5 ? (char)('1' + index) : digit_of(clouds);
}

// The rules dialog's boxes, in its order: each the rules bit (or game state bit) it stands for; box 11 is shown checked when
// its bit (0x100) is clear.
static const uint32_t box_rule[16] = {0x800, 0x2, 0x8, 0x4, 0x1000, 0x1, 0x10, 0x20, 0x4000, 0x200, 0x40, 0x100, 0x2000, 0x8000, 0x80, 0x400};
enum { BOX_INVERTED = 11, BOX_STATE_A = 16, BOX_STATE_B = 17, STATE_A = 0x800000, STATE_B = 0x1000000 };

uint32_t setupdlg_rules_to_boxes(uint32_t rules, uint32_t state) {
    uint32_t boxes = 0;
    for (int i = 0; i < 16; i++) {
        int set = (rules & box_rule[i]) != 0;
        if (i == BOX_INVERTED) set = !set;
        if (set) boxes |= 1u << i;
    }
    if (state & STATE_A) boxes |= 1u << BOX_STATE_A;
    if (state & STATE_B) boxes |= 1u << BOX_STATE_B;
    return boxes;
}

uint32_t setupdlg_boxes_to_rules(uint32_t boxes, uint32_t *state_bits) {
    uint32_t rules = 0;
    for (int i = 0; i < 16; i++) {
        int set = (boxes >> i) & 1;
        if (i == BOX_INVERTED) set = !set;
        if (set) rules |= box_rule[i];
    }
    *state_bits = (boxes & (1u << BOX_STATE_A) ? STATE_A : 0) | (boxes & (1u << BOX_STATE_B) ? STATE_B : 0);
    return rules;
}

// ---- The game's data and functions --------------------------------------------------------------------------

enum {
    TOP_MENU_WIN = 0x945824,  // the title screen's window
    BUILD_WORLD = 0x945820,   // set when the chosen map is to be built (a random one), clear for a map loaded
    MAP_CHOICE = 0x94b35c,    // the map menu's line last chosen (saved in the preferences)
    PLANET_PREFS = 0x94b480,  // [7] the settings last chosen: world size, then the six of custom_planet
    RULES_FILE = 0x691afc,    // the rules file's name (alphax.txt)
    DRAW_STATE_MAP = 8,
};

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret(*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }

// ---- The Popup and the SetupWin the dialogs keep on their stacks -------------------------------------------------

enum { POPUP_SIZE = 0x5400, POP_PICKED = 0xa44, POP_DIALOGS = 0x21d0, POP_ON_SELECT = 0x220c, POP_EDITS = 0x22c8,
       POP_BUTTON = 0x3100 };
enum { SETUPWIN_SIZE = 0x16a0, SW_PICS = 0xa1c, SW_PIC_X = 0xa28, SW_PIC_Y = 0xa34, SW_PARENT = 0xa40 };

static void popup_end(uint8_t *pop) {
    *(uint32_t *)pop = game_va(0x6695c8);
    *(uint32_t *)(pop + 0x444) = game_va(0x6695c0);
    game_popup_close(pop);
    *(uint32_t *)(pop + 0x3230) = game_va(0x669d58);
    *(uint32_t *)(pop + 0x3674) = game_va(0x669d50);
    game_scroll_close(pop + 0x3230);
    game_flat_button_dtor(pop + 0x4828);
    game_flat_button_dtor(pop + 0x3cdc);
    game_graphic_win_dtor(pop + 0x3230);
    game_base_pop_dtor(pop);
}

static void sw_ctor(uint8_t *sw) { THIS_FN(void *, 0x4ad880, void *)(sw); }
static void sw_dtor(uint8_t *sw) { THIS_FN(void, 0x4ae790, void *)(sw); }
// The list of a Popup's lines in the SetupWin: the line chosen, or -1 when the list was left.
static int sw_menu(uint8_t *sw, uint8_t *pop, int initial) { return THIS_FN(int, 0x4adb20, void *, void *, int, int)(sw, pop, 1, initial); }

static void pop_start(uint8_t *pop, const char *label, int flags) {
    game_popup_start(pop, game_pop_file, (char *)label, -1, 0, flags, 0);
}
static int pop_exec(uint8_t *pop) { return game_base_pop_exec_3(pop, 0, 0); }
static void pop_item(uint8_t *pop, char *s, int id) { game_dialogs_item(pop + POP_DIALOGS, s, id); }
static void pop_edit(uint8_t *pop, char *label, char *value, int len) {
    THIS_FN(void, 0x611f80, void *, char *, char *, int)(pop + POP_EDITS, label, value, len);
}

// ---- purge_rivals (0x588f90) ----------------------------------------------------------------------------------

// On turn 0 of an Alien Crossfire game whose player is neither an alien faction nor the Cult (FUNGBOY, by its file name upper
// cased), the AI factions that are aliens or the Cult are taken out of the game before it starts: their human and alive bits
// cleared, their bases and units killed, the bases counted again and two of their fields reset. Not in a hotseat or network
// game, where every faction is left.
static void purge_rivals(void) {
    char *name = game_battle_text;
    if (*game_turn || !*game_expansion) return;
    struct faction_def *player = &game_faction_defs[*game_current_faction];
    if (player->rule_flags & RULE_FLAG_ALIEN) return;
    name[0] = 0;
    strcat(name, player->filename);
    (*game_char_upper)(name);
    if (strcmp(name, text(0x68f534)) == 0) return;
    for (int f = 1; f < 8; f++) {
        if ((*game_human_factions >> f) & 1) continue;
        if (*game_pbem || *game_net_multiplayer) continue;
        struct faction_def *def = &game_faction_defs[f];
        name[0] = 0;
        strcat(name, def->filename);
        (*game_char_upper)(name);
        if (!(def->rule_flags & RULE_FLAG_ALIEN) && strcmp(name, text(0x68f53c)) != 0) continue;
        uint8_t bit = (uint8_t)(1u << f);
        *game_human_factions &= (uint8_t)~bit;
        *game_factions_alive &= (uint8_t)~bit;
        for (int b = *game_base_count - 1; b >= 0; b--)
            if (game_bases[b].faction == f) game_base_kill(b);
        for (int v = *game_veh_count - 1; v >= 0; v--)
            if (v < *game_veh_count && game_vehs[v].faction == f) game_veh_kill(v);
        game_factions[f].base_count = 0;
        game_factions[f].flags = 0xffffffff;
        game_factions[f].diff_level = -1;
    }
}

// ---- size_of_planet (0x58ced0) ----------------------------------------------------------------------------------

// The world size: a list of the rules file's WORLDSIZE lines (each a name, a width and a height; at most 32) and a last line
// for a custom size. Mode 1 takes the size last chosen without asking, mode 2 asks in a popup rather than the SetupWin. A
// custom size is asked in a popup of two numbers (clamped to 16..256; above 128 the player is warned and may go back), saved
// in the preferences. The map's size is set (the width doubled) and, unless mode 2, the map and path finder are made for it.
// Returns 1 when the player backed out, else 0.
static int size_of_planet(int mode) {
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    uint8_t sw[SETUPWIN_SIZE] __attribute__((aligned(16)));
    int32_t width[32], height[32];
    char num[0x50];
    game_popup_ctor(pop);
    sw_ctor(sw);
    pop_start(pop, text(0x68f824), mode != 2 ? 0x40 : 0);
    *word(BUILD_WORLD) = 1;
    int w;
    if (game_text_open(*(char **)game_at(RULES_FILE), text(0x68f830))) {
        game_map_settings[0] = 2;
        w = 0x28;
        *game_map_height = 0x50;
        goto set_size;
    }
    game_text_get();
    int n = game_text_item_number();
    if (n > 32) n = 32;
    for (int i = 0; i < n; i++) {
        game_text_get();
        game_battle_text[0] = 0;
        strcat(game_battle_text, game_text_item());
        pop_item(pop, game_battle_text, i);
        width[i] = game_text_item_number();
        height[i] = game_text_item_number();
    }
    game_battle_text[0] = 0;
    strcat(game_battle_text, game_label(0x1104 / 4));
    pop_item(pop, game_battle_text, 0x63);
    int choice = *word(PLANET_PREFS);
    *(int32_t *)(pop + POP_PICKED) = choice;
    if (mode == 1) {
        game_map_settings[0] = choice;
    } else {
        choice = mode == 2 ? pop_exec(pop) : sw_menu(sw, pop, 0);
        game_map_settings[0] = choice;
        if (choice < 0) goto backed_out;
        if (*(int32_t *)(pop + POP_BUTTON)) {
            choice = game_rand() % 5;
            game_map_settings[0] = choice;
        } else if (choice != 0x63) {
            *word(PLANET_PREFS) = choice;
        }
    }
    if (choice == 0x63) {
        pop_start(pop, text(0x68f844), 0x44);
        int x = game_prefs_get_2(text(0x68f850), 0x28, 0);
        int y = game_prefs_get_2(text(0x68f860), 0x50, 0);
        game_battle_text[0] = 0;
        CDECL_FN(char *, 0x64fc88, int, char *, int)(x, num, 10);
        strcat(game_battle_text, num);
        pop_edit(pop, game_label(0x1108 / 4), game_battle_text, 8);
        game_battle_text[0] = 0;
        CDECL_FN(char *, 0x64fc88, int, char *, int)(y, num, 10);
        strcat(game_battle_text, num);
        pop_edit(pop, game_label(0x110c / 4), game_battle_text, 8);
        if (pop_exec(pop) < 0) goto backed_out;
        x = setupdlg_clamp_side(game_atoi(game_parse_text));
        y = setupdlg_clamp_side(game_atoi(game_parse_text + 0x100));
        if ((x > 0x80 || y > 0x80) && game_x_pop(text(0x68f870), 0)) goto backed_out;
        game_prefs_put_2(text(0x68f880), x, 0);
        game_prefs_put_2(text(0x68f890), y, 0);
        *game_map_height = y;
        w = x;
    } else {
        *game_map_height = height[choice];
        w = width[choice];
    }
set_size:
    *game_map_width = w * 2;
    game_prefs_save(0);
    if (mode < 2) {
        game_map_init();
        game_path_init(game_at(0x945b00));
    }
    *game_draw_state |= DRAW_STATE_MAP;
    sw_dtor(sw);
    popup_end(pop);
    return 0;
backed_out:
    sw_dtor(sw);
    popup_end(pop);
    return 1;
}

// ---- custom_planet (0x58c2a0) ---------------------------------------------------------------------------------------

// The planet's settings, asked one after another: ocean (1), erosion (3), native life (6) and clouds (5), each a list of three
// lines from WORLD<name>. With pictures (from the map menu), each list is a SetupWin whose lines show a picture on the title
// screen (the planet seen with that setting and the others as chosen so far, or the three moons for erosion); without, a popup.
// quick takes the settings last chosen without asking. The six settings are cleared first; a random answer (the popup's other
// button) leaves the setting at -1, else it is saved. Land is set from the ocean. Returns 1 when the player backed out.
static int custom_planet(int pictures, int quick) {
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    struct game_buffer pic[3];
    uint8_t sw[SETUPWIN_SIZE] __attribute__((aligned(16)));
    static const int32_t order[6] = {1, 3, 6, 5, 0, 0};
    char name[0x40];
    game_popup_ctor(pop);
    for (int i = 0; i < 3; i++) buffer_ctor(&pic[i]);
    sw_ctor(sw);
    struct game_buffer **sw_pic = (struct game_buffer **)(sw + SW_PICS);
    int32_t *pic_x = (int32_t *)(sw + SW_PIC_X), *pic_y = (int32_t *)(sw + SW_PIC_Y);
    if (pictures) {
        for (int i = 0; i < 3; i++) sw_pic[i] = &pic[i];
    }
    memset(&game_map_settings[1], 0, 6 * sizeof(int32_t));
    int backed_out = 0;
    for (int k = 0; k < 6; k++) {
        int s = order[k];
        if (!s) continue;
        int32_t *saved = word(PLANET_PREFS + 4 * s);
        game_map_settings[s] = *saved;
        if (quick) continue;
        game_battle_text[0] = 0;
        strcat(game_battle_text, text(0x68f754));
        const char *suffix = NULL;
        if (pictures) {
            if (s == 1 || s == 5 || s == 6) {
                strcpy(name, text(0x68f75c));
                for (int i = 0; i < 3; i++) {
                    setupdlg_planet_pcx(name, s, i, game_map_settings[1], game_map_settings[5], game_map_settings[6]);
                    buffer_load_pcx(&pic[i], name, NULL, 10, 0xec);
                    if (*game_screen_width == 800) {
                        pic_x[i] = 0x1c1;
                        pic_y[i] = -0xa8;
                    } else {
                        pic_x[i] = *game_screen_width - pic[0].width;
                        pic_y[i] = 0;
                    }
                }
                suffix = text(s == 1 ? 0x68f768 : s == 5 ? 0x68f7e0 : 0x68f7f4);
            } else if (s == 3) {
                int small = *game_screen_width == 800;
                buffer_load_pcx(&pic[0], text(small ? 0x68f770 : 0x68f780), NULL, 10, 0xec);
                buffer_load_pcx(&pic[1], text(small ? 0x68f78c : 0x68f79c), NULL, 10, 0xec);
                buffer_load_pcx(&pic[2], text(small ? 0x68f7a8 : 0x68f7b8), NULL, 10, 0xec);
                for (int i = 0; i < 3; i++) pic_x[i] = pic_y[i] = 0;
                suffix = text(0x68f7c4);
            } else if (s == 4) {
                suffix = text(0x68f7cc);
            }
        } else {
            static const uint32_t plain[7] = {0, 0x68f7fc, 0, 0x68f804, 0x68f80c, 0x68f814, 0x68f81c};
            if (plain[s]) suffix = text(plain[s]);
        }
        if (suffix) strcat(game_battle_text, suffix);
        pop_start(pop, game_battle_text, 0x40);
        *(int32_t *)(pop + POP_PICKED) = *saved;
        int r = pictures ? sw_menu(sw, pop, 0) : game_base_pop_exec_3(pop, 0, 0);
        game_map_settings[s] = r;
        if (r < 0) {
            backed_out = 1;
            break;
        }
        if (*(int32_t *)(pop + POP_BUTTON)) game_map_settings[s] = -1;
        else *saved = r;
    }
    if (!backed_out) {
        if (pictures) sw_pic[0] = sw_pic[1] = sw_pic[2] = NULL;
        game_map_settings[2] = 2 - game_map_settings[1];
        game_prefs_save(0);
    }
    sw_dtor(sw);
    for (int i = 2; i >= 0; i--) buffer_dtor(&pic[i]);
    popup_end(pop);
    return backed_out;
}

// ---- map_menu (0x58d6b0) ----------------------------------------------------------------------------------------------

static int config_game(int mode);

// The map menu (MAPMENU) and what each line leads to, until config_game starts a game: 0 a random map and 1 a customized one
// (the world size, and for 1 the planet's settings, where backing out goes back to the world size); for 0 the ocean and
// erosion are rolled and the rest set to 1 (no roll for the ocean in a network game). 2 and 3 load the Planet map (the second
// the expansion's), 4 a map file; a map that loads gets its climate made. Backing out of a later step comes back to the
// menu. quick (Quick Start) takes the line last chosen without asking, until a map file fails to load. Returns 1 when the
// player leaves the menu, 0 when a game was set up.
static int map_menu(int quick) {
    uint8_t sw[SETUPWIN_SIZE] __attribute__((aligned(16)));
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    sw_ctor(sw);
    game_popup_ctor(pop);
    *(int32_t *)(sw + SW_PARENT) = *word(TOP_MENU_WIN);
    int result;
    for (;;) {
        *word(BUILD_WORLD) = 0;
        pop_start(pop, text(0x68f8a0), 0);
        int choice = *word(MAP_CHOICE);
        *(int32_t *)(pop + POP_PICKED) = choice;
        if (!quick) choice = sw_menu(sw, pop, 0);
        if (choice < 0) {
            result = 1;
            break;
        }
        *word(MAP_CHOICE) = choice;
        game_prefs_save(0);
        int loaded = 0;  // a map was loaded rather than built: make its climate
        switch (choice) {
        case 0:
        case 1:
            for (;;) {
                if (size_of_planet(quick)) goto again;
                if (!*word(BUILD_WORLD) || choice != 1) break;
                if (!custom_planet(1, quick)) goto start;
            }
            if (!*word(BUILD_WORLD)) break;
            {
                int ocean = *game_net_multiplayer ? 0 : setupdlg_random_ocean(game_rand());
                game_map_settings[1] = ocean;
                game_map_settings[2] = 2 - ocean;
                int r = game_rand();
                game_map_settings[4] = 1;
                game_map_settings[5] = 1;
                game_map_settings[6] = 1;
                game_map_settings[3] = setupdlg_random_erosion(r);
            }
            break;
        case 2:
        case 3:
            if (CDECL_FN(int, 0x5a9c10, char *)(text(choice == 2 ? 0x68f8a8 : 0x68f8b8))) goto again;
            loaded = 1;
            break;
        case 4:
            if (CDECL_FN(int, 0x5ab600, void)()) {
                quick = 0;
                goto again;
            }
            loaded = 1;
            break;
        default:
            break;
        }
        if (loaded) CDECL_FN(void, 0x5c5a30, void)();
    start:
        if (!config_game(quick)) {
            result = 0;
            break;
        }
    again:;
    }
    popup_end(pop);
    sw_dtor(sw);
    return result;
}

// ---- config_game (0x589d30) ---------------------------------------------------------------------------------------------

enum {
    PREF_DIFFICULTY = 0x94b350,  // the choices saved in the preferences
    PREF_FACTION = 0x94b354,
    PREF_RULES = 0x94b470,
    PREF_STATE = 0x94b474,       // the game state's two bits the rules dialog sets (0x1800000)
    PREF_TIME = 0x94b478,
    PREF_USE_RULES = 0x94b47c,
    NAMES_FLAG = 0x945818,       // PickWin's switch (its button B), which config_game keeps
    RULES_BOXES = 0x9bc06c,      // the rules dialog's check boxes
    POP_OTHER = 0x9bc070,        // set when a script popup was left by its other button
    TIME_CONTROLS = 0x9a64e0,
    DIFFICULTY_NAMES = 0x96c85c,  // [6] the difficulty levels' names
    PICKWIN = 0x822718,
    PICKWIN_ACTION = 0x8284bc,
    PICKWIN_SELECTED = 0x8284cc,
    PICKWIN_LIST = 0x82add4,      // its list box (a Dialog with a virtual base)
    PICKWIN_LIST_ON_SELECT = 0x82ae10,
    PICKWIN_LIST_HOLDER = 0x82b834,
    VOICE = 0x945ed0,             // the Wave the leader's voice plays in
    TOP_POPUP = 0x9403e0,         // the game's popup a script popup or PickWin leaves open
    RANDOM_NAME = 0x945834,       // the name typed for a faction picked at random
    HUMAN_BITS = 0x9a64e8,
};
enum { RULES_KEEP_DIFFICULTY = 0x1000000, RULES_FIXED_FACTION = 0x100000, RULES_SPOILS = 0x200, ACT_RANDOM = 0x105,
       ACT_NAMES_FLAG = 0x107, MORE_PREF_VOICES = 0x4000, MAX_FACTION = 8 };

static int faction_is_random(int f) { return strcmp(game_faction_defs[f].filename, text(0x68f654)) == 0; }

// The faction picker's callback: the faction the list has chosen (0x5898a0, still the original's).
static void on_faction_select(int f) { CDECL_FN(void, 0x5898a0, int)(f); }
static void pickwin_close_all(void) {
    game_popup_close(game_at(TOP_POPUP));
    graphic_win_close((struct game_win *)game_at(PICKWIN));
}
static void read_faction(int f) {
    CDECL_FN(void, 0x586090, struct faction_def *, int)(&game_faction_defs[f], 0);
    game_load_faction_art(f);
}
static void voice_play(int f, int pickwin) {
    char *bt = game_battle_text;
    bt[0] = 0;
    strcat(bt, text(pickwin ? 0x68f678 : 0x68f62c));
    strcat(bt, game_faction_defs[f].filename);
    strcat(bt, text(pickwin ? 0x68f680 : 0x68f634));
    game_wave_unload(game_at(VOICE));
    if (pickwin) game_wave_load(game_at(VOICE), bt);
    else game_wave_load_flags(game_at(VOICE), bt, 0x100);
    game_wave_play(game_at(VOICE));
}
static void voice_fade(void) {
    if (*game_more_preferences & MORE_PREF_VOICES) game_sound_fade(game_at(VOICE), 2000);
}

// The popup of a faction's names (CUSTOMNAMES): the leader's name, the formal name, the noun, the adjective, the leader's title
// and the leader's name as an adjective, and the leader's sex as a word; filled from the faction's definition. Returns the
// popup's answer; the answer's texts are put back by names_take.
static int names_ask(uint8_t *pop, int f, char *sex, uint32_t label) {
    struct faction_def *d = &game_faction_defs[f];
    strcpy(sex, game_label(d->leader_female ? 0xb8c / 4 : 0xb88 / 4));
    pop_start(pop, text(label), 0x44);
    pop_edit(pop, game_label(0x2b8 / 4), d->leader_name, 0x17);
    pop_edit(pop, game_label(0x2bc / 4), d->formal_name, 0x27);
    pop_edit(pop, game_label(0x2c0 / 4), d->noun, 0x17);
    pop_edit(pop, game_label(0x2c4 / 4), d->adjective, 0x17);
    pop_edit(pop, game_label(0x78c / 4), d->leader_title, 0x17);
    pop_edit(pop, game_label(0x790 / 4), d->adj_leader, 0x17);
    pop_edit(pop, game_label(0x794 / 4), sex, 0x17);
    int r = pop_exec(pop);
    voice_fade();
    return r;
}
static void names_take(int f, const char *sex) {
    struct faction_def *d = &game_faction_defs[f];
    strcpy(d->leader_name, game_parse_text);
    strcpy(d->formal_name, game_parse_text + 0x100);
    strcpy(d->noun, game_parse_text + 0x200);
    strcpy(d->adjective, game_parse_text + 0x300);
    strcpy(d->leader_title, game_parse_text + 0x400);
    strcpy(d->adj_leader, game_parse_text + 0x500);
    d->leader_female = game_strnicmp(sex, game_label(0xb8c / 4), 1) == 0;
}

// The leader's name asked alone (NAME, NAME2 for a woman, NAME3 for a faction picked at random, typed into a buffer of its own).
static int name_ask(int f, int random) {
    struct faction_def *d = &game_faction_defs[f];
    char *bt = game_battle_text;
    bt[0] = 0;
    strcat(bt, text(random >= 0 ? 0x68f6a4 : 0x68f648));
    if (random >= 0) {
        if (d->leader_female && !random) strcat(bt, text(0x68f6ac));
        if (random) strcat(bt, text(0x68f6b0));
    } else if (d->leader_female) {
        strcat(bt, text(0x68f650));
    }
    return game_x_pop_ask(bt, 0x17, random > 0 ? text(RANDOM_NAME) : d->leader_name, 0, 0);
}

// Cancel in the faction choice of a hotseat game takes the current player out of the hotseat list and goes on with the
// lowest one left (the original's loop runs while the faction number is below the bit field's value). Returns 1 when that
// was done, 0 when the choice should go back.
static int hotseat_drop(int32_t *hotseat, int32_t *player) {
    int mask = *hotseat;
    if (CDECL_FN(int, 0x50ba30, int)(mask) <= 1 || *player <= 0 || !(mask & (1 << *player))) return 0;
    mask &= ~(1 << *player);
    *hotseat = mask;
    for (int c = 1; c < mask; c++) {
        if (mask & (1 << c)) {
            *player = c;
            break;
        }
    }
    return 1;
}

// The new game's setup after the map's: the difficulty (a SetupWin list), the rules (standard, last game's, or a dialog of
// check boxes), the player's faction (Alien Crossfire's faction picker, else a popup of the factions) with its names, the AI's
// factions for the empty slots (some at random, two of them aliens now and then), the hotseat players, time controls in a
// network game, and then the world is built and the game set up. mode: 0 Start Game, 1 Quick Start (the choices saved, no
// dialogs), 2 a scenario's faction choice (among the factions in it; nothing built), 3 a scenario map (bit 2: no game set up).
// Backing out of the first dialog returns 1; a game set up returns 0.
static int config_game(int mode) {
    uint8_t pop[POPUP_SIZE] __attribute__((aligned(16)));
    uint8_t sw[SETUPWIN_SIZE] __attribute__((aligned(16)));
    char sex[0x50];
    char alien[0x30];
    int32_t hotseat = 0, player = 0, picked = 0;
    int r;
    game_popup_ctor(pop);
    sw_ctor(sw);
    if (mode & 1) {
        *game_difficulty = *word(PREF_DIFFICULTY);
        *game_rules = (uint32_t)*word(PREF_RULES);
        player = *word(PREF_FACTION);
        goto ai_factions;
    }

difficulty:
    game_win_hide(sw);
    game_win_show(sw, 0);
    if (!(*game_rules & RULES_KEEP_DIFFICULTY)) {
        pop_start(pop, text(0x68f5e0), 0x40);
        for (int i = 0; i < 6; i++) {
            char *bt = game_battle_text;
            bt[0] = 0;
            strcat(bt, game_strings_get(game_strings, *(char **)game_at(DIFFICULTY_NAMES + 4 * i)));
            if (i == 0 || i == 5) {
                strcat(bt, text(0x682820));
                strcat(bt, text(0x682e9c));
                strcat(bt, game_label(i == 0 ? 0x1c4 / 4 : 0x1c8 / 4));
                strcat(bt, text(0x682e98));
            }
            pop_item(pop, bt, i);
        }
        *(int32_t *)(pop + POP_PICKED) = *word(PREF_DIFFICULTY);
        r = sw_menu(sw, pop, 0);
        if (r < 0) goto backed_out;
        *word(PREF_DIFFICULTY) = r;
        *game_difficulty = r;
    }

rules:
    hotseat = 0;
    if (mode == 2) goto faction;
    game_win_hide(sw);
    game_win_show(sw, 0);
    pop_start(pop, text(0x68f5ec), 0x40);
    *(int32_t *)(pop + POP_PICKED) = *word(PREF_USE_RULES);
    r = sw_menu(sw, pop, 0);
    if (r < 0) {
        if (!(*game_rules & RULES_KEEP_DIFFICULTY)) goto difficulty;
        goto backed_out;
    }
    *word(PREF_USE_RULES) = r;
    if (r == 0) {
        *game_rules &= 0xffff0000;
        *game_rules |= (uint32_t)CDECL_FN(int, 0x59db30, void)();
        goto faction;
    }
    if (r == 1) {
        uint32_t saved = (uint32_t)*word(PREF_RULES);
        *game_rules &= 0xffff0000;
        *game_rules |= *game_difficulty ? saved & 0xffff : (saved & 0xfdff) | RULES_SPOILS;
        *game_state = (*game_state & 0xfe7fffff) | (uint32_t)*word(PREF_STATE);
        goto faction;
    }
    hotseat = 0;
    for (;;) {
        game_win_hide(sw);
        game_win_show(sw, 0);
        uint32_t saved = (uint32_t)*word(PREF_RULES);
        uint32_t rw = (*game_rules & 0xffff0000) | (*game_difficulty ? saved & 0xffff : (saved & 0xfdff) | RULES_SPOILS);
        uint32_t st = (*game_state & 0xfe7fffff) | (uint32_t)*word(PREF_STATE);
        *game_rules = rw;
        *game_state = st;
        if (*game_net_multiplayer) {
            rw |= RULES_SPOILS;
            *game_rules = rw;
        }
        *(uint32_t *)game_at(RULES_BOXES) = setupdlg_rules_to_boxes(rw, st);
        if (CDECL_FN(int, 0x5bf3f0, char *, int, int)(text(0x68f5f8), 0x41, 0) < 0) goto rules;
        *game_rules &= 0xffff0000;
        *game_state &= 0xfe7fffff;
        if (*word(POP_OTHER)) {
            *game_rules |= (uint32_t)CDECL_FN(int, 0x59db30, void)();
            *word(PREF_RULES) = (int32_t)*game_rules;
            *word(PREF_STATE) = (int32_t)(*game_state & 0x1800000);
            continue;
        }
        uint32_t state_bits;
        *game_rules |= setupdlg_boxes_to_rules(*(uint32_t *)game_at(RULES_BOXES), &state_bits);
        *game_state |= state_bits;
        *word(PREF_RULES) = (int32_t)*game_rules;
        *word(PREF_STATE) = (int32_t)(*game_state & 0x1800000);
        *word(NAMES_FLAG) = 0;
        break;
    }

faction:
    while (1) {
        if ((*game_rules & RULES_FIXED_FACTION) && !*game_pbem) {
            player = *game_current_faction;
            goto solo;
        }
        if (*game_expansion && !(mode & 2)) {
            // Alien Crossfire's faction picker.
            THIS_FN(void, 0x4887a0, void *, void *, int, int)(game_at(PICKWIN), (void *)(uintptr_t)game_va(0x5898a0), mode,
                                                                 *word(NAMES_FLAG));
            for (int f = 1; f < MAX_FACTION; f++) {
                if (mode == 2 && !((*game_factions_alive >> f) & 1)) continue;
                char *bt = game_battle_text;
                bt[0] = 0;
                if (!faction_is_random(f)) {
                    strcat(bt, game_faction_defs[f].formal_name);
                    strcat(bt, text(0x68f65c));
                    strcat(bt, text(0x682e9c));
                    strcat(bt, game_faction_defs[f].desc_name);
                    strcat(bt, text(0x682e98));
                } else {
                    strcat(bt, text(0x68f660));
                }
                game_listbox_item(game_at(PICKWIN_LIST), bt, f);
            }
            {
                uint8_t *list = game_at(PICKWIN_LIST);
                int32_t vb = (*(int32_t **)list)[2];
                game_listbox_attach(game_at(PICKWIN_LIST_HOLDER), game_at(PICKWIN), *(int32_t *)(list + vb + 0x24),
                                    *(int32_t *)(list + vb + 0x28), 0x80020);
                int p = *word(PREF_FACTION);
                p = p < 1 ? 1 : p > 7 ? 7 : p;
                *word(PREF_FACTION) = p;
                listbox_set_selected_id((struct game_listbox *)list, p);
                vb = (*(int32_t **)list)[2];
                *word(PICKWIN_SELECTED) = dialog_get_selected_id((struct game_dlg *)(list + vb));
                *word(PICKWIN_LIST_ON_SELECT) = (int32_t)game_va(0x5898a0);
                on_faction_select(*word(PREF_FACTION));
            }
            r = THIS_FN(int, 0x48a810, void *)(game_at(PICKWIN));
            picked = r;
            if (r < 0) {
                if (hotseat_drop(&hotseat, &player)) {
                    graphic_win_close((struct game_win *)game_at(PICKWIN));
                    goto hotseat_add;
                }
                pickwin_close_all();
                game_do_all_draws();
                goto difficulty;
            }
            *word(PREF_FACTION) = r;
            if (*game_pbem && (hotseat & (1 << r))) {
                game_x_pop(text(0x68f668), 0);
                continue;
            }
            int action = *word(PICKWIN_ACTION);
            player = r;
            if (action == ACT_RANDOM) {
                r = game_rand() % 7 + 1;
                picked = r;
                player = r;
                pickwin_close_all();
            } else {
                if (action == ACT_NAMES_FLAG) {
                    *word(NAMES_FLAG) = !*word(NAMES_FLAG);
                    continue;
                }
                if (*game_more_preferences & MORE_PREF_VOICES) {
                    voice_play(r, 1);
                    action = *word(PICKWIN_ACTION);
                }
                if (action) {
                    if (faction_is_random(r)) goto faction_again;
                    if (*word(PICKWIN_ACTION)) goto pickwin_names;
                }
            }
            // The leader's name (unless the slot is the random one).
            if (faction_is_random(r)) {
                pickwin_close_all();
                goto ai_factions;
            }
            for (;;) {
                int answer = name_ask(r, *word(PICKWIN_ACTION) == ACT_RANDOM);
                game_popup_close(game_at(TOP_POPUP));
                voice_fade();
                if (answer) goto faction_again;
                graphic_win_close((struct game_win *)game_at(PICKWIN));
                strcpy(game_faction_defs[r].leader_name, game_parse_text);
                if (!*word(POP_OTHER)) goto ai_factions;
                if (*word(PICKWIN_ACTION) != ACT_RANDOM) goto pickwin_names;
                game_faction_defs[r].leader_female = !game_faction_defs[r].leader_female;
                if (faction_is_random(r)) {
                    pickwin_close_all();
                    goto ai_factions;
                }
            }
        pickwin_names:
            for (;;) {
                if (names_ask(pop, r, sex, 0x68f690) < 0) {
                    game_popup_close(pop);
                    goto faction_again;
                }
                if (*(int32_t *)(pop + POP_BUTTON)) {
                    if (picked) read_faction(picked);
                    continue;
                }
                pickwin_close_all();
                names_take(r, sex);
                goto faction_again;
            }
        }

        // The popup of the factions (FACTIONX).
        pop_start(pop, text(0x68f600), 0x40);
        for (int f = 1; f < MAX_FACTION; f++) {
            if (mode == 2 && !((*game_factions_alive >> f) & 1)) continue;
            char *bt = game_battle_text;
            bt[0] = 0;
            strcat(bt, game_faction_defs[f].formal_name);
            strcat(bt, text(0x68f60c));
            strcat(bt, text(0x682e9c));
            strcat(bt, game_faction_defs[f].desc_name);
            strcat(bt, text(0x682e98));
            pop_item(pop, bt, f);
        }
        {
            int in_game = mode & 2;
            int p = in_game ? *game_current_faction : *word(PREF_FACTION);
            *(int32_t *)(pop + POP_PICKED) = p;
            *(uint32_t *)(pop + POP_ON_SELECT) = game_va(0x5898a0);
            on_faction_select(in_game ? *game_current_faction : *word(PREF_FACTION));
            r = pop_exec(pop);
            if (r < 0) {
                if (hotseat_drop(&hotseat, &player)) goto hotseat_add;
                game_popup_close(game_at(TOP_POPUP));
                if (mode == 2) goto difficulty;
                goto rules;
            }
            if (!in_game) *word(PREF_FACTION) = r;
        }
        if (*game_pbem && (hotseat & (1 << r))) {
            game_x_pop(text(0x68f610), 0);
            continue;
        }
        {
            int button = *(int32_t *)(pop + POP_BUTTON);
            player = r;
            if (button == 2) {
                *word(NAMES_FLAG) = !*word(NAMES_FLAG);
                continue;
            }
            struct faction_def *d = &game_faction_defs[r];
            if (button == 3) {
                game_popup_close(game_at(TOP_POPUP));
                if (game_x_pop_ask(text(0x68f620), 0x50, d->filename, 0, 0)) goto faction_again;
                strcpy(d->filename, game_parse_text);
                strcpy(d->search_key, game_parse_text);
                if (r) read_faction(r);
                CDECL_FN(void, 0x5b0d70, int)(r);
                goto faction_again;
            }
            if (*game_more_preferences & MORE_PREF_VOICES) {
                voice_play(r, 0);
                button = *(int32_t *)(pop + POP_BUTTON);
            }
            if (button == 0) {
                int answer = name_ask(r, -1);
                game_popup_close(game_at(TOP_POPUP));
                voice_fade();
                if (answer) goto faction_again;
                strcpy(d->leader_name, game_parse_text);
                if (!*word(POP_OTHER)) goto ai_factions;
            }
            for (;;) {
                int answer = names_ask(pop, r, sex, 0x68f63c);
                game_popup_close(game_at(TOP_POPUP));
                if (answer < 0) goto faction_again;
                if (*(int32_t *)(pop + POP_BUTTON)) {
                    if (r) read_faction(r);
                    continue;
                }
                names_take(r, sex);
                goto ai_factions;
            }
        }
    faction_again:;
    }

ai_factions:
    if (mode == 0) game_prefs_save(1);
    {
        // The AI's factions: each empty slot (JENN282) gets a faction from the rules file's lists (FACTIONS, NEWFACTIONS and
        // CUSTOMFACTIONS, seven lines each, but 12 and 13), one not in another slot. With exactly one alien faction chosen, an
        // empty slot is given the other (NEWFACTIONS' sixth line, or its seventh when the sixth is the one chosen); with none,
        // half the time two empty slots at random are given the two aliens.
        int count = 14, aliens = 0, slot_a = 0, slot_b = 0, empty = 0;
        alien[0] = 0;
        if (!game_text_open(*(char **)game_at(RULES_FILE), text(0x68f6b4))) {
            game_text_get();
            while (*game_text_item()) {
                count++;
                game_text_get();
            }
        }
        for (int f = 1; f < MAX_FACTION; f++) {
            if (!faction_is_random(f) && (game_faction_defs[f].rule_flags & RULE_FLAG_ALIEN)) {
                if (++aliens == 1) strcat(alien, game_faction_defs[f].filename);
            }
        }
        if (aliens == 1) {
            for (int f = 1; f < MAX_FACTION; f++)
                if (faction_is_random(f)) empty = f;
            if (empty) {
                if (game_text_open(*(char **)game_at(RULES_FILE), text(0x68f6d4))) goto faction;
                for (int i = 0; i < 6; i++) game_text_get();
                char *dst = game_faction_defs[empty].filename;
                strcpy(dst, game_text_item());
                if (strcmp(dst, alien) == 0) {
                    game_text_get();
                    strcpy(dst, game_text_item());
                }
                strcpy(game_faction_defs[empty].search_key, dst);
                read_faction(empty);
            }
        } else if (aliens == 0 && game_rand() % 2) {
            int start = game_rand() % 7;
            for (int i = start; i - start < 7; i++) {
                int s = i % 7;
                if (strcmp(game_faction_defs[s + 1].filename, text(0x68f6e0)) == 0) {
                    if (!slot_a) slot_a = s + 1;
                    else if (!slot_b) slot_b = s + 1;
                }
            }
            if (!slot_a || !slot_b) slot_a = slot_b = 0;
        }
        for (int f = 1; f < MAX_FACTION; f++) {
            char *dst = game_faction_defs[f].filename;
            if (strcmp(dst, text(0x68f6e8)) != 0) continue;
            if (slot_a == f || slot_b == f) {
                if (game_text_open(*(char **)game_at(RULES_FILE), text(slot_a == f ? 0x68f6f0 : 0x68f6fc))) goto faction;
                for (int i = 0; i < (slot_a == f ? 6 : 7); i++) game_text_get();
                strcpy(dst, game_text_item());
                strcpy(game_faction_defs[f].search_key, dst);
                if (f != 0) read_faction(f);
                continue;
            }
            for (;;) {
                int pick;
                do pick = game_rand() % count;
                while (pick == 12 || pick == 13);
                int group = pick / 7;
                static const uint32_t lists[3] = {0x68f708, 0x68f714, 0x68f720};
                if (group < 3 && game_text_open(*(char **)game_at(RULES_FILE), text(lists[group]))) goto faction;
                int line = pick % 7;
                game_text_get();
                for (int i = 0; i < line; i++) game_text_get();
                strcpy(dst, game_text_item());
                strcpy(game_faction_defs[f].search_key, dst);
                int taken = 0;
                for (int g = 1; g < MAX_FACTION; g++) {
                    if (g == f) continue;
                    if (strcmp(game_faction_defs[g].filename, dst) == 0) {
                        taken = 1;
                        break;
                    }
                }
                if (!taken && f != 0) read_faction(f);
                if (!taken) break;
            }
        }
    }
    CDECL_FN(void, 0x453f70, void)();
    if (*game_expansion && !*game_net_multiplayer && !*game_pbem && (game_faction_defs[player].rule_flags & RULE_FLAG_ALIEN))
        *game_rules = (*game_rules & ~RULES_SPOILS) | 0x140;
    if (mode & 1) goto players;
    game_do_all_draws();

hotseat_add:
    if (!*game_pbem) goto solo;
    {
        int bit = 1 << player;
        hotseat |= bit;
        pop_start(pop, text(0x68f730), 0x40);
        for (int f = 1; f < MAX_FACTION; f++) {
            if (!(hotseat & (1 << f))) continue;
            if (game_x_text_open(*game_script_file, text(0x68f73c))) break;
            game_text_get();
            struct faction_def *d = &game_faction_defs[f];
            *game_parse_gender = d->leader_female;
            *game_parse_plural = 0;
            game_parse_says(0, d->leader_title, -1, -1);
            *game_parse_gender = d->leader_female;
            *game_parse_plural = 0;
            game_parse_says(1, d->leader_name, -1, -1);
            *game_parse_gender = d->noun_gender;
            *game_parse_plural = d->noun_plural;
            game_parse_says(2, d->noun, -1, -1);
            game_battle_text[0] = 0;
            game_parse_string(*game_text_line, game_battle_text);
            game_base_pop_string(pop, game_battle_text);
        }
        pop_start(pop, text(0x68f748), 0x80);
        r = pop_exec(pop);
        if (r != 0) {
            if (r < 0) hotseat &= ~bit;
            goto faction;
        }
    }

players:
    if (*game_pbem) {
        *(uint8_t *)game_at(HUMAN_BITS) = (uint8_t)hotseat;
        int c;
        for (c = 1; c < MAX_FACTION; c++)
            if ((hotseat & 0xff) & (1 << c)) break;
        if (c >= MAX_FACTION) c = 1;
        player = c;
        *game_current_faction = c;
        goto time_controls;
    }
solo:
    *game_current_faction = player;
    *(uint8_t *)game_at(HUMAN_BITS) = (uint8_t)(1u << player);
time_controls:
    if (*game_net_multiplayer) {
        CDECL_FN(void, 0x589330, void *)(pop);
        *(int32_t *)(pop + POP_PICKED) = *word(PREF_TIME);
        r = pop_exec(pop);
        if (r < 0) {
            if (*game_rules & RULES_FIXED_FACTION) goto difficulty_or_rules;
            goto faction;
        }
        *word(PREF_TIME) = r;
        *word(TIME_CONTROLS) = r;
    }

    // The game is built.
    game_prefs_save(0);
    CDECL_FN(void, 0x626450, int)(0);
    {
        int in_game = mode & 2;
        if (!in_game) *game_veh_count = 0;
        if (!in_game) {
            if (*word(BUILD_WORLD)) CDECL_FN(void, 0x5c86e0, void)();
            CDECL_FN(void, 0x5b3920, int)(0);
        }
        if (mode == 2) CDECL_FN(void, 0x5b0a30, void)();
        if (*game_net_multiplayer) CDECL_FN(void, 0x626450, int)(1);
        if (*game_expansion) purge_rivals();
        if (!*game_net_multiplayer && !*game_pbem) {
            if (!in_game) CDECL_FN(void, 0x589180, int)(*game_current_faction);
        } else if (*game_pbem) {
            uint16_t st[8];
            game_clear_tamper();
            *word(0x93a9ac) = (int32_t)(game_time_get_time() + (uint32_t)*game_map_seed);
            (*(void(__attribute__((stdcall)) **)(void *))game_at(0x66910c))(st);
            *word(0x93a9b4) = 0;
            *word(0x93a9b0) = (((int32_t)st[0] << 4) + st[1]) * 32 + st[3];
        }
    }
    sw_dtor(sw);
    popup_end(pop);
    return 0;

difficulty_or_rules:
    if (mode != 2) goto rules;
    goto difficulty;

backed_out:
    sw_dtor(sw);
    popup_end(pop);
    return 1;
}

// ---- Hooks -------------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec                                       // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xff  // mov eax, fs:[0]; push -1

static const struct hook setupdlg_hooks[] = {
    UI_HOOK(0x588f90, purge_rivals, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x589d30, config_game, SEH_PROLOGUE),
    UI_HOOK(0x58c2a0, custom_planet, SEH_PROLOGUE),
    UI_HOOK(0x58ced0, size_of_planet, SEH_PROLOGUE),
    UI_HOOK(0x58d6b0, map_menu, SEH_PROLOGUE),
};

struct hook_module setupdlg_module = {"setupdlg", setupdlg_hooks, UI_HOOK_COUNT(setupdlg_hooks), NULL, NULL, -1};
