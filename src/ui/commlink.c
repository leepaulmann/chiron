// The front of the talks between the player and another faction: the Commlink call (communicate_with, from the Commlink
// panel's rows and menu and the main screen's number keys), the check that the line is open (comm_blocked, also from the
// panel's menu), the player's menu in the talks (diplomacy_menu, from communicate), the talks' end (diplomacy_ends, from
// communicate, the Council and new_base), and the list callback that draws a base's attack lines in the planet window while
// the player picks from the talks' base lists (battle_routine, installed by battle_plans and proposal_menu).
//
// One module, `commlink`, so CHIRON_SKIP=commlink gives them all back. No shadow checks (UI_HOOK): each opens popups,
// NetMsg notices or the comm window, so the check is the scene. In shadow mode quiet.c keeps its hooks on diplomacy_menu
// and diplomacy_ends in front of these (hooks_apply chains them): both run on its scrubbed stack, as the originals did, and
// the functions these call that quiet.c holds (the popups, the parse_says family, the popup's loader and its run, the
// NetMsg) are called at their game addresses, so they stay behind their holds.
//
// Checked by tests/scenes/commlink.scene (a Commlink call through the blocks: sunspots, a faction not met, an eradicated
// one, the psych tech the alien factions need; then a call that opens the talks and the player's menu, with its lines as
// the talks' state words change, a choice and the talks' end; battle_routine called by hand on the planet window) and
// multiwin.scene (a row's call).
//
// Left with the original, with the reason:
// - The small helpers at 0x50b8a0-0x50b9e0, 0x558fc0-0x5591a0, 0x559210 and 0x5a5880-0x5a5990 (a number appended to the
//   message buffer, a popp or NetMsg with fixed arguments, a faction's record or noun put into the parse variables, a
//   division rounded down to a multiple, and the like): each is a copy the compiler made for one source file, called only
//   from battle_fight_2, communicate and probe, which Chiron has rebuilt. Only the originals of those reach them, in
//   --original runs or inside a shadow check of their callers (where calls run unchecked), so a planted value in one could
//   never show.
// - 0x559230-0x5592c0, the static initialisers of communicate's file (two of its global objects built by 0x559290 and
//   their destructors registered with atexit): start-up code the C runtime runs once from its table, not a function of the
//   talks; left for the start-up lane.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; diplomacy_menu calls the
// Popup's loader directly where the original goes through a one-line wrapper (0x43ef70) with the same arguments.
// Differences from OpenSMACX/Thinker: neither has these bodies; diplomacy_menu, communicate_with and diplomacy_ends are
// OpenSMACX's names, the rest our own.
#include "ui.h"

#include <stdint.h>
#include <string.h>

#include "../engine/game.h"
#include "../engine/tech.h"
#include "../engine/win.h"

static char *text(uint32_t addr) { return (char *)game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }

typedef void(UI_THIS *method_fn)(void *);
static void call(uint32_t addr, void *o) { ((method_fn)(uintptr_t)game_va(addr))(o); }

enum {
    NET_GAME = 0x93f660,
    NETMSG = 0x805338,
    NETMSG_DELAY = 5000,
    DIPLO_WIN = 0x73acd8,       // the trade window
    TALK_STATE = 0x7492cc,      // 1 while a network talk is asked of a human
    TALK_FACTION = 0x73b790,    // the faction it is asked of
    NET_PEERS = 0x93e8ec,       // a network game's factions that have done their part this turn
    NET_FLAG_A = 0x93e944,
    TALK_MENU_C = 0x93fa94,     // the talks' state words that add lines to the player's menu
    TALK_MENU_D = 0x93f7dc,
    DIPLO_BUSY = 0x93fab4, DIPLO_BUSY_2 = 0x93fab8,
    PLAN_WIN = 0x834d70, PLAN_GRAPHIC = 0x856dc0,  // the planet window and its GraphicWin
    FACTION_COLORS = 0x68f9f0,
    TECH_PSYCH_A = 0x4e, TECH_PSYCH_B = 4,  // the techs a call between an alien and a human faction needs
    TREATY_ON_CALLED = (int32_t)0x88000008,
    VK_SHIFT = 0x10, VK_CONTROL = 0x11,
    // Labels.
    S_ERADICATED = 0x68e4a0, S_NOTMETYET = 0x68e4ac, S_ALREADYDONE = 0x68e4b8, S_DIPLOALREADY = 0x68e4c4,
    S_SUNSPOTSNO = 0x68e4d4, S_ALIENHATRED2 = 0x68e4e0, S_ALOPDIR_PCX = 0x68e4f0, S_WENEEDHUMANPSYCH = 0x68e4fc,
    S_TALENT_PCX = 0x68e510, S_WENEEDALIENPSYCH = 0x68e520, S_DIPLOCOMM = 0x68e534, S_OPEN_CHANNEL = 0x68e540,
    S_NOCHANNEL = 0x68e558, S_TREATY_ON = 0x68d444, S_DIPLO = 0x68ddd8, S_DIPLOMENU = 0x68dde0,
    // Network messages.
    MSG_TALK_DROPPED = 0x1505, MSG_TALK_ASKED = 0x1501, MSG_TREATY_ON = 0x2441, AWAIT_TREATY_ON = 0x441,
};

static int is_alien(int faction) { return (game_faction_defs[faction].rule_flags & RULE_FLAG_ALIEN) != 0; }
static int bit_in(uint8_t byte, int faction) { return (byte & (uint8_t)(1 << faction)) != 0; }
static void netmsg(uint32_t label, int delay, char *picture) { game_netmsg_pop(game_netmsg, text(label), delay, 0, picture); }

// A faction's leader's title and name into two parse variables, each with the leader's gender, as the originals do.
static void say_leader(int slot_title, int slot_name, int faction) {
    struct faction_def *d = &game_faction_defs[faction];
    *game_parse_plural = 0, *game_parse_gender = d->leader_female;
    game_parse_says(slot_title, d->leader_title, -1, -1);
    *game_parse_plural = 0, *game_parse_gender = d->leader_female;
    game_parse_says(slot_name, d->leader_name, -1, -1);
}

static int key_down(int vk) {
    short r = (*(short(__attribute__((stdcall)) **)(int))game_at(0x669330))(vk);  // GetAsyncKeyState, through the import
    return (uint8_t)((uint16_t)r >> 8) != 0;
}

static void diplowin_open(int faction, int other) { ((void (*)(int, int))(uintptr_t)game_va(0x444d90))(faction, other); }
static void treaty_on_at(int faction, int other, int32_t status) {
    ((void (*)(int, int, int32_t))(uintptr_t)game_va(0x55b870))(faction, other, status);
}

// ---- comm_blocked ---------------------------------------------------------------------------------------------------

// comm_blocked (0x5589e0): whether `faction` cannot call `other` now; when it cannot, says why (a NetMsg, or the question
// whether to drop a network talk already asked of someone). `other` with bit 0x10 is a faction never reached: the notice
// says it was eradicated, or (still in the game) not met yet. Ctrl or Shift held in the debug mode opens the trade window
// at once (0). In a network game a faction that has done its part of the turn cannot call. While a network talk is asked
// of a human the player is asked whether to drop it (DIPLOALREADY): kept (0), or dropped by a choice above 1, the call is
// refused; choice 1 drops it and goes on. Then in a network game the call waits while the turn is controlled elsewhere.
// The talks' rival word (0x93f7cc) is set to `other` as given.
static int comm_blocked(int faction, int other) {
    *game_diplo_second = other;
    if (other & 0x10) {
        other &= ~0x10;
        struct faction_def *d = &game_faction_defs[other];
        *game_parse_plural = 0, *game_parse_gender = d->leader_female;
        game_parse_says(0, d->leader_title, -1, -1);
        *game_parse_plural = 0, *game_parse_gender = d->leader_female;
        game_parse_says(1, d->leader_name, -1, -1);
        *game_parse_gender = d->noun_gender, *game_parse_plural = d->noun_plural;
        game_parse_says(2, d->noun, -1, -1);
        netmsg(bit_in(*game_factions_alive, other) ? S_NOTMETYET : S_ERADICATED, NETMSG_DELAY, NULL);
        return 1;
    }
    if ((key_down(VK_CONTROL) || key_down(VK_SHIFT)) && (*game_state & GAME_STATE_DEBUG)) {
        diplowin_open(faction, other);
        return 0;
    }
    if (word(NET_GAME) && !(*game_more_rules & 0x10) && (word(NET_PEERS) & (1 << *game_current_faction))) {
        netmsg(S_ALREADYDONE, NETMSG_DELAY, NULL);
        return 1;
    }
    if (word(TALK_STATE)) {
        say_leader(0, 1, word(TALK_FACTION));
        int r = game_x_pop(text(S_DIPLOALREADY), 0);
        if (!r) return 1;
        game_message_data(MSG_TALK_DROPPED, word(TALK_FACTION), 0, 0, 0, 0);
        graphic_win_close(game_at(DIPLO_WIN));
        if (r > 1) return 1;
    }
    if (word(NET_GAME) && (*game_control_turn || word(NET_FLAG_A))) return 1;
    return 0;
}

// ---- communicate_with -----------------------------------------------------------------------------------------------

// communicate_with (0x558c60): the player calls `other` on the Commlink. Not oneself, nor a faction out of the game. During
// sunspots the line is down (SUNSPOTSNO). Two alien factions will not talk (ALIENHATRED2, the caller's leader in variables 1
// and 3); an alien faction and a human one need one of two techs (the Progenitor psych, or a human faction's), else a
// notice from the side that lacks it. Then comm_blocked. In a network game a call to a human player is asked of them
// (DIPLOCOMM, and the talk's state set), and a call another player's channel refuses says so (NOCHANNEL). In an e-mail game
// a human is shown the trade window. Otherwise the talks (communicate), and the pair marked as having talked (treaty_on;
// in a network game sent to the others and awaited).
static void communicate_with(int other) {
    int me = *game_current_faction;
    if (me == other || !bit_in(*game_factions_alive, other)) return;
    if (*game_sunspot_duration > 0) {
        netmsg(S_SUNSPOTSNO, NETMSG_DELAY, NULL);
        return;
    }
    struct faction_def *mine = &game_faction_defs[me];
    if (is_alien(me) && is_alien(other)) {
        *game_parse_plural = 0, *game_parse_gender = mine->leader_female;
        game_parse_says(1, mine->leader_title, -1, -1);
        *game_parse_plural = 0, *game_parse_gender = mine->leader_female;
        game_parse_says(3, mine->leader_name, -1, -1);
        game_x_pops_11(text(S_ALIENHATRED2), 0x100000, game_faction_portraits[other], game_pop_wait);
        return;
    }
    if (is_alien(me) && !has_tech(TECH_PSYCH_A, other) && !has_tech(TECH_PSYCH_B, me)) {
        netmsg(S_WENEEDHUMANPSYCH, -NETMSG_DELAY, text(S_ALOPDIR_PCX));
        return;
    }
    if (is_alien(other) && !has_tech(TECH_PSYCH_A, me) && !has_tech(TECH_PSYCH_B, other)) {
        netmsg(S_WENEEDALIENPSYCH, -NETMSG_DELAY, text(S_TALENT_PCX));
        return;
    }
    if (comm_blocked(me, other)) return;
    if (word(NET_GAME)) {
        if (bit_in(*game_human_factions, other)) {
            put_word(TALK_STATE, 1);
            put_word(TALK_FACTION, other);
            game_message_data(MSG_TALK_ASKED, other, me, other, 0, 0);
            say_leader(0, 1, other);
            game_parse_num(0, other);
            netmsg(S_DIPLOCOMM, NETMSG_DELAY, NULL);
            return;
        }
        game_log_say(text(S_OPEN_CHANNEL), me, other, 0);
        if (game_net_talk(game_net_daemon, me, other)) {
            say_leader(0, 1, other);
            netmsg(S_NOCHANNEL, NETMSG_DELAY, NULL);
            return;
        }
    }
    if (*game_pbem && bit_in(*game_human_factions, other)) {
        diplowin_open(me, other);
        return;
    }
    game_communicate(me, other, 1);
    if (word(NET_GAME)) {
        game_log_say(text(S_TREATY_ON), me, other, TREATY_ON_CALLED);
        game_message_data(MSG_TREATY_ON, 0, me, other, TREATY_ON_CALLED, 0);
        game_net_daemon_await_diplo(game_net_daemon, AWAIT_TREATY_ON);
    } else {
        treaty_on_at(me, other, TREATY_ON_CALLED);
    }
}

// ---- diplomacy_menu -------------------------------------------------------------------------------------------------

enum { STACK_POPUP = 0x5400 };
enum { POP_ICON = 0x2144, POP_DIALOGS = 0x21d0, POP_BOX = 0x2240, POP_BOX_EMPTY = 0x2274 };

static inline uint32_t *w32(uint8_t *o, uint32_t off) { return (uint32_t *)(o + off); }

// The Popup's destructor as diplomacy_menu inlines it (the same sequence as popups.c's end_full with the lists inline and
// both buttons inline): the vtable pointers stored before each member's close, the members in the destructor's order.
static void vtables(uint8_t *o, uint32_t win, uint32_t buf) {
    *w32(o, 0) = game_va(win);
    *w32(o, 0x444) = game_va(buf);
}
static void button_end(uint8_t *m) {
    vtables(m, 0x669754, 0x66974c);
    call(0x607da0, m);
    call(0x607040, m);
}
static void list_end(uint8_t *m) {
    call(0x4066c0, m);
    *w32(m, 0) = game_va(0x6693ac);
    *(uint32_t *)game_at(0x9b3374) = *w32(m, 4);
}
static void pop_end(uint8_t *pop) {
    vtables(pop, 0x6695c8, 0x6695c0);
    call(0x404900, pop);
    vtables(pop + 0x3230, 0x669d58, 0x669d50);
    call(0x605370, pop + 0x3230);
    button_end(pop + 0x4828);
    button_end(pop + 0x3cdc);
    call(0x5d4dd0, pop + 0x3230);
    vtables(pop, 0x6698d4, 0x6698cc);
    call(0x600f00, pop);
    call(0x5fa870, pop + 0x3098);
    call(0x406910, pop + 0x2358);
    call(0x608e10, pop + 0x2d70);
    call(0x5d4dd0, pop + 0x2358);
    list_end(pop + 0x21a8);
    list_end(pop + 0x2178);
    call(0x5e3820, pop + 0x2118);
    button_end(pop + 0x15a8);
    button_end(pop + 0xa5c);
    call(0x5d45b0, pop + 0xa28);
    call(0x5d4dd0, pop);
}
// The short ending when the menu's text is missing: the Popup's close, its scroll bar's destructor and the BasePop's.
static void pop_end_short(uint8_t *pop) {
    vtables(pop, 0x6695c8, 0x6695c0);
    call(0x404900, pop);
    call(0x406e60, pop + 0x3230);
    call(0x4064d0, pop);
}

// The next line of the menu's text, filled in, into the message buffer.
static void next_line(void) {
    game_text_get();
    game_str_buffer[0] = 0;
    game_parse_string(*game_text_line, game_str_buffer);
}

// diplomacy_menu (0x54c560): the player's menu in the talks with `other` (`faction` the player): the DIPLO popup with the
// other leader's portrait, its lines read from DIPLOMENU and each listed (with a choice number) only when it applies: 0
// always; 1 while the talks' first menu word is set; 2 with the second word clear, or (the next line, also choice 2) set;
// 5 and 6 outside a network game while the talks' counts at 0x93fa94 and 0x93f7dc are above 0; 7 when the player may call
// the Council (can_call_council, told nothing) and neither side is alien; 3 when the other has a pact with the player
// (its treaty bit 1); 4 when the player has a treaty, truce or pact with it. Variables: 0 the player's leader's name, 1
// the pact's word for the pair; the window's caption drawn first. Answers the choice, or 0 without the menu's text.
static int diplomacy_menu(int faction, int other) {
    uint8_t pop[STACK_POPUP] __attribute__((aligned(16)));
    game_popup_ctor(pop);
    *game_diplo_second = other;
    struct faction_def *d = &game_faction_defs[faction];
    *game_parse_plural = 0, *game_parse_gender = d->leader_female;
    game_parse_says(0, d->leader_name, -1, -1);
    game_parse_says(1, game_get_pact_hood(faction, other), -1, -1);
    game_diplomacy_caption(faction, other);
    game_popup_start(pop, game_pop_file, text(S_DIPLO), -1, 0, 0x100000, 0);
    void *portrait = game_faction_portraits[other];
    *w32(pop, POP_ICON) = *w32(pop, POP_BOX_EMPTY) ? 0 : (uint32_t)(uintptr_t)portrait;
    game_sprite_box_sprite(pop + POP_BOX, portrait, 0, 0);
    if (game_x_text_open(*game_script_file, text(S_DIPLOMENU))) {
        pop_end_short(pop);
        return 0;
    }
    void *items = pop + POP_DIALOGS;
    next_line();
    game_dialogs_item(items, game_str_buffer, 0);
    next_line();
    if (*game_diplo_menu_a) game_dialogs_item(items, game_str_buffer, 1);
    next_line();
    if (!*game_diplo_menu_b) game_dialogs_item(items, game_str_buffer, 2);
    next_line();
    if (*game_diplo_menu_b) game_dialogs_item(items, game_str_buffer, 2);
    next_line();
    if (!word(NET_GAME) && word(TALK_MENU_C) > 0) game_dialogs_item(items, game_str_buffer, 5);
    next_line();
    if (!word(NET_GAME) && word(TALK_MENU_D) > 0) game_dialogs_item(items, game_str_buffer, 6);
    next_line();
    if (((int (*)(int, int))(uintptr_t)game_va(0x52c670))(faction, 0) && !is_alien(faction) && !is_alien(other))
        game_dialogs_item(items, game_str_buffer, 7);
    next_line();
    if (game_factions[other].diplo_status[faction] & 1) game_dialogs_item(items, game_str_buffer, 3);
    next_line();
    if (game_factions[faction].diplo_status[other] & 7) game_dialogs_item(items, game_str_buffer, 4);
    game_text_close();
    int r = game_base_pop_exec_3(pop, 0, (int)(uintptr_t)game_pop_wait);
    pop_end(pop);
    return r;
}

// ---- diplomacy_ends -------------------------------------------------------------------------------------------------

// diplomacy_ends (0x53e470): the talks between `faction` and `other` are over: the talks' busy words and the caption's
// state cleared, the comm window taken down (DiploPop's stop), the end sent to a network game's others (0x593450 and the
// daemon's 0x530600, which do nothing outside one), and the encounter's square forgotten.
static void diplomacy_ends(int faction, int other) {
    put_word(DIPLO_BUSY, 0);
    put_word(DIPLO_BUSY_2, 0);
    *game_diplo_caption_off = 0;
    *game_diplo_caption_mode = 0;
    call(0x43f5c0, game_diplo_pop);
    ((void (*)(int, int))(uintptr_t)game_va(0x593450))(faction, other);
    call(0x530600, game_net_daemon);
    *game_encounter_y = -1;
    *game_encounter_x = -1;
}

// ---- battle_routine -------------------------------------------------------------------------------------------------

// battle_routine (0x54b140): the list callback of the talks' base lists: the planet window's lines redrawn to base `b`,
// one from each side's base it would be attacked from, in the two factions' colours.
static void battle_routine(int b) {
    int fa = *game_diplo_plans_faction, from_a = game_attack_from(b, fa);
    int from_b = game_attack_from(b, *game_diplo_plans_other);
    int32_t *colors = game_at(FACTION_COLORS);
    game_plan_win_clear_lines(game_at(PLAN_WIN));
    game_plan_win_add_line_2(game_at(PLAN_WIN), from_a, b, colors[*game_diplo_plans_faction]);
    game_plan_win_add_line_2(game_at(PLAN_WIN), from_b, b, colors[*game_diplo_plans_other]);
    game_plan_win_on_redraw(game_at(PLAN_GRAPHIC));
}

static const struct hook commlink_hooks[] = {
    // push ebp; mov ebp, esp; push ebx; mov ebx, [ebp+12]
    UI_HOOK(0x5589e0, comm_blocked, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x0c),
    // push ebp; mov ebp, esp; push ebx; mov ebx, [0x939284]
    UI_HOOK(0x558c60, communicate_with, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x1d, 0x84, 0x92, 0x93, 0x00),
    UI_HOOK(0x54c560, diplomacy_menu, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // push ebp; mov ebp, esp; mov eax, fs:0
    // push ebp; mov ebp, esp; xor eax, eax; mov ecx, 0x733990
    UI_HOOK(0x53e470, diplomacy_ends, 0x55, 0x8b, 0xec, 0x33, 0xc0, 0xb9, 0x90, 0x39, 0x73, 0x00),
    // push ebp; mov ebp, esp; mov eax, [0x93f7bc]
    UI_HOOK(0x54b140, battle_routine, 0x55, 0x8b, 0xec, 0xa1, 0xbc, 0xf7, 0x93, 0x00),
};

struct hook_module commlink_module = {"commlink", commlink_hooks, UI_HOOK_COUNT(commlink_hooks), NULL, NULL, -1};
