// The popup core: the BasePop functions that build a popup from the script and run it, and the combined widget's dispatch.
//
// A BasePop (dialog.c lays it out and has its constructor, close, layout, drawing, key handlers and setters) is filled
// in one of two ways: BasePop_start reads a label of a script file (SCRIPT.txt and its kin) line by line, taking the
// '#' lines as directives (the size and place, the widget kind, the buttons, the sounds, the picture, the caption) and
// the others as the text's lines or the widget's items; or the game's code calls init, string, button and set_width
// itself. exec_3 then runs it: it makes the window, places it, attaches the widget (the combined widget at 0x21d0), makes
// the OK, extra and Cancel buttons, plays the opening sound, shows it and, unless told not to, runs its modal loop through
// the window's slot 0xe4, plays the closing sound and hides it; on_button_clicked (slot) is how a button ends the loop.
// pop_ask_number_4 is the run of the script's number question (the two popups init_class makes for the questions); pops_18
// and pop_ask_6 are the runs behind every popup, popups and popup_ask entry point (dialog.c) and the script popups' X_pops
// and X_pop_ask (popups.c), on the same two popups.
//
// The combined widget (0x21d0 of a BasePop, 0x188 + 0xa18 + its Dialog's size: a ListBox, a RadioButton at +0x44, a CheckBox
// at +0x58, a SpriteBox at +0x70 and an EditGroup at +0xf8, with a GraphicWin at +0x188 and a Dialog at +0xba0 as virtual
// bases) keeps the kind of part it shows at +0x180 (1 the check boxes, 2 the list, 4 the edit boxes, 8 the sprite box, 16
// the radio buttons). attach (0x612970) stores the kind and attaches that part; the window's virtual functions (reached
// from the BasePop's vtables through the adjustor thunks at 0x407150 on, with `this` the GraphicWin base) hand each event
// to the part the kind says, at the offset the part's own method expects; the item function (0x612a70) adds a line to the
// list or to the Dialog; the layout (0x6132a0) is the part's layout, the count (0x613740) the part's items, and the set-up
// init gives it (0x6134a0) closes every part and makes their Dialog again. The parts' own methods are the toolkit's
// (button.c, edit.c, the list box) and are called at their game addresses.
//
// Rebuilt as one module (`basepop`, CHIRON_SKIP=basepop gives it back); no shadow checks: the popups are run outside any
// check (quiet.c holds base_pop_init, base_pop_string, base_pop_set_width, base_pop_exec_3 and dialogs_item while state is
// protected, and its hooks stay chained in front of these: hooks_apply puts a shadow-only hook on a function another
// module replaced in front of that module's entry). dialog.c's stand-ins for pops_18, pop_ask_6 and the widget's layout
// (which log the calls while dialog.c checks the entry points and the popup's layout) are likewise chained in front: they
// are in their own module, dialog_logs, listed after this one in hooks.c. Every function the originals call is called at its game address, so
// that the quiet holds and the engine modules' shadow checks (parse_string, the strings list, pop_close ...) stay in
// front of them as they were for the original's calls.
//
// Checked by tests/scenes/basepop.scene and basepop_sprite.scene and the regression scenes (popups, popups_front,
// popup, xpop, basewin_rest, pickwin, filebox, councwin_call, first_turn); the plant that proved each hooked function is
// noted in the hook table.
//
// The class's set-up and close (init_class 0x604590, run once at start, and close_class 0x604680, run as the game exits),
// set_language (0x627100), the uncalled setter of pops_18's place (0x627110) and the popups' default heap factory (0x604e40)
// are hooked and checked by the host steps of class_life.scene and widget_life.scene (src/engine/lifestate.c), which close
// the class and set it up again and hash the texts, fonts and popups in between.
//
// write_check (0x601bb0), EditGroup_set_default (0x6120d0), the widget's set-up with an arena (0x6136b0), pops_close
// (0x6272f0) and the thunks 0x612700..0x612820 are hooked in smallfn.c (its sweep checks them against recorder mocks);
// the bodies below are what this file calls. Written but not hooked, since no planted wrong value changed a snap or a
// state region of any of those scenes:
// write_check (0x601bb0: the check boxes' word it sets is set again when exec_3 attaches the boxes), EditGroup_set_default (0x6120d0: the default it keeps is not what the box shows), the sprite
// box's right-button and double-click slots 0x5c, 0x58, 0x60, 0x74 and its left-button-up slot 0x54 (they do nothing a
// snap sees), the list's slots 0xc4 and 0x3c (the wheel: the script's wheel step reaches the game with a different notch
// count in each run, so no scene can use it), the focus slots 0xcc and 0x100, the scroll bar's slot 0x1c and the attach
// from the Dialog base (0x612fe0, which no scene reaches), and the widget's set-up with an arena (0x6136b0: only a
// BasePop_init given a size reaches it, and the game's only such calls are the network game's, 0x62c910 and the Jackal
// lobby). pops_close (0x6272f0, called only by the network game's file sender) is reached by no scene. Left to the original: the
// deleting destructor and the thunks around the combined widget's constructor (0x612700 to 0x612820).
//
// Differences from the original that can't be seen: the exception frames (exec_3's for the buttons it allocates) are not
// reproduced. Quirks kept: a caption, button or sprite directive is taken even when nothing follows it (the original tests
// the address of the text, never null); exec_3 makes a button for every name in the list, though the BasePop has room for
// eight; the default Cancel text is made from the game's "OK" string when no default was set (the original's lengths are
// from "Cancel", its text from the string after it); a dispatch to a part its kind has no handler for answers the kind
// less one (what the original leaves in the register). Where the original reads a string through a null node (a button
// list with a current node but no head), this reads none. Differences from OpenSMACX/Thinker: neither has these bodies;
// the names are OpenSMACX's (BasePop_start, exec_3, on_button_clicked, init_class, set_language) or our own.
#include "basepop.h"

#include <stdint.h>
#include <string.h>

#include "../engine/game.h"
#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret (*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

#define W(o) (*(int32_t *)(p + (o)))
#define U(o) (*(uint32_t *)(p + (o)))
#define PTR(o) (*(uint8_t **)(p + (o)))
#define GW(addr) (*(int32_t *)game_at(addr))
#define GP(addr) (*(char **)game_at(addr))

// ---- The BasePop's fields --------------------------------------------------------------------------------------------

enum {
    BP_BUFFER = 0x444,       // the window's Buffer
    BP_EXT = 0xa14,          // the window the popup is drawn in, when not its own
    BP_EXT_X = 0xa18,        // its place (0x2000: none) and size
    BP_EXT_Y = 0xa1c,
    BP_EXT_W = 0xa20,
    BP_EXT_H = 0xa24,
    BP_ARENA = 0xa28,        // the text's arena
    BP_OWNER = 0xa3c,        // the window that runs the popup (itself, or the window it is part of)
    BP_ANSWER = 0xa40,       // the choice made
    BP_ACTIVE = 0xa44,       // the item selected first
    BP_CAPTION = 0xa48,      // the caption, or NULL
    BP_BTN_OK = 0xa5c,       // the OK button (a FlatButton, 0xb4c bytes)
    BP_BTN_CANCEL = 0x15a8,  // the Cancel button
    BP_EXTRAS = 0x20f4,      // how many extra buttons are named
    BP_EXTRA_BTN = 0x20f8,   // the extra buttons (made on the heap)
    BP_SPRITE = 0x2118,      // the picture a directive loads
    BP_PICTURE = 0x2144,     // the picture shown, or NULL
    BP_NAMES = 0x2150,       // the extra buttons' names (a list; +0x1c, +0x20, +0x24 are what the next add takes)
    BP_LINES = 0x2180,       // the text's lines (the same)
    BP_WIDTH_ASKED = 0x21cc, // the widget's x (-1: the default)
    BP_WIDGET = 0x21d0,      // the combined widget
    BP_CHECKBOX = 0x2228,    // its CheckBox
    BP_SPRITE_COUNT = 0x2274,  // the sprite box's count
    BP_EDITGROUP = 0x22c8,   // its EditGroup
    BP_KIND = 0x2350,        // the widget's kind (-1: none)
    BP_LIST_FLAGS = 0x2244,  // the list's flags (0x800 copied from the popup's)
    BP_SOUND_OPEN = 0x2e64,  // the sounds (two of 0x118 bytes: the name, then numbers from 0x104)
    BP_SOUND_CLOSE = 0x2f7c,
    BP_SOUND_FN = 0x3094,    // the function that plays them
    BP_SPOTS = 0x3098,
    BP_STYLE = 0x30a4,       // the window style asked for
    BP_FLAGS = 0x30a8,
    BP_EXTRA = 0x30ac,       // the "extra" directive's number
    BP_ROWS = 0x30b0,        // the rows of buttons
    BP_SCREEN_X = 0x30b4,    // where the window goes
    BP_SCREEN_Y = 0x30b8,
    BP_W = 0x30bc,
    BP_H = 0x30c0,
    BP_BTN_W = 0x30cc,
    BP_BTN_H = 0x30d0,
    BP_TEXT_H = 0x30d4,
    BP_MARGIN = 0x30e0,
    BP_GAP = 0x30e4,
    BP_BOTTOM = 0x30ec,
    BP_LEFT = 0x30f4,
    BP_X = 0x30f8,           // the place asked for (0x1000: centred; below 0: from the far side)
    BP_Y = 0x30fc,
    BP_RESULT = 0x3100,      // the button that ended the popup
    BP_OK_TEXT = 0x3224,
    BP_CANCEL_TEXT = 0x3228,
    BP_CONSOLE = 0x322c,     // the parent window when there is no external one
};
enum {
    BPF_CHECKBOX = 0x1, BPF_LISTBOX = 0x2, BPF_EDITBOX = 0x4, BPF_CANCEL = 0x40, BPF_NO_CLOSE = 0x80, BPF_NO_SHOW = 0x100,
    BPF_NO_SCALE = 0x400, BPF_CENTRE = 0x1000, BPF_CLOSE_AFTER = 0x4000, BPF_NO_RUN = 0x8000, BPF_NO_OK = 0x10000,
    BPF_KEEP_EXT = 0x100000, BPF_NO_SOUND = 0x400000, BPF_LIST_1000 = 0x800000,
};
// The game's words.
enum {
    G_SCREEN_W = 0x9b7b1c, G_SCREEN_H = 0x9b7b20, G_DEF_FILE = 0x9b8aa8, G_DEF_OK = 0x9b8d80, G_DEF_CANCEL = 0x9b8d84,
    G_MODAL_DEPTH = 0x9b8d00, G_MODAL_POP = 0x9b8d7c, G_MODAL_ON = 0x9b8cfc, G_LAST_X = 0x9b8dc4, G_LAST_Y = 0x9b8dc8,
    G_BTN_Y = 0x9b8ce8, G_WIDGET_X = 0x9b8cec, G_WINDOWED = 0x9b3394, G_CANCELLED = 0x696ec0, G_FACTORY = 0x696ecc,
    G_ASK_POP = 0x9bc074, G_ASK_POP2 = 0x9bc078, G_LANGUAGE = 0x9bc054, G_ASK_CHECK = 0x9bc06c, G_ASK_RESULT = 0x9bc070,
    G_ASK_NUMBER = 0x9bb598, G_EDIT_TEXTS = 0x9bb5e8, G_STRBUF = 0x9b86a0, G_FONT_DEF = 0x9bb484,
    G_STRING_FONT = 0x9b8d98, G_BUTTON_FONT = 0x9b8da8,
    S_OK_LEN = 0x696ff4, S_OK = 0x696ff8, S_CANCEL_LEN = 0x696ffc, S_CANCEL = 0x697004, S_CLASS_CANCEL = 0x697008,
    S_CLASS_OK = 0x697010,
};
// The directive words (the game's strings, compared with strnicmp after the '#').
enum {
    D_XS = 0x696f64, D_YS = 0x696f68, D_X = 0x696f6c, D_Y = 0x696f70, D_COL = 0x696f74, D_CAPTION = 0x696f7c,
    D_CHECKBOX = 0x696f84, D_EDITBOX = 0x696f90, D_LISTBOX = 0x696f98, D_ACTIVE = 0x696fa0, D_TEXT = 0x696fa8,
    D_ITEMLIST = 0x696fb0, D_BUTTON = 0x696fbc, D_EXTRA = 0x696fc4, D_WAVE = 0x696fcc, D_VOL = 0x696fd4,
    D_PITCH = 0x696fd8, D_FADE = 0x696fe0, D_PAN = 0x696fe8, D_SPRITE = 0x696fec,
};
// The BasePop's virtual functions this calls.
enum {
    VT_REDRAW = 0x4, VT_HIDE = 0x8, VT_POSITION = 0x30, VT_END = 0xe8, VT_RUN = 0xe4, VT_PREPARE = 0x168,
    VT_BEFORE_WINDOW = 0x16c, VT_AFTER_WINDOW = 0x170, VT_ADJUST = 0x178, VT_ROUTE = 0x17c,
    VT_BTN_APPLY_FONT = 0xf8,
};

// ---- The game's functions --------------------------------------------------------------------------------------------

static size_t crt_strlen(const char *s) { return CDECL_FN(size_t, 0x6453e0, const char *)(s); }
static char *crt_strcat(char *d, const char *s) { return CDECL_FN(char *, 0x645470, char *, const char *)(d, s); }
static int crt_atoi(const char *s) { return CDECL_FN(int, 0x645da7, const char *)(s); }
static int crt_atol(const char *s) { return CDECL_FN(int, 0x645d1c, const char *)(s); }
static int crt_isdigit(int c) { return CDECL_FN(int, 0x6469a2, int)(c); }
static int crt_abs(int v) { return CDECL_FN(int, 0x644f3a, int)(v); }
static int crt_strnicmp(const char *a, uint32_t b, int n) { return CDECL_FN(int, 0x64fdf0, const char *, const char *, int)(a, (const char *)game_at(b), n); }
static void crt_itoa(int v, char *buf, int radix) { CDECL_FN(char *, 0x64fc88, int, char *, int)(v, buf, radix); }
static void *mem_get(size_t n) { return CDECL_FN(void *, 0x5d4510, size_t)(n); }
static void mem_free(void *m) { CDECL_FN(void, 0x644ef2, void *)(m); }
static void purge_spaces_(char *s) { CDECL_FN(void, 0x6007b0, char *)(s); }
static void purge_leading_(char *s) { CDECL_FN(int, 0x600760, char *)(s); }
static void parse_string_(char *src, char *dst) { CDECL_FN(int, 0x625880, char *, char *)(src, dst); }
static int text_open(char *file, char *label) { return CDECL_FN(int, 0x5fd550, char *, char *)(file, label); }
static char *text_get(void) { return CDECL_FN(char *, 0x5fd570, void)(); }
static void text_close(void) { CDECL_FN(void, 0x5fd530, void)(); }
static int pcx_dimensions(char *name, int *w, int *h) { return CDECL_FN(int, 0x5e2480, char *, int *, int *)(name, w, h); }
static void do_all_draws(void) { CDECL_FN(void, 0x5fcbb0, void)(); }
static void parse_says(int slot, char *text, int g, int pl) { CDECL_FN(int, 0x625ec0, int, char *, int, int)(slot, text, g, pl); }
static void *op_new(size_t n) { return CDECL_FN(void *, 0x64558a, size_t)(n); }

static int pop_init_(uint8_t *p, int flags, int size) { return THIS_FN(int, 0x6015b0, void *, int, int)(p, flags, size); }
static void pop_close_(void *p) { THIS_FN(void, 0x600f00, void *)(p); }
static int pop_start_(void *p, char *file, char *label, int active, char *edit, int flags, void *owner) {
    return THIS_FN(int, 0x601bf0, void *, char *, char *, int, char *, int, void *)(p, file, label, active, edit, flags, owner);
}
static int pop_exec_(void *p, int a, int b) { return THIS_FN(int, 0x602600, void *, int, int)(p, a, b); }
static void pop_write_check_(void *p, int v) { THIS_FN(void, 0x601bb0, void *, int)(p, v); }
static int win_is_visible_(void *w) { return THIS_FN(int, 0x5f7e90, void *)(w); }
static int strlist_add_(uint8_t *list, int id) { return THIS_FN(int, 0x401100, void *, int)(list, id); }
static void strlist_remove_all_(uint8_t *list) { THIS_FN(void, 0x402970, void *)(list); }
static int arena_alloc(uint8_t *arena, int size) { return THIS_FN(int, 0x5d4620, void *, int)(arena, size); }
static void widget_init_arena(uint8_t *w, uint8_t *arena) { THIS_FN(void, 0x6136b0, void *, void *)(w, arena); }
static void widget_init(uint8_t *w, int a) { THIS_FN(void, 0x6134a0, void *, int)(w, a); }
static int widget_count(uint8_t *w) { return THIS_FN(int, 0x613740, void *)(w); }
static void spot_init_(uint8_t *s, int n) { THIS_FN(int, 0x5fa8a0, void *, int)(s, n); }
static void editgroup_set_default_(uint8_t *g, char *text, int i) { THIS_FN(int, 0x6120d0, void *, char *, int)(g, text, i); }
static void editgroup_add(uint8_t *g, char *text, char *def, int active) { THIS_FN(int, 0x611f80, void *, char *, char *, int)(g, text, def, active); }
static char *group_get_text_(uint8_t *g, int i) { return THIS_FN(char *, 0x612060, void *, int)(g, i); }
static void dialogs_item_(uint8_t *w, char *text, int id) { THIS_FN(int, 0x612a70, void *, char *, int)(w, text, id); }
static int sprite_init_(uint8_t *s, char *name, int w, int h) { return THIS_FN(int, 0x5e3890, void *, char *, int, int)(s, name, w, h); }
static int dialogs_attach_(uint8_t *w, int kind, void *parent, int x, int y, int flags) {
    return THIS_FN(int, 0x612970, void *, int, void *, int, int, int)(w, kind, parent, x, y, flags);
}
static int dialog_selected(uint8_t *dlg) { return THIS_FN(int, 0x609a50, void *)(dlg); }
static void pop_unk3_(uint8_t *dlg, int on) { THIS_FN(void, 0x605180, void *, int)(dlg, on); }
static void pop_unk4_(uint8_t *dlg, int on) { THIS_FN(void, 0x6051a0, void *, int)(dlg, on); }
static void checkbox_set_flag(uint8_t *cb, int v) { THIS_FN(void, 0x60ece0, void *, int)(cb, v); }
static int graphic_win_init_(uint8_t *w, int x, int y, int cw, int ch, char *title, uint32_t style, void *parent, void *owner,
                             int32_t *caption) {
    return THIS_FN(int, 0x5d4ef0, void *, int, int, int, int, char *, uint32_t, void *, void *, int32_t *)(w, x, y, cw, ch, title, style,
                                                                                                    parent, owner, caption);
}
static void win_set_caption_(uint8_t *w, char *t) { THIS_FN(void, 0x5edf50, void *, char *)(w, t); }
static void buffer_color(uint32_t fn, uint8_t *b, int a, int c, int d, int e) { THIS_FN(void, fn, void *, int, int, int, int)(b, a, c, d, e); }
static void buffer_font(uint8_t *b, int a, int c, int d, int e) { THIS_FN(int, 0x5dac70, void *, int, int, int, int)(b, a, c, d, e); }
static void flat_button_ctor_(uint8_t *b) { THIS_FN(void *, 0x607cf0, void *)(b); }
static void button_init(uint8_t *b, char *text, int id, int x, int y, int w, int h, void *parent, int last) {
    THIS_FN(int, 0x607210, void *, char *, int, int, int, int, int, void *, int)(b, text, id, x, y, w, h, parent, last);
}

// The offset of the combined widget's virtual base i (1 its GraphicWin, 2 its Dialog).
static uint8_t *widget_vbase(uint8_t *p, int i) { return p + BP_WIDGET + ((int32_t *)PTR(BP_WIDGET))[i]; }
#define WDLG(o) (*(int32_t *)(widget_vbase(p, 2) + (o)))

static void vcall0(void *obj, int slot) { UI_VCALL(void(UI_THIS *)(void *), obj, slot); }
static int vcall0r(void *obj, int slot) { return UI_VCALL(int(UI_THIS *)(void *), obj, slot); }
static void vcall1(void *obj, int slot, int a) { UI_VCALL(void(UI_THIS *)(void *, int), obj, slot, a); }

int basepop_scaled(int v, int has_ext, uint32_t flags, int screen_w) {
    return !has_ext && !(flags & BPF_NO_SCALE) && screen_w >= 0x400 ? v * 3 / 2 : v;
}
static int pop_scaled(uint8_t *p, int v) { return basepop_scaled(v, W(BP_EXT) != 0, U(BP_FLAGS), GW(G_SCREEN_W)); }

// The widget kind the flags ask for: check boxes, list, edit boxes, or radio buttons.
static void pop_kind_from_flags(uint8_t *p, uint32_t flags) {
    W(BP_KIND) = flags & BPF_CHECKBOX ? 1 : flags & BPF_LISTBOX ? 2 : flags & BPF_EDITBOX ? 4 : 0x10;
}

char *basepop_line_kind(char *s, int *kind) {
    *kind = 0;
    if (*s != '^') return s;
    if (!s[1]) return *kind = 3, s + 1;
    if (s[1] != '^') return *kind = 1, s + 1;
    *kind = 2;
    return s[2] == '^' ? s + 3 : s + 2;
}

// What the next add of a list takes.
static int list_add(uint8_t *list, char *text, int kind, int x) {
    *(char **)(list + 0x1c) = text, *(int32_t *)(list + 0x20) = kind, *(int32_t *)(list + 0x24) = x;
    return strlist_add_(list, 0);
}

// A copy of a string on the game's heap, in the place given (the old one given back first).
static int strdup_into(char **slot, const char *s) {
    if (*slot) mem_free(*slot), *slot = NULL;
    char *m = mem_get(crt_strlen(s) + 1);
    *slot = m;
    if (!m) return 0;
    *m = 0;
    crt_strcat(m, s);
    return 1;
}

// ---- BasePop: filled by the game's code ------------------------------------------------------------------------------

// init (0x6015b0): closes the popup and starts it again with the flags, the widget kind they ask for, an arena of `size`
// bytes for the text (when given and not 0x40000) and the external window's size and place. Answers 4 if the arena could
// not be made.
static int UI_THIS bp_init(uint8_t *p, int flags, int size) {
    pop_close_(p);
    if (!(flags & BPF_KEEP_EXT)) W(BP_EXT) = 0;
    pop_kind_from_flags(p, (uint32_t)flags);
    uint8_t *arena = NULL;
    if (size) {
        if (arena_alloc(p + BP_ARENA, size)) return 4;
        if (!(flags & 0x40000)) arena = p + BP_ARENA;
    }
    strlist_remove_all_(p + BP_LINES);
    W(BP_LINES + 0x14) = 0, PTR(BP_LINES + 0x18) = arena;
    strlist_remove_all_(p + BP_NAMES);
    W(BP_NAMES + 0x14) = 0, PTR(BP_NAMES + 0x18) = arena;
    if (arena)
        widget_init_arena(p + BP_WIDGET, arena);
    else
        widget_init(p + BP_WIDGET, 0);
    W(BP_FLAGS) = flags;
    if (!W(BP_EXT)) {
        WDLG(0x20) &= ~3;
        W(BP_X) = W(BP_Y) = 0x1000;
    } else {
        WDLG(0x2c) = W(BP_EXT_W);
        WDLG(0x30) = pop_scaled(p, W(BP_EXT_H));
        if (W(BP_EXT_X) != 0x2000) W(BP_X) = W(BP_EXT_X);
        if (W(BP_EXT_Y) != 0x2000) W(BP_Y) = W(BP_EXT_Y);
        WDLG(0x20) |= 3;
    }
    if (flags & BPF_CENTRE) W(BP_X) = W(BP_Y) = 0x1000;
    spot_init_(p + BP_SPOTS, 10);
    return 0;
}

// string (0x601980): a line of the text, with its '^' marks read. Answers 3 for no text, 1 if the list refused it.
static int UI_THIS bp_string(uint8_t *p, char *text) {
    if (!text) return 3;
    int kind;
    text = basepop_line_kind(text, &kind);
    return list_add(p + BP_LINES, text, kind, 0) != 0;
}

// button (0x6019f0): the name of an extra button. Answers 3 for no name, 1 if the list refused it.
static int UI_THIS bp_button(uint8_t *p, char *text) {
    if (!text) return 3;
    if (list_add(p + BP_NAMES, text, 0, 0)) return 1;
    W(BP_EXTRAS)++;
    return 0;
}

// set_width (0x601b20): the widget's width.
static void UI_THIS bp_set_width(uint8_t *p, int w) { WDLG(0x2c) = pop_scaled(p, w); }

// write_check (0x601bb0): sets the check boxes' state.
static __attribute__((unused)) void UI_THIS bp_write_check(uint8_t *p, int v) { checkbox_set_flag(p + BP_CHECKBOX, v); }

// ---- BasePop_start (0x601bf0): built from a label of a script file ----------------------------------------------------

// A directive's argument: what follows the word, with the spaces taken out and the leading ones dropped.
static char *dir_arg(char *s) {
    purge_spaces_(s);
    purge_leading_(s);
    return s;
}

// The sound directives take a '2' after the word for the closing sound.
static char *dir_sound(char *s, int *which) {
    *which = *s == '2';
    return dir_arg(*which ? s + 1 : s);
}

// One '#' line. Answers 1 to go on, 0 when the line is the next label (the popup ends there).
static int start_directive(uint8_t *p, char *buf, int *text_mode) {
    char *w = buf + 1;
    if (!crt_strnicmp(w, D_XS, 2)) {
        char *a = dir_arg(buf + 3);
        if (!W(BP_EXT)) WDLG(0x2c) = pop_scaled(p, crt_atoi(a));
    } else if (!crt_strnicmp(w, D_YS, 2)) {
        char *a = dir_arg(buf + 3);
        if (!W(BP_EXT)) WDLG(0x30) = pop_scaled(p, crt_atoi(a));
    } else if (!crt_strnicmp(w, D_X, 2)) {
        int v = crt_atoi(dir_arg(buf + 2));
        if (v != 0x2000) W(BP_X) = v;
    } else if (!crt_strnicmp(w, D_Y, 2)) {
        int v = crt_atoi(dir_arg(buf + 2));
        if (v != 0x2000) W(BP_Y) = v;
    } else if (!crt_strnicmp(w, D_COL, 4)) {
        WDLG(0x4c) = crt_atoi(dir_arg(buf + 4));
    } else if (!crt_strnicmp(w, D_CAPTION, 7)) {
        strdup_into((char **)(p + BP_CAPTION), dir_arg(buf + 8));
    } else if (!crt_strnicmp(w, D_CHECKBOX, 8)) {
        U(BP_FLAGS) |= BPF_CHECKBOX, W(BP_KIND) = 1;
        char *a = dir_arg(buf + 9);
        if (crt_atoi(a)) WDLG(0x50) = crt_atoi(a);
    } else if (!crt_strnicmp(w, D_EDITBOX, 7)) {
        W(BP_KIND) = 4, U(BP_FLAGS) |= BPF_EDITBOX;
    } else if (!crt_strnicmp(w, D_LISTBOX, 7)) {
        U(BP_FLAGS) |= BPF_LISTBOX, W(BP_KIND) = 2;
        char *a = dir_arg(buf + 8);
        if (crt_atoi(a)) WDLG(0x50) = crt_atoi(a);
    } else if (!crt_strnicmp(w, D_ACTIVE, 6)) {
        W(BP_ACTIVE) = crt_atoi(dir_arg(buf + 7));
    } else if (!crt_strnicmp(w, D_TEXT, 4)) {
        *text_mode = 1;
    } else if (!crt_strnicmp(w, D_ITEMLIST, 5)) {
        *text_mode = 0;
    } else if (!crt_strnicmp(w, D_BUTTON, 6)) {
        char *a = dir_arg(buf + 7);
        if (!list_add(p + BP_NAMES, a, 0, 0)) W(BP_EXTRAS)++;
    } else if (!crt_strnicmp(w, D_EXTRA, 5)) {
        W(BP_EXTRA) = crt_atoi(dir_arg(buf + 6));
    } else if (!crt_strnicmp(w, D_WAVE, 4)) {
        int which;
        char *a = dir_sound(buf + 5, &which);
        uint8_t *snd = p + BP_SOUND_OPEN + 0x118 * which;
        if (crt_isdigit(*a)) *(int32_t *)(snd + 0x104) = crt_atoi(a);
        *snd = 0;
        crt_strcat((char *)snd, a);
    } else if (!crt_strnicmp(w, D_VOL, 3)) {
        int which;
        char *a = dir_sound(buf + 4, &which);
        *(int32_t *)(p + BP_SOUND_OPEN + 0x118 * which + 0x108) = crt_atol(a);
    } else if (!crt_strnicmp(w, D_PITCH, 5)) {
        int which;
        char *a = dir_sound(buf + 6, &which);
        *(int32_t *)(p + BP_SOUND_OPEN + 0x118 * which + 0x110) = crt_atoi(a);
    } else if (!crt_strnicmp(w, D_FADE, 4)) {
        int which;
        char *a = dir_sound(buf + 5, &which);
        *(int32_t *)(p + BP_SOUND_OPEN + 0x118 * which + 0x10c) = crt_atol(a);
    } else if (!crt_strnicmp(w, D_PAN, 3)) {
        int which;
        char *a = dir_sound(buf + 4, &which);
        *(int32_t *)(p + BP_SOUND_OPEN + 0x118 * which + 0x114) = crt_atoi(a);
    } else if (!crt_strnicmp(w, D_SPRITE, 6)) {
        char *a = dir_arg(buf + 7);
        int sw, sh;
        if (!pcx_dimensions(a, &sw, &sh) && !sprite_init_(p + BP_SPRITE, a, sw, sh)) PTR(BP_PICTURE) = p + BP_SPRITE;
    } else if (buf[1] != '#') {
        text_close();
        return 0;
    }
    return 1;
}

// A line that is not a directive: a line of the text in text mode; otherwise an item of the widget (an edit box with its
// default, up to ten of them, or a line of the list or the Dialog).
static void start_line(uint8_t *p, char *buf, int text_mode, int active, char *edit_default) {
    if (text_mode) {
        int kind;
        char *s = basepop_line_kind(buf, &kind);
        list_add(p + BP_LINES, s, kind, 0);
    } else if (U(BP_FLAGS) & BPF_EDITBOX) {
        uint8_t *w = p + BP_WIDGET;
        if (widget_count(w) >= 10)
            editgroup_add(p + BP_EDITGROUP, buf, NULL, active);
        else if (edit_default && !widget_count(w))
            editgroup_add(p + BP_EDITGROUP, buf, edit_default, active);
        else
            editgroup_add(p + BP_EDITGROUP, buf, (char *)game_at(G_EDIT_TEXTS) + (widget_count(w) << 8), active);
    } else {
        dialogs_item_(p + BP_WIDGET, buf, WDLG(0xcc));
    }
}

static int UI_THIS bp_start(uint8_t *p, char *file, char *label, int active, char *edit_default, uint32_t flags, uint8_t *owner) {
    int text_mode = 1;
    if (!(flags & BPF_NO_CLOSE)) pop_close_(p);
    pop_kind_from_flags(p, flags);
    if (!(flags & BPF_NO_CLOSE)) {
        int r = pop_init_(p, (int)flags, 0);
        if (r) return r;
    }
    if (!(flags & BPF_KEEP_EXT)) W(BP_EXT) = 0;
    if (owner) {
        win_is_visible_(owner);
        PTR(BP_OWNER) = owner;
    }
    W(BP_ACTIVE) = active;
    if (!label) return 3;
    if (edit_default) editgroup_set_default_(p + BP_EDITGROUP, edit_default, 0);
    if (text_open(file ? file : (char *)game_at(G_DEF_FILE), label)) return 1;
    for (;;) {
        char *line = text_get();
        if (!line) return 1;
        if (!*line) {
            text_mode = 0;
            continue;
        }
        char buf[256];
        buf[0] = 0;
        parse_string_(line, buf);
        if (buf[0] == '#') {
            if (!start_directive(p, buf, &text_mode)) return 0;
        } else {
            start_line(p, buf, text_mode, active, edit_default);
        }
    }
}

// ---- exec_3 (0x602600): the run --------------------------------------------------------------------------------------

// The look the buttons take from the popup: the colour table, the font, the text colours and the flag and five words.
static void button_style(uint8_t *p, uint8_t *b) {
    memcpy(b + 0xae0, p + 0x31b8, 0x6c);
    buffer_font(b + BP_BUFFER, W(0x316c), W(0x3170), W(0x3174), 0);
    vcall0(b, VT_BTN_APPLY_FONT);
    THIS_FN(void, 0x607360, void *, int, int, int, int)(b, p[0x3178], W(0x317c), W(0x3188), W(0x3194));
    THIS_FN(void, 0x6073a0, void *, int, int, int, int)(b, p[0x3179], W(0x3180), W(0x318c), W(0x3198));
    THIS_FN(void, 0x6073e0, void *, int, int, int, int)(b, p[0x317a], W(0x3184), W(0x3190), W(0x319c));
    *(int32_t *)(b + 0xa84) = p[0x31a0];
    memcpy(b + 0xa88, p + 0x31a4, 0x14);
}

// The text of a default button: the popup's own, else a copy of the game's default, else of the built-in one.
static char *button_text(uint8_t *p, int slot, uint32_t def, uint32_t len_s, uint32_t text_s) {
    char **t = (char **)(p + slot);
    if (!*t) {
        const char *d = GP(def);
        *t = mem_get(crt_strlen(d ? d : (const char *)game_at(len_s)) + 1);
        **t = 0;
        crt_strcat(*t, d ? d : (const char *)game_at(text_s));
    }
    return *t;
}

int basepop_place(int asked, int d, int room) {
    if (asked == 0x1000) return (d + room) >> 1;
    return asked < 0 ? d + asked + room : asked;
}

// The window's place: on the screen, with its frame, when it runs itself (by its frame's size when it has one, bit 1 of
// the Win's flags, else by its size); inside the window that runs it otherwise.
static void exec_place(uint8_t *p) {
    uint8_t *o = PTR(BP_OWNER);
#define OW(off) (*(int32_t *)(o + (off)))
    if (o == p) {
        int framed = (*(uint32_t *)(o + 0x9c) & 2) != 0;
        W(BP_SCREEN_X) = basepop_place(W(BP_X), framed ? OW(0x14c) - OW(0x154) : -OW(0x4c4), GW(G_SCREEN_W));
        W(BP_SCREEN_Y) = basepop_place(W(BP_Y), framed ? OW(0x150) - OW(0x158) : OW(0x4c8), GW(G_SCREEN_H));
    } else {
        W(BP_SCREEN_X) = basepop_place(W(BP_X), OW(0x4c4) - W(BP_W), 0);
        W(BP_SCREEN_Y) = basepop_place(W(BP_Y), -(W(BP_H) + OW(0x4c8)), 0);
    }
#undef OW
}

// Makes the window (when the popup runs itself): its style from the flags, its text colours and fonts, its caption.
// Answers what the window's set-up answered.
static int exec_window(uint8_t *p) {
    uint32_t flags = U(BP_FLAGS);
    void *ext = PTR(BP_EXT);
    void *parent = ext ? ext : PTR(BP_CONSOLE);
    uint32_t style = U(BP_STYLE);
    if (flags & 0x20) style |= 0x20;
    style |= ext ? 0x400000 : 1;
    if (GW(G_WINDOWED)) style |= 0x10000000;
    if (flags & 0x4100) style |= 0x1000;
    if ((flags & 0x20000) || ext) style |= 0x80000;
    if (PTR(BP_OWNER) != p) return 0;
    vcall0(p, VT_BEFORE_WINDOW);
    int32_t caption[3] = {W(0x114), W(0x118), W(0x11c)};
    int r = graphic_win_init_(p, 0, 0, W(BP_W), W(BP_H), PTR(BP_CAPTION) ? (char *)PTR(BP_CAPTION) : NULL, style | 0x800, parent,
                              NULL, caption);
    if (r) return r;
    uint8_t *b = p + BP_BUFFER;
    buffer_color(0x5dacb0, b, W(0x3120), W(0x3130), W(0x3140), W(0x3150));
    buffer_color(0x5dace0, b, W(0x3124), W(0x3134), W(0x3144), W(0x3154));
    buffer_color(0x5dad10, b, W(0x3128), W(0x3138), W(0x3148), W(0x3158));
    buffer_color(0x5dad40, b, W(0x312c), W(0x313c), W(0x314c), W(0x315c));
    buffer_font(b, W(0x3110), W(0x3114), W(0x3118), W(0x311c));
    if (PTR(BP_CAPTION)) win_set_caption_(p, (char *)PTR(BP_CAPTION));
    vcall0(p, VT_AFTER_WINDOW);
    return 0;
}

void basepop_button_xs(int x0, int step, int extras, int rows, int cancel, int out[3]) {
    out[0] = !cancel ? x0 : x0 < 0 ? x0 - step : x0 + step * extras;
    out[1] = x0 < 0 ? x0 - step * (rows - 1) : x0;
    out[2] = x0 >= 0 ? step * (rows - 1) + x0 : x0;
}

// The OK button, the extra buttons (made on the heap, one for each name) and the Cancel button, in a row.
static void exec_buttons(uint8_t *p, int x0, int y, int last) {
    uint32_t flags = U(BP_FLAGS);
    int xs[3];
    basepop_button_xs(x0, W(BP_GAP) + W(BP_BTN_W), W(BP_EXTRAS), W(BP_ROWS), (flags & BPF_CANCEL) != 0, xs);
    int x = xs[0];
    if (!(flags & BPF_NO_OK)) {
        char *t = button_text(p, BP_OK_TEXT, G_DEF_OK, S_OK_LEN, S_OK);
        button_init(p + BP_BTN_OK, t, -1, x, y, W(BP_BTN_W), W(BP_BTN_H), p, last);
        button_style(p, p + BP_BTN_OK);
        vcall1(p + BP_BTN_OK, VT_REDRAW, 0);
    }
    x = xs[1];
    // The names' list is put on its last node, so that each step takes the next from the first.
    uint8_t *names = p + BP_NAMES;
    int count = *(int32_t *)(names + 0x10);
    if (count - 1 >= -1) {
        *(uint8_t **)(names + 0xc) = *(uint8_t **)(names + 0x8);
        if (crt_abs(-1) <= count) {
            for (int n = crt_abs(-1); n > 0; n--) *(uint8_t **)(names + 0xc) = *(uint8_t **)(*(uint8_t **)(names + 0xc) + 0x10);
            *(int32_t *)(names + 0x14) = count - 1;
        }
    }
    uint8_t **slot = (uint8_t **)(p + BP_EXTRA_BTN);
    for (int i = 0; i < *(int32_t *)(names + 0x10); i++, slot++) {
        uint8_t *b = op_new(0xb4c);
        if (b) flat_button_ctor_(b);
        *slot = b;
        uint8_t *head = *(uint8_t **)(names + 0x8);
        if (head) {
            *(uint8_t **)(names + 0xc) = *(uint8_t **)(*(uint8_t **)(names + 0xc) + 0xc);
            if (++*(int32_t *)(names + 0x14) == *(int32_t *)(names + 0x10)) *(int32_t *)(names + 0x14) = 0;
        }
        uint8_t *cur = *(uint8_t **)(names + 0xc);
        char *t = cur && head ? *(char **)(*(uint8_t **)(cur + 8) + 4) : NULL;
        button_init(*slot, t, i + 1, x, y, W(BP_BTN_W), W(BP_BTN_H), p, last);
        button_style(p, *slot);
        vcall1(*slot, VT_REDRAW, 0);
        x += W(BP_BTN_W) + W(BP_GAP);
    }
    if (flags & BPF_CANCEL) {
        x = xs[2];
        char *t = button_text(p, BP_CANCEL_TEXT, G_DEF_CANCEL, S_CANCEL_LEN, S_CANCEL);
        button_init(p + BP_BTN_CANCEL, t, -2, x, y, W(BP_BTN_W), W(BP_BTN_H), p, last);
        button_style(p, p + BP_BTN_CANCEL);
        vcall1(p + BP_BTN_CANCEL, VT_REDRAW, 0);
    }
}

static int UI_THIS bp_exec(uint8_t *p, int no_run, int arg) {
    if (!vcall0r(p, VT_ROUTE)) return -1;
    int ended = 0;
    if (!WDLG(0xcc)) W(BP_KIND) = -1;
    if (W(BP_SPRITE_COUNT) > 1 && !W(BP_EXT)) W(BP_KIND) = 8;
    if (PTR(BP_EXT) && win_is_visible_(PTR(BP_EXT))) {
        WDLG(0x2c) = pop_scaled(p, W(BP_EXT_W));
        WDLG(0x30) = pop_scaled(p, W(BP_EXT_H));
        if (W(BP_EXT_X) != 0x2000) W(BP_X) = W(BP_EXT_X);
        if (W(BP_EXT_Y) != 0x2000) W(BP_Y) = W(BP_EXT_Y);
        pop_unk3_(widget_vbase(p, 2), 1);
        pop_unk4_(widget_vbase(p, 2), 1);
    } else {
        W(BP_EXT) = 0;
        U(BP_FLAGS) &= ~BPF_KEEP_EXT;
    }
    int r = vcall0r(p, VT_PREPARE);
    if (r) return r;
    if (no_run || (U(BP_FLAGS) & BPF_NO_RUN)) return 0;
    r = exec_window(p);
    if (r) return r;
    exec_place(p);
    vcall0(p, VT_POSITION);
    int wy = GW(G_BTN_Y);
    if (W(BP_TEXT_H)) wy += W(BP_GAP);
    int wx = W(BP_WIDTH_ASKED) < 0 ? GW(G_WIDGET_X) : W(BP_WIDTH_ASKED);
    if (W(BP_KIND) != -1) {
        if (U(BP_FLAGS) & BPF_LIST_1000) WDLG(0x20) |= 0x1000;
        W(BP_LIST_FLAGS) = U(BP_FLAGS) & 0x800;
        dialogs_attach_(p + BP_WIDGET, W(BP_KIND), PTR(BP_OWNER), wx, wy, (int)((U(BP_STYLE) & 0x40) | 0x80000));
        vcall1(widget_vbase(p, 1), VT_REDRAW, 0);
    }
    int bx = -W(BP_LEFT), by = W(BP_H) - W(BP_BOTTOM) - W(BP_MARGIN) - W(BP_BTN_H), last = 0;
    UI_VCALL(void(UI_THIS *)(void *, int *, int *, int *), p, VT_ADJUST, &bx, &by, &last);
    if (!(U(BP_FLAGS) & 0x80100) && PTR(BP_OWNER) == p) exec_buttons(p, bx, by, last);
    uint32_t flags = U(BP_FLAGS);
    if (!(flags & BPF_NO_SOUND) && W(BP_SOUND_FN)) GAME_FN(void (*)(void *, int), U(BP_SOUND_FN))(p + BP_SOUND_OPEN, 1);
    vcall1(p, VT_REDRAW, 3);
    if (!(U(BP_FLAGS) & 0x4100) && PTR(BP_OWNER) == p) {
        GW(G_MODAL_DEPTH)++;
        int32_t saved = GW(G_MODAL_POP);
        GW(G_MODAL_POP) = (int32_t)(uintptr_t)p;
        int bit = (U(BP_FLAGS) >> 21) & 1;
        void *runner = PTR(BP_EXT) ? PTR(BP_EXT) : p;
        ended = UI_VCALL(int(UI_THIS *)(void *, int, int, int), runner, VT_RUN, bit, arg, 0);
        GW(G_MODAL_POP) = saved;
        GW(G_LAST_X) = W(0x14c), GW(G_LAST_Y) = W(0x150);
    }
    if (!(U(BP_FLAGS) & 0x4300) && PTR(BP_OWNER) == p) {
        if (!--GW(G_MODAL_DEPTH)) GW(G_MODAL_ON) = 0;
        vcall0(p, VT_HIDE);
        if (!(U(BP_FLAGS) & BPF_NO_SOUND) && W(BP_SOUND_FN)) GAME_FN(void (*)(void *, int), U(BP_SOUND_FN))(p + BP_SOUND_CLOSE, 0);
    }
    if (W(BP_KIND) == 4)
        for (int i = 0; i < 8; i++) parse_says(i, group_get_text_(p + BP_EDITGROUP, i), -1, -1);
    if (ended) return U(BP_FLAGS) & BPF_CANCEL ? -1 : GW(G_CANCELLED);
    return W(BP_ANSWER);
}

// on_button_clicked (0x604300, slot): the answer (the check boxes' state, or the widget's choice), the button that was
// clicked (-2 the Cancel button, which answers -1 when the popup has one; -1 OK), then the end of the modal loop (unless
// the popup is not shown) and, when asked, the popup hidden.
static void UI_THIS bp_on_button_clicked(uint8_t *p, int id) {
    W(BP_ANSWER) = 0;
    if (widget_count(p + BP_WIDGET)) {
        if (W(BP_KIND) == 1)
            W(BP_ANSWER) = *(int32_t *)(p + BP_CHECKBOX + ((int32_t *)PTR(BP_CHECKBOX))[2] + 0xec);
        else
            W(BP_ANSWER) = dialog_selected(widget_vbase(p, 2));
    }
    if (id == -2 && (U(BP_FLAGS) & BPF_CANCEL)) W(BP_ANSWER) = -1;
    W(BP_RESULT) = id == -2 || id == -1 ? 0 : id;
    if (!(U(BP_FLAGS) & BPF_NO_SHOW)) vcall0(PTR(BP_EXT) ? PTR(BP_EXT) : p, VT_END);
    if (U(BP_FLAGS) & BPF_CLOSE_AFTER) vcall0(p, VT_HIDE);
}

// ---- The class's set-up and the questions' popups --------------------------------------------------------------------

// init_class (0x604590): the default fonts, the default button texts and the two popups the questions use (made by the
// factory the Popup class sets). Answers 4 if a popup could not be made.
static int bp_init_class(void) {
    GW(G_STRING_FONT) = GW(G_BUTTON_FONT) = GW(G_FONT_DEF);
    strdup_into((char **)game_at(G_DEF_CANCEL), (const char *)game_at(S_CLASS_CANCEL));
    strdup_into((char **)game_at(G_DEF_OK), (const char *)game_at(S_CLASS_OK));
    void *(*factory)(void) = *(void *(**)(void))game_at(G_FACTORY);
    void *a = factory();
    *(void **)game_at(G_ASK_POP) = a;
    if (!a) return 4;
    void *b = factory();
    *(void **)game_at(G_ASK_POP2) = b;
    return b ? 0 : 4;
}

// close_class (0x604680): gives back the default texts and the two popups.
void bp_close_class(void) {
    GW(G_STRING_FONT) = GW(G_BUTTON_FONT) = 0;
    for (uint32_t g = G_DEF_OK; g <= G_DEF_CANCEL; g += 4)
        if (GP(g)) mem_free(GP(g)), GP(g) = NULL;
    for (uint32_t g = G_ASK_POP; g <= G_ASK_POP2; g += 4)
        if (*(void **)game_at(g)) vcall1(*(void **)game_at(g), 0, 1), *(void **)game_at(g) = NULL;
}

// set_language (0x627100).
static void bp_set_language(int lang) { GW(G_LANGUAGE) = lang; }

// 0x627110, which nothing calls: the place pops_18 puts its next popup at (it puts the words back to -1 after use).
static void bp_set_pops_pos(int x, int y) { GW(0x6973dc) = x, GW(0x6973e0) = y; }

// pops_close (0x6272f0): closes both questions' popups (not hooked: see the header).
void bp_pops_close(void) {
    pop_close_(*(void **)game_at(G_ASK_POP));
    pop_close_(*(void **)game_at(G_ASK_POP2));
}

// pop_ask_number_4 (0x627c30): a number asked for with the script's label, the number given as the edit box's text; the
// second popup is used when the first is up. Answers -1 if the label could not be read, else the run's answer; the number
// typed is left in 0x9bb598 and the button in 0x9bc070.
static int bp_ask_number(char *file, char *label, int number, int arg) {
    void *pop = win_is_visible_(*(void **)game_at(G_ASK_POP)) ? *(void **)game_at(G_ASK_POP2) : *(void **)game_at(G_ASK_POP);
    char digits[0x50];
    *(char *)game_at(G_STRBUF) = 0;
    crt_itoa(number, digits, 10);
    crt_strcat((char *)game_at(G_STRBUF), digits);
    if (pop_start_(pop, file, label, 9, (char *)game_at(G_STRBUF), 0x44, NULL)) return -1;
    pop_write_check_(pop, GW(G_ASK_CHECK));
    int r = pop_exec_(pop, 0, arg);
    if (!*(int32_t *)((uint8_t *)pop + BP_EXT)) do_all_draws();
    GW(G_ASK_RESULT) = *(int32_t *)((uint8_t *)pop + BP_RESULT);
    GW(G_ASK_NUMBER) = crt_atoi((char *)game_at(G_EDIT_TEXTS));
    pop_close_(pop);
    return r;
}

// The popup the runs below use: the first of init_class's two, or the second while the first is up.
static uint8_t *ask_pop(void) {
    void *first = *(void **)game_at(G_ASK_POP);
    return win_is_visible_(first) ? *(uint8_t **)game_at(G_ASK_POP2) : (uint8_t *)first;
}

// pops_18 (0x6276a0): the run behind every popup and popups entry point (dialog.c) and X_pops. Reads the label from the
// file (with the item selected first, the edit box's text and the flags), puts it where the last set_loc asked (0x6973dc,
// 0x6973e0, put back to 0x2000 after), shows the picture given (scaled by num/den when they differ; as the Popup's own only
// while the sprite box is empty, and added to the box), sets the check boxes from 0x9bc06c and runs it. Without flag
// 0x8000 the check boxes and the button are kept (0x9bc06c, 0x9bc070) and, without 0x100 or 0x200, the popup closed; with
// it (the popup not run) the window's rectangle is left in 0x9bc058..0x9bc064. Answers -1 when the label or the picture
// could not be had, else the run's answer.
static int bp_pops(char *file, char *label, int active, char *edit, uint32_t flags, void *picture, int num, int den, int arg) {
    uint8_t *p = ask_pop();
    if (pop_start_(p, file, label, active, edit, (int)flags, NULL)) return -1;
    THIS_FN(int, 0x601b80, void *, int, int)(p, GW(0x6973dc), GW(0x6973e0));
    GW(0x6973e0) = 0x2000, GW(0x6973dc) = 0x2000;
    if (picture) {
        if (num != den) W(0x3104) = num, W(0x3108) = den;
        PTR(BP_PICTURE) = W(BP_SPRITE_COUNT) ? NULL : (uint8_t *)picture;
        if (THIS_FN(int, 0x6108e0, void *, void *, int, int)(p + 0x2240, picture, 0, 0)) return -1;
    }
    pop_write_check_(p, GW(G_ASK_CHECK));
    int r = pop_exec_(p, 0, arg);
    if (!W(BP_EXT)) do_all_draws();
    if (flags & BPF_NO_RUN) {
        GW(0x9bc05c) = W(BP_SCREEN_Y), GW(0x9bc058) = W(BP_SCREEN_X);
        GW(0x9bc064) = W(BP_SCREEN_Y) + W(BP_H), GW(0x9bc060) = W(BP_W) + W(BP_SCREEN_X);
        return r;
    }
    GW(G_ASK_CHECK) = THIS_FN(int, 0x601bd0, void *)(p);
    GW(G_ASK_RESULT) = W(BP_RESULT);
    if (!(flags & 0x300)) pop_close_(p);
    return r;
}

// pop_ask_6 (0x627910): the run behind popup_ask and its kin and X_pop_ask: the label read with flags 0x44 added (edit
// boxes and Cancel), the check boxes set from 0x9bc06c; when the widget's Dialog has no items the popup is left as it is
// and the answer is -1 (as when the label cannot be read). Otherwise the run's answer, with the button in 0x9bc070.
static int bp_ask(char *file, char *label, int active, char *edit, int arg, uint32_t flags) {
    uint8_t *p = ask_pop();
    if (pop_start_(p, file, label, active, edit, (int)(flags | 0x44), NULL)) return -1;
    pop_write_check_(p, GW(G_ASK_CHECK));
    if (!*(int32_t *)(widget_vbase(p, 2) + 0xcc)) return -1;
    int r = pop_exec_(p, 0, arg);
    if (!W(BP_EXT)) do_all_draws();
    GW(G_ASK_RESULT) = W(BP_RESULT);
    pop_close_(p);
    return r;
}

// EditGroup_set_default (0x6120d0): edit box i's default text (a copy on the heap); no text empties the one it has.
static __attribute__((unused)) int UI_THIS editgroup_set_default(uint8_t *g, char *text, int i) {
    char **slot = (char **)(g + 0x2c) + i;
    if (!text) {
        if (*slot) **slot = 0;
        return 0;
    }
    return strdup_into(slot, text) ? 0 : 4;
}

// ---- The combined widget ---------------------------------------------------------------------------------------------

enum { WG_KIND = 0x180 };

// The parts' methods by kind (1 check boxes, 2 list, 4 edit boxes, 8 sprite box, 16 radio buttons): the offset from the
// widget's `this` to the part's, and the part's function (0: none).
struct wg_route {
    int32_t off[5];
    uint32_t fn[5];
};
int basepop_part(int kind) { return kind == 1 ? 0 : kind == 2 ? 1 : kind == 4 ? 2 : kind == 8 ? 3 : kind == 16 ? 4 : -1; }
#define wg_index basepop_part

// attach (0x612970), from the widget itself: stores the kind and attaches that part. Answers 3 for a kind with no part.
static const struct wg_route WG_ATTACH = {{0xa8c, 0xa60, 0xb9c, 0xb14, 0xa74}, {0x60e800, 0x60a670, 0x611af0, 0x610540, 0x60d1f0}};
static int UI_THIS wg_attach(uint8_t *w, int kind, void *parent, int x, int y, int flags) {
    kind &= 0x1f;
    *(int32_t *)(w + WG_KIND) = kind;
    int i = wg_index(kind);
    if (i < 0) return 3;
    return THIS_FN(int, WG_ATTACH.fn[i], void *, void *, int, int, int)(w + WG_ATTACH.off[i], parent, x, y, flags);
}

// attach from the Dialog base (0x612fe0): the same without storing the kind; 7 for a kind with no part.
static __attribute__((unused)) int UI_THIS wg_attach_dlg(uint8_t *v, void *parent, int x, int y, int flags) {
    int i = wg_index(*(int32_t *)(v - 0xa20));
    if (i < 0) return 7;
    static const int32_t off[5] = {-0x114, -0x140, -4, -0x8c, -0x12c};
    return THIS_FN(int, WG_ATTACH.fn[i], void *, void *, int, int, int)(v + off[i], parent, x, y, flags);
}

// item (0x612a70): a line added to the list (kind 2) or to the Dialog (the other parts); nothing for another kind.
static int UI_THIS wg_item(uint8_t *w, char *text, int id) {
    int kind = *(int32_t *)(w + WG_KIND);
    if (kind == 2) return THIS_FN(int, 0x60c920, void *, char *, int)(w, text, id);
    if (wg_index(kind) < 0) return 0;
    return THIS_FN(int, 0x609990, void *, char *, int)(w + ((int32_t *)*(uint8_t **)w)[2], text, id);
}

// The layout (0x6132a0): the layout of the part the kind says (the radio buttons', the list's, the check boxes', the sprite
// box's or the edit boxes'), answering what it does; for another kind the Dialog's size (0x5c, 0x60) is put to 0, and 0.
static const int32_t WG_PART_OFF[5] = {0x58, 0, 0xf8, 0x70, 0x44};
static int UI_THIS wg_calc(uint8_t *w) {
    static const uint32_t fn[5] = {0x60ed10, 0x60a1e0, 0x612150, 0x610970, 0x60d380};
    int i = wg_index(*(int32_t *)(w + WG_KIND));
    if (i >= 0) return THIS_FN(int, fn[i], void *)(w + WG_PART_OFF[i]);
    uint8_t *dlg = w + ((int32_t *)*(uint8_t **)w)[2];
    *(int32_t *)(dlg + 0x5c) = 0;
    *(int32_t *)(dlg + 0x60) = 0;
    return 0;
}

// The Dialog base of a part (its own vbtable's second entry).
static uint8_t *part_dialog(uint8_t *part) { return part + ((int32_t *)*(uint8_t **)part)[2]; }

// The set-up the popup's init gives the widget (0x6134a0 with a size, 0x6136b0 with an arena): every part in turn is
// closed (the radio buttons, the list, the check boxes, the edit boxes) and the Dialog they share made again through it,
// the sprite box by its own init; the first that fails ends it with its answer.
static int wg_setup(uint8_t *w, uint32_t dialog_fn, uint32_t sprite_fn, int a) {
    typedef int(UI_THIS * init_fn)(void *, int);
    init_fn dlg_init = (init_fn)(uintptr_t)game_va(dialog_fn);
    int r;
    THIS_FN(void, 0x60d1b0, void *)(w + 0x44);
    if ((r = dlg_init(part_dialog(w + 0x44), a))) return r;
    THIS_FN(void, 0x609f20, void *)(w);
    if ((r = dlg_init(part_dialog(w), a))) return r;
    THIS_FN(void, 0x60e7c0, void *)(w + 0x58);
    if ((r = dlg_init(part_dialog(w + 0x58), a))) return r;
    if ((r = ((init_fn)(uintptr_t)game_va(sprite_fn))(w + 0x70, a))) return r;
    THIS_FN(void, 0x611a90, void *)(w + 0xf8);
    return dlg_init(part_dialog(w + 0xf8), a);
}
static int UI_THIS wg_init(uint8_t *w, int size) { return wg_setup(w, 0x6095f0, 0x610420, size); }
static __attribute__((unused)) int UI_THIS wg_init_arena(uint8_t *w, int arena) { return wg_setup(w, 0x6098d0, 0x6104b0, arena); }

// The count (0x613740): the items of the Dialog for the check boxes, the list, the edit boxes and the radio buttons, the
// sprite box's own (0xa4) for the sprite box, 0 for another kind.
static int UI_THIS wg_count(uint8_t *w) {
    int kind = *(int32_t *)(w + WG_KIND);
    if (kind == 8) return *(int32_t *)(w + 0xa4);
    if (wg_index(kind) < 0) return 0;
    return *(int32_t *)(part_dialog(w) + 0xcc);
}

// The constructor (0x612830): when it is the most derived object, the parts' vbtables and the virtual bases (the GraphicWin
// at +0x188, the Dialog at +0xba0) first; then the parts, each told it is not the most derived, and the vtables of the
// GraphicWin base (and of its Buffer) and the Dialog base, with the displacement each keeps before itself.
static void *UI_THIS wg_ctor(uint8_t *w, int most_derived) {
    if (most_derived) {
        *(uint32_t *)w = game_va(0x670a78), *(uint32_t *)(w + 0x44) = game_va(0x670a6c), *(uint32_t *)(w + 0x58) = game_va(0x670a60);
        *(uint32_t *)(w + 0x70) = game_va(0x670a54), *(uint32_t *)(w + 0xf8) = game_va(0x670a48);
        THIS_FN(void *, 0x5d4cf0, void *)(w + 0x188);
        THIS_FN(void *, 0x608c10, void *)(w + 0xba0);
    }
    THIS_FN(void *, 0x609db0, void *, int)(w, 0);
    THIS_FN(void *, 0x60d0e0, void *, int)(w + 0x44, 0);
    THIS_FN(void *, 0x60e670, void *, int)(w + 0x58, 0);
    THIS_FN(void *, 0x60ff00, void *, int)(w + 0x70, 0);
    THIS_FN(void *, 0x611940, void *, int)(w + 0xf8, 0);
    int32_t *vbt = *(int32_t **)w;
    *(uint32_t *)(w + vbt[1]) = game_va(0x669be8);
    *(uint32_t *)(w + vbt[1] + 0x444) = game_va(0x669be0);
    *(uint32_t *)(w + vbt[2]) = game_va(0x669bd4);
    *(int32_t *)(w + vbt[1] - 4) = vbt[1] - 0x188;
    *(int32_t *)(w + vbt[2] - 4) = vbt[2] - 0xba0;
    return w;
}

// The window's virtual functions, `this` the widget's GraphicWin base (its kind 8 bytes before it). The part's `this` is
// at the same offsets for every one of them.
static const int32_t WG_OFF[5] = {-0x114, -0x140, -4, -0x8c, -0x12c};
#define WG_KINDV(v) (*(int32_t *)((uint8_t *)(v) - 8))

static int wg_route2(uint8_t *v, const uint32_t fn[5], int a, int b) {
    int kind = WG_KINDV(v), i = wg_index(kind);
    if (i < 0 || !fn[i]) return kind - 1;
    return THIS_FN(int, fn[i], void *, int, int)(v + WG_OFF[i], a, b);
}
static int wg_route1(uint8_t *v, const uint32_t fn[5], int a, int none) {
    int kind = WG_KINDV(v), i = wg_index(kind);
    if (i < 0 || !fn[i]) return none == 1 ? kind - 1 : 0;
    return THIS_FN(int, fn[i], void *, int)(v + WG_OFF[i], a);
}
static int wg_route0(uint8_t *v, const uint32_t fn[5]) {
    int kind = WG_KINDV(v), i = wg_index(kind);
    if (i < 0 || !fn[i]) return kind - 1;
    return THIS_FN(int, fn[i], void *)(v + WG_OFF[i]);
}

// Slot 0x48 (0x612ae0), 0x44 (0x612b80, the mouse's move), 0x50 (0x612c20, the left button down), 0x70 (0x612d60, a double
// click): two arguments, nothing for the edit boxes.
static const uint32_t WG_48[5] = {0x60fc30, 0x60ce10, 0, 0x611050, 0x60e4a0};
static const uint32_t WG_44[5] = {0x60fbb0, 0x60cbc0, 0, 0x611040, 0x60e320};
static const uint32_t WG_50[5] = {0x60f700, 0x60aa60, 0, 0x611150, 0x60de10};
static const uint32_t WG_70[5] = {0x60fa80, 0x60c710, 0, 0x6112e0, 0x60e1e0};
static int UI_THIS wg_slot48(uint8_t *v, int a, int b) { return wg_route2(v, WG_48, a, b); }
static int UI_THIS wg_slot44(uint8_t *v, int a, int b) { return wg_route2(v, WG_44, a, b); }
static int UI_THIS wg_slot50(uint8_t *v, int a, int b) { return wg_route2(v, WG_50, a, b); }
static int UI_THIS wg_slot70(uint8_t *v, int a, int b) { return wg_route2(v, WG_70, a, b); }
// Slot 0x68 (0x612cc0, a key down): one argument; 0 for the edit boxes and other kinds.
static const uint32_t WG_68[5] = {0x60f8b0, 0x60af90, 0, 0x611400, 0x60e020};
static int UI_THIS wg_slot68(uint8_t *v, int a) { return wg_route1(v, WG_68, a, 0); }
// Slot 0xcc (0x6130e0): one argument, every part.
static const uint32_t WG_CC[5] = {0x60fb90, 0x60c7c0, 0x612670, 0x6115e0, 0x60e300};
static __attribute__((unused)) int UI_THIS wg_slotcc(uint8_t *v, int a) { return wg_route1(v, WG_CC, a, 1); }
// Slot 0x30 (0x612e00, the redraw; also the Dialog side's): no arguments, every part.
static const uint32_t WG_30[5] = {0x60fab0, 0x60c350, 0x612450, 0x611380, 0x60e220};
static int UI_THIS wg_slot30(uint8_t *v) { return wg_route0(v, WG_30); }
// Slot 0x4c (0x612e80, a left click): the sprite box only.
static const uint32_t WG_4C[5] = {0, 0, 0, 0x611060, 0};
static int UI_THIS wg_slot4c(uint8_t *v, int a, int b) { return wg_route2(v, WG_4C, a, b); }

// The sprite box's own (kind 8): slots 0x5c (0x612ed0), 0x74 (0x612ef0), 0x60 (0x612f40), 0x58 (0x612f60, a right click)
// and 0x54 (0x612f10, the left button up, where another kind answers the kind). Another kind answers what the caller left
// in the register (0 here).
static int wg_sprite(uint8_t *v, uint32_t fn, int a, int b) {
    if (WG_KINDV(v) != 8) return 0;
    return THIS_FN(int, fn, void *, int, int)(v - 0x8c, a, b);
}
static __attribute__((unused)) int UI_THIS wg_slot5c(uint8_t *v, int a, int b) { return wg_sprite(v, 0x611240, a, b); }
static __attribute__((unused)) int UI_THIS wg_slot74(uint8_t *v, int a, int b) { return wg_sprite(v, 0x611330, a, b); }
static __attribute__((unused)) int UI_THIS wg_slot54(uint8_t *v, int a, int b) {
    return WG_KINDV(v) != 8 ? WG_KINDV(v) : wg_sprite(v, 0x6111a0, a, b);
}
static __attribute__((unused)) int UI_THIS wg_slot60(uint8_t *v, int a, int b) { return wg_sprite(v, 0x611290, a, b); }
static __attribute__((unused)) int UI_THIS wg_slot58(uint8_t *v, int a, int b) { return wg_sprite(v, 0x6111f0, a, b); }

// The list's own (kind 2): slots 0xc0 (0x612f80) and 0xc4 (0x612fa0), both the list's 0x60c5d0, and 0x3c (0x612fc0).
// Another kind answers the kind less two.
static int UI_THIS wg_slotc0(uint8_t *v, int a, int b) {
    int k = WG_KINDV(v);
    return k != 2 ? k - 2 : THIS_FN(int, 0x60c5d0, void *, int, int)(v - 0x140, a, b);
}
static __attribute__((unused)) int UI_THIS wg_slotc4(uint8_t *v, int a, int b) {
    int k = WG_KINDV(v);
    return k != 2 ? k - 2 : THIS_FN(int, 0x60c5d0, void *, int, int)(v - 0x140, a, b);
}
static __attribute__((unused)) int UI_THIS wg_slot3c(uint8_t *v, int a) {
    int k = WG_KINDV(v);
    return k != 2 ? k - 2 : THIS_FN(int, 0x60cb70, void *, int)(v - 0x140, a);
}

// Slot 0x100 (0x613180, the focus passed on): the edit boxes' own; the window's for the other parts.
static __attribute__((unused)) int UI_THIS wg_slot100(uint8_t *v) {
    int k = WG_KINDV(v), i = wg_index(k);
    if (i < 0) return k - 1;
    if (k == 4) return THIS_FN(int, 0x6126c0, void *)(v - 4);
    uint8_t *w = v - 0x188;
    return THIS_FN(int, 0x5ecd20, void *)(w + ((int32_t *)*(uint8_t **)w)[1]);
}

// Slots 0x18 (0x613220) and 0x1c (0x613260): the list's scroll bar (at +0x7c of the list, when its flags have 0x40) asked
// through its slot 0x20 or told through 0x24; otherwise 0, or the argument back.
static uint8_t *wg_scroll(uint8_t *v) {
    if (WG_KINDV(v) != 2) return NULL;
    uint8_t *w = v - 0x188;
    int32_t vb = ((int32_t *)*(uint8_t **)w)[1];
    if (!(*(uint8_t *)(v + vb - 0xf0) & 0x40)) return NULL;
    return *(uint8_t **)(v + vb - 0x140 + 0x7c);
}
static int UI_THIS wg_slot18(uint8_t *v) {
    uint8_t *s = wg_scroll(v);
    return s ? vcall0r(s, 0x20) : 0;
}
static __attribute__((unused)) int UI_THIS wg_slot1c(uint8_t *v, int a) {
    uint8_t *s = wg_scroll(v);
    return s ? UI_VCALL(int(UI_THIS *)(void *, int), s, 0x24, a) : a;
}

// ---- Hooks -----------------------------------------------------------------------------------------------------------

// Each hook with the planted wrong value that proved it (run with --retries 0 against the original's run; the snap that
// first showed it). basepop.scene unless named.
// The popups' default heap factory (0x604e40), the factory word 0x696ecc's value until WinMain puts the game's own
// (0x404fb0) there: a new BasePop, constructed (by its game address), or NULL. Checked by widget_life.scene.
static void *bp_factory(void) {
    uint8_t *p = op_new(0x3230);
    return p ? THIS_FN(void *, 0x600860, void *)(p) : NULL;
}

static const struct hook basepop_hooks[] = {
    UI_HOOK(0x604e40, bp_factory, 0x6a, 0xff, 0x68, 0x22, 0x2e, 0x66, 0x00),  // push -1; push handler
    // The class's set-up and close, set_language and the pops position (class_life.scene)
    UI_HOOK(0x604590, bp_init_class, 0xa1, 0x84, 0xb4, 0x9b, 0x00),       // mov eax, [0x9bb484]
    UI_HOOK(0x604680, bp_close_class, 0xa1, 0x80, 0x8d, 0x9b, 0x00),      // mov eax, [0x9b8d80]
    UI_HOOK(0x627100, bp_set_language, 0x8b, 0x44, 0x24, 0x04, 0xa3, 0x54, 0xc0, 0x9b, 0x00),
    UI_HOOK(0x627110, bp_set_pops_pos, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
    // init: the Cancel flag set (check: the button row)
    UI_HOOK(0x6015b0, bp_init, 0x53, 0x55, 0x56, 0x57, 0x8b, 0xf1),                       // push ebx, ebp, esi, edi; mov esi, ecx
    // string: no line added (check)
    UI_HOOK(0x601980, bp_string, 0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2),                     // mov eax, [esp+4]; xor edx, edx
    // button: no name added (check)
    UI_HOOK(0x6019f0, bp_button, 0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2),                     // mov eax, [esp+4]; xor edx, edx
    // set_width: 60 wider (list2)
    UI_HOOK(0x601b20, bp_set_width, 0x8b, 0x81, 0x14, 0x0a, 0x00, 0x00),                  // mov eax, [ecx+0xa14]
    // start: the label's lines read as directives (check)
    UI_HOOK(0x601bf0, bp_start, 0x81, 0xec, 0x0c, 0x01, 0x00, 0x00),                      // sub esp, 0x10c
    // exec_3: the widget 6 pixels lower (check)
    UI_HOOK(0x602600, bp_exec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),                       // mov eax, fs:0
    // on_button_clicked: the answer one more (check-ok: state bp)
    UI_HOOK(0x604300, bp_on_button_clicked, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0xbe, 0xd0, 0x21, 0x00, 0x00),  // push esi; mov esi, ecx; push edi; lea edi, [esi+0x21d0]
    // the widget's constructor: the GraphicWin base's displacement 4 off (check, and every snap after)
    UI_HOOK(0x612830, wg_ctor, 0x6a, 0xff, 0x68, 0xc9, 0x30, 0x66, 0x00),                 // push -1; push handler
    // attach: 7 pixels to the right (check)
    UI_HOOK(0x612970, wg_attach, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xe0, 0x1f),               // mov eax, [esp+4]; and eax, 0x1f
    // item: the text's first letter dropped (check)
    UI_HOOK(0x612a70, wg_item, 0x8b, 0xc1, 0x8b, 0x88, 0x80, 0x01, 0x00, 0x00),           // mov eax, ecx; mov ecx, [eax+0x180]
    // the dispatch slots, each planted as "does nothing": 0x48 (radio-leave), 0x44 (radio-pick), 0x50 (check-box),
    // 0x68 (list-key), 0x70 (list2-dbl), 0x30 (check), 0xc0 (list-pick), 0x18 (list2); 0x4c planted as a click 40 pixels
    // lower (basepop_sprite.scene: pick-clicked)
    UI_HOOK(0x612ae0, wg_slot48, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),               // mov eax, [ecx-8]; dec eax; cmp eax, 15
    UI_HOOK(0x612b80, wg_slot44, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    UI_HOOK(0x612c20, wg_slot50, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    UI_HOOK(0x612cc0, wg_slot68, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    UI_HOOK(0x612d60, wg_slot70, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    UI_HOOK(0x612e00, wg_slot30, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    UI_HOOK(0x612e80, wg_slot4c, 0x8b, 0x41, 0xf8, 0x48, 0x83, 0xf8, 0x0f),
    UI_HOOK(0x612f80, wg_slotc0, 0x8b, 0x41, 0xf8, 0x83, 0xe8, 0x02),                     // mov eax, [ecx-8]; sub eax, 2
    UI_HOOK(0x613220, wg_slot18, 0x8b, 0x41, 0xf8, 0x83, 0xe8, 0x02),
    // pop_ask_number_4: the answer one more (ask-done: state xp)
    UI_HOOK(0x627c30, bp_ask_number, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),                 // mov ecx, [0x9bc074]
    // pops_18: the answer one more (xpop.scene x_pop2: state xp)
    UI_HOOK(0x6276a0, bp_pops, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),                       // mov ecx, [0x9bc074]
    // pop_ask_6: the answer one more (xpop.scene x_pop_ask_core: state xp)
    UI_HOOK(0x627910, bp_ask, 0x8b, 0x0d, 0x74, 0xc0, 0x9b, 0x00),
    // the widget's layout: the Dialog 30 pixels wider after the part's layout (check)
    UI_HOOK(0x6132a0, wg_calc, 0x8b, 0x81, 0x80, 0x01, 0x00, 0x00),                       // mov eax, [ecx+0x180]
    // the widget's set-up with a size: the list not closed (list-pick)
    UI_HOOK(0x6134a0, wg_init, 0x53, 0x56, 0x8b, 0xf1, 0x57),                             // push ebx; push esi; mov esi, ecx; push edi
    // the widget's count: one more (edit)
    UI_HOOK(0x613740, wg_count, 0x8b, 0x81, 0x80, 0x01, 0x00, 0x00),
};
struct hook_module basepop_module = {"basepop", basepop_hooks, UI_HOOK_COUNT(basepop_hooks), NULL, NULL, -1};
