// The design workshop window's drawing group (DesignWin, see designwin.c and designwin.h): the numbers panel, the six part boxes,
// the turning vehicle, the stack of prototypes, the help line, the window's redraw, and the functions that build the model or set
// up a prototype for them. They are the class's functions that put pixels in the window or its Buffer; the rest of the class (the
// life cycle, the input, choosing parts and abilities, making the design, init and exec) is in designwin.c.
//
// Rebuilt exactly from the original (PHASE 2, group A): every function below draws what the original draws, in its order, with the
// same calls to the toolkit, and writes the same fields; the table at the end hooks them, and the file is a module of its own
// (designwin_draw) until it is merged with designwin.c, when designwin.c folds this array into its own; CHIRON_SKIP=designwin_draw
// leaves the group with the original. There is no shadow check (UI_HOOK): the scenes (tests/scenes/designwin_draw_*.scene) are the
// check. Differences from the original that can't be seen: the exception frames of draw_info, draw_stack and draw_flash are not
// reproduced; the original's tests of the scratch string's address (never null) are dropped; a font made in a function is closed at its
// end as the original does. The notes in the functions say where the original does something odd that is kept (strings cut at a
// fixed place, a hot spot added twice for a tile).
//
// What the group calls: the toolkit directly (Buffer, text, font, sprite, window functions), vehdraw_construct_* and the unit drawing
// (veh_fake, veh_draw) through game.h, and the logic group's check_abil through game_designwin_check_abil. The logic group calls
// the group's functions through game_designwin_* (game.h), so they reach the original or a hook as the table says.
#include "designwin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufobj.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/tech.h"
#include "../engine/text.h"
#include "../engine/veh.h"
#include "../engine/win.h"
#include "selpart.h"

// ---- Helpers over the object and the game's data ---------------------------------------------------------------------------

// The game's data the group reads by address.
enum {
    MAIN_BUFFER = 0x7aec64,  // the main screen's Buffer (the window sits over it: the panels draw into it, then the screen asks for a soft update)
    MAIN_WIN = 0x7ae820,     // the main screen's window
    FONT_FACE = 0x691b2c,    // char *: the name of the face of the fonts
    FRAME_PANEL = 0x78d5a0,  // the frame the numbers panel starts with
    FRAME_CELL = 0x78d528,   // the plain cell frame (selpart.c draws a cell with the same one)
    COLOR_TITLE = 0x8c6dcc,  // two words each: the colours of a title, of a name and of a figure
    COLOR_NAME = 0x8c6dd4,
    COLOR_FIGURE = 0x8c6ddc,
    TEXT_SPACE = 0x682820,   // the one-space text between a label and its figure
    TRIAD_NAMES = 0x94f1a8,  // char *[3]: land, sea, air
    MAP_OWNER = 0x939284,    // the faction whose map the player sees (the armor and reactor models are built for it)
    SPECIAL_FOOTER = 0x6eef7c,  // the data the special armor's model is drawn with
    ZOOM_NUM = 0x691e6c,       // the 3-D picture's zoom as a fraction (the picture drawn for a prototype with an icon is sized by it)
    ZOOM_DENOM = 0x691e70,
    ANGLE_STEP = 0x66b420,     // a float: how far the vehicle turns between two draws
    RULES_MOVE = 0x949738,     // the rules' move unit (the speed shown is the vehicle's speed over it)
    COLOR_NAME_BIG = 0x8c6d8c,  // the readout's colours (word pairs)
    COLOR_COST_A = 0x8c6d94,
    COLOR_COST_B = 0x8c6d9c,
    COLOR_WARN = 0x8c6d14,
    COLOR_NEW_A = 0x8c6dac,
    COLOR_NEW_B = 0x8c6da4,
    COLOR_LINE = 0x8c6db4,
    COLOR_COLUMN_A = 0x8c6dbc,
    COLOR_COLUMN_B = 0x8c6dc4,
    COLOR_FLASH_NAME = 0x8c6ca4,   // the help line's colours: the name's, then the strengths'
    COLOR_FLASH_STATS = 0x8c6b94,
    STACK_TILE = 0x78d6b0,   // the Buffer (a pointer here) the stack's strip is tiled with
    FRAME_TITLE = 0x78d618,  // the frame of the title strip
    TITLE_FONT = 0x7cfe8c,   // the font object (a global) the window's title is written in
    SORTED_COUNT = 0x945b40,  // proto_sort_2's answer: how many prototypes, then their numbers (an int each)
    SORTED_LIST = 0x945b44,
    DW_MODEL_FLAG = 0x13cc,  // the model viewer's "drawn" flag (selpart.c clears it for every part too)
};

static char *text(uint32_t addr) { return game_at(addr); }
static char *lab(int offset) { return game_label(offset >> 2); }
static struct game_buffer *main_buffer(void) { return game_at(MAIN_BUFFER); }
static void *main_win(void) { return game_at(MAIN_WIN); }
static const struct game_box_frame *frame_at(uint32_t addr) { return game_at(addr); }
static struct designwin_parts parts_of(const struct game_designwin *dw) {
    return (struct designwin_parts){dw->chassis, dw->weapon, dw->armor, dw->reactor, dw->abilities};
}

// The shared scratch string: put a text in it, or add one.
static void put(const char *s) {
    game_str_buffer[0] = 0;
    strcat(game_str_buffer, s);
}
static void add(const char *s) { strcat(game_str_buffer, s); }
static void add_number(int value) {
    char tmp[0x40];
    sprintf(tmp, "%d", value);
    strcat(game_str_buffer, tmp);
}
// The label for an obsolete design, its slot number in brackets: "label (n)" with the game's own brackets.
static void add_label_number(int id) {
    add(lab(0xe40));
    add(text(TEXT_SPACE));
    add(text(0x682e9c));
    add_number(designwin_slot_number(id));
    add(text(0x682e98));
}
// Writes the scratch string centred in a rectangle (the original's test of the buffer's address, which is never null, is dropped).
static void write_centred(struct game_buffer *b, const struct ui_rect *r) { buffer_write_cent_l_7(b, game_str_buffer, &r->left, strlen(game_str_buffer)); }

// ---- Pure helpers ----------------------------------------------------------------------------------------------------------

int designwin_slot_number(int proto) { return proto % 64 + 1; }

uint32_t designwin_weapon_scale(int mode) {
    if (mode < 3) return 0x3e19999a;
    if (mode == 9) return 0x3d75c28f;
    return 0x3da3d70a;
}

// ---- The numbers panel ----------------------------------------------------------------------------------------------------

// draw_info: the panel on the main screen's Buffer (rect_info) that says what the design is: a title, then one line, bottom-aligned:
// "same as prototype" when the design is made of just the parts of the prototype in the window, "differs from it" (which also
// searches the faction's own slots, as the original's loop does, and puts the first free or obsolete one in `proto`), or, for an
// empty or obsolete slot, a "new design" text with the slot's number. Draws in a Font of its own (18) and has the main screen
// update the rectangle.
static void UI_THIS designwin_draw_info(struct game_designwin *dw) {
    struct font font;
    font_ctor(&font);
    struct game_buffer *b = main_buffer();
    struct ui_rect r = dw->rect_info;
    buffer_set_clip(b, &r.left);
    font_init(&font, *(char **)game_at(FONT_FACE), 0x12, 1);
    buffer_box_sprite(b, &r.left, frame_at(FRAME_PANEL));
    r.left += 3, r.top += 3, r.right -= 3, r.bottom -= 3;
    buffer_box_sprite(b, &r.left, frame_at(FRAME_CELL));
    r.left += 3, r.top += 3, r.right -= 3, r.bottom -= 3;
    buffer_set_text_color(b, 0xe0, -1, 1, 1);
    buffer_set_font(b, &font, NULL, NULL, NULL);
    struct ui_rect t = r;
    t.bottom = selpart_line_height(font.first, font.ascent, font.height) + r.top;
    put(lab(0xe4c));
    write_centred(b, &t);
    game_str_buffer[0] = 0;

    struct designwin_parts mine = parts_of(dw);
    const char *line;
    int proto = dw->proto;
    if (proto < 0x40) {
        // A basic prototype: the same as it, or not.
        line = designwin_parts_match(&mine, &game_protos[proto]) ? lab(0xe44) : lab(0xe54);
    } else if (!(game_protos[proto].flags & 1) || (game_protos[proto].obsolete_factions & (1 << dw->faction))) {
        // An empty or obsolete slot: the text of a new design, with the number the slot has among the faction's.
        put(lab(0xc34));
        add(text(0x682820));
        add(text(0x682e9c));
        add(lab(0xe48));
        add(text(0x68354c));
        add_number(designwin_slot_number(dw->proto));
        add(text(0x682e98));
        (*game_char_upper)(game_str_buffer);
        line = game_str_buffer;
    } else if (designwin_parts_match(&mine, &game_protos[proto])) {
        line = lab(0xe50);
    } else {
        // The faction's own prototype with other parts: look through its slots for one to put the design in. The first free slot
        // ends the search at once. An obsolete one with no units is taken when none is being built there (the last such wins), or
        // when it has the group of the slot in the window and none has been taken yet by that rule.
        int fac = dw->faction, bit = 1 << fac, found = 0, hit_empty = 0;
        const struct faction_data *f = &game_factions[fac];
        for (int i = 0; i < 64; i++) {
            int idx = fac * 64 + i;
            const struct unit_proto *q = &game_protos[idx];
            if (!(q->flags & 1)) {
                dw->proto = idx;
                hit_empty = 1;
                break;
            }
            if (!(q->obsolete_factions & bit)) continue;
            uint8_t group = game_protos[dw->proto].group;
            if (f->units_active[i]) continue;
            if (f->units_queue[i] == 0 || (!found && q->group == group)) {
                dw->proto = idx;
                found = 1;
            }
        }
        line = hit_empty || found ? lab(0xe54) : lab(0xc38);
    }
    if (line != game_str_buffer) put(line);
    int h = buffer_wrap_height(b, game_str_buffer, t.right - t.left);
    int rest = r.bottom - r.top - h;
    t.top += rest;
    t.bottom += rest;
    buffer_wrap_cent_6(b, game_str_buffer, &t.left);
    graphic_win_soft_update_3(main_win(), &dw->rect_info.left);
    buffer_set_clip(b, b->full);
    font_dtor(&font);
}

// ---- The six part boxes -----------------------------------------------------------------------------------------------------
// Each box is drawn into the window's Buffer, clipped to the box's rectangle (rect_part[i]): the view Buffer is first given the
// box's pixels (a Buffer copy), then a title in the 12 point font, the 3-D model of the part (built into the model viewer, lit,
// and drawn in the middle of what is left), the part's name in the 10 point font and a line of its numbers. The chassis, weapon,
// armor and reactor boxes all take a flag that none of them reads (the callers pass 0 or 1).

static int line_h(const struct font *f) { return selpart_line_height(f->first, f->ascent, f->height); }
static void colors(struct game_buffer *b, uint32_t addr) { buffer_set_text_color(b, *(int32_t *)text(addr), *(int32_t *)text(addr + 4), 1, 1); }
static void upper(void) { (*game_char_upper)(game_str_buffer); }
static int centre(int a, int b) { return selpart_centre(a, b); }
// The text of a string id (an entry of the rules' names).
static char *rule_string(const char *id) { return game_strings_get(game_strings, (char *)id); }
static void clear_model_flag(struct game_designwin *dw) { *(int32_t *)(dw->model + DW_MODEL_FLAG) = 0; }

// The part's name under its model, in the small font, one line centred in `r`; a name wider than the box is wrapped, and the box
// moved up a line's height around the wrapping so that two lines end where one would, then put back.
static void write_name(struct game_designwin *dw, struct game_buffer *b, struct ui_rect *r) {
    struct font *f = &dw->font_small;
    if (font_width(f, game_str_buffer) > r->right - r->left) {
        int h = line_h(f);
        r->top -= h;
        r->bottom -= h;
        buffer_wrap_cent_6(b, game_str_buffer, &r->left);
        h = line_h(f);
        r->top += h;
        r->bottom += h;
    } else {
        write_centred(b, r);
    }
}

// draw_chassis: title, the chassis model, its name, and its triad and speed.
static void UI_THIS designwin_draw_chassis(struct game_designwin *dw, int flag) {
    (void)flag;
    struct game_buffer *b = &dw->buf;
    struct ui_rect r = dw->rect_part[DW_PART_CHASSIS];
    buffer_set_clip(b, &r.left);
    buffer_copy_2(&dw->view, b, &r.left);
    struct ui_rect t = r;
    t.bottom = line_h(&dw->font_mid) + t.top;
    r.top = t.bottom;
    put(lab(0x140));
    upper();
    colors(b, COLOR_TITLE);
    buffer_write_cent_l_2(b, &dw->font_mid, game_str_buffer, &t.left, strlen(game_str_buffer));
    clear_model_flag(dw);
    r.bottom += -5 - 2 * dw->font_small.height;
    game_model_build_chassis(dw->faction, dw->chassis, dw->weapon, 0, dw->reactor, dw->model);
    game_model_scale(dw->model, 0x3d4ccccd);
    game_model_light(dw->model, 0x3f05f92d, 0, 0);
    game_model_draw(dw->model, b, centre(r.right, r.left), centre(r.bottom, r.top), 2);
    buffer_set_font(b, &dw->font_small, NULL, NULL, NULL);
    r.top = r.bottom;
    r.bottom += dw->font_small.height;
    colors(b, COLOR_NAME);
    put(rule_string(game_chassis[dw->chassis].offsv1_name));
    upper();
    write_name(dw, b, &r);
    r.top += dw->font_small.height + 3;
    r.bottom += dw->font_small.height + 3;
    colors(b, COLOR_FIGURE);
    put(rule_string(*(char **)text(TRIAD_NAMES + 4 * game_chassis[dw->chassis].triad)));
    add(text(TEXT_SPACE));
    add_number(game_chassis[dw->chassis].speed);
    write_centred(b, &r);
}

// draw_weapon: the same for the weapon, whose model is a stand-in (the weapon's own data block) for the first weapon, built
// without a chassis for weapon 21 unless a model is being built, and built on the design's chassis otherwise. Its numbers are
// the cost (modes from 3 up) or the attack (below: the psi sign, the "no limit" text from 99 on, else the figure).
static void UI_THIS designwin_draw_weapon(struct game_designwin *dw, int flag) {
    (void)flag;
    struct game_buffer *b = &dw->buf;
    struct ui_rect r = dw->rect_part[DW_PART_WEAPON];
    buffer_set_clip(b, &r.left);
    buffer_copy_2(&dw->view, b, &r.left);
    struct ui_rect t = r;
    t.bottom = line_h(&dw->font_mid) + t.top;
    r.top = t.bottom;
    const struct rules_weapon *w = &game_weapons[dw->weapon];
    put(w->offense == 0 ? lab(0x200) : lab(0x204));
    upper();
    colors(b, COLOR_TITLE);
    buffer_write_cent_l_2(b, &dw->font_mid, game_str_buffer, &t.left, strlen(game_str_buffer));
    r.bottom += -5 - 2 * dw->font_small.height;
    clear_model_flag(dw);
    if (dw->weapon == 0) {
        game_model_add(dw->model, text(0x7871c0), 0);
        game_model_scale(dw->model, 0x3e19999a);
    } else {
        if (dw->weapon == 0x15 && *(int32_t *)text(DW_BUILDING) == 0) game_model_build_weapon(dw->faction, -1, 0x15, dw->model);
        else game_model_build_weapon(dw->faction, dw->chassis, dw->weapon, dw->model);
        game_model_scale(dw->model, designwin_weapon_scale(game_weapons[dw->weapon].mode));
    }
    game_model_light(dw->model, 0x3f05f92d, 0, 0);
    game_model_draw(dw->model, b, centre(dw->rect_part[DW_PART_WEAPON].right, dw->rect_part[DW_PART_WEAPON].left),
                    centre(dw->rect_part[DW_PART_WEAPON].bottom, dw->rect_part[DW_PART_WEAPON].top), 6);
    buffer_set_font(b, &dw->font_small, NULL, NULL, NULL);
    r.top = r.bottom;
    r.bottom += dw->font_small.height;
    colors(b, COLOR_NAME);
    put(rule_string(w->name));
    upper();
    write_name(dw, b, &r);
    r.top += dw->font_small.height + 3;
    r.bottom += dw->font_small.height + 3;
    colors(b, COLOR_FIGURE);
    game_str_buffer[0] = 0;
    if (w->mode >= 3) {
        add(lab(0x200));
        add(text(TEXT_SPACE));
        add_number(w->cost);
    } else {
        add(lab(0x204));
        add(text(TEXT_SPACE));
        if (w->offense < 0) add(lab(0x310));
        else if (w->offense >= 0x63) add(text(0x683550));
        else add_number(w->offense);
    }
    write_centred(b, &r);
}

// draw_armor: the same for the armor; armor 0 (none) has no model and takes the "none" label for a name, and the special armor
// (5) is drawn from a data block instead of the model alone. The line of numbers is the defense, for armors of mode below 3.
static void UI_THIS designwin_draw_armor(struct game_designwin *dw, int flag) {
    (void)flag;
    struct game_buffer *b = &dw->buf;
    struct ui_rect r = dw->rect_part[DW_PART_ARMOR];
    buffer_set_clip(b, &r.left);
    buffer_copy_2(&dw->view, b, &r.left);
    struct ui_rect t = r;
    t.bottom = line_h(&dw->font_mid) + t.top;
    r.top = t.bottom;
    put(lab(0x1f8));
    upper();
    colors(b, COLOR_TITLE);
    buffer_write_cent_l_2(b, &dw->font_mid, game_str_buffer, &t.left, strlen(game_str_buffer));
    r.bottom += -5 - 2 * dw->font_small.height;
    if (dw->armor != 0) {
        clear_model_flag(dw);
        game_model_build_armor(*(int32_t *)text(MAP_OWNER), dw->chassis, dw->weapon, dw->armor, 1, dw->model);
        game_model_scale(dw->model, 0x3d8f5c29);
        game_model_light(dw->model, 0x3f05f92d, 0, 0);
        if (dw->armor == 5)
            game_model_draw_special(dw->model, b, centre(r.right, r.left), centre(r.bottom, r.top), 0x18, text(SPECIAL_FOOTER), 6);
        else game_model_draw(dw->model, b, centre(r.right, r.left), centre(r.bottom, r.top), 6);
    }
    buffer_set_font(b, &dw->font_small, NULL, NULL, NULL);
    r.top = r.bottom;
    r.bottom += dw->font_small.height;
    colors(b, COLOR_NAME);
    put(dw->armor != 0 ? rule_string(game_armor[dw->armor].name) : lab(0x64));
    upper();
    write_name(dw, b, &r);
    r.top += dw->font_small.height + 3;
    r.bottom += dw->font_small.height + 3;
    colors(b, COLOR_FIGURE);
    if (game_armor[dw->armor].mode < 3) {
        put(lab(0xa6c));
        add(text(TEXT_SPACE));
        if (game_armor[dw->armor].defense < 0) add(lab(0x310));
        else add_number(game_armor[dw->armor].defense);
        write_centred(b, &r);
    }
}

// draw_reactor: the same for the reactor. Its name (with a label first when the abilities have bit 15, heavy artillery) is put in
// the box's lower part, its model above it; the figure is the reactor's number.
static void UI_THIS designwin_draw_reactor(struct game_designwin *dw, int flag) {
    (void)flag;
    struct game_buffer *b = &dw->buf;
    struct ui_rect r = dw->rect_part[DW_PART_REACTOR];
    buffer_set_clip(b, &r.left);
    buffer_copy_2(&dw->view, b, &r.left);
    struct ui_rect t = r;
    t.bottom = line_h(&dw->font_mid) + t.top;
    r.top = t.bottom;
    put(lab(0x13c));
    upper();
    colors(b, COLOR_TITLE);
    buffer_write_cent_l_2(b, &dw->font_mid, game_str_buffer, &t.left, strlen(game_str_buffer));
    buffer_set_font(b, &dw->font_small, NULL, NULL, NULL);
    game_str_buffer[0] = 0;
    if (dw->abilities & 0x8000) {
        add(lab(0x584));
        add(text(TEXT_SPACE));
    }
    add(rule_string(game_reactors[dw->reactor - 1].name));
    upper();
    int h = buffer_wrap_height(b, game_str_buffer, r.right - r.left);
    r.bottom += -5 - h - dw->font_small.height;
    clear_model_flag(dw);
    game_model_build_reactor(*(int32_t *)text(MAP_OWNER), dw->chassis, dw->weapon, dw->reactor, dw->abilities, dw->model);
    game_model_scale(dw->model, 0x3e4ccccd);
    game_model_light(dw->model, 0x3f05f92d, 0, 0);
    game_model_draw(dw->model, b, centre(r.right, r.left), centre(r.bottom, r.top), 6);
    r.top = r.bottom;
    r.bottom += dw->font_small.height;
    colors(b, COLOR_NAME);
    r.top = buffer_wrap_cent_6(b, game_str_buffer, &r.left);
    r.bottom = r.top + dw->font_small.height;
    colors(b, COLOR_FIGURE);
    put(lab(0x1e4));
    add(text(TEXT_SPACE));
    add_number(dw->reactor);
    write_centred(b, &r);
}

// The two special-ability boxes: a title (with its own text constants), then either the "none" label, or the ability's name and
// its description, wrapped and bottom-aligned. `slot` is which box (0 or 1) and `texts` the three constants that box uses.
static void draw_special(struct game_designwin *dw, int slot, const uint32_t texts[3]) {
    struct game_buffer *b = &dw->buf;
    struct ui_rect r = dw->rect_part[DW_PART_SPECIAL_1 + slot];
    buffer_set_clip(b, &r.left);
    buffer_copy_2(&dw->view, b, &r.left);
    struct ui_rect t = {r.left + 5, r.top + 2, r.right - 5, line_h(&dw->font_mid) + r.top};
    put(lab(0x228));
    add(text(TEXT_SPACE));
    add(text(texts[0]));
    upper();
    colors(b, COLOR_TITLE);
    r.top = buffer_wrap_cent_3(b, &dw->font_mid, game_str_buffer, &t.left);
    buffer_set_font(b, &dw->font_small, NULL, NULL, NULL);
    colors(b, COLOR_FIGURE);
    int ability = dw->ability_slot[slot];
    if (ability < 0) {
        put(lab(0x64));
        write_centred(b, &r);
        return;
    }
    colors(b, COLOR_NAME);
    put(text(texts[1]));
    add(rule_string(game_abilities[ability].name));
    add(text(0x682e94));
    add(text(TEXT_SPACE));
    add(text(texts[2]));
    add(rule_string(game_abilities[ability].description));
    int h = buffer_wrap_height(b, game_str_buffer, r.right - r.left);
    r.top = r.bottom - h;
    buffer_wrap_cent_6(b, game_str_buffer, &r.left);
}

static void UI_THIS designwin_draw_special_1(struct game_designwin *dw, int flag) {
    (void)flag;
    static const uint32_t texts[3] = {0x683554, 0x683558, 0x68355c};
    draw_special(dw, 0, texts);
}
static void UI_THIS designwin_draw_special_2(struct game_designwin *dw, int flag) {
    (void)flag;
    static const uint32_t texts[3] = {0x683560, 0x683564, 0x683568};
    draw_special(dw, 1, texts);
}

// ---- The stack of prototypes -------------------------------------------------------------------------------------------------

int designwin_stack_tile_width(int prev_right, int next_left) { return (next_left - 3 - (prev_right + 3) + 2) / 10 - 2; }

void designwin_cut_second_space(char *s) {
    char *p = strchr(s, ' ');
    if (p && (p = strchr(p + 1, ' '))) *p = 0;
}

// The tail of each tile: the next one's rectangle is this one grown back by the inset and moved right by a tile and a gap.
static void next_tile(struct ui_rect *r, int *origin, int tile) {
    int step = tile + 2;
    *origin += step;
    r->left += -2 + step;
    r->top -= 2;
    r->right += 2 + step;
    r->bottom += 2;
}

// draw_stack: the strip of prototype tiles along the bottom of the main screen (rect_stack, between the two arrows): the strip tiled
// and framed, then up to ten tiles from `stack_first` of the faction's sorted list that the window shows (a basic design the faction
// has the tech for and that is not psi or number 15, or one of its own). Each tile is framed (current, hovered or plain), added to
// the stack's hot spots, and holds either an empty slot's text or the design's picture, name (cut to fit, and at its second space)
// and strengths. The stack's hot spots are rebuilt; the main screen then copies the strip to the screen.
static void UI_THIS designwin_draw_stack(struct game_designwin *dw) {
    struct font font;
    font_ctor(&font);
    struct game_buffer *main = main_buffer();
    struct ui_rect r = dw->rect_stack;
    buffer_set_clip(main, main->full);
    buffer_tile(main, *(struct game_buffer **)text(STACK_TILE), r.left, r.top, r.left, r.top, r.right - r.left, r.bottom - r.top);
    buffer_box_sprite(main, &r.left, frame_at(FRAME_PANEL));
    int prev_right = dw->rect_prev.right + 3;
    r.bottom -= 3;
    int tile = designwin_stack_tile_width(dw->rect_prev.right, dw->rect_next.left);
    int origin = prev_right;
    r.top += 3;
    int top0 = r.top;
    font_init(&font, *(char **)game_at(FONT_FACE), 10, 0);
    buffer_set_text_color(main, 0x9f, -1, 1, 1);
    buffer_set_font(main, &font, NULL, NULL, NULL);
    spot_kill_type(&dw->spot_stack, 0);
    r.left = origin;
    r.right = origin + tile;
        game_proto_sort_2(dw->faction);
    int count = *(int32_t *)text(SORTED_COUNT);
    const int32_t *list = (const int32_t *)text(SORTED_LIST);
    int first = dw->stack_first, drawn = 0;
    for (int i = first; i < first + count && drawn < 10; i++) {
        int id = list[i % count];
        int owner = id / 64;
        if (owner == 0) {
            if (!has_tech(game_protos[id].preq_tech, dw->faction)) continue;
            if (id < 0x40 && (game_weapons[game_protos[id].weapon].offense < 0 || id == 0xf)) continue;
        } else if (owner != dw->faction) {
            continue;
        }
        drawn++;
        int look = id == dw->proto ? 2 : id == dw->hover;
        buffer_box_sprite(main, &r.left, frame_at(FRAME_CELL + 0x28 * look));
        spot_add(&dw->spot_stack, id, 0, r.left, r.top, r.right - r.left, r.bottom - r.top);
        r.left += 2, r.top += 2, r.right -= 2, r.bottom -= 2;
        buffer_set_clip(main, &r.left);
        const struct unit_proto *proto = &game_protos[id];
        int bit = 1 << dw->faction;
        if (!(proto->flags & 1)) {
            // An empty slot: its number, as text wrapped in the tile.
            put(lab(0x1b8));
            add(text(TEXT_SPACE));
            add(text(0x683918));
            add_number(designwin_slot_number(id));
            buffer_set_text_color(main, 0x9f, -1, 1, 1);
            buffer_set_font(main, &font, NULL, NULL, NULL);
            buffer_wrap_cent_6(main, game_str_buffer, &r.left);
            buffer_set_clip(main, main->full);
            next_tile(&r, &origin, tile);
            continue;
        }
        int veh = veh_fake(id, dw->faction);
        game_veh_draw(main, veh, origin + 15, top0 + 12, -10, 0x1048, 0);
        struct ui_rect t = r;
        buffer_set_text_color(main, 0x9f, -1, 1, 1);
        game_str_buffer[0] = 0;
        if (id < 0x40) {
            // A basic design: its name, or the "obsolete" label after the mark when it is one for the faction (in a dimmer colour).
            add(text(0x68391c));
            if (proto->obsolete_factions & bit) {
                buffer_set_text_color(main, 0xf8, -1, 1, 1);
                add(lab(0xe40));
            } else {
                add(proto->name);
            }
        } else if (proto->obsolete_factions & bit) {
            // One of the faction's own that a better design has made obsolete: the label, then its number in brackets; brighter
            // when units of it are still about.
            buffer_set_text_color(main, 0xf8 + (game_factions[dw->faction].units_active[id] ? 7 : 0), -1, 1, 1);
            add_label_number(id);
        } else {
            add_number(designwin_slot_number(id));
            add(text(0x683920));
            add(proto->name);
        }
        t.left += 3;
        t.right -= 3;
        if (game_str_buffer[0]) {
            while (font_width(&font, game_str_buffer) > t.right - t.left) {
                game_str_buffer[strlen(game_str_buffer) - 1] = 0;
                if (!game_str_buffer[0]) break;
            }
        }
        designwin_cut_second_space(game_str_buffer);
        t.bottom = line_h(&font) + t.top;
        buffer_set_clip(main, &t.left);
        buffer_write_l_4(main, game_str_buffer, &t.left, strlen(game_str_buffer));
        buffer_set_clip(main, main->full);
        t = r;
        t.top = r.bottom - line_h(&font);
        game_str_buffer[0] = 0;
        game_say_stats_3(game_str_buffer, game_vehs[veh].proto);
        if ((*game_state & 0x40) && (*game_state & 0x1000)) {
            add(text(TEXT_SPACE));
            add(text(0x682e9c));
            add_number(id);
            add(text(0x682e98));
        }
        write_centred(main, &t);
        // (the original adds the tile's hot spot a second time here, with the rectangle shrunk by the frame)
        spot_add(&dw->spot_stack, id, 0, r.left, r.top, r.right - r.left, r.bottom - r.top);
        next_tile(&r, &origin, tile);
    }
    graphic_win_soft_update_3(main_win(), &dw->rect_stack.left);
    buffer_set_clip(main, main->full);
    font_dtor(&font);
}

static void UI_THIS designwin_construct_vehicle(struct game_designwin *dw);

// ---- The vehicle and its readout ------------------------------------------------------------------------------------------------

int designwin_blink(int frame) { return (frame / 12) % 3 != 0; }

void designwin_picture_size(int zoom_num, int zoom_denom, int *width, int *height) {
    *width = zoom_num > 0 ? zoom_num * 100 / zoom_denom : 0xbb;
    *height = zoom_num > 0 ? zoom_num * 75 / zoom_denom : 0x8c;
}

// A line and a half of a font's height, the division toward zero (how far the readout's rectangle moves down for each note).
static int line_and_a_half(const struct font *f) { return 3 * line_h(f) / 2; }

// Adds a caption of the readout's column: an opening mark, a line of the window's text file, a closing mark (the marks are the
// game's own short constants) and a space.
static void add_caption(uint32_t open, int line, uint32_t close, const struct game_designwin *dw) {
    add(text(open));
    add(dw->text[line]);
    add(text(close));
    add(text(TEXT_SPACE));
}

// The first part of the readout: whether the design's parts or abilities add to what the faction already has in its designs. Looks
// through the 128 prototypes (the basic ones and the faction's own, the first needing the tech and the second being built) for
// one with the design's weapon, one with its armor and one with its chassis, a weapon with at least as much attack (when the
// design's has any), an armor with at least as much defense, and a chassis of the same triad and at least its speed counting as
// equal. When all three are found the design is no longer new.
static int design_is_new(const struct game_designwin *dw) {
    if (dw->proto < 0x40) return 0;
    int weapon = 0, armor = 0, chassis = 0;
    for (int k = 0; k < 0x80; k++) {
        int id = k % 64;
        if (id != k) id += dw->faction << 6;
        const struct unit_proto *p = &game_protos[id];
        if (!(p->flags & 1)) continue;
        if (id < 0x40) {
            if (!has_tech(p->preq_tech, dw->faction)) continue;
        } else if (!(p->flags & 4)) {
            continue;
        }
        if (dw->weapon == p->weapon) weapon = 1;
        if (dw->armor == p->armor) armor = 1;
        if (dw->chassis == p->chassis) chassis = 1;
        int offense = game_weapons[dw->weapon].offense;
        if (offense > 0 && game_weapons[p->weapon].offense >= offense) weapon = 1;
        int defense = game_armor[dw->armor].defense;
        if (defense > 0 && game_armor[p->armor].defense >= defense) armor = 1;
        if (game_chassis[p->chassis].triad == game_chassis[dw->chassis].triad && game_chassis[p->chassis].speed >= game_chassis[dw->chassis].speed)
            chassis = 1;
    }
    return !(weapon && armor && chassis);
}

// The Buffer's two text colours (two calls, "colour" and "colour 2"), each set from a pair of words at an address; the original
// sets them in different orders in different places, and so does this.
static void colors1(struct game_buffer *b, uint32_t addr) { buffer_set_text_color(b, *(int32_t *)text(addr), *(int32_t *)text(addr + 4), 1, 1); }
static void colors2(struct game_buffer *b, uint32_t addr) { buffer_set_text_color2(b, *(int32_t *)text(addr), *(int32_t *)text(addr + 4), 1, 1); }

// draw_vehicle(flag): the centre of the window (rect_view). Into the window's Buffer, clipped to the rectangle, the view Buffer's
// copy goes first (the Buffer copy). Then, either the vehicle's picture (when the design is the one of a prototype that has a
// picture, or a weapon with a picture on the first chassis: the scratch prototype 63 is written and veh_fake/veh_draw draw it, sized
// by the zoom), or the vehicle's 3-D model turning (the angle goes up a step each call; the model is built in the viewer, lit and
// drawn, the special armor from its data block). Then the readout: the vehicle's name (the prototype's, the design's own or what
// name_proto gives), its strengths and abilities, the transport, the speed and the planet-buster notes, the cost, whether the design is
// new (blinking when it is a better version of an obsolete design), and a column of six lines (weapon, armor, move, reactor, the two
// abilities). `frame` counts calls, for the blinking. It writes rect_text[1] (the name's lines) and rect_text[0] (the cost's lines).
static void UI_THIS designwin_draw_vehicle(struct game_designwin *dw, int flag) {
    (void)flag;
    struct game_buffer *b = &dw->buf;
    struct ui_rect r = dw->rect_view;
    buffer_set_clip(b, &r.left);
    buffer_copy_2(&dw->view, b, &r.left);
    dw->frame++;
    struct designwin_parts mine = parts_of(dw);
    int proto = dw->proto;
    // (an icon is a signed byte: 0xff, none, counts as negative)
    int picture = ((int8_t)game_protos[proto].icon >= 0 && designwin_parts_match(&mine, &game_protos[proto])) ||
                  (game_weapons[dw->weapon].icon >= 0 && dw->chassis == 0);
    if (picture) {
        designwin_parts_store(&mine, &game_protos[DW_SCRATCH_PROTO]);
        game_protos[DW_SCRATCH_PROTO].icon = game_protos[proto].icon;
        int veh = veh_fake(DW_SCRATCH_PROTO, dw->faction);
        int w, h;
        designwin_picture_size(*(int32_t *)text(ZOOM_NUM), *(int32_t *)text(ZOOM_DENOM), &w, &h);
        int x = (r.right - w - r.left) / 2;
        int y = (r.bottom - h - r.top) / 2;
        game_veh_draw(b, veh, r.left + x, r.top + y, 0xe, 0x44, 0);
    } else {
        game_model_light(dw->model, *(uint32_t *)&dw->angle, 0, 0);
        dw->angle += *(float *)text(ANGLE_STEP);
        designwin_construct_vehicle(dw);
        game_model_scale(dw->model, 0x3e0f5c29);
        int x = (r.right + r.left) / 2, y = (r.top + r.bottom) / 2;
        game_model_draw(dw->model, b, x, y, 0x17);
        if (dw->armor == 5) {
            clear_model_flag(dw);
            game_model_build_armor(*(int32_t *)text(MAP_OWNER), dw->chassis, dw->weapon, dw->armor, 1, dw->model);
            game_model_draw_special(dw->model, b, x, y, 0x18, text(SPECIAL_FOOTER), 0x22);
        } else {
            game_model_flush(dw->model, 0);
        }
    }
    buffer_set_font(b, &dw->font_big, NULL, NULL, NULL);
    colors1(b, COLOR_NAME_BIG);
    // The name goes in a rectangle two lines below the top, one line high, narrowed at both sides.
    struct ui_rect t = r;
    t.top = r.top + 2 * line_h(&dw->font_big);
    t.bottom = r.top + 3 * line_h(&dw->font_big);
    t.left = r.left + 0x2d;
    t.right = r.right - 0x2d;
    game_str_buffer[0] = 0;
    char extra[0x190];
    proto = dw->proto;
    if (proto < 0x40 && designwin_parts_match(&mine, &game_protos[proto])) {
        add(game_protos[proto].name);
    } else if (strlen(dw->name) != 0 && (game_protos[proto].flags & 2)) {
        add(dw->name);
    } else {
        name_proto(extra, proto, dw->faction, dw->chassis, dw->weapon, dw->armor, (uint32_t)dw->abilities, dw->reactor);
        add(extra);
        game_protos[proto].flags &= ~2;
    }
    upper();
    int below = buffer_wrap_cent_6(b, game_str_buffer, &t.left);
    r.top = below;
    designwin_parts_store(&mine, &game_protos[DW_SCRATCH_PROTO]);
    // The strengths, then the abbreviations of the design's abilities, one line above the name's: a rectangle three lines up from the
    // bottom of the window's view, one line high.
    int big = line_h(&dw->font_big);
    t.left = r.left;
    t.right = r.right;
    t.top = r.bottom - big - 3 * big;
    t.bottom = r.bottom - 3 * big;
    game_str_buffer[0] = 0;
    game_say_stats_3(game_str_buffer, DW_SCRATCH_PROTO);
    extra[0] = 0;
    for (int k = 0; k < 29; k++) {
        if (!(dw->abilities & (1 << k))) continue;
        if (strlen(rule_string(game_abilities[k].abbreviation)) == 0) continue;
        if (strlen(extra) != 0) strcat(extra, text(0x682e90));
        strcat(extra, rule_string(game_abilities[k].abbreviation));
    }
    add(text(TEXT_SPACE));
    add(extra);
    write_centred(b, &t);
    dw->rect_text[1] = t;

    // The transport's capacity for a weapon of mode 7, and the two notes of the planet-buster and the fast land vehicles.
    if (game_weapons[dw->weapon].mode == 7) {
        int shift = line_and_a_half(&dw->font_big);
        t.bottom += shift, t.top += shift;
        buffer_set_font(b, &dw->font_mid, NULL, NULL, NULL);
        put(lab(0x360));
        add(text(0x682e94));
        add_number(transport_val(dw->chassis, (uint32_t)dw->abilities, dw->reactor));
        write_centred(b, &t);
    }
    int offense = game_weapons[dw->weapon].offense;
    const struct rules_chassis *ch = &game_chassis[dw->chassis];
    int v949804 = *(int32_t *)text(0x949804), v9497f4 = *(int32_t *)text(0x9497f4);
    if (offense > 1 && ch->triad == 0 && ch->speed == 1 && v949804 != 0 && !(dw->abilities & 0x8000)) {
        int shift = line_and_a_half(&dw->font_big);
        t.bottom += shift, t.top += shift;
        buffer_set_font(b, &dw->font_mid, NULL, NULL, NULL);
        put(text(0x68356c));
        add_number(v949804);
        add(text(0x683570));
        add(lab(0x88c));
        write_centred(b, &t);
    }
    if (offense > 0 && ch->triad == 0 && ch->speed > 1 && v9497f4 != 0 && (dw->abilities & 0x8000)) {
        int shift = line_and_a_half(&dw->font_big);
        t.bottom += shift, t.top += shift;
        buffer_set_font(b, &dw->font_mid, NULL, NULL, NULL);
        put(text(0x683574));
        add_number(v9497f4);
        add(text(0x683578));
        add(lab(0x98c));
        write_centred(b, &t);
    }

    // The cost.
    colors2(b, COLOR_COST_A);
    colors1(b, COLOR_COST_B);
    buffer_set_font(b, &dw->font_mid, NULL, NULL, NULL);
    t = (struct ui_rect){r.left, r.top, r.right, r.bottom};
    t.bottom = line_h(&dw->font_big) + r.top;
    int cost = proto_cost(dw->chassis, dw->weapon, dw->armor, (uint32_t)dw->abilities, dw->reactor);
    int base_cost;
    put(text(0x68357c));
    add(lab(0x160));
    add(text(0x682e94));
    add(text(TEXT_SPACE));
    add(text(0x683580));
    if (cost < dw->reactor) {
        add(text(0x682e9c));
        add(lab(0x1e8));
        add(text(0x682e94));
        base_cost = dw->reactor * dw->cost_factor;
        add_number(base_cost);
        add(text(0x682e98));
    } else {
        base_cost = dw->cost_factor * cost;
        add_number(base_cost);
    }
    if (ch->speed > 1 && ch->triad == 0 && game_armor[dw->armor].defense > 1 && game_weapons[dw->weapon].cost > 1) {
        add(text(0x683584));
        colors1(b, COLOR_WARN);
        colors2(b, COLOR_WARN);
    }
    upper();
    write_centred(b, &t);
    dw->rect_text[0] = t;

    // Whether the design is new (shown in the middle colours), or a copy of an obsolete one (a blinking "obsolete").
    int shift = line_h(&dw->font_mid);
    t.top += shift;
    t.bottom += shift;
    int is_new = design_is_new(dw);
    proto = dw->proto;
    int duplicate = (game_protos[proto].obsolete_factions & (1 << dw->faction)) && designwin_parts_match(&mine, &game_protos[proto]);
    int drew_line = 0;
    if (duplicate) {
        colors1(b, COLOR_WARN);
        colors2(b, COLOR_WARN);
        if (designwin_blink(dw->frame)) {
            put(lab(0xe40));
            upper();
            buffer_write_cent_l_2(b, &dw->font_mid, game_str_buffer, &t.left, strlen(game_str_buffer));
        }
        drew_line = 1;
    } else {
        colors1(b, COLOR_NEW_A);
        colors2(b, COLOR_NEW_B);
        if (is_new) {
            // The extra cost of the design's abilities: the cost without them, scaled by the prototype's factor, and the cost factor.
            int plain = proto_cost(dw->chassis, dw->weapon, dw->armor, 0, dw->reactor);
            int total = base_cost + ((plain * prototype_factor(dw->proto) + 0x32) / 100) * dw->cost_factor;
            put(text(0x683588));
            add(lab(0x2fc));
            add(text(0x682e94));
            add(text(TEXT_SPACE));
            add(text(0x68358c));
            add_number(total);
            if (ch->speed > 1 && game_armor[dw->armor].defense > 1 && game_weapons[dw->weapon].cost > 1) {
                add(text(0x683590));
                colors1(b, COLOR_WARN);
                colors2(b, COLOR_WARN);
            }
            upper();
            buffer_write_cent_l_2(b, &dw->font_mid, game_str_buffer, &t.left, strlen(game_str_buffer));
            drew_line = 1;
        } else if (dw->proto >= 0x40) {
            put(lab(0x3a4));
            upper();
            buffer_write_cent_l_2(b, &dw->font_mid, game_str_buffer, &t.left, strlen(game_str_buffer));
            drew_line = 1;
        }
    }
    if (drew_line) {
        shift = line_h(&dw->font_mid);
        r.top += shift;
        r.bottom += shift;
    }

    // The column of lines at the left of the view: a caption line, the weapon, armor, move, reactor and the two abilities.
    buffer_set_text_color2(b, 0xde, -1, 1, 1);
    colors1(b, COLOR_LINE);
    int x0 = r.left + 0x14;
    int mid = line_h(&dw->font_mid);
    int y = (dw->rect_view.bottom + dw->rect_view.top) / 2 - 4 * mid;
    char *caption = dw->text[6];
    (*game_char_upper)(caption);
    buffer_write_l(b, &dw->font_mid, caption, x0, y, strlen(caption));
    y += mid;
    colors2(b, COLOR_COLUMN_A);
    colors1(b, COLOR_COLUMN_B);
    game_str_buffer[0] = 0;
    if (game_weapons[dw->weapon].mode < 3) {
        add_caption(0x683594, 8, 0x683598, dw);
        int off = game_weapons[dw->weapon].offense;
        if (off < 0) add(lab(0x310));
        else if (off >= 0x63) add(text(0x68359c));
        else add_number(off);
    } else {
        add_caption(0x6835a0, 14, 0x6835a4, dw);
        add_number(game_weapons[dw->weapon].cost);
    }
    buffer_write_l_3(b, game_str_buffer, x0, y, strlen(game_str_buffer));
    y += mid;
    game_str_buffer[0] = 0;
    add_caption(0x6835a8, 9, 0x6835ac, dw);
    if (game_armor[dw->armor].mode < 3) {
        int def = game_armor[dw->armor].defense;
        if (def < 0) add(lab(0x310));
        else add_number(def);
        buffer_write_l_3(b, game_str_buffer, x0, y, strlen(game_str_buffer));
    }
    y += mid;
    game_str_buffer[0] = 0;
    add_caption(0x6835b0, 10, 0x6835b4, dw);
    add(rule_string(*(char **)text(TRIAD_NAMES + 4 * game_chassis[dw->chassis].triad)));
    // (the original cuts the line to four characters here, after the triad's name, so a name longer than what the caption leaves shows no more)
    game_str_buffer[4] = 0;
    add(text(TEXT_SPACE));
    add_number(speed_proto(DW_SCRATCH_PROTO) / *(int32_t *)text(RULES_MOVE));
    buffer_write_l_3(b, game_str_buffer, x0, y, strlen(game_str_buffer));
    y += mid;
    game_str_buffer[0] = 0;
    add_caption(0x6835b8, 11, 0x6835bc, dw);
    add_number(dw->reactor);
    buffer_write_l_3(b, game_str_buffer, x0, y, strlen(game_str_buffer));
    y += mid;
    for (int slot = 0; slot < 2; slot++) {
        game_str_buffer[0] = 0;
        if (slot == 0) add_caption(0x6835c0, 12, 0x6835c4, dw);
        else add_caption(0x6835cc, 13, 0x6835d0, dw);
        int ability = dw->ability_slot[slot];
        if (ability < 0) {
            add(text(slot == 0 ? 0x6835c8 : 0x6835d4));
        } else {
            extra[0] = 0;
            strcat(extra, rule_string(game_abilities[ability].name));
            add(extra);
            // (the line is cut to six characters, and the ability's second word, if it has one, added up to a seventh: as the original does)
            game_str_buffer[6] = 0;
            char *space = strchr(extra, ' ');
            if (space && space[1]) {
                add(space + 1);
                game_str_buffer[7] = 0;
            }
        }
        buffer_write_l_3(b, game_str_buffer, x0, y, strlen(game_str_buffer));
        if (slot == 0) y += mid;
    }
}

// ---- The help line ------------------------------------------------------------------------------------------------------------

// draw_flash: the line under the stack (rect_flash) for the tile the mouse is over, or, with the mouse over none (hover 0x3f), for the
// design in the window: framed, with the vehicle's picture at its left and at its right the name (in capitals, in the 12 point bold
// font), the strengths (say_stats_3), the abbreviations of its abilities in brackets, and, for a prototype of a faction, how many units
// of it there are and are being built, and the "obsolete" label for one the faction has made obsolete. The design itself is first
// written into the scratch prototype (63) so that the picture shows it. Nothing is drawn for an empty slot or a basic design whose
// tech the faction lacks. The stack is drawn again at the end (the hover frame moves).
static void UI_THIS designwin_draw_flash(struct game_designwin *dw) {
    struct font small, bold;
    font_ctor(&small);
    font_ctor(&bold);
    struct game_buffer *main = main_buffer();
    struct designwin_parts mine = parts_of(dw);
    designwin_parts_store(&mine, &game_protos[DW_SCRATCH_PROTO]);
    int hover = dw->hover;
    if (hover == 0x3f && designwin_parts_match(&mine, &game_protos[dw->proto])) hover = dw->proto;
    int owner = hover / 64;
    buffer_set_clip(main, &dw->rect_flash.left);
    struct ui_rect r = dw->rect_flash;
    buffer_box_sprite(main, &r.left, frame_at(FRAME_PANEL));
    r.left += 3, r.right -= 3, r.top += 3, r.bottom -= 3;
    buffer_box_sprite(main, &r.left, frame_at(FRAME_CELL));
    r.left += 3, r.right -= 3, r.top += 3, r.bottom -= 3;
    int draw = 1;
    if (hover != 0x3f) {
        const struct unit_proto *p = &game_protos[hover];
        if (!(p->flags & 1)) draw = 0;
        else if (owner == 0 && !has_tech(p->preq_tech, dw->faction)) draw = 0;
    }
    if (draw && hover < 0) draw = 0;
    if (draw) {
        font_init(&small, *(char **)game_at(FONT_FACE), *game_screen_width == 0x320 ? 10 : 12, 0);
        font_init(&bold, *(char **)game_at(FONT_FACE), 12, 1);
        // The picture's centre, and the text's area to the right of it.
        int left = r.left, top = r.top;
        int mid = (r.right - r.left + 3) / 2 + left - 3;
        int picture_x = (mid + left) / 2, picture_y = (top + r.bottom) / 2;
        int veh = veh_fake(hover, dw->faction);
        game_veh_draw(main, veh, picture_x - 50, picture_y - 37, 0, 0x48, 0);
        int step = mid - left + 3;
        r.left = left + step;
        r.right = mid + step;
        r.top = top + 3;
        game_str_buffer[0] = 0;
        if (hover == 0x3f) {
            if (strlen(dw->name) != 0) {
                strcat(game_str_buffer, dw->name);
            } else {
                char buf[0x100];
                name_proto(buf, 0x3f, dw->faction, dw->chassis, dw->weapon, dw->armor, (uint32_t)dw->abilities, dw->reactor);
                strcat(game_str_buffer, buf);
            }
        } else {
            strcat(game_str_buffer, game_protos[game_vehs[veh].proto].name);
        }
        upper();
        buffer_set_text_color(main, *(int32_t *)text(COLOR_FLASH_NAME), *(int32_t *)text(COLOR_FLASH_NAME + 4), 1, 1);
        buffer_set_font(main, &bold, NULL, NULL, NULL);
        int y = buffer_wrap_cent_6(main, game_str_buffer, &r.left);
        r.right -= 2;
        r.top = y + 2;
        r.left += 2;
        r.bottom -= 2;
        r.bottom -= line_h(&small);
        buffer_set_font(main, &small, NULL, NULL, NULL);
        buffer_set_text_color(main, *(int32_t *)text(COLOR_FLASH_STATS), *(int32_t *)text(COLOR_FLASH_STATS + 4), 1, 1);
        int x = r.left;
        y = r.top;
        put(text(0x682e9c));
        int proto = game_vehs[veh].proto;
        game_say_stats_3(game_str_buffer, proto);
        // The abbreviations of the abilities the vehicle's prototype has, a bracket in front of each.
        for (int k = 0; k < 29; k++) {
            if (!(game_protos[proto].abilities & (1u << k))) continue;
            const char *abbrev = rule_string(game_abilities[k].abbreviation);
            if (strlen(abbrev) == 0) continue;
            add(text(0x682e90));
            add(rule_string(game_abilities[k].abbreviation));
        }
        add(text(0x682e98));
        y = buffer_wrap_cent_4(main, game_str_buffer, x, y, r.right - r.left) + 3;
        if (hover != 0x3f) {
            const struct faction_data *f = &game_factions[dw->faction];
            game_str_buffer[0] = 0;
            add_number(f->units_active[hover]);
            add(text(TEXT_SPACE));
            add(lab(0xe80));
            y = buffer_wrap_cent_4(main, game_str_buffer, x, y, r.right - r.left);
            game_str_buffer[0] = 0;
            add_number(f->units_queue[hover]);
            add(text(TEXT_SPACE));
            add(lab(0xe84));
            y = buffer_wrap_cent_4(main, game_str_buffer, x, y, r.right - r.left);
            if (game_protos[hover].obsolete_factions & (1 << dw->faction)) {
                put(lab(0xe40));
                upper();
                buffer_wrap_cent_4(main, game_str_buffer, x, y, r.right - r.left);
            }
        }
    }
    graphic_win_soft_update_3(main_win(), &dw->rect_flash.left);
    buffer_set_clip(main, main->full);
    designwin_draw_stack(dw);
    font_dtor(&bold);
    font_dtor(&small);
}

// ---- The model viewer's builds -----------------------------------------------------------------------------------------------

// construct_vehicle: builds the whole vehicle in the model viewer for draw_vehicle: the chassis (weapon 21 on chassis 1 with armor of
// defense 1 or less, or the design being prototype 20, is built on chassis 0 instead), the weapon (with the "building" flag set around
// it, which the weapon box's drawing reads), the armor, the reactor and the abilities. The design's chassis is put back at the end.
static void UI_THIS designwin_construct_vehicle(struct game_designwin *dw) {
    clear_model_flag(dw);
    int weapon = dw->weapon, chassis = dw->chassis;
    if (weapon == 0x15 && chassis == 1 && game_armor[dw->armor].defense <= 1) dw->chassis = 0;
    if (dw->proto == 0x14) dw->chassis = 0;
    int owner = *(int32_t *)text(MAP_OWNER);
    game_model_build_chassis(dw->faction, dw->chassis, weapon, dw->armor, dw->reactor, dw->model);
    *(int32_t *)text(DW_BUILDING) = 1;
    game_model_build_weapon(dw->faction, dw->chassis, dw->weapon, dw->model);
    *(int32_t *)text(DW_BUILDING) = 0;
    game_model_build_armor(owner, dw->chassis, dw->weapon, dw->armor, 0, dw->model);
    game_model_build_reactor(owner, dw->chassis, dw->weapon, dw->reactor, dw->abilities, dw->model);
    game_model_build_abil(dw->abilities, dw->model, dw->faction);
    dw->chassis = chassis;
}

// The four builds nothing calls (their own bodies: the same call each box's drawing makes, with the design's parts).
static void UI_THIS designwin_construct_chassis(struct game_designwin *dw) {
    game_model_build_chassis(dw->faction, dw->chassis, dw->weapon, 0, dw->reactor, dw->model);
}
static void UI_THIS designwin_construct_weapon(struct game_designwin *dw) {
    if (dw->weapon == 0x15 && *(int32_t *)text(DW_BUILDING) == 0) game_model_build_weapon(dw->faction, -1, 0x15, dw->model);
    else game_model_build_weapon(dw->faction, dw->chassis, dw->weapon, dw->model);
}
static void UI_THIS designwin_construct_armor(struct game_designwin *dw, int flag) {
    game_model_build_armor(*(int32_t *)text(MAP_OWNER), dw->chassis, dw->weapon, dw->armor, flag, dw->model);
}
static void UI_THIS designwin_construct_reactor(struct game_designwin *dw) {
    game_model_build_reactor(*(int32_t *)text(MAP_OWNER), dw->chassis, dw->weapon, dw->reactor, dw->abilities, dw->model);
}

// ---- The window's redraw -----------------------------------------------------------------------------------------------------

// on_redraw (window slot 0x30): the main screen's back picture put back under the window, the window's panel and its title strip
// drawn on the main screen's Buffer, the abilities checked against the parts, then every part of the window drawn in order (the six
// boxes, the vehicle, the numbers panel, the stack, the help line), and a frame round the union of three of the buttons.
static void UI_THIS designwin_on_redraw(struct game_designwin *dw) {
    struct game_buffer *main = main_buffer();
    buffer_set_clip(main, main->full);
    struct game_buffer *b = &dw->buf;
    buffer_set_clip(b, b->full);
    game_main_interface_restore_back(main_win(), 1);
    buffer_box_sprite(main, &dw->rect_panel.left, frame_at(FRAME_PANEL));
    struct ui_rect r = dw->rect_title;
    buffer_box_sprite(main, &r.left, frame_at(FRAME_TITLE));
    r.left += 3, r.top += 3, r.right -= 3, r.bottom -= 3;
    game_str_buffer[0] = 0;
    buffer_set_font(main, (struct font *)text(TITLE_FONT), NULL, NULL, NULL);
    add(lab(0xa70));
    buffer_set_text_color(main, 0xf0, -1, 1, 1);
    upper();
    write_centred(main, &r);
    game_designwin_check_abil(dw);
    game_designwin_draw_chassis(dw, 0);
    game_designwin_draw_weapon(dw, 0);
    game_designwin_draw_armor(dw, 0);
    game_designwin_draw_reactor(dw, 0);
    game_designwin_draw_special_1(dw, 0);
    game_designwin_draw_special_2(dw, 0);
    game_designwin_draw_vehicle(dw, 0);
    game_designwin_draw_info(dw);
    game_designwin_draw_stack(dw);
    game_designwin_draw_flash(dw);
    buffer_set_clip(b, b->full);
    game_union_rect(&r.left, &dw->rect_button[8].left, &dw->rect_button[4].left);
    game_union_rect(&r.left, &r.left, &dw->rect_button[5].left);
    r.left -= 3, r.top -= 3, r.right += 3, r.bottom += 3;
    buffer_box_sprite(b, &r.left, frame_at(FRAME_PANEL));
}

// ---- Setting up a prototype ----------------------------------------------------------------------------------------------------

// The bit numbers of the (up to two) abilities the design has, in order, in ability_slot (-1 for none).
static void fill_ability_slots(struct game_designwin *dw) {
    dw->ability_slot[0] = dw->ability_slot[1] = -1;
    for (int bit = 0; bit < 0x1d; bit++) {
        if (!(dw->abilities & (1 << bit))) continue;
        int k = 0;
        while (k < 2 && dw->ability_slot[k] >= 0) k++;
        if (k < 2) dw->ability_slot[k] = bit;
    }
}

// setup_veh(proto, flag): puts a prototype in the window's design. A prototype that exists is used (a basic one that is not psi and
// not number 15, or any of a faction's own); else the first unused place of the faction's sorted list, or the faction's first slot.
// A prototype in use gives the design its parts, abilities and name (the name its own if it has been named, which `name_proto` would
// not give it, else the default text). A free slot gives an empty design (flag 0) or one made of the faction's best land chassis,
// best weapon and best armor (flag 1), which consider_designs then improves.
static void UI_THIS designwin_setup_veh(struct game_designwin *dw, int proto, int flag) {
    int use = proto >= 0 && (game_protos[proto].flags & 1) &&
              (proto >= 0x40 || (game_weapons[game_protos[proto].weapon].offense >= 0 && proto != 0xf));
    if (use) {
        dw->proto = proto;
    } else {
        game_proto_sort_2(dw->faction);
        int count = *(int32_t *)text(SORTED_COUNT);
        const int32_t *list = (const int32_t *)text(SORTED_LIST);
        int i = 0;
        if (count > 0)
            for (; i < count; i++)
                if (!(game_protos[list[i]].flags & 1)) break;
        dw->proto = i != count ? list[i] : dw->faction << 6;
    }
    int p = dw->proto;
    dw->reactor = best_reactor(dw->faction);
    struct unit_proto *P = &game_protos[p];
    if (P->flags & 1) {
        P->flags &= ~0x80;
        dw->chassis = P->chassis;
        dw->weapon = P->weapon;
        dw->armor = P->armor;
        dw->abilities = (int32_t)P->abilities;
        dw->reactor = P->reactor;
        fill_ability_slots(dw);
        if ((P->flags & 2) && p >= 0x40) {
            // Named by the player: the name is the prototype's, unless it is what name_proto would give, when it is the
            // default text and the prototype is no longer named.
            strcpy(dw->name, P->name);
            char buf[0x50];
            name_proto(buf, p, dw->faction, dw->chassis, dw->weapon, dw->armor, (uint32_t)dw->abilities, dw->reactor);
            if (strcmp(dw->name, buf) == 0) {
                strcpy(dw->name, text(DW_NAME_NEW_A));
                P->flags &= ~2;
            }
        } else {
            P->flags &= ~2;
            strcpy(dw->name, text(DW_NAME_NEW_B));
        }
        dw->unused_14210 = 0;
        return;
    }
    dw->armor = 0;
    dw->weapon = 0;
    if (flag == 0) {
        dw->chassis = 0;
        dw->abilities = 0;
        dw->reactor = 1;
        dw->ability_slot[0] = dw->ability_slot[1] = -1;
        dw->unused_14210 = 0;
        return;
    }
    dw->abilities = 0;
    dw->chassis = 0;
    // The best land chassis the faction has the tech for (the fastest; the last of equals), the best weapon (the strongest attack
    // short of 99 and not psi) and the best armor.
    int best = 0, chosen = 0;
    for (int c = 0; c < 9; c++) {
        dw->chassis = c;
        if (has_tech(game_chassis[c].preq_tech, dw->faction) && game_chassis[c].triad == 0 && game_chassis[c].speed >= best) {
            best = game_chassis[c].speed;
            chosen = c;
        }
    }
    dw->chassis = chosen;
    best = 0, chosen = 0;
    for (int w = 0; w < 0x1a; w++) {
        dw->weapon = w;
        if (has_tech(game_weapons[w].preq_tech, dw->faction) && game_weapons[w].offense < 0x63 && game_weapons[w].offense >= best) {
            best = game_weapons[w].offense;
            chosen = w;
        }
    }
    dw->weapon = chosen;
    best = 0, chosen = 0;
    for (int a = 0; a < 0xe; a++) {
        dw->armor = a;
        if (has_tech(game_armor[a].preq_tech, dw->faction) && game_armor[a].defense >= best) {
            best = game_armor[a].defense;
            chosen = a;
        }
    }
    dw->armor = chosen;
    strcpy(dw->name, text(DW_NAME_NEW_C));
    struct design_suggestion *s = game_design_suggestion;
    s->weapon = dw->weapon;
    s->armor = dw->armor;
    s->chassis = dw->chassis;
    s->abilities = (uint32_t)dw->abilities;
    s->mode = 1;
    s->plan = -1;
    consider_designs(dw->faction);
    dw->weapon = s->weapon;
    dw->armor = s->armor;
    dw->chassis = s->chassis;
    dw->abilities = (int32_t)s->abilities;
    fill_ability_slots(dw);
    s->mode = 0;
    P->flags &= ~0x80;
    dw->unused_14210 = 0;
}

// center_stack(proto, redraw): puts stack_first so that the prototype in the sorted list is in the middle of the stack's tiles (five
// places before it), and draws the stack when asked and it moved. Nothing calls it.
static void UI_THIS designwin_center_stack(struct game_designwin *dw, int proto, int redraw) {
    game_proto_sort_2(dw->faction);
    int count = *(int32_t *)text(SORTED_COUNT);
    const int32_t *list = (const int32_t *)text(SORTED_LIST);
    for (int i = dw->stack_first; i < dw->stack_first + count; i++) {
        int at = i % count;
        if (proto != list[at]) continue;
        int old = dw->stack_first;
        dw->stack_first = (at + count - 5) % count;
        if (redraw && dw->stack_first != old) game_designwin_draw_stack(dw);
        return;
    }
}

#define PROLOGUE 0x55, 0x8b, 0xec  // push ebp; mov ebp, esp
#define SEH_PROLOGUE PROLOGUE, 0x6a, 0xff  // push -1 (the exception frame's)

// The group, with its instruction counts (from the disassembly, up to the next function): draw_info 378, draw_chassis 296,
// draw_weapon 374, draw_armor 332, draw_reactor 255, draw_special_1 216, draw_special_2 216, draw_vehicle 1787, on_redraw 169,
// center_stack 53, draw_stack 643, draw_flash 544, setup_veh 355, construct_vehicle 92 and the four construct_* that nothing calls
// (16, 26, 28, 28): about 5800.
const struct hook designwin_draw_hooks[] = {
    UI_HOOK(0x4346a0, designwin_draw_info, SEH_PROLOGUE, 0x68, 0x06, 0x40, 0x65, 0x00),  // thiscall, no args
    UI_HOOK(0x434bc0, designwin_draw_chassis, PROLOGUE, 0x83, 0xec, 0x74),  // 1 arg (a flag: 0)
    UI_HOOK(0x434f40, designwin_draw_weapon, PROLOGUE, 0x83, 0xec, 0x74),
    UI_HOOK(0x435400, designwin_draw_armor, PROLOGUE, 0x83, 0xec, 0x74),
    UI_HOOK(0x435800, designwin_draw_reactor, PROLOGUE, 0x83, 0xec, 0x70),
    UI_HOOK(0x435b30, designwin_draw_special_1, PROLOGUE, 0x83, 0xec, 0x20),
    UI_HOOK(0x435de0, designwin_draw_special_2, PROLOGUE, 0x83, 0xec, 0x20),
    UI_HOOK(0x436090, designwin_draw_vehicle, PROLOGUE, 0x81, 0xec, 0x90, 0x01, 0x00, 0x00),  // 1 arg; the largest function (1787 instructions)
    UI_HOOK(0x4379a0, designwin_on_redraw, PROLOGUE, 0x83, 0xec, 0x10),  // vtable slot 0x30; no args
    UI_HOOK(0x43bf50, designwin_construct_vehicle, 0x53, 0x56, 0x8b, 0xf1, 0x57, 0x33, 0xc9),  // only draw_vehicle calls it
    UI_HOOK(0x43c070, designwin_construct_chassis, 0x8b, 0x91, 0x0c, 0x42, 0x01, 0x00),  // the four construct_* have no caller (dead)
    UI_HOOK(0x43c0a0, designwin_construct_weapon, 0x8b, 0x81, 0x00, 0x42, 0x01, 0x00),
    UI_HOOK(0x43c0f0, designwin_construct_armor, PROLOGUE, 0x8b, 0x55, 0x08),  // 1 arg
    UI_HOOK(0x43c130, designwin_construct_reactor, 0x8b, 0x91, 0x08, 0x42, 0x01, 0x00),
    UI_HOOK(0x43d490, designwin_center_stack, PROLOGUE, 0x53, 0x56, 0x57),  // 2 args; no caller found (dead)
    UI_HOOK(0x43d510, designwin_draw_stack, SEH_PROLOGUE, 0x68, 0xe2, 0x46, 0x65, 0x00),
    UI_HOOK(0x43dd50, designwin_draw_flash, SEH_PROLOGUE, 0x68, 0xff, 0x46, 0x65, 0x00),
    UI_HOOK(0x43e490, designwin_setup_veh, PROLOGUE, 0x83, 0xec, 0x54),  // 2 args (prototype, flag)
};
const int designwin_draw_hook_count = UI_HOOK_COUNT(designwin_draw_hooks);

struct hook_module designwin_draw_module = {"designwin_draw", designwin_draw_hooks, UI_HOOK_COUNT(designwin_draw_hooks), NULL, NULL, -1};
