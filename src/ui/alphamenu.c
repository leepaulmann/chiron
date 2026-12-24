// The main map's menu bar, the game's AlphaMenu: a Menu (menu.c) with its own Buffer and pictures, the Console's member at
// 0x22a2c (the window 0x9380dc). It is a column over the main screen's MENU button: a strip picture, then a picture for each
// title with its name, and a title's PullDown opens at the column's right edge. Here are the functions of the class the
// toolkit does not have:
//
//  - alphamenu_update (0x460dd0, pfncMainMenuUpdateVisible): which lines of the bar's menus are shown and greyed, for the game's
//    options and for the selected unit (or none), and the terraforming menu's lines renamed with the unit's choices.
//  - alphamenu_build (0x45fb20, top_menu): the titles and lines read from the game's text file.
//  - the window's own methods: init (0x402f40), layout (0x4031a0), adjust (0x4032a0), draw (0x403340), on_mouse_move (0x403550)
//    and the PullDown's place (0x403620), reached by virtual call; and the bar brought up (0x403680) and put away (0x403830),
//    each sliding in six steps, which the main screen's MENU button and its going behind another window call (game.c names
//    them window_closing and window_opening).
//  - the PullDowns' two drawing functions the init installs (0x403af0, 0x403b70: the button frames behind the lines) and the
//    nonclient height (slot 0x16c, 0x403610: 0; the bar is the Console window's menu, which asks it when it places its client
//    area).
//
// Checks. alphamenu_update is a shadow writer over the PullDowns of the Menu it is given and the game's string buffer it builds
// the lines' names in. Its renames free and allocate on the game's heap, so a check holds them (menu_rename_menu_item in
// menu.c) and compares their text; the original's are made after the check. The game's own calls are checked as they come, and
// the module's sweep checks it on the Console's bar for a sample of units of every faction, with the options it reads
// changed at random. (The other screens' modules have no sweep; this one has, for this function.) The rest are UI hooks (no
// shadow check), checked by tests/scenes/menubar_popup.scene, whose `menu_state` host step puts the bar's titles and lines in
// the state compared; tests/scenes/menubar_update.scene runs the update in normal mode for the options and units it reads (the
// host's `menu_update`). The bar is built once, from system_init, before any scene step: every menu_state covers the build.
//
// Differences from OpenSMACX and Thinker: neither has the bodies. Quirks kept: a terraforming line a former can't use is named
// from the land form of its name even at sea; a former's line shows one turn more than action_terraform answers, but says
// "turn" when the answer is 1; at sea, a unit of the air goes by the square under it. The draw puts a title's text in the hit
// rectangle of the same number counted over all titles, while the rectangles are made for the shown ones only (a hidden
// title would move the text of the ones after it down a place, but not their pictures).
#include "alphamenu.h"
#include "ui.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/base.h"
#include "../engine/buffer.h"
#include "../engine/bufdraw.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/map.h"
#include "../engine/menu.h"
#include "../engine/move.h"
#include "../engine/screen.h"
#include "../engine/shadow.h"
#include "../engine/sprite.h"
#include "../engine/tech.h"
#include "../engine/text.h"
#include "../engine/veh.h"
#include "../engine/win.h"

#define ALPHAMENU (&alphamenu_module)
extern struct hook_module alphamenu_module;

// ---- The game's data it reads (by address) ------------------------------------------------------------------

enum {
    CONSOLE_MENU = 0x9380dc,  // the Console's AlphaMenu (0x9156b0 + 0x22a2c)
    TF_NAMES = 0x96c8a8,      // a terraforming's name in the menu, three words to a kind: land, sea
    S_TAB = 0x68546c,         // the gap before a usable line's key
    S_TAB_GREY = 0x685474,    // the same before a line the former can't use
    S_TAB_TURNS = 0x685470,   // the same after a former's turns
    S_SPACE = 0x682820,
    S_OPEN = 0x682e9c,
    S_CLOSE = 0x682e98,
    LABEL_TURN = 0x30, LABEL_TURNS = 0x31,
};
// The titles' ids (the order of the bar) and the lines this reads by id.
enum { M_GAME = 0, M_NETWORK = 1, M_ACTION = 3, M_SCENARIO = 6, M_TERRAFORM = 9, M_EDIT = 10 };
// The terraforming kinds (rules_terraform's order) whose techs the menu's other lines go by, and the bits of a square some need.
enum { TERRAFORM_LINE = 0x900, TFK_SOIL = 1, TFK_ROAD = 5, TFK_MAGTUBE = 6, TFK_SENSOR = 9, TFK_REMOVE_FUNGUS = 10 };
enum { SQ_ROAD = 0x4, SQ_FARM = 0x8000 };

static const char *text_at(uint32_t addr) { return (const char *)game_at(addr); }
static int32_t word(uint32_t addr) { return *(const int32_t *)game_at(addr); }

static struct map_tile *tile(int x, int y) { return &(*game_map)[(x >> 1) + y * *game_map_half_width]; }
// The faction whose unit or base is on the square, or -1.
static int square_owner(const struct map_tile *t) {
    if (!(t->bits & 1)) return -1;
    int o = t->owner_site & 0xf;
    return o < 8 ? o : -1;
}
// Whether the unit counts as at sea for terraforming: a sea unit, or one of the air over the ocean.
static int unit_at_sea(const struct veh *v) {
    int triad = game_chassis[game_protos[v->proto].chassis].triad;
    if (triad == 1) return 1;
    if (triad != 2) return 0;
    return (tile(v->x, v->y)->climate & 0xe0) < 0x60;
}

// ---- The update -----------------------------------------------------------------------------------------------

static void show(struct game_menu *m, int menu, int id) { menu_show_menu_item(m, menu, id); }
static void hide(struct game_menu *m, int menu, int id) { menu_hide_menu_item(m, menu, id); }
static void grey(struct game_menu *m, int menu, int id) { menu_disable_menu_item(m, menu, id); }
static void ungrey(struct game_menu *m, int menu, int id) { menu_enable_menu_item(m, menu, id); }
static void show_or_hide(struct game_menu *m, int menu, int id, int on) { (on ? show : hide)(m, menu, id); }

// The lines the "more preferences" bit 0x200000 shows (and its absence hides), in the original's order for each.
static const uint16_t pref_lines_shown[][2] = {
    {2, 0x205}, {2, 0x206}, {2, 0x207}, {2, 0x208}, {2, 0x20c}, {2, 0x215}, {2, 0x211}, {2, 0x212}, {3, 0x31b}, {3, 0x324},
    {3, 0x306}, {3, 0x304}, {3, 0x319}, {3, 0x31a}, {3, 0x317}, {3, 0x31f}, {3, 0x320}, {3, 0x307}, {3, 0x322}, {9, 0x9f8},
    {9, 0x9f9}, {9, 0x9f6}, {9, 0x9f5}, {9, 0x9f4}, {9, 0x9f3}, {9, 0x9f1}, {9, 0x9f0}, {9, 5}, {9, 6}, {9, 7},
};
static const uint16_t pref_lines_hidden[][2] = {
    {2, 0x205}, {2, 0x206}, {2, 0x207}, {2, 0x208}, {2, 0x20c}, {2, 0x215}, {2, 0x211}, {2, 0x212}, {3, 0x31b}, {3, 0x324},
    {3, 0x306}, {3, 0x304}, {3, 0x319}, {3, 0x31a}, {3, 0x317}, {3, 0x320}, {3, 0x31f}, {3, 0x307}, {3, 0x322}, {9, 0x9f8},
    {9, 0x9f9}, {9, 0x9f6}, {9, 0x9f5}, {9, 0x9f4}, {9, 0x9f3}, {9, 0x9f1}, {9, 0x9f0}, {9, 5}, {9, 6}, {9, 7},
};
// The terraforming menu's other lines a unit that is not a former has greyed.
static const uint16_t tf_other_lines[] = {0x9f8, 0x9f9, 0x9f0, 0x9f1, 0x9f6, 0x9f3, 0x9f4, 0x9f5, 0x9f7, 0x9f2};

enum { PREF_MENU_LINES = 0x200000 };

// The name of terraforming i in the game's string buffer: the menu's name (land or sea), the gap and the key.
static char *tf_name_start(int i, int sea) {
    char *buf = game_str_buffer;
    buf[0] = 0;
    strcat(buf, game_strings_get(game_strings, (char *)(intptr_t)word(TF_NAMES + (3 * i + sea) * 4)));
    return buf;
}
static void tf_name_key(int i) {
    strcat(game_str_buffer, game_strings_get(game_strings, (char *)(intptr_t)word(0x691894 + i * 0x20)));
}

// A unit that is not a former: each terraforming named with its key and shown greyed where the faction could do it there.
static void terraform_lines_other(struct game_menu *m, const struct veh *v, int cur) {
    for (int i = 0; i < TERRAFORM_COUNT; i++) {
        int sea = unit_at_sea(v);
        tf_name_start(i, sea);
        strcat(game_str_buffer, text_at(S_TAB));
        tf_name_key(i);
        menu_rename_menu_item(m, M_TERRAFORM, TERRAFORM_LINE + i, game_str_buffer);
        if (!terrain_avail(i, sea, cur)) {
            hide(m, M_TERRAFORM, TERRAFORM_LINE + i);
            if (i == 18) hide(m, M_TERRAFORM, 1);
        } else {
            show(m, M_TERRAFORM, TERRAFORM_LINE + i);
            grey(m, M_TERRAFORM, TERRAFORM_LINE + i);
            if (i == 18) show(m, M_TERRAFORM, 1);
        }
    }
    for (size_t k = 0; k < sizeof tf_other_lines / sizeof tf_other_lines[0]; k++) grey(m, M_TERRAFORM, tf_other_lines[k]);
}

// A former: each terraforming it can do there named with its turns and key and shown (the soil enricher only on a farm,
// the magtube only on a road); the others named from the land form of the name, greyed and hidden. Answers whether the
// last was at sea.
static int terraform_lines_former(struct game_menu *m, int veh, const struct veh *v, int cur) {
    int sea = 0;
    for (int i = 0; i < TERRAFORM_COUNT; i++) {
        sea = unit_at_sea(v);
        uint32_t bits = tile(v->x, v->y)->bits;
        int usable = 1;
        if (i == TFK_SOIL && !(bits & SQ_FARM)) usable = 0;
        else if (i == TFK_MAGTUBE && !(bits & SQ_ROAD)) usable = 0;
        if (usable && !terrain_avail(i, sea, cur)) usable = 0;
        if (!usable) {
            tf_name_start(i, 0);
            strcat(game_str_buffer, text_at(S_TAB_GREY));
            tf_name_key(i);
            menu_rename_menu_item(m, M_TERRAFORM, TERRAFORM_LINE + i, game_str_buffer);
            grey(m, M_TERRAFORM, TERRAFORM_LINE + i);
            hide(m, M_TERRAFORM, TERRAFORM_LINE + i);
            if (i == 18) hide(m, M_TERRAFORM, 1);
            continue;
        }
        tf_name_start(i, sea);
        int turns = action_terraform(veh, i, 0);
        strcat(game_str_buffer, text_at(S_SPACE));
        strcat(game_str_buffer, text_at(S_OPEN));
        char num[16];
        ((char *(*)(int, char *, int))game_at(0x64fc88))(turns + 1, num, 10);
        strcat(game_str_buffer, num);
        strcat(game_str_buffer, text_at(S_SPACE));
        strcat(game_str_buffer, game_label(turns == 1 ? LABEL_TURN : LABEL_TURNS));
        strcat(game_str_buffer, text_at(S_CLOSE));
        strcat(game_str_buffer, text_at(S_TAB_TURNS));
        tf_name_key(i);
        menu_rename_menu_item(m, M_TERRAFORM, TERRAFORM_LINE + i, game_str_buffer);
        show(m, M_TERRAFORM, TERRAFORM_LINE + i);
        int enabled = 1;
        bits = tile(v->x, v->y)->bits;
        if (i == TFK_SOIL) enabled = (bits & SQ_FARM) != 0;
        else if (i == TFK_MAGTUBE) enabled = (bits & SQ_ROAD) != 0;
        (enabled ? ungrey : grey)(m, M_TERRAFORM, TERRAFORM_LINE + i);
        if (i == 18) show(m, M_TERRAFORM, 1);
    }
    return sea;
}

// The rest of a former's terraforming menu: two lines a sea unit hasn't, and those that go by the techs of fungus removal,
// roads, magtubes and sensors (for the land or the sea, as the last kind was).
static void terraform_former_rest(struct game_menu *m, const struct veh *v, int sea, int cur) {
    if (game_chassis[game_protos[v->proto].chassis].triad == 1) {
        hide(m, M_TERRAFORM, 0x9f8);
        hide(m, M_TERRAFORM, 0x9f9);
    } else {
        show(m, M_TERRAFORM, 0x9f8);
        show(m, M_TERRAFORM, 0x9f9);
        ungrey(m, M_TERRAFORM, 0x9f8);
        ungrey(m, M_TERRAFORM, 0x9f9);
    }
    ungrey(m, M_TERRAFORM, 0x9f7);
    ungrey(m, M_TERRAFORM, 0x9f2);
    const struct rules_terraform *T = game_terraform;
    (has_tech((&T[TFK_REMOVE_FUNGUS].preq_tech)[sea], cur) ? ungrey : grey)(m, M_TERRAFORM, 0x9f6);
    if (has_tech((&T[TFK_ROAD].preq_tech)[sea], cur)) {
        ungrey(m, M_TERRAFORM, 0x9f0);
        ungrey(m, M_TERRAFORM, 0x9f3);
    } else {
        grey(m, M_TERRAFORM, 0x9f0);
        grey(m, M_TERRAFORM, 0x9f3);
    }
    if (has_tech((&T[TFK_MAGTUBE].preq_tech)[sea], cur)) {
        show(m, M_TERRAFORM, 0x9f1);
        show(m, M_TERRAFORM, 0x9f4);
        ungrey(m, M_TERRAFORM, 0x9f1);
        ungrey(m, M_TERRAFORM, 0x9f4);
    } else {
        hide(m, M_TERRAFORM, 0x9f1);
        hide(m, M_TERRAFORM, 0x9f4);
    }
    if (has_tech((&T[TFK_SENSOR].preq_tech)[sea], cur)) {
        show(m, M_TERRAFORM, 0x9f5);
        ungrey(m, M_TERRAFORM, 0x9f5);
    } else {
        hide(m, M_TERRAFORM, 0x9f5);
    }
}

// The Action menu for the selected unit.
static void unit_lines(struct game_menu *m, int veh, int cur) {
    for (int id = 0x300; id <= 0x324; id++) ungrey(m, M_ACTION, id);
    const struct veh *v = &game_vehs[veh];
    show_or_hide(m, M_ACTION, 0x309, has_abil(v->proto, 0x10));

    // Its faction's pact holder's territory, or a psi or alien unit.
    int w = whose_territory(cur, v->x, v->y, NULL, 0);
    int on = 0;
    if (w >= 0 && w != cur) {
        uint32_t st = game_factions[cur].diplo_status[w];
        on = (st & 8) && !(st & 0x10);
    }
    if (!on && v->proto < 0x40) on = game_weapons[game_protos[v->proto].weapon].offense < 0 || v->proto == 15;
    show_or_hide(m, M_ACTION, 0x31f, on);

    const struct unit_proto *P = &game_protos[v->proto];
    show_or_hide(m, M_ACTION, 0x30a, game_chassis[P->chassis].missile && (P->weapon == 0x18 || P->weapon == 0x19));

    int b = base_at(v->x, v->y);
    on = 0;
    if (b >= 0) {
        int offset;
        uint32_t mask;
        bitmask(0x21, &offset, &mask);
        on = (game_bases[b].facilities_built[offset] & (uint8_t)mask) != 0;
    }
    show_or_hide(m, M_ACTION, 0x310, on);

    show_or_hide(m, M_ACTION, 0x31d, veh_cargo(veh) || has_abil(v->proto, 0x80));

    P = &game_protos[v->proto];
    on = game_chassis[P->chassis].triad == 2 && game_weapons[P->weapon].offense;
    show_or_hide(m, M_ACTION, 0x306, on);
    show_or_hide(m, M_ACTION, 0x304, on);
    show_or_hide(m, M_ACTION, 0x305, can_arty(v->proto, 1));

    if (game_protos[v->proto].plan == 10) {
        show(m, M_ACTION, 0x308);
        ungrey(m, M_ACTION, 0x308);
    } else {
        hide(m, M_ACTION, 0x308);
        grey(m, M_ACTION, 0x308);
    }

    if (game_protos[v->proto].plan == 8) {  // a colony pod: found a base, or join the one there
        ungrey(m, M_ACTION, 0x300);
        ungrey(m, M_ACTION, 0x301);
        show(m, M_ACTION, 2);
        if (square_owner(tile(v->x, v->y)) >= 0) {
            show(m, M_ACTION, 0x301);
            hide(m, M_ACTION, 0x300);
        } else {
            hide(m, M_ACTION, 0x301);
            show(m, M_ACTION, 0x300);
        }
        hide(m, M_ACTION, 0x302);
    } else {
        grey(m, M_ACTION, 0x300);
        grey(m, M_ACTION, 0x301);
        hide(m, M_ACTION, 0x300);
        hide(m, M_ACTION, 0x301);
        P = &game_protos[v->proto];
        if (game_weapons[P->weapon].offense && square_owner(tile(v->x, v->y)) == v->faction &&
            game_chassis[P->chassis].triad != 2) {
            show(m, M_ACTION, 0x302);
            ungrey(m, M_ACTION, 0x302);
        } else {
            grey(m, M_ACTION, 0x302);
            hide(m, M_ACTION, 0x302);
        }
        hide(m, M_ACTION, 2);
    }

    on = game_weapons[game_protos[v->proto].weapon].offense != 0;
    show_or_hide(m, M_ACTION, 0x320, on);
    show_or_hide(m, M_ACTION, 0x311, on);

    if (game_protos[v->proto].plan != 9) {
        terraform_lines_other(m, v, cur);
    } else {
        int sea = terraform_lines_former(m, veh, v, cur);
        terraform_former_rest(m, v, sea, cur);
    }

    if (square_owner(tile(v->x, v->y)) >= 0) {
        hide(m, M_ACTION, 0x317);
        show(m, M_ACTION, 0x316);
    } else {
        show(m, M_ACTION, 0x317);
        hide(m, M_ACTION, 0x316);
    }
}

int UI_THIS alphamenu_update(struct game_menu *m, int veh) {
    uint32_t prefs = (uint32_t)*game_more_preferences;
    if (prefs & PREF_MENU_LINES) {
        show(m, M_GAME, 0x52);
        hide(m, M_GAME, 0x51);
    } else {
        show(m, M_GAME, 0x51);
        hide(m, M_GAME, 0x52);
    }
    // The save line (0x5c) only in a game on this machine, and the one below it (0x5a) unless the rules forbid it.
    int show_5a;
    if (*game_net_multiplayer || *game_pbem) {
        hide(m, M_GAME, 0x5c);
        show_5a = (*game_state & 0x1000) != 0;
    } else if (*game_rules & 0x400) {
        show_5a = (*game_state & 0x1000) != 0;
    } else {
        show(m, M_GAME, 0x5c);
        show_5a = 1;
    }
    if (show_5a) show(m, M_GAME, 0x5a);
    else hide(m, M_GAME, 0x5a);
    if (*game_more_preferences & PREF_MENU_LINES)
        for (size_t k = 0; k < sizeof pref_lines_shown / sizeof pref_lines_shown[0]; k++)
            show(m, pref_lines_shown[k][0], pref_lines_shown[k][1]);

    if (!(*game_state & 0x10) && *game_objectives_required >= 1000 && *game_objectives_sudden_death >= 1000)
        hide(m, M_NETWORK, 0x115);
    else
        show(m, M_NETWORK, 0x115);

    int32_t peers = word(0x93e8ec);
    if (*game_net_multiplayer && (*game_state & 2) && peers && peers != 0xff) {
        hide(m, 8, 0x807);
        show(m, 8, 0x808);
    } else {
        show(m, 8, 0x807);
        hide(m, 8, 0x808);
    }
    show_or_hide(m, M_NETWORK, 0x105, (*game_state & 0xc0) || !(*game_more_rules & 8));
    if (*game_rules & 0x200) {
        show(m, M_NETWORK, 0x106);
        hide(m, M_NETWORK, 0x107);
    } else {
        show(m, M_NETWORK, 0x107);
        hide(m, M_NETWORK, 0x106);
    }
    int cur = *game_current_faction;
    int on = (has_tech(game_rules_basic->tech_economic_victory, cur) && (*game_rules & 4)) ||
             ((*game_state & 0x1000) && (*game_state & 0x40));
    show_or_hide(m, M_NETWORK, 0x114, on);
    show_or_hide(m, M_NETWORK, 9, on);

    if (*game_console_veh_mode) {
        show(m, 2, 0x201);
        hide(m, 2, 0x200);
    } else {
        show(m, 2, 0x200);
        hide(m, 2, 0x201);
    }

    if (*game_console_veh_mode && veh >= 0) {
        unit_lines(m, veh, cur);
    } else {
        for (int id = 0x300; id <= 0x324; id++) (id == 0x313 ? ungrey : grey)(m, M_ACTION, id);
    }

    for (int id = 0x601; id <= 0x61b; id++) ((*game_state & 0x40) ? ungrey : grey)(m, M_SCENARIO, id);
    for (int id = 0xa00; id <= 0xa54; id++) ((*game_state & 0x40) ? ungrey : grey)(m, M_EDIT, id);
    if (!(*game_more_preferences & PREF_MENU_LINES))
        for (size_t k = 0; k < sizeof pref_lines_hidden / sizeof pref_lines_hidden[0]; k++)
            hide(m, pref_lines_hidden[k][0], pref_lines_hidden[k][1]);
    return 0;
}

// ---- The bar's window ------------------------------------------------------------------------------------------
//
// The bar is a column: the strip picture (sprite) at the top, then a picture per title (sprites[0]; [1] under the mouse, [2]
// for the title whose PullDown is down), each with its text. Titles with flag 4 are stacked from the bottom.

enum {
    VT_RESIZE = 0xc, VT_RELEASE = 0x10, VT_DRAW = 0x30, VT_REDRAW = 0xf8, VT_SHOW_BUFFER = 0xfc, VT_LAYOUT = 0x170, VT_ADJUST = 0x174,
};
enum {
    MAIN_IFACE = 0x7ae820,      // the main screen's interface window, the bar's parent
    IFACE_FIELD_A = 0x7af240, IFACE_FIELD_B = 0x7af248,  // two words of it the bar is placed by
    MENU_HOVER = 0x696e3c,      // the title under the mouse, or -1
    MENU_WORD_7CFF08 = 0x7cff08,
    MENU_FONT = 0x945764,       // the titles' font
    MENU_COLORS = 0x8c6bd4,     // four pairs of text colours: open, (unused), closed, then greyed open and closed
    MENU_WAVE = 0x6a7090,       // the sound of the bar coming and going
    MENU_SHOWING = 0x7b22a0,    // a word of the window at 0x7b1804 (its 0xa9c), set when the bar comes up and cleared when it goes
    MENU_OTHER_WIN = 0x7b1804,  // a window redrawn when the bar comes or goes
    CONSOLE = 0x9156b0,
    SCREEN_RECT = 0x9b74c0,
    SLIDING = 0x9b7ad8, SLIDE_STEP_MS = 0x691af8,
    EDIT_PRESS = 0x9b7abc, EDIT_PRESS_2 = 0x9b7ac0,
    PD_DRAW_A = 0x403af0, PD_DRAW_B = 0x403b70,  // the PullDowns' drawing functions (game_pd_hooks)
    S_MENU_PCX = 0x682730, S_MENU2_PCX = 0x68273c,
    FRAME_PLAIN = 0x78d960, FRAME_LIT = 0x78d9b0,  // the button frames a PullDown's background and selected line are drawn with
};
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static int is_small_screen(void) { return *game_win_screen_w == 800; }
static int screen_x0(void) { return is_small_screen() ? 0 : (*game_win_screen_w - 1024) / 2; }
static struct game_win *console_win(void) {
    uint8_t *c = game_at(CONSOLE);
    return (struct game_win *)(c + (*(int32_t **)c)[1]);
}
static struct game_buffer *console_buf(void) { return (struct game_buffer *)((uint8_t *)console_win() + 0x444); }
static void pump(void) { ((int (*)(void))game_at(0x5fd2b0))(); }
static void wait_step(uint32_t t0) {
    pump();
    while (game_time_get_time() - t0 < (uint32_t)word(SLIDE_STEP_MS)) pump();
}

// init (slot 0x168): nothing (3) without the flag. The PullDowns' drawing set to the bar's, the bar's flags set, its pictures
// cut from menu.pcx (menu2.pcx on a screen wider than 800, one pixel wider), the window made in the main screen's interface
// window, and the bar placed (slot 0x174). Answers the picture's or the window's error, else 0.
int UI_THIS alphamenu_init(struct game_alpha_menu *am, int flag) {
    struct game_buffer art;
    buffer_ctor(&art);
    if (!flag) {
        buffer_dtor(&art);
        return 3;
    }
    game_pd_hooks[0] = game_at(PD_DRAW_A);
    game_pd_hooks[1] = game_at(PD_DRAW_B);
    am->menu.flags = 5;
    int small = is_small_screen(), w = small ? 0x8a : 0x8b;
    int err = buffer_load_pcx(&art, text_at(small ? S_MENU_PCX : S_MENU2_PCX), NULL, 10, 0xec);
    sprite_extract_2(&am->sprite, &art, *game_default_key, 1, 1, w, 6, NULL);
    for (int i = 0; i < 3; i++) sprite_extract_2(&am->sprites[i], &art, *game_default_key, 1, 8 + 19 * i, w, 0x12, NULL);
    if (err) {
        buffer_dtor(&art);
        return err;
    }
    buffer_close(&art);
    err = graphic_win_init(&am->menu.win, 0, 0, 0x51, 0x8f, NULL, 0x1000000, game_at(MAIN_IFACE), NULL, NULL);
    if (err) {
        buffer_dtor(&art);
        return err;
    }
    *(int32_t *)((uint8_t *)am + 0x964) = 0;
    UI_VCALL(void(UI_THIS *)(void *), am, VT_ADJUST);
    buffer_dtor(&art);
    return 0;
}

// layout (slot 0x170): a hit rectangle for each shown title, those with flag 4 from the bottom up, the others from under the strip
// down.
void UI_THIS alphamenu_layout(struct game_alpha_menu *am) {
    struct game_menu *m = &am->menu;
    int th = am->sprites[0].full_h;
    spot_init(&m->spots, m->count);
    int tw = am->sprites[0].full_w, y = am->sprite.full_h, y_end = y + th;
    int yb = (m->count - 1) * th + am->sprite.full_h, yb_end = yb + th;
    for (int i = 0; i < m->count; i++) {
        uint8_t flags = m->entries[i].flags;
        if (!(flags & 1)) continue;
        if (flags & 4) {
            spot_add(&m->spots, i, 0, 0, yb, tw, yb_end - yb);
            yb -= th, yb_end -= th;
        } else {
            spot_add(&m->spots, i, 0, 0, y, tw, y_end - y);
            y += th, y_end += th;
        }
    }
}

// adjust (slot 0x174): sized to the strip and the titles, placed at the left (the middle 1024 pixels on a wider screen) above
// the interface, laid out and redrawn.
void UI_THIS alphamenu_adjust(struct game_alpha_menu *am) {
    int h = am->sprites[0].full_h * am->menu.count + am->sprite.full_h;
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), am, VT_RESIZE, am->sprite.full_w, h, 0);
    int y = word(IFACE_FIELD_A) - word(IFACE_FIELD_B) - h + *game_win_screen_h;
    win_move(&am->menu.win, screen_x0(), y);
    UI_VCALL(void(UI_THIS *)(void *), am, VT_LAYOUT);
    UI_VCALL(void(UI_THIS *)(void *), am, VT_REDRAW);
}

// draw (slot 0x30): the window cleared, the strip, each title's picture (open, under the mouse, or plain) and each shown title's
// text in capitals, in its colours (greyed or not, open or not), in the hit rectangle of the same number (counted over all titles,
// not the shown ones), less eight pixels each side.
void UI_THIS alphamenu_draw(struct game_alpha_menu *am) {
    struct game_menu *m = &am->menu;
    graphic_win_fill(&m->win, 9);
    struct game_buffer *buf = &m->buf;
    sprite_draw_2(&am->sprite, buf, am->sprite.key, 0, 0, 1, 1);
    buffer_set_font(buf, *(struct font **)game_at(MENU_FONT), NULL, NULL, NULL);
    int y = am->sprite.full_h;
    for (int i = 0; i < m->count; i++) {
        struct game_sprite *s = i == m->open ? &am->sprites[2] : i == word(MENU_HOVER) ? &am->sprites[1] : &am->sprites[0];
        sprite_draw_2(s, buf, s->key, 0, y, 1, 1);
        y += am->sprites[0].full_h;
    }
    const int32_t *colors = game_at(MENU_COLORS);
    for (int i = 0; i < m->count; i++) {
        uint8_t flags = m->entries[i].flags;
        if (!(flags & 1)) continue;
        int pair = i == m->open ? ((flags & 2) ? 4 : 0) : ((flags & 2) ? 6 : 2);
        buffer_set_text_color(buf, colors[pair], colors[pair + 1], 1, 1);
        char text[256];
        text[0] = 0;
        strcat(text, m->entries[i].text);
        const int32_t *r = m->spots.rects[i].rect;
        int32_t rect[4] = {r[0] + 8, r[1], r[2] - 8, r[3]};
        (*game_char_upper)(text);
        buffer_write_l_4(buf, text, rect, (int)strlen(text));
    }
}

// on_mouse_move (slot 0x44): the Menu's own when a PullDown is down, else the window takes the mouse's presses if no window has
// them. The title under the mouse becomes the one drawn as hovered, and the bar is redrawn; with none, the presses are let go.
void UI_THIS alphamenu_mouse_move(struct game_alpha_menu *am, int x, int y) {
    struct game_menu *m = &am->menu;
    if (m->open != -1) {
        ((void(UI_THIS *)(void *, int, int))game_at(0x5fc680))(m, x, y);
    } else if (!word(EDIT_PRESS)) {
        put_word(EDIT_PRESS, (int32_t)(uintptr_t)m);
        put_word(EDIT_PRESS_2, 0);
    }
    int id = y;
    if (spot_check(&m->spots, x, y, &id, NULL) == -1) {
        put_word(MENU_HOVER, -1);
        UI_VCALL(void(UI_THIS *)(void *), m, VT_REDRAW);
        UI_VCALL(void(UI_THIS *)(void *), m, VT_SHOW_BUFFER);
        if (word(EDIT_PRESS) == (int32_t)(uintptr_t)m) {
            put_word(EDIT_PRESS, 0);
            UI_VCALL(void(UI_THIS *)(void *), m, VT_RELEASE);
        }
        if (word(EDIT_PRESS_2) == (int32_t)(uintptr_t)m) put_word(EDIT_PRESS_2, 0);
        return;
    }
    put_word(MENU_HOVER, id);
    UI_VCALL(void(UI_THIS *)(void *), m, VT_REDRAW);
    UI_VCALL(void(UI_THIS *)(void *), m, VT_SHOW_BUFFER);
}

// pulldown_pos (slot 0x178): where the open title's PullDown goes, at the bar's right edge level with the title (nothing if none
// is open).
void UI_THIS alphamenu_pulldown_pos(struct game_alpha_menu *am, int32_t *x, int32_t *y) {
    struct game_menu *m = &am->menu;
    if (m->open == -1) return;
    const int32_t *wr = (const int32_t *)((uint8_t *)m + 0x13c);
    *x = wr[2];
    *y = m->spots.rects[m->open].rect[1] + *(int32_t *)((uint8_t *)m + 0x118) + wr[1];
}

// The bar brought up (window_closing, 0x403680, as game.c names it): nothing if it is up. The sound, the bar drawn into its
// Buffer, then slid in six steps (when the preferences let it, outside a network game), shown, and the other window redrawn.
void UI_THIS alphamenu_bring_up(struct game_alpha_menu *am) {
    struct game_menu *m = &am->menu;
    if (win_is_visible(&m->win)) return;
    if (*game_preferences & 0x400) game_wave_play(game_at(MENU_WAVE));
    UI_VCALL(void(UI_THIS *)(void *), m, VT_DRAW);
    struct ui_rect r;
    memcpy(&r, m->buf.full, sizeof r);
    win_client_to_screen(&m->win, &r.left);
    int x0 = screen_x0();
    int y = r.bottom - am->sprite.full_h, step = (r.bottom - r.top) / 5;
    buffer_set_clip(game_win_back, &r.left);
    if ((*game_preferences & 0x8000000) && !*game_net_multiplayer) {
        put_word(SLIDING, 1);
        for (int i = 6; i > 0; i--) {
            uint32_t t0 = game_time_get_time();
            buffer_draw_2(&m->buf, game_win_back, 9, x0, y, 1, 1);
            win_flip(&r.left);
            y -= step;
            wait_step(t0);
        }
        buffer_set_clip(game_win_back, game_at(SCREEN_RECT));
        put_word(SLIDING, 0);
    }
    buffer_set_clip(game_win_back, game_at(SCREEN_RECT));
    put_word(SLIDING, 0);
    game_win_show(&m->win, 3);
    put_word(MENU_SHOWING, 1);
    UI_VCALL(void(UI_THIS *)(void *), game_at(MENU_OTHER_WIN), VT_REDRAW);
}

// The bar put away (window_opening, 0x403830, as game.c names it): nothing if it is not up. The sound, the hover forgotten, the
// bar drawn, what lies under it on the Console saved, then slid back in six steps (the saved picture put back under each; the
// last lands on the end; when the preferences let it, outside a network game), hidden, and the other window redrawn.
void UI_THIS alphamenu_put_away(struct game_alpha_menu *am) {
    struct game_menu *m = &am->menu;
    if (!win_is_visible(&m->win)) return;
    if (*game_preferences & 0x400) game_wave_play(game_at(MENU_WAVE));
    put_word(MENU_HOVER, -1);
    put_word(MENU_WORD_7CFF08, 0);
    UI_VCALL(void(UI_THIS *)(void *), m, VT_DRAW);
    struct ui_rect r;
    memcpy(&r, m->buf.full, sizeof r);
    win_client_to_screen(&m->win, &r.left);
    struct ui_rect c = r;
    win_screen_to_client(console_win(), &c.left);
    int w = m->buf.width, h = -m->buf.neg_height;
    buffer_init(&am->buf, w, h, 0, NULL);
    buffer_copy_full(console_buf(), &am->buf, c.left, c.top, 0, 0, w, h);
    int x0 = screen_x0();
    int step = (r.bottom - r.top) / 5;
    buffer_set_clip(game_win_back, &r.left);
    int y = r.top, last = r.bottom - am->sprite.full_h;
    if ((*game_preferences & 0x8000000) && !*game_net_multiplayer) {
        put_word(SLIDING, 1);
        for (int i = 6; i > 0; i--) {
            uint32_t t0 = game_time_get_time();
            buffer_copy_full(&am->buf, game_win_back, 0, 0, r.left, r.top, m->buf.width, -m->buf.neg_height);
            buffer_draw_2(&m->buf, game_win_back, 9, x0, y, 1, 1);
            win_flip(&r.left);
            y += step;
            if (y >= last) y = last;
            wait_step(t0);
        }
        if (y < last) {
            buffer_copy_full(&am->buf, game_win_back, 0, 0, r.left, r.top, m->buf.width, -m->buf.neg_height);
            buffer_draw_2(&m->buf, game_win_back, 9, r.left, last, 1, 1);
            win_flip(&r.left);
        }
        buffer_set_clip(game_win_back, game_at(SCREEN_RECT));
        put_word(SLIDING, 0);
    }
    game_win_hide(&m->win);
    buffer_close(&am->buf);
    put_word(MENU_SHOWING, 0);
    UI_VCALL(void(UI_THIS *)(void *), game_at(MENU_OTHER_WIN), VT_REDRAW);
}

// The band a PullDown's line background is clipped to (alphamenu.h).
void alphamenu_line_clip(const int32_t *line, int32_t right, int32_t *clip) {
    clip[0] = 1, clip[1] = line[1], clip[2] = right - 1, clip[3] = line[3];
}

// The PullDowns' line background (game_pd_hooks[0], 0x403af0, cdecl; called with the PullDown, whether the line is the selected
// one, and its rectangle): the button frame drawn over the whole PullDown, clipped to the line's band from x 1 to one pixel short
// of the right edge (the lit frame for the selected line, the plain one for the others), and the clip put back to the whole
// Buffer. Answers 1.
int UI_CDECL alphamenu_pd_line(struct game_pulldown *pd, int selected, int32_t *r) {
    struct game_buffer *buf = &pd->buf;
    int32_t clip[4];
    alphamenu_line_clip(r, buf->full[2], clip);
    buffer_set_clip(buf, clip);
    buffer_box_sprite(buf, buf->full, game_at(selected ? FRAME_LIT : FRAME_PLAIN));
    buffer_set_clip(buf, buf->full);
    return 1;
}

// The PullDowns' background and frame (game_pd_hooks[1], 0x403b70, cdecl): the plain button frame over the whole Buffer. Answers 1.
int UI_CDECL alphamenu_pd_frame(struct game_pulldown *pd) {
    buffer_box_sprite(&pd->buf, pd->buf.full, game_at(FRAME_PLAIN));
    return 1;
}

// The nonclient height (slot 0x16c, 0x403610): the bar is the Console window's menu (its word 0xf0), and a window adds its menu's
// nonclient height to its client area's offset; the bar, a column of its own, adds none. Answers 0.
int UI_THIS alphamenu_nc_height(struct game_alpha_menu *am) {
    (void)am;
    return 0;
}

// ---- Building the bar -----------------------------------------------------------------------------------------

// top_menu (0x45fb20): the bar's titles and lines, read section by section from the game's text file (the file named at
// 0x691b1c): a section's first line names its title and each line after it names the next of the title's lines, in the order
// of the table below. The terraforming menu's lines are made from the terraforming rules (each kind's land name, a gap and its
// key) instead, with separators after the fifth, the twelfth and the fifteenth. Then a few lines are hidden and one greyed
// (the save line too where the rules forbid saving), the lines set for no unit (alphamenu_update) and the bar laid out
// (slot 0x174). The HELP title is added with a last argument of 1, the others with 0. Answers 1, at once, if a section is
// missing, else 0.
enum { T_OPEN, T_MENU, T_LINE, T_SEP, T_TERRAFORM };
static const struct {
    uint8_t op, menu;
    uint32_t id;  // a line's id; a section's name (an address) for T_OPEN; a separator's place; a title's last argument (1 for HELP)
} top_items[] = {
    {T_OPEN, 0, 0x685420}, {T_MENU, 0, 0}, {T_LINE, 0, 0x51}, {T_LINE, 0, 0x52}, {T_SEP, 0, 0x0}, {T_LINE, 0, 0x53},
    {T_LINE, 0, 0x54}, {T_LINE, 0, 0x55}, {T_LINE, 0, 0x56}, {T_LINE, 0, 0x57}, {T_LINE, 0, 0x58}, {T_SEP, 0, 0x0},
    {T_LINE, 0, 0x59}, {T_LINE, 0, 0x5a}, {T_SEP, 0, 0x0}, {T_LINE, 0, 0x5b}, {T_LINE, 0, 0x5c}, {T_LINE, 0, 0x5d},
    {T_OPEN, 0, 0x685428}, {T_MENU, 1, 0}, {T_LINE, 1, 0x105}, {T_LINE, 1, 0x106}, {T_LINE, 1, 0x107}, {T_SEP, 1, 0x0},
    {T_LINE, 1, 0x103}, {T_SEP, 1, 0x0}, {T_LINE, 1, 0x108}, {T_LINE, 1, 0x109}, {T_LINE, 1, 0x10a}, {T_SEP, 1, 0x0},
    {T_LINE, 1, 0x10b}, {T_LINE, 1, 0x10c}, {T_LINE, 1, 0x10d}, {T_LINE, 1, 0x10e}, {T_SEP, 1, 0x0}, {T_LINE, 1, 0x10f},
    {T_LINE, 1, 0x110}, {T_LINE, 1, 0x111}, {T_LINE, 1, 0x113}, {T_SEP, 1, 0x9}, {T_LINE, 1, 0x114}, {T_LINE, 1, 0x115},
    {T_OPEN, 0, 0x68542c}, {T_MENU, 8, 0}, {T_LINE, 8, 0x800}, {T_LINE, 8, 0x801}, {T_LINE, 8, 0x802}, {T_LINE, 8, 0x803},
    {T_LINE, 8, 0x804}, {T_SEP, 8, 0x0}, {T_LINE, 8, 0x805}, {T_SEP, 8, 0x0}, {T_LINE, 8, 0x806}, {T_LINE, 8, 0x807},
    {T_LINE, 8, 0x808}, {T_OPEN, 0, 0x685434}, {T_MENU, 2, 0}, {T_LINE, 2, 0x200}, {T_LINE, 2, 0x201}, {T_SEP, 2, 0x0},
    {T_LINE, 2, 0x203}, {T_LINE, 2, 0x204}, {T_LINE, 2, 0x205}, {T_LINE, 2, 0x206}, {T_LINE, 2, 0x207}, {T_LINE, 2, 0x208},
    {T_SEP, 2, 0x0}, {T_LINE, 2, 0x209}, {T_LINE, 2, 0x20a}, {T_LINE, 2, 0x20b}, {T_LINE, 2, 0x20c}, {T_LINE, 2, 0x215},
    {T_SEP, 2, 0x0}, {T_LINE, 2, 0x20f}, {T_LINE, 2, 0x210}, {T_LINE, 2, 0x211}, {T_LINE, 2, 0x212}, {T_LINE, 2, 0x213},
    {T_SEP, 2, 0x0}, {T_LINE, 2, 0x216}, {T_LINE, 2, 0x217}, {T_LINE, 2, 0x214}, {T_OPEN, 0, 0x685438}, {T_MENU, 3, 0},
    {T_LINE, 3, 0x300}, {T_LINE, 3, 0x301}, {T_LINE, 3, 0x302}, {T_SEP, 3, 0x2}, {T_LINE, 3, 0x305}, {T_LINE, 3, 0x309},
    {T_LINE, 3, 0x30a}, {T_LINE, 3, 0x310}, {T_LINE, 3, 0x308}, {T_LINE, 3, 0x311}, {T_LINE, 3, 0x312}, {T_SEP, 3, 0x0},
    {T_LINE, 3, 0x314}, {T_LINE, 3, 0x31b}, {T_LINE, 3, 0x324}, {T_LINE, 3, 0x306}, {T_LINE, 3, 0x304}, {T_SEP, 3, 0x0},
    {T_LINE, 3, 0x318}, {T_LINE, 3, 0x319}, {T_LINE, 3, 0x31a}, {T_LINE, 3, 0x317}, {T_LINE, 3, 0x316}, {T_SEP, 3, 0x0},
    {T_LINE, 3, 0x313}, {T_LINE, 3, 0x31c}, {T_LINE, 3, 0x31d}, {T_LINE, 3, 0x31e}, {T_LINE, 3, 0x31f}, {T_LINE, 3, 0x320},
    {T_SEP, 3, 0x0}, {T_LINE, 3, 0x321}, {T_LINE, 3, 0x307}, {T_LINE, 3, 0x322}, {T_LINE, 3, 0x315}, {T_LINE, 3, 0x323},
    {T_OPEN, 0, 0x685440}, {T_MENU, 9, 0}, {T_TERRAFORM, 9, 0}, {T_SEP, 9, 0x5}, {T_LINE, 9, 0x9f8}, {T_LINE, 9, 0x9f9},
    {T_SEP, 9, 0x6}, {T_LINE, 9, 0x9f0}, {T_LINE, 9, 0x9f1}, {T_SEP, 9, 0x7}, {T_LINE, 9, 0x9f3}, {T_LINE, 9, 0x9f4},
    {T_LINE, 9, 0x9f5}, {T_LINE, 9, 0x9f6}, {T_LINE, 9, 0x9f7}, {T_LINE, 9, 0x9f2}, {T_OPEN, 0, 0x685450}, {T_MENU, 6, 0},
    {T_LINE, 6, 0x600}, {T_LINE, 6, 0x601}, {T_SEP, 6, 0x0}, {T_LINE, 6, 0x602}, {T_LINE, 6, 0x603}, {T_LINE, 6, 0x604},
    {T_LINE, 6, 0x605}, {T_SEP, 6, 0x0}, {T_LINE, 6, 0x606}, {T_LINE, 6, 0x607}, {T_LINE, 6, 0x608}, {T_LINE, 6, 0x609},
    {T_SEP, 6, 0x0}, {T_LINE, 6, 0x60a}, {T_LINE, 6, 0x60b}, {T_LINE, 6, 0x60c}, {T_LINE, 6, 0x60d}, {T_LINE, 6, 0x60e},
    {T_SEP, 6, 0x0}, {T_LINE, 6, 0x60f}, {T_LINE, 6, 0x610}, {T_LINE, 6, 0x611}, {T_LINE, 6, 0x612}, {T_LINE, 6, 0x613},
    {T_SEP, 6, 0x0}, {T_LINE, 6, 0x614}, {T_LINE, 6, 0x615}, {T_LINE, 6, 0x616}, {T_LINE, 6, 0x617}, {T_SEP, 6, 0x0},
    {T_LINE, 6, 0x618}, {T_LINE, 6, 0x619}, {T_LINE, 6, 0x61a}, {T_LINE, 6, 0x61b}, {T_OPEN, 0, 0x68545c}, {T_MENU, 10, 0},
    {T_LINE, 10, 0xa00}, {T_LINE, 10, 0xa01}, {T_SEP, 10, 0x0}, {T_LINE, 10, 0xa10}, {T_LINE, 10, 0xa11},
    {T_LINE, 10, 0xa12}, {T_LINE, 10, 0xa13}, {T_LINE, 10, 0xa14}, {T_LINE, 10, 0xa15}, {T_LINE, 10, 0xa16},
    {T_SEP, 10, 0x0}, {T_LINE, 10, 0xa17}, {T_LINE, 10, 0xa18}, {T_LINE, 10, 0xa19}, {T_SEP, 10, 0x0}, {T_LINE, 10, 0xa20},
    {T_LINE, 10, 0xa21}, {T_LINE, 10, 0xa22}, {T_LINE, 10, 0xa24}, {T_SEP, 10, 0x0}, {T_LINE, 10, 0xa48},
    {T_LINE, 10, 0xa30}, {T_LINE, 10, 0xa31}, {T_LINE, 10, 0xa32}, {T_SEP, 10, 0x0}, {T_LINE, 10, 0xa36},
    {T_LINE, 10, 0xa37}, {T_LINE, 10, 0xa40}, {T_LINE, 10, 0xa41}, {T_SEP, 10, 0x0}, {T_LINE, 10, 0xa50},
    {T_LINE, 10, 0xa51}, {T_LINE, 10, 0xa52}, {T_LINE, 10, 0xa53}, {T_SEP, 10, 0x0}, {T_LINE, 10, 0xa54},
    {T_OPEN, 0, 0x685464}, {T_MENU, 7, 1}, {T_LINE, 7, 0x701}, {T_LINE, 7, 0x702}, {T_LINE, 7, 0x703}, {T_SEP, 7, 0x0},
    {T_LINE, 7, 0x704}, {T_LINE, 7, 0x70b}, {T_LINE, 7, 0x70c}, {T_SEP, 7, 0x0}, {T_LINE, 7, 0x70d}, {T_LINE, 7, 0x70e},
    {T_SEP, 7, 0x0}, {T_LINE, 7, 0x70a}, {T_LINE, 7, 0x705}, {T_LINE, 7, 0x706}, {T_LINE, 7, 0x707}, {T_LINE, 7, 0x708},
    {T_LINE, 7, 0x709}, {T_SEP, 7, 0x0}, {T_LINE, 7, 0x720}, {T_LINE, 7, 0x721}, {T_LINE, 7, 0x722}, {T_LINE, 7, 0x723},
    {T_LINE, 7, 0x724}, {T_LINE, 7, 0x725}, {T_SEP, 7, 0x0}, {T_LINE, 7, 0x750}, {T_LINE, 7, 0x751},
};
typedef int(UI_THIS *add_menu_fn)(struct game_menu *m, int id, const char *text, int unk);
typedef int(UI_THIS *add_line_fn)(struct game_menu *m, int menu, int id, const char *text);
static const char *next_line(void) { return ((const char *(*)(void))game_text_get)(); }
static void add_line(struct game_menu *m, int menu, int id, const char *text) { ((add_line_fn)game_at(0x5fb100))(m, menu, id, text); }

static void terraform_lines_add(struct game_menu *m) {
    for (int i = 0; i < TERRAFORM_COUNT; i++) {
        tf_name_start(i, 0);
        strcat(game_str_buffer, text_at(0x68544c));
        tf_name_key(i);
        add_line(m, M_TERRAFORM, TERRAFORM_LINE + i, game_str_buffer);
        if (i == 4 || i == 11 || i == 14) menu_add_separator(m, M_TERRAFORM, i == 14);
    }
}

int UI_THIS alphamenu_build(struct game_alpha_menu *am) {
    struct game_menu *m = &am->menu;
    ((int (*)(int))game_at(0x5873c0))(0);
    for (size_t k = 0; k < sizeof top_items / sizeof top_items[0]; k++) {
        int menu = top_items[k].menu, id = (int)top_items[k].id;
        switch (top_items[k].op) {
        case T_OPEN:
            if (game_text_open(*(char **)game_at(0x691b1c), (char *)game_at(top_items[k].id))) return 1;
            break;
        case T_MENU: {
            const char *text = next_line();
            ((add_menu_fn)game_at(0x5faef0))(m, menu, text, id);
            break;
        }
        case T_LINE: add_line(m, menu, id, next_line()); break;
        case T_SEP: menu_add_separator(m, menu, id); break;
        case T_TERRAFORM: terraform_lines_add(m); break;
        }
    }
    hide(m, M_NETWORK, 0x106);
    hide(m, M_NETWORK, 0x107);
    hide(m, M_ACTION, 0x301);
    hide(m, M_ACTION, 0x309);
    hide(m, M_ACTION, 0x30a);
    hide(m, M_ACTION, 0x310);
    hide(m, M_ACTION, 0x306);
    hide(m, M_ACTION, 0x304);
    grey(m, M_ACTION, 0x305);
    if (*game_rules & 0x400) hide(m, M_GAME, 0x5a);
    alphamenu_update(m, -1);
    UI_VCALL(void(UI_THIS *)(struct game_menu *), m, 0x174);
    return 0;
}

// ---- Checks ---------------------------------------------------------------------------------------------------

#define P(p) ((int)(uintptr_t)(p))
// What the update writes: the lines of the Menu's PullDowns, and the string buffer.
static void writes_menu_lines(struct hook_writes *w, struct game_menu *m) {
    for (int i = 0; i < 15; i++) {
        if (m->entries[i].id == -1) break;
        struct game_pulldown *p = m->entries[i].pd;
        if (p) hooks_writes_add(w, &p->items, offsetof(struct game_pulldown, ff38) - offsetof(struct game_pulldown, items));
    }
    hooks_writes_add(w, game_str_buffer, 0x400);
}
SHADOW_WRITER_T(ALPHAMENU, int, alphamenu_update, (struct game_menu * m, int veh), (m, veh), writes_menu_lines(&w_, m), "%d, %d",
                P(m), veh)

// ---- Sweep ----------------------------------------------------------------------------------------------------

static uint32_t seed;
static uint32_t mix(uint32_t a) {
    a ^= a >> 16, a *= 0x7feb352du;
    a ^= a >> 15, a *= 0x846ca68bu;
    return a ^ (a >> 16);
}
static int rnd(int n) {
    seed = mix(seed + 0x9e3779b9u);
    return (int)(seed % (uint32_t)n);
}

// The update on the Console's bar for up to 96 units (and none), with the words it reads set at random: the preference that
// shows the extra lines, the game's state and rules bits, a network or email game, the unit mode and the objectives.
static void sweep_update(void) {
    struct game_menu *m = game_at(CONSOLE_MENU);
    if (m->count <= 0 || m->entries[0].id == -1) return;
    int32_t prefs = *game_more_preferences, net = *game_net_multiplayer, pbem = *game_pbem, vmode = *game_console_veh_mode;
    uint32_t state = *game_state, rules = *game_rules, more = *game_more_rules;
    int32_t req = *game_objectives_required, sudden = *game_objectives_sudden_death;
    int32_t *peers = game_at(0x93e8ec), peers0 = *peers;
    int n = *game_veh_count, tries = n <= 96 ? n + 1 : 97;
    for (int k = 0; k < tries; k++) {
        int veh = k == tries - 1 ? -1 : n <= 96 ? k : rnd(n);
        int r = rnd(1 << 16);
        *game_more_preferences = (r & 1) ? prefs ^ PREF_MENU_LINES : prefs;
        *game_state = state ^ ((r & 2) ? 0x1000 : 0) ^ ((r & 4) ? 0x40 : 0) ^ ((r & 8) ? 0x10 : 0) ^ ((r & 0x10) ? 2 : 0) ^
                      ((r & 0x20) ? 0x80 : 0);
        *game_rules = rules ^ ((r & 0x40) ? 0x400 : 0) ^ ((r & 0x80) ? 0x200 : 0) ^ ((r & 0x100) ? 4 : 0);
        *game_more_rules = more ^ ((r & 0x200) ? 8 : 0);
        *game_net_multiplayer = (r & 0x400) ? !net : net;
        *game_pbem = (r & 0x800) ? !pbem : pbem;
        *game_console_veh_mode = (r & 0x1000) ? !vmode : (veh >= 0 ? 1 : vmode);
        *game_objectives_required = (r & 0x2000) ? 1000 : req;
        *game_objectives_sudden_death = (r & 0x4000) ? 1000 : sudden;
        static const int32_t peer_words[] = {0, 1, 0xff};
        *peers = (r & 0x8000) ? peer_words[rnd(3)] : peers0;
        check_alphamenu_update(m, veh);
    }
    *game_more_preferences = prefs, *game_net_multiplayer = net, *game_pbem = pbem, *game_console_veh_mode = vmode;
    *game_state = state, *game_rules = rules, *game_more_rules = more;
    *game_objectives_required = req, *game_objectives_sudden_death = sudden, *peers = peers0;
}

static void alphamenu_sweep(void) {
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    seed = mix((uint32_t)*game_turn * 0x2545f491u);
    sweep_update();
    hooks_sweeping = sweeping;
}

// ---- Hooks ----------------------------------------------------------------------------------------------------

static const struct hook alphamenu_hooks[] = {
    UI_HOOK(0x402f40, alphamenu_init, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xcb, 0x05, 0x65, 0x00),  // ...; push -1; push handler
    UI_HOOK(0x4031a0, alphamenu_layout, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x2c),
    UI_HOOK(0x4032a0, alphamenu_adjust, 0x56, 0x8b, 0xf1, 0x57, 0x6a, 0x00),  // push esi; mov esi, ecx; push edi; push 0
    UI_HOOK(0x403340, alphamenu_draw, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x18, 0x01, 0x00, 0x00),
    UI_HOOK(0x403550, alphamenu_mouse_move, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08),
    UI_HOOK(0x403610, alphamenu_nc_height, 0x33, 0xc0, 0xc3, 0x90, 0x90),  // xor eax, eax; ret; nop; nop
    UI_HOOK(0x403620, alphamenu_pulldown_pos, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    UI_HOOK(0x403680, alphamenu_bring_up, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x20),
    UI_HOOK(0x403830, alphamenu_put_away, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x34),
    UI_HOOK(0x403af0, alphamenu_pd_line, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),   // push ebp; mov ebp, esp; sub esp, 0x10
    UI_HOOK(0x403b70, alphamenu_pd_frame, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),  // push ebp; mov ebp, esp; mov eax, [ebp+8]
    UI_HOOK(0x45fb20, alphamenu_build, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),  // push ebp; mov ebp, esp; sub esp, 8
    HOOK(0x460dd0, alphamenu_update, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x5c),  // push ebp; mov ebp, esp; sub esp, 0x5c
};

struct hook_module alphamenu_module = {"alphamenu", alphamenu_hooks, HOOK_COUNT(alphamenu_hooks), alphamenu_sweep, NULL, -1};
