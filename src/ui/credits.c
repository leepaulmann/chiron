// The credits screen: the picture the game shows over the whole screen with the names of the people who made it scrolling
// up through a window in its middle, from the main menu's Credits button and the Console's menu (show_credits, 0x428df0).
// The object is made on the heap for each showing and freed when it closes: a GraphicWin over the whole screen that holds
// the picture (credits.pcx, or credits2.pcx when the screen is not 800 wide), and a child GraphicWin, 400 rows square,
// drawn with the key colour left out and through the game's colour table 0x6f127c, that the text is written into. The
// lines are read from the CREDITS section of credits.txt into copies on the heap (at most 512, until a line that starts
// with '#'), and a Time calls the step every 30 ms: the text moves up a row and is drawn again, with two-row bands at the
// top and bottom edge turned to darker entries (a fade). When the last line has gone past the top, or the player clicks
// or presses a key, the window's modal loop ends. The opening menu's music is loaded with the text and played while the
// screen is up (if sounds are on), and unloaded after.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): all its functions are here and
// CHIRON_SKIP=credits gives them all back. The object keeps the original's layout, the toolkit is called directly, and
// what it draws, in what order, and what it writes are the original's.
//
// The original's Time is made the only one that may post while the screen is up (0x9b90d0, which the original sets and
// clears with two small functions at 0x616860 and 0x616870, written here as the word itself). The text is read with the
// game's text reader, which answers a null line at the end of the file: like the original, the lines' loop relies on
// the section ending in a line that starts with '#'.
//
// In shadow mode quiet.c's held hook on show_credits (0x428df0) stays in front: it is chained to the entry here.
//
// Left with the original: three functions no code calls (a byte scan finds no call, jump or pointer): one that frees the
// lines (0x428830; the show and the text reader do the same inline), one that stops the Time and closes the windows
// (0x4289c0) and a second entry of the step (0x428dc0) that steps the scroll and jumps to it (those two are hooked in uirec.c,
// whose sweep checks them); the Buffer's deleting destructor
// (0x428f80), which nothing calls (the object is freed through the window's vtable); and three whose plants no scene sees: the
// destructor (0x428e90) and the deleting destructor (0x428e60), which show_credits calls after the show has closed everything
// they close, and the empty handler of the window's slot 0xb0 (0x428db0, a key that stands for a button), which no key in a
// scene reaches. The scalar destructor is reached through slot 0 of the vtable, so the original's runs; the object it frees
// has the original's layout. The Datalink's constructor that follows the class in the file (0x428fc0) is the Datalink's.
//
// Checked by tests/scenes/credits.scene, which holds the scroll still with the host's `credits_at` (see scene.c).
//
// Differences from the original that can't be seen: the exception frames are not reproduced.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "credits.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts ---------------------------------------------------------------------------------------------

void credits_scroll(int pos, int height, int line_h, int *first, int *y) {
    int top = height - pos;
    *first = 0;
    if (top <= -line_h) {
        *first = -(top / line_h);
        top = top % line_h;
    }
    *y = top;
}

void credits_fade(int k, int height, int *top, int *bottom, int *to) {
    *top = 2 * k;
    *bottom = height - 2 * k - 1;
    *to = 7 - k;
}

// ---- The object -----------------------------------------------------------------------------------------------

enum { MAX_LINES = 0x200 };

struct game_credits {
    struct game_win win;           // 0x0: a GraphicWin over the whole screen, which shows the picture
    struct game_buffer buf;        // 0x444
    GAME_PAD(0x9cc, 0xa14);
    int32_t pos;                   // 0xa14: how many rows the text has moved up
    int32_t count;                 // 0xa18: how many lines were read
    char *line[MAX_LINES];         // 0xa1c: the lines, copies on the heap
    GAME_PAD(0x121c, 0x122c);
    int32_t line_h;                // 0x122c: the rows from one line to the next (the font's)
    int32_t widest;                // 0x1230: the width of the widest line (kept, not used)
    struct game_win text;          // 0x1234: the GraphicWin the text scrolls in
    struct game_buffer text_buf;   // 0x1678
    GAME_PAD(0x1c00, 0x1c48);
    struct font font;              // 0x1c48
    struct game_buffer spare;      // 0x1c70: made and unmade, not used
    struct game_flat_button button;  // 0x21f8: made, closed and unmade, never set up
    struct game_time timer;        // 0x2d44
};
GAME_AT(struct game_credits, buf, 0x444);
GAME_AT(struct game_credits, pos, 0xa14);
GAME_AT(struct game_credits, count, 0xa18);
GAME_AT(struct game_credits, line, 0xa1c);
GAME_AT(struct game_credits, line_h, 0x122c);
GAME_AT(struct game_credits, widest, 0x1230);
GAME_AT(struct game_credits, text, 0x1234);
GAME_AT(struct game_credits, text_buf, 0x1678);
GAME_AT(struct game_credits, font, 0x1c48);
GAME_AT(struct game_credits, spare, 0x1c70);
GAME_AT(struct game_credits, button, 0x21f8);
GAME_AT(struct game_credits, timer, 0x2d44);
_Static_assert(sizeof(struct game_credits) == 0x2d6c, "layout of the game's credits screen");

// The slots of the window's vtable used here (byte offsets), and the FlatButton's close.
enum { VT_SCALAR_DTOR = 0x0, VT_SHOW = 0x4, VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8, VT_FLIP = 0xfc, VT_BUTTON_CLOSE = 0x168 };
enum { VTABLE_WIN = 0x66ac58, VTABLE_BUF = 0x66ac50 };

enum {
    STEP_ENTRY = 0x428dd0,     // the Time's function: the step, given the object
    POP_WAIT = 0x5398e0,       // the modal loop's function
    TIME_ONLY = 0x9b90d0,      // the Time that alone may post, or 0
    WAVE = 0x703e30,           // the Wave the music is loaded into
    PREFS = 0x9a6490,          // 0x800: sounds on
    SCREEN_W = 0x9b7b1c,
    SCREEN_H = 0x9b7b20,
    STR_BUFFER = 0x9b86a0,
    FACE = 0x691b28,           // char *: the face the text is written in
    COLOR_TABLE = 0x6f127c,    // the colour table the text window is drawn through
    // Strings and file names.
    S_MUSIC = 0x68328c,
    S_LABEL = 0x6832a0,
    S_FILE = 0x6832a8,
    S_PICTURE = 0x6832b0,
    S_PICTURE_2 = 0x6832bc,
};
enum { PICTURE_W = 1024, PICTURE_H = 768 };  // the larger picture
enum { GW_TABLE_B = 0xa4, TEXT_FLAGS = 0x1000020, TEXT_X = 0x1e, TEXT_SIZE = 0x190, FACE_SIZE = 0xe, BACK = 9, DELAY = 0x1e };

static char *text(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void *wave(void) { return game_at(WAVE); }

// The game's text reader's next line: its answer (a pointer to the line, or NULL at the end of the file).
static char *next_line(void) { return ((char *(*)(void))game_text_get)(); }

// GraphicWin's picture load (0x5d5500): into the window's Buffer, unless the window is kept from drawing (0x800000).
// On a screen larger than the pictures (the original leaves the rest of the window unpainted) it is centred on black.
static void load_picture(struct game_credits *cr, const char *name) {
    if (cr->win.flags & 0x800000) return;
    if (word(SCREEN_W) > PICTURE_W || word(SCREEN_H) > PICTURE_H) {
        struct game_buffer pic;
        buffer_ctor(&pic);
        graphic_win_fill(&cr->win, 0);
        if (!buffer_load_pcx(&pic, name, NULL, 0xa, 0xec))
            buffer_copy_full(&pic, &cr->buf, 0, 0, ui_centred(word(SCREEN_W), pic.width), ui_centred(word(SCREEN_H), -pic.neg_height),
                             pic.width, -pic.neg_height);
        buffer_dtor(&pic);
        return;
    }
    buffer_load_pcx(&cr->buf, name, NULL, 0xa, 0xec);
}

// Frees the lines and unloads the music.
static void free_lines(struct game_credits *cr) {
    for (int i = 0; i < MAX_LINES; i++)
        if (cr->line[i]) {
            game_free(cr->line[i]);
            cr->line[i] = NULL;
        }
    cr->count = 0;
    cr->pos = 0;
    game_wave_unload(wave());
}

// ---- Life cycle -------------------------------------------------------------------------------------------------

static void *UI_THIS credits_ctor(struct game_credits *cr) {
    graphic_win_ctor(&cr->win);
    graphic_win_ctor(&cr->text);
    font_ctor(&cr->font);
    buffer_ctor(&cr->spare);
    flat_button_ctor(&cr->button);
    time_ctor(&cr->timer);
    cr->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    cr->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    memset(cr->line, 0, sizeof cr->line);
    cr->count = 0;
    cr->pos = 0;
    return cr;
}

static void close_all(struct game_credits *cr) {
    time_close(&cr->timer);
    graphic_win_close(&cr->win);
    UI_VCALL(void(UI_THIS *)(void *), &cr->button, VT_BUTTON_CLOSE);
}

// ---- The text -----------------------------------------------------------------------------------------------

// Reads the lines (after freeing any already read) and loads the music. The widest line's width is kept as the
// original keeps it: it measures the line again when it is the wider.
static void UI_THIS credits_read_text(struct game_credits *cr) {
    cr->count = 0;
    free_lines(cr);
    game_wave_load_flags(wave(), text(S_MUSIC), 2);
    if (game_text_open(text(S_FILE), text(S_LABEL))) return;
    cr->widest = 0;
    for (char *l = next_line(); *l != '#'; l = next_line()) {
        char *copy = game_mem_get(strlen(*game_text_line) + 1);
        cr->line[cr->count] = copy;
        if (!copy) continue;
        cr->count++;
        strcpy(copy, *game_text_line);
        int widest = cr->widest;
        int w = font_width(&cr->font, cr->line[cr->count - 1]);
        cr->widest = widest > w ? widest : font_width(&cr->font, cr->line[cr->count - 1]);
    }
    game_text_close();
}

// ---- The scroll ---------------------------------------------------------------------------------------------

// One step: the text window filled, the lines that show written centred at their rows, the edges faded, and the window
// shown; or, once the last line is past the top, the end of the modal loop.
static void UI_THIS credits_step(struct game_credits *cr) {
    struct game_buffer *b = &cr->text_buf;
    graphic_win_fill(&cr->text, BACK);
    int first, y;
    credits_scroll(cr->pos, -b->neg_height, cr->line_h, &first, &y);
    if (first >= cr->count) {
        UI_VCALL(void(UI_THIS *)(void *), cr, VT_RELEASE_MODAL);
        return;
    }
    for (char **p = &cr->line[first]; y < -b->neg_height && first < cr->count; p++, first++, y += cr->line_h) {
        buffer_set_text_color(b, 0, -1, 1, 1);
        int w = b->width;
        char *s = *p;
        if (s) buffer_write_cent_l_5(b, s, 0, y, w, (int)strlen(s));
    }
    for (int k = 0; k < 8; k++) {
        int top, bottom, to;
        credits_fade(k, -b->neg_height, &top, &bottom, &to);
        buffer_change_color_3(b, 0, top, b->width, 2, 0, to);
        buffer_change_color_3(b, 0, bottom, b->width, 2, 0, to);
    }
    UI_VCALL(void(UI_THIS *)(void *), &cr->text, VT_FLIP);
}

// The Time's function (cdecl, given the object): the text moves up a row.
static void UI_CDECL credits_on_timer(struct game_credits *cr) {
    if (!cr) return;
    cr->pos++;
    credits_step(cr);
}

// ---- Showing ------------------------------------------------------------------------------------------------

static void UI_THIS credits_show(struct game_credits *cr) {
    close_all(cr);
    graphic_win_init(&cr->win, 0, 0, word(SCREEN_W), word(SCREEN_H), NULL, 0, NULL, NULL, NULL);
    char *name = text(STR_BUFFER);
    name[0] = 0;
    strcat(name, text(word(SCREEN_W) == 800 ? S_PICTURE : S_PICTURE_2));
    load_picture(cr, name);

    graphic_win_init(&cr->text, TEXT_X + ui_centred(word(SCREEN_W), PICTURE_W),
                     (word(SCREEN_W) == 800 ? 0x64 : 0xc8) + ui_centred(word(SCREEN_H), PICTURE_H), TEXT_SIZE, TEXT_SIZE, NULL, TEXT_FLAGS, &cr->win, NULL,
                     NULL);
    graphic_win_fill(&cr->text, BACK);
    *(uint32_t *)((uint8_t *)&cr->text + GW_TABLE_B) = game_va(COLOR_TABLE);
    UI_VCALL(void(UI_THIS *)(void *, int), &cr->text, VT_SHOW, 0);
    cr->pos = 0;

    font_init(&cr->font, *(char **)game_at(FACE), FACE_SIZE, 1);
    cr->line_h = cr->font.first >= 0 ? cr->font.height + cr->font.first : cr->font.ascent;
    credits_read_text(cr);
    buffer_set_font(&cr->text_buf, &cr->font, NULL, NULL, NULL);
    buffer_set_font(&cr->buf, &cr->font, NULL, NULL, NULL);

    *(struct game_time **)game_at(TIME_ONLY) = &cr->timer;
    time_start(&cr->timer, (void *)(uintptr_t)game_va(STEP_ENTRY), cr, DELAY, 5);
    if (word(PREFS) & 0x800) game_wave_play(wave());
    UI_VCALL(void(UI_THIS *)(void *, int), cr, VT_SHOW, 0);
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), cr, VT_SET_MODAL, 0, (int)game_va(POP_WAIT), 0);
    *(struct game_time **)game_at(TIME_ONLY) = NULL;

    free_lines(cr);
    close_all(cr);
}

// show_credits: the screen made, shown until it ends, and freed. (Like the original, a failed allocation is shown anyway.)
static void UI_CDECL show_credits(void) {
    void *p = game_operator_new(sizeof(struct game_credits));
    struct game_credits *cr = p ? credits_ctor(p) : NULL;
    credits_show(cr);
    if (cr) UI_VCALL(void *(UI_THIS *)(void *, int), cr, VT_SCALAR_DTOR, 1);
}

// ---- Input --------------------------------------------------------------------------------------------------

// A click or a key ends the modal loop; the key is taken (1). The other handlers the class gives do nothing (slots 0x50, the
// left button pressed; 0x5c; 0x44, the mouse moved).
static void UI_THIS credits_on_left_click(struct game_credits *cr, int x, int y) {
    (void)x, (void)y;
    UI_VCALL(void(UI_THIS *)(void *), cr, VT_RELEASE_MODAL);
}
static int UI_THIS credits_on_key_click(struct game_credits *cr, int key, int flags) {
    (void)key, (void)flags;
    UI_VCALL(void(UI_THIS *)(void *), cr, VT_RELEASE_MODAL);
    return 1;
}
static void UI_THIS credits_ignore_2(struct game_credits *cr, int a, int b) { (void)cr, (void)a, (void)b; }

static const struct hook credits_hooks[] = {
    UI_HOOK(0x428780, credits_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x50, 0x31, 0x65, 0x00),  // push -1; push handler
    UI_HOOK(0x428880, credits_read_text, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56),                    // push ecx; push ebx; push esi
    UI_HOOK(0x4289f0, credits_show, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56),
    UI_HOOK(0x428c00, credits_step, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),  // sub esp, 0x10
    // mov eax, [ecx]; call [eax+0xe8] (release_modal)
    UI_HOOK(0x428d60, credits_on_key_click, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    UI_HOOK(0x428d70, credits_on_left_click, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    UI_HOOK(0x428d80, credits_ignore_2, 0xc2, 0x08, 0x00, 0x90, 0x90),  // ret 8 (slot 0x50, the left button down)
    UI_HOOK(0x428d90, credits_ignore_2, 0xc2, 0x08, 0x00, 0x90, 0x90),  // ret 8 (slot 0x5c)
    UI_HOOK(0x428da0, credits_ignore_2, 0xc2, 0x08, 0x00, 0x90, 0x90),  // ret 8 (slot 0x44, the mouse moved)
    UI_HOOK(0x428dd0, credits_on_timer, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x08),  // mov ecx, [ebp+8]
    UI_HOOK(0x428df0, show_credits, 0x55, 0x8b, 0xec, 0x6a, 0xff),          // push -1
};

struct hook_module credits_module = {"credits", credits_hooks, UI_HOOK_COUNT(credits_hooks), NULL, NULL, -1};
