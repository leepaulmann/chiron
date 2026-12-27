// Small per-file helpers in the game logic's blocks: the copies of inline functions that the compiler left beside
// battle_fight_2 (0x50b8a0..0x50b9e0), communicate (0x558fc0..0x559210) and probe (0x5a5880..0x5a5990). Every caller
// of these is a function Chiron has rebuilt (battle_fight_2, communicate, probe), so in the game nothing reaches the
// originals any more; they are hooked all the same, and this module's sweep is what checks them: each is run through
// the original's trampoline and through ours with made-up arguments, and the memory it writes, its answer and the
// calls it makes into the popup code are compared.
//
// The popup front ends these call (exec_3, popup_start, the combined widget's item, the sprite box's sprite, pop3,
// popp and NetMsg's pop) are mocked while the sweep runs (module `helpers_mocks`, listed after quiet so that it
// chains in front of quiet's holds): a call on the sweep's thread is recorded with its object and arguments and
// answers a token, so a wrong argument shows as a different call. Outside the sweep the mocks pass straight on.
//
// Also here, and checked the same way: the script popups' front ends that nothing calls (0x5bf350..0x5bfd50, each
// a fixed set of arguments for one of the four cores, which are mocked too), and the name builders of the dead
// help-link class (0x590510..0x590ba0 but 0x590910, which is say_facility; see help.c's header: the kind table at
// 0x945a60 that holds them is read only by a menu-item class nothing calls). A rebuild here calls Chiron's own
// say_tech and say_stats_3 directly, not through their game addresses: tech.c's shadow entry ticks the tech module,
// whose sweep would then run inside this one's check.
//
// And the functions of 0x4e0000..0x5bffff that the game never reaches, or reaches only at the program's end, in a
// network game or through messages Chiron's user32 never sends, each checked by the sweep on made-up state with the
// calls it makes mocked (recorded with their objects and arguments; a free, atexit, file removal, close or popup never
// reaches the game from a check, and a check whose mocks failed to install is skipped):
// - game logic with no caller: base_tile_add/sub (0x4e7e50, 0x4e7f80), scout_square (0x500380), coast_base_near
//   (0x565160), sites_from_square (0x579ff0), square_clear_radius (0x592480), three two-faction notices (0x55d040,
//   0x55d190, 0x55c730), tech_compare_pops (0x5bde20), ask_trade_maps (0x545d60), square_pact_owner (0x591e90),
//   veh_cover_kind (0x5b61a0), direction_of (0x5a6510), veh_state_tidy (0x5b5e10), prefs_words_restore (0x59e950),
//   log_numbered (0x51e6f0), base_window_focus (0x54dc90), text_case (0x58fb70), list_remove_all (0x538ec0),
//   mail_queue_clear (0x51e480), governor_directives (0x516da0), tech_picture (0x5be2a0), faction_noun (0x58f4f0),
//   dplay_registered (0x52a9b0, its three registry calls swapped in the import table for the check), the preference
//   constants (0x59db20, 0x59db30), the popup's plain init (0x59d3a0) and the replay's marker helpers and input slots
//   (0x5ad470, 0x5ad4c0, 0x5ad500, 0x5ad3b0, 0x5ad3c0, 0x5ad440);
// - the Console's frame handlers (0x50f680..0x510110) and its Win part's virtual-table thunks that console.c leaves
//   (0x51de30..0x51df70), with the editor's and the replay's deleting-destructor thunks (0x4e23f0, 0x5ae0e0);
// - the end of the program: system_close (0x58f250), strings_close (0x58f430), the Console's timers (0x50f440), the
//   map's blocks (0x590e90), the path finder's tables and their atexit record (0x59a2d0, 0x59a1c0, 0x59a1b0), the newest
//   autosave's removal (0x5abd10); the static initializer of the NetDaemon's player records (0x52db40) and the label
//   font caches' constructor (0x559290);
// - the pumps: the modal base screen's pass (0x51f2c0) and clock_wait (0x50dd90, under a made-up clock in the
//   timeGetTime import slot), with quiet.c's hold of clock_wait chained in front in shadow mode;
// - destructors that run only at exit or never: the Console's (0x51d9f0 from its Win part, 0x51ddf0 deleting), its
//   menu bar's (0x51dc10, 0x51dc90), the replay's (0x5adf10, 0x5ae0b0) and an editor dialog's (0x4e2240, 0x4e23c0),
//   on a scratch object with every member destructor, the vector destructor iterator and delete recorded; the
//   Console's static initializer and exit (0x50e850, 0x50e870), its five Time objects' (0x50e9b0, 0x50e9f0), the pair
//   clear 0x50ea30, the setter 0x589750 and the auto-play timer 0x50e890 (PostMessageA and SetCursorPos swapped in the import table for
//   its check, so no key or click reaches the game).
//
// The lone `ret`/`ret 8` stubs (0x4e32c0..0x4e32f0, 0x58ee50, 0x5ad3d0..0x5ad420), the DirectPlay session dialogs
// (0x4e26e0, 0x4e2a30, 0x4e2e50 and their driver 0x4e31e0), save_map (0x5abb90) and the editor's Save Map (0x4e09e0)
// are logicrec.c's, checked by its sweep against recorders.
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "shadow.h"
#include "tech.h"
#include "unittext.h"

#define THIS __attribute__((thiscall))
#define STD __attribute__((stdcall))
#define CDECL __attribute__((cdecl))

static char *strbuf(void) { return (char *)game_at(0x9b86a0); }  // the game's text buffer
static int32_t *says_word(int i) { return (int32_t *)game_at(0x9bbfec + 4 * i); }  // the says' gender and plural words
// A faction's record of the rules (0x59c bytes each from 0x946a50), at offset `off`.
static uint8_t *faction_rec(int f, int off) { return (uint8_t *)game_at(0x946a50 + 0x59c * f + off); }

// ---- The game's calls these make ----

typedef int(THIS *exec3_fn)(void *, int, int);
typedef int(THIS *start_fn)(void *, const char *, const char *, int, int, int, int);
typedef int(THIS *item_fn)(void *, const char *, int);
typedef void(THIS *sprite_fn)(void *, void *, int, int);
typedef int(CDECL *pop3_fn)(const char *, int, int, int, int);
typedef int(CDECL *popp_fn)(const char *, const char *, int, const char *, void *);
typedef void(THIS *netmsg_fn)(void *, const char *, int, int, const char *);
#define CALL(addr, type) ((type)game_at(addr))
#define POPUP_FILE ((const char *)game_at(0x9b8aa8))  // the popups' script file name

// ---- battle_fight_2's copies ----

// 0x50b8a0: the number in decimal added to the text buffer.
static void CDECL say_num(int n) {
    char num[0x50];
    snprintf(num, sizeof num, "%d", n);
    strcat(strbuf(), num);
}
// 0x50b8d0: a line for the message bar (pop3) with the given label, faction and square.
static int CDECL say_line(const char *label, int faction, int x, int y) { return CALL(0x4055a0, pop3_fn)(label, 0, faction, x, y); }
// 0x50b8f0: a unit's column, or the number itself when it is negative.
static int CDECL veh_x_or(int veh) { return veh < 0 ? veh : *(int16_t *)game_at(0x952858 + 0x34 * veh); }
// 0x50b910: a faction's record at offset 0x304.
static void *CDECL faction_304(int f) { return faction_rec(f, 0x304); }
// 0x50b930: a faction's record at offset 0x2e4, with its gender and plural words (0x2fc, 0x300) put in the says'
// words.
static void *CDECL faction_2e4_says(int f) {
    *says_word(0) = *(int32_t *)faction_rec(f, 0x2fc);
    *says_word(1) = *(int32_t *)faction_rec(f, 0x300);
    return faction_rec(f, 0x2e4);
}
// 0x50b970: a popup from the popups' script file (the name at 0x691b0c), with flags 0.
static int CDECL popp_plain(const char *label, const char *picture, void *fn) {
    return CALL(0x48c0a0, popp_fn)(*(const char **)game_at(0x691b0c), label, 0, picture, fn);
}
// 0x50b9a0: a design's stats added to the text buffer (say_stats_3).
static void CDECL say_stats_p(int proto) { say_stats_3(strbuf(), proto); }
// 0x50b9c0 and 0x50b9e0: the main NetMsg notice for 5 seconds, waiting (5000) or not (-5000).
static void CDECL netmsg_wait(const char *label, const char *sound) { CALL(0x47a890, netmsg_fn)(game_at(0x805338), label, 5000, 0, sound); }
static void CDECL netmsg_nowait(const char *label, const char *sound) { CALL(0x47a890, netmsg_fn)(game_at(0x805338), label, -5000, 0, sound); }

// ---- communicate's copies ----

// 0x558fc0: the popup run (exec_3) with the given second argument.
static int THIS pop_exec(void *pop, int b) { return CALL(0x602600, exec3_fn)(pop, 0, b); }
// 0x558fe0: an item added to the popup's combined widget (at 0x21d0).
static int THIS pop_item(uint8_t *pop, const char *text, int id) { return CALL(0x612a70, item_fn)(pop + 0x21d0, text, id); }
// 0x559000: a picture put in the popup's sprite box (at 0x2240); the box's sprite word (0x2144) is the sprite, or 0
// when the popup's word 0x2274 is set.
static void THIS pop_sprite(uint8_t *pop, void *sprite, int b, int c) {
    *(void **)(pop + 0x2144) = *(int32_t *)(pop + 0x2274) ? NULL : sprite;
    CALL(0x6108e0, sprite_fn)(pop + 0x2240, sprite, c, b);
}
// 0x559040: the popup started from the popups' script file at `label`, with flags `flags`.
static int THIS pop_start_flags(void *pop, const char *label, int flags) {
    return CALL(0x406380, start_fn)(pop, POPUP_FILE, label, -1, 0, flags, 0);
}
// 0x559060, 0x5590a0, 0x559160: a faction's text at offset 0x34, 0x4c or 0x3ac, with the says' words set from its
// record's first word (gender) and 0.
static void *says_from(int f, int off) {
    *says_word(1) = 0;
    *says_word(0) = *(int32_t *)faction_rec(f, 0);
    return faction_rec(f, off);
}
static void *CDECL faction_34_says(int f) { return says_from(f, 0x34); }
static void *CDECL faction_4c_says(int f) { return says_from(f, 0x4c); }
static void *CDECL faction_3ac_says(int f) { return says_from(f, 0x3ac); }
// 0x5590e0, 0x559100, 0x559120, 0x559140: a faction's record at offset 0x64, 0xe4, 0x164 or 0x1e4.
static void *CDECL faction_64(int f) { return faction_rec(f, 0x64); }
static void *CDECL faction_e4(int f) { return faction_rec(f, 0xe4); }
static void *CDECL faction_164(int f) { return faction_rec(f, 0x164); }
static void *CDECL faction_1e4(int f) { return faction_rec(f, 0x1e4); }
// 0x5591a0: a tech's name added to the text buffer (say_tech).
// tech.c's say_tech, called directly: its shadow entry ticks the tech module, whose sweep would run inside a check.
static void CDECL say_tech_buf(int tech, int cat) { say_tech(strbuf(), tech, cat); }
// 0x559210: a rounded down to a multiple of b (truncating division).
static int CDECL round_to(int a, int b) { return a / b * b; }

// ---- probe's copies ----

// 0x5a5880: the string with number `i` of the label table (0x9b90f8) in the game's string list, added to the text
// buffer.
static void CDECL say_label(int i) {
    int32_t *table = *(int32_t **)game_at(0x9b90f8);
    strcat(strbuf(), ((char *(THIS *)(void *, int))game_at(0x6169a0))(game_at(0x9b90d8), table[i]));
}
// 0x5a58b0: the fixed text at 0x682820 added to the text buffer.
static void CDECL say_fixed(void) { strcat(strbuf(), (const char *)game_at(0x682820)); }
// 0x5a58d0: timeGetTime through the import table.
static uint32_t STD time_get(void) { return (*(uint32_t(STD **)(void))game_at(0x669368))(); }
// 0x5a58e0: the says' gender and plural words set.
static void CDECL says_set(int gender, int plural) {
    *says_word(0) = gender;
    *says_word(1) = plural;
}
// 0x5a5900: the popup run (exec_3) with no arguments.
static int THIS pop_exec0(void *pop) { return CALL(0x602600, exec3_fn)(pop, 0, 0); }
// 0x5a5990: the popup started from the popups' script file at `label`.
static int THIS pop_start(void *pop, const char *label) { return CALL(0x406380, start_fn)(pop, POPUP_FILE, label, -1, 0, 0, 0); }

// ---- The script popups' variants (0x5bf350..0x5bfd50) ----
//
// Front ends of the four script popup cores (X_pop 0x5bf480, X_pops 0x5bf930, X_pop_ask 0x5bfbc0, X_pop_ask_number
// 0x5bfd70; src/ui/popups.c has the cores and the variants the game calls) that nothing in the game calls: each passes
// its arguments on with the ones its kind fixes. Those whose third argument is a text answer -1 without it, and give
// the core the text's length before it.

typedef int(CDECL *core6_fn)(const char *, const char *, int, int, int, int);
typedef int(CDECL *core9_fn)(const char *, const char *, int, int, int, int, int, int, int);
typedef int(CDECL *core4_fn)(const char *, const char *, int, int);
#define CORE_POP(...) CALL(0x5bf480, core6_fn)(__VA_ARGS__)
#define CORE_POPS(...) CALL(0x5bf930, core9_fn)(__VA_ARGS__)
#define CORE_ASK(...) CALL(0x5bfbc0, core6_fn)(__VA_ARGS__)
#define CORE_NUM(...) CALL(0x5bfd70, core4_fn)(__VA_ARGS__)
#define PF ((const char *)game_at(0x9b8aa8))
#define T(s) ((int)(intptr_t)(s))
typedef const char *str;
static int CDECL xp_350(str f, str l, str s, int d, int e) { return s ? CORE_POP(f, l, (int)strlen(s), T(s), d, e) : -1; }
static int CDECL xp_450(str l, int b, int c, int d, int e) { return CORE_POP(PF, l, b, c, d, e); }
static int CDECL xp_600(str l, int b, int c, int d, int e) { return CORE_POPS(PF, l, -1, 0, 0, b, c, d, e); }
static int CDECL xp_630(str f, str l, int c, int d) { return CORE_POPS(f, l, -1, 0, 0, c, 1, 1, d); }
static int CDECL xp_660(str f, str l, int c, int d, int e, int g) { return CORE_POPS(f, l, -1, 0, 0, c, d, e, g); }
static int CDECL xp_690(str l, int b, int c, int d, int e) { return CORE_POPS(PF, l, b, 0, c, d, 1, 1, e); }
static int CDECL xp_6c0(str l, int b, int c, int d, int e, int g, int h) { return CORE_POPS(PF, l, b, 0, c, d, e, g, h); }
static int CDECL xp_6f0(str f, str l, str s, int d, int e, int g) {
    return s ? CORE_POPS(f, l, (int)strlen(s), T(s), d, e, 1, 1, g) : -1;
}
static int CDECL xp_730(str f, str l, str s, int d, int e, int g, int h, int i) {
    return s ? CORE_POPS(f, l, (int)strlen(s), T(s), d, e, g, h, i) : -1;
}
static int CDECL xp_770(str f, str l, int c, int d, int e, int g) { return CORE_POPS(f, l, c, 0, d, e, 1, 1, g); }
static int CDECL xp_7a0(str f, str l, int c, int d, int e, int g, int h, int i) { return CORE_POPS(f, l, c, 0, d, e, g, h, i); }
static int CDECL xp_800(str l, int b, int c, int d, int e, int g) { return CORE_POPS(PF, l, -1, 0, b, c, d, e, g); }
static int CDECL xp_860(str f, str l, int c, int d, int e, int g, int h) { return CORE_POPS(f, l, -1, 0, c, d, e, g, h); }
static int CDECL xp_890(str l, int b, int c, int d, int e, int g) { return CORE_POPS(PF, l, b, c, d, e, 1, 1, g); }
static int CDECL xp_8c0(str l, int b, int c, int d, int e, int g, int h, int i) { return CORE_POPS(PF, l, b, c, d, e, g, h, i); }
static int CDECL xp_900(str f, str l, int c, int d, int e, int g, int h) { return CORE_POPS(f, l, c, d, e, g, 1, 1, h); }
static int CDECL xp_ae0(str f, str l, int c, int d, int e) { return CORE_ASK(f, l, c, 0, d, e); }
static int CDECL xp_b10(str l, int b, int c, int d) { return CORE_ASK(PF, l, b, 0, c, d); }
static int CDECL xp_b40(str f, str l, str s, int d, int e) { return s ? CORE_ASK(f, l, (int)strlen(s), T(s), d, e) : -1; }
static int CDECL xp_b80(str l, str s, int c, int d) { return s ? CORE_ASK(PF, l, (int)strlen(s), T(s), c, d) : -1; }
static int CDECL xp_d30(str f, str l, int c) { return CORE_NUM(f, l, 0, c); }
static int CDECL xp_d50(str l, int b) { return CORE_NUM(PF, l, 0, b); }

// ---- The dead help-link class's names (0x590510..0x590ba0) ----
//
// The name builders of the kind table at 0x945a60 (help.c's header: the table is filled at start-up by 0x590c20 and
// read only by a menu-item class nothing calls). Each adds an entry's name to `buf`, and with `detail` its kind in
// brackets: " (" kind ")" with, for some, a number and marks after it. Several of them add the kind's own label to
// the game's text buffer instead of `buf` (the original's slip, kept).

static const char *sget(int32_t id) { return ((char *(THIS *)(void *, int))game_at(0x6169a0))(game_at(0x9b90d8), id); }
static const char *lab(int off) { return sget((*(int32_t **)game_at(0x9b90f8))[off / 4]); }
#define CAT(d, s) strcat((d), (s))
#define TXT(a) ((const char *)game_at(a))
static void num_cat(char *buf, int v) {
    char num[0x50];
    snprintf(num, sizeof num, "%d", v);
    CAT(buf, num);
}
static void open_kind(char *buf) { CAT(buf, TXT(0x682820)), CAT(buf, TXT(0x682e9c)); }
static void close_kind(char *buf) { CAT(buf, TXT(0x682e98)); }
static int32_t at32(uint32_t a) { return *(int32_t *)game_at(a); }
static uint8_t at8(uint32_t a) { return *(uint8_t *)game_at(a); }
// 0x590510: a reactor (records of 12 at 0x9527f8): its label, then its number counted from 1.
static void CDECL name_reactor(char *buf, int id, int detail) {
    CAT(buf, sget(at32(0x9527f8 + 12 * id)));
    if (!detail) return;
    open_kind(buf);
    CAT(strbuf(), lab(0x13c));
    CAT(buf, TXT(0x682e94));
    num_cat(buf, id + 1);
    close_kind(buf);
}
// 0x5905c0: a weapon (records of 16 at 0x94ae60): with a value (byte 8) the kind, ": " and the value (a negative one
// by its label) and as many marks as byte 10 says; without one the other label.
static void CDECL name_weapon(char *buf, int id, int detail) {
    uint32_t r = 0x94ae60 + 16 * id;
    CAT(buf, sget(at32(r)));
    if (!detail) return;
    open_kind(buf);
    int8_t v = (int8_t)at8(r + 8);
    if (v) {
        CAT(buf, lab(0x204));
        CAT(buf, TXT(0x682e94));
        if (v < 0) CAT(buf, lab(0x310));
        else num_cat(buf, v);
        for (int i = 0; i < at8(r + 10); i++) CAT(buf, TXT(0x68fae8));
    } else
        CAT(buf, lab(0x284));
    close_kind(buf);
}
// 0x5906f0: an armour (records of 16 at 0x94f278): the value (byte 8, a negative one by its label) and byte 9's marks.
static void CDECL name_armor(char *buf, int id, int detail) {
    uint32_t r = 0x94f278 + 16 * id;
    CAT(buf, sget(at32(r)));
    if (!detail) return;
    open_kind(buf);
    CAT(strbuf(), lab(0x154));
    CAT(buf, TXT(0x682e94));
    int8_t v = (int8_t)at8(r + 8);
    if (v < 0) CAT(buf, lab(0x310));
    else num_cat(buf, v);
    for (int i = 0; i < at8(r + 9); i++) CAT(buf, TXT(0x68faec));
    close_kind(buf);
}
// 0x590800: a chassis (records of 0x90 at 0x94a330): its speed (byte 0x48) and, by its triad (byte 0x49), " " and the
// sea (1) or air (2) label.
static void CDECL name_chassis(char *buf, int id, int detail) {
    uint32_t r = 0x94a330 + 0x90 * id;
    CAT(buf, sget(at32(r)));
    if (!detail) return;
    open_kind(buf);
    CAT(strbuf(), lab(0x140));
    CAT(buf, TXT(0x682e94));
    num_cat(buf, at8(r + 0x48));
    int triad = at8(r + 0x49);
    if (triad == 1 || triad == 2) {
        CAT(buf, TXT(0x682820));
        CAT(buf, lab(triad == 1 ? 0x28c : 0x288));
    }
    close_kind(buf);
}
// The plain ones: the name from a record's first word, then with `detail` the kind's label (into the text buffer).
static void plain_name(char *buf, const char *name, int detail, int kind) {
    CAT(buf, name);
    if (!detail) return;
    open_kind(buf);
    CAT(strbuf(), lab(kind));
    close_kind(buf);
}
static void CDECL name_project(char *buf, int id, int detail) { plain_name(buf, sget(at32(0x9a5888 + 0x30 * id)), detail, 0x2cc); }   // 0x590990
static void CDECL name_social(char *buf, int id, int detail) { plain_name(buf, sget(at32(0x94b000 + 0xd4 * id)), detail, 0x114); }    // 0x590a10
static void CDECL name_ability(char *buf, int id, int detail) { plain_name(buf, sget(at32(0x9ab538 + 28 * id)), detail, 0x290); }     // 0x590aa0
static void CDECL name_unit(char *buf, int id, int detail) { plain_name(buf, TXT(0x9ab868 + 0x34 * id), detail, 0x314); }            // 0x590ba0
// 0x590b30: a tech, its name by say_tech.
static void CDECL name_tech(char *buf, int id, int detail) {
    say_tech(buf, id, detail);
    if (!detail) return;
    open_kind(buf);
    CAT(strbuf(), lab(0x274));
    close_kind(buf);
}

// ---- The dead help-link class itself (0x590c20..0x590d70) ----
//
// The kind table at 0x945a60: eleven entries of two words, a kind's opener (cdecl, one argument) and its name builder
// (cdecl: buffer, id, detail). 0x590c20 fills entries 1..10 (entry 0 is left alone, and entry 1's opener is 0); the
// static initializer 0x590500 runs it on the table. An item of the class is four bytes (an id word, the kind, an
// index), and a list of them holds up to 0x80 with its count at +0x200.

struct kind_entry {
    void(CDECL *open)(int);
    void(CDECL *name)(int, int, int);
};
// 0x590c20 (thiscall on the table): the kinds' functions stored; answers the table.
static void *THIS kind_table_init(uint32_t *t) {
    static const uint32_t fill[] = {0,        0x590510, 0x44c910, 0x5905c0, 0x44c940, 0x5906f0, 0x44c980, 0x590800,
                                    0x44c9b0, 0x590910, 0x44ca40, 0x590a10, 0x44ca10, 0x590aa0, 0x44c880, 0x590b30,
                                    0x44cad0, 0x590ba0, 0x44c9e0, 0x590990};
    for (int i = 0; i < 20; i++) t[2 + i] = fill[i] ? (uint32_t)(uintptr_t)game_at(fill[i]) : 0;
    return t;
}
// 0x590500: the static initializer, the fill on the table at 0x945a60.
static void *CDECL kind_table_static(void) { return kind_table_init((uint32_t *)game_at(0x945a60)); }
// 0x590cb0 (thiscall, ret 8): an entry's two functions set.
static void THIS kind_set(struct kind_entry *e, void *open, void *name) {
    e->open = (void(CDECL *)(int))open;
    e->name = (void(CDECL *)(int, int, int))name;
}
// 0x590cd0 (thiscall, ret 4): the entry's opener called, if it has one.
static void THIS kind_open(struct kind_entry *e, int a) {
    if (e->open) e->open(a);
}
// 0x590cf0 (thiscall, ret 0xc): the entry's name builder called, if it has one.
static void THIS kind_name(struct kind_entry *e, int a, int b, int c) {
    if (e->name) e->name(a, b, c);
}
static struct kind_entry *kind_of(const uint8_t *item) { return (struct kind_entry *)game_at(0x945a60) + item[2]; }
// 0x590d10 (thiscall on an item, ret 8): the item's name built by its kind, (a, the item's index, b).
static void THIS item_name(uint8_t *item, int a, int b) {
    struct kind_entry *k = kind_of(item);
    if (k->name) k->name(a, item[3], b);
}
// 0x590d40 (thiscall on an item): the item opened by its kind, at its index.
static void THIS item_open(uint8_t *item) {
    struct kind_entry *k = kind_of(item);
    if (k->open) k->open(item[3]);
}
// 0x590d60 (thiscall on a list): emptied.
static void THIS list_clear(uint8_t *l) { *(int32_t *)(l + 0x200) = 0; }
// 0x590d70 (thiscall on a list, ret 0xc): an item added while there is room for it.
static void THIS list_add(uint8_t *l, int16_t id, uint8_t kind, uint8_t index) {
    int32_t *n = (int32_t *)(l + 0x200);
    if (*n >= 0x80) return;
    *(int16_t *)(l + 4 * *n) = id;
    l[4 * *n + 2] = kind;
    l[4 * *n + 3] = index;
    ++*n;
}

// ---- Small leftovers nothing calls ----

// 0x584d30: at most n - 1 bytes of `src` copied (strncpy, so the rest of the n bytes zeroed) and the last byte cleared.
static void CDECL copy_cut(char *dst, const char *src, int n) {
    strncpy(dst, src, (size_t)n);
    dst[n - 1] = 0;
}
// 0x500120: the game's text buffer emptied.
static void CDECL strbuf_clear(void) { strbuf()[0] = 0; }
// The demo screen's handlers (the window 0x524460 runs; neither it nor these are called): the timer's callback (0x524340,
// cdecl on the window) flips the word at 0xa18 and redraws (slot 0xf8); a key (0x524370) ends the window (slot 0xe8) on
// Return, Escape or Space and answers 1; a left click (0x5243a0) notes which of its three boxes (0xa44, 0xa54, 0xa64, the last
// also the rectangle at 0x939ff8) it fell in, 1 to 3 at 0xa14 (0 for none), and ends the window either way.
int in_box_2(int x, int y, const int32_t *rect);
static void vcall0(void *w, int slot) { ((void(THIS *)(void *))(*(void ***)w)[slot / 4])(w); }
static void CDECL demo_timer(uint8_t *w) {
    *(int32_t *)(w + 0xa18) = !*(int32_t *)(w + 0xa18);
    vcall0(w, 0xf8);
}
static int THIS demo_key(uint8_t *w, int ch, int key) {
    (void)ch;
    if (key == 0xd || key == 0x1b || key == 0x20) vcall0(w, 0xe8);
    return 1;
}
static void THIS demo_click(uint8_t *w, int x, int y) {
    int32_t *which = (int32_t *)(w + 0xa14);
    *which = 0;
    if (in_box_2(x, y, (int32_t *)(w + 0xa44))) *which = 1;
    else if (in_box_2(x, y, (int32_t *)(w + 0xa54))) *which = 2;
    else if (in_box_2(x, y, (int32_t *)(w + 0xa64)) || in_box_2(x, y, (int32_t *)game_at(0x939ff8))) *which = 3;
    vcall0(w, 0xe8);
}
// The NetDaemon's deleted-unit list (24 entries of 0x3c bytes: the factions that have seen the deletion, then the unit's
// id): 0x52dd10 finds the entry for `id` that not every human faction (the byte 0x9a64e8) has seen, or -1; 0x52dd50 marks
// that entry seen by `faction`, and all 0xff once every human has.
static int THIS del_find(uint8_t *list, int id) {
    uint8_t humans = *(uint8_t *)game_at(0x9a64e8);
    for (int i = 0; i < 24; i++, list += 0x3c)
        if ((list[0] & humans) != humans && *(int32_t *)(list + 4) == id) return i;
    return -1;
}
static void THIS del_mark(uint8_t *list, int id, int faction) {
    int i = del_find(list, id);
    if (i < 0) return;
    uint8_t *e = list + 0x3c * i, humans = *(uint8_t *)game_at(0x9a64e8);
    *e |= (uint8_t)(1u << (faction & 31));
    if ((*e & humans) == humans) *e = 0xff;
}

// ---- The mocks ----

// ---- The game logic's uncalled functions ----
//
// Nothing in the exe calls these (no call, jump or pointer reaches them); they are leftovers of features the game
// dropped. Each is written from the disassembly and checked by the sweep like the copies above.

static int32_t map_x(void) { return at32(0x949870); }
static int32_t map_y(void) { return at32(0x949874); }
static int32_t map_half(void) { return at32(0x68faf0); }  // squares in a row: half the map's width
static int map_flat(void) { return at8(0x94988c) & 1; }  // the map doesn't wrap east to west
static uint8_t *square(int x, int y) { return *(uint8_t **)game_at(0x94a30c) + (map_half() * y + (x >> 1)) * 0x2c; }
// A column moved east or west across the map's seam, unless the map is flat.
static int wrap_x(int x) {
    if (map_flat()) return x;
    if (x < 0) return x + map_x();
    if (x >= map_x()) return x - map_x();
    return x;
}
static int on_map(int x, int y) { return y >= 0 && y < map_y() && x >= 0 && x < map_x(); }
static int32_t radius_dx(int i) { return at32(0x66efbc + 4 * i); }  // the base radius's offsets, 21 squares
static int32_t radius_dy(int i) { return at32(0x66f440 + 4 * i); }
static int32_t ring_dx(int i) { return at32(0x66ef50 + 4 * i); }  // the eight neighbours' offsets
static int32_t ring_dy(int i) { return at32(0x66ef74 + 4 * i); }
static uint8_t *base_rec(int b) { return (uint8_t *)game_at(0x97d040 + 0x134 * b); }
static uint8_t *veh_rec(int v) { return (uint8_t *)game_at(0x952828 + 0x34 * v); }
static int diplo_bits(int f, int g) { return at32(0x96c9f8 + 0x20cc * f + 4 * g); }
typedef int(CDECL *fn2)(int, int);
typedef int(CDECL *fn3)(int, int, int);
typedef int(CDECL *fn4)(int, int, int, int);
typedef int(CDECL *fn5)(int, int, int, int, int);
typedef int(CDECL *fn6)(int, int, int, int, int, int);
#define HAS_TECH(t, f) CALL(0x5b9f20, fn2)(t, f)
#define PARSE_SAYS(slot, s) CALL(0x625ec0, fn4)(slot, (int)(intptr_t)(s), -1, -1)

// 0x4e7e50 and 0x4e7f80: the current base's yields from square `r` of its radius (crop, minerals, energy, and a
// fourth that is always 0 and clears 0x90e998) added to or taken from its tallies at +0xc0; the answer is their sum.
// A square below the shore (altitude under 0x60) also sets the base's bit 0x8000 at +0x30, both ways.
static int base_tile_yields(int r, int sign) {
    uint8_t *b = *(uint8_t **)game_at(0x90ea30);
    int x = wrap_x(radius_dx(r) + *(int16_t *)b), y = radius_dy(r) + *(int16_t *)(b + 2);
    if (!on_map(x, y)) return 0;
    if ((*square(x, y) & 0xe0) < 0x60) *(int32_t *)(b + 0x30) |= 0x8000;
    int sum = 0;
    for (int i = 0; i < 4; i++) {
        int f = (*(uint8_t **)game_at(0x90ea30))[4], id = at32(0x689370), v;
        switch (i) {
        case 0: v = CALL(0x4e6e50, fn5)(f, id, x, y, 0); break;
        case 1: v = CALL(0x4e7310, fn5)(f, id, x, y, 0); break;
        case 2: v = CALL(0x4e7750, fn5)(f, id, x, y, 0); break;
        default: *(int32_t *)game_at(0x90e998) = 0, v = 0; break;
        }
        *(int32_t *)(*(uint8_t **)game_at(0x90ea30) + 0xc0 + 4 * i) += sign * v;
        sum += v;
    }
    return sum;
}
static int CDECL base_tile_add(int r) { return base_tile_yields(r, 1); }
static int CDECL base_tile_sub(int r) { return base_tile_yields(r, -1); }

// 0x500380: looks for a unit of the faction with ability 0x10 (not bit 0x20 of its state, byte 0x28 clear) within
// reach of (x, y), the reach the whole map when the faction has the tech at 0x9497c8 or owns base 0x9a6580, else the
// word at 0x949740. The original's answer is whatever eax held: the unit's square when it stands on a square with
// bit 1 of byte 8 and a low nibble of byte 2 under 8, or bit 0x40000 of word 8; otherwise the unit count.
static int CDECL scout_square(int faction, int x, int y) {
    int reach, b = at32(0x9a6580);
    if (HAS_TECH(at32(0x9497c8), faction) || (b >= 0 && base_rec(b)[4] == faction))
        reach = map_x() > map_y() ? map_x() : map_y();
    else
        reach = at32(0x949740);
    if (*game_veh_count <= 0) return *game_veh_count;
    int i;
    for (i = 0; i < *game_veh_count; i++) {
        uint8_t *v = veh_rec(i);
        if (v[0xe] != faction || !CALL(0x5bf1f0, fn2)(*(int16_t *)(v + 0xa), 0x10) || v[4] & 0x20 || v[0x28]) continue;
        int vx = *(int16_t *)v, vy = *(int16_t *)(v + 2), dx = x - vx < 0 ? vx - x : x - vx;
        if (!map_flat() && dx > map_half()) dx = map_x() - dx;
        int dy = y - vy < 0 ? vy - y : y - vy;
        if ((dy + dx) >> 1 > reach) continue;
        uint8_t *sq = square(vx, vy);
        if (sq[8] & 1 && (sq[2] & 0xf) < 8) return (int)(intptr_t)sq;
        if (*(int32_t *)(sq + 8) & 0x40000) return (int)(intptr_t)sq;
    }
    return i;
}

// 0x565160: 1 when (x, y) holds bonus kind 3, or when a base of the faction or of one it has a treaty with (bit 1)
// stands next to it and that base has another neighbour below the shore (altitude under 0x60) that is not marked 0x20
// at byte 8 or is under 0x40. The faction's own base wins; otherwise the last one found.
static int CDECL coast_base_near(int faction, int x, int y) {
    if (CALL(0x592030, fn3)(x, y, 0) == 3) return 1;
    int found = -1;
    for (int k = 0; k < 8; k++) {
        int nx = wrap_x(ring_dx(k) + x), ny = ring_dy(k) + y;
        if (!on_map(nx, ny)) continue;
        int b = CALL(0x4e3a50, fn2)(nx, ny);
        if (b < 0) continue;
        int bf = base_rec(b)[4];
        if (bf != faction && !(diplo_bits(faction, bf) & 1)) continue;
        found = b;
        if (bf == faction) break;
    }
    if (found < 0) return 0;
    int bx = *(int16_t *)base_rec(found), by = *(int16_t *)(base_rec(found) + 2);
    for (int k = 0; k < 8; k++) {
        int nx = wrap_x(ring_dx(k) + bx), ny = ring_dy(k) + by;
        if ((nx == x && ny == y) || !on_map(nx, ny)) continue;
        uint8_t *sq = square(nx, ny);
        int alt = sq[0] & 0xe0;
        if (alt >= 0x60) continue;
        if (!(sq[8] & 0x20) || alt < 0x40) return 1;
    }
    return 0;
}

// 0x579ff0: for each faction 1..7 whose bit 0x2000 is set in the square's word at 0x0c + 4 * faction, a site of kind
// 0 and priority 2 at (x, y) (add_site).
static void CDECL sites_from_square(int x, int y) {
    for (int f = 1; f < 8; f++)
        if (*(int32_t *)(square(x, y) + 0xc + 4 * f) & 0x2000) CALL(0x579b70, fn5)(f, 0, 2, x, y);
}

// 0x592480: the square's byte 8 gets bit 0x20 and loses 0x01e00050, and every square of the base radius around it
// loses the high nibble of byte 2.
static void CDECL square_clear_radius(int x, int y) {
    *(int32_t *)(square(x, y) + 8) |= 0x20;
    *(uint32_t *)(square(x, y) + 8) &= 0xfe1fffafu;
    for (int i = 0; i < 21; i++) {
        int nx = wrap_x(radius_dx(i) + x), ny = radius_dy(i) + y;
        if (on_map(nx, ny)) square(nx, ny)[2] &= 0xf;
    }
}

// 0x55d040, 0x55d190 and 0x55c730: the main NetMsg notice about two factions (PACTTRUCE and two others), its text
// variables filled from their names: slots 0..3 the first's (title, name, adjective with its gender, he/she), then the
// second's title, name and adjective in 4..6, or its adjective alone in 4.
static void says_faction(int slot, int f, int with_names) {
    if (with_names) {
        *says_word(1) = 0, *says_word(0) = *(int32_t *)faction_rec(f, 0);
        PARSE_SAYS(slot++, faction_rec(f, 0x4c));
        *says_word(0) = *(int32_t *)faction_rec(f, 0), *says_word(1) = 0;
        PARSE_SAYS(slot++, faction_rec(f, 0x34));
    }
    *says_word(0) = *(int32_t *)faction_rec(f, 0x2fc), *says_word(1) = *(int32_t *)faction_rec(f, 0x300);
    PARSE_SAYS(slot, faction_rec(f, 0x2e4));
}
static void pair_notice(int f, int g, int second_names, uint32_t label) {
    says_faction(0, f, 1);
    PARSE_SAYS(3, CALL(0x58fce0, fn2)(f, 0));
    if (second_names) *says_word(1) = 0;
    says_faction(4, g, second_names);
    CALL(0x47a890, netmsg_fn)(game_at(0x805338), TXT(label), 5000, 0, NULL);
}
static void CDECL notice_pact_truce(int f, int g) { pair_notice(f, g, 1, 0x68e620); }
static void CDECL notice_68e62c(int f, int g) { pair_notice(f, g, 0, 0x68e62c); }
static void CDECL notice_68e5d4(int f, int g) { pair_notice(f, g, 0, 0x68e5d4); }

// 0x5bde20: two popups comparing techs `t1` and `t2` (the three numbers at +0x14..+0x1c of a tech's record), each
// with the tech's picture; the first's label gets a digit from the game's random number (0..3), or 3 when `fixed`,
// and the second's a digit from the comparison (9 when the techs are the same or the second's sum is under 1).
static void CDECL tech_compare_pops(uint8_t *p1, uint8_t *p2, int t1, int t2, int fixed) {
    if (t1 < 0 || t2 < 0) return;
    strbuf()[0] = 0, say_tech(strbuf(), t1, 0), PARSE_SAYS(0, strbuf());
    strbuf()[0] = 0, say_tech(strbuf(), t2, 0), PARSE_SAYS(1, strbuf());
    int a = t2 < 0x59 ? at32(0x94f370 + 0x2c * t2) : 1, b = t2 < 0x59 ? at32(0x94f374 + 0x2c * t2) : 1,
        c = t2 < 0x59 ? at32(0x94f36c + 0x2c * t2) : 1;
    const char *file = *(const char **)game_at(0x691b18);
    char num[0x54];
    CALL(0x406380, start_fn)(p1, file, TXT(0x6917f4), -1, 0, 0x100, 0);
    if (t1 < 0x59) {
        void *s = game_at(0x759e28 + 0x2c * t1);
        *(void **)(p1 + 0x2144) = *(int32_t *)(p1 + 0x2274) ? NULL : s;
        CALL(0x6108e0, sprite_fn)(p1 + 0x2240, s, 0, 0);
    }
    strbuf()[0] = 0, strcat(strbuf(), TXT(0x6917fc));
    snprintf(num, sizeof num, "%d", fixed ? 3 : CALL(0x625810, fn2)(0, 3));
    strcat(strbuf(), num);
    CALL(0x406380, start_fn)(p1, file, strbuf(), -1, 0, 0x80, 0);
    CALL(0x602600, exec3_fn)(p1, 0, 0);
    CALL(0x406380, start_fn)(p2, file, TXT(0x691800), -1, 0, 0x100, 0);
    if (t2 < 0x59) {
        void *s = game_at(0x759e28 + 0x2c * t2);
        *(void **)(p2 + 0x2144) = *(int32_t *)(p2 + 0x2274) ? NULL : s;
        CALL(0x6108e0, sprite_fn)(p2 + 0x2240, s, 0, 0);
    }
    strbuf()[0] = 0, strcat(strbuf(), TXT(0x691808));
    int v;
    if (a / 2 + c + b < 1 || t2 == t1) v = 9;
    else if (fixed) v = 3;
    else if (c < b) v = b > a ? 1 : 2;
    else v = c > b && c > a ? 0 : 2;
    snprintf(num, sizeof num, "%d", v);
    strcat(strbuf(), num);
    CALL(0x406380, start_fn)(p2, file, strbuf(), -1, 0, 0x80, 0);
    CALL(0x602600, exec3_fn)(p2, 0, 0);
}

// 0x545d60: faction `f` asks `g` to trade maps. `g` refuses (REJMAPS, with its title in slot 0) when the game's mood
// word 0x93fa74 is above 4, or above 0 without a treaty (bit 1); otherwise TRADEMAPS, `g`'s count of `f`'s requests
// (+0xa0 of its diplomacy record, a byte per faction) goes up by 2 and the maps are traded, in a network game by a
// message and a wait. Both ways the asked faction goes in 0x93f7cc, and 0x93fad8 is set after a trade.
static void CDECL ask_trade_maps(int f, int g) {
    *(int32_t *)game_at(0x93f7cc) = g;
    int mood = at32(0x93fa74);
    void *portrait = (void *)(intptr_t)at32(0x6846d8 + 4 * g);
    typedef int(CDECL * pops11_fn)(const char *, int, void *, void *);
    if ((!(diplo_bits(f, g) & 1) && mood > 0) || mood > 4) {
        PARSE_SAYS(0, faction_rec(g, 0x304));
        CALL(0x5bf7d0, pops11_fn)(TXT(0x68da60), 0x100000, portrait, game_at(0x5398e0));
        return;
    }
    CALL(0x5bf7d0, pops11_fn)(TXT(0x68da68), 0x100000, portrait, game_at(0x5398e0));
    *(uint8_t *)game_at(0x96ca98 + 0x20cc * g + f) += 2;
    if (at32(0x93f660)) {
        CALL(0x6262f0, fn4)((int)(intptr_t)TXT(0x68d4dc), f, g, 0);
        CALL(0x592ee0, fn6)(0x2448, 0, f, g, 0, 0);
        ((void(THIS *)(void *, int))game_at(0x5315c0))(game_at(0x93cd90), 0x448);
    } else
        CALL(0x543a20, fn2)(f, g);
    *(int32_t *)game_at(0x93fad8) = 1;
}

// ---- The Console's frame handlers (0x50f680..0x510110) ----
//
// The main map window's splitters and frame buttons: `this` is the Console's Win part (0x939444 in the game), its Win
// fields read through the virtual base (this - 0x23d94 + the base's offset), and the splitters' fields just below it:
// the two column splitters at -0x14 and -0x10, the two row splitters at -0x0c and -0x08 (-1 while one is being dragged),
// the row splitter's sprite at -0x6c (its width -0x54, height -0x50) and the column one's at -0x40 (width -0x28, height
// -0x24). They are reached only through the Win part's thunks for WM_NCHITTEST and the WM_NC* mouse messages, which
// Chiron's user32 never sends, so the sweep is their check: each runs on a scratch copy of the Console's object with the
// toolkit calls they make (sprite draws, window updates and lines, minimize and maximize) recorded.

static uint8_t *cf_win(uint8_t *t) { return t - 0x23d94 + *(int32_t *)(*(uint8_t **)(t - 0x23d94) + 4); }
#define CW(o) (*(int32_t *)(cf_win(t) + (o)))
#define CS(o) (*(int32_t *)(t - (o)))
// The frame's caption height (the Win's +0x11c, or its border +0x118 when that is negative).
static int cf_cap(uint8_t *t) { return CW(0x11c) >= 0 ? CW(0x11c) : CW(0x118); }
// Where the row splitters' offsets count from: the client area's bottom less the caption.
static int cf_base(uint8_t *t) { return CW(0x158) - CW(0x150) - CW(0x148) + CW(0x140) - cf_cap(t); }
typedef void(THIS *gwu_fn)(void *, int, int, int, int, int);
typedef void(THIS *line_fn)(void *, int, int, int, int, int, int, int);
typedef void(THIS *v1_fn)(void *, int);
typedef void(THIS *v0_fn)(void *);
typedef void(THIS *spr2_fn)(void *, void *, int, int, int, int, int);
// The two updates after a splitter moved: the old row line and the old column line drawn over again.
static void cf_update(uint8_t *t) {
    CALL(0x5d55d0, gwu_fn)(cf_win(t), 0, at32(0x939fdc), CW(0x4c4), 1, 0);
    CALL(0x5d55d0, gwu_fn)(cf_win(t), at32(0x939fd8), 0, 1, -CW(0x4c8), 0);
}
// A column splitter's place from the mouse's x, kept within the frame.
static void cf_set_column(uint8_t *t, int32_t *p, int x) {
    *p = x - CW(0x118);
    int half = CS(0x28) / 2;
    if (*p < half) *p = half;
    int lim = CW(0x154) - CW(0x14c) - 2 * CW(0x118) - half;
    if (*p > lim) *p = lim;
}
// A row splitter's place from the mouse's y, kept within the frame.
static void cf_set_row(uint8_t *t, int32_t *p, int y) {
    *p = y - cf_base(t);
    int half = CS(0x50) / 2;
    if (*p < half) *p = half;
    int lim = CW(0x158) - CW(0x150) - CW(0x114) - cf_cap(t) - half;
    if (*p > lim) *p = lim;
}

// 0x50f680: the hit test: 1 (the client area) while a splitter is dragged, on the frame's button strip (0x26 wide),
// and on a splitter, else 0.
static int THIS cf_hit_test(uint8_t *t, int x, int y) {
    if (CS(0x14) == -1 || CS(0x10) == -1 || CS(0xc) == -1 || CS(0x8) == -1) return 1;
    int width = CW(0x154) - CW(0x14c);
    int32_t r[4] = {width - 0x5b, 0xe, width - 0x5b + 0x26, 0x1f};
    if (in_box_2(x, y, r)) return 1;
    if (x > width - CW(0x118)) {
        int base = cf_base(t), h = CS(0x50);
        if (y < base || y > CW(0x158) - CW(0x150) - cf_cap(t)) return 0;
        if (y >= base - h + CS(0xc) && y <= base + CS(0xc) + h) return 1;
        return y >= base - h + CS(0x8) && y <= base + CS(0x8) + h;
    }
    if (y <= CW(0x158) - CW(0x150) - cf_cap(t) || x < CW(0x118) || x > width - CW(0x118)) return 0;
    int w = CS(0x28), f = CW(0x118);
    if (x >= CS(0x14) - w + f && x <= CS(0x14) + f + w) return 1;
    return x >= CS(0x10) - w + f && x <= CS(0x10) + f + w;
}

// 0x50f960: the splitters' sprites drawn into the frame's Buffer: `which` 1 the two row splitters at the right edge,
// 2 the two column splitters at the bottom.
static void THIS cf_draw(uint8_t *t, uint8_t *buf, int which) {
    if (!buf) return;
    if (which == 1) {
        uint8_t *sp = t - 0x6c;
        int top = CW(0x158) - CW(0x150) - CW(0x148) - CW(0x114) + CW(0x140);
        CALL(0x5e4b4a, spr2_fn)(sp, buf, sp[8], *(int32_t *)(buf + 0x80) - *(int32_t *)(sp + 0x18),
                                top - CS(0x50) / 2 + CS(0xc) - cf_cap(t), 1, 1);
        top = CW(0x158) - CW(0x150) - CW(0x148) - CW(0x114) + CW(0x140);
        CALL(0x5e4b4a, spr2_fn)(sp, buf, sp[8], *(int32_t *)(buf + 0x80) - *(int32_t *)(sp + 0x18),
                                top - *(int32_t *)(sp + 0x1c) / 2 + CS(0x8) - cf_cap(t), 1, 1);
    } else if (which == 2) {
        uint8_t *sp = t - 0x40;
        CALL(0x5e4b4a, spr2_fn)(sp, buf, sp[8], CS(0x14) - CS(0x28) / 2 + CW(0x118), -(CS(0x24) + *(int32_t *)(buf + 0x84)),
                                1, 1);
        CALL(0x5e4b4a, spr2_fn)(sp, buf, sp[8], CS(0x10) - *(int32_t *)(sp + 0x18) / 2 + CW(0x118),
                                -(*(int32_t *)(sp + 0x1c) + *(int32_t *)(buf + 0x84)), 1, 1);
    }
}

// 0x50fb10: a press on the frame: the strip's first button minimizes the window and its second maximizes it; below the
// caption at the right edge the nearer row splitter, and at the bottom the nearer column splitter, is picked up (-1)
// and the mouse captured for the window (0x9b7ac0, with 0x9b7abc cleared), unless something has it already.
static void cf_capture(uint8_t *t) {
    if (at32(0x9b7ac0)) return;
    *(int32_t *)game_at(0x9b7abc) = 0;
    *(void **)game_at(0x9b7ac0) = cf_win(t);
}
static void THIS cf_left_down(uint8_t *t, int x, int y) {
    int width = CW(0x154) - CW(0x14c);
    int32_t r[4] = {width - 0x5b, 0xe, width - 0x5b + 0x11, 0x1f};
    if (in_box_2(x, y, r)) {
        CALL(0x5edeb0, v0_fn)(cf_win(t));
        return;
    }
    r[0] += 0x15, r[2] += 0x15;
    if (in_box_2(x, y, r)) {
        CALL(0x5ede60, v0_fn)(cf_win(t));
        return;
    }
    if (x > CW(0x154) - CW(0x118) - CW(0x14c)) {
        int d1 = y - cf_base(t) - CS(0xc), d2 = y - cf_base(t) - CS(0x8);
        if (d1 < 0) d1 = -d1;
        if (d2 < 0) d2 = -d2;
        if (d1 < d2) CS(0xc) = -1;
        else CS(0x8) = -1;
        cf_capture(t);
    }
    if (y <= CW(0x158) - CW(0x150) - cf_cap(t)) return;
    int d1 = x - CW(0x118) - CS(0x14), d2 = x - CW(0x118) - CS(0x10);
    if (d1 < 0) d1 = -d1;
    if (d2 < 0) d2 = -d2;
    if (d1 < d2) CS(0x14) = -1;
    else CS(0x10) = -1;
    cf_capture(t);
}

// 0x50fe70: the press let go: the capture released (and the Win's slot 0x10 told when the window held 0x9b7abc), the
// dragged splitter put where the mouse is (a column splitter takes precedence), the old lines drawn over, and each pair
// of splitters kept in order.
static void THIS cf_left_up(uint8_t *t, int x, int y) {
    uint8_t *win = cf_win(t);
    if (*(uint8_t **)game_at(0x9b7abc) == win) {
        *(int32_t *)game_at(0x9b7abc) = 0;
        vcall0(win, 0x10);
    }
    if (*(uint8_t **)game_at(0x9b7ac0) == win) *(int32_t *)game_at(0x9b7ac0) = 0;
    if (CS(0x14) == -1 || CS(0x10) == -1) {
        cf_set_column(t, CS(0x14) == -1 ? &CS(0x14) : &CS(0x10), x);
        cf_update(t);
    } else if (CS(0xc) == -1 || CS(0x8) == -1) {
        cf_set_row(t, CS(0xc) == -1 ? &CS(0xc) : &CS(0x8), y);
        cf_update(t);
    }
    if (CS(0xc) > CS(0x8)) CALL(0x628a50, fn2)((int)(intptr_t)&CS(0xc), (int)(intptr_t)&CS(0x8));
    if (CS(0x14) > CS(0x10)) CALL(0x628a50, fn2)((int)(intptr_t)&CS(0x14), (int)(intptr_t)&CS(0x10));
}

// 0x510110: the mouse moved while a splitter is dragged: the splitter is put where the mouse is just long enough to
// draw the frame's buffer again (2 the columns, 1 the rows) and set back to -1, then the old lines are drawn over and
// the new ones drawn (window lines) and remembered (0x939fd8 the column, 0x939fdc the row).
static void THIS cf_mouse_move(uint8_t *t, int x, int y) {
    uint8_t *win = cf_win(t);
    int col = x, row = x;
    if (CS(0x14) == -1 || CS(0x10) == -1) {
        int32_t *p = CS(0x14) == -1 ? &CS(0x14) : &CS(0x10);
        cf_set_column(t, p, x);
        col = *p, row = CS(0xc);
        CALL(0x5f4c30, v1_fn)(win, 2);
        *p = -1;
        CALL(0x5f4ca0, v1_fn)(win, 2);
    }
    if (CS(0xc) == -1 || CS(0x8) == -1) {
        int32_t *p = CS(0xc) == -1 ? &CS(0xc) : &CS(0x8);
        cf_set_row(t, p, y);
        col = CS(0x14), row = *p;
        CALL(0x5f4c30, v1_fn)(win, 1);
        *p = -1;
        CALL(0x5f4ca0, v1_fn)(win, 1);
    }
    if (CS(0x14) != -1 && CS(0x10) != -1 && CS(0xc) != -1 && CS(0x8) != -1) return;
    cf_update(t);
    CALL(0x5f2ac0, line_fn)(win, CW(0x4c4), row, 0, row, 0, 1, 0);
    CALL(0x5f2ac0, line_fn)(win, col, -CW(0x4c8), col, 0, 0, 1, 0);
    *(int32_t *)game_at(0x939fd8) = col;
    *(int32_t *)game_at(0x939fdc) = row;
}
#undef CW
#undef CS

// ---- More of the game logic's small functions ----

// 0x591e90: the owner (the low 3 bits of byte 5) of land square (x, y) when it is another faction than `f` with which
// `f` has a pact (bit 2) but no treaty (bit 1), else -1.
static int CDECL square_pact_owner(int x, int y, int f) {
    if (f <= 0) return -1;
    uint8_t *sq = square(x, y);
    if ((sq[0] & 0xe0) < 0x60) return -1;
    int o = sq[5] & 7;
    if (!o || o == f) return -1;
    int d = diplo_bits(f, o);
    return d & 1 || !(d & 2) ? -1 : o;
}
// 0x5b61a0: 1 for a unit whose design has ability 0x40 or 4, or with bit 0x400 of its flags; 2 for one (but design
// 0x13) on a square marked 0x20 at byte 8 with altitude 0x40 or more; else 0.
static int CDECL veh_cover_kind(int v) {
    uint8_t *u = veh_rec(v);
    if (CALL(0x5bf1f0, fn2)(*(int16_t *)(u + 0xa), 0x40) || CALL(0x5bf1f0, fn2)(*(int16_t *)(u + 0xa), 4)) return 1;
    if (*(uint16_t *)(u + 8) & 0x400) return 1;
    uint8_t *sq = square(*(int16_t *)u, *(int16_t *)(u + 2));
    if (sq[8] & 0x20 && (sq[0] & 0xe0) >= 0x40 && *(int16_t *)(u + 0xa) != 0x13) return 2;
    return 0;
}
// 0x5a6510: the neighbour (0..8 of the offsets at 0x66ef50/0x66ef74) lying in the direction of (dx, dy), compared by
// sign only, or -1.
static int sign_of(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
static int CDECL direction_of(int dx, int dy) {
    for (int k = 0; k < 9; k++)
        if (sign_of(ring_dx(k)) == sign_of(dx) && sign_of(ring_dy(k)) == sign_of(dy)) return k;
    return -1;
}
// 0x5b5e10: a unit's state tidied: bits 0x2000200 cleared when both are set and byte 0x13 is under byte 0x12, bits
// 0x1000200 when both are set, bit 0x4000 always, and order 0x18 (byte 0x11) cleared.
static void CDECL veh_state_tidy(int v) {
    uint8_t *u = veh_rec(v);
    uint32_t *s = (uint32_t *)(u + 4);
    if ((*s & 0x2000200) == 0x2000200 && u[0x13] < u[0x12]) *s &= 0xfdfffdffu;
    if ((*s & 0x1000200) == 0x1000200) *s &= 0xfefffdffu;
    *s &= ~0x4000u;
    if (u[0x11] == 0x18) u[0x11] = 0;
}
// 0x59e950: the three preference words (0x9a6490..) set back from the copies at 0x94b464.
static void CDECL prefs_words_restore(void) {
    int32_t a = at32(0x94b464), b = at32(0x94b468), c = at32(0x94b46c);
    *(int32_t *)game_at(0x9a6490) = a, *(int32_t *)game_at(0x9a6494) = b, *(int32_t *)game_at(0x9a6498) = c;
}
// 0x51e6f0: "<n> <text>" to the debug log (0x6263f0) with the number as its value.
static void CDECL log_numbered(const char *text, int n) {
    char line[0x100], num[0x50];
    line[0] = 0;
    snprintf(num, sizeof num, "%d", n);
    strcat(line, num), strcat(line, TXT(0x682820)), strcat(line, text);
    CALL(0x6263f0, fn4)((int)(intptr_t)line, n, 0, 0);
}
// 0x54dc90: the spare map window 0x834d70 reset, centred on a base and pointed at it, and the window 0x856dc0 told.
static void CDECL base_window_focus(int b) {
    typedef void(THIS * m0)(void *);
    typedef void(THIS * m3)(void *, int, int, int);
    void *w = game_at(0x834d70);
    CALL(0x48af20, m0)(w);
    CALL(0x48b8e0, m3)(w, *(int16_t *)base_rec(b), *(int16_t *)(base_rec(b) + 2), 0);
    CALL(0x48ae90, m3)(w, b, b, 0);
    CALL(0x48af30, m0)(game_at(0x856dc0));
}
// 0x58fb70: a text's case changed in place by the user32 call in import slot 0x66931c: mode 0 nothing, 1 its first
// letter only, anything else the whole text.
static char *CDECL text_case(char *s, int mode) {
    typedef char *(STD * case_fn)(char *);
    case_fn change = *(case_fn *)game_at(0x66931c);
    if (!mode) return s;
    if (mode == 1) {
        char one[2] = {s[0], 0};
        change(one);
        s[0] = one[0];
        return s;
    }
    change(s);
    return s;
}
// 0x590e90: the map's two blocks freed at the end (0x94a30c, 0x94a310).
static void CDECL map_blocks_free(void) {
    typedef void(CDECL * free_fn)(void *);
    if (*(void **)game_at(0x94a30c)) CALL(0x644ef2, free_fn)(*(void **)game_at(0x94a30c));
    if (*(void **)game_at(0x94a310)) CALL(0x644ef2, free_fn)(*(void **)game_at(0x94a310));
    *(void **)game_at(0x94a30c) = NULL, *(void **)game_at(0x94a310) = NULL;
}
// 0x59a2d0 and 0x59a1c0: the path finder's three tables freed and cleared (an object's, and the global one at
// 0x945b00 at the end, which 0x59a1b0 registers with atexit).
static void THIS path_tables_free(void **t) {
    typedef void(CDECL * free_fn)(void *);
    for (int i = 0; i < 3; i++)
        if (t[i]) CALL(0x644ef2, free_fn)(t[i]);
    t[0] = NULL, t[2] = NULL, t[1] = NULL;
}
static void CDECL path_static_close(void) { path_tables_free((void **)game_at(0x945b00)); }
static int CDECL path_static_init(void) {
    return CALL(0x645398, int(CDECL *)(void *))(game_at(0x59a1c0));
}
// 0x58f430: at the end, the Console's timers stopped, the string tables' labels freed and the global Text closed.
static int CDECL strings_close_all(void) {
    CALL(0x50f440, void(CDECL *)(void))();
    CALL(0x6169d0, void(CDECL *)(void))();
    return CALL(0x616950, int(THIS *)(void *))(game_at(0x9b90d8));
}
// 0x50f440: the Console's three timers stopped (Time's close).
static void CDECL console_stop_timers(void) {
    typedef void(THIS * m0)(void *);
    CALL(0x616780, m0)(game_at(0x939eb0));
    CALL(0x616780, m0)(game_at(0x915688));
    CALL(0x616780, m0)(game_at(0x915658));
}
// 0x51f2c0: one pass of the base screen's modal pump: the network daemon's pump in a network game, else wait_task.
static int CDECL modal_pump(void) {
    if (at32(0x93f660)) return CALL(0x530360, int(THIS *)(void *))(game_at(0x93cd90));
    return CALL(0x5fc700, int(CDECL *)(void))();
}
// 0x50dd90: a pause of `ms` milliseconds of timeGetTime, the drawing and non-input tasks run at least once.
static void CDECL clock_wait(int ms) {
    typedef uint32_t(STD * time_fn)(void);
    uint32_t start = (*(time_fn *)game_at(0x669368))();
    do {
        CALL(0x5fcbb0, void(CDECL *)(void))();
        CALL(0x5fca30, void(CDECL *)(void))();
    } while ((*(time_fn *)game_at(0x669368))() - start < (uint32_t)ms);
}
// 0x538ec0: a list's remove_all: each node's item handed to the list's slot 4 and deleted (its slot 8 with 1), the
// node deleted through its virtual base, and the count, head and current cleared.
static void vbase_delete(void *o) {
    uint8_t *b = (uint8_t *)o + *(int32_t *)(*(uint8_t **)o + 4);
    ((void(THIS *)(void *, int))(*(void ***)b)[0])(b, 1);
}
static void THIS list_remove_all(uint8_t *l) {
    if (!*(void **)(l + 8)) return;
    for (int i = 0; i < *(int32_t *)(l + 0x10); i++) {
        uint8_t *node = *(uint8_t **)(l + 8);
        *(void **)(l + 0xc) = *(void **)(node + 0xc);
        void *item = *(void **)(node + 8);
        ((void(THIS *)(void *, void *))(*(void ***)l)[1])(l, item);
        if (item) ((void(THIS *)(void *, int))(*(void ***)item)[2])(item, 1);
        *(void **)(*(uint8_t **)(l + 8) + 8) = NULL;
        if (*(void **)(l + 8)) vbase_delete(*(void **)(l + 8));
        *(void **)(l + 8) = *(void **)(l + 0xc);
    }
    *(void **)(l + 8) = NULL, *(int32_t *)(l + 0x14) = 0, *(int32_t *)(l + 0x10) = 0;
}
// 0x51e480: faction `q`'s e-mail queue (0x30 bytes each from 0x93a7b0) emptied the same way, its items deleted
// through their virtual base, and its words at 0x93a96c and 0x93a98c cleared.
static void CDECL mail_queue_clear(int q) {
    uint8_t *l = (uint8_t *)game_at(0x93a7b0 + 0x30 * q);
    if (*(void **)(l + 8)) {
        for (int i = 0; i < *(int32_t *)(l + 0x10); i++) {
            uint8_t *node = *(uint8_t **)(l + 8);
            *(void **)(l + 0xc) = *(void **)(node + 0xc);
            void *item = *(void **)(node + 8);
            ((void(THIS *)(void *, void *))(*(void ***)l)[1])(l, item);
            if (item) vbase_delete(item);
            *(void **)(*(uint8_t **)(l + 8) + 8) = NULL;
            if (*(void **)(l + 8)) vbase_delete(*(void **)(l + 8));
            *(void **)(l + 8) = *(void **)(l + 0xc);
        }
        *(void **)(l + 8) = NULL, *(int32_t *)(l + 0x14) = 0, *(int32_t *)(l + 0x10) = 0;
    }
    *(int32_t *)(l + 0x14) = 0, *(int32_t *)(l + 0x18) = 0;
    *(int32_t *)game_at(0x93a98c + 4 * q) = 0, *(int32_t *)game_at(0x93a96c + 4 * q) = 0;
}

// 0x516da0: the Console's governor directives for every base of the player (in a game where the player is human and
// the Console's +0x23be8 is set, outside 0x93a938's state): the player picks one (x_pop_5, 0..5); 5 first opens the
// governor popup for the player's first base, which can cancel. With the diplomacy lock (net_diplo_lock 0x32) held, each
// base of the player adds the directive's name to the text buffer, and the governor bits (+0x38) are set on the current
// base (0x90ea30, not the base of the loop: the original's quirk): 0 clears 0x80000000 and 0x0f000000, 1..4 set
// 0x80000000 and one of 0x01000000..0x08000000, 5 copies the faction's default (+0x1d0 of the Console's faction's
// record). The notice GOVERNORCONTROLDONE follows.
static void THIS governor_directives(uint8_t *con) {
    int player = at32(0x939284);
    if (at32(0x93a938) || !*(int32_t *)(con + 0x23be8) || !(at8(0x9a64e8) & (uint8_t)(1u << (player & 31)))) return;
    int choice = CALL(0x5bf3f0, fn3)((int)(intptr_t)TXT(0x68aa24), 0x40, 0);
    if (choice < 0) return;
    int n = at32(0x9a64cc), first;
    for (first = 0; first < n && base_rec(first)[4] != player; first++) {
    }
    if (first >= n) return;
    if (choice == 5) {
        CALL(0x4e39d0, int(CDECL *)(int))(first);
        if (((int(THIS *)(void *, int))game_at(0x419a90))(game_at(0x6a7628), 1)) return;
    }
    if (CALL(0x539820, int(CDECL *)(int))(0x32)) return;
    strbuf()[0] = 0;
    static const int labels[] = {0x824, 0x828, 0x82c, 0x830};
    for (int j = 0; j < at32(0x9a64cc); j++) {
        if (base_rec(j)[4] != at32(0x939284) || (unsigned)choice > 5) continue;
        int32_t *gov = (int32_t *)(*(uint8_t **)game_at(0x90ea30) + 0x38);
        int label;
        if (choice == 0) {
            *gov &= 0x7fffffff, *gov &= 0xf0ffffff;
            label = 0xaf8;
        } else if (choice < 5) {
            *gov |= (int32_t)0x80000000u, *gov &= 0xf0ffffff;
            *gov |= 0x1000000 << (choice - 1);
            label = labels[choice - 1];
        } else {
            *gov = at32(0x96cbb0 + 0x20cc * *(int32_t *)(con + 0x23bd4));
            label = 0xafc;
        }
        strcat(strbuf(), sget((*(int32_t **)game_at(0x9b90f8))[label / 4]));
    }
    PARSE_SAYS(0, strbuf());
    CALL(0x47a890, netmsg_fn)(game_at(0x805338), TXT(0x68aa34), 5000, 0, NULL);
    CALL(0x5398c0, void(CDECL *)(void))();
}

// 0x59db20 and 0x59db30: the constant defaults of the announcements' word and of the rules (prefs.c builds the same
// numbers into its defaults' texts).
static int CDECL prefs_const_warn(void) { return 0x3c3a9; }
static int CDECL prefs_const_rules(void) { return 0x1a0e; }
// 0x59d3a0: a popup's init with no flags and no arena (thiscall: `this` is handed on in ecx).
static int THIS pop_init_plain(void *p) { return ((int(THIS *)(void *, int, int))game_at(0x6015b0))(p, 0, 0); }
// 0x5abd10: the newest autosave's file removed (the CRT's remove of the name at 0x690f64).
static void CDECL autosave_remove_newest(void) { ((int(CDECL *)(const char *))game_at(0x646950))(TXT(0x690f64)); }

// The Console's Win part's virtual-table thunks that console.c leaves (0x51de30..0x51df40, 0x51dde0, 0x51df50,
// 0x51df70) and the deleting destructors' thunks of the scenario editor's window (0x4e23f0) and the replay (0x5ae0e0):
// each takes its object back from the part it was given, by the displacement word before the part (and on to the MapWin
// part by 0x2328 less for a MapWin method) or by a fixed 0x444, and jumps to the method, here called at its game address.
static uint8_t *th_back(void *p) { return (uint8_t *)p - *(int32_t *)((uint8_t *)p - 4); }
#define THK0(name, target, adj) \
    static int THIS name(void *p) { return ((int(THIS *)(void *))game_at(target))(th_back(p) - (adj)); }
#define THK1(name, target, adj) \
    static int THIS name(void *p, int a) { return ((int(THIS *)(void *, int))game_at(target))(th_back(p) - (adj), a); }
#define THK2(name, target, adj)                                                                                  \
    static int THIS name(void *p, int a, int b) {                                                                \
        return ((int(THIS *)(void *, int, int))game_at(target))(th_back(p) - (adj), a, b);                      \
    }
THK2(th_go_reset, 0x46eb90, 0x2328)     // 0x51de30, slot 0x10
THK0(th_on_redraw, 0x46b1d0, 0x2328)       // 0x51de40
THK2(th_resize, 0x46fa00, 0x2328)       // 0x51de50
THK0(th_sys_close, 0x51d7c0, 0)         // 0x51de60
THK2(th_left_click, 0x46eba0, 0x2328)   // 0x51de80
THK2(th_on_left_down, 0x46ed30, 0x2328)    // 0x51de90
THK2(th_left_up, 0x46eff0, 0x2328)      // 0x51dea0
THK2(th_right_click, 0x46ebe0, 0x2328)  // 0x51deb0
THK2(th_on_right_down, 0x46ec10, 0x2328)   // 0x51dec0
THK2(th_double, 0x46ebd0, 0x2328)       // 0x51dee0
THK2(th_nc_move, 0x510110, 0)           // 0x51def0
THK2(th_nc_down, 0x50fb10, 0)           // 0x51df00
THK2(th_nc_up, 0x50fe70, 0)             // 0x51df10
THK1(th_button, 0x46f8c0, 0x2328)       // 0x51df20
THK2(th_post_redraw, 0x50f960, 0)       // 0x51df30
THK2(th_hit_test, 0x50f680, 0)          // 0x51df40
THK1(th_delete, 0x51ddf0, 0)            // 0x51dde0
static int THIS th_delete_2(void *p, int a) {  // 0x51df50: by the word 0x448 before the part, then 0x444
    uint8_t *q = (uint8_t *)p - *(int32_t *)((uint8_t *)p - 0x448) - 0x444;
    return ((int(THIS *)(void *, int))game_at(0x51ddf0))(q, a);
}
static int THIS th_delete_3(void *p, int a) { return ((int(THIS *)(void *, int))game_at(0x51dc90))((uint8_t *)p - 0x444, a); }
static int THIS th_ed_delete(void *p, int a) { return ((int(THIS *)(void *, int))game_at(0x4e23c0))((uint8_t *)p - 0x444, a); }
static int THIS th_replay_delete(void *p, int a) { return ((int(THIS *)(void *, int))game_at(0x5ae0b0))((uint8_t *)p - 0x444, a); }

// The replay's markers (0x200 of 12 bytes from +0xa20: x, or -1 for a free one, y, faction), which nothing calls (the
// timer's step inlines them): 0x5ad470 adds one in the first free slot (none when all are taken), 0x5ad4c0 sets the
// faction of the first on the square and 0x5ad500 frees it (all three words -1). And three input slots that stop the
// window (its slot 0xe8): the left click (0x5ad3b0), the right click (0x5ad3c0) and the key (0x5ad440, which answers 1).
static void THIS replay_mark_add(uint8_t *w, int x, int y, int f) {
    for (int i = 0; i < 0x200; i++) {
        int32_t *m = (int32_t *)(w + 0xa20 + 12 * i);
        if (m[0] < 0) {
            m[0] = x, m[1] = y, m[2] = f;
            return;
        }
    }
}
static void THIS replay_mark_faction(uint8_t *w, int x, int y, int f) {
    for (int i = 0; i < 0x200; i++) {
        int32_t *m = (int32_t *)(w + 0xa20 + 12 * i);
        if (m[0] == x && m[1] == y) {
            m[2] = f;
            return;
        }
    }
}
static void THIS replay_mark_remove(uint8_t *w, int x, int y, int unused) {
    (void)unused;
    for (int i = 0; i < 0x200; i++) {
        int32_t *m = (int32_t *)(w + 0xa20 + 12 * i);
        if (m[0] == x && m[1] == y) {
            m[2] = -1, m[1] = -1, m[0] = -1;
            return;
        }
    }
}
static void replay_stop(uint8_t *w) { ((void(THIS *)(void *))(*(void ***)w)[0xe8 / 4])(w); }
static void THIS replay_left_click(uint8_t *w, int x, int y) { (void)x, (void)y, replay_stop(w); }
static void THIS replay_right_click(uint8_t *w, int x, int y) { (void)x, (void)y, replay_stop(w); }
static int THIS replay_key(uint8_t *w, int ch, int key) { (void)ch, (void)key, replay_stop(w); return 1; }

// 0x52db40 (a static initializer with no atexit record, run from the CRT's table at 0x682638): five bytes of each of the
// NetDaemon's eight player records (0x19c apart from 0x93e99c) set to -1, 0, 0, -1, 2.
static void CDECL net_records_init(void) {
    for (int i = 0; i < 8; i++) {
        uint8_t *r = (uint8_t *)game_at(0x93e99c + 0x19c * i);
        r[0] = 0xff, r[1] = 0, r[2] = 0, r[3] = 0xff, r[4] = 2;
    }
}
// 0x559290: the label font cache's constructor: three fonts (0x28 bytes each, their constructor 0x618ea0 and destructor
// 0x618ee0, through the runtime's vector constructor iterator), and three entries of size -999, font 0 and age 0, 1, 2.
static void *THIS fontcache_ctor(uint8_t *c) {
    ((void(STD *)(void *, int, int, uint32_t, uint32_t))game_at(0x6457c2))(c, 0x28, 3, 0x618ea0, 0x618ee0);
    for (int i = 0; i < 3; i++) *(int32_t *)(c + 0x78 + 4 * i) = -999, *(int32_t *)(c + 0x84 + 4 * i) = 0, *(int32_t *)(c + 0x90 + 4 * i) = i;
    return c;
}

// 0x52a9b0 (no caller): whether DirectPlay's registration of the game says "Complete" = "Yes" (the key 0x68be94 under
// HKEY_LOCAL_MACHINE, a value of at most 10 bytes, compared by the runtime's 0x64fd20).
static int CDECL dplay_registered(void) {
    typedef long(STD * open_fn)(uint32_t, const char *, uint32_t, uint32_t, uint32_t *);
    typedef long(STD * query_fn)(uint32_t, const char *, uint32_t *, uint32_t *, char *, uint32_t *);
    typedef long(STD * close_fn)(uint32_t);
    uint32_t key, type, size = 10;
    char value[16];
    if ((*(open_fn *)game_at(0x66900c))(0x80000002, TXT(0x68be94), 0, 0, &key)) return 0;
    int yes = 0;
    if (!(*(query_fn *)game_at(0x669000))(key, TXT(0x68bedc), 0, &type, value, &size) &&
        !CALL(0x64fd20, int(CDECL *)(const char *, const char *))(value, TXT(0x68bee8)))
        yes = 1;
    (*(close_fn *)game_at(0x669010))(key);
    return yes;
}
// 0x58f250, system_close (the end of run_game): the sound shut down; the input window made the Console's Win part and the
// title window (0x945824) deleted (splash_close, inlined); the design workshop, the debug window and the Console closed;
// the path finder's tables and the map's blocks freed; and the seven spare map windows (0x7d3c40..0x7d3c5b) deleted
// through their virtual bases and cleared.
static void CDECL system_close(void) {
    CALL(0x4c5d90, void(CDECL *)(void))();
    *(uint32_t *)game_at(0x9b8dd0) = (uint32_t)(uintptr_t)game_at(0x9156b0) + (uint32_t)(*(int32_t **)game_at(0x9156b0))[1];
    void **title = (void **)game_at(0x945824);
    if (*title) {
        void *o = *title;
        ((void(THIS *)(void *, int))(*(void ***)o)[0])(o, 1);
        *title = NULL;
    }
    ((void(THIS *)(void *))game_at(0x43c1a0))(game_at(0x71f2b0));
    ((void(THIS *)(void *))game_at(0x5c98e0))(game_at(0x9b22f0));
    ((void(THIS *)(void *))game_at(0x51d7d0))(game_at(0x9156b0));
    ((void(THIS *)(void *))game_at(0x59a2d0))(game_at(0x945b00));
    CALL(0x590e90, void(CDECL *)(void))();
    for (uint8_t **m = (uint8_t **)game_at(0x7d3c40); m < (uint8_t **)game_at(0x7d3c5c); m++)
        if (*m) {
            uint8_t *b = *m + (*(int32_t **)*m)[1];
            ((void(THIS *)(void *, int))(*(void ***)b)[0])(b, 1);
            *m = NULL;
        }
}

// 0x5be2a0 (no caller): a tech's picture (its Sprite, 44 bytes apart from 0x759e28) drawn into a window's Buffer (+0x444,
// none for no window) with the Sprite's key colour; flag 1 moves it right by 217/den of the picture scale (num/den at
// 0x691e6c/0x691e70; 108 when unset), and it is centred in `h` by its height (215 at the scale, 107 when unset). The draw
// scale words 0x696d18/0x696d1c hold the picture scale (8/16 when unset) through the draw and are 1 after. Techs from 0x59
// on draw nothing.
static void CDECL tech_picture(uint8_t *win, int tech, int flags, int x, int y, int h) {
    if (tech >= 0x59) return;
    int num = at32(0x691e6c), den = at32(0x691e70);
    if (flags & 1) x += num > 0 ? 217 * num / den : 0x6c;
    int ph = num > 0 ? 215 * num / den : 0x6b;
    y += (h - ph) / 2;
    *(int32_t *)game_at(0x696d18) = num > 0 ? num : 8;
    *(int32_t *)game_at(0x696d1c) = num > 0 ? den : 16;
    uint8_t *spr = (uint8_t *)game_at(0x759e28 + 44 * tech);
    ((int(THIS *)(void *, void *, int, int, int))game_at(0x5e4b9a))(spr, win ? win + 0x444 : NULL, spr[8], x, y);
    *(int32_t *)game_at(0x696d18) = 1, *(int32_t *)game_at(0x696d1c) = 1;
}

// 0x58f4f0 (no caller): a faction's noun (its rules record's +0x304) put through the parser as "$<" gender number ":" noun
// ">" (gender M, F or N for 0..2, number 1 or 2 for 0..1; a negative one takes the parser's current word, 0x9bbfec for the
// gender and 0x9bbff0 for the number) and appended to `out`.
static void CDECL faction_noun(char *out, int faction, int plural, int gender) {
    char code[0x100], parsed[0x100];
    if (plural < 0) plural = at32(0x9bbff0);
    if (gender < 0) gender = at32(0x9bbfec);
    strcpy(code, "$<");
    if (gender == 0) strcat(code, "M");
    else if (gender == 1) strcat(code, "F");
    else if (gender == 2) strcat(code, "N");
    if (plural == 0) strcat(code, "1");
    else if (plural == 1) strcat(code, "2");
    strcat(code, ":");
    strcat(code, (const char *)game_at(0x946d54 + 0x59c * faction));
    strcat(code, ">");
    CALL(0x625880, int(CDECL *)(char *, char *))(code, parsed);
    strcat(out, parsed);
}

// ---- Destructors and the Console's static initializers ----
//
// The Console's (0x51d9f0 for its Win part, 0x51ddf0 deleting), its menu bar's (0x51dc10, 0x51dc90), the replay's
// (0x5adf10, 0x5ae0b0) and an editor dialog's (0x4e2240, 0x4e23c0) destructors run only at exit or never: each puts
// back its classes' virtual tables and takes its members apart in the original's order, by their own destructors at
// their game addresses. The sweep runs them on scratch objects with every member destructor recorded.
typedef int(THIS *t0_fn)(void *);
typedef int(THIS *t1_fn)(void *, int);
typedef int(STD *vecd_fn)(void *, int, int, uint32_t);
static void vec_dtor(void *a, int size, int n, uint32_t dtor) { CALL(0x6456e4, vecd_fn)(a, size, n, dtor); }
static void game_delete(void *p) { CALL(0x64557f, void (*)(void *))(p); }
// A virtual base's table pointer reset: the derived object at `base` keeps its virtual base's offset at +4 of the
// table its first word points to; the base's two tables go back to `vt` and `vt2` (at +0x444) and the word before it to
// the offset back to the derived object less `back`. Each step reads the offset again, as the original does.
static void vbase_reset(uint8_t *base, uint32_t vt, uint32_t vt2, int back) {
    *(uint32_t *)(base + *(int32_t *)(*(uint8_t **)base + 4)) = vt;
    *(uint32_t *)(base + *(int32_t *)(*(uint8_t **)base + 4) + 0x444) = vt2;
    int off = *(int32_t *)(*(uint8_t **)base + 4);
    *(int32_t *)(base + off - 4) = off - back;
}
// The menu bar's members: three 0x2c-byte items, its sprite, its Buffer and its Menu base.
static void THIS menubar_dtor(uint8_t *m) {
    vec_dtor(m + 0x1118, 0x2c, 3, 0x406850);
    CALL(0x5e3820, t0_fn)(m + 0x10ec);
    CALL(0x5d7410, t0_fn)(m + 0xb64);
    CALL(0x5fad00, t0_fn)(m);
}
// 0x51dc90: the menu bar's deleting destructor.
static void *THIS menubar_delete(uint8_t *m, int flags) {
    CALL(0x51dc10, t0_fn)(m);
    if (flags & 1) game_delete(m);
    return m;
}
// The map window part shared by the Console and the replay (`q` is its Win part, 0x21a6c past the object): its
// tables, the map's clear, its four tile-set Buffers and fonts, the three Buffers and the polygon records.
static void mapwin_members_dtor(uint8_t *q) {
    uint8_t *b = q - 0x21a6c;
    vbase_reset(b, 0x66a57c, 0x66a574, 0x21a6c);
    CALL(0x462870, t1_fn)(b, 0);
    vec_dtor(q - 0x2b18, 0xabc, 4, 0x625310);
    CALL(0x618ee0, t0_fn)(q - 0x2b4c);
    CALL(0x618ee0, t0_fn)(q - 0x2b78);
    CALL(0x618ee0, t0_fn)(q - 0x2ba4);
    CALL(0x5d7410, t0_fn)(q - 0x3134);
    CALL(0x5d7410, t0_fn)(q - 0x36bc);
    CALL(0x5d7410, t0_fn)(q - 0x3c44);
    CALL(0x6252b0, t0_fn)(q - 0x3f60);
    vec_dtor(q - 0x210e0, 0x260, 0xc4, 0x6252b0);
    vec_dtor(q - 0x21a60, 0x260, 4, 0x6252b0);
}
// 0x51d9f0: the Console's destructor, `this` its Win part (0x23d94 in): its tables, its timers' stop (0x51d7d0), the
// splitters' two sprites, the menu bar (inlined), a Time, a Buffer, the panel window, then the map window part.
static void THIS console_dtor(uint8_t *p) {
    uint8_t *base = p - 0x23d94;
    vbase_reset(base, 0x66ec18, 0x66ec10, 0x23d94);
    CALL(0x51d7d0, t0_fn)(base);
    CALL(0x5e3820, t0_fn)(p - 0x40);
    CALL(0x5e3820, t0_fn)(p - 0x6c);
    menubar_dtor(p - 0x1368);
    CALL(0x616200, t0_fn)(p - 0x1390);
    CALL(0x5d7410, t0_fn)(p - 0x1918);
    CALL(0x5d4dd0, t0_fn)(p - 0x232c);
    mapwin_members_dtor(p - 0x2328);
}
// 0x51ddf0: the Console's deleting destructor, from its Win part; the answer is the whole object.
static void *THIS console_delete(uint8_t *p, int flags) {
    uint8_t *base = p - 0x23d94;
    CALL(0x51d9f0, t0_fn)(p);
    CALL(0x5d4dd0, t0_fn)(p);
    if (flags & 1) game_delete(base);
    return base;
}
// 0x5adf10: the replay window's destructor: its Time, its button, the map window part and the two Win bases.
static void THIS replay_dtor(uint8_t *p) {
    CALL(0x616200, t0_fn)(p + 0x252ec);
    uint8_t *w = p + 0x247a0;
    *(uint32_t *)w = 0x669754, *(uint32_t *)(w + 0x444) = 0x66974c;
    CALL(0x607da0, t0_fn)(w);
    CALL(0x607040, t0_fn)(w);
    uint8_t *q = p + 0x23d8c;
    mapwin_members_dtor(q);
    CALL(0x5d4dd0, t0_fn)(q);
    CALL(0x5d4dd0, t0_fn)(p);
}
static void *THIS replay_delete(uint8_t *p, int flags) {
    CALL(0x5adf10, t0_fn)(p);
    if (flags & 1) game_delete(p);
    return p;
}
// 0x4e2240: an editor dialog's destructor (0x4dbb2b): five buttons (their tables put back, closed, destroyed), a
// check box group and its dialog, a list box and its dialog, a font and the window.
static void THIS editor_dialog_dtor(uint8_t *p) {
    static const int buttons[] = {0x4df8, 0x42ac, 0x3760, 0x2c14, 0x20c8};
    for (int k = 0; k < 5; k++) {
        uint8_t *w = p + buttons[k];
        *(uint32_t *)w = 0x669754, *(uint32_t *)(w + 0x444) = 0x66974c;
        CALL(0x607da0, t0_fn)(w);
        CALL(0x607040, t0_fn)(w);
    }
    CALL(0x60e740, t0_fn)(p + 0x15bc);
    CALL(0x608e10, t0_fn)(p + 0x1fd4);
    CALL(0x5d4dd0, t0_fn)(p + 0x15bc);
    CALL(0x609ec0, t0_fn)(p + 0xa94);
    CALL(0x608e10, t0_fn)(p + 0x14ac);
    CALL(0x5d4dd0, t0_fn)(p + 0xa94);
    CALL(0x618ee0, t0_fn)(p + 0xa24);
    CALL(0x5d4dd0, t0_fn)(p);
}
static void *THIS editor_dialog_delete(uint8_t *p, int flags) {
    CALL(0x4e2240, t0_fn)(p);
    if (flags & 1) game_delete(p);
    return p;
}
// 0x50e850: the Console's static initializer (its constructor with 1, and its destructor 0x50e870 for exit).
static void console_static_init(void) {
    CALL(0x50f460, t1_fn)(game_at(0x9156b0), 1);
    CALL(0x645398, int (*)(uint32_t))(0x50e870);
}
static void console_static_exit(void) {
    CALL(0x51d9f0, t0_fn)(game_at(0x939444));
    CALL(0x5d4dd0, t0_fn)(game_at(0x939444));
}
// 0x50e9b0: the Console's five Time objects made (with 0x50e9f0 for exit, which closes them in the other order).
static const uint32_t console_times[5] = {0x915688, 0x939eb0, 0x915658, 0x939e60, 0x915628};
static void console_times_init(void) {
    for (int k = 0; k < 5; k++) CALL(0x6161d0, t0_fn)(game_at(console_times[k]));
    CALL(0x645398, int (*)(uint32_t))(0x50e9f0);
}
static void console_times_exit(void) {
    for (int k = 4; k >= 0; k--) CALL(0x616200, t0_fn)(game_at(console_times[k]));
}
// 0x589750: a setter of the word at +0xa34 (nothing calls it).
static void THIS set_word_a34(uint8_t *p, int v) { *(int32_t *)(p + 0xa34) = v; }
// 0x50ea30: two words cleared.
static void THIS pair_clear(int32_t *p) { p[0] = 0, p[1] = 0; }
// 0x50e890: a debugging timer callback (set by 0x517987): every 101st tick, with no modal window up and view flag 2,
// the Console's 0x5169f0; then a random key (WM_KEYDOWN and WM_KEYUP) or a click at a random place (the cursor moved
// there, WM_LBUTTONDOWN and WM_LBUTTONUP) posted to the game's window.
typedef int(STD *post_fn)(uint32_t, uint32_t, uint32_t, uint32_t);
typedef int(STD *setpos_fn)(int, int);
static void monkey_tick(void) {
    int32_t *count = (int32_t *)game_at(0x939fd0);
    if (++*count > 100 && !at32(0x9b7ae4) && *(uint8_t *)game_at(0x9a64c0) & 2) {
        CALL(0x5169f0, t0_fn)(game_at(0x9156b0));
        *count = 0;
    }
    int (*range)(int, int) = CALL(0x625810, int (*)(int, int));
    if (range(0, 2)) {
        int key = (int8_t)range(0, 0xff);
        post_fn post = *(post_fn *)game_at(0x669314);
        post(at32(0x9b7b28), 0x100, key, 0);
        post(at32(0x9b7b28), 0x101, key, 0);
        return;
    }
    int x = range(0, at32(0x9b7b1c)), y = range(0, at32(0x9b7b20));
    (*(setpos_fn *)game_at(0x669310))(x, y);
    uint32_t lp = ((uint32_t)(y & 0xff) << 8 & 0xffff) | (x & 0xff);
    post_fn post = *(post_fn *)game_at(0x669314);
    post(at32(0x9b7b28), 0x201, 0, lp);
    post(at32(0x9b7b28), 0x202, 0, lp);
}

struct call_rec {
    uint32_t fn, self, arg[5];
    char text[2][32];
};
static struct call_rec rec_log[2][32];
static int rec_n[2], rec_side = -1;
static pthread_t rec_thread;

static int recording(void) { return rec_side >= 0 && pthread_equal(pthread_self(), rec_thread); }
// A check that needs a mocked call's answer sets it here (the function's address and the answer).
static uint32_t ans_fn[4];
static int ans_val[4];
static int rec_add(uint32_t fn, const void *self, int n, const uint32_t *a, const char *t0, const char *t1) {
    if (rec_n[rec_side] >= 32) return 0;
    struct call_rec *r = &rec_log[rec_side][rec_n[rec_side]++];
    memset(r, 0, sizeof *r);
    r->fn = fn, r->self = (uint32_t)(uintptr_t)self;
    for (int i = 0; i < n; i++) r->arg[i] = a[i];
    if (t0) strncpy(r->text[0], t0, sizeof r->text[0] - 1);
    if (t1) strncpy(r->text[1], t1, sizeof r->text[1] - 1);
    for (int k = 0; k < 4; k++)
        if (ans_fn[k] == fn) return ans_val[k];
    return 0x5a00 + rec_n[rec_side];
}
#define U(x) ((uint32_t)(uintptr_t)(x))
static void rec_dump(void) {
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < rec_n[s]; i++) {
            struct call_rec *r = &rec_log[s][i];
            fprintf(stderr, "chiron: helpers %s %d: %x %x %x %x %x %x %x [%s] [%s]\n", s ? "ours" : "orig", i, r->fn, r->self,
                    r->arg[0], r->arg[1], r->arg[2], r->arg[3], r->arg[4], r->text[0], r->text[1]);
        }
}

// Made-up kind functions for the class's checks, four of each so that a call through the wrong entry is seen.
#define FAKE_OPEN(k) \
    static void CDECL fake_open_##k(int a) { if (recording()) rec_add(0xf00 + k, NULL, 1, (uint32_t[]){U(a)}, NULL, NULL); }
#define FAKE_NAME(k)                                                                                               \
    static void CDECL fake_name_##k(int a, int b, int c) {                                                         \
        if (recording()) rec_add(0xf10 + k, NULL, 3, (uint32_t[]){U(a), U(b), U(c)}, NULL, NULL);                \
    }
FAKE_OPEN(0) FAKE_OPEN(1) FAKE_OPEN(2) FAKE_OPEN(3)
FAKE_NAME(0) FAKE_NAME(1) FAKE_NAME(2) FAKE_NAME(3)
static void(CDECL *const fake_opens[4])(int) = {fake_open_0, fake_open_1, fake_open_2, fake_open_3};
static void(CDECL *const fake_names[4])(int, int, int) = {fake_name_0, fake_name_1, fake_name_2, fake_name_3};

// A made-up vtable for the demo screen's checks: its stop (0xe8) and redraw (0xf8) slots record their calls.
static void THIS fake_stop(void *w) { if (recording()) rec_add(0xe8, w, 0, NULL, NULL, NULL); }
static void THIS fake_redraw(void *w) { if (recording()) rec_add(0xf8, w, 0, NULL, NULL, NULL); }
static void *fake_vtable[0x40];
static void *tr_exec3, *tr_start, *tr_item, *tr_sprite, *tr_pop3, *tr_popp, *tr_netmsg, *tr_core_pop, *tr_core_pops,
    *tr_core_ask, *tr_core_num;
#define MOCK_CORE(name, addr, n, type)                                                                         \
    static int CDECL mock_##name(const char *f, const char *l, int a, int b, int c, int d, int e, int g, int h) { \
        if (recording()) return rec_add(addr, NULL, n > 5 ? 5 : n, (uint32_t[]){U(a), U(b), U(c), U(d), U(e)}, f, l); \
        return ((core9_fn)tr_##name)(f, l, a, b, c, d, e, g, h);                                             \
    }
// (A cdecl core given more words than it takes ignores them; the recorder keeps the first five, and the sweep varies
// those of X_pops past the fifth through the variants that fix them.)
MOCK_CORE(core_pop, 0x5bf480, 4, core6_fn)
MOCK_CORE(core_ask, 0x5bfbc0, 4, core6_fn)
MOCK_CORE(core_num, 0x5bfd70, 2, core4_fn)
static int rec_extra[2][8][4];
static int CDECL mock_core_pops(const char *f, const char *l, int a, int b, int c, int d, int e, int g, int h) {
    if (recording()) {
        if (rec_n[rec_side] < 8) {
            int *x = rec_extra[rec_side][rec_n[rec_side]];
            x[0] = e, x[1] = g, x[2] = h, x[3] = 0;
        }
        return rec_add(0x5bf930, NULL, 4, (uint32_t[]){U(a), U(b), U(c), U(d)}, f, l);
    }
    return ((core9_fn)tr_core_pops)(f, l, a, b, c, d, e, g, h);
}
static int THIS mock_exec3(void *p, int a, int b) {
    if (recording()) return rec_add(0x602600, p, 2, (uint32_t[]){U(a), U(b)}, NULL, NULL);
    return ((exec3_fn)tr_exec3)(p, a, b);
}
static int THIS mock_start(void *p, const char *f, const char *l, int a, int b, int c, int d) {
    if (recording()) return rec_add(0x406380, p, 4, (uint32_t[]){U(a), U(b), U(c), U(d)}, f, l);
    return ((start_fn)tr_start)(p, f, l, a, b, c, d);
}
static int THIS mock_item(void *p, const char *t, int id) {
    if (recording()) return rec_add(0x612a70, p, 1, (uint32_t[]){U(id)}, t, NULL);
    return ((item_fn)tr_item)(p, t, id);
}
static void THIS mock_sprite(void *p, void *s, int a, int b) {
    if (recording()) {
        rec_add(0x6108e0, p, 3, (uint32_t[]){U(s), U(a), U(b)}, NULL, NULL);
        return;
    }
    ((sprite_fn)tr_sprite)(p, s, a, b);
}
static int CDECL mock_pop3(const char *l, int a, int b, int c, int d) {
    if (recording()) return rec_add(0x4055a0, NULL, 4, (uint32_t[]){U(a), U(b), U(c), U(d)}, l, NULL);
    return ((pop3_fn)tr_pop3)(l, a, b, c, d);
}
static int CDECL mock_popp(const char *f, const char *l, int a, const char *pic, void *fn) {
    if (recording()) return rec_add(0x48c0a0, NULL, 3, (uint32_t[]){U(a), U(pic), U(fn)}, f, l);
    return ((popp_fn)tr_popp)(f, l, a, pic, fn);
}
static void THIS mock_netmsg(void *p, const char *l, int a, int b, const char *s) {
    if (recording()) {
        rec_add(0x47a890, p, 2, (uint32_t[]){U(a), U(b)}, l, s);
        return;
    }
    ((netmsg_fn)tr_netmsg)(p, l, a, b, s);
}

// The toolkit calls of the Console's frame handlers, recorded the same way.
static void *tr_gwu, *tr_redraw_nc, *tr_update_nc, *tr_line, *tr_minimize, *tr_maximize, *tr_spr2;
static int THIS mock_gwu(void *p, int a, int b, int c, int d, int e) {
    if (recording()) {
        rec_add(0x5d55d0, p, 5, (uint32_t[]){U(a), U(b), U(c), U(d), U(e)}, NULL, NULL);
        return 0;
    }
    return ((int(THIS *)(void *, int, int, int, int, int))tr_gwu)(p, a, b, c, d, e);
}
static int THIS mock_redraw_nc(void *p, int a) {
    if (recording()) {
        rec_add(0x5f4c30, p, 1, (uint32_t[]){U(a)}, NULL, NULL);
        return 0;
    }
    return ((int(THIS *)(void *, int))tr_redraw_nc)(p, a);
}
static int THIS mock_update_nc(void *p, int a) {
    if (recording()) {
        rec_add(0x5f4ca0, p, 1, (uint32_t[]){U(a)}, NULL, NULL);
        return 0;
    }
    return ((int(THIS *)(void *, int))tr_update_nc)(p, a);
}
static int THIS mock_line(void *p, int a, int b, int c, int d, int e, int f, int g) {
    if (recording()) {
        rec_add(0x5f2ac0, p, 5, (uint32_t[]){U(a), U(b), U(c), U(d), U(e) ^ U(f) << 8 ^ U(g) << 16}, NULL, NULL);
        return 0;
    }
    return ((int(THIS *)(void *, int, int, int, int, int, int, int))tr_line)(p, a, b, c, d, e, f, g);
}
static int THIS mock_minimize(void *p) {
    if (recording()) {
        rec_add(0x5edeb0, p, 0, NULL, NULL, NULL);
        return 0;
    }
    return ((int(THIS *)(void *))tr_minimize)(p);
}
static int THIS mock_maximize(void *p) {
    if (recording()) {
        rec_add(0x5ede60, p, 0, NULL, NULL, NULL);
        return 0;
    }
    return ((int(THIS *)(void *))tr_maximize)(p);
}
static int THIS mock_spr2(void *p, void *buf, int color, int x, int y, int a, int b) {
    if (recording()) {
        rec_add(0x5e4b4a, p, 5, (uint32_t[]){U(buf), U(color), U(x), U(y), U(a) ^ U(b) << 8}, NULL, NULL);
        return 0;
    }
    return ((int(THIS *)(void *, void *, int, int, int, int, int))tr_spr2)(p, buf, color, x, y, a, b);
}
static void THIS fake_slot10(void *w) { if (recording()) rec_add(0x10, w, 0, NULL, NULL, NULL); }

// The calls of the small functions, recorded the same way (free only while `free_mocked` is set: everything else the
// sweep runs frees for real).
static int free_mocked;
static void *tr_log, *tr_w0a, *tr_w3a, *tr_w3b, *tr_w0b, *tr_free, *tr_atexit, *tr_labels_free, *tr_text_close,
    *tr_time_close, *tr_daemon_pump, *tr_wait_task, *tr_draws, *tr_non_input;
#define REC0(name, addr, type, tr)                                     \
    static int THIS name(void *p) {                                    \
        if (recording()) return rec_add(addr, p, 0, NULL, NULL, NULL); \
        return ((int(THIS *)(void *))tr)(p);                           \
    }
#define REC0C(name, addr, tr)                                             \
    static int CDECL name(void) {                                         \
        if (recording()) return rec_add(addr, NULL, 0, NULL, NULL, NULL); \
        return ((int(CDECL *)(void))tr)();                                \
    }
#define REC3(name, addr, tr)                                                                  \
    static int THIS name(void *p, int a, int b, int c) {                                      \
        if (recording()) return rec_add(addr, p, 3, (uint32_t[]){U(a), U(b), U(c)}, NULL, NULL); \
        return ((int(THIS *)(void *, int, int, int))tr)(p, a, b, c);                         \
    }
REC0(mock_w0a, 0x48af20, m0, tr_w0a)
REC0(mock_w0b, 0x48af30, m0, tr_w0b)
REC3(mock_w3a, 0x48b8e0, tr_w3a)
REC3(mock_w3b, 0x48ae90, tr_w3b)
REC0(mock_text_close, 0x616950, m0, tr_text_close)
REC0(mock_time_close, 0x616780, m0, tr_time_close)
REC0(mock_daemon_pump, 0x530360, m0, tr_daemon_pump)
REC0C(mock_labels_free, 0x6169d0, tr_labels_free)
REC0C(mock_wait_task, 0x5fc700, tr_wait_task)
REC0C(mock_draws, 0x5fcbb0, tr_draws)
REC0C(mock_non_input, 0x5fca30, tr_non_input)
static int CDECL mock_log(const char *t, int a, int b, int c) {
    if (recording()) return rec_add(0x6263f0, NULL, 3, (uint32_t[]){U(a), U(b), U(c)}, t, NULL);
    return ((int(CDECL *)(const char *, int, int, int))tr_log)(t, a, b, c);
}
static void CDECL mock_free(void *p) {
    if (free_mocked && recording()) {
        rec_add(0x644ef2, NULL, 1, (uint32_t[]){U(p)}, NULL, NULL);
        return;
    }
    ((void(CDECL *)(void *))tr_free)(p);
}
static void *tr_gov, *tr_xpop5;
static int gov_mocked;
static int CDECL mock_xpop5(const char *label, int a, int b) {
    if (gov_mocked && recording()) return rec_add(0x5bf3f0, NULL, 2, (uint32_t[]){U(a), U(b)}, label, NULL);
    return ((int(CDECL *)(const char *, int, int))tr_xpop5)(label, a, b);
}
static void *tr_dlock, *tr_dunlock;
static int CDECL mock_dlock(int patience) {
    if (gov_mocked && recording()) return rec_add(0x539820, NULL, 1, (uint32_t[]){U(patience)}, NULL, NULL);
    return ((int(CDECL *)(int))tr_dlock)(patience);
}
static int CDECL mock_dunlock(void) {
    if (gov_mocked && recording()) return rec_add(0x5398c0, NULL, 0, NULL, NULL, NULL);
    return ((int(CDECL *)(void))tr_dunlock)();
}
static int THIS mock_gov(void *p, int a) {
    if (recording()) return rec_add(0x419a90, p, 1, (uint32_t[]){U(a)}, NULL, NULL);
    return ((int(THIS *)(void *, int))tr_gov)(p, a);
}
// The popup init and the CRT's remove answer only while their own checks run (other checks reach the init through
// quiet.c's hold; nothing may ever remove a file from a check).
static int bp_init_mocked, remove_mocked;
static void *tr_bp_init, *tr_remove;
static int THIS mock_bp_init(void *p, int a, int b) {
    if (bp_init_mocked && recording()) return rec_add(0x6015b0, p, 2, (uint32_t[]){U(a), U(b)}, NULL, NULL);
    return ((int(THIS *)(void *, int, int))tr_bp_init)(p, a, b);
}
static int CDECL mock_remove(const char *name) {
    if (remove_mocked && recording()) return rec_add(0x646950, NULL, 0, NULL, name, NULL);
    return ((int(CDECL *)(const char *))tr_remove)(name);
}
// The thunks' targets, while the thunks' checks run.
static int thunk_mocked;
#define TMOCK(n, addr, params, args, ...)                                                     \
    static void *tr_tm_##addr;                                                                    \
    static int THIS tm_##addr params {                                                            \
        if (thunk_mocked && recording()) return rec_add(addr, p, n, (uint32_t[]){__VA_ARGS__ 0}, NULL, NULL); \
        return ((int(THIS *) params)tr_tm_##addr) args;                                          \
    }
TMOCK(0, 0x46b1d0, (void *p), (p), )
TMOCK(0, 0x51d7c0, (void *p), (p), )
TMOCK(1, 0x46f8c0, (void *p, int a), (p, a), U(a), )
TMOCK(1, 0x51ddf0, (void *p, int a), (p, a), U(a), )
TMOCK(1, 0x51dc90, (void *p, int a), (p, a), U(a), )
TMOCK(1, 0x4e23c0, (void *p, int a), (p, a), U(a), )
TMOCK(1, 0x5ae0b0, (void *p, int a), (p, a), U(a), )
#define TMOCK2(addr) TMOCK(2, addr, (void *p, int a, int b), (p, a, b), U(a), U(b), )
TMOCK2(0x46eb90) TMOCK2(0x46fa00) TMOCK2(0x46eba0) TMOCK2(0x46ed30) TMOCK2(0x46eff0) TMOCK2(0x46ebe0) TMOCK2(0x46ec10)
TMOCK2(0x46ebd0) TMOCK2(0x510110) TMOCK2(0x50fb10) TMOCK2(0x50fe70) TMOCK2(0x50f960) TMOCK2(0x50f680)
static int vec_mocked;
static void *tr_vec_ctor;
static int STD mock_vec_ctor(void *a, int size, int n, uint32_t ctor, uint32_t dtor) {
    if (vec_mocked && recording()) return rec_add(0x6457c2, a, 4, (uint32_t[]){U(size), U(n), ctor, dtor}, NULL, NULL);
    return ((int(STD *)(void *, int, int, uint32_t, uint32_t))tr_vec_ctor)(a, size, n, ctor, dtor);
}
// system_close's callees and the registry's three calls, while their checks run.
static int sysclose_mocked;
#define SMOCK(addr)                                                                                     \
    static void *tr_sm_##addr;                                                                          \
    static int THIS sm_##addr(void *p) {                                                                \
        if (sysclose_mocked && recording()) return rec_add(addr, p, 0, NULL, NULL, NULL);               \
        return ((int(THIS *)(void *))tr_sm_##addr)(p);                                                 \
    }
// 0x4c5d90 and 0x590e90 are cdecl: system_close calls them with whatever ecx the call before left (the original's
// 0x59a2d0 mock's leftover), so their ecx is no part of the call and is not recorded.
#define SMOCK_C(addr)                                                                                   \
    static void *tr_sm_##addr;                                                                          \
    static int CDECL sm_##addr(void) {                                                                  \
        if (sysclose_mocked && recording()) return rec_add(addr, NULL, 0, NULL, NULL, NULL);            \
        return ((int(CDECL *)(void))tr_sm_##addr)();                                                    \
    }
SMOCK_C(0x4c5d90) SMOCK(0x43c1a0) SMOCK(0x5c98e0) SMOCK(0x51d7d0) SMOCK(0x59a2d0) SMOCK_C(0x590e90)
// The member destructors (and the inner destructors, while a deleting destructor is checked), recorded.
static int dtor_mocked, inner_mocked;
#define DMOCK(addr)                                                                                     \
    static void *tr_dm_##addr;                                                                          \
    static int THIS dm_##addr(void *p) {                                                                \
        if (dtor_mocked && recording()) return rec_add(addr, p, 0, NULL, NULL, NULL);                   \
        return ((int(THIS *)(void *))tr_dm_##addr)(p);                                                 \
    }
DMOCK(0x5e3820) DMOCK(0x5d7410) DMOCK(0x5fad00) DMOCK(0x616200) DMOCK(0x5d4dd0) DMOCK(0x618ee0) DMOCK(0x6252b0)
DMOCK(0x607da0) DMOCK(0x607040) DMOCK(0x60e740) DMOCK(0x608e10) DMOCK(0x609ec0) DMOCK(0x6161d0) DMOCK(0x5169f0)
#define IMOCK(addr)                                                                                     \
    static void *tr_im_##addr;                                                                          \
    static int THIS im_##addr(void *p) {                                                                \
        if (inner_mocked && recording()) return rec_add(addr, p, 0, NULL, NULL, NULL);                  \
        return ((int(THIS *)(void *))tr_im_##addr)(p);                                                 \
    }
IMOCK(0x51d9f0) IMOCK(0x51dc10) IMOCK(0x5adf10) IMOCK(0x4e2240)
static void *tr_dm_mapclear, *tr_dm_vec, *tr_dm_delete, *tr_dm_ctor, *tr_dm_range;
static int THIS dm_mapclear(void *p, int a) {
    if (dtor_mocked && recording()) return rec_add(0x462870, p, 1, (uint32_t[]){U(a)}, NULL, NULL);
    return ((int(THIS *)(void *, int))tr_dm_mapclear)(p, a);
}
static int THIS dm_ctor(void *p, int a) {
    if (dtor_mocked && recording()) return rec_add(0x50f460, p, 1, (uint32_t[]){U(a)}, NULL, NULL);
    return ((int(THIS *)(void *, int))tr_dm_ctor)(p, a);
}
static int STD dm_vec(void *a, int size, int n, uint32_t dtor) {
    if (dtor_mocked && recording()) return rec_add(0x6456e4, a, 3, (uint32_t[]){U(size), U(n), dtor}, NULL, NULL);
    return ((int(STD *)(void *, int, int, uint32_t))tr_dm_vec)(a, size, n, dtor);
}
static void CDECL dm_delete(void *p) {
    if (dtor_mocked && recording()) {
        rec_add(0x64557f, p, 0, NULL, NULL, NULL);
        return;
    }
    ((void(CDECL *)(void *))tr_dm_delete)(p);
}
static int CDECL dm_range(int lo, int hi) {
    if (dtor_mocked && recording()) return rec_add(0x625810, NULL, 2, (uint32_t[]){U(lo), U(hi)}, NULL, NULL);
    return ((int(CDECL *)(int, int))tr_dm_range)(lo, hi);
}
static int STD rec_post(uint32_t w, uint32_t m, uint32_t a, uint32_t b) {
    return rec_add(0x669314, NULL, 4, (uint32_t[]){w, m, a, b}, NULL, NULL), 1;
}
static int STD rec_setpos(int x, int y) { return rec_add(0x669310, NULL, 2, (uint32_t[]){U(x), U(y)}, NULL, NULL), 1; }
static long reg_answer[2];
static const char *reg_value;
static long STD rec_reg_open(uint32_t root, const char *name, uint32_t a, uint32_t b, uint32_t *key) {
    *key = 0x7e57;
    rec_add(0x66900c, NULL, 3, (uint32_t[]){root, a, b}, name, NULL);
    return reg_answer[0];
}
static long STD rec_reg_query(uint32_t key, const char *name, uint32_t *res, uint32_t *type, char *v, uint32_t *size) {
    rec_add(0x669000, NULL, 3, (uint32_t[]){key, U(res), *size}, name, NULL);
    *type = 1;
    strncpy(v, reg_value, *size);
    return reg_answer[1];
}
static long STD rec_reg_close(uint32_t key) { return rec_add(0x669010, NULL, 1, (uint32_t[]){key}, NULL, NULL), 0; }
static int spr3_mocked;
static void *tr_spr3;
static int THIS mock_spr3(void *sp, void *buf, int key, int x, int y) {
    if (spr3_mocked && recording())
        return rec_add(0x5e4b9a, sp, 5, (uint32_t[]){U(buf), U(key), U(x), U(y), at32(0x696d18) * 0x10000u + at32(0x696d1c)}, NULL, NULL);
    return ((int(THIS *)(void *, void *, int, int, int))tr_spr3)(sp, buf, key, x, y);
}
static int CDECL mock_atexit(void *fn) {
    if (recording()) return rec_add(0x645398, NULL, 1, (uint32_t[]){U(fn)}, NULL, NULL);
    return ((int(CDECL *)(void *))tr_atexit)(fn);
}

#define MOCK(addr, fn, tr, ...)                                                                            \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)fn, (void *)fn, \
     &tr, &(struct hook_stats){"helpers_mock_" #fn}, 1, 0}
#define MOCK_CALL(addr, fn, tr, ...)                                                                           {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)fn, (void *)fn,      &tr, &(struct hook_stats){"helpers_mock_" #fn}, 1, 1}
#define SEH 0x55, 0x8b, 0xec, 0x6a, 0xff
static const struct hook helpers_mock_hooks[] = {
    MOCK(0x602600, mock_exec3, tr_exec3, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x406380, mock_start, tr_start, 0x55, 0x8b, 0xec, 0x51, 0xa1, 0x0c, 0x1b, 0x69, 0x00),
    MOCK(0x612a70, mock_item, tr_item, 0x8b, 0xc1, 0x8b, 0x88, 0x80, 0x01, 0x00, 0x00),
    MOCK(0x6108e0, mock_sprite, tr_sprite, 0x8b, 0x44, 0x24, 0x04, 0x53),
    MOCK(0x4055a0, mock_pop3, tr_pop3, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x48c0a0, mock_popp, tr_popp, SEH),
    MOCK(0x47a890, mock_netmsg, tr_netmsg, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
#define LOAD_SCRIPT 0x55, 0x8b, 0xec, 0xa1, 0x0c, 0x1b, 0x69, 0x00
    MOCK(0x5bf480, mock_core_pop, tr_core_pop, LOAD_SCRIPT),
    MOCK(0x5bf930, mock_core_pops, tr_core_pops, LOAD_SCRIPT),
    MOCK(0x5bfbc0, mock_core_ask, tr_core_ask, LOAD_SCRIPT),
    MOCK(0x5bfd70, mock_core_num, tr_core_num, LOAD_SCRIPT),
    MOCK(0x5d55d0, mock_gwu, tr_gwu, 0x83, 0xec, 0x10, 0x56, 0x8b, 0xf1),
    MOCK(0x5f4c30, mock_redraw_nc, tr_redraw_nc, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
    MOCK(0x5f4ca0, mock_update_nc, tr_update_nc, 0x8b, 0x54, 0x24, 0x04, 0x8b, 0x01),
    MOCK(0x5f2ac0, mock_line, tr_line, 0xa1, 0xb0, 0x3a, 0x9b, 0x00),
    MOCK(0x5edeb0, mock_minimize, tr_minimize, 0xa1, 0xbc, 0x7a, 0x9b, 0x00),
    MOCK(0x5ede60, mock_maximize, tr_maximize, 0xa1, 0xbc, 0x7a, 0x9b, 0x00),
    MOCK(0x5e4b4a, mock_spr2, tr_spr2, 0x8b, 0x44, 0x24, 0x14, 0x8b, 0x54, 0x24, 0x18),
    MOCK(0x5bf3f0, mock_xpop5, tr_xpop5, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),
    MOCK(0x539820, mock_dlock, tr_dlock, 0x55, 0x8b, 0xec, 0x53, 0x56),
    MOCK(0x5398c0, mock_dunlock, tr_dunlock, 0x6a, 0x00, 0x6a, 0x00, 0x6a, 0x00),
    MOCK(0x419a90, mock_gov, tr_gov, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
#define TM(addr, ...) MOCK(addr, tm_##addr, tr_tm_##addr, __VA_ARGS__)
    TM(0x46b1d0, 0x8b, 0x81, 0x98, 0xe5, 0xfd, 0xff),
    TM(0x51d7c0, 0xc7, 0x05, 0x68, 0x20, 0x9b, 0x00, 0x01, 0x00, 0x00, 0x00),
    TM(0x46f8c0, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    TM(0x51ddf0, 0x55, 0x8b, 0xec, 0x56, 0x8d, 0xb1, 0x6c, 0xc2, 0xfd, 0xff),
    TM(0x51dc90, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    TM(0x4e23c0, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    TM(0x5ae0b0, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    MOCK_CALL(0x46eb90, tm_0x46eb90, tr_tm_0x46eb90, 0xe9, 0xbb, 0x03, 0x0a, 0x00),
    TM(0x46fa00, 0xf7, 0x81, 0x04, 0xc3, 0xff, 0xff, 0x00, 0x00, 0x00, 0x80),
    TM(0x46eba0, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    TM(0x46ed30, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    TM(0x46eff0, 0xc2, 0x08, 0x00, 0x90, 0x90),
    TM(0x46ebe0, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    TM(0x46ec10, 0x55, 0x8b, 0xec, 0xa1, 0x38, 0xd9, 0x90, 0x00),
    TM(0x46ebd0, 0xc2, 0x08, 0x00, 0x90, 0x90),
    TM(0x510110, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56),
    TM(0x50fb10, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    TM(0x50fe70, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56),
    TM(0x50f960, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08),
    TM(0x50f680, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    MOCK(0x6457c2, mock_vec_ctor, tr_vec_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff),
#define SM(addr, ...) MOCK(addr, sm_##addr, tr_sm_##addr, __VA_ARGS__)
    SM(0x4c5d90, 0xa1, 0x7c, 0xdb, 0x90, 0x00),
    SM(0x43c1a0, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0xbb, 0x19, 0x00, 0x00, 0x00),
    SM(0x5c98e0, 0xc7, 0x81, 0x3c, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00),
    SM(0x51d7d0, 0x56, 0x57, 0x8b, 0xf1, 0x33, 0xff),
    SM(0x59a2d0, 0x56, 0x8b, 0xf1, 0x8b, 0x06),
    SM(0x590e90, 0xa1, 0x0c, 0xa3, 0x94, 0x00),
    MOCK(0x5e4b9a, mock_spr3, tr_spr3, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x64, 0x53, 0x56, 0x57),
    MOCK(0x6015b0, mock_bp_init, tr_bp_init, 0x53, 0x55, 0x56, 0x57, 0x8b, 0xf1),
    MOCK(0x646950, mock_remove, tr_remove, 0xff, 0x74, 0x24, 0x04, 0xff, 0x15, 0xa4, 0x91, 0x66, 0x00),
    MOCK(0x6263f0, mock_log, tr_log, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    MOCK(0x48af20, mock_w0a, tr_w0a, 0xc7, 0x81, 0xf8, 0x1f, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x48b8e0, mock_w3a, tr_w3a, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    MOCK(0x48ae90, mock_w3b, tr_w3b, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    MOCK(0x48af30, mock_w0b, tr_w0b, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x2c),
    MOCK(0x644ef2, mock_free, tr_free, 0x56, 0x8b, 0x74, 0x24, 0x08),
    MOCK_CALL(0x645398, mock_atexit, tr_atexit, 0xff, 0x74, 0x24, 0x04, 0xe8, 0x79, 0xff, 0xff, 0xff),
    MOCK(0x6169d0, mock_labels_free, tr_labels_free, 0xa1, 0xf8, 0x90, 0x9b, 0x00),
    MOCK_CALL(0x616950, mock_text_close, tr_text_close, 0x56, 0x8b, 0xf1, 0xe8, 0x28, 0xdc, 0xfb, 0xff),
    MOCK(0x616780, mock_time_close, tr_time_close, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    MOCK(0x530360, mock_daemon_pump, tr_daemon_pump, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x08),
    MOCK(0x5fc700, mock_wait_task, tr_wait_task, 0x83, 0xec, 0x38, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x00, 0x00, 0x00, 0x00),
    MOCK(0x5fcbb0, mock_draws, tr_draws, 0x83, 0xec, 0x1c, 0xc7, 0x05, 0x9c, 0x7b, 0x9b, 0x00, 0x01, 0x00, 0x00, 0x00),
    MOCK_CALL(0x5fca30, mock_non_input, tr_non_input, 0x83, 0xec, 0x54, 0xe8, 0xc8, 0x98, 0x03, 0x00),
#define DM(addr, ...) MOCK(addr, dm_##addr, tr_dm_##addr, __VA_ARGS__)
    DM(0x5e3820, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    DM(0x5d7410, 0x6a, 0xff, 0x68, 0x76, 0x2b, 0x66, 0x00),
    DM(0x5fad00, 0x6a, 0xff, 0x68, 0x18, 0x2d, 0x66, 0x00),
    DM(0x616200, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    DM(0x5d4dd0, 0x6a, 0xff, 0x68, 0x2a, 0x2b, 0x66, 0x00),
    DM(0x618ee0, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xff),
    DM(0x6252b0, 0xc7, 0x01, 0x03, 0x00, 0x00, 0x00),
    DM(0x607da0, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0x8e, 0x1c, 0x0a, 0x00, 0x00),
    DM(0x607040, 0x6a, 0xff, 0x68, 0x94, 0x2e, 0x66, 0x00),
    DM(0x60e740, 0x8b, 0x41, 0xe4, 0x56, 0x8d, 0x71, 0xe4),
    DM(0x608e10, 0x6a, 0xff, 0x68, 0xe4, 0x2e, 0x66, 0x00),
    DM(0x609ec0, 0x8b, 0xc1, 0x56, 0x8b, 0x50, 0xb8),
    DM(0x6161d0, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x48, 0x04),
    DM(0x5169f0, 0x53, 0x56, 0x57, 0x8b, 0xf1, 0x33, 0xff),
#define IM(addr, ...) MOCK(addr, im_##addr, tr_im_##addr, __VA_ARGS__)
    IM(0x51d9f0, SEH, 0x68, 0x16, 0xd2, 0x65, 0x00),
    IM(0x51dc10, SEH, 0x68, 0x44, 0xd2, 0x65, 0x00),
    IM(0x5adf10, SEH, 0x68, 0x42, 0x24, 0x66, 0x00),
    IM(0x4e2240, SEH, 0x68, 0x02, 0xc6, 0x65, 0x00),
    MOCK(0x462870, dm_mapclear, tr_dm_mapclear, 0x55, 0x8b, 0xec, 0x56, 0x57),
    MOCK(0x50f460, dm_ctor, tr_dm_ctor, SEH, 0x68, 0xe5, 0xd2, 0x65, 0x00),
    MOCK(0x6456e4, dm_vec, tr_dm_vec, SEH, 0x68, 0x58, 0x10, 0x67, 0x00),
    MOCK_CALL(0x64557f, dm_delete, tr_dm_delete, 0xff, 0x74, 0x24, 0x04, 0xe8, 0x6a, 0xf9, 0xff, 0xff),
    MOCK(0x625810, dm_range, tr_dm_range, 0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x54, 0x24, 0x04),
};
struct hook_module helpers_mocks_module = {"helpers_mocks", helpers_mock_hooks, HOOK_COUNT(helpers_mock_hooks), NULL,
                                           NULL, -1};

// ---- The checks ----
//
// One macro for all: the original through its trampoline and ours, each with the popup calls recorded, the memory
// in `writes` compared (the text buffer, the says' words, a scratch popup) and the answers and calls compared.

static uint8_t scratch_pop[0x2300];
static uint8_t scratch_pop2[0x2300];
// More memory a check compares, for the game logic's functions (the map, the bases, the factions).
static struct {
    void *p;
    size_t n;
} extra[16];
static int extra_n;
static char name_buf[0x400];
#define HELPER_V(name, params, args)                \
    static void (*orig_##name) params;              \
    static struct hook_stats stats_##name = {#name}; \
    static void shadow_##name params {              \
        if (hooks_nested) orig_##name args;         \
        else name args;                             \
    }
#define HELPER_TV(name, params, args)                     \
    static void(THIS *orig_##name) params;                \
    static struct hook_stats stats_##name = {#name};      \
    static void THIS shadow_##name params {               \
        if (hooks_nested) orig_##name args;               \
        else name args;                                   \
    }
#define HELPER(ret, name, params, args)            \
    static ret(*orig_##name) params;               \
    static struct hook_stats stats_##name = {#name}; \
    static ret shadow_##name params {              \
        if (hooks_nested) return orig_##name args; \
        return name args;                          \
    }
#define HELPER_T(ret, name, params, args)                  \
    static ret(THIS *orig_##name) params;                  \
    static struct hook_stats stats_##name = {#name};       \
    static ret THIS shadow_##name params {                 \
        if (hooks_nested) return orig_##name args;         \
        return name args;                                  \
    }
#define HELPER_S(ret, name, params, args)                  \
    static ret(STD *orig_##name) params;                   \
    static struct hook_stats stats_##name = {#name};       \
    static ret STD shadow_##name params {                  \
        if (hooks_nested) return orig_##name args;         \
        return name args;                                  \
    }
HELPER_V(say_num, (int n), (n))
HELPER(int, say_line, (const char *l, int f, int x, int y), (l, f, x, y))
HELPER(int, veh_x_or, (int v), (v))
HELPER(void *, faction_304, (int f), (f))
HELPER(void *, faction_2e4_says, (int f), (f))
HELPER(int, popp_plain, (const char *l, const char *pic, void *fn), (l, pic, fn))
HELPER_V(say_stats_p, (int p), (p))
HELPER_V(netmsg_wait, (const char *l, const char *s), (l, s))
HELPER_V(netmsg_nowait, (const char *l, const char *s), (l, s))
HELPER_T(int, pop_exec, (void *p, int b), (p, b))
HELPER_T(int, pop_item, (uint8_t * p, const char *t, int id), (p, t, id))
HELPER_TV(pop_sprite, (uint8_t * p, void *s, int b, int c), (p, s, b, c))
HELPER_T(int, pop_start_flags, (void *p, const char *l, int fl), (p, l, fl))
HELPER(void *, faction_34_says, (int f), (f))
HELPER(void *, faction_4c_says, (int f), (f))
HELPER(void *, faction_3ac_says, (int f), (f))
HELPER(void *, faction_64, (int f), (f))
HELPER(void *, faction_e4, (int f), (f))
HELPER(void *, faction_164, (int f), (f))
HELPER(void *, faction_1e4, (int f), (f))
HELPER_V(say_tech_buf, (int t, int c), (t, c))
HELPER(int, round_to, (int a, int b), (a, b))
HELPER_V(say_label, (int i), (i))
HELPER_V(say_fixed, (void), ())
HELPER_S(uint32_t, time_get, (void), ())
HELPER_V(says_set, (int g, int p), (g, p))
HELPER_T(int, pop_exec0, (void *p), (p))
HELPER_T(int, pop_start, (void *p, const char *l), (p, l))
HELPER_V(name_reactor, (char *b, int i, int d), (b, i, d))
HELPER_V(name_weapon, (char *b, int i, int d), (b, i, d))
HELPER_V(name_armor, (char *b, int i, int d), (b, i, d))
HELPER_V(name_chassis, (char *b, int i, int d), (b, i, d))
HELPER_V(name_project, (char *b, int i, int d), (b, i, d))
HELPER_V(name_ability, (char *b, int i, int d), (b, i, d))
HELPER_V(name_social, (char *b, int i, int d), (b, i, d))
HELPER_V(name_unit, (char *b, int i, int d), (b, i, d))
HELPER_V(name_tech, (char *b, int i, int d), (b, i, d))
HELPER_T(void *, kind_table_init, (uint32_t *t), (t))
HELPER(void *, kind_table_static, (void), ())
HELPER_TV(kind_set, (struct kind_entry *e, void *o, void *n), (e, o, n))
HELPER_TV(kind_open, (struct kind_entry *e, int a), (e, a))
HELPER_TV(kind_name, (struct kind_entry *e, int a, int b, int c), (e, a, b, c))
HELPER_TV(item_name, (uint8_t *i, int a, int b), (i, a, b))
HELPER_TV(item_open, (uint8_t *i), (i))
HELPER_TV(list_clear, (uint8_t *l), (l))
HELPER_TV(list_add, (uint8_t *l, int16_t id, uint8_t k, uint8_t x), (l, id, k, x))
HELPER_V(copy_cut, (char *d, const char *s, int n), (d, s, n))
HELPER_V(strbuf_clear, (void), ())
HELPER_V(demo_timer, (uint8_t *w), (w))
HELPER_T(int, demo_key, (uint8_t *w, int c, int k), (w, c, k))
HELPER_TV(demo_click, (uint8_t *w, int x, int y), (w, x, y))
HELPER_T(int, del_find, (uint8_t *l, int id), (l, id))
HELPER_TV(del_mark, (uint8_t *l, int id, int f), (l, id, f))
HELPER(int, xp_350, (str f, str l, str s, int d, int e), (f, l, s, d, e))
HELPER(int, xp_450, (str l, int b, int c, int d, int e), (l, b, c, d, e))
HELPER(int, xp_600, (str l, int b, int c, int d, int e), (l, b, c, d, e))
HELPER(int, xp_630, (str f, str l, int c, int d), (f, l, c, d))
HELPER(int, xp_660, (str f, str l, int c, int d, int e, int g), (f, l, c, d, e, g))
HELPER(int, xp_690, (str l, int b, int c, int d, int e), (l, b, c, d, e))
HELPER(int, xp_6c0, (str l, int b, int c, int d, int e, int g, int h), (l, b, c, d, e, g, h))
HELPER(int, xp_6f0, (str f, str l, str s, int d, int e, int g), (f, l, s, d, e, g))
HELPER(int, xp_730, (str f, str l, str s, int d, int e, int g, int h, int i), (f, l, s, d, e, g, h, i))
HELPER(int, xp_770, (str f, str l, int c, int d, int e, int g), (f, l, c, d, e, g))
HELPER(int, xp_7a0, (str f, str l, int c, int d, int e, int g, int h, int i), (f, l, c, d, e, g, h, i))
HELPER(int, xp_800, (str l, int b, int c, int d, int e, int g), (l, b, c, d, e, g))
HELPER(int, xp_860, (str f, str l, int c, int d, int e, int g, int h), (f, l, c, d, e, g, h))
HELPER(int, xp_890, (str l, int b, int c, int d, int e, int g), (l, b, c, d, e, g))
HELPER(int, xp_8c0, (str l, int b, int c, int d, int e, int g, int h, int i), (l, b, c, d, e, g, h, i))
HELPER(int, xp_900, (str f, str l, int c, int d, int e, int g, int h), (f, l, c, d, e, g, h))
HELPER(int, xp_ae0, (str f, str l, int c, int d, int e), (f, l, c, d, e))
HELPER(int, xp_b10, (str l, int b, int c, int d), (l, b, c, d))
HELPER(int, xp_b40, (str f, str l, str s, int d, int e), (f, l, s, d, e))
HELPER(int, xp_b80, (str l, str s, int c, int d), (l, s, c, d))
HELPER(int, xp_d30, (str f, str l, int c), (f, l, c))
HELPER(int, xp_d50, (str l, int b), (l, b))
HELPER(int, base_tile_add, (int r), (r))
HELPER(int, base_tile_sub, (int r), (r))
HELPER(int, scout_square, (int f, int x, int y), (f, x, y))
HELPER(int, coast_base_near, (int f, int x, int y), (f, x, y))
HELPER_V(sites_from_square, (int x, int y), (x, y))
HELPER_V(square_clear_radius, (int x, int y), (x, y))
HELPER_V(notice_pact_truce, (int f, int g), (f, g))
HELPER_V(notice_68e62c, (int f, int g), (f, g))
HELPER_V(notice_68e5d4, (int f, int g), (f, g))
HELPER_V(tech_compare_pops, (uint8_t *p, uint8_t *q, int t, int u, int x), (p, q, t, u, x))
HELPER_V(ask_trade_maps, (int f, int g), (f, g))
HELPER_T(int, cf_hit_test, (uint8_t *t, int x, int y), (t, x, y))
HELPER_TV(cf_draw, (uint8_t *t, uint8_t *b, int w), (t, b, w))
HELPER_TV(cf_left_down, (uint8_t *t, int x, int y), (t, x, y))
HELPER_TV(cf_left_up, (uint8_t *t, int x, int y), (t, x, y))
HELPER_TV(cf_mouse_move, (uint8_t *t, int x, int y), (t, x, y))
HELPER(int, square_pact_owner, (int x, int y, int f), (x, y, f))
HELPER(int, veh_cover_kind, (int v), (v))
HELPER(int, direction_of, (int dx, int dy), (dx, dy))
HELPER_V(veh_state_tidy, (int v), (v))
HELPER_V(prefs_words_restore, (void), ())
HELPER_V(log_numbered, (const char *t, int n), (t, n))
HELPER_V(base_window_focus, (int b), (b))
HELPER(char *, text_case, (char *s, int m), (s, m))
HELPER_V(map_blocks_free, (void), ())
HELPER_TV(path_tables_free, (void **t), (t))
HELPER_V(path_static_close, (void), ())
HELPER(int, path_static_init, (void), ())
HELPER(int, strings_close_all, (void), ())
HELPER_V(console_stop_timers, (void), ())
HELPER(int, modal_pump, (void), ())
HELPER_V(clock_wait, (int ms), (ms))
HELPER_TV(list_remove_all, (uint8_t *l), (l))
HELPER_V(mail_queue_clear, (int q), (q))
HELPER_TV(governor_directives, (uint8_t *c), (c))
HELPER_T(int, th_go_reset, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_on_redraw, (void *p), (p))
HELPER_T(int, th_resize, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_sys_close, (void *p), (p))
HELPER_T(int, th_left_click, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_on_left_down, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_left_up, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_right_click, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_on_right_down, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_double, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_nc_move, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_nc_down, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_nc_up, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_button, (void *p, int a), (p, a))
HELPER_T(int, th_post_redraw, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_hit_test, (void *p, int a, int b), (p, a, b))
HELPER_T(int, th_delete, (void *p, int a), (p, a))
HELPER_T(int, th_delete_2, (void *p, int a), (p, a))
HELPER_T(int, th_delete_3, (void *p, int a), (p, a))
HELPER_T(int, th_ed_delete, (void *p, int a), (p, a))
HELPER_T(int, th_replay_delete, (void *p, int a), (p, a))
HELPER_TV(console_dtor, (uint8_t *p), (p))
HELPER_T(void *, console_delete, (uint8_t *p, int f), (p, f))
HELPER_TV(menubar_dtor, (uint8_t *p), (p))
HELPER_T(void *, menubar_delete, (uint8_t *p, int f), (p, f))
HELPER_TV(replay_dtor, (uint8_t *p), (p))
HELPER_T(void *, replay_delete, (uint8_t *p, int f), (p, f))
HELPER_TV(editor_dialog_dtor, (uint8_t *p), (p))
HELPER_T(void *, editor_dialog_delete, (uint8_t *p, int f), (p, f))
HELPER_V(console_static_init, (void), ())
HELPER_V(console_static_exit, (void), ())
HELPER_V(console_times_init, (void), ())
HELPER_V(console_times_exit, (void), ())
HELPER_TV(pair_clear, (int32_t *p), (p))
HELPER_TV(set_word_a34, (uint8_t *p, int v), (p, v))
HELPER_V(monkey_tick, (void), ())
HELPER_TV(replay_mark_add, (uint8_t *w, int x, int y, int f), (w, x, y, f))
HELPER_TV(replay_mark_faction, (uint8_t *w, int x, int y, int f), (w, x, y, f))
HELPER_TV(replay_mark_remove, (uint8_t *w, int x, int y, int f), (w, x, y, f))
HELPER_TV(replay_left_click, (uint8_t *w, int x, int y), (w, x, y))
HELPER_TV(replay_right_click, (uint8_t *w, int x, int y), (w, x, y))
HELPER_T(int, replay_key, (uint8_t *w, int ch, int key), (w, ch, key))
HELPER_V(net_records_init, (void), ())
HELPER_T(void *, fontcache_ctor, (uint8_t *c), (c))
HELPER(int, dplay_registered, (void), ())
HELPER_V(system_close, (void), ())
HELPER_V(tech_picture, (uint8_t *w, int t, int f, int x, int y, int h), (w, t, f, x, y, h))
HELPER_V(faction_noun, (char *o, int f, int p, int g), (o, f, p, g))
HELPER(int, prefs_const_warn, (void), ())
HELPER(int, prefs_const_rules, (void), ())
HELPER_T(int, pop_init_plain, (void *p), (p))
HELPER_V(autosave_remove_newest, (void), ())

// Runs `orig` then `ours` (each a statement that may set the int `r`) with the popup calls recorded, the text buffer,
// the says' words and the scratch popup compared, and the answers and calls compared.
#define RUN(name, fmt, a, orig, ours)                                                                    \
    do {                                                                                                 \
        struct hook_writes w_ = {0};                                                                     \
        hooks_writes_add(&w_, strbuf(), 0x100);                                                          \
        hooks_writes_add(&w_, says_word(0), 8);                                                          \
        hooks_writes_add(&w_, scratch_pop, sizeof scratch_pop);                                          \
        hooks_writes_add(&w_, name_buf, sizeof name_buf);                                                \
        hooks_writes_add(&w_, game_at(0x945a60), 0x58);                                                  \
        for (int e_ = 0; e_ < extra_n; e_++) hooks_writes_add(&w_, extra[e_].p, extra[e_].n);            \
        int r_[2] = {0, 0};                                                                              \
        rec_thread = pthread_self();                                                                     \
        rec_n[0] = rec_n[1] = 0;                                                                         \
        memset(rec_extra, 0, sizeof rec_extra);                                                          \
        hooks_writes_begin(&w_);                                                                         \
        hooks_nested++;                                                                                  \
        rec_side = 0;                                                                                    \
        {                                                                                                \
            int r = 0;                                                                                   \
            orig;                                                                                        \
            r_[0] = r;                                                                                   \
        }                                                                                                \
        hooks_nested--;                                                                                  \
        hooks_writes_middle(&w_);                                                                        \
        rec_side = 1;                                                                                    \
        {                                                                                                \
            int r = 0;                                                                                   \
            ours;                                                                                        \
            r_[1] = r;                                                                                   \
        }                                                                                                \
        rec_side = -1;                                                                                   \
        stats_##name.calls++;                                                                            \
        const char *diff_ = hooks_writes_end(&w_, r_[1], r_[0]);                                         \
        if (diff_) hooks_mismatch(&stats_##name, "(" fmt ") %s", a, diff_);                              \
        else if (rec_n[0] != rec_n[1] || memcmp(rec_log[0], rec_log[1], sizeof(struct call_rec) * (size_t)rec_n[0]) || \
                 memcmp(rec_extra[0], rec_extra[1], sizeof rec_extra[0]))                                \
            hooks_mismatch(&stats_##name, "(" fmt ") the popup calls differ (%d, original %d)", a, rec_n[1], \
                           rec_n[0]), rec_dump();                                                        \
        hooks_ui_release();                                                                              \
    } while (0)
#define CHECK_INT(name, fmt, a, ...) RUN(name, fmt, a, r = (int)(intptr_t)orig_##name(__VA_ARGS__), r = (int)(intptr_t)name(__VA_ARGS__))
#define CHECK_VOID(name, fmt, a, ...) RUN(name, fmt, a, orig_##name(__VA_ARGS__), name(__VA_ARGS__))

static uint32_t seed;
static int rnd(int n) {
    seed = seed * 1103515245u + 12345u;
    return n > 0 ? (int)((seed >> 16) % (unsigned)n) : 0;
}
static uint32_t fake_now;
static uint32_t STD fake_time(void) { return fake_now; }

// The game logic's uncalled functions, with the map, the bases, the factions and the globals they touch compared.
static void logic_sweep(void) {
    uint8_t *map = *(uint8_t **)game_at(0x94a30c);
    if (!map || map_x() <= 0 || map_y() <= 0) return;
    extra_n = 0;
#define EXTRA(ptr, size) (extra[extra_n].p = (ptr), extra[extra_n++].n = (size))
    EXTRA(map, (size_t)map_half() * (size_t)map_y() * 0x2c);
    EXTRA(game_at(0x90e000), 0x1000);           // the base screen's globals (current base, its yields)
    EXTRA(game_at(0x97d040), 0x134 * 512);      // the bases
    EXTRA(game_at(0x96c9e0), 0x20cc * 8);       // the factions
    EXTRA(game_at(0x946a50), 0x59c * 8);        // the factions' rules records
    EXTRA(game_at(0x93f000), 0x1000);           // the diplomacy globals
    EXTRA(game_at(0x689370), 4);                // the current base's number
    EXTRA(game_at(0x9bb568), 4);                // the game's random number
    EXTRA(game_at(0x939000), 0x1000);           // the Console's words
    EXTRA(game_at(0x93c000), 0x3000);           // the net daemon (the talks' lock)
    EXTRA(scratch_pop2, sizeof scratch_pop2);
#undef EXTRA
    uint8_t **cur_base = (uint8_t **)game_at(0x90ea30), *kept_base = *cur_base;
    int32_t *cur_id = (int32_t *)game_at(0x689370), kept_id = *cur_id;
    for (int i = 0; i < 6; i++) {
        // Every argument drawn first: the checks evaluate their arguments once for each run.
        int f = rnd(8), g = rnd(8), x = rnd(map_x()), y = rnd(map_y()), r = rnd(21);
        int b = *game_base_count > 0 ? rnd(*game_base_count) : -1;
        if (b >= 0 && rnd(2)) {  // a square next to a base, for coast_base_near's second half
            int k = rnd(8);
            x = wrap_x(*(int16_t *)base_rec(b) + ring_dx(k)), y = *(int16_t *)(base_rec(b) + 2) + ring_dy(k);
            if (!on_map(x, y)) x = rnd(map_x()), y = rnd(map_y());
            f = rnd(2) ? base_rec(b)[4] : f;
        }
        if (b >= 0) {
            *cur_base = base_rec(b), *cur_id = b;
            CHECK_INT(base_tile_add, "%d", r, r);
            CHECK_INT(base_tile_sub, "%d", r, r);
            *cur_base = kept_base, *cur_id = kept_id;
        }
        // Units off the map (x < 0) are kept out of scout_square's search, as their squares lie outside the map.
        static uint8_t kept_faction[2048];
        int n = *game_veh_count < 2048 ? *game_veh_count : 2048;
        for (int v = 0; v < n; v++)
            if (kept_faction[v] = veh_rec(v)[0xe], *(int16_t *)veh_rec(v) < 0 || *(int16_t *)(veh_rec(v) + 2) < 0)
                veh_rec(v)[0xe] = 0xff;
        int vf = rnd(2) || n == 0 ? f : veh_rec(rnd(n))[0xe];
        CHECK_INT(scout_square, "%d", vf, vf, x, y);
        for (int v = 0; v < n; v++) veh_rec(v)[0xe] = kept_faction[v];
        CHECK_INT(coast_base_near, "%d", f, f, x, y);
        {  // the factions' bits 0x2000 on the square drawn, so that some get their site
            int32_t *w = (int32_t *)(square(x, y) + 0xc), kept_w[8];
            memcpy(kept_w, w, sizeof kept_w);
            for (int k = 1; k < 8; k++) w[k] = rnd(2) ? w[k] | 0x2000 : w[k] & ~0x2000;
            CHECK_VOID(sites_from_square, "%d", x, x, y);
            memcpy(w, kept_w, sizeof kept_w);
        }
        CHECK_VOID(square_clear_radius, "%d", x, x, y);
        CHECK_VOID(notice_pact_truce, "%d", f, f, g);
        CHECK_VOID(notice_68e62c, "%d", f, f, g);
        CHECK_VOID(notice_68e5d4, "%d", f, f, g);
        int t1 = rnd(8) ? rnd(97) : rnd(2) ? 9999 : -1, t2 = rnd(8) ? rnd(97) : rnd(2) ? t1 : -2, fixed = rnd(2);
        for (size_t k = 0; k < sizeof scratch_pop; k += 4) *(uint32_t *)(scratch_pop + k) = (uint32_t)rnd(3) * 0x1001u;
        for (size_t k = 0; k < sizeof scratch_pop2; k += 4) *(uint32_t *)(scratch_pop2 + k) = (uint32_t)rnd(3) * 0x1001u;
        CHECK_VOID(tech_compare_pops, "%d", t1, scratch_pop, scratch_pop2, t1, t2, fixed);
        if (f != g) {
            int32_t *mood = (int32_t *)game_at(0x93fa74), kept_mood = *mood;
            *mood = rnd(7) - 1;
            CHECK_VOID(ask_trade_maps, "%d", *mood, f, g);
            *mood = kept_mood;
        }
        // The governor's directives for the player's bases, with the popups' answers made up (x_pop's core, then the
        // governor popup for choice 5) and the turn words that gate it set.
        if (*cur_base && tr_gov && tr_xpop5 && tr_dlock && tr_dunlock) {
            int32_t *round = (int32_t *)game_at(0x93a938), *active = (int32_t *)game_at(0x9156b0 + 0x23be8);
            int32_t *player = (int32_t *)game_at(0x939284), kept[3] = {*round, *active, *player};
            uint8_t *humans = (uint8_t *)game_at(0x9a64e8), kept_h = *humans;
            *round = rnd(6) == 0, *active = rnd(6) != 0, *player = rnd(8);
            *humans = (uint8_t)(rnd(4) ? kept_h | 1u << *player : kept_h & ~(1u << *player));
            ans_fn[0] = 0x5bf3f0, ans_val[0] = rnd(8) - 1;
            ans_fn[1] = 0x419a90, ans_val[1] = rnd(2);
            ans_fn[2] = 0x539820, ans_val[2] = rnd(4) == 0;
            int choice = ans_val[0];
            gov_mocked = 1;
            CHECK_VOID(governor_directives, "%d", choice, (uint8_t *)game_at(0x9156b0));
            gov_mocked = 0;
            ans_fn[0] = ans_fn[1] = ans_fn[2] = 0;
            *round = kept[0], *active = kept[1], *player = kept[2], *humans = kept_h;
        }
    }
    extra_n = 0;
}

// The Console's frame handlers on a scratch copy of the Console's object (its virtual base pointer and the 0x80 bytes
// below its Win part through the Win's frame fields), its Win given a made-up vtable whose slot 0x10 records its call,
// and the frame's fields and splitters varied.
static uint8_t cf_obj[0x23d94 + 0x600];
static void console_frame_sweep(void) {
    uint8_t *real = (uint8_t *)game_at(0x939444);
    if (!*(uint8_t **)(real - 0x23d94) || *(int32_t *)(*(uint8_t **)(real - 0x23d94) + 4) != 0x23d94) return;
    uint8_t *t = cf_obj + 0x23d94;
    static void *vt[0x40];
    vt[0x10 / 4] = (void *)fake_slot10;
    extra_n = 0;
    extra[extra_n].p = cf_obj, extra[extra_n++].n = sizeof cf_obj;
    extra[extra_n].p = game_at(0x9b7abc), extra[extra_n++].n = 8;
    extra[extra_n].p = game_at(0x939fd8), extra[extra_n++].n = 8;
    uint8_t *buf = scratch_pop;
    for (int i = 0; i < 12; i++) {
        memcpy(cf_obj, real - 0x23d94, 4);
        memcpy(t - 0x80, real - 0x80, 0x580);
        *(void ***)t = vt;
        // The frame's numbers near the real ones, or small made-up ones.
        static const int fields[] = {0x114, 0x118, 0x11c, 0x140, 0x148, 0x14c, 0x150, 0x154, 0x158, 0x4c4, 0x4c8};
        for (size_t k = 0; k < sizeof fields / sizeof *fields; k++)
            if (rnd(3) == 0) *(int32_t *)(t + fields[k]) = rnd(4) ? rnd(64) - 8 : rnd(1200);
        if (rnd(4) == 0) *(int32_t *)(t + 0x11c) = -1 - rnd(3);
        int width = *(int32_t *)(t + 0x154) - *(int32_t *)(t + 0x14c), height = *(int32_t *)(t + 0x158) - *(int32_t *)(t + 0x150);
        for (int k = 0; k < 4; k++) *(int32_t *)(t - 0x14 + 4 * k) = rnd(5) == 0 ? -1 : rnd(k < 2 ? 1024 : 768);
        *(int32_t *)(t - 0x28) = rnd(40), *(int32_t *)(t - 0x24) = rnd(40), *(int32_t *)(t - 0x54) = rnd(40),
                    *(int32_t *)(t - 0x50) = rnd(40);
        t[-0x6c + 8] = (uint8_t)rnd(256), t[-0x40 + 8] = (uint8_t)rnd(256);
        *(int32_t *)(buf + 0x80) = rnd(1100), *(int32_t *)(buf + 0x84) = rnd(800);
        int32_t *capture = (int32_t *)game_at(0x9b7abc), kept_cap[2] = {capture[0], capture[1]};
        capture[0] = rnd(3) == 0 ? (int32_t)(intptr_t)t : rnd(2) * 0x1234;
        capture[1] = rnd(3) == 0 ? (int32_t)(intptr_t)t : rnd(2) ? 0 : 0x5678;
        // Points over the whole frame, often near its edges, the strip and the splitters.
        int x = rnd(3) ? rnd(width + 40) - 20 : width - 0x5b + rnd(0x40), y = rnd(3) ? rnd(height + 40) - 20 : rnd(0x30);
        if (rnd(3) == 0) x = width - *(int32_t *)(t + 0x118) + rnd(8) - 2;
        if (rnd(3) == 0) y = height - *(int32_t *)(t + 0x11c) + rnd(8) - 2;
        if (rnd(3) == 0) {  // on or near a row splitter at the right edge, the splitters inside the frame's height
            uint8_t *wn = cf_win(t);
            int room = *(int32_t *)(wn + 0x148) - *(int32_t *)(wn + 0x140);
            if (room <= 0) room = 1 + rnd(300), *(int32_t *)(wn + 0x148) = *(int32_t *)(wn + 0x140) + room;
            if (room > 0) *(int32_t *)(t - 0xc) = rnd(room + 1), *(int32_t *)(t - 0x8) = rnd(room + 1);
            x = width - *(int32_t *)(wn + 0x118) + 1 + rnd(4);
            y = cf_base(t) + *(int32_t *)(t - (rnd(2) ? 0xc : 0x8)) + rnd(2 * *(int32_t *)(t - 0x50) + 9) - *(int32_t *)(t - 0x50) - 4;
        }
        CHECK_INT(cf_hit_test, "%d", x, t, x, y);
        int which = rnd(4);
        uint8_t *b = rnd(8) ? buf : NULL;
        CHECK_VOID(cf_draw, "%d", which, t, b, which);
        CHECK_VOID(cf_left_down, "%d", x, t, x, y);
        CHECK_VOID(cf_mouse_move, "%d", x, t, x, y);
        CHECK_VOID(cf_left_up, "%d", x, t, x, y);
        capture[0] = kept_cap[0], capture[1] = kept_cap[1];
    }
    extra_n = 0;
}

// The small functions. The made-up lists' slots record their calls; the free and the clock are mocked around the calls
// that need them.
static void THIS fake_list_take(void *l, void *item) { if (recording()) rec_add(0x104, l, 1, (uint32_t[]){U(item)}, NULL, NULL); }
static void THIS fake_delete(void *o, int a) { if (recording()) rec_add(0x100, o, 1, (uint32_t[]){U(a)}, NULL, NULL); }
static void THIS fake_delete_item(void *o, int a) { if (recording()) rec_add(0x108, o, 1, (uint32_t[]){U(a)}, NULL, NULL); }
static uint32_t fake_step;
static uint32_t STD fake_clock(void) { return fake_now += fake_step; }
// A made-up list at `l` (count, head and current at +0x10, +8, +0xc) with `n` nodes and items in `pool`; the vtable
// serves the list (slot 1), the items (slot 2, or slot 0 through a virtual base at offset 0) and the nodes.
static void fake_list(uint8_t *l, uint8_t *pool, int n) {
    static void *vt[4];
    vt[0] = (void *)fake_delete, vt[1] = (void *)fake_list_take, vt[2] = (void *)fake_delete_item, vt[3] = NULL;
    static void *vb_vt[3];  // the nodes' and the items' (a virtual base offset of 0 in slot 1)
    vb_vt[0] = (void *)fake_delete, vb_vt[1] = NULL, vb_vt[2] = (void *)fake_delete_item;
    memset(l, 0, 0x30);
    *(void ***)l = vt;
    uint8_t *next = NULL;
    for (int i = n - 1; i >= 0; i--) {
        uint8_t *node = pool + 0x40 * i, *item = pool + 0x200 + 0x40 * i;
        memset(node, 0, 0x40), memset(item, 0, 0x40);
        *(void ***)node = vb_vt, *(void ***)item = vb_vt;
        *(uint8_t **)(node + 0xc) = next;
        *(uint8_t **)(node + 8) = rnd(4) ? item : NULL;
        next = node;
    }
    *(uint8_t **)(l + 8) = n || rnd(2) ? next : NULL;
    *(int32_t *)(l + 0x10) = n;
    *(int32_t *)(l + 0x14) = rnd(5), *(int32_t *)(l + 0x18) = rnd(5);
}
// The destructors on a scratch object, their members' destructors recorded (and, for the deleting ones and the
// static exit, the inner destructor too); the virtual base's offset read through a made-up table, the real one or
// another that keeps the writes inside the object.
static uint8_t dt_obj[0x25400] __attribute__((aligned(16)));
static void dtor_sweep(void) {
#define EXTRA(ptr, size) (extra[extra_n].p = (ptr), extra[extra_n++].n = (size))
    if (!tr_dm_0x5e3820 || !tr_dm_0x5d7410 || !tr_dm_0x5fad00 || !tr_dm_0x616200 || !tr_dm_0x5d4dd0 || !tr_dm_0x618ee0 ||
        !tr_dm_0x6252b0 || !tr_dm_0x607da0 || !tr_dm_0x607040 || !tr_dm_0x60e740 || !tr_dm_0x608e10 || !tr_dm_0x609ec0 ||
        !tr_dm_0x6161d0 || !tr_dm_0x5169f0 || !tr_im_0x51d9f0 || !tr_im_0x51dc10 || !tr_im_0x5adf10 || !tr_im_0x4e2240 ||
        !tr_dm_mapclear || !tr_dm_ctor || !tr_dm_vec || !tr_dm_delete || !tr_dm_range || !tr_atexit || !tr_sm_0x51d7d0)
        return;
    static int32_t vt[2];
    extra_n = 0;
    EXTRA(dt_obj, sizeof dt_obj);
    EXTRA(game_at(0x939fd0), 4);
    dtor_mocked = 1, sysclose_mocked = 1;  // sysclose_mocked: the Console's timers' stop 0x51d7d0
    for (int i = 0; i < 2; i++) {
        for (size_t k = 0; k < sizeof dt_obj; k += 4) *(uint32_t *)(dt_obj + k) = (uint32_t)rnd(0x10000) * 0x9e3779b1u;
        // The Console, from its Win part.
        *(int32_t **)dt_obj = vt;
        vt[1] = rnd(2) ? 0x23d94 : 0x1000 + 4 * rnd(0x8000);
        CHECK_VOID(console_dtor, "%d", i, dt_obj + 0x23d94);
        // The replay, its map window part's table 0x2320 in.
        *(int32_t **)(dt_obj + 0x2320) = vt;
        vt[1] = rnd(2) ? 0x21a6c : 0x1000 + 4 * rnd(0x8000);
        CHECK_VOID(replay_dtor, "%d", i, dt_obj);
        uint8_t *at = dt_obj + 4 * rnd(0x100);
        CHECK_VOID(menubar_dtor, "%d", i, at);
        at = dt_obj + 4 * rnd(0x100);
        CHECK_VOID(editor_dialog_dtor, "%d", i, at);
        int off = 4 * rnd(0x40);
        CHECK_VOID(pair_clear, "%d", off, (int32_t *)(dt_obj + off));
        int v = rnd(2000) - 1000;
        CHECK_VOID(set_word_a34, "%d", v, dt_obj + off, v);
        inner_mocked = 1;
        int f = rnd(4);
        CHECK_INT(console_delete, "%d", f, dt_obj + 0x23d94, f);
        f = rnd(4);
        CHECK_INT(menubar_delete, "%d", f, dt_obj, f);
        f = rnd(4);
        CHECK_INT(replay_delete, "%d", f, dt_obj, f);
        f = rnd(4);
        CHECK_INT(editor_dialog_delete, "%d", f, dt_obj, f);
        CHECK_VOID(console_static_init, "%d", i, );
        CHECK_VOID(console_static_exit, "%d", i, );
        CHECK_VOID(console_times_init, "%d", i, );
        CHECK_VOID(console_times_exit, "%d", i, );
        inner_mocked = 0;
    }
    // The auto-play timer, with Windows' PostMessageA and SetCursorPos recorded through their import slots.
    uint32_t *post = (uint32_t *)game_at(0x669314), *setpos = (uint32_t *)game_at(0x669310), kept_post = *post,
             kept_setpos = *setpos;
    uint8_t *view = (uint8_t *)game_at(0x9a64c0), kept_view = *view;
    int32_t *modal = (int32_t *)game_at(0x9b7ae4), kept_modal = *modal, *count = (int32_t *)game_at(0x939fd0),
            kept_count = *count;
    EXTRA(game_at(0x9a64c0), 4);
    EXTRA(game_at(0x9b7ae4), 4);
    *post = (uint32_t)(uintptr_t)rec_post, *setpos = (uint32_t)(uintptr_t)rec_setpos;
    for (int i = 0; i < 6; i++) {
        *count = 97 + rnd(6);
        *modal = rnd(4) == 0;
        *view = (uint8_t)(rnd(2) ? kept_view | 2 : kept_view & ~2);
        ans_fn[0] = 0x625810, ans_val[0] = rnd(3) == 0 ? 0 : rnd(300);
        CHECK_VOID(monkey_tick, "%d", i, );
        ans_fn[0] = 0;
    }
    *post = kept_post, *setpos = kept_setpos;
    *view = kept_view, *modal = kept_modal, *count = kept_count;
    dtor_mocked = 0, sysclose_mocked = 0;
#undef EXTRA
}

static void small_sweep(void) {
    uint8_t *map = *(uint8_t **)game_at(0x94a30c);
    if (!map || map_x() <= 0 || map_y() <= 0) return;
    extra_n = 0;
#define EXTRA(ptr, size) (extra[extra_n].p = (ptr), extra[extra_n++].n = (size))
    EXTRA(game_at(0x952828), 0x34 * 2048);  // the units
    EXTRA(game_at(0x9a6490), 12);
    EXTRA(game_at(0x94a30c), 8);
    EXTRA(game_at(0x945b00), 12);
    EXTRA(game_at(0x93a7b0), 0x200);  // the e-mail queues and their words
    EXTRA(game_at(0x93f660), 4);
    EXTRA(game_at(0x93e99c), 0x19c * 8);  // the NetDaemon's player records
    EXTRA(game_at(0x9b8dd0), 4);          // the input window
    EXTRA(game_at(0x945824), 4);          // the title window
    EXTRA(game_at(0x7d3c40), 0x1c);       // the spare map windows
    EXTRA(game_at(0x696d18), 8);          // the draw scale
    EXTRA(scratch_pop2, sizeof scratch_pop2);
#undef EXTRA
    uint32_t *clock_slot = (uint32_t *)game_at(0x669368), kept_clock = *clock_slot;
    for (int i = 0; i < 6; i++) {
        int x = rnd(map_x()), y = rnd(map_y()), f = rnd(9) - 1, n = *game_veh_count;
        int v = n > 0 ? rnd(n) : -1;
        for (int k = 0; k < 64 && rnd(4); k++) {  // mostly an owned land square
            if ((square(x, y)[0] & 0xe0) >= 0x60 && square(x, y)[5] & 7) break;
            x = rnd(map_x()), y = rnd(map_y());
        }
        {  // mostly a land square owned by another faction, with a treaty (bit 2) and now and then a pact (bit 1)
            uint8_t *sq = square(x, y), kept0 = sq[0], kept5 = sq[5];
            if (rnd(4)) sq[0] = (uint8_t)((sq[0] & 0x1f) | (0x60 + 0x20 * rnd(5)));
            if (rnd(4)) sq[5] = (uint8_t)((sq[5] & ~7) | (1 + rnd(7)));
            int o = sq[5] & 7;
            int32_t *d = f > 0 && o ? (int32_t *)game_at(0x96c9f8 + 0x20cc * f + 4 * o) : NULL, kept_d = d ? *d : 0;
            if (d && rnd(4)) *d = (*d & ~3) | 2 | rnd(4) / 3;
            CHECK_INT(square_pact_owner, "%d", f, x, y, f);
            if (d) *d = kept_d;
            sq[0] = kept0, sq[5] = kept5;
        }
        if (v >= 0 && *(int16_t *)veh_rec(v) >= 0 && *(int16_t *)(veh_rec(v) + 2) >= 0) CHECK_INT(veh_cover_kind, "%d", v, v);
        int dx = rnd(3) ? rnd(7) - 3 : rnd(2000) - 1000, dy = rnd(3) ? rnd(7) - 3 : rnd(2000) - 1000;
        CHECK_INT(direction_of, "%d", dx, dx, dy);
        if (v >= 0) {
            uint8_t kept[0x34], *u = veh_rec(v);
            memcpy(kept, u, sizeof kept);
            *(uint32_t *)(u + 4) = (uint32_t)rnd(0x10000) * 0x10001u ^ (uint32_t)rnd(4) << 24 ^ (uint32_t)rnd(2) << 9;
            u[0x11] = (uint8_t)(rnd(2) ? 0x18 : rnd(30)), u[0x12] = (uint8_t)rnd(4), u[0x13] = (uint8_t)rnd(4);
            CHECK_VOID(veh_state_tidy, "%d", v, v);
            memcpy(u, kept, sizeof kept);
        }
        {  // the preference words made to differ from their copies
            int32_t *pw = (int32_t *)game_at(0x9a6490), kept_pw[3] = {pw[0], pw[1], pw[2]};
            for (int k = 0; k < 3; k++) pw[k] ^= rnd(0x10000);
            CHECK_VOID(prefs_words_restore, "%d", i, );
            pw[0] = kept_pw[0], pw[1] = kept_pw[1], pw[2] = kept_pw[2];
        }
        static const char *const texts[] = {"", "x", "Some debug line"};
        const char *t = texts[rnd(3)];
        int num = rnd(2000) - 1000;
        CHECK_VOID(log_numbered, "%d", num, t, num);
        if (*game_base_count > 0) {
            int b = rnd(*game_base_count);
            if (tr_w0a && tr_w0b && tr_w3a && tr_w3b) CHECK_VOID(base_window_focus, "%d", b, b);
        }
        static const char *const words[] = {"", "alpha", "Beta gamma", "zz9"};
        strcpy(name_buf, words[rnd(4)]);
        int mode = rnd(3);
        RUN(text_case, "%d", mode, r = (int)(orig_text_case(name_buf, mode) - name_buf), r = (int)(text_case(name_buf, mode) - name_buf));
        // The closers run only with their callees mocked (a free, atexit or close that reached the game would take
        // its map, path tables or strings away).
        if (tr_free) {
            free_mocked = 1;
            CHECK_VOID(map_blocks_free, "%d", i, );
            void **pt = (void **)(scratch_pop2 + 0x1000);
            for (int k = 0; k < 3; k++) pt[k] = rnd(3) ? (void *)(uintptr_t)(0x1000 * (k + 1) + rnd(16)) : NULL;
            CHECK_VOID(path_tables_free, "%d", i, pt);
            CHECK_VOID(path_static_close, "%d", i, );
            free_mocked = 0;
        }
        if (tr_atexit) CHECK_INT(path_static_init, "%d", i, );
        if (tr_time_close && tr_labels_free && tr_text_close) {
            CHECK_INT(strings_close_all, "%d", i, );
            CHECK_VOID(console_stop_timers, "%d", i, );
        }
        int32_t *net = (int32_t *)game_at(0x93f660), kept_net = *net;
        *net = rnd(2);
        if (tr_wait_task && tr_daemon_pump) CHECK_INT(modal_pump, "%d", *net, );
        *net = kept_net;
        int ms = rnd(4) ? rnd(100) : 0;
        *clock_slot = (uint32_t)(uintptr_t)fake_clock;
        fake_step = (uint32_t)ms / 3 + 1;
        if (tr_draws && tr_non_input) CHECK_VOID(clock_wait, "%d", ms, ms);
        *clock_slot = kept_clock;
        // The thunks, on a made-up part whose displacement words are drawn; their targets record `this` and the
        // arguments.
        {
            uint8_t *part = scratch_pop2 + 0x2000;
            *(int32_t *)(part - 4) = 0x100 + 4 * rnd(0x400);
            *(int32_t *)(part - 0x448) = 0x100 + 4 * rnd(0x400);
            int a = rnd(1024), b2 = rnd(768);
            void *const targets[] = {tr_tm_0x46b1d0, tr_tm_0x51d7c0, tr_tm_0x46f8c0, tr_tm_0x51ddf0, tr_tm_0x51dc90,
                                     tr_tm_0x4e23c0, tr_tm_0x5ae0b0, tr_tm_0x46eb90, tr_tm_0x46fa00, tr_tm_0x46eba0,
                                     tr_tm_0x46ed30, tr_tm_0x46eff0, tr_tm_0x46ebe0, tr_tm_0x46ec10, tr_tm_0x46ebd0,
                                     tr_tm_0x510110, tr_tm_0x50fb10, tr_tm_0x50fe70, tr_tm_0x50f960, tr_tm_0x50f680};
            int all = 1;
            for (size_t k = 0; k < sizeof targets / sizeof targets[0]; k++) all &= targets[k] != NULL;
            if (!all) goto thunks_done;
            thunk_mocked = 1;
            CHECK_INT(th_go_reset, "%d", a, part, a, b2);
            CHECK_INT(th_on_redraw, "%d", a, part);
            CHECK_INT(th_resize, "%d", a, part, a, b2);
            CHECK_INT(th_sys_close, "%d", a, part);
            CHECK_INT(th_left_click, "%d", a, part, a, b2);
            CHECK_INT(th_on_left_down, "%d", a, part, a, b2);
            CHECK_INT(th_left_up, "%d", a, part, a, b2);
            CHECK_INT(th_right_click, "%d", a, part, a, b2);
            CHECK_INT(th_on_right_down, "%d", a, part, a, b2);
            CHECK_INT(th_double, "%d", a, part, a, b2);
            CHECK_INT(th_nc_move, "%d", a, part, a, b2);
            CHECK_INT(th_nc_down, "%d", a, part, a, b2);
            CHECK_INT(th_nc_up, "%d", a, part, a, b2);
            CHECK_INT(th_button, "%d", a, part, a);
            CHECK_INT(th_post_redraw, "%d", a, part, a, b2);
            CHECK_INT(th_hit_test, "%d", a, part, a, b2);
            CHECK_INT(th_delete, "%d", a, part, a);
            CHECK_INT(th_delete_2, "%d", a, part, a);
            CHECK_INT(th_delete_3, "%d", a, part, a);
            CHECK_INT(th_ed_delete, "%d", a, part, a);
            CHECK_INT(th_replay_delete, "%d", a, part, a);
            thunk_mocked = 0;
        thunks_done:;
        }
        // The replay's markers and input slots on a made-up window (the stop slot of the made-up vtable records).
        {
            uint8_t *w = scratch_pop2;
            for (int k = 0; k < 0x200; k++) {
                int32_t *m = (int32_t *)(w + 0xa20 + 12 * k);
                int used = rnd(8) != 0 || k < 0x100;
                m[0] = used ? rnd(4) : -1 - rnd(2), m[1] = rnd(4), m[2] = rnd(8);
            }
            *(void ***)w = fake_vtable;
            fake_vtable[0xe8 / 4] = (void *)fake_stop;
            int x = rnd(5), y = rnd(5), f = rnd(9) - 1;
            CHECK_VOID(replay_mark_add, "%d", x, w, x, y, f);
            CHECK_VOID(replay_mark_faction, "%d", x, w, x, y, f);
            CHECK_VOID(replay_mark_remove, "%d", x, w, x, y, f);
            CHECK_VOID(replay_left_click, "%d", x, w, x, y);
            CHECK_VOID(replay_right_click, "%d", x, w, x, y);
            CHECK_INT(replay_key, "%d", x, w, x, y);
        }
        {  // the player records' bytes scrambled first, as they stand after a game has used them
            uint8_t kept_r[8][5];
            for (int k = 0; k < 8; k++) {
                uint8_t *r = (uint8_t *)game_at(0x93e99c + 0x19c * k);
                memcpy(kept_r[k], r, 5);
                for (int j = 0; j < 5; j++) r[j] = (uint8_t)rnd(256);
            }
            CHECK_VOID(net_records_init, "%d", i, );
            for (int k = 0; k < 8; k++) memcpy(game_at(0x93e99c + 0x19c * k), kept_r[k], 5);
        }
        {
            uint8_t *c = scratch_pop2 + 0x100 * rnd(4);
            vec_mocked = 1;
            if (tr_vec_ctor) RUN(fontcache_ctor, "%d", i, r = (int)((uint8_t *)orig_fontcache_ctor(c) - c), r = (int)((uint8_t *)fontcache_ctor(c) - c));
            vec_mocked = 0;
        }
        // The registry's check with the three calls swapped in the import table for recorders, on this thread alone
        // (another thread's call would meet the recorder, so the swap lasts only for the check).
        {
            void **slot[3] = {(void **)game_at(0x66900c), (void **)game_at(0x669000), (void **)game_at(0x669010)};
            void *kept_slots[3] = {*slot[0], *slot[1], *slot[2]};
            reg_answer[0] = rnd(4) ? 0 : 2, reg_answer[1] = rnd(4) ? 0 : 2;
            static const char *const values[] = {"Yes", "No", "", "Yess"};
            reg_value = values[rnd(4)];
            *slot[0] = (void *)rec_reg_open, *slot[1] = (void *)rec_reg_query, *slot[2] = (void *)rec_reg_close;
            CHECK_INT(dplay_registered, "%d", (int)reg_answer[0] * 4 + (int)reg_answer[1], );
            *slot[0] = kept_slots[0], *slot[1] = kept_slots[1], *slot[2] = kept_slots[2];
        }
        // system_close with every callee mocked and made-up title and spare map windows that record their deletion.
        {
            static void *vt_obj[2], *vt_base[2], *vt_title[1];
            vt_obj[0] = NULL, vt_obj[1] = (void *)(intptr_t)8, vt_base[0] = (void *)fake_delete, vt_base[1] = NULL;
            vt_title[0] = (void *)fake_delete_item;
            void **title = (void **)game_at(0x945824), *kept_title = *title;
            uint8_t **wins = (uint8_t **)game_at(0x7d3c40), *kept_wins[7];
            memcpy(kept_wins, wins, sizeof kept_wins);
            uint8_t *objs = scratch_pop2 + 0x1c00;
            *title = rnd(2) ? (void *)(objs + 0x100) : NULL;
            *(void ***)(objs + 0x100) = vt_title;
            for (int k = 0; k < 7; k++) {
                wins[k] = rnd(2) ? objs + 0x20 * k : NULL;
                *(void ***)(objs + 0x20 * k) = vt_obj, *(void ***)(objs + 0x20 * k + 8) = vt_base;
            }
            sysclose_mocked = 1;
            if (tr_sm_0x4c5d90 && tr_sm_0x43c1a0 && tr_sm_0x5c98e0 && tr_sm_0x51d7d0 && tr_sm_0x59a2d0 && tr_sm_0x590e90)
                CHECK_VOID(system_close, "%d", i, );
            sysclose_mocked = 0;
            *title = kept_title;
            memcpy(wins, kept_wins, sizeof kept_wins);
        }
        {
            int32_t *scale = (int32_t *)game_at(0x691e6c), kept_scale[2] = {scale[0], scale[1]};
            if (rnd(2)) scale[0] = rnd(3) - 1 + rnd(2) * 4, scale[1] = 1 + rnd(8);
            uint8_t *w = rnd(4) ? scratch_pop2 : NULL;
            int t = rnd(0x60), fl = rnd(4), x = rnd(800), y = rnd(600), h = rnd(300) - 50;
            spr3_mocked = 1;
            if (tr_spr3) CHECK_VOID(tech_picture, "%d", t, w, t, fl, x, y, h);
            spr3_mocked = 0;
            scale[0] = kept_scale[0], scale[1] = kept_scale[1];
        }
        {
            int f = rnd(8), pl = rnd(4) - 1, g = rnd(5) - 1;
            strcpy(name_buf, rnd(2) ? "" : "The ");
            CHECK_VOID(faction_noun, "%d", f * 100 + pl * 10 + g, name_buf, f, pl, g);
        }
        CHECK_INT(prefs_const_warn, "%d", i, );
        CHECK_INT(prefs_const_rules, "%d", i, );
        uint8_t *pop = scratch_pop2 + 0x40 * rnd(4);
        bp_init_mocked = 1;
        if (tr_bp_init) CHECK_INT(pop_init_plain, "%d", i, pop);
        bp_init_mocked = 0;
        if (tr_remove) {  // only with the CRT's remove mocked
            remove_mocked = 1;
            CHECK_VOID(autosave_remove_newest, "%d", i, );
            remove_mocked = 0;
        }
        uint8_t *l = scratch_pop2, *pool = scratch_pop2 + 0x100;
        fake_list(l, pool, rnd(3));
        CHECK_VOID(list_remove_all, "%d", *(int32_t *)(l + 0x10), l);
        int q = rnd(8);
        uint8_t kept_q[0x30];
        int32_t kept_w[2] = {at32(0x93a96c + 4 * q), at32(0x93a98c + 4 * q)};
        memcpy(kept_q, game_at(0x93a7b0 + 0x30 * q), 0x30);
        fake_list((uint8_t *)game_at(0x93a7b0 + 0x30 * q), pool, rnd(3));
        *(int32_t *)game_at(0x93a96c + 4 * q) = rnd(9), *(int32_t *)game_at(0x93a98c + 4 * q) = rnd(9);
        CHECK_VOID(mail_queue_clear, "%d", q, q);
        memcpy(game_at(0x93a7b0 + 0x30 * q), kept_q, 0x30);
        *(int32_t *)game_at(0x93a96c + 4 * q) = kept_w[0], *(int32_t *)game_at(0x93a98c + 4 * q) = kept_w[1];
    }
    extra_n = 0;
}

static void helpers_sweep(void) {
    seed = (uint32_t)*game_turn * 2654435761u + 7u;
    static const char *const labels[] = {"FOOBAR", "x", "", "LONG LABEL"};
    for (int i = 0; i < 6; i++) {
        // Every argument drawn first: the checks evaluate their arguments once for each run.
        int f = rnd(8), n = rnd(4) ? rnd(200000) - 100000 : rnd(20);
        const char *l = labels[rnd(4)], *l2 = labels[rnd(4)];
        int x = rnd(80), y = rnd(80), v = rnd(3) ? rnd(*game_veh_count) : -1 - rnd(5), proto = rnd(64);
        void *fn = (void *)(intptr_t)rnd(100), *sprite = (void *)(intptr_t)(rnd(2) * 0x1234);
        int b5 = rnd(5) - 1, id = rnd(40), sa = rnd(9), sb = rnd(9), flags = rnd(0x1000);
        int tech = rnd(89) - 1, cat = rnd(2), a = rnd(2000) - 1000, b = rnd(2) ? rnd(30) + 1 : -rnd(30) - 1;
        int li = rnd(20), g = rnd(3), pl = rnd(2);
        strbuf()[0] = 0, strcpy(strbuf(), rnd(2) ? "" : "pre ");
        CHECK_VOID(say_num, "%d", n, n);
        CHECK_INT(say_line, "%d", f, l, f, x, y);
        CHECK_INT(veh_x_or, "%d", v, v);
        CHECK_INT(faction_304, "%d", f, f);
        CHECK_INT(faction_2e4_says, "%d", f, f);
        CHECK_INT(popp_plain, "%d", f, l, l2, fn);
        CHECK_VOID(say_stats_p, "%d", proto, proto);
        CHECK_VOID(netmsg_wait, "%d", i, l, l2);
        CHECK_VOID(netmsg_nowait, "%d", i, l, l2);
        for (size_t k = 0; k < sizeof scratch_pop; k += 4) *(uint32_t *)(scratch_pop + k) = (uint32_t)rnd(3) * 0x1001u;
        CHECK_INT(pop_exec, "%d", i, scratch_pop, b5);
        CHECK_INT(pop_item, "%d", i, scratch_pop, l, id);
        CHECK_VOID(pop_sprite, "%d", i, scratch_pop, sprite, sa, sb);
        CHECK_INT(pop_start_flags, "%d", i, scratch_pop, l, flags);
        CHECK_INT(faction_34_says, "%d", f, f);
        CHECK_INT(faction_4c_says, "%d", f, f);
        CHECK_INT(faction_3ac_says, "%d", f, f);
        CHECK_INT(faction_64, "%d", f, f);
        CHECK_INT(faction_e4, "%d", f, f);
        CHECK_INT(faction_164, "%d", f, f);
        CHECK_INT(faction_1e4, "%d", f, f);
        CHECK_VOID(say_tech_buf, "%d", tech, tech, cat);
        CHECK_INT(round_to, "%d", a, a, b);
        if (*(int32_t **)game_at(0x9b90f8)) CHECK_VOID(say_label, "%d", li, li);
        CHECK_VOID(say_fixed, "%d", i, );
        CHECK_VOID(says_set, "%d", g, g, pl);
        CHECK_INT(pop_exec0, "%d", i, scratch_pop);
        CHECK_INT(pop_start, "%d", i, scratch_pop, l);
    }
    // The script popups' variants: every argument a different number, so that one passed in the wrong place shows.
    for (int i = 0; i < 3; i++) {
        str f = labels[rnd(4)], l = labels[rnd(4)], t = rnd(3) ? labels[rnd(4)] : NULL;
        int v[8];
        for (int k = 0; k < 8; k++) v[k] = 100 * (k + 1) + rnd(100);
        CHECK_INT(xp_350, "%d", i, f, l, t, v[0], v[1]);
        CHECK_INT(xp_450, "%d", i, l, v[0], v[1], v[2], v[3]);
        CHECK_INT(xp_600, "%d", i, l, v[0], v[1], v[2], v[3]);
        CHECK_INT(xp_630, "%d", i, f, l, v[0], v[1]);
        CHECK_INT(xp_660, "%d", i, f, l, v[0], v[1], v[2], v[3]);
        CHECK_INT(xp_690, "%d", i, l, v[0], v[1], v[2], v[3]);
        CHECK_INT(xp_6c0, "%d", i, l, v[0], v[1], v[2], v[3], v[4], v[5]);
        CHECK_INT(xp_6f0, "%d", i, f, l, t, v[0], v[1], v[2]);
        CHECK_INT(xp_730, "%d", i, f, l, t, v[0], v[1], v[2], v[3], v[4]);
        CHECK_INT(xp_770, "%d", i, f, l, v[0], v[1], v[2], v[3]);
        CHECK_INT(xp_7a0, "%d", i, f, l, v[0], v[1], v[2], v[3], v[4], v[5]);
        CHECK_INT(xp_800, "%d", i, l, v[0], v[1], v[2], v[3], v[4]);
        CHECK_INT(xp_860, "%d", i, f, l, v[0], v[1], v[2], v[3], v[4]);
        CHECK_INT(xp_890, "%d", i, l, v[0], v[1], v[2], v[3], v[4]);
        CHECK_INT(xp_8c0, "%d", i, l, v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
        CHECK_INT(xp_900, "%d", i, f, l, v[0], v[1], v[2], v[3], v[4]);
        CHECK_INT(xp_ae0, "%d", i, f, l, v[0], v[1], v[2]);
        CHECK_INT(xp_b10, "%d", i, l, v[0], v[1], v[2]);
        CHECK_INT(xp_b40, "%d", i, f, l, t, v[0], v[1]);
        CHECK_INT(xp_b80, "%d", i, l, t, v[0], v[1]);
        CHECK_INT(xp_d30, "%d", i, f, l, v[0]);
        CHECK_INT(xp_d50, "%d", i, l, v[0]);
    }
    // The help-link class's names, each kind over a range of its ids (the counts are the game's table sizes).
    if (*(int32_t **)game_at(0x9b90f8)) {
        for (int i = 0; i < 4; i++) {
            int d = rnd(2);
            for (int which = 0; which < 10; which++) {
                strbuf()[0] = 0, name_buf[0] = 0;
                if (rnd(2)) strcpy(name_buf, "x");
                switch (which) {
                case 0: { int id = rnd(4); CHECK_VOID(name_reactor, "%d", id, name_buf, id, d); break; }
                case 1: { int id = rnd(26); CHECK_VOID(name_weapon, "%d", id, name_buf, id, d); break; }
                case 2: { int id = rnd(10); CHECK_VOID(name_armor, "%d", id, name_buf, id, d); break; }
                case 3: { int id = rnd(9); CHECK_VOID(name_chassis, "%d", id, name_buf, id, d); break; }
                case 4: break;  // (0x590910 is say_facility, unittext.c's)
                case 5: { int id = rnd(64); CHECK_VOID(name_project, "%d", id, name_buf, id, d); break; }
                case 6: { int id = rnd(29); CHECK_VOID(name_ability, "%d", id, name_buf, id, d); break; }
                case 7: { int id = rnd(4); CHECK_VOID(name_social, "%d", id, name_buf, id, d); break; }
                case 8: { int id = rnd(64); CHECK_VOID(name_unit, "%d", id, name_buf, id, d); break; }
                case 9: { int id = rnd(88); CHECK_VOID(name_tech, "%d", id, name_buf, id, d); break; }
                }
            }
        }
    }
    // The help-link class on scratch objects; the kind table is saved, given made-up functions for the items'
    // checks, and put back.
    {
        uint32_t *table = (uint32_t *)game_at(0x945a60), kept[22];
        memcpy(kept, table, sizeof kept);
        uint8_t *list = (uint8_t *)scratch_pop, *item = list + 0x400;
        for (int i = 0; i < 4; i++) {
            memset(list, rnd(2) ? 0 : 0x11, 0x210);
            RUN(kind_table_init, "%d", i, r = (int)((uint8_t *)orig_kind_table_init((uint32_t *)list) - list),
                      r = (int)((uint8_t *)kind_table_init((uint32_t *)list) - list));
            *(int32_t *)(list + 0x200) = rnd(3) ? rnd(0x80) : 0x7e + rnd(4);
            int16_t id = (int16_t)(rnd(0x10000) - 0x8000);
            uint8_t k = (uint8_t)rnd(256), x = (uint8_t)rnd(256);
            CHECK_VOID(list_add, "%d", *(int32_t *)(list + 0x200), list, id, k, x);
            CHECK_VOID(list_clear, "%d", i, list);
            void *o = (void *)(uintptr_t)rnd(0x1000), *n = (void *)(uintptr_t)rnd(0x1000);
            CHECK_VOID(kind_set, "%d", i, (struct kind_entry *)list, o, n);
            for (int e = 0; e < 11; e++) {
                table[2 * e] = rnd(4) ? (uint32_t)(uintptr_t)fake_opens[e % 4] : 0;
                table[2 * e + 1] = rnd(4) ? (uint32_t)(uintptr_t)fake_names[(e + 1) % 4] : 0;
            }
            struct kind_entry *ke = (struct kind_entry *)table + rnd(11);
            int a = rnd(1000), b = rnd(1000), c = rnd(2);
            CHECK_VOID(kind_open, "%d", a, ke, a);
            CHECK_VOID(kind_name, "%d", a, ke, a, b, c);
            item[0] = (uint8_t)rnd(256), item[1] = 0, item[2] = (uint8_t)rnd(11), item[3] = (uint8_t)rnd(256);
            CHECK_VOID(item_name, "%d", item[2], item, a, b);
            CHECK_VOID(item_open, "%d", item[2], item);
        }
        RUN(kind_table_static, "%d", 0, r = (int)(uintptr_t)orig_kind_table_static(),
                  r = (int)(uintptr_t)kind_table_static());
        memcpy(table, kept, sizeof kept);
    }
    // The leftovers: the copy, the buffer's clear, the demo screen's handlers on a scratch window with the made-up
    // vtable, and the deleted-unit list on a scratch list.
    {
        static const char *srcs[] = {"", "a", "Gaians", "a rather longer name than the buffer"};
        fake_vtable[0xe8 / 4] = (void *)fake_stop, fake_vtable[0xf8 / 4] = (void *)fake_redraw;
        uint8_t *w = scratch_pop;
        uint8_t *humans = (uint8_t *)game_at(0x9a64e8), kept_humans = *humans;
        for (int i = 0; i < 8; i++) {
            const char *src = srcs[rnd(4)];
            int n = 1 + rnd(12);
            memset(name_buf, 'x', 32);
            CHECK_VOID(copy_cut, "%d", n, name_buf, src, n);
            strcpy(strbuf(), rnd(2) ? "text" : "");
            CHECK_VOID(strbuf_clear, "%d", i, );
            memset(w, 0, 0xa80);
            *(void ***)w = fake_vtable;
            *(int32_t *)(w + 0xa18) = rnd(3) - 1;
            for (int b = 0; b < 3; b++) {
                int32_t *r = (int32_t *)(w + 0xa44 + 0x10 * b);
                r[0] = rnd(400), r[1] = rnd(300), r[2] = r[0] + rnd(200), r[3] = r[1] + rnd(200);
            }
            CHECK_VOID(demo_timer, "%d", i, w);
            int key = rnd(3) ? (int[]){0xd, 0x1b, 0x20, 0x41}[rnd(4)] : rnd(0x100);
            CHECK_INT(demo_key, "%d", key, w, 0, key);
            int x = rnd(700), y = rnd(600);
            CHECK_VOID(demo_click, "%d", x, w, x, y);
            for (int k = 0; k < 24; k++) {
                w[0x3c * k] = (uint8_t)(rnd(3) ? rnd(256) : 0xff);
                *(int32_t *)(w + 0x3c * k + 4) = rnd(6);
            }
            *humans = (uint8_t)rnd(256);
            int id = rnd(8), f = rnd(9);
            CHECK_INT(del_find, "%d", id, w, id);
            CHECK_VOID(del_mark, "%d", id, w, id, f);
        }
        *humans = kept_humans;
    }
    // The rest of the module's checks run as a sweep: each check puts the memory back as it was, and drops the calls it
    // held (the popups, the text variables), so nothing they change reaches the game.
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    logic_sweep();
    console_frame_sweep();
    small_sweep();
    dtor_sweep();
    hooks_sweeping = sweeping;
    // The timeGetTime thunk, with the import slot pointed at a made-up clock.
    uint32_t *slot = (uint32_t *)game_at(0x669368), kept = *slot;
    *slot = (uint32_t)(uintptr_t)fake_time;
    fake_now = 0x1234567u + (uint32_t)rnd(1000);
    CHECK_INT(time_get, "%d", 0, );
    *slot = kept;
}

static const struct hook helpers_hooks[] = {
    HOOK(0x50b8a0, say_num, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),
    HOOK(0x50b8d0, say_line, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x14),
    HOOK(0x50b8f0, veh_x_or, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x50b910, faction_304, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x50b930, faction_2e4_says, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    HOOK(0x50b970, popp_plain, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x10),
    HOOK(0x50b9a0, say_stats_p, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x50b9c0, netmsg_wait, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x50b9e0, netmsg_nowait, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x558fc0, pop_exec, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x558fe0, pop_item, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x559000, pop_sprite, 0x55, 0x8b, 0xec, 0x8b, 0x81, 0x74, 0x22, 0x00, 0x00),
    HOOK(0x559040, pop_start_flags, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x559060, faction_34_says, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    HOOK(0x5590a0, faction_4c_says, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    HOOK(0x5590e0, faction_64, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x559100, faction_e4, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x559120, faction_164, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x559140, faction_1e4, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x559160, faction_3ac_says, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    HOOK(0x5591a0, say_tech_buf, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x559210, round_to, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x5a5880, say_label, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x5a58b0, say_fixed, 0x68, 0x20, 0x28, 0x68, 0x00),
    HOOK(0x5a58d0, time_get, 0xff, 0x25, 0x68, 0x93, 0x66, 0x00),
    HOOK(0x5a58e0, says_set, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK_CALL(0x5a5900, pop_exec0, 0x6a, 0x00, 0x6a, 0x00, 0xe8, 0xf7, 0xcc, 0x05, 0x00),  // push 0; push 0; call 0x602600
    HOOK(0x5a5990, pop_start, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
#define ARG(o) 0x55, 0x8b, 0xec, 0x8b, 0x45, o
    HOOK(0x590c20, kind_table_init, 0x8b, 0xc1, 0xc7, 0x40, 0x08, 0x00, 0x00, 0x00, 0x00),
    HOOK_CALL(0x590500, kind_table_static, 0xb9, 0x60, 0x5a, 0x94, 0x00, 0xe9, 0x16, 0x07, 0x00, 0x00),
    HOOK(0x590cb0, kind_set, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x590cd0, kind_open, 0x55, 0x8b, 0xec, 0x8b, 0x01),
    HOOK(0x590cf0, kind_name, 0x55, 0x8b, 0xec, 0x8b, 0x41, 0x04),
    HOOK(0x590d10, item_name, 0x55, 0x8b, 0xec, 0x33, 0xc0),
    HOOK(0x590d40, item_open, 0x33, 0xc0, 0x8a, 0x41, 0x02),
    HOOK(0x590d60, list_clear, 0xc7, 0x81, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00),
    HOOK(0x590d70, list_add, 0x55, 0x8b, 0xec, 0x8b, 0x81, 0x00, 0x02, 0x00, 0x00),
    HOOK(0x584d30, copy_cut, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x500120, strbuf_clear, 0xc6, 0x05, 0xa0, 0x86, 0x9b, 0x00, 0x00),
    HOOK(0x524340, demo_timer, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),
    HOOK(0x524370, demo_key, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x5243a0, demo_click, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08),
    HOOK(0x52dd10, del_find, 0x55, 0x8b, 0xec, 0xa0, 0xe8, 0x64, 0x9a, 0x00),
    HOOK(0x52dd50, del_mark, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x08),
    HOOK(0x590510, name_reactor, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),
    HOOK(0x5905c0, name_weapon, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),
    HOOK(0x5906f0, name_armor, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),
    HOOK(0x590800, name_chassis, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),
    HOOK(0x590990, name_project, ARG(0x0c)),
    HOOK(0x590a10, name_social, ARG(0x0c)),
    HOOK(0x590aa0, name_ability, ARG(0x0c)),
    HOOK(0x590b30, name_tech, ARG(0x0c)),
    HOOK(0x590ba0, name_unit, ARG(0x0c)),
    HOOK(0x5bf350, xp_350, ARG(0x10)),
    HOOK(0x5bf450, xp_450, ARG(0x18)),
    HOOK(0x5bf600, xp_600, ARG(0x18)),
    HOOK(0x5bf630, xp_630, ARG(0x14)),
    HOOK(0x5bf660, xp_660, ARG(0x1c)),
    HOOK(0x5bf690, xp_690, ARG(0x18)),
    HOOK(0x5bf6c0, xp_6c0, ARG(0x20)),
    HOOK(0x5bf6f0, xp_6f0, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x10),
    HOOK(0x5bf730, xp_730, ARG(0x10)),
    HOOK(0x5bf770, xp_770, ARG(0x1c)),
    HOOK(0x5bf7a0, xp_7a0, ARG(0x24)),
    HOOK(0x5bf800, xp_800, ARG(0x1c)),
    HOOK(0x5bf860, xp_860, ARG(0x20)),
    HOOK(0x5bf890, xp_890, ARG(0x1c)),
    HOOK(0x5bf8c0, xp_8c0, ARG(0x24)),
    HOOK(0x5bf900, xp_900, ARG(0x20)),
    HOOK(0x5bfae0, xp_ae0, ARG(0x18)),
    HOOK(0x5bfb10, xp_b10, ARG(0x14)),
    HOOK(0x5bfb40, xp_b40, ARG(0x10)),
    HOOK(0x5bfb80, xp_b80, ARG(0x0c)),
    HOOK(0x5bfd30, xp_d30, ARG(0x10)),
    HOOK(0x5bfd50, xp_d50, ARG(0x0c)),
    HOOK(0x4e7e50, base_tile_add, 0x55, 0x8b, 0xec, 0x8b, 0x15, 0x30, 0xea, 0x90, 0x00),
    HOOK(0x4e7f80, base_tile_sub, 0x55, 0x8b, 0xec, 0x8b, 0x15, 0x30, 0xea, 0x90, 0x00),
    HOOK(0x500380, scout_square, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c),
    HOOK(0x565160, coast_base_near, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x10),
    HOOK(0x579ff0, sites_from_square, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08),
    HOOK(0x592480, square_clear_radius, 0x55, 0x8b, 0xec, 0xa1, 0xf0, 0xfa, 0x68, 0x00),
    HOOK(0x55d040, notice_pact_truce, 0x55, 0x8b, 0xec, 0x53, 0x56, 0x57),
    HOOK(0x55d190, notice_68e62c, 0x55, 0x8b, 0xec, 0x56, 0x57),
    HOOK(0x55c730, notice_68e5d4, 0x55, 0x8b, 0xec, 0x56, 0x57),
    HOOK(0x5bde20, tech_compare_pops, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x54),
    HOOK(0x545d60, ask_trade_maps, 0x55, 0x8b, 0xec, 0x56, 0x57),
    HOOK(0x50f680, cf_hit_test, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    HOOK(0x50f960, cf_draw, 0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08),
    HOOK(0x50fb10, cf_left_down, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),
    HOOK(0x50fe70, cf_left_up, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56),
    HOOK(0x510110, cf_mouse_move, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56),
    HOOK(0x591e90, square_pact_owner, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x10),
    HOOK(0x5b61a0, veh_cover_kind, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x5a6510, direction_of, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x5b5e10, veh_state_tidy, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x59e950, prefs_words_restore, 0xa1, 0x64, 0xb4, 0x94, 0x00),
    HOOK(0x51e6f0, log_numbered, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x50, 0x01, 0x00, 0x00),
    HOOK(0x54dc90, base_window_focus, 0x55, 0x8b, 0xec, 0x56, 0xb9, 0x70, 0x4d, 0x83, 0x00),
    HOOK(0x58fb70, text_case, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),
    HOOK(0x590e90, map_blocks_free, 0xa1, 0x0c, 0xa3, 0x94, 0x00),
    HOOK(0x59a2d0, path_tables_free, 0x56, 0x8b, 0xf1, 0x8b, 0x06),
    HOOK(0x59a1c0, path_static_close, 0xa1, 0x00, 0x5b, 0x94, 0x00),
    HOOK(0x59a1b0, path_static_init, 0x68, 0xc0, 0xa1, 0x59, 0x00),
    HOOK_CALL(0x58f430, strings_close_all, 0xe8, 0x0b, 0x00, 0xf8, 0xff),
    HOOK(0x50f440, console_stop_timers, 0xb9, 0xb0, 0x9e, 0x93, 0x00),
    HOOK(0x51f2c0, modal_pump, 0xa1, 0x60, 0xf6, 0x93, 0x00),
    HOOK(0x50dd90, clock_wait, 0x55, 0x8b, 0xec, 0x53, 0x56),
    HOOK(0x538ec0, list_remove_all, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),
    HOOK(0x51de30, th_go_reset, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK(0x51de40, th_on_redraw, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK(0x51de50, th_resize, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK_CALL(0x51de60, th_sys_close, 0x2b, 0x49, 0xfc, 0xe9, 0x58, 0xf9, 0xff, 0xff),
    HOOK(0x51de80, th_left_click, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK(0x51de90, th_on_left_down, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK(0x51dea0, th_left_up, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK(0x51deb0, th_right_click, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK(0x51dec0, th_on_right_down, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK(0x51dee0, th_double, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK_CALL(0x51def0, th_nc_move, 0x2b, 0x49, 0xfc, 0xe9, 0x18, 0x22, 0xff, 0xff),
    HOOK_CALL(0x51df00, th_nc_down, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0x1c, 0xff, 0xff),
    HOOK_CALL(0x51df10, th_nc_up, 0x2b, 0x49, 0xfc, 0xe9, 0x58, 0x1f, 0xff, 0xff),
    HOOK(0x51df20, th_button, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x28, 0x23, 0x00, 0x00),
    HOOK_CALL(0x51df30, th_post_redraw, 0x2b, 0x49, 0xfc, 0xe9, 0x28, 0x1a, 0xff, 0xff),
    HOOK_CALL(0x51df40, th_hit_test, 0x2b, 0x49, 0xfc, 0xe9, 0x38, 0x17, 0xff, 0xff),
    HOOK_CALL(0x51dde0, th_delete, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0x00, 0x00, 0x00),
    HOOK(0x51df50, th_delete_2, 0x2b, 0x89, 0xb8, 0xfb, 0xff, 0xff),
    HOOK(0x51df70, th_delete_3, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
    HOOK(0x4e23f0, th_ed_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
    HOOK(0x5ae0e0, th_replay_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
    HOOK(0x5ad470, replay_mark_add, 0x55, 0x8b, 0xec, 0x56, 0x33, 0xc0),
    HOOK(0x5ad4c0, replay_mark_faction, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x0c),
    HOOK(0x5ad500, replay_mark_remove, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x0c),
    HOOK(0x5ad3b0, replay_left_click, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    HOOK(0x5ad3c0, replay_right_click, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    HOOK(0x5ad440, replay_key, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    HOOK(0x52db40, net_records_init, 0xb8, 0x9e, 0xe9, 0x93, 0x00),
    HOOK(0x559290, fontcache_ctor, 0x56, 0x68, 0xe0, 0x8e, 0x61, 0x00),
    HOOK(0x52a9b0, dplay_registered, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x18),
    HOOK_CALL(0x58f250, system_close, 0xe8, 0x3b, 0x6b, 0xf3, 0xff),
    HOOK(0x5be2a0, tech_picture, 0x55, 0x8b, 0xec, 0x57, 0x8b, 0x7d, 0x0c),
    HOOK(0x58f4f0, faction_noun, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x00, 0x02, 0x00, 0x00),
    HOOK(0x59db20, prefs_const_warn, 0xb8, 0xa9, 0xc3, 0x03, 0x00),
    HOOK(0x59db30, prefs_const_rules, 0xb8, 0x0e, 0x1a, 0x00, 0x00),
    HOOK_CALL(0x59d3a0, pop_init_plain, 0x6a, 0x00, 0x6a, 0x00, 0xe8, 0x07, 0x42, 0x06, 0x00),
    HOOK(0x5abd10, autosave_remove_newest, 0x68, 0x64, 0x0f, 0x69, 0x00),
    HOOK(0x516da0, governor_directives, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c),
    HOOK(0x51e480, mail_queue_clear, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x08),
    HOOK(0x51d9f0, console_dtor, SEH, 0x68, 0x16, 0xd2, 0x65, 0x00),
    HOOK(0x51ddf0, console_delete, 0x55, 0x8b, 0xec, 0x56, 0x8d, 0xb1, 0x6c, 0xc2, 0xfd, 0xff),
    HOOK(0x51dc10, menubar_dtor, SEH, 0x68, 0x44, 0xd2, 0x65, 0x00),
    HOOK(0x51dc90, menubar_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x5adf10, replay_dtor, SEH, 0x68, 0x42, 0x24, 0x66, 0x00),
    HOOK(0x5ae0b0, replay_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x4e2240, editor_dialog_dtor, SEH, 0x68, 0x02, 0xc6, 0x65, 0x00),
    HOOK(0x4e23c0, editor_dialog_delete, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK(0x50e850, console_static_init, 0x6a, 0x01, 0xb9, 0xb0, 0x56, 0x91, 0x00),
    HOOK(0x50e870, console_static_exit, 0xb9, 0x44, 0x94, 0x93, 0x00),
    HOOK(0x50e9b0, console_times_init, 0xb9, 0x88, 0x56, 0x91, 0x00),
    HOOK(0x50e9f0, console_times_exit, 0xb9, 0x28, 0x56, 0x91, 0x00),
    HOOK(0x50ea30, pair_clear, 0xc7, 0x01, 0x00, 0x00, 0x00, 0x00),
    HOOK(0x589750, set_word_a34, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x50e890, monkey_tick, 0xa1, 0xd0, 0x9f, 0x93, 0x00),
};
extern struct hook_module netlife_module;
struct hook_module helpers_module = {"helpers", helpers_hooks, HOOK_COUNT(helpers_hooks), helpers_sweep, &netlife_module, -1};
