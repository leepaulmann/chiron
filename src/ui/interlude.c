// The interlude player: the screen that tells a chapter of the story (the first native attack on a base, the first mind
// worms, a base taken, the turn-75 tech, the alien factions' own chapters and the rest). game_interlude (0x5230e0, rebuilt
// here too) decides whether a chapter is due and puts its words together, and holds the player on an object of this class
// built on its stack: a GraphicWin over the whole screen with a string list and a Buffer
// for the picture. The show reads the chapter's text into the list (the alien factions' from the file INTERLUDEA, the
// others' from the game's script file, the section the label names), loads the credits' picture (credits.pcx, or
// credits2.pcx when the screen is not 800 wide), lays out the rectangle the text is written in and runs the window's
// modal loop; the redraw copies the picture to the middle of the window and writes the text over it. A click or a key
// ends the loop, and the show closes the window and drops the text and the picture.
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): all its functions are here and
// CHIRON_SKIP=interlude gives them all back. The object keeps the original's layout, the toolkit is called directly, and
// what it draws, in what order, and what it writes are the original's.
//
// The close (0x45f640: the window closed, the text dropped and the picture let go) is uirec.c's, checked by its sweep
// against recorders, and called here by its game address. Left with the original: the destructor (0x45f740), the deleting destructor (0x45f710) and the Buffer's deleting destructor (0x45f910). game_interlude inlines the
// destructor (the close, then the Buffer's and the list's destructors) on each of its ways out, where the close finds
// nothing left to do (the show has done the same, or nothing was shown), so no scene sees a plant in it; the class's own
// destructors are reached only through the vtable and the exception unwinding, which nothing reaches for an object on the
// stack.
//
// Checked by tests/scenes/interlude.scene (open entries interlude_0, interlude_21, interlude_a1 in scene.c), and
// interlude_vars.scene (a chapter's words: the variables game_interlude fills in, a notice before the chapter, the
// chapters it declines).
//
// In shadow mode quiet.c's held hook on game_interlude stays in front of all of this (hooks_apply chains it), so a check
// holds the call and makes it after, as it did the original's.
//
// The code after game_interlude's end (0x523b50 to 0x523c57: turn 75's chapter and the Ascent's message) is a piece of
// the turn's phase that nothing calls by address; turn.c has it, and logicrec.c hooks the copy at 0x523b50 itself.
//
// Odd things the original does that are kept: the redraw tests its object for null before it takes the Buffer's address
// (it cannot be); the list's head saved by the constructor is put back only by the destructor, which the game's inlined
// copy on its ways out does too.
//
// Differences from the original that can't be seen: the exception frames are not reproduced; the show empties the list
// with strlist_remove_all where the original has the same loop inline.
// Differences from OpenSMACX/Thinker: they have none of these functions' bodies; the names here are our own.
#include "interlude.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/buffer.h"
#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/base.h"
#include "../engine/game.h"
#include "../engine/score.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/win.h"

// ---- Pure parts ---------------------------------------------------------------------------------------------

void interlude_text_rect_1(int32_t r[4]) {
    int32_t dy = (r[3] - r[1]) / -6, dx = (r[2] - r[0]) / -6;
    r[0] -= dx, r[2] += dx;
    r[1] -= dy, r[3] += dy;
    r[2] += (r[2] - r[0]) / -3;
    if (r[0] >= 0x19) r[0] = 0x19;
}

void interlude_text_rect_2(int32_t r[4], int lower, int text_h) {
    if (lower) r[1] += 0x32, r[3] += 0x32;
    int32_t off = (r[3] - r[1] - text_h) / 2;
    r[1] += off, r[3] += off;
}

// ---- The object -----------------------------------------------------------------------------------------------

struct game_interlude {
    struct game_win win;       // 0x0: a GraphicWin over the whole screen
    struct game_buffer buf;    // 0x444
    GAME_PAD(0x9cc, 0xa14);
    struct ui_rect text_rect;  // 0xa14: where the text is written
    uint8_t list[0x30];        // 0xa24: a StringList with its virtual base (at 0x28 into it): the chapter's text
    struct game_buffer pic;    // 0xa54: the picture
};
GAME_AT(struct game_interlude, buf, 0x444);
GAME_AT(struct game_interlude, text_rect, 0xa14);
GAME_AT(struct game_interlude, list, 0xa24);
GAME_AT(struct game_interlude, pic, 0xa54);
_Static_assert(sizeof(struct game_interlude) == 0xfdc, "layout of the game's interlude player");

enum { VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8 };
enum { VTABLE_WIN = 0x66c708, VTABLE_BUF = 0x66c700 };
// The string list's vtables (the list's own and its part's, the base class's own and its part's), its virtual base's
// table pointer and vtable, and the C++ runtime's word the virtual base keeps and clears.
enum { SL_VTABLE = 0x6698c4, SL_PART_VTABLE = 0x6698c0, SL_BASE_VTABLE = 0x6693a4, SL_BASE_PART = 0x6693a0, SL_VBPTR = 0x66b0ec,
       SL_VB_VTABLE = 0x6693ac, SL_HEAD = 0x9b3374 };

enum {
    SCREEN_W = 0x9b7b1c,
    SCREEN_H = 0x9b7b20,
    TEXT_COLOR = 0x68a5a4,   // the text's colour
    FONTS = 0x945770,        // Font *: the text's fonts, the first, then 0x9457fc and 0x9457f8
    FONT_2 = 0x9457fc,
    FONT_3 = 0x9457f8,
    SCRIPT_FILE = 0x691b08,  // char *: the game's script file
    CURRENT_FACTION = 0x939284,
    FACTION_RULES = 0x946f58,  // each faction's rules flags (0x59c apart); 0x80: an alien faction
    S_PICTURE = 0x685380,
    S_PICTURE_2 = 0x68538c,
    S_ALIEN_FILE = 0x68539c,
    S_LOWER_1 = 0x6853a8,    // the two chapters whose text stands lower
    S_LOWER_2 = 0x6853b4,
};

static char *text(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }

static struct game_strlist *list_of(struct game_interlude *il) { return (struct game_strlist *)il->list; }

// The part's vtable, found through the virtual base's table as the original finds it.
static void list_set_part(struct game_interlude *il, uint32_t vtable) {
    const int32_t *vbtable = (const int32_t *)(uintptr_t)list_of(il)->vbptr;
    *(uint32_t *)(il->list + 4 + vbtable[1]) = vtable;
}

// ---- Life cycle -------------------------------------------------------------------------------------------------

static void *UI_THIS interlude_ctor(struct game_interlude *il) {
    graphic_win_ctor(&il->win);
    uint32_t *head = game_at(SL_HEAD);
    struct game_strlist *l = list_of(il);
    l->vbptr = (void *)(uintptr_t)game_va(SL_VBPTR);
    *(uint32_t *)(il->list + 0x28) = game_va(SL_VB_VTABLE);
    *(uint32_t *)(il->list + 0x2c) = *head;
    *head = 0;
    l->vtable = (void **)(uintptr_t)game_va(SL_BASE_VTABLE);
    list_set_part(il, game_va(SL_BASE_PART));
    l->head = NULL, l->cur = NULL, l->count = 0, l->idx = 0;
    *(uint32_t *)(il->list + 0x18) = 0;
    l->vtable = (void **)(uintptr_t)game_va(SL_VTABLE);
    list_set_part(il, game_va(SL_PART_VTABLE));
    buffer_ctor(&il->pic);
    il->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    il->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    return il;
}

// ---- Showing ----------------------------------------------------------------------------------------------------

static void UI_THIS interlude_show(struct game_interlude *il, char *label) {
    struct game_strlist *l = list_of(il);
    graphic_win_close(&il->win);
    strlist_remove_all(l);
    l->idx = 0;
    buffer_close(&il->pic);
    graphic_win_init(&il->win, 0, 0, word(SCREEN_W), word(SCREEN_H), NULL, 0, NULL, NULL, NULL);
    struct game_buffer *b = &il->buf;
    buffer_set_text_color(b, word(TEXT_COLOR), -1, 1, 1);
    buffer_set_text_color2(b, word(TEXT_COLOR), -1, 1, 1);
    buffer_set_text_color3(b, word(TEXT_COLOR), -1, 1, 1);
    buffer_set_text_color_hyper(b, 2, -1, 1, 1);
    buffer_set_font(b, *(struct font **)game_at(FONTS), *(struct font **)game_at(FONT_2), *(struct font **)game_at(FONT_3), NULL);
    buffer_load_pcx(&il->pic, text(word(SCREEN_W) == 800 ? S_PICTURE : S_PICTURE_2), NULL, 0xa, 0xec);
    if (word(FACTION_RULES + 0x59c * word(CURRENT_FACTION)) & 0x80) game_stringlist_load(l, text(S_ALIEN_FILE), label, 1, 0);
    else game_stringlist_load(l, *(char **)game_at(SCRIPT_FILE), label, 1, 0);

    int32_t r[4];
    memcpy(r, b->full, sizeof r);
    // The text stands on the picture: on a screen larger than the picture, where the original writes it from the window's left
    // edge, its place is worked out as on a 1024x768 screen and moved with the picture.
    int dx = ui_centred(r[2], 0x400), dy = ui_centred(r[3], 0x300);
    if (dx) r[2] = 0x400;
    if (dy) r[3] = 0x300;
    interlude_text_rect_1(r);
    int lower = !strcmp(label, text(S_LOWER_1)) || !strcmp(label, text(S_LOWER_2));
    int text_h = buffer_write_strings_height(b, (struct str_list *)l, r[2] - r[0], 0);
    interlude_text_rect_2(r, lower, text_h);
    il->text_rect = (struct ui_rect){r[0] + dx, r[1] + dy, r[2] + dx, r[3] + dy};

    UI_VCALL(void(UI_THIS *)(void *, int, int, int), il, VT_SET_MODAL, 0, 0, 0);
    graphic_win_close(&il->win);
    strlist_remove_all(l);
    l->idx = 0;
    buffer_close(&il->pic);
    game_do_all_draws();
}

// The redraw (the window's slot 0x30): the picture copied to the middle of the window, and the text written over it.
static void UI_THIS interlude_on_redraw(struct game_interlude *il) {
    struct game_buffer *b = il ? &il->buf : NULL;
    int pw = il->pic.width, ph = -il->pic.neg_height;
    buffer_copy_full(&il->pic, b, 0, 0, (il->buf.width - pw) / 2, (-il->buf.neg_height - ph) / 2, pw, ph);
    buffer_write_strings(&il->buf, (struct str_list *)il->list, il->text_rect.left, il->text_rect.top,
                         il->text_rect.right - il->text_rect.left, 0);
}

// ---- Input --------------------------------------------------------------------------------------------------

// A key or the left button pressed ends the modal loop; the key is taken (1).
static int UI_THIS interlude_on_key_down(struct game_interlude *il, int key) {
    (void)key;
    UI_VCALL(void(UI_THIS *)(void *), il, VT_RELEASE_MODAL);
    return 1;
}
static void UI_THIS interlude_on_left_down(struct game_interlude *il, int x, int y) {
    (void)x, (void)y;
    UI_VCALL(void(UI_THIS *)(void *), il, VT_RELEASE_MODAL);
}

// ---- game_interlude ---------------------------------------------------------------------------------------------

enum {
    NET_GAME = 0x93f660,
    DIPLO_BUSY = 0x93fab4,        // non-zero while the talks are on (diplomacy_ends clears it)
    SKIP_RULE = 0x200000,         // a rules bit (0x9a649c): no chapters at all
    SKIP_PREF = 0x40000,          // a preferences bit: the chapter is marked seen but not shown
    STATE_NO_CHAPTERS = 0x10,     // a game_state bit (the scenario editor's)
    TEXT_BUF = 0x9b86a0,
    S_FUNGBOY = 0x68b52c,         // the faction file whose players never see a chapter
    S_EPILOGUE = 0x68b534, S_EPILOGUE2 = 0x68b540, S_EPILOGUE3 = 0x68b54c, S_INTERLUDE_NOTICE = 0x68b558,
    S_CARETAKE = 0x68b564,        // the faction (search key) whose Planet names are the second pair
    S_INTERLUDE = 0x68b570,
    L_PLANET_A = 1127, L_PLANET_B = 1128, L_PLANET_C = 1129, L_PLANET_D = 1130,
    CLOSE = 0x45f640,             // the player's close (uirec.c's)
    VB_DTOR = 0x4066c0,           // the string list's virtual base's destructor
    CHAPTER_ALIEN = 0x20,         // chapter numbers from here on are the alien factions'
};

typedef char *(__attribute__((stdcall)) * case_fn)(char *);
static void upper(char *s) { (*(case_fn *)game_at(0x66931c))(s); }  // CharUpperA, through the game's import
static void lower(char *s) { (*(case_fn *)game_at(0x669344))(s); }  // CharLowerA

// The destructor game_interlude inlines on each of its ways out, in the three forms its paths take. Each starts with the
// window's and Buffer's vtables put back, the close and the picture's destructor, and ends with the list's virtual base's
// vtable and the string head the constructor saved put back, and the GraphicWin's destructor.
static void end_begin(struct game_interlude *il) {
    il->win.vtable = (void **)(uintptr_t)game_va(VTABLE_WIN);
    il->buf.vtable = (void **)(uintptr_t)game_va(VTABLE_BUF);
    ((void(UI_THIS *)(void *))(uintptr_t)game_va(CLOSE))(il);
    game_buffer_dtor(&il->pic);
}
static void end_tail(struct game_interlude *il) {
    *(uint32_t *)(il->list + 0x28) = game_va(SL_VB_VTABLE);
    *(uint32_t *)game_at(SL_HEAD) = *(uint32_t *)(il->list + 0x2c);
    game_graphic_win_dtor(&il->win);
}
// The way out before anything is shown: the virtual base's destructor.
static void end_early(struct game_interlude *il) {
    end_begin(il);
    ((void(UI_THIS *)(void *))(uintptr_t)game_va(VB_DTOR))(il->list + 0x28);
    end_tail(il);
}
// The list emptied as its own class, then (`base_too`) as its base class, or closed (strlist_close, given the virtual
// base's place 0x1c into the list).
static void end_list(struct game_interlude *il, int base_too) {
    struct game_strlist *l = list_of(il);
    end_begin(il);
    l->vtable = (void **)(uintptr_t)game_va(SL_VTABLE);
    list_set_part(il, game_va(SL_PART_VTABLE));
    strlist_remove_all(l);
    l->idx = 0;
    if (base_too) {
        l->vtable = (void **)(uintptr_t)game_va(SL_BASE_VTABLE);
        list_set_part(il, game_va(SL_BASE_PART));
        strlist_remove_all(l);
        l->idx = 0;
    } else {
        strlist_close(il->list + 0x1c);
    }
    end_tail(il);
}

static int is_alien(int faction) { return (game_faction_defs[faction].rule_flags & RULE_FLAG_ALIEN) != 0; }

// game_interlude (0x5230e0): chapter `id` of the story, if it is due. Chapters below 0x20 are the human factions', those
// from 0x20 the alien factions' (Alien Crossfire); each is shown once a game (a bit of game_interlude_state, chapter 6
// marking 1 and 4 seen too, the alien chapter 3 marking 4) and never in a network game, during the talks, to a player of
// the other kind, with the scenario editor's state bit or the rules' bit set, or to a faction whose file is FUNGBOY. With
// the preferences' bit set the chapter is marked seen without showing. `notice` (1 to 4) puts up a message first
// (INTERLUDE, or EPILOGUE, EPILOGUE2 or EPILOGUE3); `text` fills variable 5. The variables: 0 to 2 the year, 1 then the
// years since landing (in hundreds for chapter 20), 0 and 1 the leader's title and name, 8 and 9 the Assistant's and the
// scientist's names, 3 the leader's name in lower case, 2 the faction's best base (its size, 999 more with the
// headquarters), 4 unless `no_second` the best other (size and twice its energy surplus, the best base counting 1), 6
// and 7 two of Planet's names (another pair for the Caretakers). The chapter shown is INTERLUDE<n> (n less 0x20 for the
// alien chapters).
static void game_interlude_impl(int id, char *text_5, int notice, int no_second) {
    struct game_interlude il;
    interlude_ctor(&il);
    int32_t *seen = game_interlude_state;
    if (word(NET_GAME) || word(DIPLO_BUSY)) {
        end_early(&il);
        return;
    }
    int me = *game_current_faction;
    if (id < CHAPTER_ALIEN ? (*seen & (1 << id)) || is_alien(me) : (*seen & (1 << (id - CHAPTER_ALIEN))) || !is_alien(me)) {
        end_early(&il);
        return;
    }
    if ((*game_state & STATE_NO_CHAPTERS) || (*game_rules & SKIP_RULE)) {
        end_early(&il);
        return;
    }
    char *buf = text(TEXT_BUF);
    buf[0] = 0;
    strcat(buf, game_faction_defs[me].filename);
    upper(buf);
    if (!strcmp(buf, text(S_FUNGBOY))) {
        end_early(&il);
        return;
    }
    if (id < CHAPTER_ALIEN) *seen |= 1 << id;
    if (id == 6) *seen |= 0x12;
    if (*game_preferences & SKIP_PREF) {
        end_early(&il);
        return;
    }
    int turn = *game_turn;
    game_parse_num(0, game_year(turn));
    game_parse_num(1, game_year(turn));
    game_parse_num(2, game_year(turn));
    buf[0] = 0;
    if (notice) {
        uint32_t label = notice == 2 ? S_EPILOGUE : notice == 3 ? S_EPILOGUE2 : notice == 4 ? S_EPILOGUE3 : S_INTERLUDE_NOTICE;
        strcat(buf, text(label));
        game_x_pop2(*(char **)game_at(SCRIPT_FILE), buf, 0);
    }
    game_parse_num(1, game_year(turn) - game_year(0));
    if (id == 20) game_parse_num(1, (game_year(turn) - game_year(0)) / 100);

    struct faction_def *def = &game_faction_defs[*game_current_faction];
    *game_parse_plural = 0, *game_parse_gender = def->leader_female;
    game_parse_says(0, def->leader_title, -1, -1);
    def = &game_faction_defs[*game_current_faction];
    *game_parse_plural = 0, *game_parse_gender = def->leader_female;
    game_parse_says(1, def->leader_name, -1, -1);
    game_parse_says(8, game_faction_defs[*game_current_faction].assistant_name, -1, -1);
    game_parse_says(9, game_faction_defs[*game_current_faction].scientist_name, -1, -1);
    def = &game_faction_defs[*game_current_faction];
    buf[0] = 0;
    *game_parse_plural = 0, *game_parse_gender = def->leader_female;
    strcat(buf, def->leader_name);
    lower(buf);
    game_parse_says(3, buf, -1, -1);

    // The faction's best base. (The original leaves the best one's number unset until a base is found; the second
    // loop only reads it for the faction's own bases, so one has always been found by then.)
    int best = 0, best_base = -1;
    for (int i = 0; i < *game_base_count; i++) {
        struct base *b = &game_bases[i];
        if (b->faction != *game_current_faction) continue;
        int score = b->pop_size;
        int off;
        uint32_t mask;
        bitmask(FAC_HEADQUARTERS, &off, &mask);
        if (b->facilities_built[off] & mask) score += 999;
        if (score > best) {
            best = score, best_base = i;
            game_parse_says(2, b->name, -1, -1);
        }
    }
    if (!no_second) {
        int top = 0;
        for (int i = 0; i < *game_base_count; i++) {
            struct base *b = &game_bases[i];
            if (b->faction != *game_current_faction) continue;
            int score = b->pop_size + b->surplus[RESOURCE_ENERGY] * 2;
            if (i == best_base) score = 1;
            if (score >= top) {
                top = score;
                game_parse_says(4, b->name, -1, -1);
            }
        }
    }
    if (text_5) game_parse_says(5, text_5, -1, -1);
    buf[0] = 0;
    strcat(buf, game_faction_defs[*game_current_faction].search_key);
    upper(buf);
    if (strcmp(buf, text(S_CARETAKE))) {
        game_parse_says(6, game_label(L_PLANET_A), -1, -1);
        game_parse_says(7, game_label(L_PLANET_D), -1, -1);
    } else {
        game_parse_says(6, game_label(L_PLANET_B), -1, -1);
        game_parse_says(7, game_label(L_PLANET_C), -1, -1);
    }

    me = *game_current_faction;
    if (id >= CHAPTER_ALIEN) {
        if (!is_alien(me)) {
            end_list(&il, 0);
            return;
        }
        id -= CHAPTER_ALIEN;
        if (id == 3) *seen |= 0x10;
    } else if (is_alien(me)) {
        end_early(&il);
        return;
    }
    *seen |= 1 << id;
    char num[0x50];
    buf[0] = 0;
    strcat(buf, text(S_INTERLUDE));
    snprintf(num, sizeof num, "%d", id);
    strcat(buf, num);
    interlude_show(&il, buf);
    end_list(&il, 1);
}

static const struct hook interlude_hooks[] = {
    UI_HOOK(0x5230e0, game_interlude_impl, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // push ebp; mov ebp, esp; mov eax, fs:0
    UI_HOOK(0x45f200, interlude_ctor, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x16, 0x58, 0x65, 0x00),  // push -1; push handler
    UI_HOOK(0x45f2e0, interlude_show, 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x57),                    // push ecx; push ebx; ...
    UI_HOOK(0x45f5c0, interlude_on_redraw, 0x56, 0x8b, 0xf1, 0x85, 0xf6),                            // push esi; mov esi, ecx; test esi, esi
    // mov eax, [ecx]; call [eax+0xe8] (release_modal)
    UI_HOOK(0x45f6f0, interlude_on_key_down, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
    UI_HOOK(0x45f700, interlude_on_left_down, 0x8b, 0x01, 0xff, 0x90, 0xe8, 0x00, 0x00, 0x00),
};

struct hook_module interlude_module = {"interlude", interlude_hooks, UI_HOOK_COUNT(interlude_hooks), NULL, NULL, -1};
