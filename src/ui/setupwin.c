// The pop-up list of choices, the game's SetupWin: the window the setup screens (config_game, custom_planet, size_of_planet,
// map_menu and the top menu) open to let the player pick one line of a list. It is a GraphicWin built on the caller's stack and run
// modally by do_menu_rightside: the lines come from a label of the rules text, or from the list of a Dialog that gives them (a combo
// box), and the window opens over six frames of a movie strip that is cut into one picture per line, with a title (a line
// "#TITLE ...") on a bar above.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): all its functions are here and
// CHIRON_SKIP=setupwin gives them all back. The object keeps the original's layout, the toolkit is called directly, and what it
// draws, in what order, and what it writes are the original's.
//
// Differences from the original that can't be seen: the unused Buffer that do_menu_rightside builds and takes down on its stack is
// left out, and the exception frames are not reproduced. Differences from OpenSMACX/Thinker: they have none of these functions'
// bodies; the names here are our own.
#include "setupwin.h"

// Some functions below are not hooked yet (see the hook table), so the compiler sees them unused.
#pragma GCC diagnostic ignored "-Wunused-function"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/bufdraw.h"
#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- The pure parts -----------------------------------------------------------------------------------------

int setupwin_scale_x(int screen_w, int v) {
    int p = screen_w * v;
    int bias = (p >> 31) & 0x3ff;
    return (p + bias) >> 10;
}

int setupwin_scale_y(int screen_h, int v) {
    int p = screen_h * v;
    int32_t hi = (int32_t)(((int64_t)p * 0x2aaaaaab) >> 32);
    int q = hi >> 7;
    return q + (int)((uint32_t)q >> 31);
}

void setupwin_place(struct setupwin_place *p, int screen_w, int screen_h, int strip_w, int strip_neg_h, int rows, int has_title) {
    int h = -(strip_neg_h * rows);
    if (has_title) {
        h += 0x14 - strip_neg_h;
        rows++;
    }
    p->rows = rows;
    p->h = h;
    p->x = screen_w - strip_w;
    p->y = screen_h - h;
}

void setupwin_item_rect(struct ui_rect *r, int strip_neg_h, int has_title, int index) {
    int top = has_title ? 0x14 - strip_neg_h : 0;
    top += index * -strip_neg_h;
    r->left = 0xf;
    r->right = 0x12c;
    r->top = top;
    r->bottom = top - strip_neg_h;
}

void setupwin_item_text_rect(struct ui_rect *r, const struct ui_rect *hit) {
    int t = hit->top + 0x1f;
    r->left = hit->left + 0xc;
    r->top = t + 2;
    r->right = hit->right + 4;
    r->bottom = t + 0x1a - 2;
}

void setupwin_title_rect(struct ui_rect *r) {
    r->left = 0xf + 4;
    r->top = 0x1f + 2;
    r->right = 0x12c - 4;
    r->bottom = 0x1f + 0x1a - 2;
}

int setupwin_key(int key, int sel, int count, int *new_sel) {
    switch (key) {
    case 0xd: return SETUPWIN_KEY_PICK;
    case 0x1b: return SETUPWIN_KEY_CANCEL;
    case 0x26:  // Up
        *new_sel = sel == 0 ? count - 1 : sel - 1;
        return SETUPWIN_KEY_MOVE;
    case 0x28:  // Down
        *new_sel = sel == count - 1 ? 0 : sel + 1;
        return SETUPWIN_KEY_MOVE;
    }
    return SETUPWIN_KEY_NONE;
}

int setupwin_picture(int index) { return index < 0 ? 0 : index > 2 ? 2 : index; }

// ---- The object -------------------------------------------------------------------------------------------

struct game_setupwin {
    struct game_win win;         // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;      // 0x444
    GAME_PAD(0x9cc, 0xa14);
    int32_t screen_w, screen_h;  // 0xa14: the screen's size while it is open, else 0
    struct game_buffer *pic[3];  // 0xa1c: three pictures on the main screen that the highlighted line repaints (the caller sets them)
    int32_t pic_x[3];            // 0xa28
    int32_t pic_y[3];            // 0xa34
    struct game_win *parent;     // 0xa40: the top menu's window, where the window is shown over
    struct game_buffer canvas;   // 0xa44: closed and reopened by the window
    int32_t rows;                // 0xfcc: how many lines (and the title row) the window has
    int32_t sel;                 // 0xfd0: the line the window is on, -1 for none
    struct game_spot spot;       // 0xfd4: the lines' hit rectangles
    uint8_t list[0x30];          // 0xfe0: the lines' texts (a string list with its virtual base)
    uint8_t *shown;              // 0x1010: the list the lines are read from: this one, or a Dialog's
    struct game_win *owner;      // 0x1014: the Dialog (a combo box) that gives the lines, or 0
    GAME_PAD(0x1018, 0x1118);
    struct game_buffer strip;    // 0x1118: the movie strip's picture of one line
};
GAME_AT(struct game_setupwin, buf, 0x444);
GAME_AT(struct game_setupwin, screen_w, 0xa14);
GAME_AT(struct game_setupwin, pic, 0xa1c);
GAME_AT(struct game_setupwin, pic_x, 0xa28);
GAME_AT(struct game_setupwin, pic_y, 0xa34);
GAME_AT(struct game_setupwin, parent, 0xa40);
GAME_AT(struct game_setupwin, canvas, 0xa44);
GAME_AT(struct game_setupwin, rows, 0xfcc);
GAME_AT(struct game_setupwin, sel, 0xfd0);
GAME_AT(struct game_setupwin, spot, 0xfd4);
GAME_AT(struct game_setupwin, list, 0xfe0);
GAME_AT(struct game_setupwin, shown, 0x1010);
GAME_AT(struct game_setupwin, owner, 0x1014);
GAME_AT(struct game_setupwin, strip, 0x1118);
_Static_assert(sizeof(struct game_setupwin) == 0x1118 + 0x588, "layout of the game's SetupWin");

// The vtables the constructor sets: the window's and the Buffer's.
enum { VTABLE_WIN = 0x66d8e8, VTABLE_BUF = 0x66d8e0 };
// The slots of the window's vtable the screen uses (byte offsets).
enum { VT_SHOW = 0x4, VT_HIDE = 0x8, VT_MOUSE_MOVE = 0x44, VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8, VT_REDRAW = 0xfc };

// The game's data it reads (by address).
enum {
    TOP_MENU_WIN = 0x945824,  // the top menu's window
    SCREEN_W = 0x9b7b1c,
    SCREEN_H = 0x9b7b20,
    FONT_FACE = 0x691b2c,     // the face the lines' font is made with
    EXPANSION = 0x9a6488,
    SOUND_FLAGS = 0x9a6490,   // bit 0x400 plays the opening sound
    BUSY = 0x9b7ad8,          // set while the window is opening
    TEXT_FILE = 0x6873f4,     // the rules file the lines are read from
    TITLE_TAG = 0x687410,     // the tag after a '#' that makes a line the title (seven characters of it are compared)
    WAVE_FILE = 0x687400,
    FLIC_FILE = 0x687418,
    PALETTE_A = 0x6f117c,     // what the window's word at 0xa0 is set to: with the expansion and without
    PALETTE_B = 0x6f1a7c,
    DEFAULT_LABEL = 0x8a6268,
};

// ---- The string list of lines --------------------------------------------------------------------------------

// A list as the original builds it in place: the list and its virtual base. Its own constructor, inlined.
enum { SL_VTABLE = 0x6698c4, SL_PART_VTABLE = 0x6698c0, SL_BASE_VTABLE = 0x6693a4, SL_BASE_PART = 0x6693a0, SL_VBPTR = 0x66b0ec,
       SL_VB_VTABLE = 0x6693ac, SL_HEAD = 0x9b3374 };

static void list_set_part(uint8_t *o, uint32_t vtable) {
    const int32_t *vbtable = (const int32_t *)(uintptr_t)((struct game_strlist *)o)->vbptr;
    *(uint32_t *)(o + 4 + vbtable[1]) = vtable;
}

static void list_build(uint8_t *o) {
    uint32_t *head = game_at(SL_HEAD);
    *(uint32_t *)(o + 4) = game_va(SL_VBPTR);
    *(uint32_t *)(o + 0x28) = game_va(SL_VB_VTABLE);
    *(uint32_t *)(o + 0x2c) = *head;
    *head = 0;
    *(uint32_t *)o = game_va(SL_BASE_VTABLE);
    list_set_part(o, game_va(SL_BASE_PART));
    memset(o + 8, 0, 0x14);
    *(uint32_t *)o = game_va(SL_VTABLE);
    list_set_part(o, game_va(SL_PART_VTABLE));
}

static void list_empty(struct game_strlist *l) {
    strlist_remove_all(l);
    l->idx = 0;
}

static void list_add(struct game_strlist *l, int id, char *s) {
    uint8_t *o = (uint8_t *)l;
    *(char **)(o + 0x1c) = s;
    *(int32_t *)(o + 0x20) = 0;
    *(int32_t *)(o + 0x24) = 0;
    strlist_add(l, id);
}

// ---- Construction and destruction ----------------------------------------------------------------------------

static void *UI_THIS setupwin_ctor(struct game_setupwin *sw) {
    graphic_win_ctor(&sw->win);
    buffer_ctor(&sw->canvas);
    game_spot_ctor(&sw->spot);
    list_build(sw->list);
    buffer_ctor(&sw->strip);
    sw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    sw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    sw->pic[0] = sw->pic[1] = sw->pic[2] = NULL;
    sw->sel = 0;
    sw->rows = 0;
    sw->parent = *(struct game_win **)game_at(TOP_MENU_WIN);
    sw->owner = NULL;
    sw->screen_w = *(int32_t *)game_at(SCREEN_W);
    sw->screen_h = *(int32_t *)game_at(SCREEN_H);
    return sw;
}

static void UI_THIS setupwin_close(struct game_setupwin *sw) {
    sw->sel = 0;
    sw->rows = 0;
    sw->screen_w = sw->screen_h = 0;
    buffer_close(&sw->canvas);
    spot_shutdown(&sw->spot);
    list_empty((struct game_strlist *)sw->list);
}

static void UI_THIS setupwin_dtor(struct game_setupwin *sw) {
    sw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    sw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    setupwin_close(sw);
    struct game_strlist *l = (struct game_strlist *)sw->list;
    buffer_dtor(&sw->strip);
    *(uint32_t *)sw->list = game_va(SL_VTABLE);
    list_set_part(sw->list, game_va(SL_PART_VTABLE));
    list_empty(l);
    *(uint32_t *)sw->list = game_va(SL_BASE_VTABLE);
    list_set_part(sw->list, game_va(SL_BASE_PART));
    list_empty(l);
    *(uint32_t *)(sw->list + 0x28) = game_va(SL_VB_VTABLE);
    *(uint32_t *)game_at(SL_HEAD) = *(uint32_t *)(sw->list + 0x2c);
    spot_dtor(&sw->spot);
    buffer_dtor(&sw->canvas);
    graphic_win_dtor(&sw->win);
}

static void *UI_THIS setupwin_scalar_dtor(struct game_setupwin *sw, int flags) {
    setupwin_dtor(sw);
    if (flags & 1) game_free(sw);
    return sw;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
static void *UI_THIS setupwin_operator_delete(struct game_buffer *buf, int flags) {
    return setupwin_scalar_dtor((struct game_setupwin *)((uint8_t *)buf - offsetof(struct game_setupwin, buf)), flags);
}

// ---- Scaling (UNK1 to UNK4) ------------------------------------------------------------------------------------

static int UI_THIS setupwin_scale_x_fn(struct game_setupwin *sw, int v) { return setupwin_scale_x(sw->screen_w, v); }
static int UI_THIS setupwin_scale_y_fn(struct game_setupwin *sw, int v) { return setupwin_scale_y(sw->screen_h, v); }
static int UI_THIS setupwin_zero(void *unused, int v) {
    (void)unused;
    (void)v;
    return 0;
}

// ---- Drawing one line --------------------------------------------------------------------------------------

static void UI_THIS setupwin_draw_item(struct game_setupwin *sw, int index, int hilite) {
    if (index >= sw->rows) return;
    struct game_buffer *buf = &sw->buf;
    struct ui_rect hit;
    spot_get_rect(&sw->spot, index, 0, (int32_t *)&hit);
    struct ui_rect r;
    setupwin_item_text_rect(&r, &hit);
    // The text is clipped to the band, over a fresh copy of the row's picture.
    int32_t clip[4] = {hit.left, hit.top + 0x1f, hit.right, hit.top + 0x1f + 0x1a};
    buffer_set_clip(buf, clip);
    buffer_set_text_color(buf, hilite ? 0xca : 0xcd, -1, 1, 1);
    buffer_copy_full(&sw->strip, buf, 0, 0, hit.left - 0xf, hit.top, sw->strip.width, -sw->strip.neg_height);
    if (index >= 0) {
        struct game_strlist *l = (struct game_strlist *)sw->shown;
        if (index <= l->count - 1) {
            l->cur = l->head;
            for (int k = index; k > 0; k--) l->cur = l->cur->next;
            l->idx = index;
        }
        char *text = NULL;
        if (l->head) text = *(char **)((uint8_t *)l->cur->item + 4);
        (*game_char_upper)(text);
        if (text) {
            char *p = strchr(text, '|');
            if (p) *p = ' ';
            p = strchr(text, '(');
            if (p) p[-1] = 0;
        }
        if (l->head) {
            text = *(char **)((uint8_t *)l->cur->item + 4);
            if (text) buffer_write_cent_l_7(buf, text, (int32_t *)&r, (int)strlen(text));
        }
    }
    if (hilite && *(void **)game_at(TOP_MENU_WIN)) {
        int w = *(int32_t *)game_at(SCREEN_W);
        if (w == 0x320 || w == 0x400) {
            int k = setupwin_picture(index);
            struct game_buffer *pic = sw->pic[k];
            if (pic) {
                struct game_win *tm = *(struct game_win **)game_at(TOP_MENU_WIN);
                struct game_buffer *dest = (struct game_buffer *)((uint8_t *)tm + 0x444);
                if (buffer_get_pixel(pic, 0, 0) == 9)
                    buffer_draw_2(pic, dest, 9, sw->pic_x[k], sw->pic_y[k], 1, 1);
                else
                    buffer_copy_full(pic, dest, 0, 0, sw->pic_x[k], sw->pic_y[k], pic->width, -pic->neg_height);
                graphic_win_soft_update(tm, sw->pic_x[k], sw->pic_y[k], pic->width, -pic->neg_height);
            }
        }
    }
    buffer_set_clip(buf, buf->full);
}

// ---- Mouse and keys ------------------------------------------------------------------------------------------

static void UI_THIS setupwin_on_left_click(struct game_setupwin *sw, int x, int y) {
    int id = y;
    if (spot_check(&sw->spot, x, y, &id, NULL) != -1) {
        UI_VCALL(void(UI_THIS *)(void *, int, int), sw, VT_MOUSE_MOVE, x, y);
        UI_VCALL(void(UI_THIS *)(void *), sw, VT_RELEASE_MODAL);
    }
}

static void UI_THIS setupwin_on_mouse_move(struct game_setupwin *sw, int x, int y) {
    int id = y;
    if (spot_check(&sw->spot, x, y, &id, NULL) != -1 && id != sw->sel) {
        setupwin_draw_item(sw, sw->sel, 0);
        sw->sel = id;
        setupwin_draw_item(sw, id, 1);
        graphic_win_soft_update_2(&sw->win);
    }
}

static int UI_THIS setupwin_on_key_click(struct game_setupwin *sw, int unused, int key) {
    (void)unused;
    int next = 0;
    switch (setupwin_key(key, sw->sel, sw->rows, &next)) {
    case SETUPWIN_KEY_MOVE: {
        setupwin_draw_item(sw, sw->sel, 0);
        sw->sel = next;
        setupwin_draw_item(sw, next, 1);
        graphic_win_soft_update_2(&sw->win);
        return 1;
    }
    case SETUPWIN_KEY_CANCEL:
        sw->sel = -1;
        UI_VCALL(void(UI_THIS *)(void *), sw, VT_RELEASE_MODAL);
        return 1;
    case SETUPWIN_KEY_PICK:
        UI_VCALL(void(UI_THIS *)(void *), sw, VT_RELEASE_MODAL);
        return 1;
    }
    return 0;
}

// ---- Running the menu -----------------------------------------------------------------------------------------

// A movie player on the stack: the object, its Buffer (at 4) and its palette (at 0x5bc) are taken down in this order.
enum { FLIC_BUFFER = 4, FLIC_PALETTE = 0x5bc, FLIC_NEXT = 0x5ac, FLIC_SIZE = 0xb00, WAVE_SIZE = 0x70 };
static void flic_end(uint8_t *f) {
    game_flic_dtor(f);
    game_palette_dtor(f + FLIC_PALETTE);
    game_buffer_dtor(f + FLIC_BUFFER);
}

// Six frames of the strip: each takes at least 10 ms, with the movie's next frame decoded into the strip's Buffer, every row
// copied down onto the window (the title row's bar filled in), and the window redrawn.
static void strip_frames(struct game_setupwin *sw, uint8_t *flic, int has_title) {
    for (int c = 6; c > 0; c--) {
        uint32_t t = game_time_get_time();
        game_flic_frame(flic, *(int32_t *)(flic + FLIC_NEXT), *(int32_t *)(flic + FLIC_NEXT + 4));
        int y = 0;
        for (int i = 0; i < sw->rows; i++) {
            buffer_copy_full(&sw->strip, &sw->buf, 0, 0, 0, y, sw->strip.width, -sw->strip.neg_height);
            y -= sw->strip.neg_height;
            if (i == 0 && has_title) {
                buffer_fill(&sw->buf, 0, y, sw->strip.width, 0x14, 9);
                y += 0x14;
            }
        }
        UI_VCALL(void(UI_THIS *)(void *), sw, VT_REDRAW);
        while (game_time_get_time() - t < 10) {
        }
    }
}

static int UI_THIS setupwin_do_menu_rightside(struct game_setupwin *sw, char *label, int initial) {
    struct font font;
    uint8_t wave[WAVE_SIZE] __attribute__((aligned(4)));
    uint8_t flic[FLIC_SIZE] __attribute__((aligned(4)));
    char title[0x100];
    font_ctor(&font);
    game_wave_ctor(wave);
    game_flic_ctor(flic);
    int result = -1;

    sw->sel = 0;
    sw->rows = 0;
    sw->screen_w = sw->screen_h = 0;
    buffer_close(&sw->canvas);
    spot_shutdown(&sw->spot);
    struct game_strlist *list = (struct game_strlist *)sw->list;
    list_empty(list);
    sw->screen_w = *(int32_t *)game_at(SCREEN_W);
    sw->screen_h = *(int32_t *)game_at(SCREEN_H);
    if (!sw->parent) goto done;
    if (!label && !sw->owner) goto done;
    if (!sw->owner) {
        if (game_x_text_open(game_at(TEXT_FILE), label)) goto done;
    }
    list_empty(list);
    *(int32_t *)((uint8_t *)list + 0x18) = 0;
    font_init(&font, *(char **)game_at(FONT_FACE), 0x12, 1);
    game_wave_load(wave, game_at(WAVE_FILE));
    title[0] = 0;
    sw->sel = initial;
    if (sw->owner) {
        uint8_t *o = (uint8_t *)sw->owner;
        int32_t off = (*(int32_t **)(o + 0x21d0))[2];
        sw->shown = o + off + 0x228c;
        sw->rows = ((struct game_strlist *)sw->shown)->count;
        int32_t pre = *(int32_t *)(o + 0xa44);
        if (pre >= 0) sw->sel = pre;
        char *t = *(char **)(o + 0xa48);
        if (t) strcpy(title, t);
    } else {
        sw->rows = 0;
        int seen = 0;
        for (;;) {
            char *line = ((char *(*)(void))game_text_get)();
            if (line && *line == '#') {
                char *tag = line + 1;
                if (game_strnicmp(tag, game_at(TITLE_TAG), 7) == 0) {
                    tag += 7;
                    purge_spaces(tag);
                    purge_leading(tag);
                    title[0] = 0;
                    strcpy(title, tag);
                }
                continue;
            }
            if (!line) break;
            if (!*line) {
                if (seen) break;
                seen = 1;
                continue;
            }
            seen = 1;
            int id = sw->rows++;
            list_add(list, id, line);
        }
        sw->shown = sw->list;
        game_text_close();
    }

    int has_title = title[0] != 0;
    spot_init(&sw->spot, sw->rows + 2);
    buffer_init(&sw->strip, 0x162, 0x4b, 0, NULL);
    game_flic_load(flic, &sw->strip, game_at(FLIC_FILE), 0, 0, 0);
    struct setupwin_place place;
    setupwin_place(&place, sw->screen_w, sw->screen_h, sw->strip.width, sw->strip.neg_height, sw->rows, has_title);
    sw->rows = place.rows;
    graphic_win_init(&sw->win, place.x, place.y, sw->strip.width, place.h, NULL, 0x1000020, sw->parent, NULL, NULL);
    *(uint32_t *)((uint8_t *)sw + 0xa0) = game_va(*(int32_t *)game_at(EXPANSION) ? PALETTE_A : PALETTE_B);
    UI_VCALL(void(UI_THIS *)(void *, int), sw, VT_SHOW, 0);
    buffer_set_text_color(&sw->buf, 0x41, -1, 1, 1);
    buffer_set_font(&sw->buf, &font, NULL, NULL, NULL);
    *(int32_t *)game_at(BUSY) = 1;
    if (*(uint32_t *)game_at(SOUND_FLAGS) & 0x400) game_wave_play(wave);
    strip_frames(sw, flic, has_title);

    // The title bar, and the hit rectangle of each line.
    if (has_title) {
        struct ui_rect r;
        buffer_set_text_color(&sw->buf, 0x42, -1, 1, 1);
        setupwin_title_rect(&r);
        buffer_write_cent_l_7(&sw->buf, title, (int32_t *)&r, (int)strlen(title));
        sw->rows--;
    }
    for (int i = 0; i < sw->rows; i++) {
        struct ui_rect hit;
        setupwin_item_rect(&hit, sw->strip.neg_height, has_title, i);
        spot_add(&sw->spot, i, 0, hit.left, hit.top, hit.right - hit.left, hit.bottom - hit.top);
    }
    *(int32_t *)game_at(BUSY) = 0;
    for (int i = 0; i < sw->rows; i++) setupwin_draw_item(sw, i, i == sw->sel);
    graphic_win_soft_update_2(&sw->win);
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), sw, VT_SET_MODAL, 0, 0, 0);
    if (has_title) sw->rows++;
    strip_frames(sw, flic, has_title);

    spot_shutdown(&sw->spot);
    buffer_close(&sw->canvas);
    {
        struct game_buffer *pb = (struct game_buffer *)((uint8_t *)sw->parent + 0x444);
        buffer_set_clip(pb, pb->full);
    }
    UI_VCALL(void(UI_THIS *)(void *), sw, VT_HIDE);
    if (sw->owner && sw->sel >= 0) {
        uint8_t *o = (uint8_t *)sw->owner;
        int32_t off = (*(int32_t **)(o + 0x21d0))[2];
        result = dialog_pos_to_id((struct game_dlg *)(o + off + 0x21d0), sw->sel);
    } else {
        result = sw->sel;
    }
done:
    flic_end(flic);
    game_wave_dtor(wave);
    font_dtor(&font);
    return result;
}

static int UI_THIS setupwin_do_menu(struct game_setupwin *sw, char *label, int mode, int initial) {
    if (mode != 1) return -1;
    return setupwin_do_menu_rightside(sw, label, initial);
}

static int UI_THIS setupwin_do_menu_2(struct game_setupwin *sw, struct game_win *owner, int mode, int initial) {
    sw->owner = owner;
    if (mode != 1) {
        sw->owner = NULL;
        return -1;
    }
    int r = setupwin_do_menu_rightside(sw, game_at(DEFAULT_LABEL), initial);
    sw->owner = NULL;
    return r;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)

static const struct hook setupwin_hooks[] = {
    // The entries marked UNVERIFIED are left with the original: no planted wrong value in them can be seen by a scene.
    // - The constructor: its fields are all set again before they are used (do_menu_rightside clears the counts and takes
    //   the screen's size; top_menu sets the parent window itself, after the constructor), so a constructor that left
    //   the parent empty changed no snap of setupwin.scene.
    // - close: what it clears, do_menu_rightside clears again before the next list.
    // - The two scaling slots and the two zero slots: virtual slots nothing in the scenes calls (planted ones that wrote
    //   to the log never did).
    // - The destructors and the delete operator: run when a setup screen's function returns, after which nothing that
    //   a scene sees depends on them.
    // do_menu_2 (the list of a popup's lines, which the title menu and the Start Game set-up use) is hooked: an initial line
    // one further had changed no snap of setupwin_start.scene, but the answer one further sent setupwin.scene's Start Game
    // click to the next line ("start-list" on).
    // UNVERIFIED: UI_HOOK(0x4ad880, setupwin_ctor, SEH_PROLOGUE),
    // UNVERIFIED: UI_HOOK(0x4ad9c0, setupwin_close, PROLOGUE, 0x51, 0x53),
    // UNVERIFIED: UI_HOOK(0x4ada80, setupwin_scale_x_fn, PROLOGUE, 0x8b, 0x81),
    // UNVERIFIED: UI_HOOK(0x4adaa0, setupwin_scale_y_fn, PROLOGUE, 0x8b, 0x89),
    // UNVERIFIED: UI_HOOK(0x4adad0, setupwin_zero, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    // UNVERIFIED: UI_HOOK(0x4adae0, setupwin_zero, 0x33, 0xc0, 0xc2, 0x04, 0x00),
    UI_HOOK(0x4adaf0, setupwin_do_menu, PROLOGUE, 0x8b, 0x45, 0x0c),
    UI_HOOK(0x4adb20, setupwin_do_menu_2, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x4adb70, setupwin_do_menu_rightside, PROLOGUE, 0x64, 0xa1),
    UI_HOOK(0x4ae340, setupwin_on_left_click, PROLOGUE, 0x53, 0x8b, 0x5d, 0x08),
    UI_HOOK(0x4ae380, setupwin_on_mouse_move, PROLOGUE, 0x8b, 0x55, 0x08),
    UI_HOOK(0x4ae3e0, setupwin_on_key_click, PROLOGUE, 0x8b, 0x45, 0x0c),
    UI_HOOK(0x4ae4d0, setupwin_draw_item, PROLOGUE, 0x83, 0xec, 0x10),
    // UNVERIFIED: UI_HOOK(0x4ae760, setupwin_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1),
    // UNVERIFIED: UI_HOOK(0x4ae790, setupwin_dtor, SEH_PROLOGUE),
    // UNVERIFIED: UI_HOOK(0x4ae9a0, setupwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
};

struct hook_module setupwin_module = {"setupwin", setupwin_hooks, UI_HOOK_COUNT(setupwin_hooks), NULL, NULL, -1};
