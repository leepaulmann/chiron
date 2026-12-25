// The help front end: the glue the game's screens call to open the Datalinks (the rebuilt Datalink window, datalink.c),
// and the builder of the help text for a technology. What is left of the "open the Datalinks at category X" family after
// the survey is one live function, rebuilt here; the rest is dead code in this build, listed below with the evidence, and
// three functions already quiet-hooked in engine/quiet.c, which keep their place there.
//
// open_help (0x44cb30) opens the Datalinks window plain: Datalink_exec on the global window (0x703ea0) with no category
// and no entry. The game calls it from five places (the menus of the info strip, the map, the battle window and the world
// map, and 0x486170), and Chiron's rebuilt screens call it through game_open_help for the same purpose (StatusWin's
// square-menu "Datalinks" and the units' and bases' "Help", InfoWin's menu "Help", PickTech's F1 and H keys); the hook
// serves both, as the game_* pointers are bound to the original's address, where the hook's jump stands.
//
// help_tech_info (0x44b9e0) builds, into the shared text buffer (0x9b86a0), the lines that say what a technology gives:
// links into the Datalinks for every reactor, chassis, weapon, defense, ability, unit prototype, facility, secret project,
// social choice and further technology whose prerequisite is the tech, the number a chassis, weapon or defense carries in
// brackets, the note that a facility is made obsolete, and (through the TECHHECK reader below) the lines the game's own
// help file holds for the tech. Every line is handed to a callback: with a mode of 0 or more each item is handed on its
// own (the New Tech window's four panes fill that way, one mode each: 0 the buildings, 1 the technologies, 2 the parts,
// 3 the social choices, the records at 0x946020 and the TECHHECK lines); with a mode below
// zero the items of each kind are gathered into one line behind a heading of their kind (the popup the glue at 0x44c7f0
// shows). The third argument (the faction) is never read by the original. Quirk kept: the social choices and the records
// at 0x946020 are handed over without the buffer being emptied between them, so a technology that unlocks two of them
// hands the first line over again, with the second appended.
//
// help_tech_lines (0x44b380), the TECHHECK reader: opens the #TECHHECK section of the help file named at 0x691b00 and
// walks its twenty lines. The first nineteen belong, in order, to fixed conditions — seven words (0x949774...0x94978c),
// the tech record's own flag bits at 0x94f358 + 0x2c*tech (bits 0, 1, 2, 3, 4, 6, 7 and 8), and four more words
// (0x9497c8, 0x9497dc, 0x9497e0, 0x9a683c) — and a line is handed over when its condition names the tech. The twentieth
// is a template: for each terraforming action (the records at 0x691880) the tech unlocks, its name is put in the parse
// slot and the template, with the slot filled, is handed over. Then come the records at 0x9a6840 (0xc each, the tech at
// +8): each names a string of its own (at +0) that is built into "mark label: name" and handed over. Before the first
// line a lone mark ("^") is handed over once, but only when the caller's mode word (0x684634) is -1, the list mode.
//
// The rest of the "open the Datalinks at category X" family never runs. Ten thunks (0x44c880 Tech, 0x44c910 Weapon,
// 0x44c940 Defense, 0x44c980 Chassis, 0x44c9b0 Facility, 0x44c9e0 Project, 0x44ca10 Ability, 0x44ca40 Social,
// 0x44ca70 Faction, 0x44cad0 Unit — each Datalink_exec with its category and the caller's entry, the Project one with 0x46
// added, as its ids begin at 70) are held only in a "kind table" at 0x945a60 (.bss) that the static initializer 0x590500
// fills from the immediate stores of 0x590c20. The only readers of that table are the methods of a menu-item class
// (0x590d10, 0x590d40 and the chooser 0x590dc0, which is also the one caller of 0x44cb40), and nothing in the executable
// calls those or holds their addresses: no call reaches them, no data word names them (checked over the whole image, code
// and data alike), so the class, the table and everything dispatched through it are unreachable. The popups the game
// really shows (the right-click menus) are the x_pop family (0x5bf310/0x5bf330), which does not use the kind table. With
// the class dead, 0x44ca90 (the "DATALINKS" popup: x_pop2 on the faction's own help file and the section named
// "DATALINKS") has no caller of its own either, nor have 0x44c860/0x44c870 (which write the word at 0x7591c4 that nothing
// reads) and 0x44c970; 0x44cb40's only effect is a store to 0x7591ac, which nothing reads even where it does run. They
// are kept below as written-out copies, in the unproven table, off.
//
// help_topic (0x44cb60) opens the Datalinks at a category and an entry (the Console's Help menu, 0x701..0x70e, and the base
// screen's production help), and help_project (0x44c9e0) at a secret project's page (category 11, the project's id plus
// 0x46: their ids begin at 70), which production opens for the player when a project is completed. Both are rebuilt here
// and hooked; quiet.c's holds of them stay chained in front, since a player may open the Datalinks from inside a diplomacy
// talk and the Datalink window allocates, which a check cannot put back. 0x44c7f0 help_tech_info_2 stays a quiet hook in
// engine/quiet.c; 0x44c7d0, the popup callback 0x44c7f0
// pushes, belongs to that held path and stays with it, and the second glue pair 0x44c830/0x44c820 has no caller at all.
// The bare `ret` padding between the thunks (0x44c8a0...0x44cb20) is referenced by nothing and is not hooked; a
// three-byte function (0x44c970) cannot take the five-byte jump anyway.
//
// Proven by planted wrong values that changed snaps: open_help opened at another category than the first Concept
// (tests/scenes/help_open.scene), help_tech_info's plant put a comma where the line mark belongs (every pane of the
// New Tech window changed, tests/scenes/newtechwin.scene), and help_tech_lines' plant handed every line of the section
// over whatever its condition (pane 3 flooded). The clean runs of both scenes match, newtechwin_special's (another
// technology, whose panes hold the parts and the buildings) with them.
//
// Differences from the original that can't be seen: the numbers are written with snprintf, not _itoa. Differences from
// OpenSMACX/Thinker: they have none of these bodies; the field and table names are our own.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/game.h"

#include "datalink.h"
#include "help.h"
#include "ui.h"

// The global Datalink window and its exec (the entry the help glue opens the window through; the hook datalink.c puts
// there leads the call back to Chiron's own).
enum { DATALINK = 0x703ea0, DATALINK_EXEC = 0x429180 };
// The game strings and data the glue reads by address.
enum { STR_DATALINKS = 0x68469c, FACTION_FILE = 0x946a54, FACTION_REC = 0x59c, X_POP2 = 0x5bf330 };
// Popup words of the game's that only the dead glue touches.
enum { POPUP_WORD_A = 0x7591ac, POPUP_WORD_B = 0x7591c4 };

// Opens the Datalinks at a category and an entry in it.
static void datalink_at(int category, int entry) {
    ((void(UI_THIS *)(void *, int, int))(uintptr_t)game_va(DATALINK_EXEC))(game_at(DATALINK), category, entry);
}

// ---- open_help ------------------------------------------------------------------------------------------------------

// The game's open_help (0x44cb30): the Datalinks plain, at the first Concept.
static void help_open(void) { datalink_at(0, 0); }

// 0x44cb60: the Datalinks at a category and an entry.
static void help_topic(int category, int entry) { datalink_at(category, entry); }

// 0x44c9e0: the Datalinks at a secret project's page.
static void help_project(int project) { datalink_at(11, project + 0x46); }

// ---- The dead glue, written out -------------------------------------------------------------------------------------

// 0x44c860: sets the popup word at 0x7591c4.
static void help_flag_set(int v) { *(int32_t *)game_at(POPUP_WORD_B) = v; }

// 0x44c870: flips the low bit of the same word.
static void help_flag_toggle(void) { *(int32_t *)game_at(POPUP_WORD_B) ^= 1; }

// 0x44ca90: the "DATALINKS" popup — a menu read from the faction's own help file, the section the game's string names.
static void help_datalinks_popup(int faction) {
    char **file = (char **)game_at(FACTION_FILE + FACTION_REC * faction);
    ((void (*)(char **, const char *, int))(uintptr_t)game_va(X_POP2))(file, (const char *)game_at(STR_DATALINKS), 0);
}

// 0x44cb40: keeps the index of the menu item the dead chooser landed on (in a word nothing reads).
static void help_menu_index(int v) {
    if (v >= 0) *(int32_t *)game_at(POPUP_WORD_A) = v;
}

// The category thunks the dead kind table would dispatch: Datalink_exec with the category fixed and the caller's entry.
static void help_open_tech(int entry) { datalink_at(14, entry); }
static void help_open_weapon(int entry) { datalink_at(6, entry); }
static void help_open_defense(int entry) { datalink_at(7, entry); }
static void help_open_chassis(int entry) { datalink_at(4, entry); }
static void help_open_facility(int entry) { datalink_at(10, entry); }
static void help_open_ability(int entry) { datalink_at(8, entry); }
static void help_open_social(int entry) { datalink_at(12, entry); }
static void help_open_faction(int entry) { datalink_at(15, entry); }
static void help_open_unit(int entry) { datalink_at(3, entry); }

// ---- The help text of a technology ----------------------------------------------------------------------------------

// The strings the text is put together from, read from the game's data: the mark that begins a line, the comma between
// the items of a list, the colon after a heading, the brackets around a number, the space, and the Datalinks link.
enum {
    STR_MARK = 0x684638, STR_SEP = 0x682e90, STR_COLON = 0x682e94, STR_CLOSE = 0x682e98, STR_OPEN = 0x682e9c,
    STR_SPACE = 0x682820, STR_LINK = 0x683544, STR_EQ = 0x683540, STR_GT = 0x68353c, STR_TECHHECK = 0x68463c,
};
// The heading of each kind of item: a slot of the game's label table (the byte offsets the original reads into the
// table the word at 0x9b90f8 points at, over four).
enum {
    LBL_REACTOR = 0x234 / 4, LBL_CHASSIS = 0x120 / 4, LBL_WEAPON = 0x124 / 4, LBL_DEFENSE = 0x128 / 4,
    LBL_ABILITY = 0x12c / 4, LBL_PROTO = 0x318 / 4, LBL_FACILITY = 0x110 / 4, LBL_SOCIAL = 0x118 / 4,
    LBL_SPECIAL = 0x4cc / 4, LBL_OBSOLETE = 0x4dc / 4, LBL_TECH = 0x130 / 4, LBL_VALUE = 0x310 / 4,
    LBL_VALUE_2 = 0x200 / 4, LBL_TECHHECK = 0x7c8 / 4,
};

// A line handed over by the builders (the original passes the shared buffer's address).
typedef void (*help_line_fn)(const char *);

static void help_tech_lines(help_line_fn cb, int tech);

static char *line_buf(void) { return game_str_buffer; }
static const char *text(uint32_t addr) { return (const char *)game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put32(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
// A string of the game's tables, from the string id a record's word holds.
static const char *name_of(uint32_t rec) { return game_strings_get(game_strings, (char *)(uintptr_t)word(rec)); }
static const char *label(int slot) { return game_label(slot); }

static void cat(const char *s) { strcat(line_buf(), s); }
static void cat_num(int v) {
    char digits[16];
    snprintf(digits, sizeof digits, "%d", v);
    cat(digits);
}

// A Datalinks link: "$LINK<name=id>", the id made of the category and the entry as the Datalinks names them.
static void link(int category, int entry, const char *name) {
    char id[16];
    snprintf(id, sizeof id, "%d", datalink_make_id(category, entry));
    cat(text(STR_LINK));
    cat(name);
    cat(text(STR_EQ));
    cat(id);
    cat(text(STR_GT));
}

// Which of the walks below a mode makes (help.h); the gates the original branches by at 0x44b9ef, 0x44c268,
// 0x44c428, 0x44c645 and 0x44c792.
int help_tech_info_walks(int mode) {
    int walks = 0;
    if (mode < 0 || mode == 2) walks |= HELP_WALK_PARTS;
    if (mode < 0 || mode == 0) walks |= HELP_WALK_FACILITIES;
    if (mode < 0 || mode == 3) walks |= HELP_WALK_SOCIAL;
    if (mode < 0 || mode == 1) walks |= HELP_WALK_TECHS;
    if (mode < 0 || mode == 3) walks |= HELP_WALK_TECHHECK;
    return walks;
}

// The start of an item: in list mode a heading before the first item of a kind and a comma between the items, in the
// single modes the line mark alone.
static void item_start(int mode, int any, int slot) {
    if (mode < 0) {
        if (any)
            cat(text(STR_SEP));
        else {
            cat(text(STR_MARK));
            cat(label(slot));
            cat(text(STR_COLON));
        }
    } else {
        cat(text(STR_MARK));
    }
}

// The game's help_tech_info (0x44b9e0). The faction argument is the original's unused third one.
static void help_tech_info(help_line_fn cb, int tech, int faction, int mode) {
    (void)faction;
    char *b = line_buf();
    int any = 0;
    b[0] = 0;
    int walks = help_tech_info_walks(mode);

    // The parts and the units (the list mode and pane 2).
    if (walks & HELP_WALK_PARTS) {
        for (int i = 0; i < 4; i++) {  // the reactors (their ids begin at 1)
            uint32_t rec = 0x9527f8 + 0xc * i;
            if (*(int16_t *)game_at(rec + 8) != tech) continue;
            item_start(mode, any, LBL_REACTOR);
            link(5, i + 1, name_of(rec));
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);
        any = 0, b[0] = 0;

        for (int i = 0; i < 9; i++) {  // the chassis, with their speed in brackets
            uint32_t rec = 0x94a330 + 0x90 * i;
            if (*(int16_t *)game_at(rec + 0x8e) != tech) continue;
            item_start(mode, any, LBL_CHASSIS);
            link(4, i, name_of(rec));
            cat(text(STR_SPACE));
            put32(0x7591a8, 0x62);
            put32(0x7591a4, word(rec));
            cat(text(STR_OPEN));
            cat_num(*(uint8_t *)game_at(rec + 0x48));
            cat(text(STR_CLOSE));
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);
        any = 0, b[0] = 0;

        for (int i = 0; i < 26; i++) {  // the weapons, with their value in brackets
            uint32_t rec = 0x94ae60 + 0x10 * i;
            if (*(int16_t *)game_at(rec + 0xc) != tech) continue;
            item_start(mode, any, LBL_WEAPON);
            link(6, i, name_of(rec));
            cat(text(STR_SPACE));
            put32(0x7591a8, 0x63);
            put32(0x7591a4, word(rec));
            cat(text(STR_OPEN));
            int v = *(int8_t *)game_at(rec + 8);
            if (v < 0)
                cat(label(LBL_VALUE));
            else if (*(uint8_t *)game_at(rec + 0xa) >= 3)
                cat(label(LBL_VALUE_2));
            else
                cat_num(v);
            cat(text(STR_CLOSE));
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);
        any = 0, b[0] = 0;

        for (int i = 0; i < 14; i++) {  // the defenses, with their value in brackets
            uint32_t rec = 0x94f278 + 0x10 * i;
            if (*(int16_t *)game_at(rec + 0xc) != tech) continue;
            item_start(mode, any, LBL_DEFENSE);
            link(7, i, name_of(rec));
            cat(text(STR_SPACE));
            put32(0x7591a8, 0x64);
            put32(0x7591a4, word(rec));
            cat(text(STR_OPEN));
            int v = *(int8_t *)game_at(rec + 8);
            if (v < 0)
                cat(label(LBL_VALUE));
            else
                cat_num(v);
            cat(text(STR_CLOSE));
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);
        any = 0, b[0] = 0;

        for (int i = 0; i < 29; i++) {  // the special abilities
            uint32_t rec = 0x9ab538 + 0x1c * i;
            if (*(int16_t *)game_at(rec + 0x18) != tech) continue;
            item_start(mode, any, LBL_ABILITY);
            link(8, i, name_of(rec));
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);

        // The unit prototypes in use whose tech this is (their names lie in the records themselves).
        any = 0, b[0] = 0;
        for (int i = 0; i < 64; i++) {
            uint32_t rec = 0x9ab868 + 0x34 * i;
            if (!(*(uint8_t *)game_at(rec + 0x30) & 1)) continue;
            if (*(int16_t *)game_at(rec + 0x32) != tech) continue;
            item_start(mode, any, LBL_PROTO);
            link(3, i, (const char *)game_at(rec));
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);
    }

    // The base facilities and, from id 70, the secret projects (one run of records; pane 0 walks them).
    if (walks & HELP_WALK_FACILITIES) {
        any = 0, b[0] = 0;
        for (int id = 1; 0x9a4bb0 + 0x30 * (id - 1) < 0x9a64a0; id++) {
            uint32_t rec = 0x9a4bb0 + 0x30 * (id - 1);
            int by_preq = word(rec - 4) == tech, by_obsolete = word(rec) == tech;
            if (!by_preq && !by_obsolete) continue;
            item_start(mode, any, LBL_FACILITY);
            if (by_obsolete) cat(text(STR_OPEN));
            link(10 + (id >= 0x46 ? 1 : 0), id, name_of(rec - 0x18));
            if (by_obsolete) {
                cat(text(STR_SPACE));
                cat(label(LBL_OBSOLETE));
                cat(text(STR_CLOSE));
            }
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);
    }

    // The social choices the tech unlocks, and the records at 0x946020 (pane 3): both handed over without the buffer
    // being emptied in between, as the original does.
    if (walks & (HELP_WALK_SOCIAL)) {
        b[0] = 0;
        int id_base = 1;
        for (uint32_t group = 0x94b014; group < 0x94b364; group += 0xd4, id_base += 5) {
            for (int k = 0; k < 4; k++) {
                if (tech != word(group + 4 * k - 0x10)) continue;
                item_start(mode, b[0] != 0, LBL_SOCIAL);
                link(12, id_base + k, name_of(group + 4 * k));
                if (b[0]) cb(b);
            }
        }
        b[0] = 0;
        for (uint32_t rec = 0x946020; rec < 0x9460e4; rec += 0x1c) {
            if (word(rec + 8) != tech) continue;
            item_start(mode, b[0] != 0, LBL_SPECIAL);
            cat(name_of(rec));
            if (b[0]) cb(b);
        }
    }

    // The technologies this one leads to (pane 1).
    if (walks & HELP_WALK_TECHS) {
        any = 0, b[0] = 0;
        for (int i = 0; i < 89; i++) {
            uint32_t rec = 0x94f380 + 0x2c * i;
            if (word(rec - 4) != tech && word(rec) != tech) continue;
            item_start(mode, any, LBL_TECH);
            link(14, i, name_of(rec - 0x24));
            any = b[0] != 0;
            if (mode >= 0 && any) {
                cb(b);
                any = 0;
                b[0] = 0;
            }
        }
        if (mode < 0 && any) cb(b);
    }

    // The TECHHECK lines of the help file (the list mode and pane 3).
    if (walks & HELP_WALK_TECHHECK) {
        put32(0x684634, mode);
        help_tech_lines(cb, tech);
        put32(0x684634, -1);
    }
}

// ---- The TECHHECK reader -------------------------------------------------------------------------------------------

// Hands a line of the section over, with the lone mark before the first of them when the caller is the list mode.
static void techheck_line(help_line_fn cb) {
    if (!word(0x7591bc) && word(0x684634) == -1) {
        cb(text(STR_MARK));
        put32(0x7591bc, 1);
    }
    cb(*game_text_line);
}

// The game's reader (0x44b380): the #TECHHECK section of the help file, its lines handed over for the tech.
static void help_tech_lines(help_line_fn cb, int tech) {
    if (tech >= 0x59) return;
    put32(0x7591bc, 0);
    if (game_text_open(*(char **)game_at(0x691b00), (char *)text(STR_TECHHECK))) return;

    // Nineteen lines, each bound to a condition on the tech: seven words, the tech record's flag bits, four more words.
    static const uint32_t before[] = {0x949774, 0x949778, 0x94977c, 0x949780, 0x949784, 0x949788, 0x94978c};
    static const uint32_t after[] = {0x9497c8, 0x9497dc, 0x9497e0, 0x9a683c};
    static const int32_t bits[] = {1, 2, 4, 8, 0x10, 0x40, 0x80, 0x100};
    for (size_t i = 0; i < sizeof before / sizeof before[0]; i++) {
        game_text_get();
        if (tech == word(before[i])) techheck_line(cb);
    }
    int32_t flags = word(0x94f358 + 0x2c * tech);
    for (size_t i = 0; i < sizeof bits / sizeof bits[0]; i++) {
        game_text_get();
        if (flags & bits[i]) techheck_line(cb);
    }
    for (size_t i = 0; i < sizeof after / sizeof after[0]; i++) {
        game_text_get();
        if (tech == word(after[i])) techheck_line(cb);
    }

    // The twentieth line, a template: once for every terraforming action the tech unlocks, its name in the parse slot.
    game_text_get();
    strcpy(line_buf(), *game_text_line);
    for (int k = 0; k < 19; k++) {
        if (tech != word(0x691880 + 0x20 * k)) continue;
        game_parse_say(0, word(0x96c8a8 + 12 * k), -1, -1);
        game_parse_string(line_buf(), *game_text_line);
        techheck_line(cb);
    }

    // The records at 0x9a6840: "mark label: name", copied over the reader's line and handed over.
    for (uint32_t rec = 0x9a6840; rec < 0x9a68ac; rec += 0xc) {
        if (tech != word(rec + 8)) continue;
        line_buf()[0] = 0;
        cat(text(STR_MARK));
        cat(label(LBL_TECHHECK));
        cat(text(STR_COLON));
        cat(name_of(rec));
        strcpy(*game_text_line, line_buf());
        techheck_line(cb);
    }
}

// ---- Hooks ----------------------------------------------------------------------------------------------------------

static const struct hook help_hooks[] = {
    UI_HOOK(0x44cb30, help_open, 0x6a, 0x00, 0x6a, 0x00, 0xb9, 0xa0, 0x3e, 0x70, 0x00),  // push 0; push 0; mov ecx
    UI_HOOK(0x44b9e0, help_tech_info, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00),  // push; mov; sub
    UI_HOOK(0x44b380, help_tech_lines, 0x55, 0x8b, 0xec, 0x51, 0x56),                    // push; mov; push; push
    UI_HOOK(0x44cb60, help_topic, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c),                    // push; mov; mov eax, [ebp+12]
    UI_HOOK(0x44c9e0, help_project, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
};

// Nothing in the executable reaches these (see the file's header): the kind table at 0x945a60 that holds nine of them
// is filled at start-up and read only by the dead menu-item class, and the others have no caller at all. A plant in any
// of them can change no snap, so they stay off.
static const struct hook help_unproven[] __attribute__((unused)) = {
    UI_HOOK(0x44c860, help_flag_set, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),                       // push; mov; mov
    UI_HOOK(0x44c870, help_flag_toggle, 0x83, 0x35, 0xc4, 0x91, 0x75, 0x00, 0x01),              // xor [word], 1
    UI_HOOK(0x44c880, help_open_tech, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44c910, help_open_weapon, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44c940, help_open_defense, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44c980, help_open_chassis, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44c9b0, help_open_facility, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44ca10, help_open_ability, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44ca40, help_open_social, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44ca70, help_open_faction, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44cad0, help_open_unit, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xb9, 0xa0, 0x3e, 0x70, 0x00),
    UI_HOOK(0x44ca90, help_datalinks_popup, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x6a, 0x00),    // push; mov; mov; push
    UI_HOOK(0x44cb40, help_menu_index, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x85, 0xc0),         // push; mov; mov; test
};

struct hook_module help_module = {"help", help_hooks, UI_HOOK_COUNT(help_hooks), NULL, NULL, -1};
