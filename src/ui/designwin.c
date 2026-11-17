// The design workshop's window, the game's DesignWin: where a prototype is made. It is opened from the base screen's
// production list (BaseWin_production, with the base's faction and a prototype or -1), by design_new_veh (a thunk of
// the HQ code that tech_achieved and the Console's designer use) and by design_workshop (the HQ list of prototypes, a
// popup of its own that opens this window for the one chosen). It is one global object (0x71f2b0, 0x145b8 bytes) built by a
// static initializer and destroyed by an atexit handler, with the Win base, its Buffer, and a sub interface at 0xa14 that
// makes the main screen send its clicks and moves here.
//
// What the window shows (layout in designwin.h): in the middle the vehicle as it would look, turning (a 40 ms timer redraws it
// into a Buffer of its own and copies it to the window) with its name and numbers; at the left the chassis, weapon and armor
// boxes, at the right the reactor and the two special-ability boxes (each a hot spot: a click opens the part picker,
// src/ui/selpart.c, or the abilities' popup); a numbers panel (the vehicle's cost, speed and so on); a help line; fourteen
// buttons that ask the game to choose a design for a role (consider_designs); the buttons that make the design, rename it,
// retire or upgrade it; and a stack of the faction's prototypes along the main screen's panel, with arrows, from which one is
// picked up. exec runs the window modally.
//
// Who outside the class touches it: BaseWin_production and design_new_veh/design_workshop call exec; tech_achieved sets the
// state word (0x73396c) and calls shutdown; desktop_init calls init, and multiplayer_init, desktop_close, system_close and
// game_reload call close; the tutorial (TutWin_do_des, des_rect, tour7) calls Win_client_to_screen_2 on it, calls exec and
// reads the part boxes' rectangles (0x71fd5c on); vehdraw_construct_chassis calls Win_is_visible on it. The class keeps seven
// words of its own outside the object (see designwin.h: the state word, the window the timer turns, a "building" flag, the
// texts of a new design's name, the stack's arrows' names) and one global of the sub interface (0x7ae7f4, written by init and
// read by nothing). The class also writes a scratch prototype (faction 0's slot 63: game_protos[63]) that the vehicle's drawing
// shows.
//
// Its vtable is at 0x66b148: the destructor (slot 0), show (4) and hide (8), redraw (0x30), mouse move (0x44), mouse leave (0x48),
// left click (0x4c), right click (0x58), key (0x64) and button clicked (0xb0). The Buffer's vtable (0x66b140) holds the
// deleting destructor (operator_delete). The sub interface's vtable (0x66b0f4) holds the fourteen handlers the main screen calls
// (on_status first). The only function pointer the class stores is the timer's (timer_function, started by exec).
//
// THIS FILE IS THE LOGIC GROUP OF THE REBUILD: the life cycle (constructor, destructor, close, shutdown, init and exec), show and hide, the
// mouse and the keys, the buttons (on_button_clicked and design_it, which makes the design a prototype), the part pickers (select_chassis,
// weapon, armor and reactor, which open the part picker of selpart.c) and the abilities (the check, the suggestion, the list of select_special),
// the name question, the sub interface's handlers and the timer; with design_new_veh, a thunk of the HQ code that opens the window.
// The drawing group (draw_*, on_redraw, the stack, setup_veh) is in designwin_draw.c; until they are merged it is a module of its own
// (designwin_draw), and CHIRON_SKIP=designwin,designwin_draw gives the whole class back. The two groups call each other only through the game's
// own addresses (the game_designwin_* pointers).
//
// The popups the originals build on their stacks (on_button_clicked's and select_special's, with the lists of upgrades and abilities) are
// local objects of the same size, made and taken down as councwin.c's: the original's two short ways out of select_special (a message and no
// list) take down the same objects with two calls fewer, which cannot be seen.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the stack's page and centring arithmetic and an
// ability's cost text are plain functions (a stack of no prototypes and an armor of no cost would stop the original with a division by zero:
// here the page stays at 0 and the cost number is 0); select_special's dead branch for a list with no items (the list always has "none"); the buttons' vector constructor and
// destructor are loops. The sub interface's button_clicked and button_pressed answer what the window's on_button_clicked leaves in
// eax (nothing the caller reads); here they answer nothing, and button_pressed answers 0 as the original's does.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own where Thinker's
// do not fit.
#include "designwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/base.h"
#include "../engine/button.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/tech.h"
#include "../engine/veh.h"
#include "../engine/bufimg.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"
#include "selpart.h"
#include "tutwin.h"

// ---- Pure helpers ------------------------------------------------------------------------------------------------

int designwin_parts_match(const struct designwin_parts *p, const struct unit_proto *proto) {
    return p->chassis == proto->chassis && p->weapon == proto->weapon && p->armor == proto->armor && p->reactor == proto->reactor &&
           (uint32_t)p->abilities == proto->abilities;
}

void designwin_parts_store(const struct designwin_parts *p, struct unit_proto *proto) {
    proto->chassis = (uint8_t)p->chassis;
    proto->weapon = (uint8_t)p->weapon;
    proto->armor = (uint8_t)p->armor;
    proto->reactor = (uint8_t)p->reactor;
    proto->abilities = (uint32_t)p->abilities;
    proto->icon = 0xff;
}

// ---- Helpers over the object --------------------------------------------------------------------------------------

static struct designwin_parts parts_of(const struct game_designwin *dw) {
    return (struct designwin_parts){dw->chassis, dw->weapon, dw->armor, dw->reactor, dw->abilities};
}
static struct game_designwin *from_iface(void *iface) { return (struct game_designwin *)((uint8_t *)iface - offsetof(struct game_designwin, iface_vtable)); }
static void tut_reset(void) { game_tutwin_reset(game_at(DW_TUT_WIN)); }
static void *main_interface(void) { return game_at(DW_MAIN_INTERFACE); }

// A virtual call on the window with no arguments.
static void vcall0(void *w, int slot) { UI_VCALL(void(UI_THIS *)(void *), w, slot); }

// Puts the bubble text at a point of a window (client coordinates converted first); the rectangle is the point alone.
static void bubble_at(void *win, const char *label, int x, int y) {
    win_client_to_screen_2(win, &x, &y);
    int32_t rect[4] = {x, y, x, y};
    game_win_set_bubble_text(win, label, rect);
}
static char *lab(int offset) { return game_label(offset >> 2); }

// ---- Construction ---------------------------------------------------------------------------------------------------

static void *UI_THIS designwin_ctor(struct game_designwin *dw) {
    graphic_win_ctor(&dw->win);
    dw->iface_vtable = (void **)(uintptr_t)game_va(DW_VTABLE_IFACE_BASE);
    for (int i = 0; i < DW_BUTTONS; i++) flat_button_ctor(&dw->button[i]);
    game_spot_ctor(&dw->spot_stack);
    game_spot_ctor(&dw->spot_part);
    time_ctor(&dw->timer);
    game_model_ctor(dw->model);
    buffer_ctor(&dw->view);
    font_ctor(&dw->font_small);
    font_ctor(&dw->font_mid);
    font_ctor(&dw->font_big);
    dw->win.vtable = (void **)(uintptr_t)game_va(DW_VTABLE_WIN);
    dw->buf.vtable = (void **)(uintptr_t)game_va(DW_VTABLE_BUF);
    dw->iface_vtable = (void **)(uintptr_t)game_va(DW_VTABLE_IFACE);
    dw->faction = 0;
    dw->proto = 0;
    dw->chassis = 0;
    dw->weapon = 0;
    dw->armor = 0;
    dw->abilities = 0;
    dw->reactor = 1;
    dw->unused_14210 = 0;
    dw->cost_factor = 0;
    dw->name[0] = 0;
    return dw;
}

// What init starts with and the library calls (multiplayer_init, desktop_close, system_close, game_reload) make: the buttons
// let go (their virtual close), the stack's hot spots and the timer and the vehicle's Buffer closed, the design back to
// nothing (the reactor is 1), the fonts closed.
static void UI_THIS designwin_close(struct game_designwin *dw) {
    for (int i = 0; i < DW_BUTTONS; i++) UI_VCALL(void(UI_THIS *)(void *), &dw->button[i], DWV_BUTTON_CLOSE);
    spot_shutdown(&dw->spot_part);
    dw->angle = 0;
    dw->frame = 0;
    time_close(&dw->timer);
    buffer_close(&dw->view);
    dw->faction = 0;
    dw->proto = 0;
    dw->chassis = 0;
    dw->weapon = 0;
    dw->armor = 0;
    dw->abilities = 0;
    dw->reactor = 1;
    dw->unused_14210 = 0;
    dw->cost_factor = 0;
    dw->hover = -1;
    dw->name[0] = 0;
    font_close(&dw->font_small);
    font_close(&dw->font_mid);
    font_close(&dw->font_big);
}

static void UI_THIS designwin_dtor(struct game_designwin *dw) {
    dw->win.vtable = (void **)(uintptr_t)game_va(DW_VTABLE_WIN);
    dw->buf.vtable = (void **)(uintptr_t)game_va(DW_VTABLE_BUF);
    dw->iface_vtable = (void **)(uintptr_t)game_va(DW_VTABLE_IFACE);
    designwin_close(dw);
    font_dtor(&dw->font_big);
    font_dtor(&dw->font_mid);
    font_dtor(&dw->font_small);
    buffer_dtor(&dw->view);
    game_model_close(dw->model);
    time_dtor(&dw->timer);
    game_spot_dtor(&dw->spot_part);
    game_spot_dtor(&dw->spot_stack);
    for (int i = DW_BUTTONS - 1; i >= 0; i--) flat_button_dtor(&dw->button[i]);
    graphic_win_dtor(&dw->win);
}

static void *UI_THIS designwin_scalar_dtor(struct game_designwin *dw, int flags) {
    designwin_dtor(dw);
    if (flags & 1) game_free(dw);
    return dw;
}

// The Buffer's deleting destructor: the Buffer is the window's second part.
static void *UI_THIS designwin_operator_delete(struct game_buffer *buf, int flags) {
    return designwin_scalar_dtor((struct game_designwin *)((uint8_t *)buf - offsetof(struct game_designwin, buf)), flags);
}

// ---- Three small functions nothing calls ------------------------------------------------------------------------------

// UNK1: does nothing.
static void UI_THIS designwin_stub(struct game_designwin *dw) { (void)dw; }

// UNK2: whether the design in the window is made of the parts of prototype `id`.
static int UI_THIS designwin_matches(struct game_designwin *dw, int id) {
    struct designwin_parts p = parts_of(dw);
    return designwin_parts_match(&p, &game_protos[id]);
}

// UNK3: the design in the window put into the scratch prototype (faction 0's slot 63), the one draw_vehicle shows (its inline
// copy of this is the same).
static void UI_THIS designwin_remember(struct game_designwin *dw) {
    struct designwin_parts p = parts_of(dw);
    designwin_parts_store(&p, &game_protos[DW_SCRATCH_PROTO]);
}

// ---- Show, hide, the timer, shutdown ---------------------------------------------------------------------------------------

// Show and hide make the sub interface the main screen's mode (and the sound with it) while the window is not up already.
static void UI_THIS designwin_show(struct game_designwin *dw, int unused) {
    (void)unused;
    if (!win_is_visible(&dw->win)) {
        game_ambience(0xd3);
        game_set_iface_mode(&dw->iface_vtable);
    }
}

static void UI_THIS designwin_hide(struct game_designwin *dw) {
    if (win_is_visible(&dw->win)) {
        game_release_iface_mode(&dw->iface_vtable);
        game_ambience(0xd4);
    }
}

// The 40 ms timer exec starts: the vehicle drawn again (it has turned) and its part of the window put to the screen, then the
// tutorial's arrow (which the update painted over) drawn again. The window is the one in the class's global (read again after
// the drawing, as the original does). The timer calls it with an argument it does not use.
static void UI_CDECL designwin_timer_function(void) {
    struct game_designwin *dw = *(struct game_designwin **)game_at(DW_CURRENT);
    game_designwin_draw_vehicle(dw, 0);
    dw = *(struct game_designwin **)game_at(DW_CURRENT);
    graphic_win_update_2(&dw->win, &dw->rect_view.left, 0);
    tutwin_draw_arrow(game_at(DW_TUT_WIN));
}

// tech_achieved calls this once the designs made for a new tech are done: unless the state word says 1 (a tech's designs are
// being made, and the window is not to be touched) the window is hidden, the timer stopped and the modal release given; the
// state word is 0 at the end either way.
static void UI_THIS designwin_shutdown(struct game_designwin *dw) {
    uint32_t *state = game_at(DW_STATE);
    if (*state != 1) {
        vcall0(dw, DWV_HIDE);
        game_do_all_draws();
        *(void **)game_at(DW_CURRENT) = NULL;
        time_stop(&dw->timer);
        *game_time_current = NULL;  // Time_release_modal
    }
    *state = 0;
}

// ---- The sub interface (what the main screen sends the window) -----------------------------------------------------------

// A click on one of the stack's tiles chooses that prototype: it is set up and the window drawn again. A tile's id is the
// prototype's number in the sorted list (the hot spot's id).
static void UI_THIS designwin_iface_left_click(void *iface, int x, int y) {
    struct game_designwin *dw = from_iface(iface);
    tut_reset();
    int id, kind;
    if (spot_check(&dw->spot_stack, x, y, &id, &kind) != -1 && id >= 0) {
        dw->proto = id;
        game_designwin_setup_veh(dw, id, 0);
        vcall0(dw, DWV_REDRAW);
    }
}

// A right click on a tile gives the help bubble of the stack (the label at 0xce8).
static void UI_THIS designwin_iface_right_click(void *iface, int x, int y) {
    struct game_designwin *dw = from_iface(iface);
    tut_reset();
    int id, kind;
    if (spot_check(&dw->spot_stack, x, y, &id, &kind) != -1 && id >= 0) bubble_at(main_interface(), lab(0xce8), x, y);
}

// The mouse moves over the main screen: the bubble goes, and the help line is drawn again when the tile under the mouse is not
// the one it shows (0x3f means no tile).
static void UI_THIS designwin_iface_mouse_move(void *iface, int x, int y) {
    struct game_designwin *dw = from_iface(iface);
    game_win_clear_bubble();
    game_win_clear_bubble();
    int id, kind;
    int now = spot_check(&dw->spot_stack, x, y, &id, &kind) != -1 ? id : 0x3f;
    if (dw->hover != now) {
        dw->hover = now;
        game_designwin_draw_flash(dw);
    }
}

static void UI_THIS designwin_iface_mouse_leave(void *iface, int x, int y) {
    (void)x, (void)y;
    struct game_designwin *dw = from_iface(iface);
    game_win_clear_bubble();
    game_win_clear_bubble();
    if (dw->hover != 0x3f) {
        dw->hover = 0x3f;
        game_designwin_draw_flash(dw);
    }
}

// The main screen's buttons that are the window's own buttons send their clicks to the window's on_button_clicked (a virtual call).
static void UI_THIS designwin_iface_button_clicked(void *iface, int id) {
    struct game_designwin *dw = from_iface(iface);
    UI_VCALL(void(UI_THIS *)(void *, int), dw, DWV_ON_BUTTON_CLICKED, id);
}

static int UI_THIS designwin_iface_button_pressed(void *iface, int id) {
    struct game_designwin *dw = from_iface(iface);
    UI_VCALL(void(UI_THIS *)(void *, int), dw, DWV_ON_BUTTON_CLICKED, id);
    return 0;
}

// The handlers that do nothing (each pops the arguments it is given).
static void UI_THIS designwin_iface_nothing_2(void *iface, int a, int b) { (void)iface, (void)a, (void)b; }
static void UI_THIS designwin_iface_nothing_3(void *iface, int a, int b, int c) { (void)iface, (void)a, (void)b, (void)c; }

// ---- group B helpers (pure) ---------------------------------------------------------------------------------------

void designwin_refill_slots(int32_t slot[2], uint32_t abilities) {
    slot[0] = slot[1] = -1;
    for (int i = 0; i < 29; i++) {
        if (!(abilities & (1u << i))) continue;
        for (int j = 0; j < 2; j++)
            if (slot[j] < 0) {
                slot[j] = i;
                break;
            }
    }
}

int designwin_key_action(int vk) {
    switch (vk) {
    case 13: return DWK_DONE;
    case 27: return DWK_CLOSE;
    case 33: case 105: return DWK_PAGE_BACK;
    case 34: case 99: return DWK_PAGE_FORWARD;
    case 35: case 97: return DWK_END;
    case 36: case 103: return DWK_HOME;
    case 37: case 100: return DWK_ARROW_PREV;
    case 39: case 102: return DWK_ARROW_NEXT;
    }
    return DWK_NONE;
}

int designwin_key_char_button(int ch) {
    switch (ch) {
    case 'M': case 'O': case 'm': case 'o': return 6;
    case 'U': case 'u': return 7;
    }
    return 0;
}

int designwin_stack_page(int action, int first, int count) {
    int v = 0;
    switch (action) {
    case DWK_PAGE_BACK: v = count ? (first + count - 9) % count : 0; break;
    case DWK_PAGE_FORWARD: v = count ? (first + count + 9) % count : 0; break;
    case DWK_END: v = count - 10; break;
    default: return 0;
    }
    return v < 0 ? 0 : v;
}

int designwin_stack_center(int pos, int count) { return count ? (pos + count - 5) % count : 0; }

int designwin_stack_step(int first, int count, int delta) {
    first += delta;
    if (delta < 0 && first < 0) return count;
    if (delta > 0 && first == count) return 0;
    return first;
}

int designwin_role(int id) {
    static const int8_t roles[14] = {2, 3, 1, 4, 0xa, 6, 7, 8, 9, 0x11, 0xd, 0xe, 0xb, 0xc};
    unsigned i = (unsigned)(id - DW_BUTTON_FIRST_ROLE);
    return i < 14 ? roles[i] : -1;
}

int designwin_upgrade_fits(const struct unit_proto *cur, const struct unit_proto *p, const struct rules_weapon *weapons,
                           const struct rules_armor *armor) {
    if (p->chassis != cur->chassis) return 0;
    if ((p->abilities ^ cur->abilities) & 0x8000) return 0;
    if (p->plan != cur->plan && (cur->plan > 3 || p->plan > 3)) return 0;
    int8_t cur_off = weapons[cur->weapon].offense;
    if (cur_off != 0) {
        if (cur_off > weapons[p->weapon].offense) return 0;
    } else if (cur->weapon != p->weapon) {
        return 0;
    }
    int8_t p_def = armor[p->armor].defense;
    if (armor[cur->armor].defense > p_def) {
        if (p_def == 1) return 0;
        if (cur_off != 0 && weapons[p->weapon].offense <= cur_off) return 0;
    }
    return 1;
}

int designwin_ability_cost(int code, int speed, int weapon_cost, int armor_cost) {
    switch (code) {
    case -1: {
        if (armor_cost == 0) return 0;
        int n = weapon_cost / armor_cost;
        return n < 0 ? 0 : n > 2 ? 2 : n;
    }
    case -2: return weapon_cost - 1;
    case -3: return armor_cost - 1;
    case -4: return speed - 1;
    case -5: return armor_cost + weapon_cost - 2;
    case -6: return speed + weapon_cost - 2;
    case -7: return speed + armor_cost - 2;
    }
    return 0;
}

int designwin_chassis_weapon(int missile, int weapon, int weapon_mode, int weapon_offense, int *armor) {
    if (missile) {
        *armor = 0;
        if (weapon_mode >= 2) weapon = 0;
        if (weapon != 0x10 && weapon != 0x18 && weapon != 0x19) weapon = 0x17;
    } else if (weapon_offense >= 99 || weapon == 0x17 || weapon == 0x18 || weapon == 0x19) {
        weapon = 0;
    }
    return weapon;
}

static void rect_set(struct ui_rect *r, int l, int t, int rt, int b) { *r = (struct ui_rect){l, t, rt, b}; }
static void rect_from(struct ui_rect *r, const int32_t s[4]) { rect_set(r, s[0], s[1], s[2], s[3]); }

void designwin_layout_panels(struct designwin_panels *o, const int32_t stack[4], const int32_t flash[4], const int32_t info[4], const int32_t panel[4]) {
    rect_set(&o->view, 0x8c, 9, 0x1c3, 0x140);
    rect_set(&o->part[0], 0x1e, 7, 0x81, 0x5c);
    rect_set(&o->part[1], 0x1e, 0x65, 0x81, 0xba);
    rect_set(&o->part[2], 0x1e, 0xc3, 0x81, 0x118);
    rect_set(&o->part[3], 0x1ce, 7, 0x231, 0x5c);
    rect_set(&o->part[4], 0x1ce, 0x65, 0x231, 0xba);
    rect_set(&o->part[5], 0x1ce, 0xc3, 0x231, 0x118);
    rect_from(&o->stack, stack);
    o->stack.left = flash[0] + 4;
    rect_from(&o->flash, flash);
    o->flash.bottom = o->stack.top;
    rect_set(&o->flash, o->flash.left + 3, o->flash.top + 3, o->flash.right - 3, o->flash.bottom - 3);
    rect_set(&o->info, info[0] + 4, info[1] + 4, info[2] - 4, info[3] - 4);
    rect_set(&o->panel, panel[0] + 4, panel[1] + 4, panel[2] - 4, panel[3] - 4);
    rect_set(&o->title, panel[0] + 7, panel[1] + 7, panel[2] - 7, panel[3] - 7);
    o->title.bottom = o->title.top + 0x15;
    rect_set(&o->buttons, panel[0] + 7, o->title.top + 0x18, panel[2] - 7, panel[3] - 7);
}

void designwin_layout_buttons(struct ui_rect out[9], const struct ui_rect *client) {
    int left = client->left + 0x1b;
    int bottom = client->bottom - 0x14;
    int top = bottom - 0x14;
    int v = client->right - 0x20 - 0x1b - left + 3;
    int right = v / 5 + left - 3;
    for (int k = 0; k < 5; k++) {
        out[4 + k] = (struct ui_rect){left, top, right, bottom};
        int step = right - left + 3;
        left += step;
        right += step;
    }
    int d = top - bottom - 6;
    out[1] = out[4];
    out[1].top += d, out[1].bottom += d;
    out[2] = out[1];
    int across = right - left + 3;
    out[2].left += across, out[2].right += across;
    out[0] = out[8];
    out[0].top += d, out[0].bottom += d;
    out[3] = out[0];
    int back = left - right - 3;
    out[3].left += back, out[3].right += back;
}

void designwin_layout_arrows(struct ui_rect *prev, struct ui_rect *next, const int32_t prev_src[4], const int32_t next_src[4], int flash_left) {
    int d = flash_left - prev_src[0] + 8;
    rect_set(prev, prev_src[0] + d, prev_src[1], prev_src[2] + d, prev_src[3]);
    rect_from(next, next_src);
}

int designwin_preset_width(const struct ui_rect *buttons) {
    int v = buttons->right - buttons->left + 3;
    return v / 2 - 3;
}

void designwin_window_pos(int *x, int *y, int screen_w, int screen_h, int win_w, int win_h, int panel_top) {
    *x = (screen_w - win_w + 0x20) / 2;
    *y = win_h - panel_top + screen_h;
}

// ---- Helpers over the game's data (group B) -------------------------------------------------------------------------

enum {
    DWV_UPDATE = 0xfc,         // the window's slot 0xfc: GraphicWin_update_3(0), the draw that follows the part changes
    G_SORT_COUNT = 0x945b40,   // how many prototypes proto_sort_2 put in the stack's order
    G_SORT_ORDER = 0x945b44,   // their numbers in that order
    G_SECOND_TECH = 0x949780,  // the tech the second ability box needs
    G_TRIADS = 0x94f1a8,       // the names of the three triads (land, sea, air)
    G_POP_FILE = 0x691b0c,     // char *: the file the messages are in
    G_FONT_FACE = 0x691b2c,    // char *: the face of the fonts
    G_PARSE_BUFFER = 0x9bb5e8, // where a question's answer is put
    G_NET_FLAG = 0x90ea3c,     // a word on_button_clicked's upgrade puts to 0 (nothing reads it here)
    G_TUT_NOTE_WORD = 0x8cc228,
    G_TUT_NOTE_RECT = 0x71fd4c,
    G_PICKER_TEXT = 0x6feb7c,  // the text the picker is given (nothing reads it)
    G_UPGRADE_FILE = 0x9b8aa8, // the file the upgrade's list is read from (game_pop_file)
    POP_DIALOGS = 0x21d0,      // the popup's list of items (see councwin.c, which has the same popup)
};

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static char *text(uint32_t addr) { return game_at(addr); }
static int32_t rd(const void *base, int off) { return *(const int32_t *)((const uint8_t *)base + off); }
static struct unit_proto *proto_at(int id) { return &game_protos[id]; }
static int alien(int faction) { return (game_faction_defs[faction].rule_flags & RULE_FLAG_ALIEN) != 0; }
static int pop_wait(void) { return (int)(uintptr_t)game_pop_wait; }
static int second_tech(void) { return word(G_SECOND_TECH); }
static void cat(const char *s) { strcat(game_str_buffer, s); }

static void redraw(void *w) { vcall0(w, DWV_REDRAW); }
static void update(void *w) { vcall0(w, DWV_UPDATE); }
static void release_modal(void *w) { vcall0(w, DWV_RELEASE_MODAL); }

// A message (popp) from the game's text file, with its label and picture.
static int ask(char *label, char *picture, int wait) { return game_popp(*(char **)game_at(G_POP_FILE), label, 0, picture, wait); }

// The number of a unit the faction has of a design (and, below, being built).
static uint8_t units_active(int faction, int id) { return game_factions[faction].units_active[id]; }
static uint8_t units_queue(int faction, int id) { return game_factions[faction].units_queue[id]; }

// The prototype pointer in the original's own arithmetic (a faction's number may be negative there: see exec).
static struct unit_proto *proto_raw(int index) { return (struct unit_proto *)((uint8_t *)game_protos + (intptr_t)index * (intptr_t)sizeof(struct unit_proto)); }

// ---- The popup the originals keep on their stacks --------------------------------------------------------------------

// The popup, taken down as on_button_clicked and select_special inline it (the same as councwin.c's): the original's two functions
// that end early (a message and no list) take down the same objects.
static void popup_end(uint8_t *pop) {
    *(uint32_t *)pop = game_va(0x6695c8);
    *(uint32_t *)(pop + 0x444) = game_va(0x6695c0);
    game_popup_close(pop);
    *(uint32_t *)(pop + 0x3230) = game_va(0x669d58);
    *(uint32_t *)(pop + 0x3674) = game_va(0x669d50);
    game_scroll_close(pop + 0x3230);
    game_flat_button_dtor(pop + 0x4828);
    game_flat_button_dtor(pop + 0x3cdc);
    game_graphic_win_dtor(pop + 0x3230);
    game_base_pop_dtor(pop);
}

// ---- Abilities ------------------------------------------------------------------------------------------------------------

static int32_t bonus_word(int faction, int i) { return rd(&game_faction_defs[faction], 0x510 + 4 * i); }

// Drops the abilities the chassis, weapon and armor no longer allow (a missile chassis has none), then makes the boxes show what is left.
static void UI_THIS designwin_check_abil(struct game_designwin *dw) {
    if (game_chassis[dw->chassis].missile) {
        dw->abilities = 0;
        dw->ability_slot[0] = dw->ability_slot[1] = -1;
        return;
    }
    for (int bit = 0; bit < 29; bit++) {
        uint32_t mask = 1u << bit;
        if (!(dw->abilities & mask)) continue;
        int drop;
        if (mask == 0x80 && (dw->abilities & 0x40)) {
            drop = 1;
        } else if (!abil_cond(bit, dw->chassis, dw->weapon, dw->armor)) {
            drop = 1;
        } else if (game_bit_count(dw->abilities) <= 1) {
            continue;
        } else if (game_bit_count(dw->abilities) != 2) {
            drop = 1;
        } else {
            if (has_tech(second_tech(), dw->faction)) continue;
            drop = 1;
        }
        if (drop) {
            dw->abilities &= ~mask;
            designwin_refill_slots(dw->ability_slot, dw->abilities);
        }
    }
}

// After a part is chosen: the ability `abil` (a bit) is added if the preference is on, the faction has its tech and it fits, the design
// has none, or one and the faction has the tech for a second; and the faction (the player's, as the original reads it) has not given
// it up in its rules. (The original calls the ability check first.)
static void UI_THIS designwin_suggest_abil(struct game_designwin *dw, int abil) {
    designwin_check_abil(dw);
    if (!(*game_preferences & 0x4000)) return;
    int index = abil_index(abil);
    if (!has_tech(game_abilities[index].preq_tech, dw->faction)) return;
    if (!abil_cond(abil_index(abil), dw->chassis, dw->weapon, dw->armor)) return;
    if (game_bit_count(dw->abilities) > 1) return;
    if (game_bit_count(dw->abilities) != 0 && !has_tech(second_tech(), dw->faction)) return;
    int player = *game_current_faction;
    for (int i = 0; i < 0x29; i++) {
        if (bonus_word(player, i) == 0xf && bonus_word(player, i + 8) == abil_index(abil)) return;
    }
    dw->abilities |= abil;
    designwin_refill_slots(dw->ability_slot, dw->abilities);
}

// Takes the abilities of a mask out of the design (nothing calls it).
static void UI_THIS designwin_delete_abil(struct game_designwin *dw, int mask) {
    if (!(dw->abilities & mask)) return;
    dw->abilities &= ~mask;
    designwin_refill_slots(dw->ability_slot, dw->abilities);
}

// ---- The mouse and the keys -----------------------------------------------------------------------------------------------

static void UI_THIS designwin_on_mouse_move(struct game_designwin *dw, int x, int y) {
    game_win_clear_bubble();
    game_win_clear_bubble();
    int id, kind;
    spot_check(&dw->spot_part, x, y, &id, &kind);  // (its answer is not read: the call has no effect)
}

static void UI_THIS designwin_on_mouse_leave(struct game_designwin *dw, int a, int b) {
    (void)dw, (void)a, (void)b;
    game_win_clear_bubble();
    game_win_clear_bubble();
}

// Dead code of the original: the help bubble at a point of the window itself, and of the main screen.
static void UI_THIS designwin_bubble_me(struct game_designwin *dw, const char *label, int x, int y) { bubble_at(dw, label, x, y); }
static void UI_THIS designwin_bubble_me_2(void *unused, const char *label, int x, int y) { (void)unused; bubble_at(main_interface(), label, x, y); }

// The help bubble of the part box under the mouse: the labels of the chassis, weapon, armor and reactor boxes, then the one label both
// special boxes have.
static void UI_THIS designwin_on_right_click(struct game_designwin *dw, int x, int y) {
    tut_reset();
    int id, kind;
    if (spot_check(&dw->spot_part, x, y, &id, &kind) == -1) return;
    static const int labels[6] = {0xcd4, 0xcd8, 0xcdc, 0xce0, 0xce4, 0xce4};
    if ((unsigned)kind > 5) return;
    bubble_at(dw, lab(labels[kind]), x, y);
}

static void UI_THIS designwin_select_special(struct game_designwin *dw, int slot);
static void UI_THIS designwin_select_chassis(struct game_designwin *dw);
static void UI_THIS designwin_select_weapon(struct game_designwin *dw);
static void UI_THIS designwin_select_armor(struct game_designwin *dw);
static void UI_THIS designwin_select_reactor(struct game_designwin *dw);
static void UI_THIS designwin_on_button_clicked(struct game_designwin *dw, int id);

// A click on a part box opens what chooses that part.
static void UI_THIS designwin_on_left_click(struct game_designwin *dw, int x, int y) {
    tut_reset();
    int id, kind;
    if (spot_check(&dw->spot_part, x, y, &id, &kind) == -1) return;
    switch (kind) {
    case DW_PART_CHASSIS: designwin_select_chassis(dw); break;
    case DW_PART_WEAPON: designwin_select_weapon(dw); break;
    case DW_PART_ARMOR: designwin_select_armor(dw); break;
    case DW_PART_REACTOR: designwin_select_reactor(dw); break;
    case DW_PART_SPECIAL_1: designwin_select_special(dw, 0); break;
    case DW_PART_SPECIAL_2: designwin_select_special(dw, 1); break;
    }
}

static void press(struct game_designwin *dw, int id) { UI_VCALL(void(UI_THIS *)(void *, int), dw, DWV_ON_BUTTON_CLICKED, id); }

// The keys: each of the first set may press a button or move the stack; then the letters M, O and U press two more buttons. Answers 1.
static int UI_THIS designwin_on_key_click(struct game_designwin *dw, int ch, int vk) {
    tut_reset();
    int count = *(int32_t *)game_at(G_SORT_COUNT);
    switch (designwin_key_action(vk)) {
    case DWK_DONE: press(dw, 4); break;
    case DWK_CLOSE: press(dw, 8); break;
    case DWK_PAGE_BACK:
    case DWK_PAGE_FORWARD:
    case DWK_END:
        dw->stack_first = designwin_stack_page(designwin_key_action(vk), dw->stack_first, count);
        game_designwin_draw_stack(dw);
        break;
    case DWK_HOME:
        dw->stack_first = 0;
        game_designwin_draw_stack(dw);
        break;
    case DWK_ARROW_PREV: press(dw, DW_BUTTON_PREV); break;
    case DWK_ARROW_NEXT: press(dw, DW_BUTTON_NEXT); break;
    }
    int button = designwin_key_char_button(ch);
    if (button) press(dw, button);
    return 1;
}

// ---- The part pickers -----------------------------------------------------------------------------------------------------

// The picker (a local object of the original) is opened over the window for a kind of part, with the design's parts; the answer is the
// part's place in the list of those the rules allow.
static int run_picker(struct game_designwin *dw, uint8_t *pw, int kind, int pos) {
    return selpart_run(pw, rd(dw, 0x14c), rd(dw, 0x150), dw->faction, kind, pos, dw->chassis, dw->weapon, dw->armor, dw->abilities, dw->reactor,
                       text(G_PICKER_TEXT));
}

static void UI_THIS designwin_select_chassis(struct game_designwin *dw) {
    uint8_t pw[SELPART_SIZE] __attribute__((aligned(4)));
    selpart_make(pw);
    int pos = 0;
    for (int k = 0; k < CHASSIS_COUNT; k++) {
        if (game_chassis[k].preq_tech < -1) continue;
        if (k == dw->chassis) break;
        pos++;
    }
    int answer = run_picker(dw, pw, 0, pos);
    int chosen = 0;
    for (; chosen < CHASSIS_COUNT; chosen++) {
        if (game_chassis[chosen].preq_tech < -1) continue;
        if (answer == 0) break;
        answer--;
    }
    int old_triad = game_chassis[dw->chassis].triad;
    dw->chassis = chosen;
    const struct rules_chassis *c = &game_chassis[chosen];
    dw->weapon = designwin_chassis_weapon(c->missile, dw->weapon, game_weapons[dw->weapon].mode, game_weapons[dw->weapon].offense, &dw->armor);
    if (c->triad != old_triad) {
        if (c->triad == 0) {
            if (dw->abilities & 2) {
                dw->abilities &= ~2;
                designwin_refill_slots(dw->ability_slot, dw->abilities);
            }
        } else {
            designwin_suggest_abil(dw, 2);
            if (game_chassis[dw->chassis].triad == 2) {
                if (game_weapons[dw->weapon].mode == 0xb) dw->weapon = 0;
                if (game_weapons[dw->weapon].mode == 9 && game_chassis[dw->chassis].range != 0) dw->weapon = 0;
            }
        }
    }
    designwin_check_abil(dw);
    game_designwin_draw_chassis(dw, 0);
    game_designwin_draw_armor(dw, 0);
    game_designwin_draw_reactor(dw, 0);
    game_designwin_draw_weapon(dw, 0);
    game_designwin_draw_vehicle(dw, 0);
    game_designwin_draw_special_1(dw, 0);
    game_designwin_draw_special_2(dw, 0);
    game_designwin_draw_flash(dw);
    game_designwin_draw_info(dw);
    update(dw);
    selpart_free(pw);
}

static void UI_THIS designwin_select_weapon(struct game_designwin *dw) {
    uint8_t pw[SELPART_SIZE] __attribute__((aligned(4)));
    selpart_make(pw);
    int pos = 0;
    for (int k = 0; k < WEAPON_COUNT; k++) {
        if (game_weapons[k].preq_tech < -1) continue;
        if (k == dw->weapon) break;
        pos++;
    }
    int answer = run_picker(dw, pw, 1, pos);
    int chosen = 0;
    for (; chosen < WEAPON_COUNT; chosen++) {
        if (game_weapons[chosen].preq_tech < -1) continue;
        if (answer == 0) break;
        answer--;
    }
    int old = dw->weapon;
    int old_offense = game_weapons[old].offense;
    dw->weapon = chosen;
    const struct rules_chassis *c = &game_chassis[dw->chassis];
    if (c->triad == 2) {
        if (game_weapons[chosen].mode == 0xb) dw->weapon = old;
        if (game_weapons[dw->weapon].mode == 9 && c->range != 0) dw->weapon = old;
        int missile = c->missile;
        int w = dw->weapon;
        if (!missile) {
            if (w == 0x10) dw->weapon = old;
            if (dw->weapon == 0x17) dw->weapon = old;
            if (dw->weapon == 0x18) dw->weapon = old;
            if (dw->weapon == 0x19) dw->weapon = old;
        } else if (w != 0x10 && w != 0x18 && w != 0x19) {
            dw->weapon = 0x17;
        }
    } else {
        if (chosen == 0x10) dw->weapon = old;
        if (dw->weapon == 0x17) dw->weapon = old;
        if (dw->weapon == 0x18) dw->weapon = old;
        if (dw->weapon == 0x19) dw->weapon = old;
    }
    int w = dw->weapon;
    if (game_weapons[w].offense >= 0x63) {
        dw->ability_slot[0] = dw->ability_slot[1] = -1;
        dw->abilities = 0;
    }
    if (dw->abilities == 0 && w != old) {
        if (game_weapons[w].mode == 7) designwin_suggest_abil(dw, 0x80000);
        if (game_weapons[dw->weapon].mode == 9) designwin_suggest_abil(dw, 1);
        if (game_weapons[dw->weapon].mode == 9) designwin_suggest_abil(dw, 0x2000);
        int defense = game_armor[dw->armor].defense * 2;
        int offense = game_weapons[dw->weapon].offense;
        if (offense >= defense) designwin_suggest_abil(dw, 0x20000);
    }
    (void)old_offense;
    designwin_check_abil(dw);
    game_designwin_draw_chassis(dw, 0);
    game_designwin_draw_armor(dw, 0);
    game_designwin_draw_reactor(dw, 0);
    game_designwin_draw_vehicle(dw, 0);
    game_designwin_draw_weapon(dw, 0);
    game_designwin_draw_special_1(dw, 0);
    game_designwin_draw_special_2(dw, 0);
    game_designwin_draw_flash(dw);
    game_designwin_draw_info(dw);
    update(dw);
    selpart_free(pw);
}

static void UI_THIS designwin_select_armor(struct game_designwin *dw) {
    uint8_t pw[SELPART_SIZE] __attribute__((aligned(4)));
    selpart_make(pw);
    int pos = 0;
    for (int k = 0; k < ARMOR_COUNT; k++) {
        if (game_armor[k].preq_tech < -1) continue;
        if (k == dw->armor) break;
        pos++;
    }
    int answer = run_picker(dw, pw, 2, pos);
    int chosen = 0;
    for (; chosen < ARMOR_COUNT; chosen++) {
        if (game_armor[chosen].preq_tech < -1) continue;
        if (answer == 0) break;
        answer--;
    }
    dw->armor = chosen;
    if (game_armor[chosen].defense > 1 && game_weapons[dw->weapon].offense <= 1) designwin_suggest_abil(dw, 0x200);
    designwin_check_abil(dw);
    game_designwin_draw_armor(dw, 0);
    game_designwin_draw_vehicle(dw, 0);
    game_designwin_draw_special_1(dw, 0);
    game_designwin_draw_special_2(dw, 0);
    game_designwin_draw_flash(dw);
    game_designwin_draw_info(dw);
    update(dw);
    selpart_free(pw);
}

static void UI_THIS designwin_select_reactor(struct game_designwin *dw) {
    uint8_t pw[SELPART_SIZE] __attribute__((aligned(4)));
    selpart_make(pw);
    int pos = 0;
    for (int k = 0; k < REACTOR_COUNT; k++) {
        if (game_reactors[k].preq_tech < -1) continue;
        if (k == dw->reactor) break;
        pos++;
    }
    int answer = run_picker(dw, pw, 3, pos);
    int chosen = 0;
    for (; chosen < REACTOR_COUNT; chosen++) {
        if (game_reactors[chosen].preq_tech < -1) continue;
        if (answer == 0) break;
        answer--;
    }
    dw->reactor = chosen;
    designwin_check_abil(dw);
    game_designwin_draw_reactor(dw, 0);
    game_designwin_draw_vehicle(dw, 0);
    game_designwin_draw_special_1(dw, 0);
    game_designwin_draw_special_2(dw, 0);
    game_designwin_draw_flash(dw);
    game_designwin_draw_info(dw);
    update(dw);
    selpart_free(pw);
}

// ---- Making the design real -----------------------------------------------------------------------------------------------

static int same_parts(const struct game_designwin *dw, const struct unit_proto *p) {
    struct designwin_parts d = {dw->chassis, dw->weapon, dw->armor, dw->reactor, dw->abilities};
    return designwin_parts_match(&d, p);
}

// The design is made a prototype: an equal one the faction has (or a basic one it has the tech for) is taken as it is, with the name
// kept if it may be; otherwise the design goes into the prototype being edited, or into a free slot of the faction's own (one the
// faction has made obsolete and has no units of, or one never used), asking first about retiring a design whose units exist. Answers
// the prototype's number, or 0 when nothing was made (a message says why).
static int UI_THIS designwin_design_it(struct game_designwin *dw) {
    int wait = pop_wait();
    int faction = dw->faction;
    uint8_t mask = (uint8_t)(1u << faction);
    int id = 0, found = 0;
    for (int b = 0; b < 0x80 && !found; b++) {
        id = b < 0x40 ? b : faction * 64 + (b & 63);
        struct unit_proto *p = proto_at(id);
        if (!(p->flags & 1) || !same_parts(dw, p)) continue;
        if (id >= 0x40 || has_tech(p->preq_tech, faction)) found = 1;
    }
    if (found) {
        // The design is already a prototype (id): it is made the one being edited, its obsolete mark for the faction going.
        struct unit_proto *p = proto_at(id);
        if (id != dw->proto) {
            if (p->obsolete_factions & mask) p->flags |= 8;
            p->obsolete_factions &= (uint8_t)~mask;
        }
        if (id < 0x40) {
            if (strlen(dw->name) && strcmp(dw->name, p->name)) {
                game_parse_says(0, p->name, -1, -1);
                if (alien(faction)) ask(text(0x6835e8), text(0x6835d8), wait);
                else ask(text(0x683604), text(0x6835f8), wait);
            }
        } else if (strlen(dw->name) && (proto_at(dw->proto)->flags & 2)) {
            p->flags |= 2;
            strcpy(p->name, dw->name);
        }
        game_synch_proto(id);
        dw->proto = id;
        return 1;
    }

    if (dw->proto < 0x40) {
        struct unit_proto *cur = proto_at(dw->proto);
        if (same_parts(dw, cur)) {
            // The design is the basic prototype being edited: it cannot be renamed.
            if (strlen(dw->name) && strcmp(dw->name, cur->name)) {
                game_parse_says(0, proto_at(dw->proto)->name, -1, -1);
                if (alien(faction)) game_x_pop2(text(0x683660), text(0x683650), wait);
                else game_x_pop2(text(0x68367c), text(0x683670), wait);
            }
            return 0;
        }
        // A new design from a basic one: a slot of the faction's own that it can use, the last unused or the first it made obsolete.
        for (int k = 0; k < 64; k++) {
            int slot = faction * 64 + k;
            struct unit_proto *p = proto_at(slot);
            if ((p->obsolete_factions & mask) && !units_active(faction, slot) && !units_queue(faction, slot)) {
                dw->proto = slot;
                break;
            }
            if (!(p->flags & 1)) dw->proto = slot;
        }
        if (dw->proto < 0x40) {
            game_parse_says(0, proto_at(dw->proto)->name, -1, -1);
            if (alien(faction)) ask(text(0x683624), text(0x683614), wait);
            else ask(text(0x683640), text(0x683634), wait);
            return 0;
        }
    }

    // The design goes into prototype dw->proto, a prototype of the faction's own.
    struct unit_proto *cur = proto_at(dw->proto);
    if ((cur->flags & 1) && !same_parts(dw, cur)) {
        int taken = 0;
        for (int k = 0; k < 64; k++) {
            int slot = faction * 64 + k;
            struct unit_proto *p = proto_at(slot);
            if (!(p->flags & 1)) {
                dw->proto = slot;
                goto make;
            }
            if (!(p->obsolete_factions & mask)) continue;
            uint8_t group = proto_at(dw->proto)->group;
            if (units_active(faction, slot)) continue;
            if (units_queue(faction, slot) == 0) {
                dw->proto = slot;
                taken = 1;
            } else if (!taken && p->group == group) {
                dw->proto = slot;
            }
        }
        if (!taken && units_active(faction, dw->proto) && (proto_at(dw->proto)->flags & 1)) {
            // The design replaces one the faction has units of: it asks before retiring it.
            game_parse_says(0, proto_at(dw->proto)->name, -1, -1);
            game_parse_num(0, units_active(faction, dw->proto));
            int answer = alien(faction) ? ask(text(0x68369c), text(0x68368c), wait) : ask(text(0x6836b8), text(0x6836ac), wait);
            if (!answer) return 0;
            if (*game_net_multiplayer) {
                if (game_diplo_lock(0x32)) return 0;
                game_message_data(0x2415, 0, dw->proto, faction, 0, 0);
                game_net_await_exec(game_net_daemon, 0);
                game_diplo_unlock();
            } else {
                retire_proto(dw->proto, faction);
            }
        }
    }
make:
    make_proto(dw->proto, dw->chassis, dw->weapon, dw->armor, dw->abilities, dw->reactor);
    struct unit_proto *p = proto_at(dw->proto);
    p->flags &= 0xff3f;
    {
        char proposed[0x100];
        if (strlen(dw->name) == 0) {
            name_proto(dw->name, dw->proto, faction, dw->chassis, dw->weapon, dw->armor, dw->abilities, dw->reactor);
            dw->name[31] = 0;
            p->flags &= 0xfffd;
        } else {
            name_proto(proposed, dw->proto, faction, dw->chassis, dw->weapon, dw->armor, dw->abilities, dw->reactor);
            if (strcmp(proposed, dw->name)) p->flags |= 2;
        }
    }
    strcpy(p->name, dw->name);
    game_synch_proto(dw->proto);
    prune_protos(faction, dw->proto, 1);
    return 1;
}

// ---- The buttons ----------------------------------------------------------------------------------------------------------

// The place of prototype `target` in the stack's order, looked for from the stack's first tile on for one turn round; -1 if it is not there.
static int find_place(const struct game_designwin *dw, int target) {
    int count = word(G_SORT_COUNT);
    const int32_t *order = game_at(G_SORT_ORDER);
    for (int i = dw->stack_first; i < dw->stack_first + count; i++) {
        int pos = i % count;
        if (order[pos] == target) return pos;
    }
    return -1;
}

// The faction's prototypes sorted for the stack (proto_sort_2), and the stack moved to show `target` five tiles in, if it is there.
static void show_in_stack(struct game_designwin *dw, int target) {
    game_proto_sort_2(dw->faction);
    int pos = find_place(dw, target);
    if (pos >= 0) dw->stack_first = designwin_stack_center(pos, word(G_SORT_COUNT));
}

// Buttons -2 and 8: the window ends with no design.
static void on_button_close(struct game_designwin *dw) {
    dw->result = 0;
    release_modal(dw);
    game_fx_fade(game_fx, 0x18);
}

static void on_button_done(struct game_designwin *dw) {
    game_fx_fade(game_fx, 0x18);
    int made = designwin_design_it(dw);
    dw->result = made;
    if (made != 0) release_modal(dw);
}

// Case 0 (the button that retires the design): asks first (naming the units, if there are any), then retires it (through the network
// in a network game) and shows the faction's first prototype again.
static void on_button_retire_design(struct game_designwin *dw) {
    int wait = pop_wait();
    int faction = dw->faction;
    game_parse_says(0, proto_at(dw->proto)->name, -1, -1);
    int answer;
    int active = units_active(faction, dw->proto);
    if (alien(faction)) {
        if (active) {
            game_parse_num(0, active);
            answer = ask(text(0x68370c), text(0x6836fc), wait);
        } else {
            answer = ask(text(0x683728), text(0x683718), wait);
        }
    } else {
        if (active) {
            game_parse_num(0, active);
            answer = ask(text(0x683740), text(0x683734), wait);
        } else {
            answer = ask(text(0x683758), text(0x68374c), wait);
        }
    }
    if (!answer) return;
    if (*game_net_multiplayer) {
        if (game_diplo_lock(0x19)) return;
        game_message_data(0x2415, 0, dw->proto, faction, 0, 0);
        game_net_await_exec(game_net_daemon, 0);
        game_diplo_unlock();
    } else {
        retire_proto(dw->proto, faction);
    }
    game_designwin_setup_veh(dw, dw->proto, 0);
    show_in_stack(dw, dw->proto);
    redraw(dw);
}

// Case 1: APPLY. The design made, the prototype shown again, in the stack.
static void on_button_apply(struct game_designwin *dw) {
    dw->result = designwin_design_it(dw);
    game_designwin_setup_veh(dw, dw->proto, 0);
    show_in_stack(dw, dw->proto);
    redraw(dw);
}

// Case 2: the obsolete mark of the prototype toggled (humans, in the game's mode that allows it).
static void on_button_obsolete_flag(struct game_designwin *dw) {
    if (!(*game_state & 0x40)) return;
    dw->result = designwin_design_it(dw);
    game_designwin_setup_veh(dw, dw->proto, 0);
    show_in_stack(dw, dw->proto);
    proto_at(dw->proto)->flags ^= 4;
    redraw(dw);
}

// Case 3: every design of the faction (or of all, if the player says so) that is a copy of nothing is wiped: the faction's own prototypes
// made inactive, and the basic ones' obsolete marks for the faction taken off; the stack goes to the first empty place.
static void on_button_clear(struct game_designwin *dw) {
    if (!(*game_state & 0x40)) return;
    int answer = alien(dw->faction) ? game_popp(*(char **)game_at(G_POP_FILE), text(0x6836d8), 0, text(0x6836c8), 0)
                                    : game_popp(*(char **)game_at(G_POP_FILE), text(0x6836f0), 0, text(0x6836e4), 0);
    if (!answer) return;
    for (int f = 1; f < 8; f++) {
        if (answer < 2 && f != dw->faction) continue;
        for (int k = 0; k < 64; k++) {
            proto_at(k)->obsolete_factions &= (uint8_t)~(1u << f);
            *(uint8_t *)&proto_at(f * 64 + k)->flags &= 0xfe;
        }
        game_clear_bunglist(f);
    }
    game_designwin_setup_veh(dw, 0, 0);
    game_proto_sort_2(dw->faction);
    int pos = find_place(dw, 0);
    if (pos >= 0) dw->stack_first = designwin_stack_center(pos, word(G_SORT_COUNT));
    redraw(dw);
}

// Case 6: the prototype's obsolete mark for the faction turned over (and the stack moved on to the next prototype in its order).
static void on_button_obsolete(struct game_designwin *dw) {
    struct unit_proto *p = proto_at(dw->proto);
    uint8_t mask = (uint8_t)(1u << dw->faction);
    if (p->obsolete_factions & mask) {
        if (p->flags & 8) p->flags |= 0x200;
        proto_at(dw->proto)->flags |= 8;
    } else {
        p->flags &= 0xfdf7;
    }
    p = proto_at(dw->proto);
    p->obsolete_factions ^= mask;
    game_synch_obs(dw->proto);
    int count = word(G_SORT_COUNT);
    const int32_t *order = game_at(G_SORT_ORDER);
    for (int i = dw->stack_first; i < dw->stack_first + count; i++) {
        if (dw->proto == order[i % count]) {
            dw->proto = order[(i + 1) % count];
            break;
        }
    }
    game_designwin_setup_veh(dw, dw->proto, 0);
    int target = dw->proto;
    game_proto_sort_2(dw->faction);
    int pos = find_place(dw, target);
    if (pos >= 0) {
        int old = dw->stack_first;
        dw->stack_first = designwin_stack_center(pos, word(G_SORT_COUNT));
        if (dw->stack_first != old) game_designwin_draw_stack(dw);
    }
    redraw(dw);
}

// Case 7: UPGRADE. A list of the faction's designs the prototype could be replaced by (the network daemon locked while it is made), the
// player picks one (a lone one is taken without asking), the prototype is upgraded to it, and a message says so if it had no units.
static void on_button_upgrade(struct game_designwin *dw, uint8_t *pop) {
    int wait = pop_wait();
    int faction = dw->faction;
    if (game_net_daemon_lock(game_net_daemon, 2, -1, -1, 0, -1, -1)) return;
    *(int32_t *)game_at(G_NET_FLAG) = 0;
    int count = 0, last = 0;
    game_parse_says(0, proto_at(dw->proto)->name, -1, -1);
    game_popup_start(pop, game_pop_file, text(0x683764), -1, 0, 0x40, 0);
    for (int k = 0; k < 64; k++) {
        int id = faction * 64 + k;
        struct unit_proto *p = proto_at(id), *cur = proto_at(dw->proto);
        if (id == dw->proto || !(p->flags & 1)) continue;
        if (p->obsolete_factions & (uint8_t)(1u << faction)) continue;
        if (!designwin_upgrade_fits(cur, p, game_weapons, game_armor)) continue;
        count++;
        game_str_buffer[0] = 0;
        cat(p->name);
        cat(text(0x683774));
        game_say_stats_3(game_str_buffer, id);
        if (!(p->flags & 4) && (proto_at(dw->proto)->flags & 4)) cat(text(0x683778));
        game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, id);
        last = id;
    }
    game_net_daemon_unlock(game_net_daemon);
    if (count == 0) {
        if (alien(faction)) ask(text(0x6837a8), text(0x683798), wait);
        else ask(text(0x6837d8), text(0x6837cc), wait);
        return;
    }
    int choice = count == 1 ? last : game_base_pop_exec_3(pop, 0, wait);
    if (choice < 0) return;
    int unused = units_active(faction, dw->proto) == 0;
    if (upgrade_prototype(faction, choice, dw->proto, 0)) {
        dw->proto = choice;
        game_designwin_setup_veh(dw, choice, 0);
        int target = dw->proto;
        game_proto_sort_2(dw->faction);
        int pos = find_place(dw, target);
        if (pos >= 0) {
            int old = dw->stack_first;
            dw->stack_first = designwin_stack_center(pos, word(G_SORT_COUNT));
            if (dw->stack_first != old) game_designwin_draw_stack(dw);
        }
        redraw(dw);
    }
    if (unused) {
        if (alien(faction)) ask(text(0x6837f4), text(0x6837e4), wait);
        else ask(text(0x68380c), text(0x683800), wait);
    }
}

// A preset button: the game's own design choice for a role (consider_designs, through the block it reads and writes) puts its answer in
// the design; the sound of a design found, or a message that there was none.
static void on_button_preset(struct game_designwin *dw, int id) {
    int wait = pop_wait();
    struct design_suggestion *s = game_design_suggestion;
    s->mode = 1;
    s->plan = designwin_role(id);
    s->weapon = dw->weapon;
    s->armor = dw->armor;
    s->chassis = dw->chassis;
    s->abilities = dw->abilities;
    s->reactor = dw->reactor;
    consider_designs(dw->faction);
    dw->weapon = s->weapon;
    dw->armor = s->armor;
    dw->abilities = s->abilities;
    dw->chassis = s->chassis;
    dw->reactor = s->reactor;
    designwin_refill_slots(dw->ability_slot, dw->abilities);
    if (s->mode > 1) {
        game_fx_play(game_fx, 0x2b);
    } else {
        if (alien(dw->faction)) ask(text(0x683828), text(0x683818), wait);
        else ask(text(0x683840), text(0x683834), wait);
        game_fx_play(game_fx, 0x27);
    }
    s->mode = 0;
    vcall0(dw, DWV_ON_REDRAW);
    update(dw);
}

static void UI_THIS designwin_select_name(struct game_designwin *dw);

// A button was clicked (or a key pressed for one): by the button's id, which is -2 and 8 to close, -1 and 4 DONE, 0 to retire the design,
// 1 APPLY, 2 the obsolete mark for the player's mode, 3 to wipe the designs, 5 to name, 6 to make it obsolete, 7 UPGRADE, 9 to 22 the
// presets, and 23 and 24 the stack's arrows. The popup of the original's frame is made and taken down whatever the button is.
static void UI_THIS designwin_on_button_clicked(struct game_designwin *dw, int id) {
    uint8_t pop[BASE_POP_SIZE] __attribute__((aligned(4)));
    game_popup_ctor(pop);
    tut_reset();
    switch (id) {
    case -2:
    case 8: on_button_close(dw); break;
    case -1:
    case 4: on_button_done(dw); break;
    case 0: on_button_retire_design(dw); break;
    case 1: on_button_apply(dw); break;
    case 2: on_button_obsolete_flag(dw); break;
    case 3: on_button_clear(dw); break;
    case 5: designwin_select_name(dw); break;
    case 6: on_button_obsolete(dw); break;
    case 7: on_button_upgrade(dw, pop); break;
    case DW_BUTTON_PREV:
        dw->stack_first = designwin_stack_step(dw->stack_first, word(G_SORT_COUNT), -1);
        game_designwin_draw_stack(dw);
        break;
    case DW_BUTTON_NEXT:
        dw->stack_first = designwin_stack_step(dw->stack_first, word(G_SORT_COUNT), 1);
        game_designwin_draw_stack(dw);
        break;
    default: on_button_preset(dw, id); break;
    }
    popup_end(pop);
}

// ---- Naming and the abilities' list ----------------------------------------------------------------------------------------

// Asks for a name (up to 31 letters, the present one or, if there is none, the one the game would give the design); an empty answer
// takes the name off the design, a changed one sets it, and either way the prototype's "named" mark goes with it; the vehicle is drawn again.
static void UI_THIS designwin_select_name(struct game_designwin *dw) {
    char buf[0x100];
    strcpy(buf, dw->name);
    if (strlen(buf) == 0) {
        name_proto(buf, dw->proto, dw->faction, dw->chassis, dw->weapon, dw->armor, dw->abilities, dw->reactor);
        proto_at(dw->proto)->flags &= 0xfffd;
    }
    buf[0x1f] = 0;
    if (game_x_pop_ask(text(0x6838f4), 0x1f, buf, 0, 0) != 0) return;
    char *answer = game_at(G_PARSE_BUFFER);
    if (strlen(answer) == 0) {
        dw->name[0] = 0;
        proto_at(dw->proto)->flags &= 0xfffd;
    } else if (strcmp(buf, answer) != 0) {
        strncpy(dw->name, answer, 0x20);
        dw->name[31] = 0;
        proto_at(dw->proto)->flags |= 2;
    }
    game_designwin_draw_vehicle(dw, 0);
    update(dw);
}

// Dead code of the original: the abilities' list for the first and the second box.
static void UI_THIS designwin_select_special_1(struct game_designwin *dw) { designwin_select_special(dw, 0); }
static void UI_THIS designwin_select_special_2(struct game_designwin *dw) { designwin_select_special(dw, 1); }

// The line of an ability in the list: its name, a bracket and its description, the label that begins the cost, and the cost (a number the
// ability's code gives for a negative cost, or the cost itself, with the triad's name if the ability's cost depends on it).
static void ability_line(const struct game_designwin *dw, const struct rules_ability *a) {
    char number[0x80];
    game_str_buffer[0] = 0;
    cat(game_strings_get(game_strings, a->name));
    cat(text(0x682e94));
    cat(game_strings_get(game_strings, a->description));
    cat(text(0x6838c8));
    cat(game_label(0x160 >> 2));
    cat(text(0x682e94));
    int cost = a->cost;
    if (cost >= 0) {
        if (a->flags & 0x400) {
            int triad = game_chassis[dw->chassis].triad;
            sprintf(number, "%d", triad == 0 ? cost + 1 : cost);
            cat(number);
            cat(text(0x682820));
            cat(text(0x682e9c));
            cat(game_strings_get(game_strings, *(char **)game_at(G_TRIADS + 4 * triad)));
            cat(text(0x682e98));
        } else {
            sprintf(number, "%d", cost);
            cat(number);
        }
        return;
    }
    if (cost < -7) return;
    int speed = game_chassis[dw->chassis].speed, weapon_cost = game_weapons[dw->weapon].cost, armor_cost = game_armor[dw->armor].cost;
    sprintf(number, "%d", designwin_ability_cost(cost, speed, weapon_cost, armor_cost));
    cat(number);
    cat(text(0x682820));
    cat(text(0x682e9c));
    switch (cost) {
    case -1: cat(lab(0x1f0)); cat(text(0x6838cc)); cat(lab(0x154)); break;
    case -2: cat(lab(0x1f0)); cat(text(0x6838d0)); break;
    case -3: cat(lab(0x154)); cat(text(0x6838d4)); break;
    case -4: cat(lab(0xb14)); cat(text(0x6838d8)); break;
    case -5: cat(lab(0x1f0)); cat(text(0x6838dc)); cat(lab(0x154)); cat(text(0x6838e0)); break;
    case -6: cat(lab(0x1f0)); cat(text(0x6838e4)); cat(lab(0xb14)); cat(text(0x6838e8)); break;
    case -7: cat(lab(0x154)); cat(text(0x6838ec)); cat(lab(0xb14)); cat(text(0x6838f0)); break;
    }
    cat(text(0x682e98));
}

// A click on a special box: a list of the abilities the design can have (the faction has the tech, the parts allow it, the faction's own
// rules have not given it up, and the other box does not have it) and "none"; the one chosen goes in the box's slot and the abilities are
// made of both slots. A missile chassis has none, the second box wants a tech, and each has a message.
static void UI_THIS designwin_select_special(struct game_designwin *dw, int slot) {
    uint8_t pop[BASE_POP_SIZE] __attribute__((aligned(4)));
    game_popup_ctor(pop);
    int wait = pop_wait();
    int faction = dw->faction;
    int refused = 0;
    if (slot != 0 && !has_tech(second_tech(), faction)) {
        game_parse_say(0, (int)(intptr_t)game_tech[second_tech()].name, -1, -1);
        if (alien(faction)) ask(text(0x68385c), text(0x68384c), wait);
        else ask(text(0x683894), text(0x683888), wait);
        refused = 1;
    } else if (game_chassis[dw->chassis].missile) {
        if (alien(faction)) ask(text(0x683878), text(0x683868), wait);
        else ask(text(0x6838ac), text(0x6838a0), wait);
        refused = 1;
    }
    if (!refused) {
        game_popup_start(pop, game_pop_file, text(0x6838bc), -1, 0, 0x200042, 0);
        game_str_buffer[0] = 0;
        cat(game_label(0x220 >> 2));
        game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, 0x1d);
        for (int i = 0; i < 29; i++) {
            const struct rules_ability *a = &game_abilities[i];
            if (!has_tech(a->preq_tech, faction)) continue;
            if (!abil_cond(i, dw->chassis, dw->weapon, dw->armor)) continue;
            int given_up = 0;
            for (int e = 0; e < 0x29; e++)
                if (bonus_word(faction, e) == 0xf && bonus_word(faction, e + 8) == i) {
                    given_up = 1;
                    break;
                }
            if (given_up) continue;
            int taken = 0;
            for (int k = 0; k < 2; k++)
                if (k != slot && dw->ability_slot[k] == i) taken = 1;
            if (taken) continue;
            ability_line(dw, a);
            game_dialogs_item(pop + POP_DIALOGS, game_str_buffer, i);
        }
        int choice = game_base_pop_exec_3(pop, 0, wait);
        if (choice >= 0) {
            if (choice >= 0x1d) choice = -1;
            dw->ability_slot[slot] = choice;
            dw->abilities = 0;
            for (int k = 0; k < 2; k++)
                if (dw->ability_slot[k] >= 0) dw->abilities |= 1u << dw->ability_slot[k];
            game_designwin_draw_special_2(dw, 0);
            game_designwin_draw_special_1(dw, 0);
            game_designwin_draw_vehicle(dw, 0);
            game_designwin_draw_flash(dw);
            game_designwin_draw_info(dw);
            update(dw);
        }
    }
    popup_end(pop);
}

// ---- The main screen shows or hides the window's interface ------------------------------------------------------------------

// The sub interface is shown: the window drawn, all 25 buttons shown (the first with flag 4), buttons 2 and 3 only in the game's mode
// that has them, and the window slides up over the main screen; or hidden: the buttons hidden and the window slid away.
static void UI_THIS designwin_on_status(void *iface, int shown) {
    struct game_designwin *dw = from_iface(iface);
    if (shown) {
        vcall0(dw, DWV_ON_REDRAW);
        for (int i = 0; i < DW_BUTTONS; i++) UI_VCALL(void(UI_THIS *)(void *, int), &dw->button[i], DWV_SHOW, 4);
        if (*game_state & 0x40) {
            UI_VCALL(void(UI_THIS *)(void *, int), &dw->button[2], DWV_SHOW, 0);
            UI_VCALL(void(UI_THIS *)(void *, int), &dw->button[3], DWV_SHOW, 0);
        } else {
            vcall0(&dw->button[2], DWV_HIDE);
            vcall0(&dw->button[3], DWV_HIDE);
        }
        graphic_win_update_3(main_interface(), 0);
        game_do_all_draws();
        game_wave_play(game_at(0x749c88));
        game_slide_show(dw, 0);
        game_win_show(dw, 3);
    } else {
        for (int i = 0; i < DW_BUTTONS; i++) vcall0(&dw->button[i], DWV_HIDE);
        game_slide_hide(dw, 0);
        game_win_hide(dw);
        game_do_all_draws();
    }
}

// ---- Opening the window ---------------------------------------------------------------------------------------------------

// What the main screen's panels give the window (all by the game's addresses): the stack's panel, the help line's, the numbers panel's,
// the window's own, the arrows' places, and the top of the panel row.
enum {
    PANEL_STACK = 0x7af50c, PANEL_FLASH = 0x7af5a0, PANEL_INFO = 0x7af5c0, PANEL_WINDOW = 0x7af5b0, PANEL_PREV = 0x7af2cc,
    PANEL_NEXT = 0x7af2ec, PANEL_TOP = 0x7af59c, SCREEN_W = 0x9b7b1c, SCREEN_H = 0x9b7b20, BUTTON_COUNTER = 0x9b7b10,
    CAMERA_SCALE = 0x66aa40, LIGHT = 0x687ad8, CONSOLE = 0x9156b0, TEXT_ROLES = 0x68390c, PCX_FILE = 0x683900, TEXT_CAPTIONS = 0x683924,
    TUT_NOTE_TEXT = 0x683934, FONT_BUTTON = 0x7cfe8c, FRAME_BUTTON_A = 0x78d960, FRAME_BUTTON_B = 0x78d9b0, LANGUAGE = 0x9bc054,
    SPRITE_PREV = 0x7d1648, SPRITE_NEXT = 0x7d16cc, MODEL_LIGHT_A = 0x60, MODEL_LIGHT_B = 0x6c, MODEL_BYTE = 0xa4,
};

static const int32_t *panel(uint32_t addr) { return game_at(addr); }

// A FlatButton of the window made (its name, id, rectangle, with the window or the main screen as parent) with its bubble text.
static void make_button(struct game_designwin *dw, int id, char *name, const struct ui_rect *r, void *parent) {
    game_base_button_init(&dw->button[id], name, id, r->left, r->top, r->right - r->left, r->bottom - r->top, parent, 0);
}

// The name text of a window button: a label of the table put in capitals in the game's scratch string.
static char *button_text(int offset) {
    game_str_buffer[0] = 0;
    cat(game_label(offset >> 2));
    (*game_char_upper)(game_str_buffer);
    return game_str_buffer;
}

// The window made: the rectangles worked out from the main screen's panels, the six part boxes as hot spots, the model viewer's camera, the
// view Buffer from its picture, the window's own place, the fourteen preset buttons from the text file, and the nine buttons of the window
// and the stack's two arrows. Answers 1.
static int UI_THIS designwin_init(struct game_designwin *dw) {
    struct game_buffer tmp;
    buffer_ctor(&tmp);
    designwin_close(dw);
    dw->iface_mode = 1;
    *(void **)game_at(DW_CURRENT_IFACE) = &dw->iface_vtable;
    char *face = *(char **)game_at(G_FONT_FACE);
    font_init(&dw->font_small, face, 10, 0);
    dw->font_small.first = 3;
    font_init(&dw->font_mid, face, 12, 1);
    dw->font_mid.first = 5;
    font_init(&dw->font_big, face, 16, 1);
    dw->font_big.first = 4;

    struct designwin_panels l;
    designwin_layout_panels(&l, panel(PANEL_STACK), panel(PANEL_FLASH), panel(PANEL_INFO), panel(PANEL_WINDOW));
    dw->rect_view = l.view;
    for (int i = 0; i < DW_PARTS; i++) dw->rect_part[i] = l.part[i];
    spot_init(&dw->spot_stack, 0x40);
    dw->stack_first = 0;
    dw->rect_stack = l.stack;
    dw->rect_flash = l.flash;
    dw->rect_info = l.info;
    dw->rect_panel = l.panel;
    dw->rect_title = l.title;
    dw->rect_buttons = l.buttons;
    spot_init(&dw->spot_part, 6);
    for (int i = 0; i < DW_PARTS; i++) {
        const struct ui_rect *r = &dw->rect_part[i];
        spot_add(&dw->spot_part, i, i, r->left, r->top, r->right - r->left, r->bottom - r->top);
    }

    // The model viewer: the camera is turned by a fixed angle, and the light is copied in.
    game_model_reset(dw->model);
    dw->model[MODEL_BYTE] = 0;
    float angles[3] = {0, 0, 0}, matrix[16], eye[3];
    uint32_t bits = 0x3f48f5c3;
    memcpy(&angles[2], &bits, 4);
    game_matrix_from_angles(angles, matrix);
    float scale;
    memcpy(&scale, game_at(CAMERA_SCALE), 4);
    matrix[6] = -matrix[6], matrix[7] = -matrix[7], matrix[8] = -matrix[8];
    eye[0] = matrix[6] * scale, eye[1] = matrix[7] * scale, eye[2] = matrix[8] * scale;
    game_model_view(dw->model, eye, matrix);
    game_model_scale(dw->model, 0x3e3851ec);
    memcpy(dw->model + MODEL_LIGHT_B, game_at(LIGHT), 12);
    memcpy(dw->model + MODEL_LIGHT_A, game_at(LIGHT), 12);

    // The view Buffer, and the window made over the main screen's console at the foot of the screen.
    int panel_top = word(PANEL_TOP);
    int view_height = 0x258 - panel_top;
    buffer_load_pcx(&dw->view, text(PCX_FILE), NULL, 10, 0xec);
    void *console = game_at(CONSOLE);
    void *console_win = (uint8_t *)console + ((int32_t *)*(void **)console)[1];
    graphic_win_init(&dw->win, 0, 0, rd(dw, 0x13cec), view_height, NULL, 0x1000000, console_win, NULL, NULL);
    int win_w = rd(dw, 0x4c4), win_h = rd(dw, 0x4c8);
    int x, y;
    designwin_window_pos(&x, &y, word(SCREEN_W), word(SCREEN_H), win_w, win_h, panel_top);
    win_move(&dw->win, x, y);
    buffer_copy(&dw->view, &dw->buf, 0, 0, win_w, -win_h);

    // The fourteen preset buttons, from the text file's section: two columns of seven.
    game_x_text_open(*(char **)game_at(G_POP_FILE), text(TEXT_ROLES));
    int left = dw->rect_buttons.left;
    int width = designwin_preset_width(&dw->rect_buttons);
    *(int32_t *)game_at(BUTTON_COUNTER) = 0;
    for (int column = 0; column < 2; column++) {
        int y_row = dw->rect_buttons.top;
        for (int row = 0; row < 7; row++) {
            game_text_get();
            (*game_char_upper)(*game_text_line);
            int i = word(BUTTON_COUNTER);
            game_base_button_init(&dw->button[DW_BUTTON_FIRST_ROLE + i], *game_text_line, i + DW_BUTTON_FIRST_ROLE, left, y_row, width, 0x15, main_interface(), 0);
            base_button_set_bubble_text(&dw->button[DW_BUTTON_FIRST_ROLE + i].base, lab(0xcec));
            *(int32_t *)game_at(BUTTON_COUNTER) = i + 1;
            y_row += 0x17;
        }
        left += width + 3;
    }
    game_text_close();

    designwin_layout_arrows(&dw->rect_prev, &dw->rect_next, panel(PANEL_PREV), panel(PANEL_NEXT), word(PANEL_FLASH));
    struct ui_rect client = *(struct ui_rect *)((uint8_t *)dw + 0x474);
    designwin_layout_buttons(dw->rect_button, &client);

    // The nine buttons of the window, each with its name (a label in capitals) and its bubble text; the stack's arrows.
    make_button(dw, 1, button_text(0xe58), &dw->rect_button[1], dw);
    base_button_set_bubble_text(&dw->button[1].base, lab(0xe7c));
    make_button(dw, 2, button_text(0x1024), &dw->rect_button[2], dw);
    base_button_set_bubble_text(&dw->button[2].base, lab(0x1028));
    make_button(dw, 0, button_text(0xe74), &dw->rect_button[0], dw);
    base_button_set_bubble_text(&dw->button[0].base, lab(0xe78));
    make_button(dw, 3, button_text(0x1034), &dw->rect_button[3], dw);
    base_button_set_bubble_text(&dw->button[3].base, lab(0x1038));
    make_button(dw, 6, button_text(0xbd0), &dw->rect_button[6], dw);
    base_button_set_bubble_text(&dw->button[6].base, lab(0xc58));
    make_button(dw, 7, button_text(0xbd4), &dw->rect_button[7], dw);
    base_button_set_bubble_text(&dw->button[7].base, lab(0xc5c));
    int own_flag = proto_at(dw->proto)->flags & 0x80;
    game_str_buffer[0] = 0;
    cat(game_strings_get(game_strings, (*game_labels)[own_flag ? 0x66 + 0x1b3 : 0x66]));
    if (word(LANGUAGE) != 2) (*game_char_upper)(game_str_buffer);
    make_button(dw, 8, game_str_buffer, &dw->rect_button[8], dw);
    base_button_set_bubble_text(&dw->button[8].base, lab(proto_at(dw->proto)->flags & 0x80 ? 0xc64 : 0xc60));
    make_button(dw, 4, button_text(0x438), &dw->rect_button[4], dw);
    base_button_set_bubble_text(&dw->button[4].base, lab(0xc50));
    make_button(dw, 5, button_text(0x1f4), &dw->rect_button[5], dw);
    base_button_set_bubble_text(&dw->button[5].base, lab(0xc54));
    make_button(dw, DW_BUTTON_PREV, text(DW_BUTTON_NAME_PREV), &dw->rect_prev, main_interface());
    make_button(dw, DW_BUTTON_NEXT, text(DW_BUTTON_NAME_NEXT), &dw->rect_next, main_interface());

    // All 25 buttons: hidden, the text colour, the frames, the font, and drawn once.
    for (int i = 0; i < DW_BUTTONS; i++) {
        struct game_flat_button *b = &dw->button[i];
        vcall0(b, DWV_HIDE);
        button_set_text_color(&b->base, 0x41, -1, 1, 1);
        b->frame[0] = game_at(FRAME_BUTTON_A);
        b->frame[1] = game_at(FRAME_BUTTON_B);
        b->frame[2] = game_at(FRAME_BUTTON_B);
        buffer_set_font(&b->base.buf, game_at(FONT_BUTTON), NULL, NULL, NULL);
        vcall0(b, DWV_REDRAW);
    }
    struct game_flat_button *prev = &dw->button[DW_BUTTON_PREV], *next = &dw->button[DW_BUTTON_NEXT];
    for (int k = 0; k < 3; k++) prev->pic[k] = game_at(SPRITE_PREV + 0x2c * k);
    vcall0(prev, DWV_REDRAW);
    prev->base.repeat_first = 0x64;
    for (int k = 0; k < 3; k++) next->pic[k] = game_at(SPRITE_NEXT + 0x2c * k);
    vcall0(next, DWV_REDRAW);
    next->base.repeat_first = 0x64;
    buffer_dtor(&tmp);
    return 1;
}

// The window opened for a faction and a prototype (a negative one chooses: -1 the first unused or obsolete slot of the faction's, -2 too but
// without running the modal loop; a negative faction is the one the new tech's designs are made for). The window is made (unless it was left
// up), the design set up and the stack shown at it, the text lines read, the window shown and the timer started, the tutorial's note given,
// and the window run modally until a button releases it; then it is hidden again (or left up if the state word says 2). Answers the
// prototype made or 0.
static int UI_THIS designwin_exec(struct game_designwin *dw, int faction, int proto) {
    struct game_buffer tmp;
    buffer_ctor(&tmp);
    uint32_t *state = game_at(DW_STATE);
    if (*state != 2) designwin_init(dw);
    int no_loop = proto == -2;
    if (proto < 0) {
        int base = faction * 64, id = base;
        for (int k = 0; k < 64; k++, id++) {
            const struct unit_proto *p = proto_raw(id);
            if (!(p->flags & 1)) {
                proto = id;
                break;
            }
            if (p->obsolete_factions & (uint8_t)(1u << (faction & 31))) proto = id;
        }
        if (proto < 0) proto = base;
    }
    dw->proto = proto;
    if (faction < 0) faction = -faction;
    dw->faction = faction;
    enemy_capabilities(faction);
    dw->cost_factor = cost_factor(dw->faction, 1, -1);
    dw->ability_slot[0] = dw->ability_slot[1] = -1;
    game_designwin_setup_veh(dw, proto, 1);
    show_in_stack(dw, proto);
    dw->unused_14210 = 0;
    if (!has_tech(second_tech(), dw->faction)) {
        int used = 0;
        for (int k = 0; k < 2; k++) {
            if (dw->ability_slot[k] < 0) continue;
            used++;
            if (used >= 2) dw->ability_slot[k] = -1;
        }
    }
    game_x_text_open(*(char **)game_at(G_POP_FILE), text(TEXT_CAPTIONS));
    for (int i = 0; i < DW_TEXT_LINES; i++) {
        game_text_get();
        dw->text[i][0] = 0;
        strcat(dw->text[i], *game_text_line);
    }
    game_text_close();
    if (*state == 2) {
        redraw(dw);
    } else {
        UI_VCALL(void(UI_THIS *)(void *, int), dw, DWV_SHOW, 0);
        time_start(&dw->timer, (void *)designwin_timer_function, NULL, 0x28, 5);
    }
    dw->result = 0;
    *(void **)game_at(DW_CURRENT) = dw;
    if (*state == 3) {
        *state = 0;
    } else {
        if (game_tut_check2(0x2000)) {
            int note_x, note_y;
            *(int32_t *)game_at(G_TUT_NOTE_WORD) = 7;
            game_tutwin_des_rect(game_at(DW_TUT_WIN), game_at(G_TUT_NOTE_RECT), &note_x, &note_y);
            void *map = game_map_wins[0];
            void *map_win = map ? (uint8_t *)map + ((int32_t *)*(void **)map)[1] : NULL;
            game_tutwin_note(game_at(DW_TUT_WIN), map_win, text(TUT_NOTE_TEXT), note_x, note_y, NULL, 1, -1, -1);
        }
        if (!no_loop) {
            UI_VCALL(void(UI_THIS *)(void *, int, int, int), dw, DWV_SET_MODAL, 0, pop_wait(), (int)(uintptr_t)main_interface());
            if (*state == 0) {
                vcall0(dw, DWV_HIDE);
                game_do_all_draws();
                *(void **)game_at(DW_CURRENT) = NULL;
                time_stop(&dw->timer);
                *game_time_current = NULL;
                *state = 0;
            } else {
                *state = 2;
            }
        }
    }
    int result = dw->result;
    buffer_dtor(&tmp);
    return result;
}

// design_new_veh, a thunk of the HQ code: the window opened for a faction and a prototype.
static int UI_CDECL designwin_new_veh(int faction, int proto) { return designwin_exec(game_at(DW_BASE), faction, proto); }

// ---- Hooks ------------------------------------------------------------------------------------------------------------------

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)
#define RET8 0xc2, 0x08, 0x00, 0x90, 0x90

// Functions of the logic group and of the lifecycle that are not rebuilt yet carry their entry as a comment: the bytes are the
// original's first whole instructions (six or more), ready to be uncommented with the function that replaces it. The drawing
// group's are in designwin_draw.c.
static const struct hook designwin_hooks[] = {
    UI_HOOK(0x434480, designwin_ctor, SEH_PROLOGUE, 0x68, 0xf4, 0x3f, 0x65, 0x00),
    UI_HOOK(0x4345c0, designwin_stub, 0xc3, 0x90, 0x90, 0x90, 0x90),
    UI_HOOK(0x4345d0, designwin_matches, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x434650, designwin_remember, 0x8a, 0x81, 0xfc, 0x41, 0x01, 0x00),
    UI_HOOK(0x437ba0, designwin_on_mouse_move, PROLOGUE, 0x83, 0xec, 0x08),  // 2 args; clears the bubble, asks spot_part
    UI_HOOK_CALL(0x437be0, designwin_on_mouse_leave, 0xe8, 0x1b, 0x09, 0x1c, 0x00),  // no prologue: begins with a call, which is re-aimed. 2 args; clears the bubble twice
    UI_HOOK(0x437bf0, designwin_design_it, PROLOGUE, 0x81, 0xec, 0x0c, 0x01, 0x00, 0x00),  // answers the new prototype's number or 0
    UI_HOOK(0x438460, designwin_on_button_clicked, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // a local Popup of 0x539c bytes on the stack
    UI_HOOK(0x439670, designwin_bubble_me, PROLOGUE, 0x83, 0xec, 0x10),  // no caller found (dead)
    UI_HOOK(0x4396b0, designwin_bubble_me_2, PROLOGUE, 0x83, 0xec, 0x10),  // no caller found (dead)
    UI_HOOK(0x439700, designwin_on_right_click, PROLOGUE, 0x83, 0xec, 0x18),
    UI_HOOK(0x439960, designwin_on_left_click, PROLOGUE, 0x83, 0xec, 0x08, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x439a20, designwin_on_key_click, PROLOGUE, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x439c00, designwin_check_abil, 0x57, 0x8b, 0xf9, 0x8b, 0x87, 0xfc, 0x41, 0x01, 0x00),
    UI_HOOK(0x439d30, designwin_suggest_abil, PROLOGUE, 0x51, 0x53, 0x56),
    UI_HOOK(0x439eb0, designwin_delete_abil, PROLOGUE, 0x8b, 0x45, 0x08),
    UI_HOOK(0x439f20, designwin_select_chassis, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // a local SelectPartWin, its destructor inlined
    UI_HOOK(0x43a300, designwin_select_weapon, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x43a760, designwin_select_armor, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x43aa00, designwin_select_reactor, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    UI_HOOK(0x43ac70, designwin_select_special, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // the abilities' popup, built on the stack
    UI_HOOK_CALL(0x43be10, designwin_select_special_1, 0x6a, 0x00, 0xe8, 0x59, 0xee, 0xff, 0xff),  // push 0; call select_special (no caller found: dead)
    UI_HOOK_CALL(0x43be20, designwin_select_special_2, 0x6a, 0x01, 0xe8, 0x49, 0xee, 0xff, 0xff),  // (dead)
    UI_HOOK(0x43be30, designwin_select_name, PROLOGUE, 0x83, 0xec, 0x50),
    UI_HOOK(0x43c170, designwin_timer_function, 0x8b, 0x0d, 0x70, 0x39, 0x73, 0x00),
    UI_HOOK(0x43c1a0, designwin_close, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0xbb, 0x19, 0x00, 0x00, 0x00),
    UI_HOOK(0x43c270, designwin_init, SEH_PROLOGUE, 0x68, 0xd0, 0x46, 0x65, 0x00),  // ~990 instructions: the layout, fonts, 25 buttons
    UI_HOOK_CALL(0x43d0c0, designwin_show, 0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xad, 0x1b, 0x00),
    UI_HOOK_CALL(0x43d0f0, designwin_hide, 0x56, 0x8b, 0xf1, 0xe8, 0x98, 0xad, 0x1b, 0x00),
    UI_HOOK(0x43d120, designwin_on_status, PROLOGUE, 0x8b, 0x45, 0x08),  // the sub interface's on_status: shows or hides the buttons and slides the window
    UI_HOOK(0x43d220, designwin_iface_left_click, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK(0x43d290, designwin_iface_right_click, PROLOGUE, 0x83, 0xec, 0x18),
    UI_HOOK(0x43d330, designwin_iface_nothing_2, RET8),
    UI_HOOK(0x43d340, designwin_iface_nothing_2, RET8),
    UI_HOOK(0x43d350, designwin_iface_mouse_move, PROLOGUE, 0x83, 0xec, 0x08),
    UI_HOOK_CALL(0x43d3c0, designwin_iface_mouse_leave, 0x56, 0x8b, 0xf1, 0xe8, 0x38, 0xb1, 0x1b, 0x00),
    UI_HOOK(0x43d400, designwin_iface_nothing_2, RET8),
    UI_HOOK(0x43d410, designwin_iface_nothing_2, RET8),
    UI_HOOK(0x43d420, designwin_iface_nothing_2, RET8),
    UI_HOOK(0x43d430, designwin_iface_button_clicked, PROLOGUE, 0x8b, 0x55, 0x08),
    UI_HOOK(0x43d450, designwin_iface_button_pressed, PROLOGUE, 0x8b, 0x55, 0x08),
    UI_HOOK(0x43d470, designwin_iface_nothing_2, RET8),
    UI_HOOK(0x43d480, designwin_iface_nothing_3, 0xc2, 0x0c, 0x00, 0x90, 0x90),
    UI_HOOK(0x43e960, designwin_shutdown, 0xa1, 0x6c, 0x39, 0x73, 0x00, 0x56),
    UI_HOOK(0x43e9a0, designwin_exec, SEH_PROLOGUE, 0x68, 0x14, 0x47, 0x65, 0x00),  // exec(faction, proto): the modal loop, the tutorial's note
    UI_HOOK(0x43ecb0, designwin_dtor, SEH_PROLOGUE, 0x68, 0x03, 0x3f, 0x65, 0x00),
    UI_HOOK(0x43edb0, designwin_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x43efa0, designwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
    UI_HOOK(0x583cb0, designwin_new_veh, PROLOGUE, 0x8b, 0x45, 0x0c),  // design_new_veh, a thunk of the HQ code
};

struct hook_module designwin_module = {"designwin", designwin_hooks, UI_HOOK_COUNT(designwin_hooks), NULL, NULL, -1};
