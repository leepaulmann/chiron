// Unit test for the phrase engine, with stand-ins for the text reader, parse_string and the labels: no game files needed.
#include <stdio.h>
#include <string.h>

#include "../src/engine/game.h"
#include "../src/engine/phrase.h"

static int failures;
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (expr);                                                    \
        if (got_ != (want)) {                                                 \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)
#define EXPECT_STR(expr, want)                                                    \
    do {                                                                          \
        const char *got_ = (expr);                                                \
        if (strcmp(got_, (want))) {                                               \
            printf("FAIL %s = \"%s\", expected \"%s\"\n", #expr, got_, (want)); \
            failures++;                                                           \
        }                                                                         \
    } while (0)

static uint8_t image[0x600000];  // the game's memory from 0x400000, for its strings and the pronoun buffer
static void put(uint32_t addr, const char *s) { strcpy((char *)image + (addr - 0x400000), s); }

static struct faction_def defs[FACTION_COUNT];
static int32_t gender = -5, plural = -5;

// parse_string: the line in brackets, so the directive built can be seen.
static void parse_string_stub(char *src, char *dst) { sprintf(dst, "[%s]", src); }

// The labels: their numbers as text.
static char label_text[0x100][8], *labels_array[0x100], **labels = labels_array;
static char *__attribute__((thiscall)) strings_get_stub(void *t, char *s) { return s ? s : "(none)"; }

static uint32_t __attribute__((stdcall)) upper_stub(char *s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z') *s -= 32;
    return 0;
}
static uint32_t(__attribute__((stdcall)) * upper_ptr)(char *) = upper_stub;

// The text reader: a faction file of numbered lines; text_open fails for the files listed as missing.
static char line_buf[512], item_buf[512], *line_ptr = line_buf;
static int lines_read, opens, missing_key, missing_file, says[2], popups;
static const char *grammar_item = "F2";
static int text_open_stub(char *file, char *label) {
    opens++;
    lines_read = 0;
    if (!strcmp(label, "KEY")) return missing_key;
    return missing_file;
}
static void text_get_stub(void) { snprintf(line_buf, sizeof line_buf, "line %d", ++lines_read); }
static int items;
static char *text_item_stub(void) {
    strcpy(item_buf, items++ % 2 ? grammar_item : "the Noun");
    return item_buf;
}
static int parse_says_stub(int slot, char *s, int g, int p) {
    says[slot & 1]++;
    return 0;
}
static int x_pop_stub(char *label, int unk) {
    popups++;
    return 0;
}

int main(void) {
    game_test_image = image;
    put(0x68fa90, "$<"), put(0x68fa94, "M"), put(0x68fa98, "F"), put(0x68fa9c, "N"), put(0x68faa0, "1");
    put(0x68faa8, ":"), put(0x68faac, ">");
    put(0x68fab0, "$<"), put(0x68fab4, "M"), put(0x68fab8, "F"), put(0x68fabc, "N"), put(0x68fac0, "1"), put(0x68fac4, "2");
    put(0x68fac8, ":"), put(0x68facc, ">"), put(0x68fad0, "PLAYERFILE"), put(0x68fadc, "PLAYERFILE");
    for (int i = 0; i < 0x100; i++) snprintf(label_text[i], sizeof label_text[i], "L%x", i), labels_array[i] = label_text[i];
    label_text[0xcf][0] = 'h', label_text[0xcf][1] = 'i', label_text[0xcf][2] = 's';  // "his"
    game_faction_defs = defs, game_parse_string = parse_string_stub, game_labels = &labels;
    game_strings_get = strings_get_stub, game_char_upper = &upper_ptr, game_parse_gender = &gender, game_parse_plural = &plural;
    game_text_open = text_open_stub, game_text_get = text_get_stub, game_text_item = text_item_stub, game_text_line = &line_ptr;
    game_parse_says = parse_says_stub, game_x_pop = x_pop_stub;

    // say_special: the leader's gender letter (none past 2), always number 1; added to the line.
    char s[256] = "A ";
    defs[1].leader_female = 1;
    say_special(s, "word", 1);
    EXPECT_STR(s, "A [$<F1:word>]");
    defs[2].leader_female = 3;
    strcpy(s, "");
    say_special(s, "x", 2);
    EXPECT_STR(s, "[$<1:x>]");
    strcpy(s, "");
    say_special(s, "y", 0);
    EXPECT_STR(s, "[$<M1:y>]");

    // say_noun: the noun's gender and number (number 2 for plural 1, none past 1).
    defs[3].noun_gender = 2, defs[3].noun_plural = 1;
    strcpy(s, "");
    say_noun(s, "z", 3);
    EXPECT_STR(s, "[$<N2:z>]");
    defs[3].noun_gender = 5, defs[3].noun_plural = 2;
    strcpy(s, "");
    say_noun(s, "z", 3);
    EXPECT_STR(s, "[$<:z>]");

    // The grammar item.
    EXPECT(phrase_gender("M1"), 0);
    EXPECT(phrase_gender("f2"), 1);
    EXPECT(phrase_gender("n"), 2);
    EXPECT(phrase_gender("X2"), 0);
    EXPECT(phrase_plural("M2"), 1);
    EXPECT(phrase_plural("M1"), 0);
    EXPECT(phrase_plural("M3"), 0);

    // get_phrase: n + 9 lines down; the second open (the file's own name as section) when the first fails.
    strcpy(defs[1].filename, "gaians"), strcpy(defs[1].search_key, "gaians");
    EXPECT_STR(get_phrase(1, 4), "line 13");
    EXPECT(opens, 1);
    EXPECT_STR(get_phrase(1, -9), "line 13");  // no line read: the last one stays
    EXPECT(lines_read, 0);
    strcpy(defs[1].search_key, "KEY");
    missing_key = 1;
    opens = 0;
    EXPECT_STR(get_phrase(1, 0), "line 9");
    EXPECT(opens, 2);
    EXPECT(popups, 0);
    missing_file = 1;
    EXPECT_STR(get_phrase(1, 0), "(none)");
    EXPECT(popups, 1);
    EXPECT(says[0], 1);
    EXPECT(says[1], 1);
    missing_file = missing_key = 0;

    // get_noun_phrase: the line's first item, with its gender and number from the second.
    items = 0;
    EXPECT_STR(get_noun_phrase(1, 8), "the Noun");
    EXPECT(gender, 1);
    EXPECT(plural, 1);
    grammar_item = "m1";
    get_noun_phrase(1, 8);
    EXPECT(gender, 0);
    EXPECT(plural, 0);

    // The pacts: by the leaders' genders.
    defs[1].leader_female = 1, defs[2].leader_female = 0, defs[4].leader_female = 2;
    EXPECT_STR(get_pact(1), "Lca");
    EXPECT(gender, 1);
    EXPECT(plural, 0);
    EXPECT_STR(get_pact(2), "Lc9");
    EXPECT_STR(get_pacts(4), "Lcc");
    EXPECT(gender, 2);
    EXPECT(plural, 1);
    EXPECT_STR(get_pacts_2(1, 4), "Lcc");
    EXPECT(gender, 1);
    EXPECT_STR(get_pacts_2(1, 2), "Lcb");
    EXPECT(gender, 0);
    EXPECT(plural, 1);
    EXPECT_STR(get_pacts_2(2, 1), "Lcb");
    gender = plural = 7;
    EXPECT_STR(get_pact_hood(1, 4), "Lce");
    EXPECT(gender, 0);
    EXPECT(plural, 0);
    EXPECT_STR(get_pact_hood(2, 4), "Lcd");

    // The pronouns: copied into the game's buffer, capitalised as asked.
    char *buf = (char *)image + (0x945838 - 0x400000);
    EXPECT(get_his_her(2, 0) == buf, 1);
    EXPECT_STR(buf, "his");
    EXPECT_STR(get_his_her(2, 1), "His");
    EXPECT_STR(get_his_her(2, 2), "HIS");
    EXPECT_STR(get_his_her(1, 0), "Ld0");
    EXPECT_STR(get_him_her(2, 0), "Lc7");
    EXPECT_STR(get_him_her(1, 0), "Lc8");
    EXPECT_STR(get_he_she(4, 0), "Ld2");

    if (failures) printf("%d failures\n", failures);
    else printf("ok\n");
    return failures != 0;
}
