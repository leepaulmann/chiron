// Small helpers of the diplomacy between factions, which sit among the AI's
// diplomacy (faction.c) and the talks (diplomacy.c) in the game: whether
// the end of the game is near (climactic_battle), whether two factions'
// lands join up (contiguous), the contact preference of network and email
// games (auto_contact), a truce pledged (pledge_truce), the diplomacy
// window's caption (diplomacy_caption), the debug popup on a square
// (danger), the popups' wait callbacks (pop_wait, pop_wait_state) and the
// network's byte checksum. Reimplemented from terranx.exe 2.0's
// disassembly; names follow OpenSMACX (Brendan Casey, GPL-3.0-or-later) and
// Thinker (MIT), where the original is followed where they differ.
//
// Left with the original, in the same part of the game: the network
// wrappers of the treaty calls (net_treaty_on and the rest, a jump to the
// local call outside a network game), diplomacy_ends (it takes down parts of
// the diplomacy window, freeing from the game's heap, so it can be checked
// neither in a check nor on a copy), and the file and C runtime helpers
// (my_srand, mfile_size, profile_string_get).
#include "relations.h"

#include <string.h>

#include "diplomacy.h"
#include "faction.h"
#include "game.h"
#include "path.h"
#include "quiet.h"
#include "shadow.h"
#include "tech.h"
#include "win.h"

enum {
    FAC_PSI_GATE = 33, FAC_VOICE_OF_PLANET = 101,
    PATH_TERRITORY_LAND = 0x201, PATH_TERRITORY_SEA = 0xe01,  // the flags contiguous() searches with
    TREATY_ON_TRUCE = 0x204,  // the bits a pledge sets (a truce, and 0x200)
    MESSAGE_TREATY_ON = 0x2441,
    STATE_NET_MENU = 0x800,  // game_state: pop_wait_state() does not wait
    LABEL_SURRENDERED = 0x1e8,  // the caption's mood word for a faction that surrendered, or one feared in a pact
};
#define TREATY_SURRENDERED_ 0x2000000u

static inline char *text(uint32_t addr) { return (char *)game_at(addr); }
static inline struct map_tile *tile(int x, int y) { return &(*game_map)[(x >> 1) + y * *game_map_half_width]; }
static inline int human(int faction) { return *game_human_factions >> faction & 1; }

// ---- The end of the game -------------------------------------------------------------------------------------------

int climactic_battle(void) {
    for (int i = 1; i < FACTION_COUNT; i++)
        if (human(i) && game_factions[i].corner_market_turn > *game_turn) return 1;
    if (aah_ooga(0, -1)) return 1;
    if (game_secret_projects[SP_VOICE_OF_PLANET] != -1)
        for (int i = 1; i < FACTION_COUNT; i++)
            if (human(i) && (has_tech(game_facilities[FAC_PSI_GATE].preq_tech, i) ||
                             has_tech(game_facilities[FAC_VOICE_OF_PLANET].preq_tech, i)))
                return 1;
    return 0;
}

// ---- Lands that join up --------------------------------------------------------------------------------------------

// With a region given, both factions must have a base there. All squares'
// marks are cleared, and then each base of `faction` (in the region, on an
// unmarked square) marks the faction's territory joined to it
// (path_territory()); each base of `other` in the same region on an
// unmarked square marks its own, and a path through the territories
// (path_find() with PATH_TERRITORY) from the one base to the other settles
// it. Since the marks stay, a base of either faction inside territory
// already marked is passed over: the original's shortcut, kept.
int contiguous(int faction, int other, int region, int by_sea) {
    if (region && (!game_factions[faction].region_total_bases[region] || !game_factions[other].region_total_bases[region]))
        return 0;
    for (int i = 0; i < *game_map_area; i++) (*game_map)[i].unk_6 = 0;
    for (int i = 0; i < *game_base_count; i++) {
        const struct base *A = &game_bases[i];
        if (A->faction != faction) continue;
        const struct map_tile *t = tile(A->x, A->y);
        int r = t->region;
        if ((region && r != region) || t->unk_6) continue;
        path_territory(game_path, A->x, A->y, r, faction);
        for (int j = 0; j < *game_base_count; j++) {
            const struct base *B = &game_bases[j];
            if (B->faction != other) continue;
            const struct map_tile *u = tile(B->x, B->y);
            if (u->region != r || u->unk_6) continue;
            path_territory(game_path, B->x, B->y, r, other);
            // Through the game's address, as the original calls it: in shadow mode a check of a caller that moves units
            // (ai.c) counts the path searches and hands each the word the original's found (path_stale_record).
            if (game_path_find(game_path, A->x, A->y, B->x, B->y, faction, other,
                               by_sea ? PATH_TERRITORY_SEA : PATH_TERRITORY_LAND, -1) >= 0)
                return 1;
        }
    }
    return 0;
}

// ---- Contact, truces and the caption -------------------------------------------------------------------------------

int auto_contact(void) {
    if (*game_net_multiplayer && *(int32_t *)game_at(0x949838)) return 1;
    if (*game_pbem && *(int32_t *)game_at(0x94983c)) return 1;
    return 0;
}

static void say_title(int slot, int f) {
    struct faction_def *d = &game_faction_defs[f];
    *game_parse_gender = d->leader_female, *game_parse_plural = 0;
    game_parse_says(slot, d->leader_title, -1, -1);
}
static void say_name(int slot, int f) {
    struct faction_def *d = &game_faction_defs[f];
    *game_parse_gender = d->leader_female, *game_parse_plural = 0;
    game_parse_says(slot, d->leader_name, -1, -1);
}
static void say_noun(int slot, int f) {
    struct faction_def *d = &game_faction_defs[f];
    *game_parse_gender = d->noun_gender, *game_parse_plural = d->noun_plural;
    game_parse_says(slot, d->noun, -1, -1);
}

// In a network game the truce is sent to the other players (and made when
// it comes back) instead of being made here. The pledge counts towards
// both factions' reputations, and `faction` last spoke to `other` now.
void pledge_truce(int faction, int other, int show) {
    *game_diplo_second = other;
    if (*game_net_multiplayer) {
        game_log_say(text(0x68d444), other, faction, TREATY_ON_TRUCE);
        game_message_data(MESSAGE_TREATY_ON, 0, other, faction, TREATY_ON_TRUCE, 0);
    } else {
        treaty_on(other, faction, TREATY_ON_TRUCE);
    }
    game_factions[faction].diplo_spoke[other] = *game_turn;
    game_diplomacy_check(faction, other, 0);  // (through the pointer, for the unit test)
    game_factions[faction].diplo_reputation++;
    game_factions[other].diplo_reputation++;
    if (!show) return;
    diplomacy_caption(faction, other);
    say_title(0, faction), say_name(1, faction), say_noun(2, faction);
    say_title(3, other), say_name(4, other), say_noun(5, other);
    game_x_pops_11(text(0x68d618), 0x100000, game_faction_portraits[other], game_pop_wait);
}

// The mood word's index (into the table of mood labels at 0x94c9e4) for the
// talks' friction; a vendetta raises the friction to at least 15 first.
int caption_mood(int vendetta) {
    int friction = *game_diplo_friction;
    if (vendetta && friction < 15) {
        *game_diplo_friction = 15;
        return 5;
    }
    if (friction <= 0) return 0;
    if (friction <= 2) return 1;
    if (friction <= 4) return 2;
    if (friction <= 8) return 3;
    if (friction <= 12) return 4;
    if (friction <= 15) return 5;
    if (friction <= 17) return 6;
    return 7 + (friction > 19);
}

// The other faction's noun and a word of its mood, into the talks' text
// slot 7, and the window's caption drawn again if it is open. A faction
// that surrendered to `faction` in a pact, or (calm, with the talks' fear
// set, and in no pact with it) one that fears it, gets a word of its own
// instead of its mood's.
void diplomacy_caption(int faction, int other) {
    char buf[256];
    uint32_t status = game_factions[faction].diplo_status[other];
    int mood = caption_mood(status & TREATY_VENDETTA);
    struct faction_def *d = &game_faction_defs[other];
    buf[0] = 0;
    *game_parse_gender = d->noun_gender, *game_parse_plural = d->noun_plural;
    strcat(buf, d->noun);
    strcat(buf, text(0x68d594));
    uint32_t back = game_factions[other].diplo_status[faction];
    if ((!mood && *game_diplo_fear && !(status & TREATY_PACT)) ||
        ((back & TREATY_PACT) && (back & TREATY_SURRENDERED_))) {
        strcat(buf, game_label(LABEL_SURRENDERED));
    } else {
        char **moods = (char **)game_at(0x94c9e4);
        game_phrase_noun(buf, game_strings_get(game_strings, moods[mood]), other);
    }
    game_parse_says(7, buf, -1, -1);
    struct game_win *win = game_diplo_pop;
    if (win_is_visible(win)) {
        game_diplo_win_caption(win);
        graphic_win_soft_update_3(win, (const int32_t *)game_at(0x735a84));
    }
}

void danger(char *a, char *b, int n1, int n2, int n3) {
    game_parse_says(0, a, -1, -1);
    game_parse_says(1, b, -1, -1);
    game_parse_num(0, n1);
    game_parse_num(1, n2);
    game_parse_num(2, n3);
    game_log_say5(a, b, n1, n2, n3);
    game_popp(*game_script_file, text(0x68d428), 0, text(0x68d418), 0);
}

// ---- The popups' wait callbacks ------------------------------------------------------------------------------------

static int net_wait(void) {
    *(int32_t *)game_at(0x93fac4) = 1;
    game_wait_loop();
    *(int32_t *)game_at(0x93fac4) = 0;
    return 1;
}
int pop_wait(void) {
    if (!*game_net_multiplayer) return 1;
    if (*game_control_turn_a) return 0;
    return net_wait();
}
int pop_wait_state(void) {
    if (!*game_net_multiplayer) return 1;
    if (*game_control_turn_a) return 0;
    if (*game_state & STATE_NET_MENU) return 0;
    return net_wait();
}

// The original's xor loop leaves the sum in both low bytes of eax, over the
// count's upper half; callers keep the low byte.
int checksum(const uint8_t *p, int n, int seed) {
    if (!n) return seed & 0xff;
    uint8_t sum = (uint8_t)seed;
    for (uint32_t i = 0; i < (uint32_t)n; i++) sum ^= p[i];
    return (int)(((uint32_t)n & 0xffff0000u) | (uint32_t)sum << 8 | sum);
}

// ---- Shadow mode ---------------------------------------------------------------------------------------------------
//
// climactic_battle(), auto_contact() and checksum() only read. contiguous()
// marks squares and uses the path finder: it is checked on the game's state,
// the map and the path tables. danger() writes the message's text slots and
// shows a popup, which a check holds and compares. pledge_truce() and
// diplomacy_caption() belong to the player's talks: a call while the
// diplomacy window is open (which the caption draws into) runs the
// original unchecked, as does a pledge that shows its message; the sweep
// checks both on copies of the game with the window closed. The popups'
// callbacks are checked outside network games (in one they pump messages).

extern struct hook_module relations_module;
#define REL (&relations_module)

SHADOW_FN(REL, int, climactic_battle, (void), (), "%s", "")
SHADOW_FN(REL, int, auto_contact, (void), (), "%s", "")
SHADOW_FN(NULL, int, checksum, (const uint8_t *p, int n, int seed), (p, n, seed), "%p, %d, %d", (const void *)p, n, seed)

SHADOW_WRITER(REL, int, contiguous, (int a, int b, int c, int d), (a, b, c, d), writes_paths(&w_, game_path),
              "%d, %d, %d, %d", a, b, c, d)
SHADOW_WRITER(REL, void, danger, (char *a, char *b, int c, int d, int e), (a, b, c, d, e), hooks_writes_game(&w_),
              "%.20s, %.20s, %d, %d, %d", a ? a : "", b ? b : "", c, d, e)

static int diplo_open(void) { return win_is_visible(game_diplo_pop); }

// The originals' callees in the talks read stack slots they never set
// (quiet.c's SCRUBBED): the sweep's checks run both on a cleared stack.
int relations_call_scrub(void *fn, int a, int b, int c);
__asm__(".text\n"
        "relations_call_scrub:\n"
        "    pushl %ebp\n"
        "    movl %esp, %ebp\n"
        "    pushl %edi\n"
        "    pushl %ecx\n"
        "    pushl %eax\n"
        "    leal -0x400(%esp), %edi\n"
        "    movl $0x100, %ecx\n"
        "    xorl %eax, %eax\n"
        "    cld\n"
        "    rep stosl\n"
        "    popl %eax\n"
        "    popl %ecx\n"
        "    popl %edi\n"
        "    pushl 20(%ebp)\n"
        "    pushl 16(%ebp)\n"
        "    pushl 12(%ebp)\n"
        "    call *8(%ebp)\n"
        "    movl %ebp, %esp\n"
        "    popl %ebp\n"
        "    ret\n");

#define TALK_SCRUB_CHECK(name, call_args, fmt, ...)                                         \
    static void check_##name call_args {                                                    \
        struct hook_writes w_ = {0};                                                        \
        writes_paths(&w_, game_path);                                                       \
        hooks_writes_begin(&w_);                                                            \
        quiet_talk_next = quiet_menu_next = 0;                                              \
        hooks_nested++;                                                                     \
        relations_call_scrub((void *)orig_##name, SCRUB_ARGS);                              \
        hooks_nested--;                                                                     \
        hooks_writes_middle(&w_);                                                           \
        quiet_talk_next = quiet_menu_next = 0;                                              \
        relations_call_scrub((void *)name, SCRUB_ARGS);                                     \
        const char *diff_ = hooks_writes_end(&w_, 0, 0);                                    \
        if (diff_) hooks_mismatch(&stats_##name, "(" fmt ") %s", __VA_ARGS__, diff_);       \
        hooks_ui_release();                                                                 \
    }

SHADOW_DECLARE(void, pledge_truce, (int faction, int other, int show))
#define SCRUB_ARGS faction, other, show
TALK_SCRUB_CHECK(pledge_truce, (int faction, int other, int show), "%d, %d, %d", faction, other, show)
#undef SCRUB_ARGS
static void shadow_pledge_truce(int faction, int other, int show) {
    if (hooks_nested) {
        orig_pledge_truce(faction, other, show);
        return;
    }
    if (shadow_bypass()) {
        pledge_truce(faction, other, show);
        return;
    }
    stats_pledge_truce.calls++;
    shadow_tick(REL);
    if (show || diplo_open()) orig_pledge_truce(faction, other, show);
    else check_pledge_truce(faction, other, show);
}

SHADOW_DECLARE(void, diplomacy_caption, (int faction, int other))
#define SCRUB_ARGS faction, other, 0
TALK_SCRUB_CHECK(diplomacy_caption, (int faction, int other), "%d, %d", faction, other)
#undef SCRUB_ARGS
static void shadow_diplomacy_caption(int faction, int other) {
    if (hooks_nested) {
        orig_diplomacy_caption(faction, other);
        return;
    }
    if (shadow_bypass()) {
        diplomacy_caption(faction, other);
        return;
    }
    stats_diplomacy_caption.calls++;
    shadow_tick(REL);
    if (diplo_open()) orig_diplomacy_caption(faction, other);
    else check_diplomacy_caption(faction, other);
}

#define POP_WAIT_SHADOW(name)                                         \
    SHADOW_DECLARE(int, name, (void))                                 \
    SHADOW_CHECK(int, name, (void), (), "%s", "")                     \
    static int shadow_##name(void) {                                  \
        if (hooks_nested || *game_net_multiplayer) return orig_##name(); \
        if (shadow_bypass()) return name();                           \
        stats_##name.calls++;                                         \
        return check_##name();                                        \
    }
POP_WAIT_SHADOW(pop_wait)
POP_WAIT_SHADOW(pop_wait_state)

// ---- Sweep ---------------------------------------------------------------------------------------------------------

static uint32_t mix(uint32_t a) {
    a ^= a >> 16, a *= 0x7feb352du;
    a ^= a >> 15, a *= 0x846ca68bu;
    return a ^ (a >> 16);
}
static uint32_t seed;
static int rnd(int n) {
    seed = mix(seed + 0x9e3779b9u);
    return (int)(seed % (uint32_t)n);
}
static int alive(int f) { return f > 0 && f < FACTION_COUNT && (*game_factions_alive >> f & 1); }

// climactic_battle() with each faction made the only human, with its
// cornering of the market ahead or behind, and the Voice of Planet built or
// not (and the human with or without the techs that then count).
static void sweep_climactic(void) {
    uint8_t humans = *game_human_factions;
    int32_t voice = game_secret_projects[SP_VOICE_OF_PLANET];
    for (int f = 0; f < FACTION_COUNT; f++) {
        int32_t corner = game_factions[f].corner_market_turn;
        *game_human_factions = (uint8_t)(f ? 1 << f : humans);
        for (int k = 0; k < 4; k++) {
            game_factions[f].corner_market_turn = k & 1 ? *game_turn + 1 - rnd(2) : corner;
            game_secret_projects[SP_VOICE_OF_PLANET] = k & 2 ? (voice >= 0 ? voice : 0) : -1;
            check_climactic_battle();
        }
        game_factions[f].corner_market_turn = corner;
    }
    *game_human_factions = humans, game_secret_projects[SP_VOICE_OF_PLANET] = voice;
}

// auto_contact() over the network and email flags and both preferences.
static void sweep_auto_contact(void) {
    int32_t *net_pref = (int32_t *)game_at(0x949838), *pbem_pref = (int32_t *)game_at(0x94983c);
    int32_t net = *game_net_multiplayer, pbem = *game_pbem, np = *net_pref, pp = *pbem_pref;
    for (int k = 0; k < 16; k++) {
        *game_net_multiplayer = k & 1, *game_pbem = k >> 1 & 1, *net_pref = k >> 2 & 1, *pbem_pref = k >> 3 & 1;
        check_auto_contact();
    }
    *game_net_multiplayer = net, *game_pbem = pbem, *net_pref = np, *pbem_pref = pp;
}

// checksum() over pieces of the bases and factions, of every length up to 64.
static void sweep_checksum(void) {
    const uint8_t *p = (const uint8_t *)game_factions;
    for (int n = 0; n <= 64; n++) check_checksum(p + rnd(0x2000), n, rnd(0x10000) - 0x8000);
    check_checksum((const uint8_t *)game_bases, 0x10000 + rnd(64), rnd(256));
}

// contiguous() for pairs of factions alive, over any region and over the
// region of a base of the first, by land and by sea.
static void sweep_contiguous(void) {
    if (!*game_map || *game_base_count <= 0) return;
    for (int k = 0; k < 12; k++) {
        int a = 1 + rnd(FACTION_COUNT - 1), b = 1 + rnd(FACTION_COUNT - 1);
        if (!alive(a) || !alive(b) || a == b) continue;
        const struct base *B = &game_bases[rnd(*game_base_count)];
        int region = k & 2 ? tile(B->x, B->y)->region : 0;
        check_contiguous(a, b, region, k & 1);
    }
}

// danger() with the add-site message's texts and a few numbers.
static void sweep_danger(void) {
    check_danger(text(0x68a5d0), text(0x939ff0), rnd(80), rnd(80), rnd(8) - 1);
}

// The truces and captions between pairs of factions, with the talks'
// friction (every band of it, for the caption) and fear made up and the factions' standing one way or the
// other, with and without the message.
static void sweep_talks(void) {
    if (!*game_map || diplo_open()) return;
    int32_t friction = *game_diplo_friction, fear = *game_diplo_fear;
    for (int k = 0; k < 6; k++) {
        int a = 1 + rnd(FACTION_COUNT - 1), b = 1 + rnd(FACTION_COUNT - 1);
        if (!alive(a) || !alive(b) || a == b) continue;
        uint32_t ab = game_factions[a].diplo_status[b], ba = game_factions[b].diplo_status[a];
        static const uint32_t kinds[] = {0, TREATY_PACT, TREATY_VENDETTA, TREATY_PACT | TREATY_SURRENDERED_, TREATY_TREATY};
        game_factions[a].diplo_status[b] = (ab & ~(TREATY_PACT | TREATY_VENDETTA | TREATY_SURRENDERED_)) | kinds[rnd(5)];
        game_factions[b].diplo_status[a] = (ba & ~(TREATY_PACT | TREATY_VENDETTA | TREATY_SURRENDERED_)) | kinds[rnd(5)];
        // The caption at every friction from below the first band to above the last, with and without fear.
        for (int f = -1; f <= 21; f++) {
            *game_diplo_friction = f, *game_diplo_fear = f & 1;
            check_diplomacy_caption(a, b);
        }
        *game_diplo_friction = rnd(24) - 2, *game_diplo_fear = rnd(2);
        check_pledge_truce(a, b, k & 1);
        game_factions[a].diplo_status[b] = ab, game_factions[b].diplo_status[a] = ba;
    }
    *game_diplo_friction = friction, *game_diplo_fear = fear;
}

// pop_wait() and pop_wait_state() outside a network game, with the
// quitting flag and the state bit set or not.
static void sweep_pop_wait(void) {
    int32_t quit = *game_control_turn_a;
    uint32_t state = *game_state;
    for (int k = 0; k < 4; k++) {
        *game_control_turn_a = k & 1;
        *game_state = k & 2 ? state | STATE_NET_MENU : state & ~(uint32_t)STATE_NET_MENU;
        check_pop_wait();
        check_pop_wait_state();
    }
    *game_control_turn_a = quit, *game_state = state;
}

static void relations_sweep(void) {
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    seed = mix((uint32_t)*game_turn * 0x51ed27u);
    sweep_climactic();
    sweep_auto_contact();
    sweep_checksum();
    sweep_contiguous();
    sweep_danger();
    sweep_talks();
    sweep_pop_wait();
    hooks_sweeping = sweeping;
}

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook relations_hooks[] = {
    HOOK(0x539e40, climactic_battle, 0x8b, 0x15, 0xe8, 0x64, 0x9a, 0x00),  // mov edx, [human_factions]
    HOOK(0x53a780, contiguous, PUSH_EBP_MOV_EBP_ESP, 0x83, 0xec, 0x0c),  // sub esp, 12
    HOOK(0x539160, auto_contact, 0xa1, 0x60, 0xf6, 0x93, 0x00),          // mov eax, [net_multiplayer]
    HOOK(0x53d160, pledge_truce, PUSH_EBP_MOV_EBP_ESP, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    HOOK(0x5399a0, diplomacy_caption, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),  // sub esp, 0x100
    HOOK(0x538f30, danger, PUSH_EBP_MOV_EBP_ESP, 0x53, 0x56, 0x8b, 0x75, 0x08),  // push ebx; push esi; mov esi, [ebp+8]
    HOOK(0x5398e0, pop_wait, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    HOOK(0x539920, pop_wait_state, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    HOOK(0x539090, checksum, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x0c),  // mov eax, [ebp+12]
};
struct hook_module relations_module = {"relations", relations_hooks, HOOK_COUNT(relations_hooks), relations_sweep, NULL, -1};
