// The phrase engine (block 0x58f610-0x58fd90): the grammar helpers that put a faction's words into the game's sentences.
//
// say_special and say_noun wrap a text in the "$<...>" directive parse_string fills by gender and number (the leader's
// gender for say_special; the faction noun's gender and number for say_noun, which the diplomacy caption uses), and add
// the result to a line. get_phrase and get_noun_phrase read a line of the faction's file (its section, then n + 9 lines
// down); a noun phrase's line ends in an item giving its gender and number, which the game keeps for the next noun in a
// text. get_pact and its kin choose a label ("Pact Brother", "Pact Sister", their plurals, "Pact of Brotherhood" or
// "Sisterhood") by the leaders' genders and set the grammar to go with it; get_his_her, get_him_her and get_he_she copy
// the leader's pronoun into a buffer of the game's, capitalised (first letter or whole word) when asked.
//
// Shadow mode: the string builders are writers checked as such (the line they add to, the grammar words, the pronoun
// buffer). The two phrases open a file, whose buffers come from the C runtime's heap, which a check can't put back; but
// all they write is the line read and the grammar words, so their check runs both unprotected and compares those (as
// name_base's does). Their sweep runs from their own entry, since opening a file loses the line a caller may be reading:
// the game's call it comes before opens the file again anyway. The rest are swept once a turn with each faction, each
// gender and number the faction files allow (and some they don't), and each capitalisation.
//
// Differences from OpenSMACX/Thinker: say_noun (0x58f700) is unnamed in both; get_pacts_2 takes two factions (the
// plural is "Sisters" only when both leaders are women), and the pronouns' second argument is the capitalisation.
#include "phrase.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "shadow.h"

extern struct hook_module phrase_module, monuments_module;
#define PHRASE (&phrase_module)

// The game's strings it reads, by address.
enum {
    S_OPEN = 0x68fa90,  // the directive's start, then the gender letters, number digit, colon and end
    S_MALE = 0x68fa94, S_FEMALE = 0x68fa98, S_NEUTER = 0x68fa9c, S_ONE = 0x68faa0, S_COLON = 0x68faa8, S_CLOSE = 0x68faac,
    S_NOUN_OPEN = 0x68fab0,  // say_noun's own copies
    S_NOUN_MALE = 0x68fab4, S_NOUN_FEMALE = 0x68fab8, S_NOUN_NEUTER = 0x68fabc, S_NOUN_ONE = 0x68fac0, S_NOUN_TWO = 0x68fac4,
    S_NOUN_COLON = 0x68fac8, S_NOUN_CLOSE = 0x68facc,
    S_PHRASE_MISSING = 0x68fad0, S_NOUN_MISSING = 0x68fadc,  // script.txt's popup for a faction file that can't be read
    PRONOUN_BUFFER = 0x945838,
};
// The labels (labels.txt): each a pair, the second for a woman.
enum { L_HIM = 0xc7, L_PACT = 0xc9, L_PACTS = 0xcb, L_PACT_HOOD = 0xcd, L_HIS = 0xcf, L_HE = 0xd1 };

static char *text(uint32_t addr) { return game_at(addr); }
static struct faction_def *def(int faction) { return &game_faction_defs[faction]; }

// ---- The directives ------------------------------------------------------------------------------------------------

void say_special(char *dest, const char *src, int faction) {
    char line[256], out[256];
    line[0] = 0;
    strcat(line, text(S_OPEN));
    int gender = def(faction)->leader_female;
    if (gender == 0) strcat(line, text(S_MALE));
    else if (gender == 1) strcat(line, text(S_FEMALE));
    else if (gender == 2) strcat(line, text(S_NEUTER));
    strcat(line, text(S_ONE));
    strcat(line, text(S_COLON));
    strcat(line, src);
    strcat(line, text(S_CLOSE));
    game_parse_string(line, out);
    strcat(dest, out);
}

void say_noun(char *dest, const char *src, int faction) {
    char line[256], out[256];
    int gender = def(faction)->noun_gender, plural = def(faction)->noun_plural;
    line[0] = 0;
    strcat(line, text(S_NOUN_OPEN));
    if (gender == 0) strcat(line, text(S_NOUN_MALE));
    else if (gender == 1) strcat(line, text(S_NOUN_FEMALE));
    else if (gender == 2) strcat(line, text(S_NOUN_NEUTER));
    if (plural == 0) strcat(line, text(S_NOUN_ONE));
    else if (plural == 1) strcat(line, text(S_NOUN_TWO));
    strcat(line, text(S_NOUN_COLON));
    strcat(line, src);
    strcat(line, text(S_NOUN_CLOSE));
    game_parse_string(line, out);
    strcat(dest, out);
}

// ---- The faction's file ---------------------------------------------------------------------------------------------

int phrase_gender(const char *item) {
    int gender = 0;
    if (item[0] == 'F' || item[0] == 'f') gender = 1;
    if (item[0] == 'N' || item[0] == 'n') gender = 2;
    return gender;
}

int phrase_plural(const char *item) { return item[1] == '2'; }

// Opens the faction's file at its section (or, failing that, at a section named as the file), and reads the line n
// lines below the ninth. Without either, the player is told and the string table's first string is the answer.
static char *read_line(int faction, int n, uint32_t missing) {
    struct faction_def *d = def(faction);
    if (game_text_open(d->filename, d->search_key) && game_text_open(d->filename, d->filename)) {
        game_parse_says(0, d->search_key, -1, -1);
        game_parse_says(1, d->filename, -1, -1);
        game_x_pop(text(missing), 0);
        return game_strings_get(game_strings, NULL);
    }
    for (int i = n + 9; i > 0; i--) game_text_get();
    return NULL;
}

char *get_phrase(int faction, int n) {
    char *failed = read_line(faction, n, S_PHRASE_MISSING);
    return failed ? failed : *game_text_line;
}

char *get_noun_phrase(int faction, int n) {
    char *failed = read_line(faction, n, S_NOUN_MISSING);
    if (failed) return failed;
    char noun[256];
    strcpy(noun, game_text_item());
    const char *grammar = game_text_item();
    *game_parse_gender = phrase_gender(grammar);
    *game_parse_plural = phrase_plural(grammar);
    strcpy(*game_text_line, noun);
    return *game_text_line;
}

// ---- Pacts and pronouns -------------------------------------------------------------------------------------------

static int female(int faction) { return def(faction)->leader_female != 0; }

char *get_pact(int faction) {
    *game_parse_plural = 0;
    *game_parse_gender = def(faction)->leader_female;
    return game_label(L_PACT + female(faction));
}

char *get_pacts(int faction) {
    *game_parse_plural = 1;
    *game_parse_gender = def(faction)->leader_female;
    return game_label(L_PACTS + female(faction));
}

// Sisters only when both leaders are women; the gender word is then 1, else 0.
char *get_pacts_2(int faction, int other) {
    int both = female(faction) && female(other);
    *game_parse_gender = both;
    *game_parse_plural = 1;
    return game_label(L_PACTS + both);
}

char *get_pact_hood(int faction, int other) {
    *game_parse_gender = 0;
    *game_parse_plural = 0;
    return game_label(L_PACT_HOOD + (female(faction) && female(other)));
}

// The pronoun copied into the game's buffer; cap 1 capitalises its first letter, any other non-zero the whole word.
static char *pronoun(int faction, int cap, int label) {
    char *buf = text(PRONOUN_BUFFER);
    strcpy(buf, game_label(label + female(faction)));
    if (cap == 0) return buf;
    if (cap == 1) {
        char first[2] = {buf[0], 0};
        (*game_char_upper)(first);
        buf[0] = first[0];
        return buf;
    }
    (*game_char_upper)(buf);
    return buf;
}

char *get_his_her(int faction, int cap) { return pronoun(faction, cap, L_HIS); }
char *get_him_her(int faction, int cap) { return pronoun(faction, cap, L_HIM); }
char *get_he_she(int faction, int cap) { return pronoun(faction, cap, L_HE); }

// ---- Shadow mode ----------------------------------------------------------------------------------------------------

typedef char *charp;
#define SHADOW_RESULT_charp(v) char *v =
#define SHADOW_INT_charp(v) ((int)(uintptr_t)(v))
#define SHADOW_RETURN_charp(v) return v
#define SHADOW_TAIL_charp(call) return call

#define WRITES_LINE(dest) WRITES(dest, strlen(dest) + 256)
#define WRITES_GRAMMAR do { WRITES(game_parse_gender, 4); WRITES(game_parse_plural, 4); } while (0)
#define WRITES_PRONOUN WRITES(text(PRONOUN_BUFFER), 32)

SHADOW_WRITER(PHRASE, void, say_special, (char *a, const char *b, int c), (a, b, c), WRITES_LINE(a), "\"%s\", %d", b, c)
SHADOW_WRITER(PHRASE, void, say_noun, (char *a, const char *b, int c), (a, b, c), WRITES_LINE(a), "\"%s\", %d", b, c)
SHADOW_WRITER(PHRASE, charp, get_pact, (int a), (a), WRITES_GRAMMAR, "%d", a)
SHADOW_WRITER(PHRASE, charp, get_pacts, (int a), (a), WRITES_GRAMMAR, "%d", a)
SHADOW_WRITER(PHRASE, charp, get_pacts_2, (int a, int b), (a, b), WRITES_GRAMMAR, "%d, %d", a, b)
SHADOW_WRITER(PHRASE, charp, get_pact_hood, (int a, int b), (a, b), WRITES_GRAMMAR, "%d, %d", a, b)
SHADOW_WRITER(PHRASE, charp, get_his_her, (int a, int b), (a, b), WRITES_PRONOUN, "%d, %d", a, b)
SHADOW_WRITER(PHRASE, charp, get_him_her, (int a, int b), (a, b), WRITES_PRONOUN, "%d, %d", a, b)
SHADOW_WRITER(PHRASE, charp, get_he_she, (int a, int b), (a, b), WRITES_PRONOUN, "%d, %d", a, b)

// The phrases: both runs unprotected, the line read and the grammar words compared, the original's kept.
typedef char *phrase_fn(int faction, int n);
static phrase_fn *orig_get_phrase, *orig_get_noun_phrase;
static struct hook_stats stats_get_phrase = {"get_phrase"}, stats_get_noun_phrase = {"get_noun_phrase"};
static char *check_line(phrase_fn *orig, phrase_fn *ours, struct hook_stats *s, int faction, int n) {
    int32_t gender = *game_parse_gender, plural = *game_parse_plural;
    hooks_nested++;
    char *want = orig(faction, n);
    hooks_nested--;
    char want_text[512];
    snprintf(want_text, sizeof want_text, "%s", want);
    int32_t want_gender = *game_parse_gender, want_plural = *game_parse_plural;
    *game_parse_gender = gender, *game_parse_plural = plural;
    // The line read is left in the reader's buffer: scrubbed, so that a run of ours that reads nothing is seen.
    if (want == *game_text_line) strcpy(want, "(scrubbed)");
    char *got = ours(faction, n);
    if (got != want || strcmp(got, want_text) || *game_parse_gender != want_gender || *game_parse_plural != want_plural)
        hooks_mismatch(s, "(%d, %d) = \"%.60s\" %d %d, original \"%.60s\" %d %d", faction, n, got, *game_parse_gender,
                       *game_parse_plural, want_text, want_gender, want_plural);
    if (got == want) strcpy(want, want_text);
    *game_parse_gender = want_gender, *game_parse_plural = want_plural;
    return want;
}
static char *check_get_phrase(int faction, int n) {
    return check_line(orig_get_phrase, get_phrase, &stats_get_phrase, faction, n);
}
static char *check_get_noun_phrase(int faction, int n) {
    return check_line(orig_get_noun_phrase, get_noun_phrase, &stats_get_noun_phrase, faction, n);
}

// Once a turn: each faction's lines, some way down its section (and the ones the game reads). From a phrase's own
// entry, or from the module's sweep when no file is open (none being read, then): the reader is then put back as it
// was, its file closed again and its line and item as they were.
enum { TEXT_READER = 0x9b7ba0, TEXT_READER_SIZE = 0x164, TEXT_FILE = 0x9b7cf4, TEXT_BUFFER_SIZE = 512 };
static int32_t files_turn = -1;
static unsigned files_slice;
static void sweep_files(void);
static void sweep_files_closed(void) {
    if (files_turn == *game_turn || *(void **)text(TEXT_FILE)) return;
    static uint8_t reader[TEXT_READER_SIZE];
    static char line[TEXT_BUFFER_SIZE], item[TEXT_BUFFER_SIZE];
    memcpy(reader, text(TEXT_READER), sizeof reader);
    memcpy(line, *game_text_line, sizeof line);
    memcpy(item, *game_text_item_buf, sizeof item);
    sweep_files();
    game_text_close();
    memcpy(text(TEXT_READER), reader, sizeof reader);
    memcpy(*game_text_line, line, sizeof line);
    memcpy(*game_text_item_buf, item, sizeof item);
}
static void sweep_files(void) {
    if (files_turn == *game_turn) return;
    files_turn = *game_turn;
    files_slice++;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    int32_t gender = *game_parse_gender, plural = *game_parse_plural;
    for (int f = 1; f < FACTION_COUNT; f++) {
        if (!def(f)->filename[0]) continue;
        check_get_phrase(f, (int)(files_slice + f) % 13);
        check_get_phrase(f, 0xd);
        check_get_noun_phrase(f, (int)(files_slice * 3 + f) % 13);
        check_get_noun_phrase(f, 8);
        check_get_noun_phrase(f, 0xa);
    }
    *game_parse_gender = gender, *game_parse_plural = plural;
    hooks_sweeping = sweeping;
}

#define PHRASE_ENTRY(name)                                \
    static char *shadow_##name(int faction, int n) {      \
        if (hooks_nested) return orig_##name(faction, n); \
        if (shadow_bypass()) return name(faction, n);     \
        stats_##name.calls++;                             \
        shadow_tick(PHRASE);                              \
        sweep_files();                                    \
        return check_##name(faction, n);                  \
    }
PHRASE_ENTRY(get_phrase)
PHRASE_ENTRY(get_noun_phrase)

// Once a turn: every faction with each gender and number (the faction's own, then made up, out of range too), with
// texts of words (one for each gender, and for each gender and number) and of variables, each pact against each other faction, and each pronoun at each capitalisation.
static unsigned slice;
static void phrase_sweep(void) {
    if (!*game_map) return;
    slice++;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    static const char *const texts[] = {"brother:sister:sibling", "a:b:c:d:e:f", "$NAME3 of the $FACTION3", "", "$<M1:x>"};
    for (int round = 0; round < 2; round++)
        for (int f = 0; f < FACTION_COUNT; f++) {
            struct faction_def *d = def(f);
            int32_t leader = d->leader_female, gender = d->noun_gender, plural = d->noun_plural;
            if (round) {
                d->leader_female = (int32_t)((slice + f) % 4);
                d->noun_gender = (int32_t)((slice + 2 * f) % 4);
                d->noun_plural = (int32_t)((slice + f) % 3);
            }
            for (unsigned i = 0; i < sizeof texts / sizeof texts[0]; i++) {
                char line[512] = "Said: ";
                check_say_special(line, texts[i], f);
                check_say_noun(line, texts[i], f);
            }
            check_get_pact(f);
            check_get_pacts(f);
            for (int o = 0; o < FACTION_COUNT; o++) check_get_pacts_2(f, o), check_get_pact_hood(f, o);
            for (int cap = 0; cap < 3; cap++) check_get_his_her(f, cap), check_get_him_her(f, cap), check_get_he_she(f, cap);
            d->leader_female = leader, d->noun_gender = gender, d->noun_plural = plural;
        }
    hooks_sweeping = sweeping;
    sweep_files_closed();
}

#define PUSH_EBP_MOV_EBP_ESP 0x55, 0x8b, 0xec
static const struct hook phrase_hooks[] = {
    HOOK(0x58f610, say_special, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x00, 0x02, 0x00, 0x00),       // sub esp, 0x200
    HOOK(0x58f700, say_noun, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x00, 0x02, 0x00, 0x00),          // sub esp, 0x200
    HOOK(0x58f810, get_phrase, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x4d, 0x08),                           // mov ecx, [ebp+8]
    HOOK(0x58f8b0, get_noun_phrase, PUSH_EBP_MOV_EBP_ESP, 0x81, 0xec, 0x00, 0x01, 0x00, 0x00),   // sub esp, 0x100
    HOOK(0x58f9d0, get_pact, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),                             // mov eax, [ebp+8]
    HOOK(0x58fa20, get_pacts, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x58fa70, get_pacts_2, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x58fb00, get_pact_hood, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x58fbc0, get_his_her, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x58fc50, get_him_her, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
    HOOK(0x58fce0, get_he_she, PUSH_EBP_MOV_EBP_ESP, 0x8b, 0x45, 0x08),
};
struct hook_module phrase_module = {"phrase", phrase_hooks, HOOK_COUNT(phrase_hooks), phrase_sweep, &monuments_module, -1};
