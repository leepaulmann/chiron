// The scenario editor's screens: the editor switched on (Ctrl+K, HELP's 0x600), its faction picker (editor_who), the
// diplomacy editor (a window class of its own, built on the stack), the editor's questions about factions, rules, the
// scenario and its victory, the unit editor (from the map's, the status panel's and the base screen's right-click menus
// and Ctrl+Shift+F1), the unit killer and the unit maker, the view-as-faction picker and the tech editor; the map's
// terrain painter (MapWin_editor, menu_proc's 0xa20 and 0xa21, the map's clicks and drags in the editor); and the base
// screen's editor ('e' on the base screen in the editor: a menu of what can be changed about the base, with its lists of
// facilities, projects and bases to copy facilities from or to).
//
// None of these but the diplomacy editor is a class: they are the Console's (C8 of console.md) and free functions that
// build a Popup on their stack with its constructor (0x4048a0), run it (base_pop_exec_3) and take it apart. The originals
// inline the Popup's destructor, each path its own way (some members through their destructor wrappers, some inline,
// the vtable stores between); here every path takes the Popup apart with its destructor (0x406c00), which makes the same
// calls. The diplomacy editor is a GraphicWin with a Font, a list box of factions, a group of check boxes and five buttons
// (one never set up), 0x5944 bytes, built on editor_diplomacy's stack with the game's vtable (0x66e964), so its virtual
// handlers (on_button_clicked 0x4d9de0, the list's choice 0x4da740) are reached through the game's vtable, which points at
// the hooked addresses; its destructor (0x4e2240) is the game's.
//
// The toolkit and the game's other functions are called at their game addresses (most are hooked by Chiron's own
// modules, and quiet.c keeps its holds on the popups' loader and runner in shadow mode).
//
// One module (CHIRON_SKIP=scened gives them all back); no shadow checks: the scenes are the check.
//
// Differences from the original that can't be seen: the Popups are taken apart by their destructor (see above), the
// faction picker inside editor_diplomacy and custom_my_faction is started through the loader itself, not its five-argument
// wrapper 0x43ef70 (which adds the sixth argument 0), the base editor's menu is taken apart by the PullDown's destructor
// and its Popup (built first, used by two of its commands) by the Popup's, and the exception frames are not reproduced.
// Differences from OpenSMACX/Thinker: neither has these bodies. The names are console.md's guesses, confirmed from the
// bodies (the diplomacy editor's methods are named here by what they do).
//
// The editor's map and faction commands (0x4e0120..0x4e1fff, menu_proc's 0x608..0x60c, 0x618, 0x619 and 0xa10..0xa54,
// and the editor's number keys): a faction's energy, the year, a faction's file read again, a faction eliminated, a
// landmark named, the paint modes and the lists that pick them (minor landmarks, terrain items, the brush), the map made
// flat or round, the climate, the generator, the seed and the seeded items, the map's ownership cleared, its items
// stripped, fungus, rocks, the natural landmarks placed or removed, undo and redo, and the editor's protection. They are
// the Console's methods. A quirk kept: editor_fungus counts the seven sight copies of each square in a Console word
// (+0x23bd4) that is the game's player faction (0x939284), so clearing the fungus leaves the player at 8. The original
// then crashes, and so does Chiron, at the same read: council_votes (0x52ad30, called by the info panel) takes the
// "faction 8" bonus count from 0x949c3c, which is past the faction tables in the landmark names, and on the autosave's
// map walks text's worth of bonuses until it reads off the image's end (0xa0c000). scened_mapcmd.scene takes the other
// answer for that reason.
//
// 0x4da760 (a two-sided treaty switch by check box, the twin of 0x4da7e0 for the treaty word) has no caller in the game:
// it is hooked in uilife2.c and checked there against spies of the check box and the treaty calls. Not hooked: of the
// map commands, editor_map_save (0xa00, 0x4e09e0) opens the Windows file dialog (save_map, 0x5abb90, always uses it, and Chiron does not provide it), and
// editor_build_world (9, 0xa31, 0x4e0fd0), editor_build_world_hidden (0, 0xa32, 0x4e10c0) and editor_world (0xa50,
// 0x4e1290) build a new world, which is not repeatable between two runs, so no scene compares them; these four are rebuilt
// and left unhooked. editor_map_load (0xa01, 0x4e0a00) is hooked: its file box is the game's own now (src/ui/savedlg.c),
// and tests/scenes/savedlg_map.scene loads two maps through it; the world map's flag 4 left unset and the maps not drawn
// again each changed "map-loaded" and later snaps (the counts it clears, the loader has cleared already).
#include "scened.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../engine/game.h"
#include "../engine/menu.h"
#include "../engine/win.h"

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret (*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

// ---- Pure parts ----------------------------------------------------------------------------------------------------

static uint32_t put(uint32_t v, uint32_t bit, int on) { return on ? v | bit : v & ~bit; }

uint32_t scened_personality_pack(uint32_t c, const struct scened_personality *p) {
    for (int i = 0; i < 4; i++) c = put(c, 1u << i, p->emphasis[i] != 0);
    c = put(c, 0x10, p->fight > 0);
    c = put(c, 0x20, p->fight < 0);
    c = put(c, 0x40, p->flags & 0x800000);
    c = put(c, 0x80, p->flags & 0x400000);
    c = put(c, 0x100, p->flags & 0x1000000);
    c = put(c, 0x200, p->flags & 0x2000000);
    c = put(c, 0x400, p->flags_ext & 0x20);
    return c;
}

void scened_personality_unpack(uint32_t c, struct scened_personality *p) {
    p->flags &= 0xfc3fffff;
    p->flags_ext &= ~0x20u;
    for (int i = 0; i < 4; i++) p->emphasis[i] = (c >> i) & 1;
    int more = (c & 0x10) != 0, less = (c & 0x20) != 0;
    p->fight = more && !less ? 1 : less && !more ? -1 : 0;
    if (c & 0x40) p->flags |= 0x800000;
    if (c & 0x80) p->flags |= 0x400000;
    if (c & 0x100) p->flags |= 0x1000000;
    if (c & 0x200) p->flags |= 0x2000000;
    if (c & 0x400) p->flags_ext |= 0x20;
}

// The strategy's check bits, in order: seven of the flags, then six of flags_ext.
static const uint32_t STRATEGY_FLAGS[7] = {0x4000000, 0x8000000, 0x10000000, 0x80000000, 0x40000000, 0x20000000, 0x200000};
static const uint32_t STRATEGY_EXT[6] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x40};

uint32_t scened_strategy_pack(uint32_t c, uint32_t flags, uint32_t ext) {
    for (int i = 0; i < 7; i++) c = put(c, 1u << i, flags & STRATEGY_FLAGS[i]);
    for (int i = 0; i < 6; i++) c = put(c, 0x80u << i, ext & STRATEGY_EXT[i]);
    return c;
}

void scened_strategy_unpack(uint32_t c, uint32_t *flags, uint32_t *ext) {
    *flags &= 0x3dfffff;
    *ext &= 0xffffffa0;
    for (int i = 0; i < 7; i++)
        if (c & (1u << i)) *flags |= STRATEGY_FLAGS[i];
    for (int i = 0; i < 6; i++)
        if (c & (0x80u << i)) *ext |= STRATEGY_EXT[i];
}

// The rules' check bits 0..15 and the rules bit each stands for; bit 11 is checked when the rules bit is clear.
static const uint32_t RULES_BITS[16] = {0x800, 0x2,    0x8,   0x4,  0x1000, 0x1,  0x10,   0x20,
                                        0x4000, 0x200, 0x40,  0x100, 0x2000, 0x8000, 0x80, 0x400};
enum { RULES_INVERTED = 11 };

uint32_t scened_rules_pack(uint32_t rules, uint32_t view) {
    uint32_t c = 0;
    for (int i = 0; i < 16; i++) {
        int on = (rules & RULES_BITS[i]) != 0;
        if (i == RULES_INVERTED) on = !on;
        c = put(c, 1u << i, on);
    }
    c = put(c, 0x10000, view & 0x800000);
    c = put(c, 0x20000, view & 0x1000000);
    return c;
}

void scened_rules_unpack(uint32_t c, uint32_t *rules, uint32_t *view) {
    for (int i = 0; i < 16; i++) {
        int on = (c >> i) & 1;
        if (i == RULES_INVERTED) on = !on;
        if (on) *rules |= RULES_BITS[i];
    }
    if (c & 0x10000) *view |= 0x800000;
    if (c & 0x20000) *view |= 0x1000000;
}

// The scenario rules' check bits 0..14: a bit of the rules word, or (scen set) of the scenario word.
static const struct { uint32_t bit; uint8_t scen; } SCEN_RULES[15] = {
    {0x200000, 0}, {0x400000, 0}, {0x800000, 0}, {0x4000000, 0}, {0x2000000, 0}, {0x80000000, 0}, {0x40000, 0}, {0x20000, 0},
    {0x10000, 0},  {0x1, 1},      {0x2, 1},      {0x1000000, 0}, {0x100000, 0},  {0x4, 1},        {0x8, 1},
};

uint32_t scened_scen_rules_pack(uint32_t c, uint32_t rules, uint32_t scen) {
    for (int i = 0; i < 15; i++) c = put(c, 1u << i, (SCEN_RULES[i].scen ? scen : rules) & SCEN_RULES[i].bit);
    return c;
}

void scened_scen_rules_unpack(uint32_t c, uint32_t *rules, uint32_t *scen) {
    *rules &= 0x7808ffff;
    *scen &= 0xfffffff0;
    for (int i = 0; i < 15; i++)
        if (c & (1u << i)) *(SCEN_RULES[i].scen ? scen : rules) |= SCEN_RULES[i].bit;
}

// The victory conditions' check bits 0..12: a bit of the rules word, or (view set) of the view flags.
static const struct { uint32_t bit; uint8_t view; } VICTORY[13] = {
    {0x8000000, 0},  {0x10000000, 0}, {0x40000, 1},    {0x40000000, 0}, {0x20000000, 0}, {0x2000000, 1}, {0x4000000, 1},
    {0x8000, 1},     {0x80000000, 1}, {0x20000000, 1}, {0x40000000, 1}, {0x80000, 0},    {0x80000, 1},
};

uint32_t scened_victory_pack(uint32_t c, uint32_t rules, uint32_t view) {
    for (int i = 0; i < 13; i++) c = put(c, 1u << i, (VICTORY[i].view ? view : rules) & VICTORY[i].bit);
    return c;
}

void scened_victory_unpack(uint32_t c, uint32_t *rules, uint32_t *view) {
    *rules &= 0x87f7ffff;
    *view &= 0x19f37fff;
    for (int i = 0; i < 13; i++)
        if (c & (1u << i)) *(VICTORY[i].view ? view : rules) |= VICTORY[i].bit;
}

// A unit's check bits 0..5 and the flags bit each stands for; bit 6 is the state's 0x100.
static const uint16_t VEH_FLAGS[6] = {0x20, 0x80, 0x100, 0x200, 0x40, 0x400};

uint32_t scened_veh_pack(uint32_t c, uint16_t flags, uint32_t state) {
    for (int i = 0; i < 6; i++) c = put(c, 1u << i, flags & VEH_FLAGS[i]);
    return put(c, 0x40, state & 0x100);
}

void scened_veh_unpack(uint32_t c, uint16_t *flags, uint32_t *state) {
    *flags &= 0xf81f;
    *state &= ~0x100u;
    for (int i = 0; i < 6; i++)
        if (c & (1u << i)) *flags |= VEH_FLAGS[i];
    if (c & 0x40) *state |= 0x100;
}

void scened_diplo_layout(struct scened_diplo_layout *l, int width, struct ui_rect frame) {
    l->title = (struct ui_rect){frame.left + 4, frame.top + 4, frame.right - 4, frame.top + 4 + 0x14};
    l->list_box = (struct ui_rect){4, 0x1f, width / 3 - 4, 0x172};
    int half = width / 2;
    l->check_box = (struct ui_rect){half + 4, 0x1f, half * 2 - 4, 0x172};
    int left = frame.left + 4, bottom = frame.bottom - 4;
    int span = frame.right - 4 - left + 2;
    int step = span / 4;  // rounded towards zero, as the original's shift with its sign correction
    int right = step + left - 2;
    for (int i = 0; i < 4; i++) {
        l->button[i] = (struct ui_rect){left, bottom - 0x14, right, bottom};
        int d = right - left + 2;
        left += d;
        right += d;
    }
}

// ---- The game's data ------------------------------------------------------------------------------------------------

enum {
    CONSOLE = 0x9156b0,
    PLAYER = 0x939284,     // the Console's faction
    UNIT_MODE = 0x939288,  // the Console is moving a unit
    CON_VEH = 0x93928c,    // and which
    RING = 0x9392b8,       // the cursor ring's index; its squares' x (0x9392c0) and y (0x939340)
    RING_X = 0x9392c0,
    RING_Y = 0x939340,
    NET_GAME = 0x93f660,
    HOTSEAT = 0x93a95c,
    RULES = 0x9a649c,
    VIEW = 0x9a64c0,       // 0x40 the editor, 0x80 its view of everything
    DIFFICULTY = 0x9a64c4,
    HUMANS = 0x9a64e8,     // a byte: a bit per human faction
    ALIVE = 0x9a64e9,      // a byte: a bit per faction in the game
    SCEN_WORD = 0x9a681c,
    VICTORY_PICK = 0x9a6814,
    PARAM_7 = 0x9a6800,
    RULES_SAVED = 0x94b470, VIEW_SAVED = 0x94b474,  // the preferences' copies
    PARAMS = 0x94b4c0,     // the six scenario numbers (then 0x9a6800)
    POP_STYLE = 0x6a721c,  // the popups' style word: 6 for the editor's lists
    CHECKS = 0x9bc06c,     // X_pop's check boxes
    POP_BUTTON = 0x9bc070, // the button the last question was left with
    STR = 0x9b86a0,        // a text buffer the editor builds lines in
    EDITS = 0x9bb5e8,      // the popups' edit fields, 0x100 apart
    GENDER = 0x9bbfec, PLURAL = 0x9bbff0,
    NETMSG = 0x805338,
    PANE = 0x7b0cb8,       // the editor's pane (slot 4 shows, 8 hides)
    SCREEN = 0x7d392c, SCREEN_KIND = 0x7ae778,
    IFACE_GROUPS = 0x7cd098,
    WORLD_WIN = 0x8e9f60,
    PLANWIN = 0x6a7628,
    NET_DAEMON = 0x93cd90,
    MORALE_LABELS = 0x952328,  // seven pairs: a morale's label, and its label for native life
    DIFF_LABELS = 0x96c85c,    // six difficulty labels
    VICTORY_ITEMS = 0x9a4b98,  // 64 lines 0x30 apart: each one's text handle first
    // The editor's own remembered choices.
    VEH_FACTION = 0x688350, VEH_MORALE = 0x688354, VEH_ALL = 0x90db8c, VEH_PROTO = 0x90db90,
    TECH_FACTION = 0x688358, TECH_LAST = 0x68835c,
    MAPWIN_WINS = 0x7d3c3c,  // the eight map windows (0 the Console)
    LANGUAGE = 0x9bc054,
};
// The labels of script.txt (as their names' addresses).
enum {
    S_NOT_IN_NET = 0x688f3c, S_EDITOR_ASK = 0x688f48, S_EDITOR_ON = 0x688f54, S_EDITOR_OFF = 0x688f60,
    S_EDITWHO = 0x688f6c, S_DIPLO_NUM = 0x688f78, S_DIPLO_ATROC = 0x688f88, S_RESET_FACTION = 0x688f98,
    S_RESET_TECH = 0x688fa4, S_PERSONALITY = 0x688fb4, S_STRATEGY = 0x688fc0, S_RULES = 0x688fcc,
    S_SCEN_RULES = 0x688fd4, S_VICTORY = 0x688fe0, S_VICTORY_LIST = 0x688fec, S_PARAMS = 0x688ff4,
    S_MY_FACTION = 0x689000, S_DIFF = 0x68900c, S_PICK_EDIT = 0x689018, S_EDIT_VEH = 0x689024,
    S_VEH_MORALE = 0x68902c, S_VEH_STATS = 0x689038, S_VEH_STATS_2 = 0x689044, S_VEH_FACTION = 0x689050,
    S_VEH_HOME = 0x68905c, S_PICK_KILL = 0x689068, S_KILL = 0x689074, S_MAKE_VEH = 0x689080,
    S_VIEW = 0x68908c, S_VIEW_ALL_1 = 0x689098, S_VIEW_ALL_2 = 0x6890a0, S_VIEW_ALL_3 = 0x6890a8,
    S_VIEW_ALL_ASK = 0x6890ac, S_VIEW_HUMAN = 0x6890c0, S_TECH = 0x6890d0, S_TECH_SEP = 0x6890dc,
    S_SPACE = 0x682820, S_OPEN = 0x682e9c, S_CLOSE = 0x682e98,
};
enum { FACTION_DEF = 0x59c, FACTION_DATA = 0x20cc, VEH_SIZE = 0x34, PROTO_SIZE = 0x34, BASE_SIZE = 0x134 };
enum { PROTO_FUNGAL_TOWER = 0x13, PROTO_SPORE_LAUNCHER = 0xf, VIEW_ALL = 0x63, NO_HOME = 9999 };

static char *text(uint32_t addr) { return (char *)game_at(addr); }
static int32_t *word(uint32_t addr) { return (int32_t *)game_at(addr); }
static uint8_t *byte(uint32_t addr) { return (uint8_t *)game_at(addr); }
static uint8_t *def(int f) { return (uint8_t *)game_faction_defs + FACTION_DEF * f; }
static uint8_t *fdata(int f) { return (uint8_t *)game_factions + FACTION_DATA * f; }
static int32_t *fword(int f, uint32_t off) { return (int32_t *)(fdata(f) + off); }
static uint8_t *veh(int v) { return (uint8_t *)game_vehs + VEH_SIZE * v; }
static uint8_t *proto(int p) { return (uint8_t *)game_protos + PROTO_SIZE * p; }
static char *label(int i) { return game_label(i); }

// A faction's noun, and the grammar of the next word set from it, as each list line and parse_says of the editor does.
static char *noun(int f) {
    *word(GENDER) = *(int32_t *)(def(f) + 0x2fc);
    *word(PLURAL) = *(int32_t *)(def(f) + 0x300);
    return (char *)def(f) + 0x2e4;
}

static void strcat_(char *d, const char *s) { CDECL_FN(char *, 0x645470, char *, const char *)(d, s); }
static void strcpy_(char *d, const char *s) { CDECL_FN(char *, 0x645460, char *, const char *)(d, s); }
static void itoa_(int v, char *buf) { CDECL_FN(char *, 0x64fc88, int, char *, int)(v, buf, 10); }
static int atoi_(uint32_t edit) { return game_atoi(text(edit)); }
static void parse_says(int slot, char *s) { game_parse_says(slot, s, -1, -1); }

// A number put into a parse slot as text, through the text buffer, as the editor does for its edit fields.
static void parse_number(int slot, int value) {
    char num[0x50];
    text(STR)[0] = 0;
    itoa_(value, num);
    strcat_(text(STR), num);
    parse_says(slot, text(STR));
}

static int x_pop(uint32_t label_addr) { return game_x_pop(text(label_addr), 0); }
static int x_pop_checks(uint32_t label_addr) { return CDECL_FN(int, 0x5bf3f0, char *, int, int)(text(label_addr), 0x41, 0); }
static void undo_save(void) { CDECL_FN(void, 0x5abf20, void)(); }
static void draw_tile(int x, int y) { game_draw_tile(x, y, 1); }
static void update_data(void) { game_console_update_data(game_at(CONSOLE), 0); }
static void panels_redraw(void) { CDECL_FN(void, 0x58ee50, void)(); }

static void pane_show(int show) {
    void *pane = game_at(PANE);
    if (show) UI_VCALL(void(UI_THIS *)(void *, int), pane, 4, 0);
    else UI_VCALL(void(UI_THIS *)(void *), pane, 8);
}

// ---- The Popup on the stack -----------------------------------------------------------------------------------------

enum { STACK_POPUP = 0x5400, POP_DIALOGS = 0x21d0, POP_EDITS = 0x22c8, POP_SELECT = 0xa44, POP_BUTTON_ = 0x3100 };

static void pop_open(uint8_t *p) { game_popup_ctor(p); }
static void pop_close(uint8_t *p) { game_popup_dtor(p); }
static void pop_start(uint8_t *p, uint32_t label_addr, int flags) {
    game_popup_start(p, game_pop_file, text(label_addr), -1, 0, flags, 0);
}
static int pop_exec(uint8_t *p) { return game_base_pop_exec_3(p, 0, 0); }
static void pop_item(uint8_t *p, char *s, int id) { game_dialogs_item(p + POP_DIALOGS, s, id); }
static void pop_select(uint8_t *p, int id) { *(int32_t *)(p + POP_SELECT) = id; }
static void pop_edit(uint8_t *p, char *caption, char *value, int len) {
    THIS_FN(void, 0x611f80, void *, char *, char *, int)(p + POP_EDITS, caption, value, len);
}

// The faction list most commands open first: factions from `first` to 7 by noun, `chosen` selected when not negative.
static void faction_items(uint8_t *p, int first, int chosen) {
    for (int f = first; f < 8; f++) pop_item(p, noun(f), f);
    if (chosen >= 0) pop_select(p, chosen);
}

// A faction picked from a Popup of its own (the inline copies of editor_who in editor_diplomacy, custom_my_faction,
// editor_veh and editor_tech); `first` is the first faction listed.
static int pick_faction(int chosen, int first) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    *word(POP_STYLE) = 6;
    pop_start(p, S_EDITWHO, 0x40);
    faction_items(p, first, chosen);
    int r = pop_exec(p);
    *word(POP_STYLE) = 0;
    pop_close(p);
    return r;
}

// ---- editor_on, editor_who ------------------------------------------------------------------------------------------

// editor_on (0x4d9970, the Console's): the scenario editor switched on or off. In a network or hotseat game, unless the
// view flags already allow it (0x61, or the debug flag 0x1000), the player is told no (a NetMsg) and nothing changes.
// Unless the editor has been on before (0x60), the player is asked first. The editor bit 0x40 is switched and 0x20 (it
// has been on) set; the scenario's undo point is taken when the rules ask (0x400); the player is told it is on (and
// everything shown, 0x80) or off; the pane shown when on with the view and the screen is not a kind that hides it, else
// hidden; the menu bar updated for the selected unit, the interface's mode button set (0x3ea in the editor's view, else
// 0x3e9), everything recounted and drawn again.
static void UI_THIS editor_on(uint8_t *c) {
    int32_t v = *word(VIEW);
    if ((*word(NET_GAME) || *word(HOTSEAT)) && !(v & 0x61) && !(v & 0x1000)) {
        game_netmsg_pop(game_at(NETMSG), text(S_NOT_IN_NET), 5000, 0, 0);
        return;
    }
    if (!(v & 0x60)) {
        if (!x_pop(S_EDITOR_ASK)) return;
        v = *word(VIEW);
    }
    v = (v ^ 0x40) | 0x20;
    *word(VIEW) = v;
    if (*word(RULES) & 0x400) game_auto_save();
    if (*word(VIEW) & 0x40) {
        game_netmsg_pop(game_at(NETMSG), text(S_EDITOR_ON), 5000, 0, 0);
        v = *word(VIEW) | 0x80;
    } else {
        game_netmsg_pop(game_at(NETMSG), text(S_EDITOR_OFF), 5000, 0, 0);
        v = *word(VIEW) & ~0x80;
    }
    *word(VIEW) = v;
    pane_show((v & 0x80) && (v & 0x40) && !word(SCREEN_KIND)[*word(SCREEN)]);
    THIS_FN(void, 0x460dd0, void *, int)(c + 0x22a2c, *(int32_t *)(c + 0x23bdc));
    v = *word(VIEW);
    THIS_FN(void, 0x62b870, void *, int, int)(game_at(IFACE_GROUPS), (v & 0x40) && (v & 0x80) ? 0x3ea : 0x3e9, 1);
    game_set_dirty();
    game_draw_map(1);
    THIS_FN(void, 0x5d5a70, void *)(game_at(WORLD_WIN));
    panels_redraw();
    game_console_update_data(c, 0);
}

// editor_who (0x4d9ad0): a faction picked from a list of factions `first` to 7 (EDITWHO), `chosen` selected first when
// not negative. Answers the faction, or below 0 for none.
static int __attribute__((stdcall)) editor_who(int chosen, int first) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    *word(POP_STYLE) = 6;
    pop_start(p, S_EDITWHO, 0x40);
    faction_items(p, first, chosen);
    int r = pop_exec(p);
    *word(POP_STYLE) = 0;
    pop_close(p);
    return r;
}

// ---- The diplomacy editor -------------------------------------------------------------------------------------------

struct diplo_win {
    uint8_t win[0x444];     // 0x0: the GraphicWin's Win
    uint8_t buf[0x30];      // 0x444: its Buffer, whose frame is at 0x474
    struct ui_rect frame;   // 0x474
    GAME_PAD(0x484, 0xa14);
    int32_t width, height;  // 0xa14
    int32_t faction;        // 0xa1c: whose relations are edited
    int32_t other;          // 0xa20: with whom (the list's choice)
    uint8_t font[0x28];     // 0xa24: a Font
    uint8_t list[0xb54];    // 0xa4c: a ListBox of the other factions
    uint8_t checks[0xb28];  // 0x15a0: a group of check boxes, one per treaty or agenda bit
    uint8_t ok[0xb4c];      // 0x20c8: the buttons: OK (-1)
    uint8_t unused[0xb4c];  // 0x2c14: never set up
    uint8_t reset[0xb4c];   // 0x3760: 1, reset the relations
    uint8_t number[0xb4c];  // 0x42ac: 2, the faction's integrity number
    uint8_t atroc[0xb4c];   // 0x4df8: 3, its two atrocity counts
};
GAME_AT(struct diplo_win, frame, 0x474);
GAME_AT(struct diplo_win, width, 0xa14);
GAME_AT(struct diplo_win, faction, 0xa1c);
GAME_AT(struct diplo_win, font, 0xa24);
GAME_AT(struct diplo_win, list, 0xa4c);
GAME_AT(struct diplo_win, checks, 0x15a0);
GAME_AT(struct diplo_win, ok, 0x20c8);
GAME_AT(struct diplo_win, reset, 0x3760);
GAME_AT(struct diplo_win, atroc, 0x4df8);
_Static_assert(sizeof(struct diplo_win) == 0x5944, "layout of the diplomacy editor");

enum { VT_SHOW = 0x4, VT_SET_MODAL = 0xe4, VT_RELEASE_MODAL = 0xe8, VT_REDRAW = 0xf8 };
enum { DIPLO_VTABLE = 0x66e964, DIPLO_VTABLE_BUF = 0x66e95c };
enum { STATUS = 0x18, AGENDA = 0x38 };  // the faction record's treaty and agenda words, one per other faction
enum { AGENDA_CHECK = 0x80000000 };      // a check box's id for an agenda bit has this added

// A part of a virtual base of a toolkit object (the list box, the check box group): its offset is the vbtable's entry.
static uint8_t *vbase(uint8_t *o, int slot) { return o + ((int32_t *)*(void **)o)[slot]; }

static int32_t *status_of(struct diplo_win *w) { return fword(w->faction, STATUS + 4 * w->other); }
static int32_t *agenda_of(struct diplo_win *w) { return fword(w->faction, AGENDA + 4 * w->other); }
static int checked(struct diplo_win *w, uint32_t id) {
    return THIS_FN(int, 0x60ec10, void *, uint32_t)(w->checks, id);
}

typedef void (*pair_fn)(int a, int b, uint32_t bit);
static void treaty_on(int a, int b, uint32_t bit) { CDECL_FN(void, 0x55b870, int, int, uint32_t)(a, b, bit); }
static void treaty_off(int a, int b, uint32_t bit) { CDECL_FN(void, 0x55b760, int, int, uint32_t)(a, b, bit); }

// A treaty bit set from its check box on both sides (0x55b870, 0x55b760) when the box and the word differ.
static void apply_treaty_pair(struct diplo_win *w, uint32_t bit) {
    int on = checked(w, bit);
    int has = (*status_of(w) & bit) != 0;
    if (on && !has) treaty_on(w->faction, w->other, bit);
    else if (!on && has) treaty_off(w->faction, w->other, bit);
}

// 0x4da760: the same, with no caller in the game: hooked in uilife2.c and checked there against spies of the calls it makes.
void UI_THIS diplo_treaty_pair(struct diplo_win *w, uint32_t bit) { apply_treaty_pair(w, bit); }

// 0x4da7e0: an agenda bit from its check box on both sides (0x55ba80, 0x55b820).
static void UI_THIS diplo_agenda_pair(struct diplo_win *w, uint32_t bit) {
    int on = checked(w, bit | AGENDA_CHECK);
    int has = (*agenda_of(w) & bit) != 0;
    if (on && !has) CDECL_FN(void, 0x55ba80, int, int, uint32_t)(w->faction, w->other, bit);
    else if (!on && has) CDECL_FN(void, 0x55b820, int, int, uint32_t)(w->faction, w->other, bit);
}

// 0x4da870: a treaty bit from its check box on this faction's side only (set_treaty).
static void UI_THIS diplo_treaty_one(struct diplo_win *w, uint32_t bit) {
    int on = checked(w, bit);
    int has = (*status_of(w) & bit) != 0;
    if (on && !has) game_set_treaty(w->faction, w->other, bit, 1);
    else if (!on && has) game_set_treaty(w->faction, w->other, bit, 0);
}

// 0x4da900: an agenda bit from its check box on this faction's side only (set_agenda).
static void UI_THIS diplo_agenda_one(struct diplo_win *w, uint32_t bit) {
    int on = checked(w, bit | AGENDA_CHECK);
    int has = (*agenda_of(w) & bit) != 0;
    if (on && !has) game_set_agenda(w->faction, w->other, bit, 1);
    else if (!on && has) game_set_agenda(w->faction, w->other, bit, 0);
}

// 0x4da990: the check boxes applied to the pair: pact, treaty, truce, war and contact (8, 0x10, 4, 2, 1) on both sides,
// 0x1000 and 0x2000 on this side, then 0x20, 0x2000000, 0x400 and 0x40000 on this side, the agenda's 8 on this side and its
// 0x2000 on both. Then the consequences: a 0x2000000 relation keeps contact (1) on both sides and drops 0xc20 and agenda 8
// on this side; agenda 8 brings the treaty (0x10) on both sides; without 0x20 the agenda's 0xc00 is dropped.
static void UI_THIS diplo_apply(struct diplo_win *w) {
    static const uint32_t PAIRS[5] = {8, 0x10, 4, 2, 1};
    for (int i = 0; i < 5; i++) apply_treaty_pair(w, PAIRS[i]);
    for (uint32_t bit = 0x1000; bit <= 0x2000; bit <<= 1) {
        int on = checked(w, bit);
        int has = (*status_of(w) & bit) != 0;
        if (on && !has) game_set_treaty(w->faction, w->other, bit, 1);
        else if (!on && has) game_set_treaty(w->faction, w->other, bit, 0);
    }
    diplo_treaty_one(w, 0x20);
    diplo_treaty_one(w, 0x2000000);
    diplo_treaty_one(w, 0x400);
    diplo_treaty_one(w, 0x40000);
    diplo_agenda_one(w, 8);
    diplo_agenda_pair(w, 0x2000);
    if (*status_of(w) & 0x2000000) {
        treaty_on(w->faction, w->other, 1);
        game_set_treaty(w->faction, w->other, 0xc20, 0);
        game_set_agenda(w->faction, w->other, 8, 0);
    }
    if (*agenda_of(w) & 8) treaty_on(w->faction, w->other, 0x10);
    if (!(*status_of(w) & 0x20)) game_set_agenda(w->faction, w->other, 0xc00, 0);
}

// The check boxes' ids, in the order they are listed (and set from the words); the last two are agenda bits.
static const uint32_t DIPLO_CHECKS[13] = {8,    0x10,      0x4,   0x2,     0x1,          0x1000,      0x2000,
                                          0x20, 0x2000000, 0x400, 0x40000, AGENDA_CHECK | 8, AGENDA_CHECK | 0x2000};
static const uint16_t DIPLO_CHECK_LABELS[13] = {0x36b, 0x286, 0x283, 0x284, 0x285, 0x364, 0x365,
                                                0x366, 0x367, 0x368, 0x369, 0x36a, 0x37e};

// 0x4dada0: the check boxes set from the pair's words, then the group drawn again.
static void UI_THIS diplo_refresh(struct diplo_win *w) {
    for (int i = 0; i < 13; i++) {
        uint32_t id = DIPLO_CHECKS[i];
        int32_t v = (id & AGENDA_CHECK) ? *agenda_of(w) : *status_of(w);
        THIS_FN(void, 0x60eb80, void *, uint32_t, int)(w->checks, id, v & (id & ~AGENDA_CHECK));
    }
    uint8_t *group = vbase(w->checks, 1);
    UI_VCALL(void(UI_THIS *)(void *), group, VT_REDRAW);
}

// 0x4da740 (the window's slot 0xd8, the list's choice): the boxes applied to the pair shown, the new one taken and shown.
static void UI_THIS diplo_on_pick(struct diplo_win *w, int other) {
    diplo_apply(w);
    w->other = other;
    diplo_refresh(w);
}

// 0x4d9de0 (the window's on_button_clicked): OK (-1) ends the window's modal loop. 1 resets the pair: every treaty bit of
// 0x1f off on both sides, 0x2043c20 and 0xdd9bc3c0 off on this side, the agenda's 0x1f89 off; then the patience words
// (0x58 per other faction) from the relation (0x10 a treaty: 20 each way; 1 contact: 2; 0x20 vendetta: 5 plus a random
// 0..9 this way and 5 plus another the other way; else 0..14 each way, drawn in that order) and the pair's words 0xc4,
// 0x12c, 0x14c, 0x16c, 0x18c, 0x1ac zeroed both ways, then the boxes set again. 2 asks for the faction's integrity number
// (0x124), 3 for its two atrocity counts (0x1d4, 0x1d8) in a Popup of two fields.
static void UI_THIS diplo_on_button(struct diplo_win *w, int id) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    *word(POP_STYLE) = 6;
    int a = w->faction, b = w->other;
    if (id == -1) {
        UI_VCALL(void(UI_THIS *)(void *), w, VT_RELEASE_MODAL);
        pop_close(p);
        return;
    }
    if (id == 1) {
        treaty_off(a, b, 0x1f);
        game_set_treaty(a, b, 0x2043c20, 0);
        game_set_treaty(a, b, 0xdd9bc3c0, 0);
        game_set_agenda(a, b, 0x1f89, 0);
        uint32_t st = *fword(a, STATUS + 4 * b);
        if (st & 0x10 || st & 0x1) {
            int v = st & 0x10 ? 0x14 : 2;
            *fword(a, 0x58 + 4 * b) = v;
            *fword(b, 0x58 + 4 * a) = v;
        } else if (st & 0x20) {
            int v = game_random(0, 10) + 5;
            *fword(a, 0x58 + 4 * b) = v;
            *fword(b, 0x58 + 4 * a) = game_random(0, 10) + 5;
        } else {
            int v = game_random(0, 0xf);
            *fword(a, 0x58 + 4 * b) = v;
            *fword(b, 0x58 + 4 * a) = game_random(0, 0xf);
        }
        static const uint16_t ZEROED[6] = {0xc4, 0x12c, 0x14c, 0x16c, 0x18c, 0x1ac};
        for (int i = 0; i < 6; i++) *fword(a, ZEROED[i] + 4 * b) = 0;
        for (int i = 0; i < 6; i++) *fword(b, ZEROED[i] + 4 * a) = 0;
        diplo_refresh(w);
    } else if (id == 2) {
        parse_says(0, noun(a));
        if (!game_x_pop_ask_number(text(S_DIPLO_NUM), *fword(a, 0x124), 0)) *fword(a, 0x124) = game_parse_nums[0];
    } else if (id == 3) {
        parse_says(0, noun(a));
        pop_start(p, S_DIPLO_ATROC, 0x44);
        char num[0x50];
        text(STR)[0] = 0;
        itoa_(*fword(a, 0x1d4), num);
        strcat_(text(STR), num);
        pop_edit(p, label(0x36d), text(STR), 0x14);
        text(STR)[0] = 0;
        itoa_(*fword(a, 0x1d8), num);
        strcat_(text(STR), num);
        pop_edit(p, label(0x36e), text(STR), 0x14);
        if (!pop_exec(p)) {
            *fword(a, 0x1d4) = atoi_(EDITS);
            *fword(a, 0x1d8) = atoi_(EDITS + 0x100);
        }
    }
    *word(POP_STYLE) = 0;
    pop_close(p);
}

// 0x4db080: the window opened on `faction` and run: 0x2f6 by 0x18e, centred, filled with colour 9, framed; its title (label
// 0x362, a space and the faction's noun, in capitals) in a strip at the top in the 16-point font; on the left third the list
// of the other factions (the first one chosen), on the right half the check boxes (their ticks' sprites 0x779504 and
// 0x779530); along the bottom the buttons 3 (label 0x36c), 2 (0xde), 1 (0x363) and OK. The boxes are set, the window shown,
// the scenario's undo point taken, and the window run modal; then the boxes applied to the pair last shown.
static void UI_THIS diplo_run(struct diplo_win *w, int faction) {
    game_font_init(w->font, *(char **)game_at(0x691b2c), 0xe, 0);
    w->faction = faction;
    w->width = 0x2f6;
    w->height = 0x18e;
    THIS_FN(int, 0x5d4ef0, void *, int, int, int, int, int, int, int, int, int)(w, 0, 0, 0x2f6, 0x18e, 0, 0x1000000, 0, 0, 0);
    THIS_FN(void, 0x5ed5c0, void *)(w);
    THIS_FN(void, 0x5d5250, void *, int)(w, 9);
    struct scened_diplo_layout l;
    scened_diplo_layout(&l, w->width, w->frame);
    struct ui_rect r = w->frame;
    typedef void(UI_THIS * box_fn)(void *, struct ui_rect *, void *);
    GAME_FN(box_fn, 0x5e2dd3)(w->buf, &r, game_at(0x78d690));
    text(STR)[0] = 0;
    strcat_(text(STR), label(0x362));
    strcat_(text(STR), text(S_SPACE));
    strcat_(text(STR), noun(faction));
    (*game_char_upper)(text(STR));
    r = l.title;
    GAME_FN(box_fn, 0x5e2dd3)(w->buf, &r, game_at(0x78d528));
    r = (struct ui_rect){r.left + 3, r.top + 3, r.right - 3, r.bottom - 3};
    THIS_FN(void, 0x5dac70, void *, void *)(w->buf, game_find_font(0x10, 0));
    THIS_FN(void, 0x5dacb0, void *, int, int, int, int)(w->buf, *word(0x8c6e2c), *word(0x8c6e30), 1, 1);
    THIS_FN(void, 0x5dd130, void *, char *, struct ui_rect *, int)(w->buf, text(STR), &r, (int)strlen(text(STR)));

    r = l.list_box;
    GAME_FN(box_fn, 0x5e2dd3)(w->buf, &r, game_at(0x78d528));
    r = (struct ui_rect){r.left + 3, r.top + 3, r.right - 3, r.bottom - 3};
    THIS_FN(void, 0x609f20, void *)(w->list);
    THIS_FN(void, 0x609470, void *, struct ui_rect *, int)(vbase(w->list, 2), &r, 0);
    w->other = w->faction;
    for (int f = 1; f < 8; f++) {
        if (f == w->faction) continue;
        text(STR)[0] = 0;
        strcat_(text(STR), noun(f));
        game_listbox_item(w->list, text(STR), f);
        if (w->other == w->faction) {
            w->other = f;
            THIS_FN(void, 0x609fa0, void *, int)(w->list, f);
        }
    }
    uint8_t *lb = vbase(w->list, 2);
    *(int32_t *)(lb + 0x6c) = 9;
    *(int32_t *)(lb + 0x20) &= ~4;
    *(int32_t *)(w->list + 0x2c) = 0;
    *(int32_t *)(vbase(w->list, 2) + 0x44) = 0;
    *(int32_t *)(vbase(w->list, 2) + 0xb4) = 0;
    THIS_FN(void, 0x609c60, void *, void *, int, int)(vbase(w->list, 2), w->font, 0, 0);
    lb = vbase(w->list, 2);
    UI_VCALL(void(UI_THIS *)(void *, void *, int, int, int), lb, 4, w, r.left, r.top, 0x1000120);
    UI_VCALL(void(UI_THIS *)(void *, int), vbase(w->list, 1), 4, 0);

    r = l.check_box;
    THIS_FN(void, 0x60e7c0, void *)(w->checks);
    THIS_FN(void, 0x609470, void *, struct ui_rect *, int)(vbase(w->checks, 2), &r, 0);
    *(uint32_t *)(w->checks + 0x10) = game_va(0x779504);
    *(uint32_t *)(w->checks + 0x14) = game_va(0x779530);
    for (int i = 0; i < 13; i++) game_checkbox_item(w->checks, label(DIPLO_CHECK_LABELS[i]), (int)DIPLO_CHECKS[i], 0);
    uint8_t *cb = vbase(w->checks, 2);
    UI_VCALL(void(UI_THIS *)(void *, void *, int, int, int), cb, 4, w, r.left, r.top, 0x20);
    UI_VCALL(void(UI_THIS *)(void *, int), vbase(w->checks, 1), 4, 0);

    static const struct { uint32_t off; uint16_t label; int8_t id; } BUTTONS[4] = {
        {offsetof(struct diplo_win, atroc), 0x36c, 3},
        {offsetof(struct diplo_win, number), 0xde, 2},
        {offsetof(struct diplo_win, reset), 0x363, 1},
        {offsetof(struct diplo_win, ok), 0x65, -1},
    };
    for (int i = 0; i < 4; i++) {
        uint8_t *btn = (uint8_t *)w + BUTTONS[i].off;
        struct ui_rect *b = &l.button[i];
        game_base_button_init(btn, label(BUTTONS[i].label), BUTTONS[i].id, b->left, b->top, b->right - b->left,
                              b->bottom - b->top, w, 0);
        UI_VCALL(void(UI_THIS *)(void *), btn, VT_REDRAW);
        UI_VCALL(void(UI_THIS *)(void *, int), btn, VT_SHOW, 0);
    }
    diplo_refresh(w);
    UI_VCALL(void(UI_THIS *)(void *, int), w, VT_SHOW, 0);
    undo_save();
    UI_VCALL(void(UI_THIS *)(void *, int, int, int), w, VT_SET_MODAL, 0, 0, 0);
    diplo_apply(w);
}

// editor_diplomacy (0x4db870, the Console's, Shift+F9 and 0x611): the window built, a faction picked (factions 1 to 7, the
// player's first), and the window run on it; the window taken apart either way.
static void UI_THIS editor_diplomacy(void *console) {
    (void)console;
    struct diplo_win *w = __builtin_alloca(sizeof *w + 16);
    w = (struct diplo_win *)(((uintptr_t)w + 15) & ~(uintptr_t)15);
    THIS_FN(void, 0x5d4cf0, void *)(w);
    THIS_FN(void, 0x618ea0, void *)(w->font);
    THIS_FN(void, 0x609db0, void *, int)(w->list, 1);
    THIS_FN(void, 0x60e670, void *, int)(w->checks, 1);
    THIS_FN(void, 0x607cf0, void *)(w->ok);
    THIS_FN(void, 0x607cf0, void *)(w->unused);
    THIS_FN(void, 0x607cf0, void *)(w->reset);
    THIS_FN(void, 0x607cf0, void *)(w->number);
    THIS_FN(void, 0x607cf0, void *)(w->atroc);
    *(uint32_t *)w->win = game_va(DIPLO_VTABLE);
    *(uint32_t *)w->buf = game_va(DIPLO_VTABLE_BUF);
    int f = pick_faction(*word(PLAYER), 1);
    if (f >= 0) diplo_run(w, f);
    THIS_FN(void, 0x4e2240, void *)(w);
}

// ---- Faction commands -----------------------------------------------------------------------------------------------

// reset_faction (0x4dbb40, the Console's, Ctrl+Shift+F9 and 0x610): after the player says yes, each faction 1 to 7 is
// reset: its allocation (psych 0x324 to 0, labs 0x328 to 5), its plans cleared (0x5b0d70), its social models pending and
// chosen (0x228, 0x238, four words each) zeroed and its society recomputed (0x5b44d0), its atrocity counts (0x1d4, 0x1d8),
// its word in the table at 0x94613c and its integrity number (0x124) zeroed; its bases' governor bit 0x80000000 and word
// 0x4c cleared, and its units' orders and their states' bits 0x3004200 cleared.
static void UI_THIS editor_reset_faction(void *console) {
    (void)console;
    if (!game_x_pop(text(S_RESET_FACTION), 0)) return;
    for (int f = 1; f < 8; f++) {
        uint8_t *fd = fdata(f);
        *(int32_t *)(fd + 0x328) = 5;
        *(int32_t *)(fd + 0x324) = 0;
        CDECL_FN(void, 0x5b0d70, int)(f);
        for (int i = 0; i < 4; i++) {
            *(int32_t *)(fd + 0x238 + 4 * i) = 0;
            *(int32_t *)(fd + 0x228 + 4 * i) = 0;
        }
        CDECL_FN(void, 0x5b44d0, int)(f);
        *(int32_t *)(fd + 0x1d8) = 0;
        *(int32_t *)(fd + 0x1d4) = 0;
        *word(0x94613c + 4 * (uint32_t)(f - 1)) = 0;
        *(int32_t *)(fd + 0x124) = 0;
        int nb = *word(0x9a64cc);
        for (int i = 0; i < nb; i++) {
            uint8_t *b = (uint8_t *)game_bases + BASE_SIZE * i;
            if (b[4] != f) continue;
            *(uint32_t *)(b + 0x38) &= 0x7fffffff;
            *(int32_t *)(b + 0x4c) = 0;
        }
        int nv = *word(0x9a64c8);
        for (int i = 0; i < nv; i++) {
            uint8_t *v = veh(i);
            if (v[0xe] != f) continue;
            v[0x11] = 0;
            *(uint32_t *)(v + 4) &= 0xfcffbdff;
        }
    }
}

// reset_tech (0x4dbc40, the Console's, Ctrl+F9 and 0x60f): after the player says yes, every tech taken from everyone: the
// factions' tech counts (0x35c) zeroed, the techs' bytes cleared, every design's obsolete bits cleared and the designs past
// the basic 64 switched off; every unit of such a design killed, counting down with the Console's own unit word (0x23bdc,
// left at -1); every base's word 0x4c zeroed, or -0x45 when it builds a facility or project (0x50 at least 0x40); the
// maps drawn again.
static void UI_THIS editor_reset_tech(uint8_t *c) {
    if (!game_x_pop(text(S_RESET_TECH), 0)) return;
    for (int f = 1; f < 8; f++) *fword(f, 0x35c) = 0;
    memset(game_tech_achieved, 0, 0x59);
    for (int p = 0; p < 512; p++) {
        proto(p)[0x2c] = 0;
        if (p >= 64) proto(p)[0x30] &= 0xfe;
    }
    int32_t *i = (int32_t *)(c + 0x23bdc);
    for (*i = *word(0x9a64c8) - 1; *i >= 0; (*i)--)
        if (*(int16_t *)(veh(*i) + 0xa) >= 0x40) game_veh_kill(*i);
    int nb = *word(0x9a64cc);
    for (int b = 0; b < nb; b++) {
        uint8_t *base = (uint8_t *)game_bases + BASE_SIZE * b;
        *(int32_t *)(base + 0x4c) = 0;
        if (*(int32_t *)(base + 0x50) >= 0x40) *(int32_t *)(base + 0x4c) = -0x45;
    }
    game_draw_map(1);
}

// The three lines the personality and strategy questions name the faction by: its leader's title and name (in the
// leader's gender) and its noun.
static void parse_leader(int f) {
    *word(PLURAL) = 0;
    *word(GENDER) = *(int32_t *)def(f);
    parse_says(0, (char *)def(f) + 0x4c);
    *word(GENDER) = *(int32_t *)def(f);
    *word(PLURAL) = 0;
    parse_says(1, (char *)def(f) + 0x34);
    parse_says(2, noun(f));
}

// editor_personality (0x4dbd20, the Console's, Ctrl+F10 and 0x612): an AI faction picked (1 to 7, the player's first) and
// its personality asked as check boxes (see scened_personality_pack), with the undo point taken first.
static void UI_THIS editor_personality(void *console) {
    (void)console;
    int f = editor_who(*word(PLAYER), 1);
    if (f < 0) return;
    undo_save();
    parse_leader(f);
    struct scened_personality p;
    for (int i = 0; i < 4; i++) p.emphasis[i] = *fword(f, 0x3e0 + 4 * i);
    p.fight = *fword(f, 0x3dc);
    p.flags = *(uint32_t *)fdata(f);
    p.flags_ext = *(uint32_t *)fword(f, 0x2090);
    *word(CHECKS) = (int32_t)scened_personality_pack((uint32_t)*word(CHECKS), &p);
    if (x_pop_checks(S_PERSONALITY) < 0) return;
    p.flags = *(uint32_t *)fdata(f);
    p.flags_ext = *(uint32_t *)fword(f, 0x2090);
    scened_personality_unpack((uint32_t)*word(CHECKS), &p);
    for (int i = 0; i < 4; i++) *fword(f, 0x3e0 + 4 * i) = p.emphasis[i];
    *fword(f, 0x3dc) = p.fight;
    *(uint32_t *)fdata(f) = p.flags;
    *(uint32_t *)fword(f, 0x2090) = p.flags_ext;
}

// editor_strategy (0x4dbfb0, the Console's, Ctrl+Shift+F10 and 0x613): the same for its strategy bits.
static void UI_THIS editor_strategy(void *console) {
    (void)console;
    int f = editor_who(*word(PLAYER), 1);
    if (f < 0) return;
    undo_save();
    parse_leader(f);
    uint32_t *flags = (uint32_t *)fdata(f), *ext = (uint32_t *)fword(f, 0x2090);
    *word(CHECKS) = (int32_t)scened_strategy_pack((uint32_t)*word(CHECKS), *flags, *ext);
    if (x_pop_checks(S_STRATEGY) < 0) return;
    scened_strategy_unpack((uint32_t)*word(CHECKS), flags, ext);
}

// editor_rules (0x4dc230, the Console's, Shift+F10 and 0x614): the game rules asked as check boxes (with the view flags'
// 0x800000 and 0x1000000, which are cleared before they are read, so their boxes always start clear). The question's
// other button puts the default rules (0x59db30) in and asks again; OK sets them and saves the preferences.
static void UI_THIS editor_rules(void *console) {
    (void)console;
    undo_save();
    for (;;) {
        uint32_t view = (uint32_t)*word(VIEW) & 0xfe7fffff;
        *word(VIEW) = (int32_t)view;
        *word(CHECKS) = (int32_t)scened_rules_pack((uint32_t)*word(RULES), view);
        *word(POP_STYLE) = 6;
        int r = x_pop_checks(S_RULES);
        *word(POP_STYLE) = 0;
        if (r < 0) return;
        uint32_t rules = (uint32_t)*word(RULES) & 0xffff0000;
        view = (uint32_t)*word(VIEW) & 0xfe7fffff;
        *word(RULES) = (int32_t)rules;
        *word(VIEW) = (int32_t)view;
        if (*word(POP_BUTTON)) {
            rules = (uint32_t)*word(RULES) | (uint32_t)CDECL_FN(int, 0x59db30, void)();
            *word(RULES) = (int32_t)rules;
            *word(RULES_SAVED) = (int32_t)rules;
            *word(VIEW_SAVED) = *word(VIEW) & 0x1800000;
            continue;
        }
        scened_rules_unpack((uint32_t)*word(CHECKS), &rules, &view);
        *word(RULES) = (int32_t)rules;
        *word(VIEW) = (int32_t)view;
        *word(RULES_SAVED) = (int32_t)rules;
        *word(VIEW_SAVED) = (int32_t)(view & 0x1800000);
        game_prefs_save(0);
        return;
    }
}

// editor_scen_rules (0x4dc520, the Console's, Shift+F11 and 0x615): the scenario rules asked as check boxes. (A Popup is
// built and taken apart around it, unused.)
static void UI_THIS editor_scen_rules(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    *word(CHECKS) = (int32_t)scened_scen_rules_pack((uint32_t)*word(CHECKS), (uint32_t)*word(RULES), (uint32_t)*word(SCEN_WORD));
    if (x_pop_checks(S_SCEN_RULES) >= 0) {
        uint32_t rules = (uint32_t)*word(RULES), scen = (uint32_t)*word(SCEN_WORD);
        scened_scen_rules_unpack((uint32_t)*word(CHECKS), &rules, &scen);
        *word(RULES) = (int32_t)rules;
        *word(SCEN_WORD) = (int32_t)scen;
    }
    pop_close(p);
}

// editor_scen_victory (0x4dc860, the Console's, Ctrl+Shift+F12 and 0x617): the victory conditions asked as check boxes;
// when the view flags' 0x4000000 is then set, a list of the 64 lines at 0x9a4b98 follows, its choice kept in 0x9a6814.
static void UI_THIS editor_scen_victory(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    *word(CHECKS) = (int32_t)scened_victory_pack((uint32_t)*word(CHECKS), (uint32_t)*word(RULES), (uint32_t)*word(VIEW));
    if (x_pop_checks(S_VICTORY) < 0) {
        pop_close(p);
        return;
    }
    uint32_t rules = (uint32_t)*word(RULES), view = (uint32_t)*word(VIEW);
    scened_victory_unpack((uint32_t)*word(CHECKS), &rules, &view);
    *word(RULES) = (int32_t)rules;
    *word(VIEW) = (int32_t)view;
    if (*word(VIEW) & 0x4000000) {
        game_popup_start(p, game_pop_file, text(S_VICTORY_LIST), -1, 0, 0, 0);
        for (int i = 1; i <= 64; i++) pop_item(p, game_strings_get(game_strings, *(char **)game_at(VICTORY_ITEMS + 0x30 * (uint32_t)(i - 1))), i);
        pop_select(p, *word(VICTORY_PICK));
        *word(VICTORY_PICK) = pop_exec(p);
    }
    pop_close(p);
}

// editor_scen_param (0x4dccc0, the Console's, Shift+F12 and 0x616): the scenario's seven numbers (0x94b4c0..0x94b4d4 and
// 0x9a6800) asked in a Popup of edit fields, filled in through the parse slots 0 to 6.
static void UI_THIS editor_scen_param(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    for (int i = 0; i < 6; i++) parse_number(i, *word(PARAMS + 4 * (uint32_t)i));
    parse_number(6, *word(PARAM_7));
    pop_start(p, S_PARAMS, 0x44);
    if (pop_exec(p) >= 0) {
        for (int i = 0; i < 6; i++) *word(PARAMS + 4 * (uint32_t)i) = atoi_(EDITS + 0x100 * (uint32_t)i);
        *word(PARAM_7) = atoi_(EDITS + 0x600);
    }
    pop_close(p);
}

// custom_my_faction (0x4dd1b0, the Console's, + and 0x803): a faction's names edited: in the editor's view a faction picked
// first (1 to 7, the player's first; none chosen, nothing), else the player's. The leader's name, the formal name, the noun,
// the adjective, the leader's title, the faction's other name and the leader's gender (as a word, male or female) are
// asked; OK copies them back, the gender from the word's first letter, and tells a network game (0x532e00).
static void UI_THIS custom_my_faction(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    char gender[0x100];
    pop_open(p);
    int f;
    int32_t v = *word(VIEW);
    if ((v & 0x40) && (v & 0x80)) {
        f = pick_faction(*word(PLAYER), 1);
        if (f < 0) {
            pop_close(p);
            return;
        }
    } else {
        f = *word(PLAYER);
    }
    uint8_t *d = def(f);
    strcpy_(gender, label(*(int32_t *)d ? 0x2e3 : 0x2e2));
    pop_start(p, S_MY_FACTION, 0x44);
    pop_edit(p, label(0xae), (char *)d + 0x34, 0x17);
    pop_edit(p, label(0xaf), (char *)d + 0x384, 0x27);
    pop_edit(p, label(0xb0), (char *)d + 0x2e4, 0x17);
    pop_edit(p, label(0xb1), (char *)d + 0x304, 0x17);
    pop_edit(p, label(0x1e3), (char *)d + 0x4c, 0x17);
    pop_edit(p, label(0x1e4), (char *)d + 0x64, 0x17);
    pop_edit(p, label(0x1e5), gender, 0x17);
    if (pop_exec(p) < 0) {
        pop_close(p);
        return;
    }
    static const uint16_t FIELDS[6] = {0x34, 0x384, 0x2e4, 0x304, 0x4c, 0x64};
    for (int i = 0; i < 6; i++) strcpy_((char *)d + FIELDS[i], text(EDITS + 0x100 * (uint32_t)i));
    *(int32_t *)d = game_strnicmp(gender, label(0x2e3), 1) == 0;
    game_net_daemon_synch(game_at(NET_DAEMON), 7, f, 0, 0, 0, 1, 0x2101);
    pop_close(p);
}

// editor_diff (0x4dd6f0, the Console's, Ctrl+Shift+F3 and 0x607): the difficulty picked from the six levels; every
// faction's (0 to 7) word 8 set to it too.
static void UI_THIS editor_diff(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    pop_start(p, S_DIFF, 0x40);
    for (int i = 0; i < 6; i++) {
        text(STR)[0] = 0;
        strcat_(text(STR), game_strings_get(game_strings, *(char **)game_at(DIFF_LABELS + 4 * (uint32_t)i)));
        pop_item(p, text(STR), i);
    }
    pop_select(p, *word(DIFFICULTY));
    int r = pop_exec(p);
    if (r >= 0) {
        *word(DIFFICULTY) = r;
        for (int f = 0; f < 8; f++) *fword(f, 8) = r;
    }
    pop_close(p);
}

// The unit a unit command works on: the one given, or (below 0) the Console's in unit mode, else one picked (PICKUNIT with
// `pick_label`) from the stack under the cursor. Below 0 for none.
static int which_veh(int v, uint32_t pick_label) {
    if (v >= 0) return v;
    if (*word(UNIT_MODE)) return *word(CON_VEH);
    int r = *word(RING);
    int top = game_veh_at(word(RING_X)[r], word(RING_Y)[r]);
    if (top < 0) return -1;
    return CDECL_FN(int, 0x48d0d0, int, char *, int)(top, text(pick_label), 1);
}

// The speed of a design's chassis (the chassis table's byte 0x4a).
static int chassis_speed(int pr) { return ((uint8_t *)game_chassis)[0x90 * proto(pr)[0x24] + 0x4a]; }

// Whether a unit's design is native life for the morale labels: a psi weapon (the design's weapon's offense below 0),
// or the spore launcher; designs past the basic 64 never.
static int native_morale(int pr) {
    if (pr >= 0x40) return 0;
    return game_weapons[proto(pr)[0x25]].offense < 0 || pr == PROTO_SPORE_LAUNCHER;
}

// editor_edit_veh (0x4dda50; the map's, the status panel's and the base screen's right-click menus, Ctrl+Shift+F1 and
// 0x603): a unit's switches asked as check boxes (its name and number in the text), set, the map square redrawn; a unit
// with flag 0x400 (0x591b10) told of it. Then by the question's button: 1 its morale (seven levels, the labels of native
// life for its kind; the level set relative to what morale_veh adds, from 0 to 6; for a native unit (faction 0) its life
// cycle (flags bits 3 and 4) then stepped down while the level asked is below 0x501350's and up (to 3) while above it); 2 its damage, two more numbers (0x28, 0xf) and, for a chassis faster than 1, a fourth (0x25); 3 its faction; 4 its
// home base (any of its faction's bases, or none).
static void UI_THIS editor_edit_veh(void *self, int v) {
    (void)self;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    v = which_veh(v, S_PICK_EDIT);
    if (v < 0) {
        pop_close(p);
        return;
    }
    uint8_t *u = veh(v);
    uint16_t *flags = (uint16_t *)(u + 8);
    uint32_t *state = (uint32_t *)(u + 4);
    int16_t pr = *(int16_t *)(u + 0xa);
    *word(CHECKS) = (int32_t)scened_veh_pack((uint32_t)*word(CHECKS), *flags, *state);
    char num[0x50];
    text(STR)[0] = 0;
    strcat_(text(STR), (char *)proto(pr));
    strcat_(text(STR), text(S_SPACE));
    strcat_(text(STR), text(S_OPEN));
    itoa_(v, num);
    strcat_(text(STR), num);
    strcat_(text(STR), text(S_CLOSE));
    if (x_pop_checks(S_EDIT_VEH) < 0) {
        pop_close(p);
        return;
    }
    scened_veh_unpack((uint32_t)*word(CHECKS), flags, state);
    int x = *(int16_t *)u, y = *(int16_t *)(u + 2);
    if (*flags & 0x400) CDECL_FN(void, 0x591b10, int, int, int)(x, y, -1);
    update_data();
    draw_tile(x, y);
    int button = *word(POP_BUTTON);
    if (button == 1) {
        pop_start(p, S_VEH_MORALE, 0x40);
        for (int i = 0; i < 7; i++) {
            text(STR)[0] = 0;
            uint32_t *pair = (uint32_t *)game_at(MORALE_LABELS + 8 * (uint32_t)i);
            int16_t cur = *(int16_t *)(u + 0xa);
            strcat_(text(STR), game_strings_get(game_strings, (char *)(uintptr_t)(native_morale(cur) ? pair[1] : pair[0])));
            pop_item(p, text(STR), i);
            if (i == game_morale_veh(v, 1, 0)) pop_select(p, i);
        }
        int bonus = game_morale_veh(v, 1, 0) - u[0x24];
        int r = pop_exec(p);
        if (r < 0) {
            pop_close(p);
            return;
        }
        int m = r - bonus;
        u[0x24] = (uint8_t)(m < 0 ? 0 : m > 6 ? 6 : m);
        if (u[0xe] != 0) goto done;
        if (r) {
            while (r < CDECL_FN(int, 0x501350, int, int)(v, 0)) {
                int lvl = (*flags >> 3) & 3;
                if (!lvl) break;
                *flags = (uint16_t)((*flags & 0xffe7) | ((lvl - 1) << 3));
            }
        }
        while (r <= 6 && r > CDECL_FN(int, 0x501350, int, int)(v, 0)) {
            int lvl = (*flags >> 3) & 3;
            if (lvl >= 3) break;
            *flags = (uint16_t)((*flags & 0xffe7) | ((lvl + 1) << 3));
        }
        goto done;
    }
    if (button == 2) {
        parse_number(0, u[0x10]);
        parse_number(1, u[0x28]);
        parse_number(2, u[0xf]);
        int fast = chassis_speed(*(int16_t *)(u + 0xa)) > 1;
        if (fast) parse_number(3, u[0x25]);
        fast = chassis_speed(*(int16_t *)(u + 0xa)) > 1;
        pop_start(p, fast ? S_VEH_STATS : S_VEH_STATS_2, 0x44);
        if (pop_exec(p) < 0) {
            pop_close(p);
            return;
        }
        u[0x10] = (uint8_t)atoi_(EDITS);
        u[0x28] = (uint8_t)atoi_(EDITS + 0x100);
        u[0xf] = (uint8_t)atoi_(EDITS + 0x200);
        if (chassis_speed(*(int16_t *)(u + 0xa)) > 1) u[0x25] = (uint8_t)atoi_(EDITS + 0x300);
        update_data();
        draw_tile(*(int16_t *)u, *(int16_t *)(u + 2));
        pop_close(p);
        return;
    }
    if (button == 3) {
        pop_start(p, S_VEH_FACTION, 0x42);
        for (int f = 0; f < 8; f++) {
            char *n = noun(f);
            text(STR)[0] = 0;
            strcat_(text(STR), n);
            pop_item(p, text(STR), f);
        }
        pop_select(p, u[0xe]);
        int r = pop_exec(p);
        if (r < 0) {
            pop_close(p);
            return;
        }
        u[0xe] = (uint8_t)r;
    } else if (button == 4) {
        pop_start(p, S_VEH_HOME, 0x42);
        text(STR)[0] = 0;
        strcat_(text(STR), label(0x19));
        pop_item(p, text(STR), NO_HOME);
        for (int b = 0; b < *word(0x9a64cc); b++) {
            uint8_t *base = (uint8_t *)game_bases + BASE_SIZE * b;
            if (base[4] == u[0xe]) pop_item(p, (char *)base + 0x13, b);
        }
        int16_t home = *(int16_t *)(u + 0x2e);
        pop_select(p, home < 0 ? NO_HOME : home);
        int r = pop_exec(p);
        if (r < 0) {
            pop_close(p);
            return;
        }
        if (r == NO_HOME) r = -1;
        *(int16_t *)(u + 0x2e) = (int16_t)r;
    } else {
        pop_close(p);
        return;
    }
    draw_tile(*(int16_t *)u, *(int16_t *)(u + 2));
done:
    update_data();
    pop_close(p);
}

// editor_kill_veh (0x4de960, the map's right-click menu): a unit (given, the Console's, or picked) disbanded once the
// player says yes to the question that names its design.
static void UI_THIS editor_kill_veh(void *self, int v) {
    (void)self;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    v = which_veh(v, S_PICK_KILL);
    if (v >= 0) {
        parse_says(0, (char *)proto(*(int16_t *)(veh(v) + 0xa)));
        if (x_pop(S_KILL)) game_kill(v);
    }
    pop_close(p);
}

// editor_veh (0x4ded00, the Console's, Shift+F1 and 0x602): a unit made at the cursor. The list shows the active designs
// the chosen faction may build (all of them with the list's "all" switch, and the basic 64 always), the last one made
// chosen; its buttons switch "all" (1), pick the faction (2, from 0 to 7) or the morale (3), each going back to the list.
// The fungal tower (0x13) belongs to the natives and first puts fungus on the square (0x20 set, 0x28805c cleared, every
// faction told). The unit made gets the morale; the square redrawn with its fixup; the player's unit becomes the Console's
// (and moves in unit mode); its faction is marked as in the game.
static void UI_THIS editor_veh(uint8_t *c) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    if (*word(VEH_FACTION) < 0) *word(VEH_FACTION) = *word(PLAYER);
    for (;;) {
        *word(POP_STYLE) = 6;
        pop_start(p, S_MAKE_VEH, 0x40);
        for (int i = 0; i < 512; i++) {
            if (!(proto(i)[0x30] & 1)) continue;
            if (!*word(VEH_ALL) && !game_veh_avail(i, *word(VEH_FACTION), -1) && i >= 64) continue;
            text(STR)[0] = 0;
            strcat_(text(STR), (char *)proto(i));
            pop_item(p, text(STR), i);
            if (i == *word(VEH_PROTO)) pop_select(p, i);
        }
        int r = pop_exec(p);
        *word(POP_STYLE) = 0;
        if (r < 0) break;
        *word(VEH_PROTO) = r;
        int button = *(int32_t *)(p + POP_BUTTON_);
        if (button == 1) {
            *word(VEH_ALL) = *word(VEH_ALL) == 0;
            continue;
        }
        if (button == 2) {
            int f = pick_faction(*word(VEH_FACTION), 0);
            if (f >= 0) *word(VEH_FACTION) = f;
            continue;
        }
        if (button == 3) {
            *word(POP_STYLE) = 6;
            THIS_FN(void, 0x6015b0, void *, int, int)(p, 0, 0);
            for (int i = 0; i < 7; i++) {
                text(STR)[0] = 0;
                strcat_(text(STR), game_strings_get(game_strings, *(char **)game_at(MORALE_LABELS + 8 * (uint32_t)i)));
                pop_item(p, text(STR), i);
                if (i == *word(VEH_MORALE)) pop_select(p, i);
            }
            *word(VEH_MORALE) = pop_exec(p);
            continue;
        }
        int ring = *word(RING);
        if (r == PROTO_FUNGAL_TOWER) {
            *word(VEH_FACTION) = 0;
            game_bit_set(word(RING_X)[ring], word(RING_Y)[ring], 0x20, 1);
            ring = *word(RING);
            game_bit_set(word(RING_X)[ring], word(RING_Y)[ring], 0x28805c, 0);
            for (int f = 1; f < 8; f++) {
                ring = *word(RING);
                game_synch_bit(word(RING_X)[ring], word(RING_Y)[ring], f);
            }
            ring = *word(RING);
            draw_tile(word(RING_X)[ring], word(RING_Y)[ring]);
        }
        ring = *word(RING);
        int nv = game_veh_init(r, *word(VEH_FACTION), word(RING_X)[ring], word(RING_Y)[ring]);
        if (nv >= 0) {
            uint8_t *u = veh(nv);
            u[0x24] = *byte(VEH_MORALE);
            ring = *word(RING);
            uint32_t abil = *(uint32_t *)(proto(*(int16_t *)(u + 0xa)) + 0x20);
            game_draw_tile_fixup(word(RING_X)[ring], word(RING_Y)[ring], (int)(abil & 2), 2);
            if (u[0xe] == *word(PLAYER)) {
                *word(CON_VEH) = nv;
                if (*word(UNIT_MODE)) THIS_FN(void, 0x511520, void *, int)(game_at(CONSOLE), 1);
            }
            int f = *word(VEH_FACTION);
            if (!(*byte(ALIVE) & (1 << f))) *byte(ALIVE) |= (uint8_t)(1 << f);
        }
        break;
    }
    (void)c;
    pop_close(p);
}

// editor_view (0x4df4f0, the Console's, Shift+F3 and 0x606): the faction the player plays (and sees as) picked from the
// factions in the game (by formal name and noun), or everything (0x63, its label by language) after a question, which may
// make every faction in the game but the natives human. A faction chosen: the view of everything off, the pane hidden, the
// faction asked whether it is to be human when it is not (the answer makes it the only human faction, or none); then made
// the player's, the map centred on its nearest base to the cursor, the Console's unit unset and the maps drawn again.
static void UI_THIS editor_view(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    *word(POP_STYLE) = 6;
    pop_start(p, S_VIEW, 0x40);
    for (int f = 1; f < 8; f++) {
        if (!(*byte(ALIVE) & (1 << f))) continue;
        uint8_t *d = def(f);
        *word(GENDER) = *(int32_t *)(d + 0x2fc);
        *word(PLURAL) = *(int32_t *)(d + 0x300);
        text(STR)[0] = 0;
        strcat_(text(STR), (char *)d + 0x384);
        strcat_(text(STR), text(S_OPEN));
        *word(GENDER) = *(int32_t *)(d + 0x2fc);
        *word(PLURAL) = *(int32_t *)(d + 0x300);
        strcat_(text(STR), (char *)d + 0x2e4);
        strcat_(text(STR), text(S_CLOSE));
        pop_item(p, text(STR), f);
        if (f == *word(PLAYER)) pop_select(p, f);
    }
    int lang = *word(LANGUAGE);
    pop_item(p, text(lang == 1 ? S_VIEW_ALL_1 : lang == 2 ? S_VIEW_ALL_2 : S_VIEW_ALL_3), VIEW_ALL);
    int r = pop_exec(p);
    *word(POP_STYLE) = 0;
    if (r < 0) {
        pop_close(p);
        return;
    }
    if (r == VIEW_ALL) {
        *word(POP_STYLE) = 6;
        if (x_pop(S_VIEW_ALL_ASK)) *byte(HUMANS) = *byte(ALIVE) & 0xfe;
        *word(VIEW) |= 0x80;
        *word(POP_STYLE) = 0;
        game_draw_map(1);
        panels_redraw();
        pop_close(p);
        return;
    }
    *word(VIEW) &= ~0x80;
    panels_redraw();
    int32_t v = *word(VIEW);
    pane_show((v & 0x80) && (v & 0x40));
    if (!(*byte(HUMANS) & (1 << r))) {
        parse_says(0, noun(r));
        *word(POP_STYLE) = 6;
        *byte(HUMANS) = x_pop(S_VIEW_HUMAN) ? 0 : (uint8_t)(1 << r);
        *word(POP_STYLE) = 0;
    }
    *word(PLAYER) = r;
    int ring = *word(RING);
    if (game_base_find2(word(RING_X)[ring], word(RING_Y)[ring], r) >= 0) {
        ring = *word(RING);
        game_console_focus(game_at(CONSOLE), word(RING_X)[ring], word(RING_Y)[ring], *word(PLAYER));
    }
    THIS_FN(void, 0x511480, void *, int)(game_at(CONSOLE), 1);
    game_draw_map(1);
    pop_close(p);
}

// editor_tech (0x4dfad0, the Console's, Ctrl+F2 and 0x605): a faction's techs switched one at a time. The list shows every
// tech with its prerequisites set (not below -1) and whether the faction has it, may research it or neither; the last one
// switched chosen. A tech it has is taken away (0x50ba00, its bit cleared), one it lacks given (tech_achieve); its tech
// count (0x35c) recounted (two for each tech it has) and the planet window drawn again, and the list asked again. The
// list's first button picks another faction (1 to 7). No choice ends it (0x5a96d0).
static void UI_THIS editor_tech(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    if (*word(TECH_FACTION) < 0) *word(TECH_FACTION) = *word(PLAYER);
    for (;;) {
        int f = *word(TECH_FACTION);
        *word(POP_STYLE) = 6;
        parse_says(0, noun(f));
        pop_start(p, S_TECH, 0x42);
        THIS_FN(void, 0x601820, void *, char *)(p, label(0x10e));
        THIS_FN(void, 0x6017a0, void *, char *)(p, label(0x3f0));
        for (int t = 0; t < 0x59; t++) {
            int32_t *preq = word(0x94f37c + 0x2c * (uint32_t)t);
            if (preq[0] < -1 || preq[1] < -1) continue;
            text(STR)[0] = 0;
            game_say_tech(text(STR), t, 0);
            strcat_(text(STR), text(S_TECH_SEP));
            int l = CDECL_FN(int, 0x5b9f20, int, int)(t, *word(TECH_FACTION)) ? 0xf6
                    : CDECL_FN(int, 0x5bac20, int, int)(t, *word(TECH_FACTION)) ? 0xf7 : 0xf8;
            strcat_(text(STR), label(l));
            pop_item(p, text(STR), t);
        }
        uint8_t *dlg = p + POP_DIALOGS;
        THIS_FN(void, 0x6087a0, void *, int)(dlg + 0xbc + ((int32_t *)*(void **)dlg)[2], 0);
        if (*word(TECH_LAST) >= 0) pop_select(p, *word(TECH_LAST));
        int r = pop_exec(p);
        *word(POP_STYLE) = 0;
        if (r < 0) {
            CDECL_FN(void, 0x5a96d0, void)();
            break;
        }
        if (*(int32_t *)(p + POP_BUTTON_) == 1) {
            int g = pick_faction(*word(TECH_FACTION), 1);
            if (g > 0) *word(TECH_FACTION) = g;
            continue;
        }
        f = *word(TECH_FACTION);
        if (CDECL_FN(int, 0x5b9f20, int, int)(r, f)) {
            int32_t a, b;
            CDECL_FN(void, 0x50ba00, int, int32_t *, int32_t *)(r, &a, &b);
            game_tech_achieved[r] &= (uint8_t)~(1u << *word(TECH_FACTION));
        } else {
            game_tech_achieve(f, r, 0, 0);
        }
        f = *word(TECH_FACTION);
        *word(TECH_LAST) = r;
        *fword(f, 0x35c) = 0;
        for (int t = 0; t < 0x59; t++) {
            if (!CDECL_FN(int, 0x5b9f20, int, int)(t, *word(TECH_FACTION))) continue;
            int32_t *count = fword(*word(TECH_FACTION), 0x35c);
            (*count)++;
            (*count)++;
        }
        THIS_FN(void, 0x5d5a70, void *)(game_at(PLANWIN));
    }
    pop_close(p);
}

// ---- MapWin_editor: the terrain painter -----------------------------------------------------------------------------

enum {
    PAINT_MODE = 0x945ae0,   // what the editor paints (0..0x1d: elevation, rocks, river, fungus...; see below)
    BRUSH = 0x945ae4,        // the brush's radius (0 spreads out until a square changes)
    MAP_W = 0x949870, MAP_H = 0x949874, MAP_HALF_W = 0x68faf0, MAP_FLAGS = 0x94988c, MAP_SQUARES = 0x94a30c,
    OFFSET_X = 0x66efbc, OFFSET_Y = 0x66f440, RING_END = 0x66f8c0,  // the squares around one, by ring (ends at +4)
    PAINT_ITEMS = 0x691888,  // modes 6 and up: 0x20 apart, the item bit then the bits it clears
    MAPWIN_DRAG = 0x1dd8c, MAPWIN_DRAG_X = 0x1dd90, MAPWIN_DRAG_Y = 0x1dd94, MAPWIN_SHOWN = 0x1dd74,
};

static uint8_t *square(int x, int y) {
    return *(uint8_t **)game_at(MAP_SQUARES) + 0x2c * (*word(MAP_HALF_W) * y + (x >> 1));
}
static int is_land(const uint8_t *sq) { return (sq[0] & 0xe0) >= 0x60; }
static uint32_t items_of(const uint8_t *sq) { return *(const uint32_t *)(sq + 8); }
static uint32_t marks_of(const uint8_t *sq) { return *(const uint32_t *)(sq + 0xc); }
static void bit_set(int x, int y, uint32_t bit, int on) { CDECL_FN(void, 0x591d60, int, int, uint32_t, int)(x, y, bit, on); }
static void synch_bit(int x, int y, int f) { CDECL_FN(void, 0x591e50, int, int, int)(x, y, f); }
static void mark_set(int x, int y, uint32_t bit, int on) { CDECL_FN(void, 0x591db0, int, int, uint32_t, int)(x, y, bit, on); }

// Every map window drawn again (the main one always, the others while shown).
static void map_wins_redraw(void) {
    for (int i = 0; i < 8; i++) {
        uint8_t *w = ((uint8_t **)game_at(MAPWIN_WINS))[i];
        if (!w || (i && !*(int32_t *)(w + MAPWIN_SHOWN))) continue;
        THIS_FN(void, 0x46a550, void *, int)(w, 1);
    }
}
static void map_wins_radius(int x, int y) {
    for (int i = 0; i < 8; i++) {
        uint8_t *w = ((uint8_t **)game_at(MAPWIN_WINS))[i];
        if (!w || (i && !*(int32_t *)(w + MAPWIN_SHOWN))) continue;
        THIS_FN(void, 0x46a2a0, void *, int, int, int, int)(w, x, y, 0, 2);
    }
}

// A mark (modes 0x1a..0x1d: 4, 0x40, 8, 0x400) taken off (flag set) or put on; returns whether that changes the square
// (the mark's own bit 4 counts only on land).
static int paint_mark(int sx, int sy, uint32_t bit, int flag, int land_test) {
    uint8_t *sq = square(sx, sy);
    int had = (marks_of(sq) & (0x80000000 | bit)) == bit;
    if (land_test) had = had && is_land(sq);
    if (flag) {
        mark_set(sx, sy, bit, 0);
        return had;
    }
    mark_set(sx, sy, bit, 1);
    mark_set(sx, sy, 0x80000000, 0);
    return !had;
}

// Clamped to the rocks' levels.
static int rock_level(int v) { return v < 0 ? 0 : v > 2 ? 2 : v; }

// One square painted in the current mode; `changed`, `world` and `once` as MapWin_editor keeps them.
static void paint_square(uint8_t *mw, int x, int y, int sx, int sy, int flag, int *changed, int *world, int *once) {
    int mode = *word(PAINT_MODE);
    uint8_t *sq = square(sx, sy);
    switch (mode) {
    case 0:  // elevation
        if (*(int32_t *)(mw + MAPWIN_DRAG)) {
            if (flag ? is_land(sq) : !is_land(sq)) CDECL_FN(void, 0x5c2020, int, int, int, int)(sx, sy, flag ? 2 : 3, 1);
        } else if (flag) {
            CDECL_FN(void, 0x5c23e0, int, int)(sx, sy);
        } else {
            CDECL_FN(void, 0x5c2380, int, int)(sx, sy);
        }
        *changed = 1;
        break;
    case 1: {  // rocks
        int r = sq[5] >> 6;
        CDECL_FN(void, 0x591bc0, int, int, int)(sx, sy, rock_level(flag ? r - 1 : r + 1));
        if (flag ? r != 0 : r < 2) *changed = 1;
        break;
    }
    case 2: {  // the river, on the clicked square
        uint32_t it = items_of(square(x, y));
        *world = flag ? (it & 0x100) != 0 : !(it & 0x100);
        bit_set(x, y, 0x100, !flag);
        *once = 1;
        break;
    }
    case 3: {  // fungus... stepped, on the clicked square
        *once = 1;
        if (flag) {
            bit_set(x, y, 0x20000400, 0);
            break;
        }
        uint32_t it = items_of(square(x, y));
        if (!(it & 0x400)) {
            bit_set(x, y, 0x20000400, 1);
            bit_set(x, y, 0x10000000, 0);
        } else if (it & 0x10000) {
            bit_set(x, y, 0x10000, 0);
            bit_set(x, y, 0x20000, 1);
        } else if (it & 0x20000) {
            bit_set(x, y, 0x20000, 0);
        } else {
            bit_set(x, y, 0x10000, 1);
        }
        break;
    }
    case 4: {
        uint32_t it = items_of(sq);
        if (flag) {
            if ((it & 0x10000000) || !(it & 0x100000)) *changed = 1;
            bit_set(sx, sy, 0x10000000, 0);
            bit_set(sx, sy, 0x100000, 1);
        } else {
            if ((it & 0x100000) || !(it & 0x10000000)) *changed = 1;
            bit_set(sx, sy, 0x10000000, 1);
            bit_set(sx, sy, 0x20100400, 0);
        }
        break;
    }
    case 5: {  // the player's knowledge of the square
        int p = *word(PLAYER);
        int seen = (*(uint32_t *)fdata(p) & 0x200) || (sq[4] & (1 << p));
        if (flag) {
            if (seen) *changed = 1;
            sq[4] &= (uint8_t)~(1 << p);
            int b = CDECL_FN(int, 0x4e3a50, int, int)(sx, sy);
            if (b >= 0) ((uint8_t *)game_bases + 0x134 * b)[0xa] &= (uint8_t)~(1 << *word(PLAYER));
        } else {
            if (!seen) *changed = 1;
            CDECL_FN(void, 0x5b5ad0, int, int, int)(sx, sy, p);
            synch_bit(sx, sy, *word(PLAYER));
        }
        break;
    }
    case 0x1a: *changed = paint_mark(sx, sy, 4, flag, 1); break;
    case 0x1b: *changed = paint_mark(sx, sy, 0x40, flag, 0); break;
    case 0x1c: *changed = paint_mark(sx, sy, 8, flag, 0); break;
    case 0x1d: *changed = paint_mark(sx, sy, 0x400, flag, 0); break;
    default: {  // an item of the table, only on squares of the clicked one's kind
        if ((unsigned)mode > 0x1d) break;  // the original reads past its table here; not reachable from the menus
        const uint32_t *entry = (const uint32_t *)game_at(PAINT_ITEMS + 0x20 * (uint32_t)(mode - 6));
        uint32_t bit = entry[0], clear = entry[1];
        if (is_land(square(x, y)) != is_land(sq)) break;
        if (flag) {
            if (items_of(sq) & bit) *changed = 1;
            bit_set(sx, sy, bit, 0);
        } else {
            if (!(items_of(sq) & bit)) *changed = (bit & 0xc) ? 2 : 1;
            if (bit & 8) bit |= 4;
            bit_set(sx, sy, clear, 0);
            bit_set(sx, sy, bit, 1);
        }
        break;
    }
    }
}

// MapWin_editor (0x46b510, thiscall, 3 arguments; the map's clicks and drags in the editor, menu_proc's 0xa20 and 0xa21):
// the paint mode (0x945ae0) applied around (x, y) with the brush (0x945ae4); `flag` is the clicked button (set: lower,
// take off). While dragging (the window's 0x1dd8c) the same square twice in a row does nothing. The brush covers the
// squares of the first `radius` rings of the ring list (a brush of 1 every other one of them, from the second); a brush of
// 0, outside a drag, spreads ring by ring (up to ring 8) until a square changes. Each square inside the map (columns
// wrapped unless the map is flat, 0x94988c bit 0) is painted (paint_square) and every faction's view of it brought up to
// date (synch_bit 0x591e50, factions 1..7); the river and fungus modes paint the clicked square once. Then the windows
// are drawn: in a drag (unless its bit 4 is set) only around the square, in this window (0x46a2a0); the elevation and
// river modes (when the river changed) and mode 0x12 (when something changed) redo the world's look (0x5c5a30) and draw
// every shown map window (0x46a550); a single square changed outside a spread is drawn around it in every shown window;
// anything else draws every shown window.
static void UI_THIS mapwin_editor(uint8_t *mw, int x, int y, int flag) {
    if (*(int32_t *)(mw + MAPWIN_DRAG)) {
        if (x == *(int32_t *)(mw + MAPWIN_DRAG_X) && y == *(int32_t *)(mw + MAPWIN_DRAG_Y)) return;
        *(int32_t *)(mw + MAPWIN_DRAG_X) = x;
        *(int32_t *)(mw + MAPWIN_DRAG_Y) = y;
    }
    int brush = *word(BRUSH);
    int step = brush == 1 ? 2 : 1;
    int radius = brush > 1 ? brush - 1 : brush;
    const int32_t *ring_end = word(RING_END);
    int start = 0, end = ring_end[radius + 1];
    int changed = 0, once = 0, grow = 0, world = 1;
    for (int ring = 0; !once && ring <= 8; ring++) {
        if (ring) {
            if (*word(BRUSH) || *(int32_t *)(mw + MAPWIN_DRAG)) break;
            start = ring_end[ring];
            end = ring_end[ring + 1];
            step = 1;
            grow = 1;
        }
        for (int i = start; i < end; i += i ? step : 1) {
            int width = *word(MAP_W);
            int sx = word(OFFSET_X)[i] + x;
            if (!(*byte(MAP_FLAGS) & 1)) {
                if (sx < 0) sx += width;
                else if (sx >= width) sx -= width;
            }
            int sy = word(OFFSET_Y)[i] + y;
            if (sy < 0 || sy >= *word(MAP_H) || sx < 0 || sx >= width) continue;
            paint_square(mw, x, y, sx, sy, flag, &changed, &world, &once);
            for (int f = 1; f < 8; f++) synch_bit(sx, sy, f);
            if (once) break;
        }
        if (changed) break;
    }
    int drag = *(int32_t *)(mw + MAPWIN_DRAG);
    if (drag && !(drag & 4)) {
        THIS_FN(void, 0x46a2a0, void *, int, int, int, int)(mw, x, y, radius, 2);
        return;
    }
    int mode = *word(PAINT_MODE);
    if (mode == 0 || mode == 2 || (mode == 0x12 && changed)) {
        if (!world) return;
        CDECL_FN(void, 0x5c5a30, void)();
        map_wins_redraw();
        return;
    }
    if (!grow && !*word(BRUSH) && changed <= 1) {
        if (changed) map_wins_radius(x, y);
        return;
    }
    map_wins_redraw();
}

// ---- The base screen's editor lists -----------------------------------------------------------------------------------

enum {
    CUR_BASE = 0x90ea30,      // the current base's record
    CUR_BASE_ID = 0x689370,
    BASES_IN_GAME = 0x9a64cc,
    FACILITY = 0x9a4b68,      // the facility table, 0x30 apart: name at 0, the technology it needs at 0x14
    PROJECTS = 0x9a6514,      // where each secret project stands: a base, -1 not built, -2 destroyed
    BW_FAC_ITEM = 0x40b0c,    // the BaseWin's word passed to set_fac with a facility
    S_BASEFAC = 0x682d9c, S_FAC_SEP = 0x682da8, S_FAC_AVAIL = 0x682dac, S_FAC_NOT = 0x682db0,
    S_SECRETS = 0x682db4, S_PROJ_SEP = 0x682dc0, S_PROJ_WHERE = 0x682dc4, S_PROJ_BASE_SEP = 0x682dd0,
    S_COPY_TO = 0x682dd4, S_COPY_FROM = 0x682de8, S_COPY_SEP = 0x682df8,
    ALL_MY_BASES = 9998, ALL_BASES = 9999,
};
enum {
    L_FAC_ADD = 0x10e, L_FAC_REMOVE = 0x3f0, L_HAVE = 0x354, L_AVAIL = 0xf7, L_NOT = 0x136,
    L_PROJ_DESTROYED = 0x355, L_PROJ_NOT_BUILT = 0x359, L_PROJ_DESTROY = 0x35a,
    L_COPY_MINE = 0x399, L_COPY_ALL = 0x39a,
};

static uint8_t *base(int b) { return (uint8_t *)game_bases + BASE_SIZE * b; }
static uint8_t *cur_base(void) { return *(uint8_t **)game_at(CUR_BASE); }
static char *xlate(char *s) { return game_strings_get(game_strings, s); }
static char *facility_name(int f) { return *(char **)game_at(FACILITY + 0x30 * (uint32_t)f); }
static void bw_redraw(void *bw) { UI_VCALL(void(UI_THIS *)(void *), bw, 0xf8); }

// Every base as a list line (its name, a separator and its faction's noun), the current base's faction's first.
static void base_items(uint8_t *p, uint32_t sep) {
    for (int pass = 0; pass < 2; pass++) {
        for (int b = 0; b < *word(BASES_IN_GAME); b++) {
            uint8_t *bb = base(b);
            if ((bb[4] == cur_base()[4]) != (pass == 0)) continue;
            text(STR)[0] = 0;
            strcat_(text(STR), (char *)bb + 0x13);
            strcat_(text(STR), text(sep));
            strcat_(text(STR), noun(bb[4]));
            pop_item(p, text(STR), b);
        }
    }
}

// base_editor_fac (0x41b790, thiscall on the BaseWin): the base's facilities as a list (each with whether the base has it,
// can build it or not), the one picked switched (set_fac 0x4e48b0: taken away when the base has it, else given) and the
// base screen drawn again, the list opened again on it until cancelled. The Popup is started again over itself each time,
// as the original does.
static void UI_THIS base_editor_fac(uint8_t *bw) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    int chosen = -1;
    for (;;) {
        *word(POP_STYLE) = 6;
        parse_says(0, (char *)cur_base() + 0x13);
        pop_start(p, S_BASEFAC, 0x42);
        THIS_FN(void, 0x601820, void *, char *)(p, label(L_FAC_ADD));
        THIS_FN(void, 0x6017a0, void *, char *)(p, label(L_FAC_REMOVE));
        for (int f = 1; f <= 0x40; f++) {
            text(STR)[0] = 0;
            strcat_(text(STR), xlate(facility_name(f)));
            strcat_(text(STR), text(S_FAC_SEP));
            char *state;
            if (CDECL_FN(int, 0x421670, int, int, int)(f, *word(CUR_BASE_ID), 0)) {
                state = label(L_HAVE);
            } else {
                // The line is begun again without the separator, from the name read afresh.
                int avail = game_facility_avail(f, cur_base()[4], *word(CUR_BASE_ID), 0);
                text(STR)[0] = 0;
                strcat_(text(STR), xlate(facility_name(f)));
                strcat_(text(STR), text(avail ? S_FAC_AVAIL : S_FAC_NOT));
                state = label(avail ? L_AVAIL : L_NOT);
            }
            strcat_(text(STR), state);
            pop_item(p, text(STR), f);
        }
        if (chosen >= 0) pop_select(p, chosen);
        int r = pop_exec(p);
        *word(POP_STYLE) = 0;
        if (r < 0) break;
        int on = 1;
        if (r < 0x41) {
            int index, mask;
            CDECL_FN(void, 0x50ba00, int, int *, int *)(r, &index, &mask);
            if (base(*word(CUR_BASE_ID))[0x8c + index] & (uint8_t)mask) on = 0;
        }
        game_set_fac(r, *(int32_t *)(bw + BW_FAC_ITEM), on);
        chosen = r;
        bw_redraw(bw);
    }
    pop_close(p);
}

// base_editor_proj (0x41bbc0, thiscall on the BaseWin): the secret projects as a list (each with the base that has it, or
// destroyed, or whether the base's faction knows its technology), then for the one picked where it stands: destroyed,
// not built, or a base (the current base's faction's first); the base screen drawn again.
static void UI_THIS base_editor_proj(uint8_t *bw) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    *word(POP_STYLE) = 6;
    pop_start(p, S_SECRETS, 0x42);
    for (int i = 0; i < 0x40; i++) {
        uint8_t *fac = (uint8_t *)game_at(FACILITY + 0x30 * (uint32_t)(70 + i));
        text(STR)[0] = 0;
        strcat_(text(STR), xlate(*(char **)fac));
        strcat_(text(STR), text(S_PROJ_SEP));
        int at = word(PROJECTS)[i];
        char *where;
        if (at == -2) where = label(L_PROJ_DESTROYED);
        else if (at == -1)
            where = CDECL_FN(int, 0x5b9f20, int, int)(*(int32_t *)(fac + 0x14), cur_base()[4]) ? label(L_AVAIL) : label(L_NOT);
        else where = (char *)base(at) + 0x13;
        strcat_(text(STR), where);
        pop_item(p, text(STR), i);
    }
    int project = pop_exec(p);
    *word(POP_STYLE) = 0;
    if (project >= 0) {
        game_parse_say(0, (int)(uintptr_t)facility_name(70 + project), -1, -1);
        *word(POP_STYLE) = 6;
        pop_start(p, S_PROJ_WHERE, 0x42);
        pop_item(p, label(L_PROJ_NOT_BUILT), ALL_BASES);
        pop_item(p, label(L_PROJ_DESTROY), ALL_MY_BASES);
        base_items(p, S_PROJ_BASE_SEP);
        int r = pop_exec(p);
        *word(POP_STYLE) = 0;
        if (r >= 0) {
            if (r >= 9000) r -= 10000;
            word(PROJECTS)[project] = r;
            bw_redraw(bw);
        }
    }
    pop_close(p);
}

// base_editor_copy (0x41c240, thiscall on the BaseWin, `to`): the base's facilities copied to a base picked from a list (or
// to every other base of its faction, or every other base) when `to` is set, or from the picked base; the base screen
// drawn again.
static void UI_THIS base_editor_copy(uint8_t *bw, int to) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    parse_says(0, (char *)cur_base() + 0x13);
    *word(POP_STYLE) = 6;
    pop_start(p, to ? S_COPY_TO : S_COPY_FROM, 0x42);
    if (to) {
        text(STR)[0] = 0;
        strcat_(text(STR), label(L_COPY_MINE));
        pop_item(p, text(STR), ALL_MY_BASES);
        text(STR)[0] = 0;
        strcat_(text(STR), label(L_COPY_ALL));
        pop_item(p, text(STR), ALL_BASES);
    }
    base_items(p, S_COPY_SEP);
    int r = pop_exec(p);
    *word(POP_STYLE) = 0;
    if (r >= 0) {
        for (int i = 0; i < 9; i++) {
            uint8_t *cur = cur_base();
            if (!to) {
                cur[0x8c + i] = base(r)[0x8c + i];
            } else if (r < ALL_MY_BASES) {
                base(r)[0x8c + i] = cur[0x8c + i];
            } else {
                for (int b = 0; b < *word(BASES_IN_GAME); b++) {
                    if (b == *word(CUR_BASE_ID)) continue;
                    if (r == ALL_MY_BASES && base(b)[4] != cur[4]) continue;
                    base(b)[0x8c + i] = cur[0x8c + i];
                }
            }
        }
        bw_redraw(bw);
    }
    pop_close(p);
}

enum {
    BM_POP_UP = 1, BM_POP_DOWN, BM_FACILITIES, BM_PROJECTS, BM_COPY_FROM, BM_CLEAR, BM_ALL_FACILITIES, BM_FLAG_8000,
    BM_DESTROY, BM_COPY_TO, BM_NUTRIENTS, BM_MINERALS, BM_FACTION, BM_ORIGINAL,
    BM_SEPARATOR = 0x63,
    L_BM_POP_UP = 0x350, L_BM_POP_DOWN = 0x351, L_BM_COPY_FROM = 0x356, L_BM_COPY_TO = 0x398, L_BM_CLEAR = 0x357,
    L_BM_ALL = 0x358, L_BM_FLAG_ON = 0x381, L_BM_FLAG_OFF = 0x380, L_BM_FACILITIES = 0x352, L_BM_PROJECTS = 0x353,
    L_BM_NUTRIENTS = 0x3d6, L_BM_MINERALS = 0x3d7, L_BM_FACTION = 0x40f, L_BM_ORIGINAL = 0x410, L_BM_DESTROY = 0x386,
    S_BM_DESTROY = 0x682dfc, S_BM_NUTRIENTS = 0x682e0c, S_BM_MINERALS = 0x682e20, S_BM_FACTION = 0x682e34,
    S_BM_ORIGINAL = 0x682e40, S_BM_ASSIMILATED = 0x682e50,
    NUMBER_ANSWER = 0x9bb598, NUMBER_CALLBACK = 0x5398e0, BM_MENU_CALLBACK = 0x539920,
    MAIN_IFACE_WIN = 0x7ae820, BASEWIN = 0x6a7628, BASEWIN_IFACE = 0x6a803c,
};

static void bm_add(struct game_pulldown *m, int id, int label_index) { game_pulldown_add_item(m, id, label(label_index)); }
static void bm_redraw_base(void) { CDECL_FN(void, 0x4ec3b0, int)(1); }
static int ask_number(uint32_t label_addr, int value, uint32_t callback) {
    return game_x_pop_ask_number(text(label_addr), value, callback ? (int)game_va(callback) : 0);
}

// base_editor_menu (0x41c7a0, thiscall on the BaseWin; 'e' on the base screen in the editor): a menu at the mouse of what the
// editor can change about the base, and the choice carried out: its population one up (to 99) or down (to 1), then the
// base worked out again (0x4e39d0, 0x4ec3b0) and both screens drawn when the base screen is up; the facility and project
// lists; facilities copied from or to other bases; every facility taken away, or every one it can build given (ten
// passes); its flag 0x8000 switched; the base destroyed after a question (0x4e5250; the base screen closed and the map
// brought back); its nutrients and minerals asked for (both kept at 0 or more; nutrients also set the stored ones, and
// the minerals' last word copied); its faction picked (the square's owner too, its counters cleared, 0x523dd0) or the
// faction it came from (picking one other than the owner asks for the turns it has to be assimilated, 20 to start).
static void UI_THIS base_editor_menu(uint8_t *bw) {
    union {
        struct game_pulldown m;
        uint8_t bytes[0x1000];
    } menu __attribute__((aligned(16)));
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pulldown_ctor(&menu.m);
    pop_open(p);
    int32_t x, y;
    win_get_mouse_pos((struct game_win *)bw, &x, &y);
    win_client_to_screen_2((struct game_win *)bw, &x, &y);
    struct game_pulldown *m = &menu.m;
    pulldown_init(&m->win, 0);
    bm_add(m, BM_POP_UP, L_BM_POP_UP);
    bm_add(m, BM_POP_DOWN, L_BM_POP_DOWN);
    pulldown_add_separator(m, BM_SEPARATOR);
    bm_add(m, BM_COPY_FROM, L_BM_COPY_FROM);
    bm_add(m, BM_COPY_TO, L_BM_COPY_TO);
    bm_add(m, BM_CLEAR, L_BM_CLEAR);
    bm_add(m, BM_ALL_FACILITIES, L_BM_ALL);
    pulldown_add_separator(m, BM_SEPARATOR);
    bm_add(m, BM_FLAG_8000, (*(uint32_t *)(cur_base() + 0x34) & 0x8000) ? L_BM_FLAG_ON : L_BM_FLAG_OFF);
    pulldown_add_separator(m, BM_SEPARATOR);
    bm_add(m, BM_FACILITIES, L_BM_FACILITIES);
    bm_add(m, BM_PROJECTS, L_BM_PROJECTS);
    pulldown_add_separator(m, BM_SEPARATOR);
    bm_add(m, BM_NUTRIENTS, L_BM_NUTRIENTS);
    bm_add(m, BM_MINERALS, L_BM_MINERALS);
    pulldown_add_separator(m, BM_SEPARATOR);
    bm_add(m, BM_FACTION, L_BM_FACTION);
    bm_add(m, BM_ORIGINAL, L_BM_ORIGINAL);
    bm_add(m, BM_DESTROY, L_BM_DESTROY);
    game_pulldown_show(m, x, y, (void *)(uintptr_t)game_va(BM_MENU_CALLBACK));
    int sel = pulldown_get_selected(m);
    int id = sel < 0x40 ? m->items[sel].id : -1;
    uint8_t *b = cur_base();
    switch (id) {
    case BM_POP_UP:
    case BM_POP_DOWN:
        if (id == BM_POP_UP ? (int8_t)b[6] < 99 : (int8_t)b[6] > 1) b[6] += id == BM_POP_UP ? 1 : -1;
        if (win_is_visible((struct game_win *)bw)) {
            CDECL_FN(void, 0x4e39d0, int)(*(int32_t *)(bw + BW_FAC_ITEM));
            bm_redraw_base();
            bw_redraw(bw);
            THIS_FN(void, 0x5d5a70, void *)(game_at(MAIN_IFACE_WIN));
        }
        break;
    case BM_FACILITIES: base_editor_fac(bw); break;
    case BM_PROJECTS: base_editor_proj(bw); break;
    case BM_COPY_FROM: base_editor_copy(bw, 0); break;
    case BM_COPY_TO: base_editor_copy(bw, 1); break;
    case BM_CLEAR:
        for (int i = 0; i < 9; i++) cur_base()[0x8c + i] = 0;
        bw_redraw(bw);
        break;
    case BM_ALL_FACILITIES:
        for (int pass = 10; pass; pass--)
            for (int f = 1; f < 0x41; f++)
                if (game_facility_avail(f, cur_base()[4], *word(CUR_BASE_ID), 0)) game_set_fac(f, *word(CUR_BASE_ID), 1);
        bw_redraw(bw);
        break;
    case BM_FLAG_8000:
        *(uint32_t *)(b + 0x34) ^= 0x8000;
        bw_redraw(bw);
        break;
    case BM_DESTROY: {
        parse_says(0, (char *)b + 0x13);
        if (!x_pop(S_BM_DESTROY)) break;
        CDECL_FN(void, 0x4e5250, int)(*word(CUR_BASE_ID));
        int shown = win_is_visible(game_at(BASEWIN));
        *(int32_t *)(bw + 0x40b28) = 0;
        THIS_FN(void, 0x616730, void *)(bw + 0x1d148);
        if (win_is_visible(game_at(BASEWIN))) THIS_FN(void, 0x45d380, void *)(game_at(BASEWIN_IFACE));
        CDECL_FN(void, 0x5fcbb0, void)();
        if (shown && *word(UNIT_MODE) && *word(CON_VEH) >= 0) {
            uint8_t *v = veh(*word(CON_VEH));
            if (!THIS_FN(int, 0x4216f0, void *, int, int, int)(game_at(CONSOLE), *(int16_t *)v, *(int16_t *)(v + 2), 2))
                THIS_FN(void, 0x515400, void *)(game_at(CONSOLE));
        }
        CDECL_FN(void, 0x46b190, int)(1);
        break;
    }
    case BM_NUTRIENTS:
    case BM_MINERALS: {
        int nutrients = id == BM_NUTRIENTS;
        if (ask_number(nutrients ? S_BM_NUTRIENTS : S_BM_MINERALS, *(int32_t *)(b + (nutrients ? 0x40 : 0x3c)), NUMBER_CALLBACK))
            break;
        int v = *word(NUMBER_ANSWER);
        if (v < 0) v = 0;
        if (nutrients) {
            *(int32_t *)(cur_base() + 0x9c) = v;
            *(int32_t *)(cur_base() + 0x40) = *(int32_t *)(cur_base() + 0x9c);
            *(int32_t *)(cur_base() + 0x44) = *(int32_t *)(cur_base() + 0x50);
        } else {
            *(int32_t *)(cur_base() + 0x3c) = v;
        }
        bw_redraw(bw);
        break;
    }
    case BM_FACTION:
    case BM_ORIGINAL: {
        int faction = id == BM_FACTION;
        game_popup_start(p, game_pop_file, text(faction ? S_BM_FACTION : S_BM_ORIGINAL), -1, 0, 0x40, 0);
        for (int f = 1; f < 8; f++) {
            *word(GENDER) = *(int32_t *)(def(f) + 0x2fc);
            *word(PLURAL) = *(int32_t *)(def(f) + 0x300);
            if (faction) {
                pop_item(p, (char *)def(f) + 0x2e4, f);
            } else {
                text(STR)[0] = 0;
                parse_says(0, (char *)def(f) + 0x2e4);
                pop_item(p, text(STR), f);
            }
        }
        pop_select(p, cur_base()[faction ? 4 : 5]);
        int r = pop_exec(p);
        if (r <= 0) break;
        if (faction) {
            CDECL_FN(void, 0x591b10, int, int, int)(*(int16_t *)cur_base(), *(int16_t *)(cur_base() + 2), r);
            cur_base()[5] = (uint8_t)r;
            cur_base()[4] = (uint8_t)r;
            *(int32_t *)(cur_base() + 0x4c) = 0;
            *(int32_t *)(cur_base() + 0x44) = 0;
            *(int32_t *)(cur_base() + 0x50) = 0;
            CDECL_FN(void, 0x523dd0, void)();
        } else {
            uint8_t *cb = cur_base();
            if (cb[5] != r) {
                if (!cb[7]) cb[7] = 0x14;
                if (ask_number(S_BM_ASSIMILATED, cur_base()[7], 0)) break;
                cur_base()[7] = *byte(NUMBER_ANSWER);
            } else {
                cb[7] = 0;
            }
            cur_base()[5] = (uint8_t)r;
        }
        bm_redraw_base();
        bw_redraw(bw);
        CDECL_FN(void, 0x46b190, int)(1);
        update_data();
        break;
    }
    default: break;
    }
    pop_close(p);
    pulldown_dtor(&menu.m);
}

// ---- The editor's map and faction commands (0x4e0120..0x4e1fff) ------------------------------------------------------

int scened_paint_pic(int mode, const int32_t bits[20]) {
    if (mode < 6 || mode >= 0x1a) return mode + 0x3f3;
    int m = mode - 6;
    for (int i = 0x13; i >= 0; i--) {
        if (bits[i] == 0 && m >= i) m--;
    }
    return m + 0x3f9;
}

enum {
    S_ENERGY = 0x6890e0, S_YEAR = 0x6890f0, S_RELOAD_WHO = 0x6890fc, S_RELOAD_FILE = 0x689108, S_ELIMINATE = 0x689114,
    S_MINOR = 0x689120, S_TERRAIN = 0x68912c, S_TERRAIN_SEP = 0x68913c, S_BRUSH = 0x689140, S_MAP_FLAT = 0x689148,
    S_MAP_ROUND = 0x689150, S_FUNGUS = 0x68915c, S_FUNGUS_MORE = 0x689168, S_ROCKS = 0x689174, S_NAT_PLACE = 0x689180,
    S_NAT_UNPLACE = 0x68918c, S_PROTECT_OFF = 0x689198, S_PROTECT_ON = 0x6891a4,
};
enum {
    TURN = 0x9a64d4, YEAR_BASE = 0x94b4d0,   // the turn, and the year turn 0 stands for
    VEHS_IN_GAME = 0x9a64c8,
    MAP_SQUARE_COUNT = 0x949884, MAP_SEED = 0x949878, MAP_FUNGUS_PASS = 0x94a2b8,
    INFOWIN = 0x7ad2a0, INFOWIN_STATE = 0x7ad330, IFACE_WIN = 0x7ae820,
    PAINT_BUTTON = 0x7cd1c0, PAINT_BUTTON_PIC = 0x7cd244,   // the paint mode's button and its picture
    BRUSH_BUTTON = 0x7cd254, BRUSH_BUTTON_PIC = 0x7cd2d8,
    SCREEN_W = 0x9b7b1c, CONSOLE_COUNTER = 0x23bd4,          // a Console word fungus's loop counts in
    PAINT_ITEM_LIST = 0x691878,  // the paint items again, from their two label handles (the item bit at +0x10)
    NATURAL = 0x94ade0,          // sixteen natural features, 8 bytes apart: each one's name handle first
    LANDMARKS = 0x949894,        // the landmarks, 0x28 apart: x, y, name
    MAP_REDRAW_TO = 0x1dd98,
};

static int32_t *map_words(int i) { return (int32_t *)(square(0, 0) + 0x2c * i); }
static void map_redraw_all(void) { CDECL_FN(void, 0x46b190, int)(1); }
static void world_look(void) { CDECL_FN(void, 0x5c5a30, void)(); }
static void infowin_redraw(void) {
    *word(INFOWIN_STATE) = 7;
    THIS_FN(void, 0x458910, void *)(game_at(INFOWIN));
}
static void iface_redraw(void) { THIS_FN(void, 0x45b550, void *)(game_at(IFACE_WIN)); }
static void button_pic(uint32_t button, uint32_t pic_word, int pic) {
    if (*word(pic_word) != pic) THIS_FN(void, 0x62b870, void *, int, int)(game_at(button), pic, 1);
}
static int x_pop_list(uint32_t label_addr) { return CDECL_FN(int, 0x5bf3f0, char *, int, int)(text(label_addr), 0x40, 0); }
static void plan_redraw(void) { THIS_FN(void, 0x41e790, void *)(game_at(PLANWIN)); }

// Every square's item word with `keep` and its seven copies (the sight words after it) made the same.
static void squares_items(uint32_t keep) {
    for (int i = 0; i < *word(MAP_SQUARE_COUNT); i++) {
        int32_t *sq = map_words(i);
        sq[2] &= (int32_t)keep;
        for (int k = 0; k < 7; k++) sq[4 + k] = sq[2];
    }
}

// No units or bases (the counts cleared, the Console moving none).
static void clear_counts(void) {
    *word(VEHS_IN_GAME) = 0;
    *word(BASES_IN_GAME) = 0;
    *word(UNIT_MODE) = 0;
    *word(CON_VEH) = -1;
}

// editor_energy (0x4e0120, 0x608): a faction picked; its energy asked, with every faction's leader and energy put in the
// parse slots for the question's text (the picked one's title in slot 0), and set; the base screen and the panels drawn
// again.
static void UI_THIS editor_energy(void *console) {
    undo_save();
    int f = editor_who(*word(PLAYER), 1);
    if (f < 0) return;
    parse_says(0, (char *)def(f) + 0x304);
    for (int i = 1; i < 8; i++) {
        *word(GENDER) = *(int32_t *)def(i);
        *word(PLURAL) = 0;
        parse_says(i, (char *)def(i) + 0x34);
        game_parse_num(i, *fword(i, 0x220));
    }
    if (ask_number(S_ENERGY, *fword(f, 0x220), 0)) return;
    *fword(f, 0x220) = *word(NUMBER_ANSWER);
    plan_redraw();
    update_data();
    (void)console;
}

// editor_year (0x4e0210, 0x609): the year asked and the turn set from it (at least 1); the main map's title drawn again
// through its virtual slot 0x30, the base screen and the panels.
static void UI_THIS editor_year(void *console) {
    (void)console;
    undo_save();
    if (ask_number(S_YEAR, CDECL_FN(int, 0x5c89a0, int)(*word(TURN)), 0)) return;
    int t = *word(NUMBER_ANSWER) - *word(YEAR_BASE);
    *word(TURN) = t < 1 ? 1 : t;
    uint8_t *o = vbase(((uint8_t **)game_at(MAPWIN_WINS))[0], 1);
    UI_VCALL(void(UI_THIS *)(void *), o, 0x30);
    plan_redraw();
    update_data();
}

// editor_reload_faction (0x4e0290, 0x60b): a faction picked and the name of its file asked; the file name and the search
// key set from the answer and the faction read again (0x586050, 0x5b0d70).
static void UI_THIS editor_reload_faction(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    *word(POP_STYLE) = 6;
    pop_start(p, S_RELOAD_WHO, 0x40);
    faction_items(p, 1, -1);
    int f = pop_exec(p);
    *word(POP_STYLE) = 0;
    if (f >= 0 && !game_x_pop_ask(text(S_RELOAD_FILE), 0x50, (char *)def(f) + 4, 0, 0)) {
        strcpy_((char *)def(f) + 4, text(EDITS));
        strcpy_((char *)def(f) + 0x1c, text(EDITS));
        CDECL_FN(void, 0x586050, int)(f);
        CDECL_FN(void, 0x5b0d70, int)(f);
    }
    pop_close(p);
}

// editor_eliminate (0x4e05e0, 0x60a): a faction picked and taken out of the game: its human and alive bits cleared, its
// bases destroyed from the last down (0x4e5250), the maps drawn again and the faction's end recorded (0x5b3380, -2).
static void UI_THIS editor_eliminate(void *console) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    *word(POP_STYLE) = 6;
    pop_start(p, S_ELIMINATE, 0x40);
    faction_items(p, 1, -1);
    int f = pop_exec(p);
    *word(POP_STYLE) = 0;
    if (f >= 0) {
        uint8_t keep = (uint8_t)~(1u << f);
        *byte(HUMANS) &= keep;
        *byte(ALIVE) &= keep;
        for (int b = *word(BASES_IN_GAME) - 1; b >= 0; b--) {
            if (((uint8_t *)game_bases)[BASE_SIZE * b + 4] == f) CDECL_FN(void, 0x4e5250, int)(b);
        }
        map_redraw_all();
        CDECL_FN(void, 0x5b3380, int, int)(f, -2);
    }
    pop_close(p);
}

// editor_landmark (0x4e09b0, 0x60c): the landmark at the cursor's square (0x5bfe90) named or renamed (0x5b9510).
static void UI_THIS editor_landmark(void *console) {
    (void)console;
    undo_save();
    int i = *word(RING);
    CDECL_FN(void, 0x5b9510, int)(CDECL_FN(int, 0x5bfe90, int, int)(word(RING_X)[i], word(RING_Y)[i]));
}

// editor_map_save (0xa00, 0x4e09e0): the map saved (0x5abb90, its file dialog); the info panel drawn again.
static void UI_THIS editor_map_save(void *console) {
    (void)console;
    CDECL_FN(void, 0x5abb90, void)();
    infowin_redraw();
}

// editor_map_load (0xa01, 0x4e0a00): unless the map's file dialog is cancelled (0x5ab600), the map read: no units or
// bases, the world map's flag 4 set, the maps and the info panel drawn again.
static void UI_THIS editor_map_load(void *console) {
    (void)console;
    if (CDECL_FN(int, 0x5ab600, void)()) return;
    int32_t v = *word(VIEW);
    clear_counts();
    *word(VIEW) = v | 4;
    map_redraw_all();
    infowin_redraw();
}

// editor_paint_mode (0x4e0a50, 1-5 and 0xa10..0xa16): the paint mode set, the info panel and the interface drawn again,
// and the paint button's picture set: 0x3f3 + the mode, or for an item mode (6..0x19) 0x3f9 + its place among the items
// that have a bit (each item without one, at or before it, moves it a place down).
static void UI_THIS editor_paint_mode(void *console, int mode) {
    (void)console;
    *word(PAINT_MODE) = mode;
    infowin_redraw();
    iface_redraw();
    int32_t bits[20];
    for (int i = 0; i < 20; i++) bits[i] = *word(PAINT_ITEMS + 0x20 * (uint32_t)i);
    button_pic(PAINT_BUTTON, PAINT_BUTTON_PIC, scened_paint_pic(mode, bits));
}

// editor_paint_minor (0x4e0ad0, 0xa19): one of the marks (0x1a..) picked from a list as the paint mode.
static void UI_THIS editor_paint_minor(void *console) {
    int r = x_pop_list(S_MINOR);
    if (r >= 0) editor_paint_mode(console, r + 0x1a);
}

// editor_terrain (0x4e0b00, 6 and 0xa15): the paint items listed (those with a bit; a line is the item's name, then " /"
// and its other name when the two differ), the current one selected, and the paint mode set from the answer, 6 on: a
// cancel sets mode 5, as the original does.
static void UI_THIS editor_terrain(void *console) {
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    *word(POP_STYLE) = 6;
    pop_start(p, S_TERRAIN, 0);
    for (int i = 0; i < 20; i++) {
        uint32_t *item = (uint32_t *)game_at(PAINT_ITEM_LIST + 0x20 * (uint32_t)i);
        if (!item[4]) continue;
        char *a = game_strings_get(game_strings, (char *)(uintptr_t)item[0]);
        text(STR)[0] = 0;
        strcat_(text(STR), a);
        char *b = game_strings_get(game_strings, (char *)(uintptr_t)item[1]);
        if (CDECL_FN(int, 0x645660, const char *, const char *)(game_strings_get(game_strings, (char *)(uintptr_t)item[0]), b)) {
            strcat_(text(STR), text(S_TERRAIN_SEP));
            strcat_(text(STR), game_strings_get(game_strings, (char *)(uintptr_t)item[1]));
        }
        pop_item(p, text(STR), i);
        if (i == *word(PAINT_MODE) - 6) pop_select(p, i);
    }
    int r = pop_exec(p);
    editor_paint_mode(console, r + 6);
    *word(POP_STYLE) = 0;
    pop_close(p);
}

// editor_brush (0x4e0ea0, 7 and 0xa24): the brush picked from a list (the current one selected); the info panel and the
// interface drawn again and, outside the 800-wide layout, the brush button's picture set.
static void UI_THIS editor_brush(void *console) {
    (void)console;
    *word(POP_STYLE) = 6;
    int r = CDECL_FN(int, 0x5bf390, char *, int, int, int)(text(S_BRUSH), *word(BRUSH), 0x40, 0);
    *word(POP_STYLE) = 0;
    if (r >= 0) *word(BRUSH) = r;
    infowin_redraw();
    iface_redraw();
    if (*word(SCREEN_W) != 800) button_pic(BRUSH_BUTTON, BRUSH_BUTTON_PIC, *word(BRUSH) + 0x40c);
}

// editor_map_flat (0x4e0f30, 0xa48): the map's flat flag switched, the maps and the world map drawn again, and the player
// told which it now is.
static void UI_THIS editor_map_flat(void *console) {
    (void)console;
    undo_save();
    *word(MAP_FLAGS) ^= 1;
    map_redraw_all();
    THIS_FN(void, 0x5d5a70, void *)(game_at(WORLD_WIN));
    game_x_pop(text(*byte(MAP_FLAGS) & 1 ? S_MAP_FLAT : S_MAP_ROUND), 0);
}

// editor_climate (0x4e0f80, 0xa51): the climate worked out again (0x5c58e0), the world's look and the maps.
static void UI_THIS editor_climate(void *console) {
    (void)console;
    undo_save();
    CDECL_FN(void, 0x5c58e0, void)();
    world_look();
    map_redraw_all();
}

// editor_generate (0x4e0fa0, 8 and 0xa30): unless the generator's question is turned down (0x58c2a0), the world's look and
// the maps drawn again.
static void UI_THIS editor_generate(void *console) {
    (void)console;
    undo_save();
    if (CDECL_FN(int, 0x58c2a0, int, int)(0, 0)) return;
    world_look();
    map_redraw_all();
}

static void pane_by_view(void) { pane_show((*byte(VIEW) & 0x80) && (*byte(VIEW) & 0x40)); }

// editor_build_world (0x4e0fd0, 9 and 0xa31): no units or bases, every square's ownership bits (1, 2) cleared, the
// Console's 0x9392a8 cleared, the world map's flag 4 set, the main map drawn again from its top (-14), the world built
// (world_build, 0x5c86e0) with everything shown, the maps drawn (twice when the view didn't show everything before, the
// second time with it hidden again), and the editor's pane shown or hidden by the view.
static void UI_THIS editor_build_world(void *console) {
    (void)console;
    undo_save();
    clear_counts();
    for (int i = 0; i < *word(MAP_SQUARE_COUNT); i++) map_words(i)[2] &= ~3;
    *word(0x9392a8) = 0;
    *word(VIEW) |= 4;
    uint8_t *mw = ((uint8_t **)game_at(MAPWIN_WINS))[0];
    *(int32_t *)(mw + MAP_REDRAW_TO) = -14;
    THIS_FN(void, 0x46a550, void *, int)(mw, 1);
    int all = *word(VIEW) & 0x80;
    *word(VIEW) |= 0x80;
    CDECL_FN(void, 0x5c86e0, void)();
    map_redraw_all();
    if (!all) {
        *word(VIEW) &= ~0x80;
        map_redraw_all();
    }
    pane_by_view();
}

// editor_build_world_hidden (0x4e10c0, 0 and 0xa32): as editor_build_world without the main map's redraw and the
// 0x9392a8 word: the world built with everything hidden, the view's 0x80 put back, the pane shown or hidden, the maps
// drawn.
static void UI_THIS editor_build_world_hidden(void *console) {
    (void)console;
    undo_save();
    int32_t v = *word(VIEW) | 4;
    clear_counts();
    *word(VIEW) = v;
    for (int i = 0; i < *word(MAP_SQUARE_COUNT); i++) map_words(i)[2] &= ~3;
    int all = *word(VIEW) & 0x80;
    *word(VIEW) &= ~0x80;
    CDECL_FN(void, 0x5c86e0, void)();
    if (all) *word(VIEW) |= 0x80;
    pane_by_view();
    map_redraw_all();
}
// A new map seed, a random number from 0 to 0x7ffe, drawn as the original's call at `site` draws it: test runs
// A new map seed, a random number from 0 to 0x7ffe, drawn as the original's call at  draws it: test runs
// (CHIRON_FIXED_TIME) patch that call into a constant load (patches.c), and the constant is read from there, so that the
// seed is the same in both runs of a scene.
static int seed_random(uint32_t site) {
    const uint8_t *p = (const uint8_t *)game_at(site);
    if (p[0] == 0xb8) return *(const int32_t *)(p + 1);  // mov eax, imm32
    return game_random(0, 0x7fff);
}

// editor_seed_all (0x4e1190, 0xa40): a new map seed (a random number plus one), every square's items 0x30100400 taken
// away (and its sight copies made the same), the maps drawn again.
static void UI_THIS editor_seed_all(void *console) {
    (void)console;
    undo_save();
    *word(MAP_SEED) = seed_random(0x4e119d) + 1;
    squares_items(0xcfeffbff);
    map_redraw_all();
}

// editor_seed (0x4e1200, 0xa41): with no seed, a new one; with one, the seed cleared and the item 0x400 taken from every
// square that has it without 0x20000000 (0x20000000 too, and its sight copies made the same). The maps drawn again.
static void UI_THIS editor_seed(void *console) {
    (void)console;
    undo_save();
    if (*word(MAP_SEED) == 0) {
        *word(MAP_SEED) = seed_random(0x4e1217) + 1;
        map_redraw_all();
        return;
    }
    *word(MAP_SEED) = 0;
    for (int i = 0; i < *word(MAP_SQUARE_COUNT); i++) {
        int32_t *sq = map_words(i);
        if ((sq[2] & 0x400) && !(sq[2] & 0x20000000)) {
            sq[2] &= (int32_t)0xdffffbff;
            for (int k = 0; k < 7; k++) sq[4 + k] = sq[2];
        }
    }
    map_redraw_all();
}

// editor_world (0xa50, 0x4e1290): a new world: no units or bases, the world map's flag 4 set, the map made again
// (0x591040, 0x58ced0(2), 0x590e90, 0x590ed0, the regions 0x59a220, 0x591040 again), the maps and the world map drawn.
static void UI_THIS editor_world(void *console) {
    (void)console;
    undo_save();
    int32_t v = *word(VIEW);
    clear_counts();
    *word(VIEW) = v | 4;
    CDECL_FN(void, 0x591040, void)();
    CDECL_FN(void, 0x58ced0, int)(2);
    CDECL_FN(void, 0x590e90, void)();
    CDECL_FN(void, 0x590ed0, void)();
    THIS_FN(void, 0x59a220, void *)(game_at(0x945b00));
    CDECL_FN(void, 0x591040, void)();
    map_redraw_all();
    THIS_FN(void, 0x5d5a70, void *)(game_at(WORLD_WIN));
}

// editor_clear_owners (0xa52, 0x4e1300): the world map's flag 4 set, no units or bases, every square's ownership bits
// cleared (its sight copies made the same), the factions' map knowledge reset (0x523dd0), the maps drawn again.
static void UI_THIS editor_clear_owners(void *console) {
    (void)console;
    undo_save();
    *word(VIEW) |= 4;
    clear_counts();
    squares_items(~3u);
    CDECL_FN(void, 0x523dd0, void)();
    map_redraw_all();
}

// editor_strip (0xa53, 0x4e1380): every square's items cut to 0x420347a3 (its sight copies made the same), the maps drawn.
static void UI_THIS editor_strip(void *console) {
    (void)console;
    undo_save();
    squares_items(0x420347a3);
    map_redraw_all();
}

// editor_fungus (0xa36, 0x4e13e0): how much fungus asked; for none, or for some when the second question says to clear it
// first, the fungus (0x20) taken from every square with its sight copies made the same (the copies' index kept in a word of
// the Console, as the original does); for some, the fungus spread (0x5c3440) with the fungus pass word set to the answer
// less one for the call. The maps drawn again.
static void UI_THIS editor_fungus(uint8_t *c) {
    undo_save();
    int a = x_pop_list(S_FUNGUS);
    if (a < 0) return;
    int clear = 1;
    if (a > 0) {
        int b = x_pop_list(S_FUNGUS_MORE);
        if (b < 0) return;
        clear = b != 0;
    }
    if (clear) {
        int32_t *k = (int32_t *)(c + CONSOLE_COUNTER);
        for (int i = 0; i < *word(MAP_SQUARE_COUNT); i++) {
            int32_t *sq = map_words(i);
            sq[2] &= ~0x20;
            for (*k = 1; *k < 8; (*k)++) sq[3 + *k] = sq[2];
        }
    }
    if (a > 0) {
        int32_t keep = *word(MAP_FUNGUS_PASS);
        *word(MAP_FUNGUS_PASS) = a - 1;
        CDECL_FN(void, 0x5c3440, void)();
        *word(MAP_FUNGUS_PASS) = keep;
    }
    map_redraw_all();
}

// editor_rocks (0xa37, 0x4e14a0): unless the answer is the first line, the rocks laid again (0x5c32a0) and the maps drawn.
static void UI_THIS editor_rocks(void *console) {
    (void)console;
    undo_save();
    if (!x_pop_list(S_ROCKS)) return;
    CDECL_FN(void, 0x5c32a0, void)();
    map_redraw_all();
}

// A natural feature's squares: a landmark that names this feature (by its name) at (x, y) deleted (0x5926f0).
static void landmark_unplace(int x, int y, int feature) {
    int r = CDECL_FN(int, 0x592550, int, int, int)(x, y, 1);
    if (r < 0) return;
    uint8_t *lm = (uint8_t *)game_at(LANDMARKS) + 0x28 * r;
    char *name = game_strings_get(game_strings, *(char **)game_at(NATURAL + 8 * (uint32_t)feature));
    if (CDECL_FN(int, 0x645660, const char *, const char *)((char *)lm + 8, name)) return;
    CDECL_FN(void, 0x5926f0, int, int)(*(int32_t *)lm, *(int32_t *)(lm + 4));
}

// The square (x + dx, y + dy) of the ring table's i-th place, wrapped round on a round map; 0 when off the map.
static int ring_square(int i, int x, int y, int *sx, int *sy) {
    int w = *word(MAP_W);
    int nx = word(OFFSET_X)[i] + x;
    if (!(*word(MAP_FLAGS) & 1)) {
        if (nx < 0) nx += w;
        else if (nx >= w) nx -= w;
    }
    int ny = word(OFFSET_Y)[i] + y;
    if (ny < 0 || ny >= *word(MAP_H) || nx < 0 || nx >= w) return 0;
    *sx = nx;
    *sy = ny;
    return 1;
}

// Each feature's radius for its removal (a ring table index; feature 7, the freshwater sea, is removed by its body).
static const uint8_t FEATURE_RADIUS[16] = {3, 1, 5, 2, 4, 2, 2, 0, 2, 2, 2, 2, 1, 1, 2, 1};
// The game's placers, by feature (feature 1's takes a third argument, 0).
static const uint32_t FEATURE_PLACE[16] = {0x5c5c70, 0x5c6db0, 0x5c5ef0, 0x5c69e0, 0x5c6200, 0x5c64a0, 0x5c6740, 0x5c6c40,
                                          0x5c7f40, 0x5c7cb0, 0x5c83b0, 0x5c8150, 0x5c7020, 0x5c7540, 0x5c7750, 0x5c7a80};

// editor_natural (0x4e14d0, 0xa17 place and 0xa18 remove): a natural feature picked from the sixteen. Placing calls its
// placer at the cursor's square. Removing feature 7 takes the freshwater mark (0x80) from every square of the cursor
// square's body of water (when that square has the mark and lies below the shore), and its landmark; any other feature is
// looked for in the feature's radius around the cursor (a square with the feature's mark bit and no 0xff000000 marks), and
// from the first such square every square in the same radius with the mark loses it (0x591db0, 0x591e00; the items the
// feature brought too: 0x20 for 4, 0x102020 for 5, 0x1100000 for 12) and its landmark. When something was placed or taken,
// the world's look and the maps are drawn again.
static void UI_THIS editor_natural(void *console, int place) {
    (void)console;
    uint8_t p[STACK_POPUP] __attribute__((aligned(16)));
    pop_open(p);
    undo_save();
    pop_start(p, place ? S_NAT_PLACE : S_NAT_UNPLACE, 0x40);
    for (int i = 0; i < 16; i++) pop_item(p, game_strings_get(game_strings, *(char **)game_at(NATURAL + 8 * (uint32_t)i)), i);
    int f = pop_exec(p);
    if (f < 0) {
        pop_close(p);
        return;
    }
    int ri = *word(RING), x = word(RING_X)[ri], y = word(RING_Y)[ri];
    if (place) {
        if (f == 1) CDECL_FN(void, 0x5c6db0, int, int, int)(x, y, 0);
        else if (f < 16) CDECL_FN(void, FEATURE_PLACE[f], int, int)(x, y);
    } else if (f == 7) {
        uint8_t *sq = square(x, y);
        if (!(sq[0xc] & 0x80) || (sq[0] & 0xe0) >= 0x60) {
            pop_close(p);
            return;
        }
        int body = sq[3];
        for (int sy = 0; sy < *word(MAP_H); sy++) {
            for (int sx = sy & 1; sx < *word(MAP_W); sx += 2) {
                if (square(sx, sy)[3] != body) continue;
                mark_set(sx, sy, 0x80, 0);
                landmark_unplace(sx, sy, 7);
            }
        }
    } else {
        int n = word(RING_END)[(f < 16 ? FEATURE_RADIUS[f] : 0) + 1];
        uint32_t bit = 1u << f;
        int cx = 0, cy = 0, found = 0;
        for (int i = 0; i < n && !found; i++) {
            int sx, sy;
            if (!ring_square(i, x, y, &sx, &sy)) continue;
            uint32_t m = marks_of(square(sx, sy));
            if ((m & bit) && !(m & 0xff000000)) {
                cx = sx, cy = sy, found = 1;
            }
        }
        if (!found) {
            pop_close(p);
            return;
        }
        for (int i = 0; i < n; i++) {
            int sx, sy;
            if (!ring_square(i, cx, cy, &sx, &sy)) continue;
            if (!(marks_of(square(sx, sy)) & bit)) continue;
            mark_set(sx, sy, bit, 0);
            CDECL_FN(void, 0x591e00, int, int, int)(sx, sy, 0);
            if (f == 4) bit_set(sx, sy, 0x20, 0);
            else if (f == 5) bit_set(sx, sy, 0x102020, 0);
            else if (f == 12) bit_set(sx, sy, 0x1100000, 0);
            landmark_unplace(sx, sy, f);
        }
    }
    world_look();
    map_redraw_all();
    pop_close(p);
}

// editor_undo (0x4e1f20, 0x618) and editor_redo (0x4e1f30, 0x619): a step back or forward through the editor's undo points.
static void UI_THIS editor_undo(void *console) { (void)console; CDECL_FN(void, 0x5abe40, int)(1); }
static void UI_THIS editor_redo(void *console) { (void)console; CDECL_FN(void, 0x5abe40, int)(-1); }

// editor_locked (0x4e1f40): whether the map is protected from the editor's clicks: in the editor, with scroll lock on or
// the protection flag (0x8000000) set.
static int UI_THIS editor_locked(void *console) {
    (void)console;
    if (!(*byte(VIEW) & 0x40)) return 0;
    if ((*(int16_t(__attribute__((stdcall)) **)(int))game_at(0x66932c))(0x91) & 1) return 1;  // scroll lock, by GetKeyState
    return (*word(VIEW) & 0x8000000) != 0;
}

// editor_protect (0xa54, 0x4e1f70): the protection flag switched and the player told (a NetMsg); when switched on while
// the Console moves a unit, the unit let go (0x511480). The interface drawn again.
static void UI_THIS editor_protect(void *console) {
    if (*word(VIEW) & 0x8000000) {
        *word(VIEW) &= ~0x8000000;
        game_netmsg_pop(game_at(NETMSG), text(S_PROTECT_OFF), 5000, 0, 0);
    } else {
        *word(VIEW) |= 0x8000000;
        game_netmsg_pop(game_at(NETMSG), text(S_PROTECT_ON), 5000, 0, 0);
        if (*word(UNIT_MODE)) THIS_FN(void, 0x511480, void *, int)(console, 1);
    }
    iface_redraw();
}

// ---- Hooks ----------------------------------------------------------------------------------------------------------

#define SEH_START 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00  // push ebp; mov ebp, esp; mov eax, fs:[0]

static const struct hook scened_hooks[] = {
    UI_HOOK(0x4d9970, editor_on, 0xa1, 0x60, 0xf6, 0x93, 0x00),  // mov eax, [0x93f660]
    UI_HOOK(0x4d9ad0, editor_who, SEH_START),
    UI_HOOK(0x4d9de0, diplo_on_button, SEH_START),
    UI_HOOK(0x4da740, diplo_on_pick, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),  // push ebp; mov ebp, esp; push esi; mov esi, ecx
    UI_HOOK(0x4da7e0, diplo_agenda_pair, 0x55, 0x8b, 0xec, 0x56, 0x57),
    UI_HOOK(0x4da870, diplo_treaty_one, 0x55, 0x8b, 0xec, 0x56, 0x57),
    UI_HOOK(0x4da900, diplo_agenda_one, 0x55, 0x8b, 0xec, 0x56, 0x57),
    UI_HOOK(0x4da990, diplo_apply, 0x53, 0x56, 0x8b, 0xf1, 0xbb, 0x08, 0x00, 0x00, 0x00),  // push ebx; push esi; mov esi, ecx; mov ebx, 8
    UI_HOOK(0x4dada0, diplo_refresh, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x86, 0x1c, 0x0a, 0x00, 0x00),
    UI_HOOK(0x4db080, diplo_run, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14),  // push ebp; mov ebp, esp; sub esp, 0x14
    UI_HOOK(0x4db870, editor_diplomacy, SEH_START),
    UI_HOOK(0x4dbb40, editor_reset_faction, 0x55, 0x8b, 0xec, 0x51, 0x53),
    UI_HOOK(0x4dbc40, editor_reset_tech, 0x56, 0x6a, 0x00, 0x8b, 0xf1),  // push esi; push 0; mov esi, ecx
    UI_HOOK(0x4dbd20, editor_personality, 0xa1, 0x84, 0x92, 0x93, 0x00),  // mov eax, [0x939284]
    UI_HOOK(0x4dbfb0, editor_strategy, 0xa1, 0x84, 0x92, 0x93, 0x00),
    UI_HOOK_CALL(0x4dc230, editor_rules, 0x53, 0xe8, 0xea, 0xfc, 0x0c, 0x00),  // push ebx; call 0x5abf20
    UI_HOOK(0x4dc520, editor_scen_rules, SEH_START),
    UI_HOOK(0x4dc860, editor_scen_victory, SEH_START),
    UI_HOOK(0x4dccc0, editor_scen_param, SEH_START),
    UI_HOOK(0x4dd1b0, custom_my_faction, SEH_START),
    UI_HOOK(0x4dd6f0, editor_diff, SEH_START),
    UI_HOOK(0x4dda50, editor_edit_veh, SEH_START),
    UI_HOOK(0x4de960, editor_kill_veh, SEH_START),
    UI_HOOK(0x4ded00, editor_veh, SEH_START),
    UI_HOOK(0x4df4f0, editor_view, SEH_START),
    UI_HOOK(0x4dfad0, editor_tech, SEH_START),
    UI_HOOK(0x41b790, base_editor_fac, SEH_START),
    UI_HOOK(0x41bbc0, base_editor_proj, SEH_START),
    UI_HOOK(0x41c240, base_editor_copy, SEH_START),
    UI_HOOK(0x41c7a0, base_editor_menu, SEH_START),
    UI_HOOK(0x4e0120, editor_energy, 0x55, 0x8b, 0xec, 0x51, 0x56),                             // push ebp; mov ebp, esp; push ecx; push esi
    UI_HOOK_CALL(0x4e0210, editor_year, 0xe8, 0x0b, 0xbd, 0x0c, 0x00),                          // call 0x5abf20
    UI_HOOK(0x4e0290, editor_reload_faction, SEH_START),
    UI_HOOK(0x4e05e0, editor_eliminate, SEH_START),
    UI_HOOK_CALL(0x4e09b0, editor_landmark, 0xe8, 0x6b, 0xb5, 0x0c, 0x00),                      // call 0x5abf20
    // Not hooked (see the header): the map's file dialogs, and the commands that build a new world.
    // UI_HOOK_CALL(0x4e09e0, editor_map_save, 0xe8, 0xab, 0xb1, 0x0c, 0x00),                      // call 0x5abb90
    UI_HOOK_CALL(0x4e0a00, editor_map_load, 0xe8, 0xfb, 0xab, 0x0c, 0x00),                      // call 0x5ab600
    UI_HOOK(0x4e0a50, editor_paint_mode, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08),             // push ebp; mov ebp, esp; push esi; mov esi, [ebp+8]
    UI_HOOK(0x4e0ad0, editor_paint_minor, 0x56, 0x6a, 0x00, 0x6a, 0x40),                        // push esi; push 0; push 0x40
    UI_HOOK(0x4e0b00, editor_terrain, SEH_START),
    UI_HOOK(0x4e0ea0, editor_brush, 0xa1, 0xe4, 0x5a, 0x94, 0x00),                              // mov eax, [0x945ae4]
    UI_HOOK_CALL(0x4e0f30, editor_map_flat, 0xe8, 0xeb, 0xaf, 0x0c, 0x00),                      // call 0x5abf20
    UI_HOOK_CALL(0x4e0f80, editor_climate, 0xe8, 0x9b, 0xaf, 0x0c, 0x00),
    UI_HOOK_CALL(0x4e0fa0, editor_generate, 0xe8, 0x7b, 0xaf, 0x0c, 0x00),
    // UI_HOOK_CALL(0x4e0fd0, editor_build_world, 0x56, 0x57, 0xe8, 0x49, 0xaf, 0x0c, 0x00),          // push esi; push edi; call 0x5abf20
    // UI_HOOK_CALL(0x4e10c0, editor_build_world_hidden, 0x56, 0xe8, 0x5a, 0xae, 0x0c, 0x00),            // push esi; call 0x5abf20
    UI_HOOK_CALL(0x4e1190, editor_seed_all, 0x56, 0xe8, 0x8a, 0xad, 0x0c, 0x00),
    UI_HOOK_CALL(0x4e1200, editor_seed, 0x56, 0xe8, 0x1a, 0xad, 0x0c, 0x00),
    // UI_HOOK_CALL(0x4e1290, editor_world, 0xe8, 0x8b, 0xac, 0x0c, 0x00),
    UI_HOOK_CALL(0x4e1300, editor_clear_owners, 0x56, 0xe8, 0x1a, 0xac, 0x0c, 0x00),
    UI_HOOK_CALL(0x4e1380, editor_strip, 0x56, 0xe8, 0x9a, 0xab, 0x0c, 0x00),
    UI_HOOK_CALL(0x4e13e0, editor_fungus, 0x56, 0x57, 0x8b, 0xf1, 0xe8, 0x37, 0xab, 0x0c, 0x00),  // push esi; push edi; mov esi, ecx; call
    UI_HOOK_CALL(0x4e14a0, editor_rocks, 0xe8, 0x7b, 0xaa, 0x0c, 0x00),
    UI_HOOK(0x4e14d0, editor_natural, SEH_START),
    UI_HOOK_CALL(0x4e1f20, editor_undo, 0x6a, 0x01, 0xe8, 0x19, 0x9f, 0x0c, 0x00),              // push 1; call 0x5abe40
    UI_HOOK_CALL(0x4e1f30, editor_redo, 0x6a, 0xff, 0xe8, 0x09, 0x9f, 0x0c, 0x00),              // push -1; call 0x5abe40
    UI_HOOK(0x4e1f40, editor_locked, 0xf6, 0x05, 0xc0, 0x64, 0x9a, 0x00, 0x40),                 // test byte [0x9a64c0], 0x40
    UI_HOOK(0x4e1f70, editor_protect, 0x56, 0x8b, 0xf1, 0x8b, 0x0d, 0xc0, 0x64, 0x9a, 0x00),     // push esi; mov esi, ecx; mov ecx, [0x9a64c0]
    UI_HOOK(0x46b510, mapwin_editor, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x34),  // push ebp; mov ebp, esp; sub esp, 0x34
};

struct hook_module scened_module = {"scened", scened_hooks, UI_HOOK_COUNT(scened_hooks), NULL, NULL, -1};

// Kept for reading: the unhooked functions (see the header).
void *scened_unhooked_map[] = {(void *)editor_map_save, (void *)editor_build_world,
                               (void *)editor_build_world_hidden, (void *)editor_world};
