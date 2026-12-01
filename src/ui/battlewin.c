// The battle report and odds window, the game's BattleWin: one global object (0x6eeed8) built by a static
// initializer and destroyed by an atexit handler. It is not a GraphicWin: its first dword is a vtable (0x66aa44
// once built, 0x66a6e4 while the constructor runs), and then comes a Time object (0x8) that the window pulses every
// five seconds to hand the screen back, four boxes (0x30 to 0x6f) it draws its frame in, and two copies of the main
// screen's panel rectangles (0x70, 0x90).
//
// Rebuilt as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=battlewin gives the functions back.
// Written here: the life cycle (static initializer, constructor, destructor, atexit handler), init, the timer's
// pulse, stop and the two callbacks the pulse calls, clear, on_status and the interface handlers. NOT written:
// battle_report (0x421b50, 4.3 KB, called by the status panel's battle entry), which stays with the original; it
// reads the fields set up here.
//
// A function is hooked once a planted wrong value in it changed a snap of battlewin.scene or battlewin_iface.scene:
// on_status (the slide left up on closing: pixels at "closed"), on_iface_left_down (the turn ended whatever the spot
// list answers: pixels from "down-nothing") and the six no-op handlers (one function: a word of the object counted up,
// bw_obj at "noops"), besides the earlier ones (constructor, init, clear, pulse and stop). Written but NOT hooked:
// - the timer's callback (both entries), on_iface_button_clicked and on_iface_group_clicked: each first hands the
//   main interface's sub interface back (release_iface_mode), but in the scenes the battle window's mode is never on
//   the stack when they run (set_iface_mode does not push mode 10 over another mode), so the release does nothing,
//   and a plant that left it out (or passed the button's id plus one) changed no snap, even with the stack's top and
//   owner words in the state and the report opened again just before;
// - the destructor and the atexit handler, which run as the game exits, after a scene's last snap.
//
// The object keeps the original's layout. The Buffer that init builds and closes on its own stack is never
// used; it is still built and closed, since both are calls with effects.
//
// Differences from the original that can't be seen: the exception frames are not reproduced.
// Differences from OpenSMACX/Thinker: Thinker names the static initializer "atexit_dtor" and the atexit handler
// "dynamic_init"; the names here follow what the code does.
#include "battlewin.h"

#include <stddef.h>
#include <stdint.h>

#include "../engine/bufobj.h"
#include "../engine/game.h"
#include "../engine/strlist.h"
#include "../engine/win.h"

enum { VTABLE_BASE = 0x66a6e4, VTABLE = 0x66aa44 };

struct game_battlewin {
    void *vtable;            // 0x0
    int32_t iface_id;        // 0x4: the sub interface's id, 10
    struct game_time timer;  // 0x8
    struct ui_rect box[4];   // 0x30: first half of b, second half of b, first half of a, second half of a
    struct ui_rect panel_a;  // 0x70: a copy of the main screen's panel rectangle at 0x7af5a0
    GAME_PAD(0x80, 0x90);
    struct ui_rect panel_b;  // 0x90: a copy of the one at 0x7af5e0
};
GAME_AT(struct game_battlewin, iface_id, 0x4);
GAME_AT(struct game_battlewin, timer, 0x8);
GAME_AT(struct game_battlewin, box, 0x30);
GAME_AT(struct game_battlewin, panel_a, 0x70);
GAME_AT(struct game_battlewin, panel_b, 0x90);
_Static_assert(sizeof(struct game_battlewin) == 0xa0, "size of BattleWin as far as it is used here");

enum {
    PANEL_A = 0x7af5a0,
    PANEL_B = 0x7af5e0,
    PANEL_WORD = 0x7af5b0,  // a word of the panel table, read as the clip's width
    MAIN_BUFFER = 0x7aec64,
    MAIN_BUFFER_FIELD = 0x7aece8,
    FRAME_BOX = 0x78d528,
    CURRENT_BATTLE_WIN = 0x7ae818,  // the global that init sets to the window
    SPOT_LIST = 0x7d3854,
    BASE_INFC = 0x7af234,
    // The four windows the report covers, shown by on_status(0) and hidden by on_status(1).
    WIN_A = 0x7b1804,
    WIN_B = 0x7b2350,
    WIN_C = 0x7b39e8,
    WIN_D = 0x7b4534,
};

// ---- Pure part ---------------------------------------------------------------------------------------------

int battlewin_half(int w) {
    int v = w + 3;
    return (v - (v >> 31)) >> 1;  // cdq; sub eax, edx; sar eax, 1: rounds toward zero
}

void battlewin_boxes_make(const struct ui_rect *a, const struct ui_rect *b, struct battlewin_boxes *out) {
    int l = b->left + 4, t = b->top + 4, r = b->right - 4, bt = b->bottom - 4;
    int mid = battlewin_half(r - l) + l - 3;
    out->first_half_b = (struct ui_rect){l, t, mid, bt};
    int d = mid - l + 3;
    out->second_half_b = (struct ui_rect){l + d, t, mid + d, bt};
    l = a->left + 4;
    t = a->top + 4;
    r = a->right - 4;
    bt = a->bottom - 4;
    mid = battlewin_half(r - l) + l - 3;
    out->first_half_a = (struct ui_rect){l, t, mid, bt};
    out->second_half_a = (struct ui_rect){mid + 3, t, a->right - 4, bt};
}

static void *obj(uint32_t addr) { return game_at(addr); }

// ---- Life cycle ----------------------------------------------------------------------------------------------

static void *UI_THIS battlewin_ctor(struct game_battlewin *bw) {
    bw->vtable = (void *)(uintptr_t)VTABLE_BASE;
    time_ctor(&bw->timer);
    bw->vtable = (void *)(uintptr_t)VTABLE;
    return bw;
}

static void UI_THIS battlewin_dtor(struct game_battlewin *bw) { time_dtor(&bw->timer); }

// The atexit handler (the original's is a jump to the destructor with the object in ecx).
static __attribute__((unused)) void UI_CDECL battlewin_atexit(void) { battlewin_dtor(game_battle_win); }

// The static initializer: builds the object, then registers the handler that destroys it at exit.
static void UI_CDECL battlewin_static_init(void) {
    battlewin_ctor(game_battle_win);
    game_crt_atexit((void (*)(void))game_at(0x4219d0));
}

// Lays the window out from the main screen's panels and makes itself the current battle window.
static void UI_THIS battlewin_init(struct game_battlewin *bw) {
    struct game_buffer scratch;
    buffer_ctor(&scratch);
    const struct ui_rect *a = obj(PANEL_A), *b = obj(PANEL_B);
    bw->panel_a = *a;
    bw->panel_b = *b;
    struct battlewin_boxes boxes;
    battlewin_boxes_make(a, b, &boxes);
    bw->box[0] = boxes.first_half_b;
    bw->box[1] = boxes.second_half_b;
    bw->box[2] = boxes.first_half_a;
    bw->box[3] = boxes.second_half_a;
    bw->iface_id = 10;
    *(struct game_battlewin **)game_at(CURRENT_BATTLE_WIN) = bw;
    buffer_dtor(&scratch);
}

// ---- The timer -----------------------------------------------------------------------------------------------

// What the timer calls (the daemon and its twin both: hand the screen back).
static __attribute__((unused)) void UI_CDECL battlewin_timer_callback(void) { game_release_iface_mode(game_battle_win); }

static void UI_THIS battlewin_pulse_timer(struct game_battlewin *bw) {
    time_pulse(&bw->timer, game_at(0x422ec0), NULL, 0x1388, 5);
}

static void UI_THIS battlewin_stop_timer(struct game_battlewin *bw) { time_stop(&bw->timer); }

// ---- Drawing and showing -------------------------------------------------------------------------------------

// Draws the frame in each of the four boxes and brings the interface up to date.
static void UI_THIS battlewin_clear(struct game_battlewin *bw) {
    struct game_buffer *buf = obj(MAIN_BUFFER);
    for (int i = 0; i < 4; i++) buffer_box_sprite(buf, (const int32_t *)&bw->box[i], obj(FRAME_BOX));
    game_main_interface_redraw_complete(game_main_interface);
    graphic_win_soft_update_2(game_main_interface);
}

// A window's own virtuals: slot 4 takes an argument, slot 8 none.
static void vslot4(uint32_t addr, int arg) { UI_VCALL(void(UI_THIS *)(void *, int), obj(addr), 4, arg); }
static void vslot8(uint32_t addr) { UI_VCALL(void(UI_THIS *)(void *), obj(addr), 8); }

// Opens (nonzero) or closes the report: the four windows over the map are told, and the slide and alert follow.
static void UI_THIS battlewin_on_status(struct game_battlewin *bw, int open) {
    (void)bw;
    if (open) {
        buffer_set_clip_2(obj(MAIN_BUFFER), 0, 0, *(int32_t *)game_at(PANEL_WORD), -*(int32_t *)game_at(MAIN_BUFFER_FIELD));
        game_main_interface_restore_back(game_main_interface, 0);
        vslot4(WIN_A, 0);
        vslot4(WIN_B, 0);
        vslot4(WIN_C, 0);
        vslot4(WIN_D, 0);
        game_slide_show(NULL, 2);
        game_main_interface_set_alert(game_main_interface, 1);
        game_main_interface_set_date(game_main_interface, 0);
        graphic_win_soft_update_2(game_main_interface);
        return;
    }
    vslot8(WIN_C);
    vslot8(WIN_D);
    vslot8(WIN_A);
    vslot8(WIN_B);
    game_main_interface_set_alert(game_main_interface, 0);
    game_slide_hide(NULL, 2);
}

// ---- The interface handlers ----------------------------------------------------------------------------------

static __attribute__((unused)) void UI_THIS battlewin_on_iface_button_clicked(struct game_battlewin *bw, int id) {
    game_release_iface_mode(bw);
    game_main_interface_on_iface_button_clicked(obj(BASE_INFC), id);
}

static __attribute__((unused)) void UI_THIS battlewin_on_iface_group_clicked(struct game_battlewin *bw, int group, int a, int b) {
    if (group != 1) return;
    game_release_iface_mode(bw);
    game_main_interface_on_iface_group_clicked(obj(BASE_INFC), 1, a, b);
}

static void UI_THIS battlewin_noop(struct game_battlewin *bw, int a, int b) { (void)bw, (void)a, (void)b; }

// A button going down: asks the spot list what is under the point; when that is found and the second argument
// (which the call is given the address of, and may overwrite) reads 5, the player's turn ends.
static void UI_THIS battlewin_on_iface_left_down(struct game_battlewin *bw, int x, int y) {
    (void)bw;
    int r = game_spot_check(obj(SPOT_LIST), x, y, &y, NULL);
    if (r != -1 && y == 5) game_console_end_my_turn(game_console);
}

// ---- Hook table ----------------------------------------------------------------------------------------------

static const struct hook battlewin_hooks[] = {
    UI_HOOK(0x4219b0, battlewin_static_init, 0xb9, 0xd8, 0xee, 0x6e, 0x00),  // mov ecx, BattleWin; call ctor
    // NOT HOOKED (see the header): UI_HOOK(0x4219d0, battlewin_atexit, 0xb9, 0xd8, 0xee, 0x6e, 0x00),       // mov ecx, BattleWin; jmp dtor
    UI_HOOK(0x4219e0, battlewin_init, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x88, 0x05, 0x00, 0x00),  // sub esp, 0x588
    UI_HOOK(0x421b20, battlewin_pulse_timer, 0x6a, 0x05, 0x68, 0x88, 0x13, 0x00, 0x00),
    UI_HOOK_CALL(0x421b40, battlewin_stop_timer, 0x83, 0xc1, 0x08, 0xe9, 0xe8, 0x4b, 0x1f, 0x00),  // add ecx, 8; jmp Time_stop
    UI_HOOK(0x422c50, battlewin_clear, 0x56, 0x8b, 0xf1, 0x68, 0x28, 0xd5, 0x78, 0x00),
    UI_HOOK(0x422cc0, battlewin_on_status, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    // NOT HOOKED (see the header): UI_HOOK(0x422dc0, battlewin_on_iface_button_clicked, 0x55, 0x8b, 0xec, 0xe8, 0xb8, 0xa5, 0x03, 0x00),
    // NOT HOOKED (see the header): UI_HOOK(0x422de0, battlewin_on_iface_group_clicked, 0x55, 0x8b, 0xec, 0x83, 0x7d, 0x08, 0x01),
    UI_HOOK(0x422e10, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_left_click: ret 8
    UI_HOOK(0x422e20, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_right_click
    UI_HOOK(0x422e30, battlewin_on_iface_left_down, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x0c),
    UI_HOOK(0x422e70, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_right_down
    UI_HOOK(0x422e80, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_mouse_move
    UI_HOOK(0x422e90, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_mouse_leave
    UI_HOOK(0x422ea0, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_selected
    // NOT HOOKED (see the header): UI_HOOK(0x422eb0, battlewin_timer_callback, 0xb9, 0xd8, 0xee, 0x6e, 0x00),  // the daemon: mov ecx, BattleWin; jmp
    // NOT HOOKED (see the header): UI_HOOK(0x422ec0, battlewin_timer_callback, 0xb9, 0xd8, 0xee, 0x6e, 0x00),
    // NOT HOOKED (see the header): UI_HOOK_CALL(0x422ed0, battlewin_dtor, 0x83, 0xc1, 0x08, 0xe9, 0x28, 0x33, 0x1f, 0x00),  // add ecx, 8; jmp Time_dtor
    UI_HOOK(0x422ee0, battlewin_ctor, 0x56, 0x8b, 0xf1, 0x8d, 0x4e, 0x08),
    // 0x421b50 battle_report: left with the original.
};

struct hook_module battlewin_module = {"battlewin", battlewin_hooks, UI_HOOK_COUNT(battlewin_hooks), NULL, NULL, -1};
