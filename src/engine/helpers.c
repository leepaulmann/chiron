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

struct call_rec {
    uint32_t fn, self, arg[5];
    char text[2][32];
};
static struct call_rec rec_log[2][8];
static int rec_n[2], rec_side = -1;
static pthread_t rec_thread;

static int recording(void) { return rec_side >= 0 && pthread_equal(pthread_self(), rec_thread); }
static int rec_add(uint32_t fn, const void *self, int n, const uint32_t *a, const char *t0, const char *t1) {
    if (rec_n[rec_side] >= 8) return 0;
    struct call_rec *r = &rec_log[rec_side][rec_n[rec_side]++];
    memset(r, 0, sizeof *r);
    r->fn = fn, r->self = (uint32_t)(uintptr_t)self;
    for (int i = 0; i < n; i++) r->arg[i] = a[i];
    if (t0) strncpy(r->text[0], t0, sizeof r->text[0] - 1);
    if (t1) strncpy(r->text[1], t1, sizeof r->text[1] - 1);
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

#define MOCK(addr, fn, tr, ...)                                                                            \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)fn, (void *)fn, \
     &tr, &(struct hook_stats){"helpers_mock_" #fn}, 1, 0}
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
};
struct hook_module helpers_mocks_module = {"helpers_mocks", helpers_mock_hooks, HOOK_COUNT(helpers_mock_hooks), NULL,
                                           NULL, -1};

// ---- The checks ----
//
// One macro for all: the original through its trampoline and ours, each with the popup calls recorded, the memory
// in `writes` compared (the text buffer, the says' words, a scratch popup) and the answers and calls compared.

static uint8_t scratch_pop[0x2300];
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
};
extern struct hook_module netlife_module;
struct hook_module helpers_module = {"helpers", helpers_hooks, HOOK_COUNT(helpers_hooks), helpers_sweep, &netlife_module, -1};
