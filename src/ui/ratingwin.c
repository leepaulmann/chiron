// The ratings window, the game's RatingWin, which the game shows at the end of a game (and when a game is retired): the
// picture of the 24 ranks, the player's rating, and the leaders the game was rated as. The window is one global object
// (0x872cb0) built by a static initializer and destroyed by an atexit handler; the functions that open it (rating_open
// 0x496610 and quayle 0x496670, called by the game's end and retire code) set its last leader and make it modal. quiet.c's
// hold of quayle stays chained in front in shadow mode.
//
// The window first shows a list: under a heading, one line for each leader the game's rating might be compared to (the
// lines stack upwards from the bottom of the list's rectangle and each is a clickable spot of the Spot list), and a
// line with the player's rating, with an OK button. A click on a leader's line, or Return or a letter, shows that leader's
// page (sel is the leader's number): the picture of it (a pcx named from the number), the leader's name under it on pages 1,
// 2 and 8, and the other button. In a game language other than English the list is a ListBox instead of drawn lines, and
// the page's heading is made from the leader's name. A second click, Return or a button click goes back to the list, and
// from the list closes the window.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): all its functions are here and
// CHIRON_SKIP=ratingwin gives them all back. The object keeps the original's layout, the toolkit is called directly, and
// what it draws, in what order, and what it writes are the original's.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the stream object the redraw
// builds and tears down at its start and end (it takes the C++ runtime's global at 0x9b3374 away and puts it back) is
// reproduced only as that global's save, zero and restore; the original's "is it a window" tests of the Buffer's address
// (a null object is never given) are left out; the itoa, strcat and strcpy calls are the C library's.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "ratingwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufdraw.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/score.h"
#include "../engine/scroll.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

void ratingwin_size(struct ratingwin_size *s, int big) {
    if (!big) {
        *s = (struct ratingwin_size){0, 0, 0x320, 0x258, 0x320, 0x258};
        return;
    }
    *s = (struct ratingwin_size){0x77, 0x50, 0x320 + 0x77, 0x258 + 0x50, 0x400, 0x300};
}

int ratingwin_line_height(int first, int ascent, int height) { return first < 0 ? ascent : height + first; }

void ratingwin_rects(int32_t rects[RATING_RECTS][4], int dx, int dy) {
    static const int32_t base[RATING_RECTS][4] = {{0x13a, 0x19, 0x301, 0x235}, {0x14c, 0x26, 0x2f0, 0x22e}, {0x289, 0x239, 0x301, 0x24d},
                                                  {0x2a, 0x22, 0x116, 0x81},   {0x1e, 0x13e, 0x11e, 0x1b0}, {0x16c, 0x239, 0x27a, 0x24d}};
    for (int i = 0; i < RATING_RECTS; i++) {
        rects[i][0] = base[i][0] + dx;
        rects[i][1] = base[i][1] + dy;
        rects[i][2] = base[i][2] + dx;
        rects[i][3] = base[i][3] + dy;
    }
}

int ratingwin_page_rect(int32_t rect[4], int page, int left, int top) {
    static const struct {
        int page, x, y, w, h;
    } pages[] = {{1, 0x15b, 0x1f6, 0x187, 0x26}, {2, 0x136, 0x1a5, 0x1cb, 0x32}, {8, 0x13c, 0x1df, 0x1c1, 0x54}};
    for (int i = 0; i < 3; i++) {
        if (pages[i].page != page) continue;
        rect[0] = left + pages[i].x;
        rect[1] = top + pages[i].y;
        rect[2] = rect[0] + pages[i].w;
        rect[3] = rect[1] + pages[i].h;
        return 1;
    }
    return 0;
}

void ratingwin_line_rect(int32_t rect[4], int left, int width, int prev_top, int height) {
    rect[0] = left;
    rect[1] = prev_top - height - 6;
    rect[2] = left + width;
    rect[3] = rect[1] + height;
}

// ---- The object -------------------------------------------------------------------------------------------



struct game_ratingwin {
    struct game_win win;       // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;    // 0x444
    GAME_PAD(0x9cc, 0xa14);
    int32_t x, y, w, h;        // 0xa14: the working numbers the window lays itself out with: where text goes next, and its width
    struct ui_rect clip;       // 0xa24: the part of the picture that is drawn over (the whole window, or the 800 by 600 of it)
    struct ui_rect dialog;     // 0xa34: the area of the list of leaders (and of the list box in other languages)
    struct ui_rect portrait;   // 0xa44: where the leader's picture is drawn
    struct ui_rect button;     // 0xa54: the OK and Back buttons' rectangle
    struct ui_rect title;      // 0xa64: the heading
    struct ui_rect intro;      // 0xa74: the line under the heading
    struct ui_rect rating;     // 0xa84: the player's rating
    struct ui_rect name;       // 0xa94: the rectangle of the line being drawn
    int32_t line_h;            // 0xaa4: the height of a line of the window's font
    int32_t big;               // 0xaa8: the game's flag for a screen larger than the 800 by 600 picture
    struct game_flat_button ok_btn;    // 0xaac: id 0x3e7, shown on the list
    struct game_flat_button back_btn;  // 0x15f8: id 0x3e7, shown on a leader's page
    int32_t page;              // 0x2144: the leader shown, or -1 for the list
    int32_t last;              // 0x2148: the number of the last leader
    struct game_spot spot;     // 0x214c: the list's lines, for a click
    uint8_t list[0xb54];       // 0x2158: a ListBox (see scroll.c)
    struct game_buffer back;   // 0x2cac: the 1024 by 768 backdrop
    struct game_buffer back2;  // 0x3234: the 800 by 600 picture
};
GAME_AT(struct game_ratingwin, x, 0xa14);
GAME_AT(struct game_ratingwin, clip, 0xa24);
GAME_AT(struct game_ratingwin, dialog, 0xa34);
GAME_AT(struct game_ratingwin, portrait, 0xa44);
GAME_AT(struct game_ratingwin, button, 0xa54);
GAME_AT(struct game_ratingwin, title, 0xa64);
GAME_AT(struct game_ratingwin, intro, 0xa74);
GAME_AT(struct game_ratingwin, rating, 0xa84);
GAME_AT(struct game_ratingwin, name, 0xa94);
GAME_AT(struct game_ratingwin, line_h, 0xaa4);
GAME_AT(struct game_ratingwin, big, 0xaa8);
GAME_AT(struct game_ratingwin, ok_btn, 0xaac);
GAME_AT(struct game_ratingwin, back_btn, 0x15f8);
GAME_AT(struct game_ratingwin, page, 0x2144);
GAME_AT(struct game_ratingwin, last, 0x2148);
GAME_AT(struct game_ratingwin, spot, 0x214c);
GAME_AT(struct game_ratingwin, list, 0x2158);
GAME_AT(struct game_ratingwin, back, 0x2cac);
GAME_AT(struct game_ratingwin, back2, 0x3234);
_Static_assert(sizeof(struct game_ratingwin) == 0x37bc, "layout of the game's RatingWin");

// The slots of the window's vtable the screen uses (byte offsets).
enum { VT_SHOW = 0x4, VT_HIDE = 0x8, VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8, VT_REDRAW = 0xf8 };
// The vtables the constructor sets: the window's and the Buffer's.
enum { VTABLE_WIN = 0x66d598, VTABLE_BUF = 0x66d590 };

enum { ID_BUTTON = 0x3e7 };

// The game's data it reads, by address.
enum {
    FONT_LIST = 0x8a40e0,     // struct font *: the font of the list's lines
    FONT_INTRO = 0x8a40e4, FONT_TITLE = 0x8a40e8, FONT_LEADER = 0x8a40f0, FONT_METRIC = 0x8a40bc,
    FONT_BUTTON = 0x6e84b4,   // the Font of the buttons (an object, not a pointer)
    SMALL_SCREEN = 0x8a4168,  // 0 when the picture is the whole window
    GAME_LANGUAGE = 0x9bc054,
    PLURAL_DEFAULT = 0x9bbff0, GENDER_DEFAULT = 0x9bbfec,
    STREAM_GLOBAL = 0x9b3374,  // the C++ runtime's global the original's redraw saves, clears and restores
    FRAME_OK = 0x78dc30,      // the button's three frames, 0x28 bytes apart, the first being the one it lies in
    NET_PEERS = 0x93e8ec, NET_FLAG_A = 0x93e944, NET_FLAG_B = 0x93e8c8,  // a network game's state: the list is not clickable in it
    CURRENT_FACTION = 0x939284,
};
// The text it builds file names and lines with.
enum {
    S_BACK = 0x686e04, S_BACK2 = 0x686e10,
    S_INTRO_LABEL = 0x686e20, S_INTRO_FILE = 0x686e2c,
    S_PAGE_LABEL = 0x686e38, S_PAGE_FILE = 0x686e44,
    S_HEAD_LABEL = 0x686e50, S_HEAD_FILE = 0x686e5c,
    S_PIC_A = 0x686e68, S_PIC_B = 0x686e70,
    S_LIST_LABEL = 0x686e78, S_LIST_FILE = 0x686e84,
    S_LINE_LABEL = 0x686e90, S_LINE_FILE = 0x686e9c,
    S_MARK_A = 0x686ea8, S_MARK_B = 0x686eac,
    S_BOX_LABEL = 0x686eb0, S_BOX_FILE = 0x686ebc,
    S_RATING_A = 0x686ec8, S_RATING_B = 0x686ecc,
    S_SPACE = 0x682820,
};
// The labels (labels.txt entries).
enum { L_OK = 0x299, L_BACK = 0x2d8, L_RATING = 0x424 };

static char *text(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static struct font *font_in(uint32_t addr) { return *(struct font **)game_at(addr); }

static void show(void *w) { UI_VCALL(void(UI_THIS *)(void *, int), w, VT_SHOW, 0); }
static void hide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_HIDE); }
static void redraw(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW); }
static void release_modal(struct game_ratingwin *rw) { UI_VCALL(void(UI_THIS *)(void *), rw, VT_RELEASE_MODAL); }

static void cat(const char *s) { strcat(game_str_buffer, s); }
static void cat_number(char *to, int v) {
    char t[16];
    snprintf(t, sizeof t, "%d", v);
    strcat(to, t);
}

// The list box's window and dialog, which its vbtable places.
static uint8_t *list_part(struct game_ratingwin *rw, int entry) { return rw->list + ((int32_t *)*(void **)rw->list)[entry]; }
static struct game_dialog *list_dlg(struct game_ratingwin *rw) { return (struct game_dialog *)list_part(rw, 2); }
// The Dialog part of a ListBox lies 0xa60 in; the list's attach takes it from there.
enum { LISTBOX_DIALOG = 0xa60, DLG_ITEM_COUNT = 0xb4, DLG_ATTACH_A = 0x24, DLG_ATTACH_B = 0x28 };

// ---- Construction ------------------------------------------------------------------------------------------

static void *UI_THIS ratingwin_ctor(struct game_ratingwin *rw) {
    graphic_win_ctor(&rw->win);
    flat_button_ctor(&rw->ok_btn);
    flat_button_ctor(&rw->back_btn);
    spot_ctor(&rw->spot);
    listbox_ctor(rw->list, 1);
    buffer_ctor(&rw->back);
    buffer_ctor(&rw->back2);
    rw->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    rw->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    return rw;
}

static void UI_THIS ratingwin_dtor(struct game_ratingwin *rw) {
    buffer_dtor(&rw->back2);
    buffer_dtor(&rw->back);
    listbox_dtor(list_part(rw, 1));
    dialog_dtor((struct game_dialog *)list_part(rw, 2));
    graphic_win_dtor((struct game_win *)list_part(rw, 1));
    spot_dtor(&rw->spot);
    flat_button_dtor(&rw->back_btn);
    flat_button_dtor(&rw->ok_btn);
    graphic_win_dtor(&rw->win);
}

static void *UI_THIS ratingwin_scalar_dtor(struct game_ratingwin *rw, int flags) {
    ratingwin_dtor(rw);
    if (flags & 1) game_free(rw);
    return rw;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
static void *UI_THIS ratingwin_operator_delete(struct game_buffer *buf, int flags) {
    return ratingwin_scalar_dtor((struct game_ratingwin *)((uint8_t *)buf - offsetof(struct game_ratingwin, buf)), flags);
}

// ---- Opening the window ------------------------------------------------------------------------------------

// A button over the OK button's rectangle, hidden, in the window's button font and the three frames of the game's OK.
static void make_button(struct game_ratingwin *rw, struct game_flat_button *b, int label) {
    game_str_buffer[0] = 0;
    cat(game_label(label));
    game_base_button_init(b, game_str_buffer, ID_BUTTON, rw->button.left, rw->button.top, rw->button.right - rw->button.left,
                          rw->button.bottom - rw->button.top, rw, 0);
    buffer_set_font(&b->base.buf, game_at(FONT_BUTTON), NULL, NULL, NULL);
    for (int i = 0; i < 3; i++) b->frame[i] = game_at(FRAME_OK + 0x28 * (2 - i));
    redraw(&b->base.win);
    hide(&b->base.win);
}

static void set_rect(struct ui_rect *r, const int32_t v[4]) { r->left = v[0], r->top = v[1], r->right = v[2], r->bottom = v[3]; }

// Builds the window: the pictures are read, the rectangles placed, and the OK and Back buttons made (hidden). Answers
// non-zero when a picture can't be read.
static int UI_THIS ratingwin_init(struct game_ratingwin *rw) {
    rw->w = 0x320, rw->h = 0x258;
    rw->big = word(SMALL_SCREEN);
    spot_init(&rw->spot, 0x20);

    struct ratingwin_size sz;
    ratingwin_size(&sz, rw->big != 0);
    rw->x = sz.x, rw->y = sz.y;
    rw->clip.left = sz.x, rw->clip.top = sz.y;
    rw->clip.right = rw->w + sz.x, rw->clip.bottom = rw->h + sz.y;
    // (The original's window is at the screen's corner whatever its size.)
    graphic_win_init(&rw->win, ui_centred(*game_win_screen_w, sz.width), ui_centred(*game_win_screen_h, sz.height), sz.width, sz.height,
                     game_at(rw->big ? 0x876474 : 0x876470), 0x1000000, NULL, NULL, NULL);

    const struct font *metric = font_in(FONT_METRIC);
    rw->line_h = ratingwin_line_height(metric->first, metric->ascent, metric->height);
    if (buffer_load_pcx(&rw->back, text(S_BACK), NULL, 10, 0xec)) return 1;
    if (buffer_load_pcx(&rw->back2, text(S_BACK2), NULL, 10, 0xec)) return 1;

    int32_t r[RATING_RECTS][4];
    ratingwin_rects(r, rw->clip.left, rw->clip.top);
    set_rect(&rw->dialog, r[0]);
    set_rect(&rw->portrait, r[1]);
    set_rect(&rw->button, r[2]);
    set_rect(&rw->title, r[3]);
    set_rect(&rw->intro, r[4]);
    set_rect(&rw->rating, r[5]);

    make_button(rw, &rw->ok_btn, L_OK);
    make_button(rw, &rw->back_btn, L_BACK);
    graphic_win_fill(&rw->win, 0);
    return 0;
}

// ---- Closing ----------------------------------------------------------------------------------------------

static void close_window(struct game_ratingwin *rw) {
    listbox_close(rw->list);
    release_modal(rw);
    graphic_win_close(&rw->win);
}

static void UI_THIS ratingwin_close(struct game_ratingwin *rw) { close_window(rw); }

// ---- Events -----------------------------------------------------------------------------------------------

static void UI_THIS ratingwin_on_left_click(struct game_ratingwin *rw, int x, int y) {
    if (word(NET_PEERS) & (1 << word(CURRENT_FACTION)) || word(NET_FLAG_A) || word(NET_FLAG_B)) return;
    int id = y, kind = x;
    if (spot_check(&rw->spot, x, y, &id, &kind) != -1) rw->page = id;
    redraw(rw);
}

static void UI_THIS ratingwin_on_selected(struct game_ratingwin *rw, int a, int b) {
    (void)b;
    rw->page = a;
    redraw(rw);
}

static void UI_THIS ratingwin_on_button_clicked(struct game_ratingwin *rw, int id) {
    if (id != ID_BUTTON) return;
    if (rw->page != -1) {
        rw->page = -1;
        redraw(rw);
        return;
    }
    close_window(rw);
}

static int UI_THIS ratingwin_on_key_click(struct game_ratingwin *rw, int a, int b) {
    (void)a, (void)b;
    if (rw->page != -1) {
        rw->page = -1;
        redraw(rw);
        return 1;
    }
    close_window(rw);
    return 1;
}

// ---- Opening -----------------------------------------------------------------------------------------------

// The window object (built by its static initializer) and the page and last leader words of it the openers write.
enum { RATINGWIN = 0x872cb0 };

// rating_open (0x496610): the window shown modal with `last` (clamped to -1..24) as the last leader of its list, on the
// list. Nothing happens in a network game or when the window's init fails.
static void open_at(int last) {
    struct game_ratingwin *rw = game_at(RATINGWIN);
    if (*game_net_multiplayer || ratingwin_init(rw)) return;
    if (last >= 25) last = 24;
    else if (last < -1) last = -1;
    rw->last = last;
    rw->page = -1;
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), rw, VT_SET_MODAL, 0, 0, 0);
}

static void ratingwin_open(int last) { open_at(last); }

// quayle (0x496670, the retire code's): the faction's rating, from its score, gives the last leader: the number of
// leaders i from 2 up to 25 whose (i * i) / 2 the rating reaches, counting until the first it doesn't.
static void ratingwin_retire(int faction) {
    int rating = get_rating(faction, game_factions[faction].score);
    int last = 0;
    for (int i = 2; i - 2 < 24; i++) {
        if (rating < i * i / 2) break;
        last++;
    }
    open_at(last);
}

// ---- Drawing ----------------------------------------------------------------------------------------------

// The leader's title and name as the game's text parts 0 and 1, for the parse of a heading.
static void say_leader(const struct faction_def *def) {
    *game_default_plural = 0;
    *game_default_gender = def->leader_female;
    game_parse_says(0, (char *)def->leader_title, def->leader_female, -1);
    *game_default_plural = 0;
    *game_default_gender = def->leader_female;
    game_parse_says(1, (char *)def->leader_name, def->leader_female, -1);
}

// "title name" into the game's string buffer, as the leader's name line is.
static void leader_line(const struct faction_def *def) {
    game_str_buffer[0] = 0;
    *game_default_gender = def->leader_female;
    *game_default_plural = 0;
    cat(def->leader_title);
    cat(text(S_SPACE));
    *game_default_plural = 0;
    *game_default_gender = def->leader_female;
    cat(def->leader_name);
}

static void set_look(struct game_buffer *b, uint32_t font_addr, int color) {
    buffer_set_font(b, font_in(font_addr), NULL, NULL, NULL);
    buffer_set_text_color(b, color, -1, 1, 1);
}

// The leader's name under a page's picture, in the font and colour of its page, written centred in the page's rectangle
// (the wrapped one for page 8), the picture's clip put back afterwards.
static void draw_page_name(struct game_ratingwin *rw, struct game_buffer *b, const struct faction_def *def) {
    int32_t rect[4];
    if (!ratingwin_page_rect(rect, rw->page, rw->clip.left, rw->clip.top)) return;
    buffer_set_clip(b, (const int32_t *)&rw->portrait);
    memcpy(&rw->name, rect, sizeof rect);
    leader_line(def);
    if (rw->page == 8) {
        buffer_set_font(b, font_in(FONT_LEADER), NULL, NULL, NULL);
        buffer_set_text_color(b, 0x5e, -1, 1, 1);
        buffer_wrap_cent_6(b, game_str_buffer, (const int32_t *)&rw->name);
    } else {
        set_look(b, rw->page == 1 ? FONT_INTRO : FONT_LEADER, 0x45);
        buffer_write_cent_l_7(b, game_str_buffer, (const int32_t *)&rw->name, (int)strlen(game_str_buffer));
    }
    buffer_set_clip(b, b->full);
}

// A leader's page: the heading, the picture of the leader and the name under it; the Back button is shown.
static void draw_page(struct game_ratingwin *rw, struct game_buffer *b, struct game_buffer *pic, const struct faction_def *def) {
    listbox_close(rw->list);
    buffer_set_clip(b, (const int32_t *)&rw->intro);
    if (!word(GAME_LANGUAGE)) {
        game_parse_it(text(S_PAGE_FILE), text(S_PAGE_LABEL));
    } else {
        char label[0x100];
        label[0] = 0;
        strcat(label, text(S_HEAD_LABEL));
        cat_number(label, rw->page);
        say_leader(def);
        game_parse_it(text(S_HEAD_FILE), label);
    }
    buffer_wrap_cent_4(b, game_str_buffer, rw->intro.left, rw->intro.top, rw->intro.right - rw->intro.left);
    buffer_set_clip(b, b->full);
    game_str_buffer[0] = 0;
    cat(text(S_PIC_A));
    cat_number(game_str_buffer, rw->page);
    cat(text(S_PIC_B));
    buffer_load_pcx(pic, game_str_buffer, NULL, 10, 0xec);
    buffer_draw(pic, b, 9, rw->portrait.left, rw->portrait.top);
    draw_page_name(rw, b, def);
    hide(&rw->ok_btn);
    show(&rw->back_btn);
}

// The list of leaders: the heading, one line for each leader as text (the lines stack upward from the bottom of the
// dialog's rectangle, each a spot to click) or as the items of the list box in another language, and the player's
// rating under it; the OK button is shown.
static void draw_list(struct game_ratingwin *rw, struct game_buffer *b, int faction) {
    const struct faction_def *def = &game_faction_defs[faction];
    buffer_set_clip(b, (const int32_t *)&rw->intro);
    game_parse_it(text(S_LIST_FILE), text(S_LIST_LABEL));
    buffer_wrap_cent_4(b, game_str_buffer, rw->intro.left, rw->intro.top, rw->intro.right - rw->intro.left);
    if (!word(GAME_LANGUAGE)) {
        buffer_set_clip(b, b->full);
        struct font *f = font_in(FONT_LIST);
        buffer_set_font(b, f, f, f, NULL);
        buffer_set_text_color(b, 0x63, -1, 1, 1);
        buffer_set_text_color2(b, 0x9b, -1, 1, 1);
        buffer_set_text_color3(b, 0x9b, -1, 1, 1);
        rw->name.left = rw->dialog.left;
        rw->name.top = rw->dialog.bottom + 6;
        rw->name.right = rw->dialog.right;
        rw->name.bottom = rw->dialog.bottom + 10;
        for (int i = 0; rw->last >= 0 && i <= rw->last; i++) {
            char line[0x100], number[16];
            line[0] = 0;
            strcat(line, text(S_LINE_LABEL));
            snprintf(number, sizeof number, "%d", i);
            strcat(line, number);
            *game_default_plural = 0;
            *game_default_gender = def->leader_female;
            game_parse_says(0, (char *)def->leader_title, def->leader_female, -1);
            *game_default_plural = 0;
            *game_default_gender = def->leader_female;
            game_parse_says(1, (char *)def->leader_name, def->leader_female, -1);
            game_parse_it(text(S_LINE_FILE), line);
            if (i == rw->last) {
                strcpy(line, game_str_buffer);
                game_str_buffer[0] = 0;
                cat(text(S_MARK_A));
                cat(line);
                cat(text(S_MARK_B));
            }
            rw->x = rw->dialog.left;
            rw->y = rw->name.top;
            rw->w = rw->dialog.right - rw->dialog.left;
            int h = buffer_wrap_height(b, game_str_buffer, rw->w);
            rw->h = h;
            ratingwin_line_rect((int32_t *)&rw->name, rw->x, rw->w, rw->y, h);
            spot_add(&rw->spot, i, 0, rw->name.left, rw->name.top, rw->name.right - rw->name.left, rw->name.bottom - rw->name.top);
            buffer_wrap_2(b, game_str_buffer, (const int32_t *)&rw->name);
        }
    } else {
        listbox_close(rw->list);
        struct game_dialog *dlg = list_dlg(rw);
        dialog_init_3(dlg, (const int32_t *)&rw->dialog, 0);
        struct font *f = font_in(FONT_LIST);
        dialog_set_font(dlg, f, (int)(uintptr_t)f, (int)(uintptr_t)f);
        dialog_set_text_color(dlg, 0x63, -1, 1, 1);
        ((struct game_listbox *)rw->list)->f10 = 0x9b;
        for (int i = rw->last; i >= 0; i--) {
            char line[0x100], number[16];
            line[0] = 0;
            strcat(line, text(S_BOX_LABEL));
            snprintf(number, sizeof number, "%d", i);
            strcat(line, number);
            *game_default_plural = 0;
            *game_default_gender = def->leader_female;
            game_parse_says(0, (char *)def->leader_title, def->leader_female, -1);
            *game_default_plural = 0;
            *game_default_gender = def->leader_female;
            game_parse_says(1, (char *)def->leader_name, def->leader_female, -1);
            game_parse_it(text(S_BOX_FILE), line);
            game_listbox_item(rw->list, game_str_buffer, i);
        }
        struct game_listbox *l = (struct game_listbox *)rw->list;
        l->f2c = 0;
        l->f14 = -1;
        l->force = 1;
        DLG_F(dlg, DLG_ITEM_COUNT) = 0;
        game_listbox_attach(rw->list + LISTBOX_DIALOG, rw, DLG_F(dlg, DLG_ATTACH_A), DLG_F(dlg, DLG_ATTACH_B), 0x80020);
        listbox_set_selected_pos(l, 0, 1);
        show(list_part(rw, 1));
    }
    rw->page = -1;
    game_str_buffer[0] = 0;
    cat(game_label(L_RATING));
    cat(text(S_RATING_A));
    cat(text(S_SPACE));
    cat(text(S_SPACE));
    cat_number(game_str_buffer, get_rating(word(CURRENT_FACTION), game_factions[word(CURRENT_FACTION)].score));
    cat(text(S_RATING_B));
    set_look(b, FONT_TITLE, 0x9b);
    buffer_set_clip(b, b->full);
    buffer_write_l_4(b, game_str_buffer, (const int32_t *)&rw->rating, (int)strlen(game_str_buffer));
    hide(&rw->back_btn);
    show(&rw->ok_btn);
}

static void UI_THIS ratingwin_on_redraw(struct game_ratingwin *rw) {
    uint32_t *stream = game_at(STREAM_GLOBAL);
    uint32_t saved = *stream;
    *stream = 0;
    int faction = word(CURRENT_FACTION);
    struct game_buffer pic;
    buffer_ctor(&pic);
    struct game_buffer *b = &rw->buf;

    set_look(b, FONT_INTRO, 0x9b);
    buffer_set_clip(b, b->full);
    spot_kill_type(&rw->spot, 0);
    if (rw->big) buffer_copy_full(&rw->back, b, 0, 0, 0, 0, 0x400, 0x300);
    buffer_copy_full(&rw->back2, b, 0, 0, rw->clip.left, rw->clip.top, 0x320, 0x258);
    buffer_set_clip(b, (const int32_t *)&rw->clip);
    buffer_set_clip(b, (const int32_t *)&rw->title);
    game_parse_it(text(S_INTRO_FILE), text(S_INTRO_LABEL));
    buffer_wrap_cent_4(b, game_str_buffer, rw->title.left, rw->title.top, rw->title.right - rw->title.left);
    set_look(b, FONT_TITLE, 0x63);
    if (rw->page != -1) draw_page(rw, b, &pic, &game_faction_defs[faction]);
    else draw_list(rw, b, faction);

    buffer_dtor(&pic);
    *stream = saved;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook ratingwin_hooks[] = {
    UI_HOOK(0x4951a0, ratingwin_init, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0x6a, 0x20, 0xc7, 0x86),  // push ebx; push esi; mov esi, ecx; push edi; push 0x20
    UI_HOOK(0x4956d0, ratingwin_on_redraw, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x45, 0x8d, 0x65, 0x00),
    UI_HOOK(0x4964a0, ratingwin_close, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x58, 0x21, 0x00, 0x00),  // push esi; mov esi, ecx; lea ecx, [esi+0x2158]
    UI_HOOK(0x4964d0, ratingwin_on_left_click, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0x8b, 0x0d),
    UI_HOOK(0x496540, ratingwin_on_selected, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x8b, 0x11),
    UI_HOOK(0x496560, ratingwin_on_button_clicked, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56, 0x3d),
    UI_HOOK(0x496610, ratingwin_open, 0x55, 0x8b, 0xec, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // push ebp; mov ebp, esp; mov eax, [0x93f660]
    UI_HOOK(0x496670, ratingwin_retire, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),          // push ebp; mov ebp, esp; mov eax, [ebp+8]
    UI_HOOK(0x4965c0, ratingwin_on_key_click, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x44, 0x21, 0x00, 0x00),
    UI_HOOK(0x496710, ratingwin_dtor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x9e, 0x8c, 0x65, 0x00),
    UI_HOOK(0x496810, ratingwin_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xfe, 0x8c, 0x65, 0x00),
    UI_HOOK_CALL(0x4968c0, ratingwin_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0xe8, 0x45, 0xfe, 0xff, 0xff),
    UI_HOOK(0x4968f0, ratingwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),  // sub ecx, 0x444 (then a jump to the scalar destructor)
};

struct hook_module ratingwin_module = {"ratingwin", ratingwin_hooks, UI_HOOK_COUNT(ratingwin_hooks), NULL, NULL, -1};
