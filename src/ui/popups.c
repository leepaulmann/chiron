// The popup front ends: the functions every scripted message of the game goes through. popp shows a message from a script
// file (SCRIPT.txt, or the alien factions' own files in Alien Crossfire) with a picture and a callback; popb the base
// messages (a base's growth, riots, starvation: its "don't show again" warnings, with a sound and a list of choices); popt a
// message in the tutorial's style; parse_it fills in a label's text without showing it. veh_pick is the list of the units
// in a square (the main screen's click on a stack, the editor), with a picture of each unit drawn by a callback and its two
// click callbacks, which wake the unit chosen; popup_with_unit is a message with one unit's picture (the main screen's).
//
// None of these is a class: each builds a Popup on its stack with the constructor (0x4048a0), runs it (base_pop_exec_3) and
// takes it apart again member by member, as the originals inline the destructor; the members' order, and which of them a
// path takes apart through a wrapper and which inline, differ from function to function and are repeated call for call
// (with the stores of vtable pointers). They are one module, so CHIRON_SKIP=popups gives them all back.
//
// In shadow mode quiet.c keeps its hooks on popp and popb in front of these (hooks_apply chains them): in a check the call is
// held and answered, and made after the check, so the held calls reach this code as the original's did. The functions the
// originals call that quiet.c also hooks (the Popup's loader, base_pop_exec_3, the picture's size, the text reader, the
// sprite box, the console's focus) are called at their game addresses, so they stay behind their quiet hooks.
//
// Checked by tests/scenes/popups_front.scene (popp, popb with its choices and the warning turned off, popt, veh_pick, the
// click callbacks) and the existing scenes whose messages go through popp (first_turn's landing message, popups).
// popup_item_draw (0x48cf00) has no caller in the game (a draw callback nothing installs); it is rebuilt from the
// disassembly and cannot be checked.
//
// Differences from the original that can't be seen: the exception frames are not reproduced. Differences from
// OpenSMACX/Thinker: neither has these bodies; popp, popb, popt, parse_it and veh_pick are Thinker's names, the rest our own.
#include "ui.h"

#include <stdint.h>
#include <string.h>

#include "../engine/game.h"

// ---- The Popup on the stack -------------------------------------------------------------------------------------------

enum { STACK_POPUP = 0x5400 };
// The Popup's offsets these functions use.
enum {
    POP_SPRITE = 0x2118,       // a Sprite for the picture
    POP_ICON = 0x2144,         // the picture shown (a Sprite), or 0
    POP_DIALOGS = 0x21d0,      // the list of choices
    POP_BOX = 0x2240,          // a sprite box: pictures as choices (its scale at 0x225c, 0x2260; its draw callback at 0x22a4)
    POP_BOX_SCALE = 0x225c,
    POP_BOX_DRAW = 0x22a4,
    POP_BOX_EMPTY = 0x2274,    // the sprite box's first word: 0 while it holds nothing (the picture is then the Popup's)
    POP_SELECT = 0xa44,        // the choice selected first (-1: none)
    POP_BUTTONS = 0x30ac,      // which buttons: 0x3ea shows the one that turns the warning off, 2 not
    POP_BUTTON = 0x3100,       // the button the popup was left with (the warning's: turn it off)
    POP_SCALE = 0x3104,        // the picture's scale (a ratio, 0x3108 the denominator)
    POP_CLICK = 0x3160,        // the sprite box's click callbacks (0x3164 the second)
    POP_DRAW = 0x3168,         // the function that draws the picture in place of the Popup
};

static inline uint32_t *w32(uint8_t *o, uint32_t off) { return (uint32_t *)(o + off); }

typedef void(UI_THIS *method_fn)(void *);
static void call(uint32_t addr, void *o) { ((method_fn)(uintptr_t)game_va(addr))(o); }

// The vtable pointers the destructor stores before each member's close: the Win's and the Buffer's (0x444 further on).
static void vtables(uint8_t *o, uint32_t win, uint32_t buf) {
    *w32(o, 0) = game_va(win);
    *w32(o, 0x444) = game_va(buf);
}

// A button member taken apart inline: its close and its BaseButton destructor.
static void button_end(uint8_t *m) {
    vtables(m, 0x669754, 0x66974c);
    call(0x607da0, m);
    call(0x607040, m);
}

// A button member taken apart by its destructor (0x406880), which does the same.
static void button_dtor(uint8_t *m) { call(0x406880, m); }

// The start every path shares: the Popup's own close and its scroll bar's.
static void close_begin(uint8_t *pop) {
    vtables(pop, 0x6695c8, 0x6695c0);
    call(0x404900, pop);
    vtables(pop + 0x3230, 0x669d58, 0x669d50);
    call(0x605370, pop + 0x3230);
}

// The scroll bar's two buttons (inline or by destructor) and its GraphicWin.
static void scroll_end(uint8_t *pop, int inline_4828, int inline_3cdc) {
    if (inline_4828) button_end(pop + 0x4828);
    else button_dtor(pop + 0x4828);
    if (inline_3cdc) button_end(pop + 0x3cdc);
    else button_dtor(pop + 0x3cdc);
    call(0x5d4dd0, pop + 0x3230);
}

// The ending most paths take: the scroll bar's, then the BasePop's destructor (0x4064d0).
static void end_short(uint8_t *pop, int inline_4828, int inline_3cdc) {
    close_begin(pop);
    scroll_end(pop, inline_4828, inline_3cdc);
    call(0x4064d0, pop);
}

// A dialog list member (0x2178 or 0x21a8) taken apart inline: its close, then the game's string list head put back.
static void list_end(uint8_t *m) {
    call(0x4066c0, m);
    *w32(m, 0) = game_va(0x6693ac);
    *(uint32_t *)game_at(0x9b3374) = *w32(m, 4);
}

// The ending with the BasePop's destructor inlined too: its close, its members in the destructor's order, and the Popup's
// GraphicWin. `wrapped_lists`: the two lists taken apart through their owners' destructor (0x406820, on 0x2180 and 0x2150),
// as popb does; `inline_15a8` and `inline_a5c`: those buttons inline or by destructor.
static void end_full(uint8_t *pop, int wrapped_lists, int inline_15a8, int inline_a5c) {
    close_begin(pop);
    scroll_end(pop, 1, 1);
    vtables(pop, 0x6698d4, 0x6698cc);
    call(0x600f00, pop);
    call(0x5fa870, pop + 0x3098);
    call(0x406910, pop + 0x2358);
    call(0x608e10, pop + 0x2d70);
    call(0x5d4dd0, pop + 0x2358);
    if (wrapped_lists) {
        call(0x406820, pop + 0x2180);
        call(0x406820, pop + 0x2150);
    } else {
        list_end(pop + 0x21a8);
        list_end(pop + 0x2178);
    }
    call(0x5e3820, pop + POP_SPRITE);
    if (inline_15a8) button_end(pop + 0x15a8);
    else button_dtor(pop + 0x15a8);
    if (inline_a5c) button_end(pop + 0xa5c);
    else button_dtor(pop + 0xa5c);
    call(0x5d45b0, pop + 0xa28);
    call(0x5d4dd0, pop);
}

// The picture of a message: loaded into the Popup's Sprite and shown, when the file's size can be read and it loads.
static void load_picture(uint8_t *pop, char *picture) {
    int w, h;
    if (game_pcx_dimensions(picture, &w, &h)) return;
    if (game_sprite_init(pop + POP_SPRITE, picture, w, h)) return;
    *w32(pop, POP_ICON) = (uint32_t)(uintptr_t)(pop + POP_SPRITE);
}

// The picture shown in the Popup is the given sprite only while the sprite box holds nothing.
static void set_icon_unless_box(uint8_t *pop, void *sprite) {
    *w32(pop, POP_ICON) = *w32(pop, POP_BOX_EMPTY) ? 0 : (uint32_t)(uintptr_t)sprite;
}

// ---- The game's data and code by address ---------------------------------------------------------------------------

enum {
    ALIEN_I_SCRIPT = 0x691b20,  // the name of the Progenitors' script files: the Caretakers'...
    ALIEN_U_SCRIPT = 0x691b24,  // ...and the Usurpers'
    S_SCRIPT_TXT = 0x686b20,    // "SCRIPT.txt"
    S_RB = 0x686b2c,            // "rb"
    S_ALIEN_I_TXT = 0x686b30,   // "alienIscript.txt"
    S_RB_2 = 0x686b44,
    S_ALIEN_U_TXT = 0x686b48,   // "alienuscript.txt"
    S_INJAIL = 0x686b5c,        // the network notice: the unit is held
    S_INJAIL_2 = 0x686b64,
    S_SPACE = 0x682820,         // " "
    POP_STYLE = 0x6a721c,       // the popups' style word: 6 while veh_pick's list runs
    POP_LAST_BUTTON = 0x9bc070, // the button the last message was left with
    CONSOLE = 0x9156b0,
    NET_DAEMON = 0x93cd90,
    NETMSG = 0x805338,
    WARNINGS_SAVED = 0x94b46c,  // the preferences' copy of the warnings
    SPRITE_SCALE_DEN = 0x696d1c,
    // The labels popb's choices and its warning's line are read from.
    L_ZOOM = 44, L_CONTINUE = 45, L_STAPLE = 491, L_WARNING = 443,
    // The callbacks the originals install, as the game's addresses (they reach the hooks below).
    UNIT_DRAW = 0x48ceb0, PICK_CLICK = 0x48cf50, PICK_CLICK_2 = 0x48d010,
    SOUND_NET = 0x21,
};

static char *text(uint32_t addr) { return (char *)game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }

static int is_alien(int faction) { return (game_faction_defs[faction].rule_flags & RULE_FLAG_ALIEN) != 0; }

// ---- parse_it, popt -----------------------------------------------------------------------------------------------

// parse_it (0x48c060): a label's text read from a file and filled in (parse_says' words) into the message buffer, which is
// left empty when the label isn't found. Answers the reader's error, or what parse_string leaves in eax.
static int parse_it(char *file, char *label) {
    game_str_buffer[0] = 0;
    int r = game_x_text_open(file, label);
    if (r) return r;
    game_text_get();
    game_parse_string(*game_text_line, game_str_buffer);
    return 0;
}

// popt (0x48c320): a message (X_pops, 0x5bf480) in the tutorial's style, the normal style put back after.
static int popt(char *file, char *label, int a, int b, int c) {
    game_pop_style_tutorial();
    int r = ((int (*)(char *, char *, int, int, int, int))(uintptr_t)game_va(0x5bf480))(file, label, a, b, c, 0);
    game_pop_style_normal();
    return r;
}

// ---- popp ------------------------------------------------------------------------------------------------------------

// The file a message from the game's script is read from in Alien Crossfire: an alien player's own (alienIscript or
// alienuscript, by which of the two it is) when that file exists, and in the talks the alien rival's; else none.
static char *alien_script(void) {
    if (!*game_expansion) return NULL;
    int me = *game_current_faction;
    if (is_alien(me)) {
        void *f = game_crt_fopen(text(S_ALIEN_I_TXT), text(S_RB));
        if (!f) return NULL;
        game_fclose(f);
        return *(char **)game_at(ALIEN_I_SCRIPT);
    }
    int rival = *game_diplo_second;
    if (rival <= 0 || rival >= 8 || !is_alien(rival)) return NULL;
    void *f = game_crt_fopen(text(S_ALIEN_U_TXT), text(S_RB_2));
    if (!f) return NULL;
    game_fclose(f);
    return *(char **)game_at(ALIEN_U_SCRIPT);
}

// popp (0x48c0a0): a message from a script file and label, with flags, a picture (a PCX file) and a function the Popup runs.
// A message from the game's own script (its file or SCRIPT.txt) is read first from the alien file when there is one, and
// from the given file when the label isn't there. Answers the button chosen; the Popup's last button is left in 0x9bc070.
static int popp(char *file, char *label, int flags, char *picture, void *fn) {
    uint8_t pop[STACK_POPUP] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    char *alt = NULL;
    if (!strcmp(file, *game_script_file) || !strcmp(file, text(S_SCRIPT_TXT))) alt = alien_script();
    if (!alt || game_popup_start(pop, alt, label, -1, 0, flags, 0)) game_popup_start(pop, file, label, -1, 0, flags, 0);
    if (picture) load_picture(pop, picture);
    int r = game_base_pop_exec_3(pop, 0, (int)(intptr_t)fn);
    put_word(POP_LAST_BUTTON, *(int32_t *)(pop + POP_BUTTON));
    close_begin(pop);
    scroll_end(pop, 1, 0);
    call(0x4064d0, pop);
    return r;
}

// ---- popb ------------------------------------------------------------------------------------------------------------

// popb (0x48c650): a message about the current base, from the game's script file. Shown only to its human owner (in a
// hotseat game to anyone), and not once the game is over without its final score done. The base's name fills in the text;
// the sound (or, in a network game without one, sound 0x21) plays while it shows and fades after.
//
// `flags` names the warning the message is (a bit of the warnings word): while that warning is on (outside a hotseat game)
// the message has the button that turns it off, the main map is centred on the base for its owner or a base the player can
// see (unless the preferences say not to), and the picture is shown. On the owner's own turn, outside network and hotseat
// games and while the base screen is not up, it lists the choices: zoom to the base, continue, and for a warning with bit 8
// (a riot) in a base above size 1 nerve stapling when the faction's police (with a Brood Pit, two better) allows; and a
// line saying the warning can be turned off. A sprite shown in a box replaces the picture.
//
// The button that turns the warning off saves the preferences and answers 0. Otherwise the choice: 0 (zoom) sets the
// upkeep flag (the base screen opens), 2 (continue) marks the base, 3 staples it. In network and hotseat games it answers
// 1, and in a network game a human owner's base gets state bit 0x10.
static int popb(char *label, int flags, int sound, char *picture, void *sprite) {
    uint8_t pop[STACK_POPUP] __attribute__((aligned(16)));
    char text_label[0x100];
    game_popup_ctor(pop);
    struct base *b = *game_current_base;
    int faction = b->faction;
    if (!game_is_human(faction) || ((*game_state & GAME_STATE_DONE) && !(*game_state & GAME_STATE_FINAL_SCORE_DONE)) ||
        (faction != *game_current_faction && !*game_pbem)) {
        end_short(pop, 0, 0);
        return 0;
    }
    strcpy(text_label, label);
    game_parse_says(0, b->name, -1, -1);
    if (sound >= 0) game_fx_play(game_fx, sound);
    else if (*game_net_multiplayer) game_fx_play(game_fx, SOUND_NET);
    game_popup_start(pop, game_pop_file, text_label, -1, 0, 0, 0);
    if (flags && (*game_warnings & flags) && !*game_pbem) {
        int me = *game_current_faction;
        *(int32_t *)(pop + POP_BUTTONS) = 0x3ea;
        struct base *cur = &game_bases[*game_current_base_id];
        int seen = faction == me || (*game_state & GAME_STATE_OMNISCIENT) || cur->faction == me || (cur->visibility & (1 << me));
        if (seen && !(*game_more_preferences & 4)) game_console_focus(game_at(CONSOLE), b->x, b->y, faction);
        if (picture) load_picture(pop, picture);
    } else {
        *(int32_t *)(pop + POP_BUTTONS) = 2;
    }
    if (!*game_upkeep_flag && faction == *game_current_faction && !*game_net_multiplayer && !*game_pbem) {
        game_dialogs_item(pop + POP_DIALOGS, game_label(L_ZOOM), 0);
        game_dialogs_item(pop + POP_DIALOGS, game_label(L_CONTINUE), 1);
        if ((flags & 8) && b->pop_size > 1 && !*game_net_multiplayer) {
            struct base *cur = &game_bases[*game_current_base_id];
            int pit = game_has_facility(cur, FAC_BROOD_PIT);
            if (game_factions[faction].se_pending[SE_POLICE] + pit * 2 >= 0)
                game_dialogs_item(pop + POP_DIALOGS, game_label(L_STAPLE), 3);
        }
        if (flags) ((int(UI_THIS *)(void *, char *))(uintptr_t)game_va(0x6019f0))(pop, game_label(L_WARNING));
        *(int32_t *)(pop + POP_SELECT) = 0;
    }
    if (sprite) {
        set_icon_unless_box(pop, sprite);
        game_sprite_box_sprite(pop + POP_BOX, sprite, 0, 0);
        *(int32_t *)(pop + POP_SCALE) = 2;
        *(int32_t *)(pop + POP_SCALE + 4) = 1;
    }
    int r = game_base_pop_exec_3(pop, 0, 0);
    if (*game_net_multiplayer || *game_pbem) {
        r = 1;
        if (*game_net_multiplayer) {
            struct base *nb = *game_current_base;
            int f = nb->faction;
            if (f == *game_current_faction && game_is_human(f)) nb->state |= 0x10;
        }
    }
    if (sound >= 0) game_fx_fade(game_fx, sound);
    b = *game_current_base;
    if (*(int32_t *)(pop + POP_BUTTON)) {
        *game_warnings &= ~flags;
        put_word(WARNINGS_SAVED, *game_warnings);
        game_prefs_save(0);
        end_full(pop, 1, 0, 0);
        return 0;
    }
    if (r == 0) *game_upkeep_flag = 1;
    else if (r == 2) b->governor |= 0x80000040u;
    else if (r == 3) ((void (*)(int))(uintptr_t)game_va(0x4ca7f0))(*game_current_base_id);
    end_short(pop, 1, 1);
    return r;
}

// ---- Unit pictures ---------------------------------------------------------------------------------------------------

// The sprite a unit is drawn in: 100 by 75, filled with the transparent colour.
static void unit_sprite_open(uint8_t *spr) {
    call(0x5e37e0, spr);
    ((int(UI_THIS *)(void *, int, int, int))(uintptr_t)game_va(0x5eaf3f))(spr, 100, 75, *game_flat_fill);
}

// popup_unit_draw (0x48ceb0): the sprite box's (or the Popup's) draw callback: the unit `veh` drawn at (x, y) on the
// window's Buffer, a little smaller than the map's scale.
static int popup_unit_draw(void *sprite, uint8_t *host, int veh, int x, int y) {
    (void)sprite;
    int zoom = (*game_sprite_scale << 4) / word(SPRITE_SCALE_DEN) - 16;
    return game_veh_draw(host ? host + 0x444 : NULL, veh, x, y, zoom, 0, 0);
}

// popup_item_draw (0x48cf00): a draw callback nothing installs: the box sprite 0x7777a0 as the Popup's picture (while the
// box is empty) and in the box with the given id, drawn by popup_unit_draw.
static void popup_item_draw(uint8_t *pop, int id) {
    *w32(pop, POP_ICON) = *w32(pop, POP_BOX_EMPTY) ? 0 : game_va(0x7777a0);
    game_sprite_box_sprite(pop + POP_BOX, game_at(0x7777a0), 0, id);
    *w32(pop, POP_DRAW) = game_va(UNIT_DRAW);
}

// popup_with_unit (0x48c360): a message from a file and label with the unit `veh`'s picture beside it, drawn by
// popup_unit_draw. Answers the button chosen; the Popup's last button is left in 0x9bc070.
static int popup_with_unit(char *file, char *label, int veh, int flags) {
    uint8_t pop[STACK_POPUP] __attribute__((aligned(16)));
    uint8_t spr[0x40] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    unit_sprite_open(spr);
    game_popup_start(pop, file, label, -1, 0, flags, 0);
    set_icon_unless_box(pop, spr);
    *w32(pop, POP_DRAW) = game_va(UNIT_DRAW);
    game_sprite_box_sprite(pop + POP_BOX, spr, 0, veh);
    int r = game_base_pop_exec_3(pop, 0, 0);
    put_word(POP_LAST_BUTTON, *(int32_t *)(pop + POP_BUTTON));
    call(0x5e3820, spr);
    end_full(pop, 0, 1, 1);
    return r;
}

// ---- veh_pick --------------------------------------------------------------------------------------------------------

// A unit picked from the list woken: in a network game a unit that can still be selected, with no orders and none of the
// state bits 0x8004200, is just taken (answers 1). A unit held in jail gets the INJAIL notice. Otherwise the unit is
// locked for the network, woken and synchronized. The first callback answers 0 after; the second 1 (0 when the lock
// fails).
static int pick_click(int veh, uint32_t injail, int woken) {
    if (*game_net_multiplayer && ((int (*)(int))(uintptr_t)game_va(0x5c1a20))(veh)) {
        struct veh *v = &game_vehs[veh];
        if (!v->order && !(v->state & 0x8004200)) return 1;
    }
    if (((int (*)(int))(uintptr_t)game_va(0x5c1c40))(veh)) {
        game_netmsg_pop(game_at(NETMSG), text(injail), 5000, 0, NULL);
        return 0;
    }
    if (game_net_lock_veh(game_at(NET_DAEMON), &veh, 0, -1, -1, 0)) return 0;
    ((void (*)(int))(uintptr_t)game_va(0x5c1d70))(veh);
    game_synch_veh(veh);
    game_net_await_synch(game_at(NET_DAEMON));
    game_net_unlock_veh(game_at(NET_DAEMON));
    return woken;
}

// veh_pick_click (0x48cf50) and veh_pick_click_2 (0x48d010).
static int veh_pick_click(int veh) { return pick_click(veh, S_INJAIL, 0); }
static int veh_pick_click_2(int veh) { return pick_click(veh, S_INJAIL_2, 1); }

// veh_pick (0x48d0d0): the units of the stack `veh` is in, from its top down, as a list of pictures with each one's
// morale and design name, under the label's text (flags 0x800, and 0x40 when `small`); in the popups' style 6. Answers the
// unit chosen, or -1 for no unit.
static int veh_pick(int veh, char *label, int small) {
    uint8_t pop[STACK_POPUP] __attribute__((aligned(16)));
    uint8_t spr[0x40] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    unit_sprite_open(spr);
    game_popup_start(pop, game_pop_file, label, -1, 0, (small ? 0x40 : 0) | 0x800, 0);
    *(int32_t *)(pop + POP_SCALE) = 1;
    *(int32_t *)(pop + POP_SCALE + 4) = 2;
    *(int32_t *)(pop + POP_BOX_SCALE) = 1;
    *(int32_t *)(pop + POP_BOX_SCALE + 4) = 2;
    int count = 0;
    if (veh >= 0) {
        int v = veh;
        while (game_vehs[v].prev_in_stack >= 0) v = game_vehs[v].prev_in_stack;
        for (; v >= 0; v = game_vehs[v].next_in_stack) {
            game_str_buffer[0] = 0;
            game_say_morale_2(v, 0);
            strcat(game_str_buffer, text(S_SPACE));
            strcat(game_str_buffer, game_protos[game_vehs[v].proto].name);
            set_icon_unless_box(pop, spr);
            game_sprite_box_sprite(pop + POP_BOX, spr, (int)(intptr_t)game_str_buffer, v);
            count++;
        }
    }
    if (!count) {
        call(0x5e3820, spr);
        vtables(pop, 0x6695c8, 0x6695c0);
        call(0x404900, pop);
        call(0x406e60, pop + 0x3230);
        call(0x4064d0, pop);
        return -1;
    }
    *w32(pop, POP_DRAW) = game_va(UNIT_DRAW);
    *w32(pop, POP_BOX_DRAW) = game_va(UNIT_DRAW);
    *w32(pop, POP_CLICK) = game_va(PICK_CLICK);
    *w32(pop, POP_CLICK + 4) = game_va(PICK_CLICK_2);
    put_word(POP_STYLE, 6);
    int r = game_base_pop_exec_3(pop, 0, 0);
    put_word(POP_STYLE, 0);
    call(0x5e3820, spr);
    end_full(pop, 0, 1, 0);
    return r;
}

// ---- Hooks -------------------------------------------------------------------------------------------------------------

#define SEH_PROLOGUE 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00  // push ebp; mov ebp, esp; mov eax, fs:0

static const struct hook popups_hooks[] = {
    UI_HOOK(0x48c060, parse_it, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),     // push ebp; mov ebp, esp; mov eax, [ebp+12]
    UI_HOOK(0x48c0a0, popp, SEH_PROLOGUE),
    UI_HOOK_CALL(0x48c320, popt, 0x55, 0x8b, 0xec, 0x56, 0xe8, 0xb7, 0xc5, 0x0f, 0x00),  // push ebp; mov ebp, esp; push esi; call 0x5888e0
    UI_HOOK(0x48c360, popup_with_unit, SEH_PROLOGUE),
    UI_HOOK(0x48c650, popb, SEH_PROLOGUE),
    UI_HOOK(0x48ceb0, popup_unit_draw, 0x55, 0x8b, 0xec, 0xa1, 0x18, 0x6d, 0x69, 0x00),  // push ebp; mov ebp, esp; mov eax, [0x696d18]
    UI_HOOK(0x48cf00, popup_item_draw, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),        // push ebp; mov ebp, esp; push esi; mov esi, [ebp+8]
    UI_HOOK(0x48cf50, veh_pick_click, 0x55, 0x8b, 0xec, 0xa1, 0x60, 0xf6, 0x93, 0x00),   // push ebp; mov ebp, esp; mov eax, [0x93f660]
    UI_HOOK(0x48d010, veh_pick_click_2, 0x55, 0x8b, 0xec, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    UI_HOOK(0x48d0d0, veh_pick, SEH_PROLOGUE),
};

struct hook_module popups_module = {"popups", popups_hooks, UI_HOOK_COUNT(popups_hooks), NULL, NULL, -1};
