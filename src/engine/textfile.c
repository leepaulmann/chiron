// The game's text file reader, the text variables of its messages, its debug log, its little random number
// generators and a few small helpers, reimplemented from terranx.exe 2.0's disassembly. Names follow OpenSMACX
// (GPL-3.0-or-later) where it has them.
//
// The Text class (0x5fd880 .. 0x5fe270) reads a script file a line at a time with the C runtime's fgets: open
// finds the file in the game's folders (a name with no extension gets ".txt") and, given a label, the "#LABEL" line,
// seeking first to the offset a text index holds for it; get reads the next line, with the line feed and the spaces
// at both ends taken off. The game's script reader (text_open, text_get, text_string, text_item_string,
// text_close) is one global Text at 0x9b7ba0. A text index (four at 0x9b7d08) lists a file's labels and their
// offsets, read from a file mapping (make_index); text_make_index fills the first free one and text_clear_index
// empties them all.
//
// parse_num, parse_say and parse_says fill the text variables a message's $NUMn and $WORDn take (slots 0 to 9): a
// number, or a text with its gender and number (a negative one takes the defaults at 0x9bbfec and 0x9bbff0).
//
// The debug log (logfile.txt, its name made by a static initializer at 0x9bbff8) is written by log_say and its kin
// only when log_set_state has switched it on and the word at 0x9bc004 is clear; the game switches it off at start, so
// nothing is written in play. The Console's sync dump keeps a log object of its own (0x625fb0 .. 0x6260f0).
//
// The generators: one in an object (a word of state; the base screen, the reports and the map's terrain drawing
// keep one), and the game's at 0x9bb568. Both are a linear congruence (x * 0x19660d + 0x3c6ef35f) whose low half
// word scales the range; lo and hi are swapped when lo is the larger. Seeding answers the old seed (the original
// swaps the two with xors).
//
// The helpers: range (a clamp in which the low bound wins when the bounds cross), clear_council_notify_one,
// clear_scenario (the scenario's victory conditions back to their defaults), swap_ints (swapped with xors, so a
// pointer swapped with itself is zeroed), fixed_div (16.16 division), rfind_char (the C runtime's search back from
// an end pointer to just after a start), the polygon filler's edge set-up (f_626470) and pcx_dimensions (a picture
// file's size from its header).
//
// Checks. The text readers open files and allocate, so a check can't run them twice on a rewound copy of the game:
// their game calls in shadow mode run the original, and CHIRON_RULES_CHECK=1 compares them, since rules.c's check
// has the original's readers use the original's library and Chiron's readers Chiron's (rules_side), and compares the
// game's memory after each, the Text objects, the line and item buffers and the C runtime's FILE table included. The
// stringlist loader's Text calls (the Datalinks) are compared by the Datalinks' scenes. The text variables, the
// generators and the helpers are writers checked on each call and swept each turn; the log's writers run the
// original in shadow mode, and the sweep has each log written by the original and by Chiron into two files of its
// own and compares them. pcx_dimensions is checked unprotected on each game call (it opens a file mapping), its two
// outputs and answer compared.
//
// Left to the original: the static initializer 0x5fd400 (it clears the global Text and gets its two 0x200-byte buffers
// from mem_get, with its atexit handler 0x5fd460: run again outside the entry point they would leak the buffers and free
// them twice at exit) and 0x625f20 (it makes the log's name and empties the log); and the colour tables' builders
// (compare_palettes 0x422f20, colortables_init_faction 0x423000, colortables_init 0x423570), which wait on files with the
// clock and write cache files of their own. The text indexes' initializer 0x5fd4e0 is in statinit.c's table.
// The reader's buffer set-ups (0x5fd4c0, 0x5fd4d0) and the seed's (0x625700 and its exit handler 0x625720) are hooked
// with the same code in every mode and seen by text_life.scene; the edge ring (0x6252a0, 0x6252b0, 0x6252c0), which no
// game code reads back, is checked by the sweep on a scratch ring.
// The closes, text_close (0x5fd530), Text's shutdown (0x5fd970) and close (0x5fd9d0), are hooked with the same code in
// every mode: what they leave (the global or a Text's file closed, the buffers freed) is seen by text_life.scene's host
// step on a scratch Text, since in a game the reader's next open writes over it.
//
// Differences from OpenSMACX: text_get answers the line, empty, when fgets fails, but NULL at the end of the file;
// Text_open's label search reads at most 0x1ff characters a line and compares case-blind; parse_num and parse_say
// take a negative slot and write before their tables, as the original does.
#include "textfile.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "dialog.h"
#include "game.h"
#include "rules.h"
#include "shadow.h"

extern struct hook_module textfile_module;
#define TF (&textfile_module)

static inline void *at(uint32_t addr) { return game_at(addr); }
#define I32(addr) (*(int32_t *)at(addr))
static inline char *gtext(uint32_t addr) { return (char *)at(addr); }

_Static_assert(sizeof(struct text_file) == 0x160, "Text");
_Static_assert(offsetof(struct text_file, cursor) == 0x150, "Text.cursor");
_Static_assert(offsetof(struct text_file, file) == 0x154, "Text.file");
_Static_assert(sizeof(struct text_index) == 0x118, "text index");
_Static_assert(offsetof(struct text_index, count) == 0x100, "text index count");
_Static_assert(offsetof(struct text_index, unk_104) == 0x104, "text index arena");
_Static_assert(sizeof(struct poly_edge) == 0x24, "edge");

enum {
    TEXT_GLOBAL = 0x9b7ba0,  // the script reader's Text
    TEXT_LINE = 0x9b7d00,    // char *: the line buffer make_index reads into
    TEXT_SLOTS = 0x9b7d08,   // the four text indexes
    FOUND_PATH = 0x9b8398,   // the path the game's folders found last
    STRINGS = 0x9b90d8,      // the string table
    S_TXT = 0x696e68, S_RT = 0x696e7c, S_RT_2 = 0x696e80, S_HASH = 0x696e84, S_SEEKING = 0x696e88,

    PARSE_PLURAL = 0x9bb570, PARSE_NUM = 0x9bb598, PARSE_GENDER = 0x9bb5c0, PARSE_TEXT = 0x9bb5e8,  // [10] each; text 256
    PARSE_END = 0x9bbfe8,
    DEF_GENDER = 0x9bbfec, DEF_PLURAL = 0x9bbff0,

    LOG_NAME = 0x9bbff8,  // char *: logfile.txt
    LOG_OFF = 0x9bbffc,   // non-zero: the log is off
    LOG_STOP = 0x9bc004,  // non-zero: no log is written, the object's either
    S_LOG_WT = 0x697380, S_LOG_WT_2 = 0x697384, S_LOG_AT = 0x697388, S_LOG_FMT5 = 0x69738c, S_LOG_FMT4 = 0x69739c,
    S_LOG_AT_HEX = 0x6973ac, S_LOG_HEX5 = 0x6973b0, S_LOG_HEX4 = 0x6973c8,

    RANDOM_SEED = 0x9bb568,
    COUNCIL_NOTIFY = 0x703dec, COUNCIL_NOTIFY_2 = 0x703e0c,  // [8] each
    SCENARIO = 0x94b4c0,       // the victory conditions: six words
    RULES_SCEN_A = 0x949854, RULES_SCEN_B = 0x949858, RULES_SCEN_C = 0x94985c, DIFF_LEVEL = 0x9a64c4,
    POLY_END = 0x9bc010, POLY_VERTS = 0x9bc018, POLY_COUNT = 0x9bc038,
    S_PCF = 0x696cfc, S_PCG = 0x696d04, S_PCX = 0x696d0c, VIDEO_MODE = 0x9bc054,
};

// The C runtime's functions the reader uses, by address.
typedef char *(*fgets_fn)(char *, int, void *);
typedef int (*rewind_fn)(void *);
typedef const void *(*memchr_fn)(const void *, int, size_t);
typedef int (*isupper_fn)(int);
typedef int (*fprintf_fn)(void *, const char *, ...);
typedef void(TF_THIS *arena_shrink_fn)(void *, int);
static char *c_fgets(char *s, int n, void *f) { return ((fgets_fn)at(0x64726a))(s, n, f); }
static int c_rewind(void *f) { return ((rewind_fn)at(0x6472cc))(f); }
static const void *c_memchr(const void *p, int c, size_t n) { return ((memchr_fn)at(0x6473f0))(p, c, n); }
static int c_isupper(int c) { return ((isupper_fn)at(0x64697a))(c); }
static fprintf_fn c_fprintf(void) { return (fprintf_fn)at(0x647815); }
static void arena_shrink(void *a) { ((arena_shrink_fn)at(0x5d45e0))(a, 1); }
static int at_eof(void *file) { return ((uint8_t *)file)[0xc] & 0x10; }

static struct text_file *global(void) { return at(TEXT_GLOBAL); }
static struct text_index *slots(void) { return at(TEXT_SLOTS); }

// ---- The Text class ---------------------------------------------------------------------------------------------

// Buffers of `size` bytes for the line and the item (the item's only if the line's was had); nothing open.
struct text_file *TF_THIS text_obj_init(struct text_file *t, int size) {
    t->name[0] = 0;
    t->cursor = NULL, t->file = NULL, t->line = NULL, t->item = NULL;
    t->line = game_mem_get((size_t)size);
    if (t->line) t->item = game_mem_get((size_t)size);
    return t;
}

static int close_file(struct text_file *t) {
    int r = 0;
    if (t->file) {
        r = game_fclose(t->file);
        t->file = NULL;
    }
    return r;
}

// The file closed and the buffers freed.
int TF_THIS text_obj_shutdown(struct text_file *t) {
    close_file(t);
    if (t->line) game_free(t->line), t->line = NULL;
    if (t->item) game_free(t->item), t->item = NULL;
    return 0;
}

int TF_THIS text_obj_close(struct text_file *t) { return close_file(t); }

// The line read into the buffer, without its line feed and the spaces round it.
static void clean_line(char *s) {
    kill_lf(s);
    purge_spaces(s);
}

// Opens the file (or, with no name, goes on with the one open, from its start when a label is wanted) and, given a
// label, reads up to its "#LABEL" line, case-blind, which is then the line read. With an index holding the label,
// the search starts at its offset and goes round to the start of the file once. 0 when found, 1 (the file closed)
// when not.
int TF_THIS text_obj_open(struct text_file *t, const char *name, const char *label) {
    int again = 0;
    if (name) {
        strcpy(t->name, name);
        if (!strchr(t->name, '.')) strcat(t->name, gtext(S_TXT));
        close_file(t);
        t->file = game_env_open(t->name, gtext(S_RT));
        if (!t->file) return 1;
        strcpy(t->path, gtext(FOUND_PATH));
    } else if (t->file) {
        again = 1;
    } else {
        t->file = game_env_open(t->name, gtext(S_RT_2));
        if (!t->file) return 1;
        strcpy(t->path, gtext(FOUND_PATH));
    }
    if (!label) return 0;
    char want[0x40];
    strcpy(want, gtext(S_HASH));
    strcat(want, label);
    for (int i = 0; i < 4; i++) {
        struct text_index *x = &slots()[i];
        if (!x->count) continue;
        int offset = text_index_search(x, t->name, label);
        if (offset >= 0) {
            game_log_say5(gtext(S_SEEKING), (char *)label, offset, 0, 0);
            game_fseek(t->file, offset, 0);
            again = 1;
            break;
        }
    }
    for (;;) {
        if (at_eof(t->file)) {
            if (!again) break;
            again = 0;
            c_rewind(t->file);
        }
        if (!c_fgets(t->line, 0x1ff, t->file)) break;
        clean_line(t->line);
        if (!game_stricmp(want, t->line)) {
            t->cursor = t->line;
            return 0;
        }
    }
    close_file(t);
    return 1;
}

// The next line: NULL at the end of the file (the line emptied), the line emptied when it can't be read, else the
// line, which is then where the items are taken from.
static char *get_line(struct text_file *t) {
    if (at_eof(t->file)) {
        t->line[0] = 0;
        return NULL;
    }
    if (!c_fgets(t->line, 0x1ff, t->file)) {
        t->line[0] = 0;
        return t->line;
    }
    clean_line(t->line);
    t->cursor = t->line;
    return t->line;
}

char *TF_THIS text_obj_get(struct text_file *t) { return get_line(t); }

// The labels of a script file and their offsets, from a mapping of the whole file: each line that starts with '#'
// and a capital letter (read into the reader's line buffer, cleaned as a line read) is added to the index's arena as
// its offset and the name after the '#'.
int TF_THIS text_obj_make_index(struct text_index *x, const char *name) {
    struct game_mfile m;
    game_mfile_ctor(&m);
    game_dialog_data_close(x->unk_104);
    x->count = 0;
    strcpy(x->name, name);
    if (!strchr(x->name, '.')) strcat(x->name, gtext(S_TXT));
    const char *base = (const char *)game_mfile_open(&m, x->name, 0);
    if (base) {
        const char *end = base + game_get_file_size(m.handle, NULL);
        game_dialog_data_alloc(x->unk_104, 0x8000);
        for (const char *p = base; p < end;) {
            const char *nl = c_memchr(p, '\n', (size_t)(end - p));
            if (!nl) break;
            char *line = *(char **)at(TEXT_LINE);
            memcpy(line, p, (size_t)(nl - p + 1));
            clean_line(line);
            if (line[0] == '#' && c_isupper((int8_t)line[1])) {
                char *e = game_string_alloc(x->unk_104, (int)strlen(line + 1) + 5);
                *(int32_t *)e = (int32_t)(p - base);
                strcpy(e + 4, line + 1);
                x->count++;
            }
            p = nl + 1;
        }
        arena_shrink(x->unk_104);
        game_mfile_release(&m);
    }
    game_mfile_close(&m);
    return 0;
}

// ---- The script reader ------------------------------------------------------------------------------------------

int text_close(void) { return close_file(global()); }
int text_open(const char *name, const char *label) { return text_obj_open(global(), name, label); }
char *text_get(void) { return get_line(global()); }
// The same, the line kept in the string table.
char *text_string(void) { return game_strings_put(at(STRINGS), get_line(global())); }
// The next item of the line (up to a comma, spaces off both ends) kept in the string table.
char *text_item_string(void) {
    struct text_file *t = global();
    char *p = t->cursor, *out = t->item;
    while (*p && *p != ',') *out++ = *p++;
    t->cursor = p;
    *out = 0;
    if (*p) t->cursor = p + 1;
    purge_spaces(t->item);
    return game_strings_put(at(STRINGS), t->item);
}

// The first free text index made of the file. With none free the original answers its loop's end pointer.
int text_make_index(const char *name) {
    for (int i = 0; i < 4; i++)
        if (!slots()[i].count) return text_obj_make_index(&slots()[i], name);
    return (int)game_va(TEXT_SLOTS + 4 * 0x118 + 0x100);
}

int text_clear_index(void) {
    for (int i = 0; i < 4; i++) {
        struct text_index *x = &slots()[i];
        if (x->count) game_dialog_data_close(x->unk_104), x->count = 0;
    }
    return 0;
}

// ---- The text variables -----------------------------------------------------------------------------------------

int parse_num(int slot, int value) {
    if (slot > 9) return 3;
    I32(PARSE_NUM + 4 * slot) = value;
    return 0;
}

static void parse_set(int slot, const char *text, int gender, int plural) {
    I32(PARSE_GENDER + 4 * slot) = gender < 0 ? I32(DEF_GENDER) : gender;
    I32(PARSE_PLURAL + 4 * slot) = plural < 0 ? I32(DEF_PLURAL) : plural;
    char *buf = gtext(PARSE_TEXT + 0x100 * slot);
    buf[0] = 0;
    strcat(buf, text);
}

// `text` is a string table entry (string_get passes anything at or below the table's base as the base).
int parse_say(int slot, int text, int gender, int plural) {
    if (slot > 9) return 3;
    parse_set(slot, game_strings_get(at(STRINGS), (char *)(intptr_t)text), gender, plural);
    return 0;
}

int parse_says(int slot, const char *text, int gender, int plural) {
    if (!text || slot > 9) return 3;
    parse_set(slot, text, gender, plural);
    return 0;
}

// ---- The debug log ----------------------------------------------------------------------------------------------

static void *log_open(const char *name, uint32_t mode) { return game_env_open(name, gtext(mode)); }
static int log_on(void) { return *(char **)at(LOG_NAME) && !I32(LOG_OFF) && !I32(LOG_STOP); }

// Empties the log (the name isn't checked).
int log_reset(void) {
    void *f = log_open(*(char **)at(LOG_NAME), S_LOG_WT_2);
    return f ? game_fclose(f) : 0;
}

// A line of the log: the text (and the second text, if any) and three numbers, in decimal or in hexadecimal.
static void log_line(void *f, uint32_t fmt5, uint32_t fmt4, const char *text, const char *text2, int a, int b, int c) {
    if (text2) c_fprintf()(f, gtext(fmt5), text, text2, a, b, c);
    else c_fprintf()(f, gtext(fmt4), text, a, b, c);
    game_fclose(f);
}

void log_say5(const char *text, const char *text2, int a, int b, int c) {
    if (!log_on()) return;
    void *f = log_open(*(char **)at(LOG_NAME), S_LOG_AT);
    if (f) log_line(f, S_LOG_FMT5, S_LOG_FMT4, text, text2, a, b, c);
}
void log_say(const char *text, int a, int b, int c) {
    if (!log_on()) return;
    void *f = log_open(*(char **)at(LOG_NAME), S_LOG_AT);
    if (f) log_line(f, 0, S_LOG_FMT4, text, NULL, a, b, c);
}
void log_say_hex(const char *text, const char *text2, int a, int b, int c) {
    if (!log_on()) return;
    void *f = log_open(*(char **)at(LOG_NAME), S_LOG_AT_HEX);
    if (f) log_line(f, S_LOG_HEX5, S_LOG_HEX4, text, text2, a, b, c);
}
void log_say_hex_2(const char *text, int a, int b, int c) {
    if (!log_on()) return;
    void *f = log_open(*(char **)at(LOG_NAME), S_LOG_AT_HEX);
    if (f) log_line(f, 0, S_LOG_HEX4, text, NULL, a, b, c);
}
// Non-zero switches the log on.
void log_set_state(int on) { I32(LOG_OFF) = on == 0; }

struct debug_log *TF_THIS dlog_ctor(struct debug_log *l) {
    l->name = NULL, l->off = 0;
    return l;
}
void TF_THIS dlog_close(struct debug_log *l) {
    if (l->name) game_free(l->name), l->name = NULL;
}
// Takes a copy of the name and empties the file: 0x10 for no name, 4 when out of memory, 6 when the file can't be
// made, else 0.
int TF_THIS dlog_init(struct debug_log *l, const char *name) {
    if (!name) return 0x10;
    dlog_close(l);
    l->name = game_mem_get(strlen(name) + 1);
    if (!l->name) return 4;
    l->name[0] = 0;
    strcat(l->name, name);
    void *f = log_open(name, S_LOG_WT);
    if (!f) return 6;
    game_fclose(f);
    return 0;
}
int TF_THIS dlog_reset(struct debug_log *l) {
    void *f = log_open(l->name, S_LOG_WT_2);
    return f ? game_fclose(f) : 0;
}
void TF_THIS dlog_say(struct debug_log *l, const char *text, const char *text2, int a, int b, int c) {
    if (!l->name || l->off || I32(LOG_STOP)) return;
    void *f = log_open(l->name, S_LOG_AT);
    if (f) log_line(f, S_LOG_FMT5, S_LOG_FMT4, text, text2, a, b, c);
}

// ---- The random number generators -------------------------------------------------------------------------------

static int draw(uint32_t *seed, int lo, int hi) {
    if (lo > hi) {
        int t = lo;
        lo = hi, hi = t;
    }
    *seed = *seed * 0x19660du + 0x3c6ef35fu;
    return lo + (int)(((uint32_t)(hi - lo) * (*seed & 0xffff)) >> 16);
}

uint32_t *TF_THIS rng_ctor(uint32_t *r) {
    *r = 0;
    return r;
}
void TF_THIS rng_clear(uint32_t *r) { *r = 0; }

// A ring of ten 0x3c-byte edge records after two words (3, then the next record's index): the constructor (0x6252a0),
// its reset (0x6252b0, also the destructor the static initializers register) and the next record (0x6252c0, taken in
// turn, the index wrapping at ten).
uint32_t *TF_THIS edge_ring_ctor(uint32_t *r) {
    r[0] = 3, r[1] = 0;
    return r;
}
void TF_THIS edge_ring_reset(uint32_t *r) { r[0] = 3, r[1] = 0; }
uint32_t *TF_THIS edge_ring_next(uint32_t *r) {
    uint32_t i = r[1];
    r[1] = i + 1 == 10 ? 0 : i + 1;
    return r + 2 + i * 15;
}

// The static set-ups 0x5fd4c0 and 0x5fd4d0 (the reader's two buffer pointers from the global Text's), and the seed's
// (0x625700: cleared, with 0x625720, which clears it again, registered for exit).
void tf_reader_buf_a(void) { *(uint32_t *)at(0x9b7d00) = *(uint32_t *)at(0x9b7cf8); }
void tf_reader_buf_b(void) { *(uint32_t *)at(0x9b7d04) = *(uint32_t *)at(0x9b7cfc); }
void tf_seed_exit(void) { *(uint32_t *)at(0x9bb568) = 0; }
int tf_seed_init(void) {
    *(uint32_t *)at(0x9bb568) = 0;
    return game_crt_atexit((void (*)(void))at(0x625720));
}
uint32_t TF_THIS rng_seed(uint32_t *r, uint32_t seed) {
    uint32_t old = *r;
    *r = seed;
    return old;
}
int TF_THIS rng_get(uint32_t *r, int lo, int hi) { return draw(r, lo, hi); }
uint32_t random_reseed(uint32_t seed) {
    uint32_t old = *(uint32_t *)at(RANDOM_SEED);
    *(uint32_t *)at(RANDOM_SEED) = seed;
    return old;
}
int random_fn(int lo, int hi) { return draw(at(RANDOM_SEED), lo, hi); }

// ---- Small helpers ----------------------------------------------------------------------------------------------

int range(int v, int lo, int hi) {
    if (v < lo || hi < lo) return lo;
    return v > hi ? hi : v;
}

void clear_council_notify_one(int faction) {
    I32(COUNCIL_NOTIFY + 4 * faction) = 0;
    I32(COUNCIL_NOTIFY_2 + 4 * faction) = 0;
}

// The victory conditions back to the rules' defaults (the last by the difficulty level).
void clear_scenario(void) {
    int32_t *s = at(SCENARIO);
    s[0] = s[1] = 9999;
    s[2] = s[3] = 0;
    s[4] = I32(RULES_SCEN_A);
    s[5] = I32(DIFF_LEVEL) < 3 ? I32(RULES_SCEN_B) : I32(RULES_SCEN_C);
}

// Swapped with xors: the same pointer twice is zeroed. Answers a.
int *swap_ints(int *a, int *b) {
    *a ^= *b;
    *b ^= *a;
    *a ^= *b;
    return a;
}

int fixed_div(int a, int b) { return (int)(((int64_t)a * 65536) / b); }

const char *rfind_char(const char *start, const char *end, int c) {
    if (!start || !end) return NULL;
    for (const char *p = end; p != start; p--)
        if (*p == (char)c) return p;
    return NULL;
}

// The polygon filler's edge from vertex i in the edge's direction: flat edges skipped, 0 when the run reaches the
// last vertex or goes up; else the edge's rows, end, start x and the Bresenham steps, and 1.
int poly_edge_setup(struct poly_edge *e, int i) {
    if (i == I32(POLY_END)) return 0;
    int dir = e->dir, j;
    const int32_t *v;
    for (;;) {
        int last = I32(POLY_COUNT) - 1;
        j = dir + i;
        if (j > last) j = 0;
        else if (j < 0) j = last;
        v = *(int32_t **)at(POLY_VERTS);
        e->dy = v[2 * j + 1] - v[2 * i + 1];
        if (e->dy) break;
        i = j;
        if (j == I32(POLY_END)) return 0;
    }
    if (e->dy < 0) return 0;
    e->next = j;
    e->x = v[2 * i];
    int dx = v[2 * j] - v[2 * i];
    if (dx < 0) {
        e->x_sign = -1;
        e->err = 1 - e->dy;
        dx = -dx;
        e->x_step = -(dx / e->dy);
    } else {
        e->x_sign = 1;
        e->x_step = dx / e->dy;
        e->err = 0;
    }
    e->rem = dx % e->dy;
    e->den = e->dy;
    return 1;
}

// A PCX file's width and height from its header (the name gets the video mode's extension when it has none; a
// scrambled file's prefix is skipped): 0, 3 for no name or output or a file that isn't a version-1 PCX, 6 when the
// file isn't there.
int pcx_dimensions(const char *name, int *w, int *h) {
    struct game_mfile m;
    game_mfile_ctor(&m);
    if (!name || !w || !h) {
        game_mfile_close(&m);
        return 3;
    }
    char buf[0x104];
    buf[0] = 0;
    strcat(buf, name);
    const char *p = buf + strlen(name);
    int ext = p != buf;
    if (ext) {
        while (*p != '.')
            if (--p == buf) break;
        ext = p != buf;
    }
    if (!ext) {
        int mode = I32(VIDEO_MODE);
        strcat(buf, gtext(mode == 1 ? S_PCF : mode == 2 ? S_PCG : S_PCX));
    }
    const uint8_t *data = game_mfile_open(&m, buf, 1);
    if (!data) {
        game_mfile_close(&m);
        return 6;
    }
    game_get_file_size(m.handle, NULL);
    if (!strncmp((const char *)data, game_pcx_prefix, strlen(game_pcx_prefix))) data += strlen(game_pcx_prefix) + 1;
    uint8_t hdr[0x80];
    memcpy(hdr, data, sizeof hdr);
    if (hdr[0] != 0x0a || hdr[2] != 1) {
        game_mfile_close(&m);
        return 3;
    }
    uint16_t x0, y0, x1, y1;
    memcpy(&x0, hdr + 4, 2), memcpy(&y0, hdr + 6, 2), memcpy(&x1, hdr + 8, 2), memcpy(&y1, hdr + 10, 2);
    *w = x1 - x0 + 1;
    *h = y1 - y0 + 1;
    game_mfile_release(&m);
    game_mfile_close(&m);
    return 0;
}

// ---- Shadow mode ------------------------------------------------------------------------------------------------

// Return types the writer checks keep.
typedef struct debug_log *dlogp;
typedef uint32_t *u32p;
typedef int *intp;
typedef uint32_t u32;
#define SHADOW_RESULT_dlogp(v) dlogp v =
#define SHADOW_INT_dlogp(v) ((int)(uintptr_t)(v))
#define SHADOW_RETURN_dlogp(v) return v
#define SHADOW_TAIL_dlogp(call) return call
#define SHADOW_RESULT_u32p(v) u32p v =
#define SHADOW_INT_u32p(v) ((int)(uintptr_t)(v))
#define SHADOW_RETURN_u32p(v) return v
#define SHADOW_TAIL_u32p(call) return call
#define SHADOW_RESULT_intp(v) intp v =
#define SHADOW_INT_intp(v) ((int)(uintptr_t)(v))
#define SHADOW_RETURN_intp(v) return v
#define SHADOW_TAIL_intp(call) return call
#define SHADOW_RESULT_u32(v) u32 v =
#define SHADOW_INT_u32(v) ((int)(v))
#define SHADOW_RETURN_u32(v) return v
#define SHADOW_TAIL_u32(call) return call

// The text readers: the side of a rules check that runs Chiron's readers uses Chiron's library, the side that runs
// the original's the original's; otherwise Chiron's in normal mode and the original's in shadow mode.
#define TF_TEXT(ret, name, params, args)                                         \
    static ret(*orig_##name) params;                                             \
    static struct hook_stats stats_##name = {#name};                             \
    static ret entry_##name params { return rules_side() == 1 ? orig_##name args : name args; } \
    static ret shadow_##name params {                                            \
        if (rules_side() == 2) return name args;                                 \
        if (!hooks_nested && !shadow_bypass()) stats_##name.calls++;             \
        return orig_##name args;                                                 \
    }
#define TF_TEXT_T(ret, name, params, args)                                       \
    static ret(TF_THIS *orig_##name) params;                                     \
    static struct hook_stats stats_##name = {#name};                             \
    static ret TF_THIS entry_##name params { return rules_side() == 1 ? orig_##name args : name args; } \
    static ret TF_THIS shadow_##name params {                                    \
        if (rules_side() == 2) return name args;                                 \
        if (!hooks_nested && !shadow_bypass()) stats_##name.calls++;             \
        return orig_##name args;                                                 \
    }
TF_TEXT_T(struct text_file *, text_obj_init, (struct text_file * t, int size), (t, size))
TF_TEXT_T(int, text_obj_open, (struct text_file * t, const char *name, const char *label), (t, name, label))
TF_TEXT_T(char *, text_obj_get, (struct text_file * t), (t))
TF_TEXT_T(int, text_obj_make_index, (struct text_index * x, const char *name), (x, name))
TF_TEXT(int, text_open, (const char *name, const char *label), (name, label))
TF_TEXT(char *, text_get, (void), ())
TF_TEXT(char *, text_string, (void), ())
TF_TEXT(char *, text_item_string, (void), ())
TF_TEXT(int, text_make_index, (const char *name), (name))
TF_TEXT(int, text_clear_index, (void), ())

// The text variables: the slots' numbers, genders, numbers and texts.
#define PARSE_WRITES WRITES(at(PARSE_PLURAL), PARSE_END - PARSE_PLURAL)
SHADOW_WRITER(TF, int, parse_num, (int a, int b), (a, b), PARSE_WRITES, "%d, %d", a, b)
SHADOW_WRITER(TF, int, parse_say, (int a, int b, int c, int d), (a, b, c, d), PARSE_WRITES, "%d, %#x, %d, %d", a, b, c, d)
SHADOW_WRITER(TF, int, parse_says, (int a, const char *b, int c, int d), (a, b, c, d), PARSE_WRITES, "%d, %s, %d, %d", a,
              b ? b : "(null)", c, d)

// The log's writers write a file: the original's run in shadow mode, and the sweep compares the files.
#define TF_PASS(name, params, args)                                  \
    static void (*orig_##name) params;                               \
    static struct hook_stats stats_##name = {#name};                 \
    static void shadow_##name params {                               \
        if (!hooks_nested && !shadow_bypass()) stats_##name.calls++; \
        orig_##name args;                                            \
    }
TF_PASS(log_say, (const char *t, int a, int b, int c), (t, a, b, c))
TF_PASS(log_say5, (const char *t, const char *u, int a, int b, int c), (t, u, a, b, c))
TF_PASS(log_say_hex, (const char *t, const char *u, int a, int b, int c), (t, u, a, b, c))
TF_PASS(log_say_hex_2, (const char *t, int a, int b, int c), (t, a, b, c))
SHADOW_PASS(TF, int, log_reset, (void), ())
SHADOW_WRITER(TF, void, log_set_state, (int a), (a), WRITES(at(LOG_OFF), 4), "%d", a)
SHADOW_PASS_T(TF, int, dlog_init, (struct debug_log * l, const char *n), (l, n))
SHADOW_PASS_T(TF, int, dlog_reset, (struct debug_log * l), (l))
SHADOW_PASS_T(TF, void, dlog_close, (struct debug_log * l), (l))
static void(TF_THIS *orig_dlog_say)(struct debug_log *, const char *, const char *, int, int, int);
static struct hook_stats stats_dlog_say = {"dlog_say"};
static void TF_THIS shadow_dlog_say(struct debug_log *l, const char *t, const char *u, int a, int b, int c) {
    if (!hooks_nested && !shadow_bypass()) stats_dlog_say.calls++;
    orig_dlog_say(l, t, u, a, b, c);
}
SHADOW_WRITER_T(TF, dlogp, dlog_ctor, (struct debug_log * l), (l), WRITES(l, sizeof *l), "%p", (void *)l)

// The generators: the object's word or the game's seed.
SHADOW_WRITER_T(TF, u32p, rng_ctor, (uint32_t * r), (r), WRITES(r, 4), "%p", (void *)r)
SHADOW_WRITER_T(TF, void, rng_clear, (uint32_t * r), (r), WRITES(r, 4), "%p", (void *)r)
SHADOW_WRITER_T(TF, u32p, edge_ring_ctor, (uint32_t * r), (r), WRITES(r, 8), "%p", (void *)r)
SHADOW_WRITER_T(TF, void, edge_ring_reset, (uint32_t * r), (r), WRITES(r, 8), "%p", (void *)r)
SHADOW_WRITER_T(TF, u32p, edge_ring_next, (uint32_t * r), (r), WRITES(r, 8), "%u", r[1])
SHADOW_WRITER_T(TF, u32, rng_seed, (uint32_t * r, uint32_t s), (r, s), WRITES(r, 4), "%#x", s)
SHADOW_WRITER_T(TF, int, rng_get, (uint32_t * r, int lo, int hi), (r, lo, hi), WRITES(r, 4), "%#x, %d, %d", *r, lo, hi)
SHADOW_WRITER(TF, u32, random_reseed, (uint32_t a), (a), WRITES(at(RANDOM_SEED), 4), "%#x", a)
SHADOW_WRITER(TF, int, random_fn, (int a, int b), (a, b), WRITES(at(RANDOM_SEED), 4), "%d, %d", a, b)

SHADOW3(TF, int, range, int, int, int)
SHADOW_WRITER(TF, void, clear_council_notify_one, (int a), (a),
              (WRITES(at(COUNCIL_NOTIFY + 4 * a), 4), WRITES(at(COUNCIL_NOTIFY_2 + 4 * a), 4)), "%d", a)
SHADOW_WRITER(TF, void, clear_scenario, (void), (), WRITES(at(SCENARIO), 24), "%s", "")
SHADOW_WRITER(TF, intp, swap_ints, (int *a, int *b), (a, b), (WRITES(a, 4), WRITES(b, 4)), "%d, %d", *a, *b)
SHADOW2(TF, int, fixed_div, int, int)
SHADOW_FN(TF, const char *, rfind_char, (const char *a, const char *b, int c), (a, b, c), "%p, %p, %d", (void *)a,
          (void *)b, c)
SHADOW_WRITER(TF, int, poly_edge_setup, (struct poly_edge * e, int i), (e, i), WRITES(e, sizeof *e), "%d, %d", e->dir, i)

// pcx_dimensions opens a file mapping (Windows objects, not the game's memory): checked unprotected, the outputs
// and the answer compared.
static int (*orig_pcx_dimensions)(const char *name, int *w, int *h);
static struct hook_stats stats_pcx_dimensions = {"pcx_dimensions"};
static int check_pcx_dimensions(const char *name, int *w, int *h) {
    int w0 = w ? *w : 0, h0 = h ? *h : 0;
    hooks_nested++;
    int want = orig_pcx_dimensions(name, w, h);
    hooks_nested--;
    int ww = w ? *w : 0, wh = h ? *h : 0;
    if (w) *w = w0;
    if (h) *h = h0;
    int got = pcx_dimensions(name, w, h);
    int gw = w ? *w : 0, gh = h ? *h : 0;
    if (got != want || gw != ww || gh != wh)
        hooks_mismatch(&stats_pcx_dimensions, "(%s) = %d, %dx%d; original %d, %dx%d", name ? name : "(null)", got, gw, gh,
                       want, ww, wh);
    if (w) *w = ww;
    if (h) *h = wh;
    return want;
}
static int shadow_pcx_dimensions(const char *name, int *w, int *h) {
    if (hooks_nested) return orig_pcx_dimensions(name, w, h);
    if (shadow_bypass()) return pcx_dimensions(name, w, h);
    stats_pcx_dimensions.calls++;
    return check_pcx_dimensions(name, w, h);
}

// ---- The sweep --------------------------------------------------------------------------------------------------

static uint32_t sweep_rnd = 0x5eed1234;
static int rnd(int n) {
    sweep_rnd = sweep_rnd * 1103515245u + 12345u;
    return (int)((sweep_rnd >> 8) % (uint32_t)n);
}

// A file's bytes (up to max), or -1 when it can't be opened.
static int file_read(const char *name, char *buf, int max) {
    void *f = game_env_open(name, "rb");
    if (!f) return -1;
    int n = (int)game_fread(buf, 1, (size_t)max, f);
    game_fclose(f);
    return n;
}

// The log written by the original's functions into one file and, with one function Chiron's (bit `ours` of: reset,
// say, say5, say_hex, say_hex_2, set_state), into another, from the same calls; the files compared. The same for
// the debug log object (bits: ctor, close, init, reset, say).
static const char *const log_texts[] = {"turn", "Seeking to", "x", "", "a longer line of the log, 0123456789"};
#define USE(bit, fn) ((ours >> (bit)) & 1 ? fn : orig_##fn)
static void log_calls(int ours, char *name) {
    char **name_word = at(LOG_NAME);
    char *keep = *name_word;
    int32_t keep_off = I32(LOG_OFF), keep_stop = I32(LOG_STOP);
    *name_word = name;
    I32(LOG_STOP) = 0;
    USE(5, log_set_state)(1);
    orig_log_say("before the reset", 1, 2, 3);
    USE(0, log_reset)();
    sweep_rnd = 0xabc;
    for (int i = 0; i < 24; i++) {
        const char *t = log_texts[rnd(5)], *u = rnd(3) ? log_texts[rnd(5)] : NULL;
        int a = rnd(70000) - 5000, b = rnd(10), c = -rnd(3);
        int k = i % 4;
        if (i == 8) I32(LOG_STOP) = 1;  // writes nothing
        if (i == 12) I32(LOG_STOP) = 0, USE(5, log_set_state)(0);
        if (i == 16) USE(5, log_set_state)(5);
        if (k == 0) USE(1, log_say)(t, a, b, c);
        else if (k == 1) USE(2, log_say5)(t, u, a, b, c);
        else if (k == 2) USE(3, log_say_hex)(t, u, a, b, c);
        else USE(4, log_say_hex_2)(t, a, b, c);
    }
    *name_word = keep, I32(LOG_OFF) = keep_off, I32(LOG_STOP) = keep_stop;
}
// Answers what the object was left with, for comparison.
static int dlog_calls(int ours, char *name) {
    struct debug_log l;
    int32_t keep_stop = I32(LOG_STOP);
    I32(LOG_STOP) = 0;
    memset(&l, 0x77, sizeof l);
    USE(0, dlog_ctor)(&l);
    int r = l.off;
    r = r * 16 + USE(2, dlog_init)(&l, name);
    r = r * 256 + USE(2, dlog_init)(&l, NULL);
    sweep_rnd = 0xdef;
    for (int i = 0; i < 12; i++) {
        const char *t = log_texts[rnd(5)], *u = rnd(2) ? log_texts[rnd(5)] : NULL;
        int a = rnd(1000), b = -rnd(1000), c = rnd(2);
        if (i == 4) l.off = 1;
        if (i == 6) l.off = 0, USE(3, dlog_reset)(&l);
        USE(4, dlog_say)(&l, t, u, a, b, c);
    }
    USE(1, dlog_close)(&l);
    I32(LOG_STOP) = keep_stop;
    return r * 2 + (l.name != NULL);
}
#undef USE
static int compare_files(char *a, char *b) {
    static char da[0x2000], db[0x2000];
    int na = file_read(a, da, sizeof da), nb = file_read(b, db, sizeof db);
    game_remove(a), game_remove(b);
    return na != nb || (na > 0 && memcmp(da, db, (size_t)na));
}
static void sweep_logs(void) {
    static char name_a[] = "chiron_log_a.txt", name_b[] = "chiron_log_b.txt";
    static struct hook_stats *const log_stats[] = {&stats_log_reset, &stats_log_say, &stats_log_say5, &stats_log_say_hex,
                                                   &stats_log_say_hex_2, &stats_log_set_state};
    static struct hook_stats *const dlog_stats[] = {&stats_dlog_ctor, &stats_dlog_close, &stats_dlog_init, &stats_dlog_reset,
                                                    &stats_dlog_say};
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    for (int f = 0; f < 6; f++) {
        log_calls(0, name_a), log_calls(1 << f, name_b);
        if (compare_files(name_a, name_b)) hooks_mismatch(log_stats[f], "(sweep) the log files differ");
    }
    for (int f = 0; f < 5; f++) {
        int ra = dlog_calls(0, name_a), rb = dlog_calls(1 << f, name_b);
        if (compare_files(name_a, name_b) || ra != rb)
            hooks_mismatch(dlog_stats[f], "(sweep) the debug logs differ (object %#x, original %#x)", rb, ra);
    }
    hooks_sweeping = sweeping;
}

static void sweep_edges(void) {
    int32_t verts[2 * 8];
    int32_t keep_end = I32(POLY_END), keep_count = I32(POLY_COUNT), keep_verts = I32(POLY_VERTS);
    for (int round = 0; round < 24; round++) {
        int n = 3 + rnd(6);
        for (int i = 0; i < n; i++) verts[2 * i] = rnd(200) - 50, verts[2 * i + 1] = rnd(4) ? rnd(100) : verts[2 * (i ? i - 1 : 0) + 1];
        *(int32_t **)at(POLY_VERTS) = verts;
        I32(POLY_COUNT) = n, I32(POLY_END) = rnd(n);
        struct poly_edge e;
        memset(&e, 0x5a, sizeof e);
        e.dir = rnd(2) ? 1 : -1;
        check_poly_edge_setup(&e, rnd(n));
    }
    I32(POLY_END) = keep_end, I32(POLY_COUNT) = keep_count, I32(POLY_VERTS) = keep_verts;
}

// The game's memory the sweep's checks leave as the original's runs left it, put back after.
static const struct {
    uint32_t addr, size;
} sweep_kept[] = {{RANDOM_SEED, 4}, {PARSE_PLURAL, PARSE_END - PARSE_PLURAL}, {COUNCIL_NOTIFY, 0x40}, {SCENARIO, 24}, {LOG_OFF, 4}};
static void textfile_sweep(void) {
    static uint8_t kept[0x1000];
    size_t k = 0;
    for (size_t i = 0; i < sizeof sweep_kept / sizeof *sweep_kept; i++)
        memcpy(kept + k, at(sweep_kept[i].addr), sweep_kept[i].size), k += sweep_kept[i].size;
    for (int i = 0; i < 40; i++) {
        int v = rnd(40) - 20, lo = rnd(30) - 15, hi = rnd(30) - 15;
        check_range(v, lo, hi);
        check_fixed_div(rnd(200000) - 100000, rnd(2) ? rnd(5000) + 1 : -rnd(5000) - 1);
        uint32_t r = (uint32_t)rnd(1 << 30) * 3u;
        check_rng_get(&r, lo, hi);
        check_rng_seed(&r, (uint32_t)rnd(1 << 30));
        check_random_fn(lo * 7, hi * 9);
        int a = rnd(1000), b = rnd(1000);
        check_swap_ints(&a, rnd(4) ? &b : &a);
    }
    uint32_t r = 77;
    check_rng_ctor(&r), check_rng_clear(&r);
    static uint32_t ring[2 + 150];  // ten 0x3c-byte records
    ring[0] = (uint32_t)rnd(100), ring[1] = (uint32_t)rnd(10);
    check_edge_ring_ctor(ring);
    ring[0] = (uint32_t)rnd(100), ring[1] = (uint32_t)rnd(10);
    check_edge_ring_reset(ring);
    for (int i = 0; i < 12; i++) check_edge_ring_next(ring);
    uint32_t seed = *(uint32_t *)at(RANDOM_SEED);
    check_random_reseed(seed ^ 0x1234), check_random_reseed(seed);
    static const char hay[] = "a.b/c\\d.e";
    for (int c = 0; c < 4; c++)
        for (int s = 0; s < 4; s++) check_rfind_char(hay + s, hay + 8 - s, ".\\/a"[c]);
    check_rfind_char(NULL, hay, 'a'), check_rfind_char(hay, NULL, 'a');
    for (int f = 0; f < 8; f++) check_clear_council_notify_one(f);
    check_clear_scenario();
    for (int slot = 0; slot <= 10 && *game_labels; slot++) {
        check_parse_num(slot, rnd(100000) - 50000);
        check_parse_says(slot, rnd(5) ? log_texts[rnd(5)] : NULL, rnd(4) - 1, rnd(3) - 1);
        check_parse_say(slot, (int)(intptr_t)(*game_labels)[rnd(20)], rnd(3) - 1, rnd(2));
    }
    for (int s = 0; s < 3; s++) check_log_set_state(s - 1);
    sweep_edges();
    // The logs open files a few hundred times (about a second): every eighth turn.
    if (*game_turn % 8 == 0) sweep_logs();
    k = 0;
    for (size_t i = 0; i < sizeof sweep_kept / sizeof *sweep_kept; i++)
        memcpy(at(sweep_kept[i].addr), kept + k, sweep_kept[i].size), k += sweep_kept[i].size;
}

// ---- Hooks ------------------------------------------------------------------------------------------------------

#define TF_HOOK(addr, name, ...)                                                                \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)entry_##name, \
     (void *)shadow_##name, (void **)&orig_##name, &stats_##name}
#define TF_PLAIN(addr, name, ...)                                                                                  \
    {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)name, (void *)name, &(void *){0}, \
     &(struct hook_stats){#name}}
static const struct hook textfile_hooks[] = {
    TF_HOOK(0x5fd880, text_obj_init, 0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10),  // push ebx; push esi; push edi; mov edi, [esp+0x10]
    TF_HOOK(0x5fda00, text_obj_open, 0x83, 0xec, 0x54, 0x8b, 0x44, 0x24, 0x58),  // sub esp, 0x54; mov eax, [esp+0x58]
    TF_HOOK(0x5fdc10, text_obj_get, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x54, 0x01, 0x00, 0x00),
    TF_HOOK(0x5fdf80, text_obj_make_index, 0x6a, 0xff, 0x68, 0x48, 0x2d, 0x66, 0x00),  // push -1; push handler
    TF_HOOK(0x5fd550, text_open, 0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04),  // mov eax, [esp+8]; mov ecx, [esp+4]
    TF_HOOK(0x5fd570, text_get, 0xa1, 0xf4, 0x7c, 0x9b, 0x00),  // mov eax, [0x9b7cf4]
    TF_HOOK(0x5fd5e0, text_string, 0xa1, 0xf4, 0x7c, 0x9b, 0x00),
    TF_HOOK(0x5fd6d0, text_item_string, 0xa1, 0xf0, 0x7c, 0x9b, 0x00, 0x8b, 0x0d, 0xfc, 0x7c, 0x9b, 0x00),
    TF_HOOK(0x5fe1f0, text_make_index, 0x33, 0xc9, 0xb8, 0x08, 0x7e, 0x9b, 0x00),  // xor ecx, ecx; mov eax, 0x9b7e08
    TF_HOOK(0x5fe270, text_clear_index, 0x56, 0xbe, 0x08, 0x7e, 0x9b, 0x00),       // push esi; mov esi, 0x9b7e08
    // The closes: the same code in every mode (an fclose and the fields cleared), checked by text_life.scene.
    TF_PLAIN(0x5fd530, text_close, 0xa1, 0xf4, 0x7c, 0x9b, 0x00),  // mov eax, [0x9b7cf4]
    TF_PLAIN(0x5fd970, text_obj_shutdown, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x54, 0x01, 0x00, 0x00),
    TF_PLAIN(0x5fd9d0, text_obj_close, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x54, 0x01, 0x00, 0x00),
    HOOK(0x625e30, parse_num, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x09),  // mov eax, [esp+4]; cmp eax, 9
    HOOK(0x625e50, parse_say, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x09),
    HOOK(0x625ec0, parse_says, 0x8b, 0x54, 0x24, 0x08, 0x85, 0xd2),  // mov edx, [esp+8]; test edx, edx
    HOOK(0x626230, log_reset, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),  // mov eax, [0x9bbff8]
    HOOK(0x626250, log_say5, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    HOOK(0x6262f0, log_say, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    HOOK(0x626350, log_say_hex, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    HOOK(0x6263f0, log_say_hex_2, 0xa1, 0xf8, 0xbf, 0x9b, 0x00),
    HOOK(0x626450, log_set_state, 0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0),  // mov ecx, [esp+4]; xor eax, eax
    HOOK(0x625fb0, dlog_ctor, 0x8b, 0xc1, 0xc7, 0x00, 0x00, 0x00, 0x00, 0x00),  // mov eax, ecx; mov [eax], 0
    HOOK(0x626020, dlog_close, 0x56, 0x8b, 0xf1, 0x8b, 0x06, 0x85, 0xc0),  // push esi; mov esi, ecx; mov eax, [esi]; test eax, eax
    HOOK(0x626040, dlog_init, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),  // push esi; push edi; mov edi, [esp+0xc]
    HOOK(0x6260d0, dlog_reset, 0x8b, 0x01, 0x68, 0x84, 0x73, 0x69, 0x00),  // mov eax, [ecx]; push 0x697384
    HOOK(0x6260f0, dlog_say, 0x8b, 0x01, 0x56, 0x85, 0xc0),  // mov eax, [ecx]; push esi; test eax, eax
    HOOK(0x6252a0, edge_ring_ctor, 0x8b, 0xc1, 0xc7, 0x00, 0x03, 0x00, 0x00, 0x00),  // mov eax, ecx; mov [eax], 3
    HOOK(0x6252b0, edge_ring_reset, 0xc7, 0x01, 0x03, 0x00, 0x00, 0x00),           // mov [ecx], 3
    HOOK(0x6252c0, edge_ring_next, 0x8b, 0x51, 0x04, 0x8d, 0x04, 0x52),             // mov edx, [ecx+4]; lea eax, [edx+edx*2]
    TF_PLAIN(0x5fd4c0, tf_reader_buf_a, 0xa1, 0xf8, 0x7c, 0x9b, 0x00),             // mov eax, [0x9b7cf8]
    TF_PLAIN(0x5fd4d0, tf_reader_buf_b, 0xa1, 0xfc, 0x7c, 0x9b, 0x00),
    TF_PLAIN(0x625700, tf_seed_init, 0x68, 0x20, 0x57, 0x62, 0x00),                // push 0x625720
    TF_PLAIN(0x625720, tf_seed_exit, 0xc7, 0x05, 0x68, 0xb5, 0x9b, 0x00),
    HOOK(0x625730, rng_ctor, 0x8b, 0xc1, 0xc7, 0x00, 0x00, 0x00, 0x00, 0x00),
    HOOK(0x625740, rng_clear, 0xc7, 0x01, 0x00, 0x00, 0x00, 0x00),  // mov [ecx], 0
    HOOK(0x625750, rng_seed, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x11),  // mov eax, [esp+4]; mov edx, [ecx]
    HOOK(0x625770, rng_get, 0x8b, 0x44, 0x24, 0x08, 0x56),  // mov eax, [esp+8]; push esi
    HOOK(0x6257e0, random_reseed, 0x8b, 0x0d, 0x68, 0xb5, 0x9b, 0x00),  // mov ecx, [0x9bb568]
    HOOK(0x625810, random_fn, 0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x54, 0x24, 0x04),  // mov ecx, [esp+8]; mov edx, [esp+4]
    HOOK(0x422f00, range, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x08),  // push ebp; mov ebp, esp; mov edx, [ebp+8]
    HOOK(0x4243d0, clear_council_notify_one, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    HOOK(0x5b38d0, clear_scenario, 0xb8, 0x0f, 0x27, 0x00, 0x00),  // mov eax, 9999
    HOOK(0x628a50, swap_ints, 0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x44, 0x24, 0x04),  // mov ecx, [esp+8]; mov eax, [esp+4]
    HOOK(0x628ad0, fixed_div, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x55, 0x08),  // push ebp; mov ebp, esp; push ecx; mov edx, [ebp+8]
    HOOK(0x628af0, rfind_char, 0x55, 0x8b, 0xec, 0x51, 0x53),
    HOOK(0x626470, poly_edge_setup, 0xa1, 0x10, 0xc0, 0x9b, 0x00),  // mov eax, [0x9bc010]
    HOOK(0x5e2480, pcx_dimensions, 0x6a, 0xff, 0x68, 0x1c, 0x2c, 0x66, 0x00),  // push -1; push 0x662c1c
};
struct hook_module textfile_module = {"textfile", textfile_hooks, HOOK_COUNT(textfile_hooks), textfile_sweep, NULL, -1};
