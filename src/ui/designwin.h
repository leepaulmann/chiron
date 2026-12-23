// The design workshop's window (DesignWin): the object's layout, the constants of its game data, and the pure helpers of
// designwin.c. See designwin.c for what the window is.
//
// INTERNAL TO THE CLASS: nothing outside src/ui/designwin*.c includes this file. The struct overlays the original's object
// (the global at 0x71f2b0), which the rest of the game reaches by absolute address and a few fields (the rectangles from
// 0xaac, which the tutorial's tour reads). Field names say what a field holds, as far as the code shows; a name that ends in
// a question mark in its comment is a guess from one use.
#pragma once

#include <stdint.h>

#include "../engine/game.h"
#include "../engine/text.h"
#include "ui.h"

// ---- The object ---------------------------------------------------------------------------------------------------------

enum { DW_BUTTONS = 25, DW_PARTS = 6, DW_TEXT_LINES = 16, DW_TEXT_WIDTH = 45, DW_MODEL_SIZE = 0x14d0, DW_NAME_SIZE = 32 };

// The parts of the screen that are hot spots in `spot_part` (their ids, in the order the rectangles lie from 0xaac) and so
// their rectangles' places in rect_part[]. The three of the left column, then the three of the right.
enum { DW_PART_CHASSIS = 0, DW_PART_WEAPON = 1, DW_PART_ARMOR = 2, DW_PART_REACTOR = 3, DW_PART_SPECIAL_1 = 4, DW_PART_SPECIAL_2 = 5 };

struct game_designwin {
    struct game_win win;     // 0x0: a GraphicWin, the Win then its Buffer
    struct game_buffer buf;  // 0x444
    GAME_PAD(0x9cc, 0xa14);
    void **iface_vtable;     // 0xa14: the sub interface, which makes the main screen send its clicks and moves to the window
    int32_t iface_mode;      // 0xa18: 1 once init has run (the base class's field)
    GAME_PAD(0xa1c, 0xa4c);  // the rest of the sub interface's base class: nothing in this class reads it
    struct ui_rect rect_info;     // 0xa4c: the frame of the numbers panel (draw_info), on a panel of the main screen
    GAME_PAD(0xa5c, 0xa6c);
    struct ui_rect rect_title;    // 0xa6c: the title strip of the window's frame (on_redraw draws its text)
    struct ui_rect rect_buttons;  // 0xa7c: where the fourteen design-role buttons lie (init only)
    struct ui_rect rect_panel;    // 0xa8c: the window's framed panel on the main screen (on_redraw)
    struct ui_rect rect_view;     // 0xa9c: the turning 3-D vehicle (draw_vehicle) and the region the timer updates
    struct ui_rect rect_part[DW_PARTS];  // 0xaac: the six part boxes, see DW_PART_*; the tutorial's tour reads them (0x71fd5c on)
    struct ui_rect rect_stack;    // 0xb0c: the strip of prototypes the stack shows (draw_stack)
    struct ui_rect rect_flash;    // 0xb1c: the help line under the picture (draw_flash)
    struct ui_rect rect_text[2];  // 0xb2c: two rectangles draw_vehicle writes (a text's extent: the vehicle's name and its cost?)
    struct ui_rect rect_button[9];  // 0xb4c: where buttons 0 to 8 are (also the places on_redraw frames: buttons 4, 5 and 8)
    GAME_PAD(0xbdc, 0xcbc);       // unreferenced
    struct ui_rect rect_prev;     // 0xcbc: button 23, the stack's "previous" (a rectangle on the main screen's panel)
    struct ui_rect rect_next;     // 0xccc: button 24, the stack's "next"
    int32_t result;               // 0xcdc: what exec answers (the prototype chosen, or 0); init and exec set it
    int32_t hover;                // 0xce0: the hot spot of the stack the mouse is over (set by the sub interface's moves), 0x3f none, -1 closed
    int32_t stack_first;          // 0xce4: the place in the sorted prototype list that the stack's first tile shows
    int32_t frame;                // 0xce8: a counter draw_vehicle counts up, which turns the vehicle's flash
    struct game_flat_button button[DW_BUTTONS];  // 0xcec: see DW_BUTTON_*
    struct game_spot spot_stack;  // 0x12758: the stack's tiles (draw_stack fills it; the iface handlers ask it)
    struct game_spot spot_part;   // 0x12764: the six part boxes (init fills it; the click, the right click and the move ask it)
    float angle;                  // 0x12770: how far the vehicle has turned (draw_vehicle), put to 0 by close
    struct game_time timer;       // 0x12774: the 40 ms timer that turns the vehicle (exec starts it)
    uint8_t model[DW_MODEL_SIZE];  // 0x1279c: the 3-D model viewer (the same class SelectPartWin has)
    struct game_buffer view;      // 0x13c6c: a Buffer of the size of the screen's lower part, that the vehicle is drawn into first
    // The design being made.
    int32_t faction;              // 0x141f4: whose designs these are
    int32_t proto;                // 0x141f8: the prototype being edited: 0 to 63 a basic one (shared by all, drawn from the scratch design), 64 and over a faction's own (faction * 64 + slot)
    int32_t chassis;              // 0x141fc
    int32_t weapon;               // 0x14200
    int32_t armor;                // 0x14204
    int32_t abilities;            // 0x14208: the special abilities, a bit each (29)
    int32_t reactor;              // 0x1420c
    int32_t unused_14210;         // 0x14210: put to 0 by close, setup_veh and exec; nothing reads it
    int32_t cost_factor;          // 0x14214: cost_factor(faction, 1, -1), worked out by exec
    int32_t ability_slot[2];      // 0x14218: the bit numbers of the (up to two) abilities, in order, as the two special boxes show them, -1 none
    char name[DW_NAME_SIZE];      // 0x14220: the design's name
    GAME_PAD(0x14240, 0x14270);
    char text[DW_TEXT_LINES][DW_TEXT_WIDTH];  // 0x14270: the sixteen lines of the file's section 0x683924 that exec reads (draw_vehicle's captions)
    struct font font_small;       // 0x14540: face 0x691b2c, 10 high; its extra (`first`) is 3
    struct font font_mid;         // 0x14568: 12 high, bold; extra 5
    struct font font_big;         // 0x14590: 16 high, bold; extra 4
};
_Static_assert(sizeof(struct game_designwin) == 0x145b8, "layout of the game's DesignWin");
GAME_AT(struct game_designwin, iface_vtable, 0xa14);
GAME_AT(struct game_designwin, iface_mode, 0xa18);
GAME_AT(struct game_designwin, rect_info, 0xa4c);
GAME_AT(struct game_designwin, rect_title, 0xa6c);
GAME_AT(struct game_designwin, rect_buttons, 0xa7c);
GAME_AT(struct game_designwin, rect_panel, 0xa8c);
GAME_AT(struct game_designwin, rect_view, 0xa9c);
GAME_AT(struct game_designwin, rect_part, 0xaac);
GAME_AT(struct game_designwin, rect_stack, 0xb0c);
GAME_AT(struct game_designwin, rect_flash, 0xb1c);
GAME_AT(struct game_designwin, rect_text, 0xb2c);
GAME_AT(struct game_designwin, rect_button, 0xb4c);
GAME_AT(struct game_designwin, rect_prev, 0xcbc);
GAME_AT(struct game_designwin, rect_next, 0xccc);
GAME_AT(struct game_designwin, result, 0xcdc);
GAME_AT(struct game_designwin, hover, 0xce0);
GAME_AT(struct game_designwin, stack_first, 0xce4);
GAME_AT(struct game_designwin, frame, 0xce8);
GAME_AT(struct game_designwin, button, 0xcec);
GAME_AT(struct game_designwin, spot_stack, 0x12758);
GAME_AT(struct game_designwin, spot_part, 0x12764);
GAME_AT(struct game_designwin, angle, 0x12770);
GAME_AT(struct game_designwin, timer, 0x12774);
GAME_AT(struct game_designwin, model, 0x1279c);
GAME_AT(struct game_designwin, view, 0x13c6c);
GAME_AT(struct game_designwin, faction, 0x141f4);
GAME_AT(struct game_designwin, proto, 0x141f8);
GAME_AT(struct game_designwin, chassis, 0x141fc);
GAME_AT(struct game_designwin, weapon, 0x14200);
GAME_AT(struct game_designwin, armor, 0x14204);
GAME_AT(struct game_designwin, abilities, 0x14208);
GAME_AT(struct game_designwin, reactor, 0x1420c);
GAME_AT(struct game_designwin, unused_14210, 0x14210);
GAME_AT(struct game_designwin, cost_factor, 0x14214);
GAME_AT(struct game_designwin, ability_slot, 0x14218);
GAME_AT(struct game_designwin, name, 0x14220);
GAME_AT(struct game_designwin, text, 0x14270);
GAME_AT(struct game_designwin, font_small, 0x14540);
GAME_AT(struct game_designwin, font_mid, 0x14568);
GAME_AT(struct game_designwin, font_big, 0x14590);

// ---- Buttons ----------------------------------------------------------------------------------------------------------
// The 25 FlatButtons are in id order (the id is the index). Their on_button_clicked cases (ids from -2 up) are in the survey.
enum {
    DW_BUTTON_FIRST_ROLE = 9,   // 9 to 22: the fourteen design-role buttons (two columns of seven in rect_buttons): each calls consider_designs with a role
    DW_BUTTON_LAST_ROLE = 22,
    DW_BUTTON_PREV = 23,        // the stack's arrows (rect_prev, rect_next), auto-repeating (the field at 0xa44 of each is 100)
    DW_BUTTON_NEXT = 24,
};

// ---- The class's vtables and slots ----------------------------------------------------------------------------------------
enum {
    DW_VTABLE_WIN = 0x66b148,    // the window's (slots below)
    DW_VTABLE_BUF = 0x66b140,    // the Buffer's: slot 0 is the deleting destructor (operator_delete)
    DW_VTABLE_IFACE = 0x66b0f4,  // the sub interface at 0xa14 (slots below); the constructor first sets the base's, 0x66a6e4
    DW_VTABLE_IFACE_BASE = 0x66a6e4,
};
// The window's slots (byte offsets): the ones the class defines.
enum {
    DWV_SCALAR_DTOR = 0x00, DWV_SHOW = 0x04, DWV_HIDE = 0x08, DWV_ON_REDRAW = 0x30, DWV_ON_MOUSE_MOVE = 0x44, DWV_ON_MOUSE_LEAVE = 0x48,
    DWV_ON_LEFT_CLICK = 0x4c, DWV_ON_RIGHT_CLICK = 0x58, DWV_ON_KEY_CLICK = 0x64, DWV_ON_BUTTON_CLICKED = 0xb0,
    // and the base class's that the class calls
    DWV_SET_MODAL = 0xe4, DWV_RELEASE_MODAL = 0xe8, DWV_REDRAW = 0xf8,
    DWV_BUTTON_CLOSE = 0x168,  // a button's own virtual close (BaseButton's)
};
// The sub interface's slots: 0 on_status, 0xc left click, 0x10 right click, 0x14 left down, 0x1c right down, 0x20 mouse move,
// 0x24 mouse leave, 0x28 selected, 0x2c left double click, 0x30 right double click, 0x34 button clicked, 0x38 button pressed,
// 0x3c button toggled, 0x40 group clicked.

// ---- The game's data the class reads and writes by address -----------------------------------------------------------------
enum {
    DW_BASE = 0x71f2b0,        // the global object
    DW_STATE = 0x73396c,       // the window's state word: 0 closed, 1 set by tech_achieved while a design is made for a new tech (shutdown then
                               // leaves the window alone), 2 exec left the window up (the next exec does not init it again), 3 never set
    DW_CURRENT = 0x733970,     // the window the timer turns (set by exec, cleared by shutdown)
    DW_BUILDING = 0x733974,    // set to 1 while construct_vehicle builds a model, read by construct_weapon
    DW_NAME_NEW_A = 0x733980,  // the three texts setup_veh gives a new design's name when it has none (string constants of the class)
    DW_NAME_NEW_B = 0x733984,
    DW_NAME_NEW_C = 0x733988,
    DW_BUTTON_NAME_PREV = 0x733978,  // the texts (empty) that init gives buttons 23 and 24 (the stack's arrows) as their names
    DW_BUTTON_NAME_NEXT = 0x73397c,
    DW_MAIN_INTERFACE = 0x7ae820,  // the main screen's window; the stack's arrows are buttons of the window with it as the parent
    DW_CURRENT_IFACE = 0x7ae7f4,   // set to the sub interface (0xa14) by init; nothing else reads it
    DW_SCRATCH_PROTO = 63,         // game_protos[63] (faction 0's last slot): the design draw_vehicle shows, written by UNK3 and draw_vehicle
    DW_TUT_WIN = 0x8c6e68,
};

// ---- Pure helpers ----------------------------------------------------------------------------------------------------------
// The five numbers that make a design: the parts the window holds in its fields (chassis, weapon, armor, reactor and the
// abilities bits).
struct designwin_parts {
    int32_t chassis, weapon, armor, reactor;
    int32_t abilities;
};
// Whether a prototype is made of just these parts (the original's UNK2: the parts and the abilities all equal).
int designwin_parts_match(const struct designwin_parts *p, const struct unit_proto *proto);
// Writes the parts into a prototype record (the original's UNK3 on the scratch slot): the four bytes of parts, the abilities,
// and 0xff for the icon, which means none chosen yet.
void designwin_parts_store(const struct designwin_parts *p, struct unit_proto *proto);


// ---- group B helpers ---------------------------------------------------------------------------------------------------------
// Pure arithmetic and decisions of the logic group (designwin.c), kept apart so tests/ui_designwin.c can check them without the game.

// The two ability boxes show the first two abilities of the design, in the order of their bits: both slots are made -1 and each
// ability bit (0 to 28) takes the first free slot (a third ability has none).
void designwin_refill_slots(int32_t slot[2], uint32_t abilities);

// What a key of the window does. `vk` is the key code (the second argument of on_key_click): Return and Escape press the buttons
// DONE (4) and CLOSE (8), Left and Right (and the keypad's 4 and 6) the stack's arrows (23, 24), Page Up and Page Down (keypad 9 and 3)
// move the stack by nine, End (keypad 1) and Home (keypad 7) to its last and first page.
enum { DWK_NONE, DWK_DONE, DWK_CLOSE, DWK_PAGE_BACK, DWK_PAGE_FORWARD, DWK_END, DWK_HOME, DWK_ARROW_PREV, DWK_ARROW_NEXT };
int designwin_key_action(int vk);
// The character (the first argument) of a key: M, O (either case) press button 6, U button 7; others 0.
int designwin_key_char_button(int ch);
// Where the stack's first tile goes for a key, for `count` prototypes in the stack and the stack's present first tile: page back or
// forward (the sum is taken modulo the count, and a negative remainder is made 0), and End (the count less ten, 0 at the least).
int designwin_stack_page(int action, int first, int count);
// Where the stack's first tile goes so that the prototype at place `pos` of the order shows five tiles in (the sum taken modulo the count).
int designwin_stack_center(int pos, int count);
// The stack's arrows wrap: back from the first tile goes to the count itself (one past the last), forward from the last to 0.
int designwin_stack_step(int first, int count, int delta);

// The role consider_designs is asked for by a preset button (ids 9 to 22), or -1 for any other id.
int designwin_role(int id);

// Whether the prototype `p` can replace `cur` in an upgrade, from the numbers of the weapon and armor tables (the original's tests:
// the same chassis, the abilities alike in bit 15, the plans alike or both of a combat kind, no weaker a weapon (a weapon with no
// offense must be the same), and no worse armor, with the weapon's strength to make up for it).
int designwin_upgrade_fits(const struct unit_proto *cur, const struct unit_proto *p, const struct rules_weapon *weapons,
                           const struct rules_armor *armor);

// The number an ability's line shows next to the cost marks, by the ability's cost code (-1 to -7: how many times the weapon outweighs
// the armor in cost (0 to 2), one less than the weapon's cost, one less than the armor's, one less than the chassis's speed, then the
// sums of two of those less two). `speed`, `weapon_cost` and `armor_cost` are the design's parts' numbers.
int designwin_ability_cost(int code, int speed, int weapon_cost, int armor_cost);

// What the chassis chosen does to the weapon (and the armor): a missile chassis takes the armor off, drops a weapon of mode 2 or more, keeps one
// of the three missile weapons (0x10, 0x18 and 0x19) and gives any other the conventional missile's (0x17); any other chassis drops a weapon
// of offense 99 or more and the three missile weapons (0x17 to 0x19). `weapon_mode` and `weapon_offense` are the present weapon's. Answers
// the weapon.
int designwin_chassis_weapon(int missile, int weapon, int weapon_mode, int weapon_offense, int *armor);

// The three nested boxes' layout (init): the rectangles of the main screen's panels the window draws in (from the game's panel
// globals) and the ones it makes of them. `stack`, `flash`, `info` and `panel` are the sources: four numbers each.
struct designwin_panels {
    struct ui_rect view, part[DW_PARTS], stack, flash, info, panel, title, buttons;
};
void designwin_layout_panels(struct designwin_panels *o, const int32_t stack[4], const int32_t flash[4], const int32_t info[4], const int32_t panel[4]);
// The nine buttons' places (APPLY, CANCEL and the rest) from the window's client rectangle.
void designwin_layout_buttons(struct ui_rect out[9], const struct ui_rect *client);
// The stack's two arrows: the previous one is moved right by the distance of the help line's left from its own, plus 8.
void designwin_layout_arrows(struct ui_rect *prev, struct ui_rect *next, const int32_t prev_src[4], const int32_t next_src[4], int flash_left);
// The preset buttons: two columns of seven, each `width` wide (half the room less 3) and 0x15 high, 0x17 apart.
int designwin_preset_width(const struct ui_rect *buttons);
// Where the window sits: centred over the screen's width (less its own, plus 0x20) and its height from the panel's top.
void designwin_window_pos(int *x, int *y, int screen_w, int screen_h, int win_w, int win_h, int panel_top);

// ---- Drawing helpers --------------------------------------------------------------------------------------------------------
// The number a prototype's slot has among its faction's sixty-four, from 1: the original takes the prototype number modulo 64 with
// C's sign (a negative number gives a negative remainder) and adds one.
int designwin_slot_number(int proto);
// The scale (a float's bits) the weapon's model is drawn at, by the weapon's mode: below 3 the small one, 9 (a missile) a smaller,
// any other the middle one.
uint32_t designwin_weapon_scale(int mode);
// The width of one tile of the stack of prototypes: the room between the two arrows (the previous one's right edge and the next one's
// left, each with three pixels of margin) holds ten tiles, two pixels over for the gaps, less two for the frame (the original divides by
// ten with a multiply and a shift).
int designwin_stack_tile_width(int prev_right, int next_left);
// A tile's name is cut at its second space.
void designwin_cut_second_space(char *s);
// Whether the "obsolete" note of a design that copies an obsolete one is shown at this frame: the frame count in twelves, and shown
// on two of every three of those.
int designwin_blink(int frame);
// The size of the picture drawn for a prototype with an icon: from the zoom fraction (the numerator and denominator of the game's
// zoom), 100 and 75 pixels per unit of it, or 187 by 140 when the zoom has no numerator.
void designwin_picture_size(int zoom_num, int zoom_denom, int *width, int *height);

// design_workshop's row unit: `factor` times the 3-D pictures' zoom (zoom_num / zoom_den) when it is above 0, else the font height
// and 16 in sixteenths (toward zero).
int designwin_ws_unit(int zoom_num, int zoom_den, int font_h, int factor);
