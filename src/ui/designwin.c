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
// THIS FILE IS PHASE 1 OF THE REBUILD. It holds the life cycle (constructor, destructor, close, shutdown), show and hide, the
// sub interface's handlers, the timer and three small functions nothing calls. Every other function of the class is left to the
// original, and its entry in designwin_hooks below is commented out with the bytes to hook it by, ready for phase 2. The drawing
// group (draw_*, on_redraw, the stack, setup_veh) goes in designwin_draw.c; until they are merged it is a module of its own
// (designwin_draw), and CHIRON_SKIP=designwin,designwin_draw gives the whole class back.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the buttons' vector constructor and
// destructor are loops. The sub interface's button_clicked and button_pressed answer what the window's on_button_clicked leaves in
// eax (nothing the caller reads); here they answer nothing, and button_pressed answers 0 as the original's does.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own where Thinker's
// do not fit.
#include "designwin.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/button.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"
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
    // UI_HOOK(0x437ba0, designwin_on_mouse_move, PROLOGUE, 0x83, 0xec, 0x08),  // 2 args; clears the bubble, asks spot_part
    // UI_HOOK_CALL(0x437be0, designwin_on_mouse_leave, 0xe8, 0x1b, 0x09, 0x1c, 0x00),  // no prologue: begins with a call, which is re-aimed. 2 args; clears the bubble twice
    // UI_HOOK(0x437bf0, designwin_design_it, PROLOGUE, 0x81, 0xec, 0x0c, 0x01, 0x00, 0x00),  // answers the new prototype's number or 0
    // UI_HOOK(0x438460, designwin_on_button_clicked, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // a local Popup of 0x539c bytes on the stack
    // UI_HOOK(0x439670, designwin_bubble_me, PROLOGUE, 0x83, 0xec, 0x10),  // no caller found (dead)
    // UI_HOOK(0x4396b0, designwin_bubble_me_2, PROLOGUE, 0x83, 0xec, 0x10),  // no caller found (dead)
    // UI_HOOK(0x439700, designwin_on_right_click, PROLOGUE, 0x83, 0xec, 0x18),
    // UI_HOOK(0x439960, designwin_on_left_click, PROLOGUE, 0x83, 0xec, 0x08, 0x56, 0x8b, 0xf1),
    // UI_HOOK(0x439a20, designwin_on_key_click, PROLOGUE, 0x56, 0x8b, 0xf1),
    // UI_HOOK(0x439c00, designwin_check_abil, 0x57, 0x8b, 0xf9, 0x8b, 0x87, 0xfc, 0x41, 0x01, 0x00),
    // UI_HOOK(0x439d30, designwin_suggest_abil, PROLOGUE, 0x51, 0x53, 0x56),
    // UI_HOOK(0x439eb0, designwin_delete_abil, PROLOGUE, 0x8b, 0x45, 0x08),
    // UI_HOOK(0x439f20, designwin_select_chassis, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // a local SelectPartWin, its destructor inlined
    // UI_HOOK(0x43a300, designwin_select_weapon, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    // UI_HOOK(0x43a760, designwin_select_armor, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    // UI_HOOK(0x43aa00, designwin_select_reactor, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),
    // UI_HOOK(0x43ac70, designwin_select_special, PROLOGUE, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // the abilities' popup, built on the stack
    // UI_HOOK_CALL(0x43be10, designwin_select_special_1, 0x6a, 0x00, 0xe8, 0x59, 0xee, 0xff, 0xff),  // push 0; call select_special (no caller found: dead)
    // UI_HOOK_CALL(0x43be20, designwin_select_special_2, 0x6a, 0x01, 0xe8, 0x49, 0xee, 0xff, 0xff),  // (dead)
    // UI_HOOK(0x43be30, designwin_select_name, PROLOGUE, 0x83, 0xec, 0x50),
    UI_HOOK(0x43c170, designwin_timer_function, 0x8b, 0x0d, 0x70, 0x39, 0x73, 0x00),
    UI_HOOK(0x43c1a0, designwin_close, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0xbb, 0x19, 0x00, 0x00, 0x00),
    // UI_HOOK(0x43c270, designwin_init, SEH_PROLOGUE, 0x68, 0xd0, 0x46, 0x65, 0x00),  // ~990 instructions: the layout, fonts, 25 buttons
    UI_HOOK_CALL(0x43d0c0, designwin_show, 0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xad, 0x1b, 0x00),
    UI_HOOK_CALL(0x43d0f0, designwin_hide, 0x56, 0x8b, 0xf1, 0xe8, 0x98, 0xad, 0x1b, 0x00),
    // UI_HOOK(0x43d120, designwin_on_status, PROLOGUE, 0x8b, 0x45, 0x08),  // the sub interface's on_status: shows or hides the buttons and slides the window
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
    // UI_HOOK(0x43e9a0, designwin_exec, SEH_PROLOGUE, 0x68, 0x14, 0x47, 0x65, 0x00),  // exec(faction, proto): the modal loop, the tutorial's note
    UI_HOOK(0x43ecb0, designwin_dtor, SEH_PROLOGUE, 0x68, 0x03, 0x3f, 0x65, 0x00),
    UI_HOOK(0x43edb0, designwin_scalar_dtor, PROLOGUE, 0x56, 0x8b, 0xf1),
    UI_HOOK(0x43efa0, designwin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00),
};

struct hook_module designwin_module = {"designwin", designwin_hooks, UI_HOOK_COUNT(designwin_hooks), NULL, NULL, -1};
