// The comm window, the game's DiploPop: what shows while another faction talks to the player. It is one global object (0x733990)
// built by a static initializer and destroyed by an atexit handler, a GraphicWin with a sub interface at 0xa14 (iface mode 4) that
// takes the main interface's clicks while the talks last. Almost everything it shows is drawn into the interface's own Buffer
// (0x7aec64), over the panels below the map: a title bar and the faction's emblem, the leader's portrait (a flic, faction.flc, put
// on the screen by a timer every two seconds) with the faction's integrity and mood towards the player, the two factions side by
// side (portrait, name, the treaty, intelligence, energy and rank), a headquarters panel that button 2 toggles, and three
// FlatButtons, children of the interface: Datalinks, Profile (the intelligence report) and HQ info. A second flic (the Bioscan
// figure in the left panel, a file chosen by the leader's sex, or the alien race, and the friction) runs on a timer of its own. The
// window's own GraphicWin is the black talk screen over the map.
//
// Outside the class: diplomacy (Chiron's faction.c, and the game's 0x53e239) opens it with start(faction) and diplomacy_ends
// (0x53e470) takes it down with stop; diplomacy_caption (0x5399a0) draws the pair panel again (draw_pair) and puts it on the screen
// itself; diplomacy.c reads the Win's flag word (0x9c, bit 0: the window is up); desktop_init (0x58eec1) calls init; button 0 sets
// the talks flag 0x737cd0 around the Datalinks it opens.
//
// Rebuilt as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=diplopop gives the functions back. The object keeps the
// original's layout, the toolkit is called directly, and slide_show/slide_hide, set_iface_mode/release_iface_mode, the flic
// player, report_intel and datalink_exec are called through the game's pointers.
//
// A function is hooked once a planted wrong value in it changed a snap of diplopop.scene or diplopop_buttons.scene: the static
// initializer (the interface part's vtable left at the base's: the game broke), the constructor (the window's final vtable not set:
// the panels not drawn), start (the emblem's pointer: state and pixels), stop (the faction not cleared: state), init (the info box
// wider), on_redraw (the pair panel's frame), draw_title (the label), draw_info (skipped), draw_pair (a name not upper-cased),
// draw_list (the headquarters' name), on_status (the map button's state on showing; the window not hidden on closing), the
// interface's button call (the talks flag around the Datalinks; the map button's state), its group call (the group's id for the
// world button), the ten interface stubs (one function: a word of the object counted up), and the two timers' callbacks (each
// also putting the pair panel's rectangle on the screen after the panel was drawn into the interface's Buffer by hand).
// Written but NOT hooked:
// - show and hide (Win slots 4 and 8): a plant that made them do nothing changed no snap (init's hide runs while the window is
//   hidden, and the window is shown and hidden with the Win functions, not these);
// - on_button_clicked (Win slot 0xb0): the interface's buttons are its children and send their clicks to it, and a call made by
//   hand found no window with the modal focus to hand the id to, so a plant changed nothing;
// - set_modal and release_modal (slots 0xe4 and 0xe8): the window is never made modal, and plants changed nothing;
// - reset (0x43f0f0, hooked in uirec.c), leader_frame (0x43f190) and anim_frame (0x43f1c0): nothing in the game calls them (no
//   call and no address of them anywhere in the image), so no plant can show; uirec.c's sweep checks them;
// - the atexit handler (0x43efe0, hooked in uirec.c). The destructor, the scalar destructor and the Buffer's deleting destructor run as the
//   game exits, after a scene's last snap; they are hooked in uilife.c, which checks them on twins.
// What the scenes cannot reach: the 800-wide screen's branches (the fonts, the window's height, the portraits drawn in one
// colour, the talking flic's place), the expansion's alien factions' talking flic, and a flic that fails to load.
//
// Odd things the original does that are kept: the headquarters panel shows the first base of the faction with Headquarters (facility
// 1) built, whatever the base's owner sees; the talking flic's timer is started even when it was never set up (start for the same
// faction again), and its delay is a word of the flic (0xa24) when that is above 5; the pair panel sets a word of the window's own
// Buffer (0x10) to 0xf each time it draws; the rect at 0x2104 is set and never read, and 0x2154 is set to 1 and never read; start
// for another faction while the window is up takes the new faction but draws nothing again (the interface's mode is the window's
// already, so on_status is not called), and loads the new faction's flics.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the constructor builds the three
// FlatButtons in a loop where the original uses the C runtime's array iterator (the destructor likewise, last first).
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "diplopop.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/base.h"
#include "../engine/buffer.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/dialog.h"
#include "../engine/faction.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts ------------------------------------------------------------------------------------------

static struct ui_rect rect4(int l, int t, int r, int b) { return (struct ui_rect){l, t, r, b}; }

int diplopop_mid(int left, int right) { return (right - left + 3) / 2 + left - 3; }

void diplopop_layout(struct diplopop_layout *l, const int32_t panel[20], const int32_t a[4], const int32_t b[4], int flic_w) {
    const int32_t *A = panel, *B = panel + 4, *D = panel + 12, *E = panel + 16;
    l->b2 = rect4(B[2] - b[2] + B[0], a[1], a[0] - 3, a[3]);
    l->list = rect4(B[0] + 4, B[1] + 4, B[2] - 4, l->b2.top - 6);
    l->buttons = rect4(D[0] + 4, D[1] + 4, D[2] - 4, D[3] - 4);
    int pl = E[0] + 7, pt = E[1] + 7, pr = E[2] - 7, pb = E[3] - 7;
    int mid = diplopop_mid(pl, pr);
    l->b0 = rect4(pl, pb - 0x14, mid, pb);
    int d = mid - pl + 3;
    l->b1 = rect4(pl + d, pb - 0x14, mid + d, pb);
    l->pair = rect4(pl, pt, pr, pb - 0x17);
    l->info = rect4(A[2] - 4 - flic_w - 2, A[1] + 4, A[2] - 4, A[3] - 4);
    l->title = rect4(A[0] + 4, A[1] + 4, l->info.left - 3, A[1] + 4 + 0x14);
    l->logo = rect4(A[0] + 4, A[1] + 4 + 0x16, l->info.left - 3, A[3] - 4);
}

int diplopop_friction_level(int friction) {
    int v = friction * 3 / 20;
    return v < 0 ? 0 : v > 2 ? 2 : v;
}

int diplopop_code(int code) { return code > 0x3e8 ? code - 0x3e8 : code; }

void diplopop_leader_at(const struct ui_rect *info, int *x, int *y) {
    *x = info->left + 1;
    *y = (info->bottom - info->top) / 4 + info->top + 1;
}

// ---- The object -------------------------------------------------------------------------------------------

enum { FLIC_SIZE = 0xae4, FLIC_BUFFER = 4, FLIC_RECT = 0x58c, FLIC_WIDTH = 0x59c, FLIC_NEXT = 0x5ac, FLIC_PALETTE = 0x5bc,
       FLIC_SPEED = 0xa24 };

struct game_diplopop {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    void **iface_vtable;     // 0xa14: the part the interface calls (vtable 0x66b424)
    int32_t iface_mode;      // 0xa18: 4
    struct font font[3];     // 0xa1c: 0 unused here, 1 the lines' (0xa44), 2 the titles' (0xa6c)
    int32_t faction;         // 0xa94: the faction talking, or -1
    struct game_time timer_anim;    // 0xa98: runs the talking flic
    struct game_time timer_leader;  // 0xac0: puts the leader's flic on the screen every two seconds
    uint8_t flic_leader[FLIC_SIZE] __attribute__((aligned(4)));  // 0xae8: the leader (faction.flc)
    uint8_t flic_anim[FLIC_SIZE] __attribute__((aligned(4)));    // 0x15cc: the talking animation
    int32_t anim_frames;            // 0x20b0: frames of the talking flic shown since start
    struct game_sprite *pic_c;      // 0x20b4: the faction's third sprite (the colour under the leader's flic is read below it)
    struct game_sprite *pic_back;   // 0x20b8: the emblem (0x7d161c)
    struct game_sprite *pic_a;      // 0x20bc: the faction's portrait sprite
    struct game_sprite *pic_b;      // 0x20c0: the faction's second sprite (under the headquarters' name)
    struct diplopop_layout r;       // 0x20c4
    int32_t unused_2154;            // 0x2154: set to 1, never read
    struct game_flat_button button[3];  // 0x2158
};
GAME_AT(struct game_diplopop, iface_vtable, 0xa14);
GAME_AT(struct game_diplopop, font, 0xa1c);
GAME_AT(struct game_diplopop, faction, 0xa94);
GAME_AT(struct game_diplopop, timer_anim, 0xa98);
GAME_AT(struct game_diplopop, timer_leader, 0xac0);
GAME_AT(struct game_diplopop, flic_leader, 0xae8);
GAME_AT(struct game_diplopop, flic_anim, 0x15cc);
GAME_AT(struct game_diplopop, anim_frames, 0x20b0);
GAME_AT(struct game_diplopop, pic_c, 0x20b4);
GAME_AT(struct game_diplopop, pic_b, 0x20c0);
GAME_AT(struct game_diplopop, r, 0x20c4);
GAME_AT(struct game_diplopop, unused_2154, 0x2154);
GAME_AT(struct game_diplopop, button, 0x2158);
_Static_assert(sizeof(struct game_diplopop) == DIPLOPOP_SIZE, "layout of the game's DiploPop");

enum { VTABLE_WIN = 0x66b478, VTABLE_BUF = 0x66b470, VTABLE_IFACE = 0x66b424, VTABLE_IFACE_BASE = 0x66a6e4, IFACE_PART = 0xa14 };
enum { VT_SHOW = 0x4, VT_HIDE = 0x8, VT_ON_REDRAW = 0x30, VT_FORWARD = 0xb0, VT_REDRAW = 0xf8, IVT_BUTTON = 0x34 };

enum {
    IFACE_WIN = 0x7ae820,       // the interface's window; its Buffer at 0x444
    IFACE_BUF = 0x7aec64,
    IFACE_SLOT = 0x7ae800,      // the interface's pointer to the part that takes mode 4
    IFACE_TOP = 0x7af59c,
    PANELS = 0x7af5a0,          // the interface's five panel rectangles
    RECT_A = 0x7af2ac, RECT_B = 0x7af2bc,
    WIN_C = 0x7b39e8, WIN_D = 0x7b4534,  // two windows over the map the window shows and hides with itself
    GROUP = 0x7cd12c,           // the main panel's button group
    WORLD_WIN = 0x8e9f60,
    MAP_WIN_1 = 0x7d3c40,       // the spare map window (map_wins[1])
    DATALINKS = 0x703ea0,
    TALKS = 0x737cd0,           // set around the Datalinks and the report a button opens
    CONSOLE = 0x9156b0,
    EMBLEM = 0x7d161c,
    FACTION_SPRITES = 0x78ee74,  // the first faction's portrait sprite; 0x65c bytes a faction
    COLORS = 0x68fa30,
    INTEGRITY_NAMES = 0x946a30, MOOD_NAMES = 0x94c9e4, RANK_NAMES = 0x94c558,
};
enum { FRAME_TEXT = 0x78d528, FRAME_TITLE = 0x78d618, FRAME_AREA = 0x78d5a0, FRAME_OUTER = 0x78d870, FRAME_BACK = 0x78d690,
       FRAME_BTN_A = 0x78d960, FRAME_BTN_B = 0x78d988, FRAME_BTN_C = 0x78d9b0 };
enum { COLOR_TEXT = 0xa0, COLOR_BUTTON = 0x41 };
enum { S_COLON = 0x682e94, S_TALK = 0x68393c, S_TALK_ALIEN = 0x683944, S_TALK_FEMALE = 0x683948, S_TALK_MALE = 0x68394c,
       S_TALK_EXT = 0x683950, S_LEADER_EXT = 0x683958, S_LEADER_DEFAULT = 0x683960, S_SIZER = 0x68396c };
enum {
    L_TITLE = 0x3a3, L_INTEGRITY = 0x3a4, L_MOOD = 0x3a5, L_TREATY = 0x3a6, L_INTEL = 0x3a7, L_NO_INTEL = 0x3a8, L_NO_HQ = 0x3a9,
    L_BUTTON_0 = 0x3aa, L_BUTTON_2 = 0x3ab, L_BUTTON_1 = 0x1dd, L_PACT = 0x285, L_TREATY_ON = 0x284, L_TRUCE = 0x283,
    L_VENDETTA = 0x287, L_NONE = 0x19, L_SPYING = 0x185, L_ENERGY = 0x24, L_RANK = 0xdf,
};

static struct game_diplopop *obj(void) { return game_diplo_pop; }
static char *text(uint32_t addr) { return game_at(addr); }
static struct game_win *iface_win(void) { return game_at(IFACE_WIN); }
static struct game_buffer *ibuf(void) { return game_at(IFACE_BUF); }
static const struct game_box_frame *frame_at(uint32_t addr) { return game_at(addr); }
static void *iface_of(struct game_diplopop *dp) { return &dp->iface_vtable; }
static struct game_diplopop *from_iface(void *iface) { return (struct game_diplopop *)((uint8_t *)iface - IFACE_PART); }
static struct game_sprite *faction_sprite(int f, int k) { return game_at(FACTION_SPRITES + 0x65c * (uint32_t)f + 0x2c * (uint32_t)k); }

static void show(void *w, int arg) { UI_VCALL(void(UI_THIS *)(void *, int), w, VT_SHOW, arg); }
static void hide(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_HIDE); }
static void redraw(void *w) { UI_VCALL(void(UI_THIS *)(void *), w, VT_REDRAW); }

// A window that is a virtual base of its object (the console, a map window): the vbtable says how far in its Win part is.
static struct game_win *win_part(uint8_t *o) { return (struct game_win *)(o + ((int32_t *)*(void **)o)[1]); }
static struct game_win *map_win_1(void) { return win_part(*(uint8_t **)game_at(MAP_WIN_1)); }

static void cat(const char *s) { strcat(game_str_buffer, s); }
static void clear(void) { game_str_buffer[0] = 0; }
static void upper(void) { (*game_char_upper)(game_str_buffer); }
static char *str(void) { return game_str_buffer; }
static int line_height(const struct font *f) { return f->first < 0 ? f->ascent : f->height + f->first; }
static char *string(const char *s) { return game_strings_get(game_strings, (char *)s); }
static char *table_string(uint32_t table, int i) { return string(((char **)game_at(table))[i]); }

static void flic_frame(uint8_t *f) { game_flic_frame(f, *(int32_t *)(f + FLIC_NEXT), *(int32_t *)(f + FLIC_NEXT + 4)); }
static void flic_show(uint8_t *f) { graphic_win_soft_update_3(iface_win(), (const int32_t *)(f + FLIC_RECT)); }
static void flic_destroy(uint8_t *f) {
    game_flic_dtor(f);
    game_palette_dtor(f + FLIC_PALETTE);
    game_buffer_dtor(f + FLIC_BUFFER);
}

// ---- Life cycle ----------------------------------------------------------------------------------------------

static void *UI_THIS diplopop_ctor(struct game_diplopop *dp) {
    graphic_win_ctor(&dp->win);
    dp->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE_BASE);
    for (int i = 0; i < 3; i++) font_ctor(&dp->font[i]);
    time_ctor(&dp->timer_anim);
    time_ctor(&dp->timer_leader);
    game_flic_ctor(dp->flic_leader);
    game_flic_ctor(dp->flic_anim);
    for (int i = 0; i < 3; i++) flat_button_ctor(&dp->button[i]);
    dp->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    dp->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    dp->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE);
    dp->faction = -1;
    dp->unused_2154 = 1;
    return dp;
}

// What the destructor, init and reset begin with: the timers stopped, the window hidden and closed, the markers put back.
static void close_parts(struct game_diplopop *dp) {
    time_stop(&dp->timer_anim);
    time_stop(&dp->timer_leader);
    hide(dp);
    graphic_win_close(&dp->win);
    dp->faction = -1;
    dp->anim_frames = 0;
    dp->unused_2154 = 1;
}

void UI_THIS diplopop_dtor(struct game_diplopop *dp) {
    dp->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    dp->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    dp->iface_vtable = (void **)(uintptr_t)game_va(VTABLE_IFACE);
    close_parts(dp);
    for (int i = 2; i >= 0; i--) flat_button_dtor(&dp->button[i]);
    flic_destroy(dp->flic_anim);
    flic_destroy(dp->flic_leader);
    time_dtor(&dp->timer_leader);
    time_dtor(&dp->timer_anim);
    for (int i = 2; i >= 0; i--) font_dtor(&dp->font[i]);
    graphic_win_dtor(&dp->win);
}

void *UI_THIS diplopop_scalar_dtor(struct game_diplopop *dp, int flags) {
    diplopop_dtor(dp);
    if (flags & 1) game_free(dp);
    return dp;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
void *UI_THIS diplopop_operator_delete(struct game_buffer *buf, int flags) {
    return diplopop_scalar_dtor((struct game_diplopop *)((uint8_t *)buf - offsetof(struct game_diplopop, buf)), flags);
}

static __attribute__((unused)) void UI_CDECL diplopop_atexit(void) { diplopop_dtor(obj()); }

static void UI_CDECL diplopop_static_init(void) {
    diplopop_ctor(obj());
    game_crt_atexit((void (*)(void))game_at(0x43efe0));
}

// Nothing calls it: the window put back as init leaves it before it lays itself out.
static __attribute__((unused)) void UI_THIS diplopop_reset(struct game_diplopop *dp) { close_parts(dp); }

// ---- Showing --------------------------------------------------------------------------------------------------

// Win's show (slot 4): only for a faction, and only when hidden.
// (By the game's address, as the original calls it, so that uirec.c's recorder sees the call.)
static int visible(struct game_diplopop *dp) { return ((int(UI_THIS *)(void *))game_at(0x5f7e90))(&dp->win); }
static void UI_THIS diplopop_show(struct game_diplopop *dp, int arg) {
    (void)arg;
    if (!visible(dp) && dp->faction != -1) game_win_show(dp, 0);
}

static void UI_THIS diplopop_hide(struct game_diplopop *dp) {
    if (visible(dp)) game_win_hide(dp);
}

// Win's button click (slot 0xb0): handed on to the window that has the modal focus.
static void UI_THIS diplopop_on_button_clicked(struct game_diplopop *dp, int id) {
    (void)dp;
    struct game_win *w = *game_win_modal_focus;
    if (w) UI_VCALL(void(UI_THIS *)(void *, int), w, VT_FORWARD, id);
}

static void UI_THIS diplopop_set_modal(struct game_diplopop *dp, int flags, int aux, int unused) {
    (void)unused;
    game_win_set_modal(dp, flags | 1, aux, iface_win());
}

static __attribute__((unused)) void UI_THIS diplopop_release_modal(struct game_diplopop *dp) { win_release_modal(&dp->win); }

// ---- The flics ----------------------------------------------------------------------------------------------

// The timers' callbacks (cdecl: the timer's two words, the second the window): a frame of the flic, put on the screen.
static void UI_CDECL diplopop_anim_timer(void *arg, struct game_diplopop *dp) {
    (void)arg;
    if (!dp) return;
    dp->anim_frames++;
    flic_frame(dp->flic_anim);
    flic_show(dp->flic_anim);
}

static void UI_CDECL diplopop_leader_timer(void *arg, struct game_diplopop *dp) {
    (void)arg;
    if (!dp) return;
    flic_frame(dp->flic_leader);
    flic_show(dp->flic_leader);
}

// The same, with the window as `this`; nothing calls them.
// A Flic's frame drawn at its place (0x62a070 with its words 0x5ac and 0x5b0) and its rectangle (0x1074 or 0x1b58
// into the window) updated on the main interface's window (0x5d5930), by the game's addresses as the original calls
// them.
static void flic_step(struct game_diplopop *dp, uint32_t flic, uint32_t rect) {
    uint8_t *f = (uint8_t *)dp + flic;
    ((void(UI_THIS *)(void *, int, int))game_at(0x62a070))(f, *(int32_t *)(f + 0x5ac), *(int32_t *)(f + 0x5b0));
    ((void(UI_THIS *)(void *, void *))game_at(0x5d5930))(game_at(0x7ae820), (uint8_t *)dp + rect);
}
static void UI_THIS diplopop_leader_frame(struct game_diplopop *dp) { flic_step(dp, 0xae8, 0x1074); }
static void UI_THIS diplopop_anim_frame(struct game_diplopop *dp) {
    dp->anim_frames++;
    flic_step(dp, 0x15cc, 0x1b58);
}

// ---- Drawing --------------------------------------------------------------------------------------------------

static void inset(struct ui_rect *r, int d) { r->left += d, r->top += d, r->right -= d, r->bottom -= d; }

// The title bar (the label, upper case, centred) and the emblem's box with the emblem at its right.
static void UI_THIS diplopop_draw_title(struct game_diplopop *dp) {
    struct game_buffer *b = ibuf();
    struct ui_rect r = dp->r.title;
    buffer_box_sprite(b, (const int32_t *)&r, frame_at(FRAME_TITLE));
    inset(&r, 3);
    buffer_set_font(b, &dp->font[2], NULL, NULL, NULL);
    buffer_set_text_color(b, COLOR_TEXT, -1, 1, 1);
    clear();
    cat(game_label(L_TITLE));
    upper();
    buffer_write_cent_l_7(b, str(), (const int32_t *)&r, (int)strlen(str()));
    r = dp->r.logo;
    buffer_box_sprite(b, (const int32_t *)&r, frame_at(FRAME_TEXT));
    struct game_sprite *s = dp->pic_back;
    int y = (dp->r.logo.bottom - s->full_h - dp->r.logo.top) / 2 + dp->r.logo.top;
    sprite_draw_2(s, b, s->key, dp->r.logo.right - 2 * s->full_w, y, 1, 1);
}

// The info box: a line in the colour found under the portrait sprite's height, the leader's name, the faction's integrity and its
// mood towards the player.
static void UI_THIS diplopop_draw_info(struct game_diplopop *dp) {
    struct game_buffer *b = ibuf();
    struct ui_rect r = dp->r.info;
    buffer_box_sprite(b, (const int32_t *)&r, frame_at(FRAME_TEXT));
    r = rect4(r.left + 1, r.top + 1, r.right - 1, r.bottom - 1);
    r.top += dp->pic_c->full_h;
    int color = buffer_get_pixel(b, r.left - 1, r.top);
    buffer_hline(b, r.left, r.right, r.top, color);
    buffer_set_font(b, &dp->font[2], NULL, NULL, NULL);
    buffer_set_text_color(b, COLOR_TEXT, -1, 1, 1);
    inset(&r, 4);
    int f = dp->faction;
    clear();
    cat(game_faction_defs[f].leader_name);
    upper();
    buffer_write_l_3(b, str(), r.left, r.top, (int)strlen(str()));
    int y = r.top + line_height(&dp->font[2]);
    buffer_set_font(b, &dp->font[1], NULL, NULL, NULL);
    clear();
    cat(game_label(L_INTEGRITY));
    cat(text(S_COLON));
    int blemishes = game_factions[f].integrity_blemishes;
    blemishes = blemishes < 0 ? 0 : blemishes > 7 ? 7 : blemishes;
    game_say_special(str(), table_string(INTEGRITY_NAMES, blemishes), f);
    buffer_write_l_3(b, str(), r.left, y, (int)strlen(str()));
    y += line_height(&dp->font[1]);
    clear();
    cat(game_label(L_MOOD));
    cat(text(S_COLON));
    f = dp->faction;
    int mood = get_mood(game_factions[f].diplo_friction[*game_current_faction]);
    game_say_special(str(), table_string(MOOD_NAMES, mood), f);
    buffer_write_l_3(b, str(), r.left, y, (int)strlen(str()));
}

// The treaty between the player and `f`, as the pair panel names it.
static int treaty_label(int f) {
    uint32_t s = game_factions[*game_current_faction].diplo_status[f];
    if (s & 1) return L_PACT;
    if (s & 2) return L_TREATY_ON;
    if (s & 4) return L_TRUCE;
    if (s & 0x10) return L_VENDETTA;
    return L_NONE;
}

// The pair panel: two halves, the faction talking and the player, each with its portrait, its name, and lines under them.
static void UI_THIS diplopop_draw_pair(struct game_diplopop *dp) {
    struct game_buffer *b = ibuf();
    int left = dp->r.pair.left, top = dp->r.pair.top, bottom = dp->r.pair.bottom;
    *(int32_t *)((uint8_t *)&dp->buf + 0x10) = 0xf;
    int right = diplopop_mid(left, dp->r.pair.right);
    for (int i = 0; i < 2; i++) {
        struct ui_rect r = rect4(left, top, right, bottom);
        buffer_box_sprite(b, (const int32_t *)&r, frame_at(FRAME_TEXT));
        inset(&r, 3);
        int f = i == 0 ? dp->faction : *game_current_faction;
        struct game_sprite *s = faction_sprite(f, 0);
        if (*game_win_screen_w == 800) {
            int y = (r.bottom - s->full_h - r.top) / 2 + r.top;
            int x = (r.right - s->full_w - r.left) / 2 + r.left;
            sprite_draw_mono(s, b, s->key, x, y, COLOR_BUTTON, 1, 1);
        } else {
            sprite_draw_2(s, b, s->key, r.left, r.top + line_height(&dp->font[2]) + 3, 1, 1);
        }
        buffer_set_text_color(b, *(int32_t *)game_at(COLORS + 4 * (uint32_t)f), -1, 1, 1);
        buffer_set_font(b, &dp->font[2], NULL, NULL, NULL);
        clear();
        cat(game_faction_defs[f].formal_name);
        upper();
        struct ui_rect name = rect4(r.left, r.top + 2, r.right, r.top + line_height(&dp->font[2]));
        int y = buffer_wrap_cent_6(b, str(), (const int32_t *)&name);
        if (*game_win_screen_w != 800) r.left += s->full_w + 2;
        buffer_set_text_color(b, COLOR_TEXT, -1, 1, 1);
        inset(&r, 3);
        int x = r.left;
        buffer_set_font(b, &dp->font[1], NULL, NULL, NULL);
        y += 3;
        if (i == 0) {
            clear();
            cat(game_label(L_TREATY));
            cat(text(S_COLON));
            cat(game_label(treaty_label(f)));
            upper();
            y = buffer_wrap_3(b, str(), x, y, r.right - x);
        }
        clear();
        cat(game_label(L_INTEL));
        cat(text(S_COLON));
        cat(game_label(game_spying(f) ? L_SPYING : L_NO_INTEL));
        y = buffer_wrap_3(b, str(), x, y, r.right - x);
        if (f == *game_current_faction || game_spying(f)) {
            clear();
            cat(game_label(L_ENERGY));
            cat(text(S_COLON));
            char num[16];
            sprintf(num, "%d", game_factions[f].energy_credits - game_factions[f].hurry_cost_total);
            cat(num);
            buffer_write_l_3(b, str(), x, y, (int)strlen(str()));
            y += line_height(&dp->font[1]);
        }
        clear();
        cat(game_label(L_RANK));
        cat(text(S_COLON));
        x = buffer_write_l_3(b, str(), x, y, (int)strlen(str()));
        clear();
        int rank = 7 - game_factions[f].ranking;
        rank = rank < 0 ? 0 : rank > 6 ? 6 : rank;
        game_say_special(str(), table_string(RANK_NAMES, 2 * rank), f);
        upper();
        buffer_write_l_3(b, str(), x, y, (int)strlen(str()));
        int step = right - left + 3;
        left += step;
        right += step;
    }
}

// The headquarters panel: with button 2 up, only the interface's background there; down, the name of the first base of the faction
// that has Headquarters (or the label for none) and the faction's second sprite under it.
static void UI_THIS diplopop_draw_list(struct game_diplopop *dp) {
    struct game_buffer *b = ibuf();
    struct ui_rect r = dp->r.list;
    if (dp->button[2].base.state == 0) {
        buffer_set_clip(b, (const int32_t *)&r);
        game_main_interface_restore_back(iface_win(), 0);
        buffer_set_clip(b, (const int32_t *)game_at(IFACE_BUF + 0x30));
        graphic_win_soft_update_3(iface_win(), (const int32_t *)&dp->r.list);
        return;
    }
    r.bottom -= 4;
    buffer_box_sprite(b, (const int32_t *)&r, frame_at(FRAME_TEXT));
    r = rect4(r.left + 1, r.top + 1, r.right - 1, r.bottom - 1);
    struct ui_rect name = rect4(r.left, r.top, r.right, r.top + 0x14);
    clear();
    int i = 0;
    for (; i < *game_base_count; i++) {
        if (game_bases[i].faction != dp->faction) continue;
        int offset;
        uint32_t mask;
        bitmask(1, &offset, &mask);
        if (game_bases[i].facilities_built[offset] & (uint8_t)mask) break;
    }
    cat(i == *game_base_count ? game_label(L_NO_HQ) : game_bases[i].name);
    upper();
    buffer_set_font(b, &dp->font[2], NULL, NULL, NULL);
    buffer_set_text_color(b, COLOR_TEXT, -1, 1, 1);
    buffer_write_cent_l_7(b, str(), (const int32_t *)&name, (int)strlen(str()));
    struct game_sprite *s = dp->pic_b;
    int x = (r.right - s->full_w - r.left) / 2 + r.left;
    sprite_draw_2(s, b, s->key, x, name.bottom + 1, 1, 1);
    graphic_win_soft_update_3(iface_win(), (const int32_t *)&dp->r.list);
}

// Win's redraw function (slot 0x30): the interface's background, the frames round the panels the window uses, and the four parts.
static void UI_THIS diplopop_on_redraw(struct game_diplopop *dp) {
    struct game_buffer *b = ibuf();
    game_main_interface_restore_back(iface_win(), 1);
    const int32_t *E = (const int32_t *)game_at(PANELS) + 16;
    int32_t r[4] = {E[0] + 4, E[1] + 4, E[2] - 4, E[3] - 4};
    buffer_box_sprite(b, r, frame_at(FRAME_AREA));
    game_union_rect(r, game_at(RECT_A), game_at(RECT_B));
    game_union_rect(r, r, (const int *)&dp->r.b2);
    r[0] -= 3, r[1] -= 3, r[2] += 3, r[3] += 3;
    buffer_box_sprite(b, r, frame_at(FRAME_OUTER));
    diplopop_draw_title(dp);
    diplopop_draw_info(dp);
    diplopop_draw_pair(dp);
    diplopop_draw_list(dp);
}

// ---- Opening and closing -------------------------------------------------------------------------------------

// Opens the window for a faction: the interface's mode 4, the two flics loaded (for a new faction) and their timers started, and the
// leader's first frame put on the screen. A flic that cannot be loaded ends it there.
static void UI_THIS diplopop_start(struct game_diplopop *dp, int faction) {
    pop_set_def_external_window((int)(intptr_t)dp, 0, 0, dp->buf.width, -dp->buf.neg_height);
    int wide = *game_win_screen_w != 800;
    diplomacy_check(*game_current_faction, faction, 0);
    if (faction == dp->faction) {
        game_set_iface_mode(iface_of(dp));
    } else {
        dp->faction = faction;
        dp->pic_back = game_at(EMBLEM);
        dp->pic_c = faction_sprite(faction, 2);
        dp->pic_a = faction_sprite(faction, 0);
        dp->pic_b = faction_sprite(faction, 1);
        game_set_iface_mode(iface_of(dp));
        clear();
        cat(text(S_TALK));
        if (*game_expansion && (game_faction_defs[faction].rule_flags & 0x80)) cat(text(S_TALK_ALIEN));
        else cat(text(game_faction_defs[faction].leader_female ? S_TALK_FEMALE : S_TALK_MALE));
        char num[16];
        sprintf(num, "%d", diplopop_friction_level(*game_diplo_friction));
        cat(num);
        cat(text(S_TALK_EXT));
        if (game_flic_load(dp->flic_anim, ibuf(), str(), wide ? 0x1a : 0x16, wide ? 0x5a : 0x50, 1)) return;
        dp->flic_anim[0] = 9;
        int x, y;
        diplopop_leader_at(&dp->r.info, &x, &y);
        clear();
        cat(game_faction_defs[faction].filename);
        cat(text(S_LEADER_EXT));
        if (game_flic_load(dp->flic_leader, ibuf(), str(), x, y, 0) &&
            game_flic_load(dp->flic_leader, ibuf(), text(S_LEADER_DEFAULT), x, y, 0))
            return;
        time_init_2(&dp->timer_leader, game_at(0x43f250), NULL, (int)(intptr_t)dp, 2000, 5);
        uint32_t speed = *(uint32_t *)(dp->flic_anim + FLIC_SPEED);
        if (speed > 5) time_init_2(&dp->timer_anim, game_at(0x43f200), NULL, (int)(intptr_t)dp, speed, 5);
    }
    dp->anim_frames = 0;
    time_start_3(&dp->timer_anim);
    time_start_3(&dp->timer_leader);
    flic_frame(dp->flic_leader);
    flic_show(dp->flic_leader);
}

// Takes the window down (diplomacy_ends): the interface's mode let go (on_status hides it all), the flics closed.
static void UI_THIS diplopop_stop(struct game_diplopop *dp) {
    game_release_iface_mode(iface_of(dp));
    game_flic_dtor(dp->flic_anim);
    game_flic_dtor(dp->flic_leader);
    dp->faction = -1;
}

// Lays the window out (desktop_init): the boxes from the interface's panels, the fonts, the window itself (0x2bc wide, at the foot of
// the map), its Buffer's frame, and the three buttons.
static void UI_THIS diplopop_init(struct game_diplopop *dp) {
    uint8_t sizer[0xb00] __attribute__((aligned(4)));
    game_flic_ctor(sizer);
    close_parts(dp);
    game_flic_load(sizer, &dp->buf, text(S_SIZER), 0, 0, 0);
    int flic_w = *(int32_t *)(sizer + FLIC_WIDTH);
    if (flic_w < 0x28) flic_w = 0x28;
    game_flic_dtor(sizer);
    diplopop_layout(&dp->r, game_at(PANELS), game_at(RECT_A), game_at(RECT_B), flic_w);
    dp->iface_mode = 4;
    *(void **)game_at(IFACE_SLOT) = iface_of(dp);
    int w800 = *game_win_screen_w == 800;
    font_init(&dp->font[0], *game_font_face, 0xa, 0);
    font_init(&dp->font[1], *game_font_face, w800 ? 0xa : 0xc, 0);
    font_init(&dp->font[2], *game_font_face, w800 ? 0xc : 0xe, 1);
    struct game_win *parent = win_part(game_at(CONSOLE));
    int h = w800 ? 0x258 - *(int32_t *)game_at(IFACE_TOP) : 0x1c2;
    graphic_win_init(&dp->win, 0, 0, 0x2bc, h, NULL, 0x5000000, parent, NULL, NULL);
    dp->win.title_h = 0x1a;
    int y = *game_win_screen_h - *(int32_t *)game_at(IFACE_TOP) + dp->buf.neg_height;
    win_move(&dp->win, (*game_win_screen_w - dp->buf.width + 0x20) / 2, y);
    buffer_sync_to_palette(&dp->buf, *game_palette_now);
    graphic_win_fill(&dp->win, 9);
    const struct ui_rect *full = (const struct ui_rect *)&dp->buf.full;
    struct ui_rect back = rect4(full->left + 0x17, full->top, full->right - 0x37, full->bottom);
    buffer_box_sprite(&dp->buf, (const int32_t *)&back, frame_at(FRAME_BACK));
    const struct ui_rect *r = &dp->r.b0;
    game_base_button_init(&dp->button[0], game_label(L_BUTTON_0), 0, r->left, r->top, r->right - r->left, r->bottom - r->top,
                          iface_win(), 0);
    r = &dp->r.b2;
    game_base_button_init(&dp->button[2], game_label(L_BUTTON_2), 2, r->left, r->top, r->right - r->left, r->bottom - r->top,
                          iface_win(), 0);
    clear();
    cat(game_label(L_BUTTON_1));
    upper();
    r = &dp->r.b1;
    game_base_button_init(&dp->button[1], str(), 1, r->left, r->top, r->right - r->left, r->bottom - r->top, iface_win(), 0);
    for (int i = 0; i < 3; i++) {
        struct game_flat_button *btn = &dp->button[i];
        btn->frame[0] = game_at(FRAME_BTN_A);
        btn->frame[1] = game_at(FRAME_BTN_B);
        btn->frame[2] = game_at(FRAME_BTN_C);
        button_set_text_color(&btn->base, COLOR_BUTTON, -1, 1, 1);
        buffer_set_font(&btn->base.buf, &dp->font[2], NULL, NULL, NULL);
        redraw(btn);
        hide(btn);
    }
    dp->anim_frames = 0;
    flic_destroy(sizer);
}

// ---- The interface's part ----------------------------------------------------------------------------------

static void map_buttons_up(struct game_diplopop *dp, int group_id, int state) {
    button_group_set(game_at(GROUP), group_id, state);
    button_set(&dp->button[2].base, 0);
}

// What the interface calls when the window is to be shown (the window drawn, the buttons shown, the window slid in and its timers
// started, the two windows over the map shown, the main group cleared and the map button down) or put away.
static void UI_THIS diplopop_on_status(void *iface, int status) {
    struct game_diplopop *dp = from_iface(iface);
    if (status) {
        UI_VCALL(void(UI_THIS *)(void *), dp, VT_ON_REDRAW);
        for (int i = 0; i < 3; i++) show(&dp->button[i], 0);
        game_slide_show(dp, 2);
        game_win_show(dp, 3);
        time_start_3(&dp->timer_anim);
        time_start_3(&dp->timer_leader);
        show(game_at(WIN_C), 0);
        show(game_at(WIN_D), 0);
        button_group_set(game_at(GROUP), -1, 1);
        button_set(&dp->button[2].base, 1);
        redraw(dp);
    } else {
        time_stop(&dp->timer_anim);
        time_stop(&dp->timer_leader);
        game_flic_rewind(dp->flic_anim);
        game_slide_hide(dp, 2);
        for (int i = 0; i < 3; i++) hide(&dp->button[i]);
        hide(game_at(WIN_C));
        hide(game_at(WIN_D));
        game_win_hide(dp);
    }
}

// The interface's calls the window does nothing for.
static void UI_THIS diplopop_iface_stub(void *iface, int a, int b) { (void)iface, (void)a, (void)b; }

// A button of the window: 0 the faction's Datalinks entry, 1 its intelligence report (the talks flag set around both), 2 the map
// put away (the world window and the spare map window hidden, the main group cleared, the map button down, the panel drawn).
static void UI_THIS diplopop_on_iface_button(void *iface, int id) {
    struct game_diplopop *dp = from_iface(iface);
    switch (id) {
    case 0:
        *(int32_t *)game_at(TALKS) = 1;
        game_datalink_exec(game_at(DATALINKS), 0xf, dp->faction);
        *(int32_t *)game_at(TALKS) = 0;
        break;
    case 1:
        *(int32_t *)game_at(TALKS) = 1;
        game_report_intel(dp->faction);
        *(int32_t *)game_at(TALKS) = 0;
        break;
    case 2:
        game_win_hide(game_at(WORLD_WIN));
        hide(map_win_1());
        button_group_set(game_at(GROUP), -1, 1);
        button_set(&dp->button[2].base, 1);
        diplopop_draw_list(dp);
        break;
    default: break;
    }
}

// The main panel's group: its code 6 (0x3ee) brings the world window back over the spare map window, 7 (0x3ef) the other way; the
// group's button goes down, the map button up, and the panel is drawn. Any other code is the map button's.
static void UI_THIS diplopop_on_iface_group(void *iface, int a, int b, int code) {
    (void)a, (void)b;
    struct game_diplopop *dp = from_iface(iface);
    switch (diplopop_code(code)) {
    case 6:
        game_win_show(game_at(WORLD_WIN), 0);
        hide(map_win_1());
        map_buttons_up(dp, 0x3ee, 0);
        break;
    case 7:
        game_win_hide(game_at(WORLD_WIN));
        show(map_win_1(), 0);
        map_buttons_up(dp, 0x3ef, 0);
        break;
    default: UI_VCALL(void(UI_THIS *)(void *, int), iface, IVT_BUTTON, 2); break;
    }
    diplopop_draw_list(dp);
}

// ---- Hook table ----------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec
static const struct hook diplopop_hooks[] = {
    UI_HOOK(0x43efc0, diplopop_static_init, 0xb9, 0x90, 0x39, 0x73, 0x00),  // mov ecx, DiploPop; call ctor
    UI_HOOK(0x43eff0, diplopop_ctor, PROLOGUE, 0x6a, 0xff, 0x68, 0xea, 0x48, 0x65, 0x00),
    // uirec.c's sweep checks show, hide, on_button_clicked, set_modal, leader_frame and anim_frame against recorders.
    UI_HOOK_CALL(0x43f140, diplopop_show, 0x56, 0x8b, 0xf1, 0xe8, 0x48, 0x8d, 0x1b, 0x00),  // call win_is_visible
    UI_HOOK_CALL(0x43f170, diplopop_hide, 0x56, 0x8b, 0xf1, 0xe8, 0x18, 0x8d, 0x1b, 0x00),
    UI_HOOK(0x43f200, diplopop_anim_timer, PROLOGUE, 0x56, 0x8b, 0x75, 0x0c),
    UI_HOOK(0x43f250, diplopop_leader_timer, PROLOGUE, 0x56, 0x8b, 0x75, 0x0c),
    UI_HOOK(0x43f290, diplopop_on_button_clicked, PROLOGUE, 0x8b, 0x0d, 0x7c, 0x8d, 0x9b, 0x00),
    UI_HOOK(0x43f2b0, diplopop_start, PROLOGUE, 0x83, 0xec, 0x50),
    UI_HOOK(0x43f5c0, diplopop_stop, 0x56, 0x8b, 0xf1, 0x8d, 0x8e, 0x14, 0x0a, 0x00, 0x00),
    UI_HOOK(0x43f5f0, diplopop_draw_title, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x43f790, diplopop_draw_info, PROLOGUE, 0x83, 0xec, 0x14),
    UI_HOOK(0x43fa90, diplopop_draw_pair, PROLOGUE, 0x81, 0xec, 0x8c, 0x00, 0x00, 0x00),
    UI_HOOK(0x440080, diplopop_draw_list, PROLOGUE, 0x83, 0xec, 0x2c),
    UI_HOOK(0x4402a0, diplopop_on_redraw, PROLOGUE, 0x83, 0xec, 0x10),
    UI_HOOK(0x440380, diplopop_on_status, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x4404c0, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),  // the interface's calls that do nothing: ret 8
    UI_HOOK(0x4404d0, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x4404e0, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x4404f0, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x440500, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x440510, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x440520, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x440530, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x440540, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x440550, diplopop_on_iface_button, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x440610, diplopop_iface_stub, 0xc2, 0x08, 0x00, 0x90, 0x90),
    UI_HOOK(0x440620, diplopop_on_iface_group, PROLOGUE, 0x8b, 0x45, 0x10),
    UI_HOOK(0x4406d0, diplopop_set_modal, PROLOGUE, 0x8b, 0x55, 0x08),
    // NOT HOOKED (see the header): UI_HOOK_CALL(0x4406f0, diplopop_release_modal, 0xe9, 0x8b, 0xdb, 0x1a, 0x00),  // jmp win_release_modal
    UI_HOOK(0x440700, diplopop_init, PROLOGUE, 0x6a, 0xff, 0x68, 0x15, 0x49, 0x65, 0x00),
    // (the atexit handler 0x43efe0: hooked in uirec.c)
    // (the destructors 0x440d50, 0x440ec0 and 0x440ef0: hooked in uilife.c, checked on twins)
    // (reset 0x43f0f0, which nothing calls: hooked in uirec.c)
    UI_HOOK(0x43f190, diplopop_leader_frame, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x98, 0x10, 0x00, 0x00),
    UI_HOOK(0x43f1c0, diplopop_anim_frame, 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0xb0, 0x20, 0x00, 0x00),
};

struct hook_module diplopop_module = {"diplopop", diplopop_hooks, UI_HOOK_COUNT(diplopop_hooks), NULL, NULL, -1};
