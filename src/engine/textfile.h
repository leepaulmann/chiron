// The game's text file reader (the Text class and the script reader built on one global Text), the text variables
// a message fills in (parse_num, parse_say, parse_says), the debug log, the little random number generators and
// some small helpers (textfile.c).
#pragma once

#include <stdint.h>

#define TF_THIS __attribute__((thiscall))

// A text file being read: its name (".txt" added when it has no extension), the path the game's folders found it
// at, the place in the line where the next item starts, the C runtime's FILE, and the line and item buffers.
struct text_file {
    char name[0x50];
    char path[0x100];
    char *cursor;
    void *file;
    char *line;
    char *item;
};

// A text index: a script file's name, the number of "#LABEL" lines in it, and an arena holding each label's file
// offset (an int) followed by its name.
struct text_index {
    char name[0x100];
    int32_t count;
    uint8_t unk_104[4];
    uint8_t arena[0x10];
};

// A polygon edge as the polygon filler steps down it (f_626470 sets it up).
struct poly_edge {
    int32_t dir;      // +1 or -1: which way round the vertex list the edge runs
    int32_t dy;       // rows the edge covers
    int32_t next;     // the vertex it ends at
    int32_t x;        // the x it starts at
    int32_t x_step;   // whole pixels per row
    int32_t x_sign;   // +1 or -1
    int32_t err;      // the error term, 1 - dy for an edge going left, else 0
    int32_t rem;      // what is left of |dx| per row
    int32_t den;      // the error term's denominator (dy)
};

// The Text methods.
struct text_file *TF_THIS text_obj_init(struct text_file *t, int size);
int TF_THIS text_obj_shutdown(struct text_file *t);
int TF_THIS text_obj_close(struct text_file *t);
int TF_THIS text_obj_open(struct text_file *t, const char *name, const char *label);
char *TF_THIS text_obj_get(struct text_file *t);
int TF_THIS text_obj_make_index(struct text_index *x, const char *name);

// The script reader on the game's global Text.
int text_close(void);
int text_open(const char *name, const char *label);
char *text_get(void);
char *text_string(void);
char *text_item_string(void);
int text_make_index(const char *name);
int text_clear_index(void);

// The text variables of a message (slots 0 to 9).
int parse_num(int slot, int value);
int parse_say(int slot, int text, int gender, int plural);
int parse_says(int slot, const char *text, int gender, int plural);

// The debug log (logfile.txt, written only when switched on).
int log_reset(void);
void log_say(const char *text, int a, int b, int c);
void log_say5(const char *text, const char *text2, int a, int b, int c);
void log_say_hex(const char *text, const char *text2, int a, int b, int c);
void log_say_hex_2(const char *text, int a, int b, int c);
void log_set_state(int on);

// The Console's debug log object: a file name and a flag that stops the writing.
struct debug_log {
    char *name;
    int32_t off;
};
struct debug_log *TF_THIS dlog_ctor(struct debug_log *l);
void TF_THIS dlog_close(struct debug_log *l);
int TF_THIS dlog_init(struct debug_log *l, const char *name);
int TF_THIS dlog_reset(struct debug_log *l);
void TF_THIS dlog_say(struct debug_log *l, const char *text, const char *text2, int a, int b, int c);

// The random number generators: one of an object's own, and the game's (state at 0x9bb568).
uint32_t *TF_THIS rng_ctor(uint32_t *r);
void TF_THIS rng_clear(uint32_t *r);
uint32_t TF_THIS rng_seed(uint32_t *r, uint32_t seed);
int TF_THIS rng_get(uint32_t *r, int lo, int hi);
uint32_t random_reseed(uint32_t seed);
int random_fn(int lo, int hi);

// Small helpers.
int range(int v, int lo, int hi);
void clear_council_notify_one(int faction);
void clear_scenario(void);
int *swap_ints(int *a, int *b);
int fixed_div(int a, int b);
const char *rfind_char(const char *start, const char *end, int c);
int poly_edge_setup(struct poly_edge *e, int i);
int pcx_dimensions(const char *name, int *w, int *h);
