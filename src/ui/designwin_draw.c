// The design workshop window's drawing group (DesignWin, see designwin.c and designwin.h): the numbers panel, the six part boxes,
// the turning vehicle, the stack of prototypes, the help line, the window's redraw, and the functions that build the model or set
// up a prototype for them. They are the class's functions that put pixels in the window or its Buffer; the rest of the class (the
// life cycle, the input, choosing parts and abilities, making the design, init and exec) is in designwin.c.
//
// PHASE 1: nothing here is rebuilt yet. The table below has an entry for each function of the group, commented out, with the bytes to
// hook it by (the original's first whole instructions); phase 2 writes the functions and uncomments the entries. The file is a
// module of its own (designwin_draw) until the two files are merged, when designwin.c folds this array into its own; CHIRON_SKIP=
// designwin_draw leaves the group with the original.
//
// What the group calls: the toolkit directly (Buffer, text, font, sprite, window functions), vehdraw_construct_* and the unit drawing
// (veh_fake, veh_draw) through game.h, and the logic group's check_abil through game_designwin_check_abil. The logic group calls
// the group's functions through game_designwin_* (game.h), so they reach the original or a hook as the table says.
#include "designwin.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/text.h"
#include "../engine/win.h"

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)

// The group, with its instruction counts (from the disassembly, up to the next function): draw_info 378, draw_chassis 296,
// draw_weapon 374, draw_armor 332, draw_reactor 255, draw_special_1 216, draw_special_2 216, draw_vehicle 1787, on_redraw 169,
// center_stack 53, draw_stack 643, draw_flash 544, setup_veh 355, construct_vehicle 92 and the four construct_* that nothing calls
// (16, 26, 28, 28): about 5800.
const struct hook designwin_draw_hooks[] = {
    // UI_HOOK(0x4346a0, designwin_draw_info, SEH_PROLOGUE, 0x68, 0x06, 0x40, 0x65, 0x00),  // thiscall, no args
    // UI_HOOK(0x434bc0, designwin_draw_chassis, PROLOGUE, 0x83, 0xec, 0x74),  // 1 arg (a flag: 0)
    // UI_HOOK(0x434f40, designwin_draw_weapon, PROLOGUE, 0x83, 0xec, 0x74),
    // UI_HOOK(0x435400, designwin_draw_armor, PROLOGUE, 0x83, 0xec, 0x74),
    // UI_HOOK(0x435800, designwin_draw_reactor, PROLOGUE, 0x83, 0xec, 0x70),
    // UI_HOOK(0x435b30, designwin_draw_special_1, PROLOGUE, 0x83, 0xec, 0x20),
    // UI_HOOK(0x435de0, designwin_draw_special_2, PROLOGUE, 0x83, 0xec, 0x20),
    // UI_HOOK(0x436090, designwin_draw_vehicle, PROLOGUE, 0x81, 0xec, 0x90, 0x01, 0x00, 0x00),  // 1 arg; the largest function (1787 instructions)
    // UI_HOOK(0x4379a0, designwin_on_redraw, PROLOGUE, 0x83, 0xec, 0x10),  // vtable slot 0x30; no args
    // UI_HOOK(0x43bf50, designwin_construct_vehicle, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xc9),  // only draw_vehicle calls it
    // UI_HOOK(0x43c070, designwin_construct_chassis, 0x8b, 0x91, 0x0c, 0x42, 0x01, 0x00),  // the four construct_* have no caller (dead)
    // UI_HOOK(0x43c0a0, designwin_construct_weapon, 0x8b, 0x81, 0x00, 0x42, 0x01, 0x00),
    // UI_HOOK(0x43c0f0, designwin_construct_armor, PROLOGUE, 0x8b, 0x55, 0x08),  // 1 arg
    // UI_HOOK(0x43c130, designwin_construct_reactor, 0x8b, 0x91, 0x08, 0x42, 0x01, 0x00),
    // UI_HOOK(0x43d490, designwin_center_stack, PROLOGUE, 0x53, 0x56, 0x57),  // 2 args; no caller found (dead)
    // UI_HOOK(0x43d510, designwin_draw_stack, SEH_PROLOGUE, 0x68, 0xe2, 0x46, 0x65, 0x00),
    // UI_HOOK(0x43dd50, designwin_draw_flash, SEH_PROLOGUE, 0x68, 0xff, 0x46, 0x65, 0x00),
    // UI_HOOK(0x43e490, designwin_setup_veh, PROLOGUE, 0x83, 0xec, 0x54),  // 2 args (prototype, flag)
};
const int designwin_draw_hook_count = UI_HOOK_COUNT(designwin_draw_hooks);

struct hook_module designwin_draw_module = {"designwin_draw", designwin_draw_hooks, UI_HOOK_COUNT(designwin_draw_hooks), NULL, NULL, -1};
