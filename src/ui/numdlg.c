// The game's NumDlg: the dialog behind the Gamma Correction button of the Preferences window, which asks for a gamma number. It
// shows a bar of the 236 shades of grey the palette's entries 10 to 245 hold as a ramp through the gamma the slider under it gives,
// the number above it, the slider (1 to 400, a hundredth each) and the buttons OK and CANCEL. Moving the slider rebuilds the ramp
// in the dialog's own palette, so the bar shows the gamma at once; when the dialog ends the number it was left with (the slider's,
// for OK; the one it was given, for CANCEL or a key) is applied to the palette the caller gave it, in place, and returned. CANCEL
// therefore still applies the number it was given to the palette (as the original does).
//
// The dialog is no global object: the caller builds it on its stack (the Preferences window, src/ui/prefwin.c, makes and unmakes one
// on every button click), runs it, and destroys it with the class's destructor. The game's other caller (0x451a10, artload's
// load_gamma, from the first loader driver at every start) runs it with the flag set, which only applies the number to the palette.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=numdlg gives the hooked functions back.
// The palette arithmetic is the original's, step by step in the x87's double precision: pow is the game's own C runtime's, the
// results are clamped to 0 and 1 in the original's order and truncated as its ftol does.
//
// The constructor (0x5c8da0) builds the members and sets the number to 1.0, which run() overwrites before anything is drawn; the
// class's close (0x5c9330, called by run() as the dialog ends) puts the members and the window away after the window is hidden; the
// answer to the window's query (0x5c9410) is `return 1`. No snap showed a plant in them, so scene.c's `host life_cw` checks them on
// a scratch dialog (built, asked, closed; its fields recorded after each step). The destructor (0x456110, emitted in block 45 where
// it is used) stays the original's. The flag-1 path of run() is the original's arithmetic too, and runs at every start
// (load_gamma): a plant applying 1.5 times the number changed the first snap of numdlg.scene (the whole screen, until the dialog's
// own palette work replaces it).
//
// Differences from OpenSMACX/Thinker: neither has these bodies; the names are our own.
#include "numdlg.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/button.h"
#include "../engine/game.h"
#include "../engine/palette.h"
#include "../engine/screen.h"
#include "../engine/scroll.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- The object -------------------------------------------------------------------------------------------

enum { SCROLL_SIZE = 0x214c, BUTTON_SIZE = 0xb00 };

struct game_numdlg {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    struct numdlg_layout layout;  // 0xa14: the bar, a spare rectangle, the slider, OK, CANCEL
    struct palette *target;       // 0xa64: the palette the number is applied to when the dialog ends (0 once it is put away)
    struct palette palette;       // 0xa68: the dialog's own, which shows the ramp in the bar
    struct font font;             // 0xebc: the buttons' and the number's
    float given;                  // 0xee4: the number the dialog was given
    double value;                 // 0xee8: the number (1.0 until run; the slider's or the given one when it ends)
    uint8_t scroll[SCROLL_SIZE];  // 0xef0: the slider (a Scroll)
    uint8_t edit[0xb74];          // 0x303c: an EditBox made and closed with the dialog and never shown
    uint8_t ok[BUTTON_SIZE];      // 0x3bb0: PushButtons, ids -1 and -2
    uint8_t cancel[BUTTON_SIZE];  // 0x46b0
};
GAME_AT(struct game_numdlg, layout, 0xa14);
GAME_AT(struct game_numdlg, target, 0xa64);
GAME_AT(struct game_numdlg, palette, 0xa68);
GAME_AT(struct game_numdlg, font, 0xebc);
GAME_AT(struct game_numdlg, given, 0xee4);
GAME_AT(struct game_numdlg, value, 0xee8);
GAME_AT(struct game_numdlg, scroll, 0xef0);
GAME_AT(struct game_numdlg, edit, 0x303c);
GAME_AT(struct game_numdlg, ok, 0x3bb0);
GAME_AT(struct game_numdlg, cancel, 0x46b0);
_Static_assert(sizeof(struct game_numdlg) == 0x51b0, "layout of the game's NumDlg");

// The window's vtable slots used (byte offsets), and the buttons'.
enum { VT_SHOW = 0x4, VT_HIDE = 0x8, VT_REDRAW_SELF = 0x30, VT_APPLY = 0xc0, VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8,
       VT_REDRAW = 0xf8 };
enum { ID_OK = -1, ID_CANCEL = -2 };

// ---- The game's data and code it uses (by address) ---------------------------------------------------------

enum {
    SCREEN_W = 0x9b7b1c,
    SCREEN_H = 0x9b7b20,
    FONT_FACE = 0x691e74,
    FORMAT = 0x691e7c,     // "%f"
    LABEL_OK = 0x9b8d80,   // char *: the buttons' labels
    LABEL_CANCEL = 0x9b8d84,
    HUNDRED_F = 0x66d58c,  // float 100: the slider's position is the number times this
    HUNDREDTH = 0x66eb38,  // double 0.01: and back
    ONE = 0x66d8d8,        // double 1.0
    ZERO = 0x66fa70,       // double 0.0
    STEP = 0x66fa78,       // double 1/235: a shade's share of white
    SCALE = 0x66fa68,      // double 235.99: back to a shade
    CRT_POW = 0x646a99,
    CRT_SPRINTF = 0x646a25,
    CLOSE = 0x5c9330,  // the class's close: the members put away, then the window (called by its game address)
    // The members' constructors and closes, called by their game addresses as the original calls them.
    GW_CTOR = 0x5d4cf0, PAL_CTOR = 0x5fe2a0, FONT_CTOR = 0x618ea0, SCROLL_CTOR = 0x6051d0, EDIT_CTOR = 0x614e50,
    BUTTON_CTOR = 0x62bf20, PAL_CLOSE = 0x5fe500, SCROLL_CLOSE = 0x605370, EDIT_CLOSE = 0x614f30, GW_CLOSE = 0x5d4e40,
    VTABLE = 0x66c3d8, VTABLE_BUF = 0x66c3d0, VT_BUTTON_CLOSE = 0x168,
};
enum { SHADES = 0xec, FIRST_SHADE = 10, BACK = 0xf8 };

static double dbl(uint32_t addr) { return *(double *)game_at(addr); }
static double game_pow(double x, double y) { return ((double (*)(double, double))(uintptr_t)game_va(CRT_POW))(x, y); }

typedef void(UI_THIS *method_fn)(void *);

static struct game_scroll *slider(struct game_numdlg *d) { return (struct game_scroll *)d->scroll; }
static int32_t *scroll_word(struct game_numdlg *d, uint32_t off) { return (int32_t *)(d->scroll + off); }
static struct game_button *button(uint8_t *b) { return (struct game_button *)b; }

// ---- Pure parts --------------------------------------------------------------------------------------------

static void shift(struct ui_rect *r, int dx, int dy) { r->left += dx, r->right += dx, r->top += dy, r->bottom += dy; }

// The bar (0xec by 0x20) is centred on the screen (halves rounded towards zero); each rectangle below it starts as the one above it
// moved down by its height and 3. The slider's is the bar's, moved, and then narrowed by 4 at the top and bottom; OK's is the
// slider's moved down, 0x14 high and half the slider's width (plus 3, halved, less 3) wide; CANCEL's is OK's moved right by its
// width and 3.
void numdlg_layout(struct numdlg_layout *l, int screen_w, int screen_h) {
    struct ui_rect *t = &l->bar;
    *t = (struct ui_rect){0, 0, 0xec, 0x20};
    int dy = (t->top - t->bottom + screen_h) / 2, dx = (screen_w - t->right + t->left) / 2;
    shift(t, dx, dy);
    l->spare = *t;
    shift(&l->spare, 0, l->spare.bottom - l->spare.top + 3);
    l->slider = *t;
    shift(&l->slider, 0, t->bottom - t->top + 3);
    l->slider.top += 4, l->slider.bottom -= 4;
    l->ok = l->slider;
    shift(&l->ok, 0, l->ok.bottom - l->ok.top + 3);
    int half = (l->ok.right - l->ok.left + 3) / 2;
    l->ok.bottom = l->ok.top + 0x14;
    l->ok.right = half + l->ok.left - 3;
    l->cancel = l->ok;
    shift(&l->cancel, l->cancel.right - l->cancel.left + 3, 0);
}

// The box the number is written in: as high as the bar, 3 above it.
struct ui_rect numdlg_value_box(const struct ui_rect *bar) {
    struct ui_rect r = *bar;
    int d = r.top - r.bottom - 3;
    r.bottom += d, r.top += d;
    return r;
}

// A shade through a gamma: x (0 to 1) to the power `inverse` (one over the gamma), below 0 taken as 0 and above 1 (or not a number
// at or below it) as 1, times 235.99, truncated.
int numdlg_shade(double x, double inverse, double (*power)(double, double), double zero, double one, double scale) {
    double v = power(x, inverse);
    if (v < zero) v = zero;
    else if (!(v <= one)) v = one;
    return (int)(v * scale);
}

// ---- The class ---------------------------------------------------------------------------------------------

// The number applied to the target palette in place: the red, green and blue of its entries 10 to 245, each through the gamma, and
// the palette reseeded and set. Nothing is done once the target is put away.
static void UI_THIS numdlg_gamma_palette(struct game_numdlg *d, double value) {
    if (!d->target) return;
    double inverse = dbl(ONE) / value;
    for (int i = 0; i < SHADES; i++) {
        uint8_t *e = d->target->rgb[FIRST_SHADE + i];
        double r = e[0] * dbl(STEP), g = e[1] * dbl(STEP), b = e[2] * dbl(STEP);
        double pr = game_pow(r, inverse);
        double pg = game_pow(g, inverse);
        double pb = game_pow(b, inverse);
        if (pr < dbl(ZERO)) pr = 0.0;
        else if (!(pr <= dbl(ONE))) pr = 1.0;
        if (pg < dbl(ZERO)) pg = 0.0;
        else if (!(pg <= dbl(ONE))) pg = 1.0;
        if (pb < dbl(ZERO)) pb = dbl(ZERO);
        else if (!(pb <= dbl(ONE))) pb = dbl(ONE);
        int sr = (int)(pr * dbl(SCALE)), sg = (int)(pg * dbl(SCALE)), sb = (int)(pb * dbl(SCALE));
        d->target->rgb[FIRST_SHADE + i][0] = (uint8_t)sr;
        d->target->rgb[FIRST_SHADE + i][1] = (uint8_t)sg;
        d->target->rgb[FIRST_SHADE + i][2] = (uint8_t)sb;
    }
    palette_reseed(d->target);
    palette_set(d->target);
}

// The number taken from the slider, the dialog's palette's entries 10 to 245 set to the grey ramp through it, the palette reseeded
// and set, and the window drawn again.
static void UI_THIS numdlg_build_ramp(struct game_numdlg *d) {
    d->value = *scroll_word(d, 0xa2c) * dbl(HUNDREDTH);
    for (int i = 0; i < SHADES; i++) {
        double inverse = dbl(ONE) / d->value;
        double x = i * dbl(STEP);
        uint8_t s = (uint8_t)numdlg_shade(x, inverse, game_pow, dbl(ZERO), dbl(ONE), dbl(SCALE));
        d->palette.rgb[FIRST_SHADE + i][0] = s;
        d->palette.rgb[FIRST_SHADE + i][1] = s;
        d->palette.rgb[FIRST_SHADE + i][2] = s;
    }
    palette_reseed(&d->palette);
    palette_set(&d->palette);
    UI_VCALL(void(UI_THIS *)(void *), d, VT_REDRAW_SELF);
}

// The slider's notices (its two forms) rebuild the ramp.
static void UI_THIS numdlg_apply(struct game_numdlg *d, int a, int b) {
    (void)a, (void)b;
    numdlg_build_ramp(d);
}

static void UI_THIS numdlg_apply_fwd(struct game_numdlg *d, int a, int b) {
    UI_VCALL(void(UI_THIS *)(void *, int, int), d, VT_APPLY, a, b);
}

// OK takes the slider's number, CANCEL the given one; any button ends the modal loop.
static void UI_THIS numdlg_on_button_clicked(struct game_numdlg *d, int id) {
    if (id == ID_OK) {
        d->value = *scroll_word(d, 0xa2c) * dbl(HUNDREDTH);
        UI_VCALL(void(UI_THIS *)(void *), d, VT_RELEASE_MODAL);
        return;
    }
    if (id == ID_CANCEL) d->value = d->given;
    UI_VCALL(void(UI_THIS *)(void *), d, VT_RELEASE_MODAL);
}

// The bar: a line in each shade's colour, left to right; then the box above it filled and the number written in it ("%f").
static void UI_THIS numdlg_on_redraw(struct game_numdlg *d) {
    struct ui_rect r = d->layout.bar;
    int x = r.left;
    for (int c = FIRST_SHADE; c < FIRST_SHADE + SHADES; c++, x++) buffer_line(&d->buf, x, r.top, x, r.bottom, c);
    struct ui_rect box = numdlg_value_box(&d->layout.bar);
    game_graphic_win_fill_rect(&d->win, &box.left, BACK);
    buffer_set_font(&d->buf, &d->font, NULL, NULL, NULL);
    buffer_set_text_color(&d->buf, 0, -1, 1, 1);
    char s[0x64];
    s[0] = 0;
    ((int (*)(char *, const char *, ...))(uintptr_t)game_va(CRT_SPRINTF))(s, game_at(FORMAT), d->value);
    buffer_write_cent_l_7(&d->buf, s, &box.left, (int)strlen(s));
    graphic_win_soft_update_2(&d->win);
}

// A PushButton set up as the dialog's: its label, id and rectangle, the dialog's font, the text colours, the fill and borders, and
// six of its frame pictures cleared; drawn after the font and again at the end.
static void setup_button(struct game_numdlg *d, uint8_t *b, const char *label, int id, const struct ui_rect *r) {
    game_base_button_init(b, label, id, r->left, r->top, r->right - r->left, r->bottom - r->top, d, 0);
    buffer_set_font(&button(b)->buf, &d->font, NULL, NULL, NULL);
    UI_VCALL(void(UI_THIS *)(void *), b, VT_REDRAW);
    button_set_text_color(button(b), 0, -1, 1, 1);
    struct game_push_button *p = (struct game_push_button *)b;
    p->base.fill = BACK, p->base.border_a = 7, p->base.border_b = 0, p->base.border_w = 2;
    p->tl = NULL, p->ptl = NULL, p->top = NULL, p->ptop = NULL, p->tr = NULL, p->ptr = NULL;
    UI_VCALL(void(UI_THIS *)(void *), b, VT_REDRAW);
}

// The dialog: laid out on the screen, the window made (the whole screen) and filled, the slider set up on the number times 100,
// the buttons made, then shown with the ramp, held modal until a button or key ends it, hidden, and the number applied to the
// palette. With the flag set only the given number is applied. Answers the number (as a float).
static float UI_THIS numdlg_run(struct game_numdlg *d, struct palette *target, float value, int flag) {
    d->target = target;
    d->given = value;
    if (flag) {
        numdlg_gamma_palette(d, value);
        return value;
    }
    int w = *(int32_t *)game_at(SCREEN_W), h = *(int32_t *)game_at(SCREEN_H);
    numdlg_layout(&d->layout, w, h);
    game_font_init(&d->font, game_at(FONT_FACE), 0xe, 1);
    graphic_win_init(&d->win, 0, 0, w, h, NULL, 0, 0, 0, 0);
    graphic_win_fill(&d->win, BACK);
    struct game_scroll *s = slider(d);
    game_scroll_init_rect(s, &d->layout.slider.left, d, 0, 0);
    scroll_set_border_color(s, 0);
    *scroll_word(d, 0xa64) = BACK;
    *scroll_word(d, 0xa48) = 7;
    scroll_set_button_color(s, 7);
    scroll_set_bevel_thickness(s, 2);
    scroll_set_bevel_upper(s, 7);
    scroll_set_bevel_lower(s, 0);
    *scroll_word(d, 0xa40) = 0xa;
    *scroll_word(d, 0xa74) = 0;
    scroll_set_sprite_left(s, 0, 0, 0);
    scroll_set_sprite_right(s, 0, 0, 0);
    scroll_set_range(s, 1, 0x190);
    scroll_set_pos(s, (int)(value * *(float *)game_at(HUNDRED_F)));
    UI_VCALL(void(UI_THIS *)(void *, int), s, VT_SHOW, 0);
    setup_button(d, d->ok, *(char **)game_at(LABEL_OK), ID_OK, &d->layout.ok);
    setup_button(d, d->cancel, *(char **)game_at(LABEL_CANCEL), ID_CANCEL, &d->layout.cancel);
    UI_VCALL(void(UI_THIS *)(void *, int), d, VT_SHOW, 1);
    game_do_all_draws();
    numdlg_build_ramp(d);
    UI_VCALL(void(UI_THIS *)(void *), d, VT_REDRAW);
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), d, VT_SET_MODAL, 0, 0, 0);
    UI_VCALL(void(UI_THIS *)(void *), d, VT_HIDE);
    game_do_all_draws();
    numdlg_gamma_palette(d, d->value);
    ((method_fn)(uintptr_t)game_va(CLOSE))(d);
    return (float)d->value;
}

// 0x5c8da0: the constructor: the GraphicWin, the Palette, the Font, the Scroll, the EditBox and the two buttons built in that order,
// the number's low word cleared and its high word set to 1.0's (so the number is 1.0), the vtables set and no target palette.
static struct game_numdlg *UI_THIS numdlg_ctor(struct game_numdlg *d) {
    ((method_fn)game_at(GW_CTOR))(&d->win);
    ((method_fn)game_at(PAL_CTOR))(&d->palette);
    ((method_fn)game_at(FONT_CTOR))(&d->font);
    ((method_fn)game_at(SCROLL_CTOR))(d->scroll);
    ((method_fn)game_at(EDIT_CTOR))(d->edit);
    ((method_fn)game_at(BUTTON_CTOR))(d->ok);
    ((method_fn)game_at(BUTTON_CTOR))(d->cancel);
    uint32_t *value = (uint32_t *)&d->value;
    value[0] = 0;
    *(uint32_t *)d = VTABLE;
    *(uint32_t *)&d->buf = VTABLE_BUF;
    value[1] = 0x3ff00000;
    d->target = NULL;
    return d;
}

// 0x5c9330: the class's close, at the dialog's end: no target palette, then the Palette, the Scroll and the EditBox closed, each
// button closed through its vtable (slot 0x168), and the GraphicWin closed.
static void UI_THIS numdlg_close(struct game_numdlg *d) {
    d->target = NULL;
    ((method_fn)game_at(PAL_CLOSE))(&d->palette);
    ((method_fn)game_at(SCROLL_CLOSE))(d->scroll);
    ((method_fn)game_at(EDIT_CLOSE))(d->edit);
    UI_VCALL(void(UI_THIS *)(void *), d->ok, VT_BUTTON_CLOSE);
    UI_VCALL(void(UI_THIS *)(void *), d->cancel, VT_BUTTON_CLOSE);
    ((method_fn)game_at(GW_CLOSE))(&d->win);
}

// 0x5c9410: the window's vtable slot that answers 1 whatever its two arguments.
static int UI_THIS numdlg_answer_1(struct game_numdlg *d, int a, int b) {
    (void)d, (void)a, (void)b;
    return 1;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

static const struct hook numdlg_hooks[] = {
    UI_HOOK(0x5c8e60, numdlg_run, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x56, 0x8b, 0xf1),          // ...; mov eax, [ebp+8]; push esi; mov esi, ecx
    UI_HOOK_CALL(0x5c9390, numdlg_apply, 0xe8, 0x8b, 0x01, 0x00, 0x00),                            // call build_ramp (then ret 8)
    UI_HOOK(0x5c93a0, numdlg_apply_fwd, 0x55, 0x8b, 0xec, 0x8b, 0x55, 0x0c, 0x8b, 0x01),          // ...; mov edx, [ebp+12]; mov eax, [ecx]
    UI_HOOK(0x5c93c0, numdlg_on_button_clicked, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x83, 0xf8, 0xfe),  // ...; mov eax, [ebp+8]; cmp eax, -2
    UI_HOOK(0x5c9420, numdlg_on_redraw, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x68),                       // ...; sub esp, 0x68
    UI_HOOK(0x5c9520, numdlg_build_ramp, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x8b, 0xd9),               // ...; push ecx; push ebx; mov ebx, ecx
    UI_HOOK(0x5c95e0, numdlg_gamma_palette, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x2c),                   // ...; sub esp, 0x2c
    UI_HOOK(0x5c8da0, numdlg_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xbe, 0x2a, 0x66, 0x00),   // ...; push -1; push 0x662abe
    UI_HOOK(0x5c9330, numdlg_close, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x68, 0x0a, 0x00, 0x00),       // push esi; mov esi, ecx; lea ecx, [esi+0xa68]
    UI_HOOK(0x5c9410, numdlg_answer_1, 0xb8, 0x01, 0x00, 0x00, 0x00, 0xc2, 0x08, 0x00),           // mov eax, 1; ret 8
};

struct hook_module numdlg_module = {"numdlg", numdlg_hooks, UI_HOOK_COUNT(numdlg_hooks), NULL, NULL, -1};
