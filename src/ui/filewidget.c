// The file box's file widget (FileWidget, our name; neither reference names the class): the part of the Load / Save box
// (filebox.c, which keeps one at 0xa14 of itself, 0x33c4 bytes) that lists the files and folders, holds the line the name is
// typed in and the box's two buttons, and runs the box until a file is chosen. save_game, load_game and the map loader
// (savedlg.c) give it the offered name (set_name) and up to four extensions (add_pattern) before the box runs it.
//
// The widget: five path buffers of 0x104 characters (the current folder as last asked, the folder at a run's start, the
// chosen file's full path, which is a run's answer, its name alone, and the offered name), the extensions' count and the
// extensions (".SAV", five bytes each), the folder to list, the run's outcome (0x64 a save, 0xc8 a load, 0x12c cancelled),
// the box it is in, the list's and the name line's rectangles, then its members: two buttons (OK and CANCEL), the name line
// (an EditBox), the list (a ListBox whose Win and Dialog are virtual bases) and a hidden Windows list box. The files are
// found with the Windows list box: DlgDirListA fills it with the folders, then with the files, and each line is read back
// with LB_GETTEXT and added to the game's list (a folder as kind 0, ".." as kind 2, a file whose extension is one of the
// widget's as kind 1); the kind picks the row's icon (item_draw). The icons are three Sprites at 0x9b9048 (folder), 0x9b9018
// (file) and 0x9b9078 (".."), cut from jackal.pcx at each set-up (load_pics) and freed by the destructor.
//
// While a run lasts the program's current folder is the one listed: the run saves the folder it started in and goes back to
// it at the end; the folder the player ended in becomes the widget's folder to list next time. The accept handler (the OK
// button, Return and a double click) goes into a folder or "..", or takes the typed name with each extension tried in turn,
// and asks before a save overwrites a file or when the name has a character Windows refuses (the popups FILEWIN_SAVEEXISTS,
// FILEWIN_ILLEGALCHAR and, for a load of a missing file, FILEWIN_LOAD, from jackal.txt).
//
// Rebuilt from the original as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=filewidget gives the class
// back. Every function the originals call is called at its game address (the toolkit's buttons, EditBox, ListBox and
// Sprites, the popups, and the Windows imports through the game's import table), so that the other lanes' hooks, the quiet
// holds and the journal stay in front of them as they were for the original's calls. Checked with tests/scenes/filebox.scene,
// tests/scenes/filewidget.scene and the save dialogs' scenes; each hooked function's plant is listed in the hook table.
//
// Written but left with the original, since no plant in them changed a snap: the destructor (0x613900; a plant that left
// the hidden Windows list box undestroyed changed nothing, as the next box makes a window of its own and the rest frees
// the members and the icons, which nothing sees). The class set-up and close (0x614d90, 0x614e30), which keep a copy of
// jackal.txt's FILEWIN line at 0x9b90a8 that nothing reads, are hooked and checked by class_life.scene, whose host step
// closes the class, sets it up again and hashes the copy's text.
//
// What stays with the original, and why: four bodies nothing calls (0x6142d0, which sets the folder alone; 0x614320, which
// empties the names and the extensions; 0x614b60, a cancel; and the lone `ret 4` at 0x614350 and `ret` at 0x614b80). The
// static initializers of the icon Sprites (0x613790, 0x6137d0 and 0x613810) are in statinit.c's table.
//
// Differences from the original that can't be seen: the exception frames (the constructor's and load_pics') are not
// reproduced; the stack buffers are larger, so a path longer than the original's buffers is not written past them; the end
// of a run doesn't test the widget for NULL (the original would then write the folder at absolute address 0x531; it is never
// NULL there). Quirks kept: a load clears the offered name at the first extension that does not match the name's (and goes
// on comparing what is left of it), where a save clears it only when none matches; set_name gives a folder with a drive
// letter a trailing backslash ("C:\SAVES\"); FindClose is called with the invalid handle after a search that found nothing;
// the file icon's and the ".." icon's places use the folder icon's width.
// Differences from OpenSMACX/Thinker: neither has these functions.
#include "filewidget.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/game.h"

// The C runtime's strcat, as the original calls it: written by hand, so that a path that runs into the next field does
// what the original's does rather than stop a fortified build.
static char *cat(char *d, const char *s) {
    char *p = d;
    while (*p) p++;
    while ((*p++ = *s++)) {}
    return d;
}

// ---- Pure parts --------------------------------------------------------------------------------------------

char *filewidget_split(char *path, char **name) {
    char *p = path + strlen(path);
    // The search stops before the first character: a backslash there is part of the name.
    while (p != path && *p != '\\') p--;
    if (p == path) {
        *name = path;
        return NULL;
    }
    *p = 0;
    *name = p + 1;
    return path;
}

int filewidget_needs_cwd(const char *typed) { return !strchr(typed, '\\') || typed[1] != ':'; }

void filewidget_full_path(const char *typed, const char *cwd, char *full, char *file) {
    full[0] = 0, file[0] = 0;
    if (strchr(typed, '\\')) {
        if (typed[1] != ':') {
            full[0] = 0, cat(full, cwd);
            if (typed[0] != '\\') cat(full, "\\");
        }
        cat(full, typed);
        char *p = full + strlen(full);
        while (*p != '\\') p--;
        cat(file, p + 1);
    } else {
        full[0] = 0, cat(full, cwd);
        if (typed[0] != '\\' && full[strlen(full) - 1] != '\\') cat(full, "\\");
        cat(full, typed);
        cat(file, typed);
    }
}

void filewidget_icon_at(int x, int y, int h, int icon_w, int icon_h, int *ix, int *iy) {
    *ix = x + icon_w / 4;
    *iy = y + (h - icon_h) / 2;
}

int filewidget_indent(int icon_w) { return icon_w * 3 / 2; }

// ---- The object --------------------------------------------------------------------------------------------

enum { PATH = 0x104, FIND_DATA = 0x140, FIND_NAME = 0x2c };

struct game_filewidget {
    char cwd[PATH];             // 0x0: the current folder, as last asked (scratch)
    char start_dir[PATH];       // 0x104: the current folder when the run began, restored at its end
    char path[PATH];            // 0x208: the chosen file's full path (a run's answer)
    char file[PATH];            // 0x30c: its name alone
    char name[PATH];            // 0x410: the offered name
    int32_t pattern_count;      // 0x514
    char patterns[5][5];        // 0x518: the extensions (four at most), ".SAV"
    char dir[0x107];            // 0x531: the folder to list
    int32_t result;             // 0x638: 0x64 a save, 0xc8 a load, 0x12c cancelled
    uint8_t *owner;             // 0x63c: the box (a GraphicWin)
    struct ui_rect list_rect;   // 0x640
    struct ui_rect name_rect;   // 0x650
    uint8_t button_a[0xb4c];    // 0x660: OK (a FlatButton)
    uint8_t button_b[0xb4c];    // 0x11ac: CANCEL
    uint8_t edit[0xb74];        // 0x1cf8: the name line (an EditBox)
    uint8_t list[0xb54];        // 0x286c: the list (a ListBox; its GraphicWin and Dialog are virtual bases)
    void *hwnd;                 // 0x33c0: the hidden Windows list box
};
GAME_AT(struct game_filewidget, pattern_count, 0x514);
GAME_AT(struct game_filewidget, dir, 0x531);
GAME_AT(struct game_filewidget, result, 0x638);
GAME_AT(struct game_filewidget, owner, 0x63c);
GAME_AT(struct game_filewidget, list_rect, 0x640);
GAME_AT(struct game_filewidget, button_a, 0x660);
GAME_AT(struct game_filewidget, button_b, 0x11ac);
GAME_AT(struct game_filewidget, edit, 0x1cf8);
GAME_AT(struct game_filewidget, list, 0x286c);
GAME_AT(struct game_filewidget, hwnd, 0x33c0);
_Static_assert(sizeof(struct game_filewidget) == 0x33c4, "layout of the game's file widget");

enum { RESULT_SAVE = 0x64, RESULT_LOAD = 0xc8, RESULT_CANCEL = 0x12c };
enum { KIND_FOLDER = 0, KIND_FILE = 1, KIND_UP = 2 };

// The EditBox's text and its selection's two ends; a Win's owner's ring of children (at 0xc8: head, place, count, index).
enum { EDIT_TEXT = 0xa14, EDIT_MAX = 0xb14, EDIT_ANCHOR = 0xb40, EDIT_CARET = 0xb44 };
enum { RING = 0xc8, RING_HEAD = 4, RING_CUR = 8, RING_COUNT = 0xc, RING_IDX = 0x10, NODE_ITEM = 4, NODE_NEXT = 0xc };
// The ListBox's fields the widget sets (in its own part) and its Dialog's; the list's Dialog sits at a fixed 0xa60 for the
// attach call, as the original computes it.
enum { LB_F08 = 8, LB_F18 = 0x18, LB_F20 = 0x20, LB_ITEM_DRAW = 0x30, LB_DIALOG_FIXED = 0xa60 };
enum { DLG_ATTACH_A = 0x24, DLG_ATTACH_B = 0x28, DLG_INDENT = 0x34, DLG_STRINGS = 0xbc, DLG_SEL = 0xec };
enum { WIN_ATTACHED = 0x498, WIN_F964 = 0x964 };
// Window slots (byte offsets).
enum { VT_SHOW = 4, VT_HIDE = 8, VT_BUTTON_CLOSE = 0x168, VT_REDRAW = 0xf8, VT_RUN = 0xe4, VT_END = 0xe8, VT_FOCUS_CHILD = 0x104,
       VT_DELETE = 0 };

// ---- The game's data and code it uses (by address) ---------------------------------------------------------

enum {
    LAYOUT = 0x9b8fd0,       // the last set-up block, 0x44 bytes
    INIT_FLAG_A = 0x696d18, INIT_FLAG_B = 0x696d1c,
    ICON_FOLDER = 0x9b9048, ICON_FILE = 0x9b9018, ICON_UP = 0x9b9078,  // Sprites (+8 colour, +0x18 width, +0x1c height)
    CURRENT = 0x9b90ac,      // the widget last run
    CLASS_TEXT = 0x9b90a8,   // the class's copy of jackal.txt's FILEWIN line
    WINDOW_NAME = 0x9b90b0,
    BUTTON_TEXT_A = 0x9b8d80, BUTTON_TEXT_B = 0x9b8d84,
    MAIN_HWND = 0x9b7b28, HINSTANCE = 0x9b7b14,
    KEY_WIN = 0x9b7b38,      // the window the last key or click went to
    LISTBOX_CUR = 0x9b8ee4,  // the list box being drawn
    ITEM_DRAW = 0x614c50,    // the item callback, as the list is given it
};
// Game strings (by address).
enum {
    S_DOT = 0x697118, S_DOT_DTOR = 0x69711c, S_LISTBOX = 0x697120, S_JACKAL_PCX = 0x697128, S_BACKSLASH = 0x697134,
    S_DOT_FILL = 0x697138, S_UP_BRACKETS = 0x69713c, S_UP_ITEM = 0x697144, S_DOT_FILES = 0x697148, S_UP_TYPED = 0x69714c,
    S_BS_A = 0x697150, S_BS_B = 0x697154, S_BS_LOAD = 0x697158, S_JACKAL_LOAD = 0x69715c, S_FILEWIN_LOAD = 0x697164,
    S_BS_SAVE = 0x697174, S_JACKAL_SAVE = 0x697178, S_FILEWIN_SAVEEXISTS = 0x697180, S_ILLEGAL = 0x697194,
    S_BS_ILLEGAL = 0x6971a0, S_JACKAL_ILLEGAL = 0x6971a4, S_FILEWIN_ILLEGALCHAR = 0x6971ac, S_UP_DIR = 0x6971c0,
    S_UP_BUTTON = 0x6971c4, S_DOT_BUTTON = 0x6971c8, S_FILEWIN = 0x6971cc, S_JACKAL = 0x6971d4,
};
// Windows imports (the slots of the game's import table).
enum {
    IAT_GET_CURRENT_DIRECTORY = 0x6690e4, IAT_SET_CURRENT_DIRECTORY = 0x669114, IAT_FIND_FIRST_FILE = 0x6690e0,
    IAT_FIND_CLOSE = 0x66911c, IAT_CREATE_WINDOW_EX = 0x669298, IAT_DLG_DIR_LIST = 0x6692e8, IAT_SEND_MESSAGE = 0x6692e4,
    IAT_DESTROY_WINDOW = 0x66930c, IAT_GET_LAST_ERROR = 0x669144,
};
enum { LB_GETTEXT = 0x189, LB_GETCOUNT = 0x18b, DDL_FOLDERS = 0x8010, DDL_FILES = 0x20 };

static void *at(uint32_t addr) { return game_at(addr); }
static char *text(uint32_t addr) { return (char *)game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static void put_word(uint32_t addr, int32_t v) { *(int32_t *)game_at(addr) = v; }
static int32_t *field(void *o, uint32_t off) { return (int32_t *)((uint8_t *)o + off); }

#define FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL(ret, addr, ...) FN(ret(*)(__VA_ARGS__), addr)
#define THIS(ret, addr, ...) FN(ret(UI_THIS *)(void *, ##__VA_ARGS__), addr)
#define STD(ret, iat, ...) ((ret(__attribute__((stdcall)) *)(__VA_ARGS__))(*(void **)game_at(iat)))

static uint32_t get_cwd(char *buf) { return STD(uint32_t, IAT_GET_CURRENT_DIRECTORY, uint32_t, char *)(PATH, buf); }
static int set_cwd(const char *dir) { return STD(int, IAT_SET_CURRENT_DIRECTORY, const char *)(dir); }
static void *find_first(const char *spec, void *data) { return STD(void *, IAT_FIND_FIRST_FILE, const char *, void *)(spec, data); }
static void find_close(void *h) { STD(int, IAT_FIND_CLOSE, void *)(h); }
static void last_error(void) { STD(uint32_t, IAT_GET_LAST_ERROR, void)(); }
static int send(void *hwnd, uint32_t msg, uint32_t wp, void *lp) {
    return STD(int, IAT_SEND_MESSAGE, void *, uint32_t, uint32_t, void *)(hwnd, msg, wp, lp);
}
static int dlg_dir_list(char *spec, uint32_t type) {
    return STD(int, IAT_DLG_DIR_LIST, void *, char *, int, int, uint32_t)((void *)(uintptr_t)word(MAIN_HWND), spec, 1, 0, type);
}

static const char *rfind_char(const char *s, int c) { return CDECL(const char *, 0x628af0, const char *, const char *, int)(s, s + strlen(s), c); }
static int stricmp_(const char *a, const char *b) { return CDECL(int, 0x64fd20, const char *, const char *)(a, b); }

// The list's parts: its Win and Dialog through its vtable's virtual base offsets.
static uint8_t *list_win(struct game_filewidget *w) { return w->list + (*(int32_t **)w->list)[1]; }
static uint8_t *list_dlg(struct game_filewidget *w) { return w->list + (*(int32_t **)w->list)[2]; }

static void list_close(struct game_filewidget *w) { THIS(void, 0x609f20)(w->list); }
static int list_find(struct game_filewidget *w, const char *s) { return THIS(int, 0x60c7d0, const char *)(w->list, s); }
static void list_select(struct game_filewidget *w, int i) { THIS(void, 0x60a020, int, int)(w->list, i, 1); }
static void list_item(struct game_filewidget *w, const char *s, int kind) { THIS(void, 0x60c920, const char *, int)(w->list, s, kind); }

static int vcall0(void *o, uint32_t slot) { return UI_VCALL(int(UI_THIS *)(void *), o, slot); }
static int vcall1(void *o, uint32_t slot, int a) { return UI_VCALL(int(UI_THIS *)(void *, int), o, slot, a); }

// The name line's selection put over the whole text, and the line drawn.
static void edit_select_all(struct game_filewidget *w) {
    *field(w->edit, EDIT_ANCHOR) = 0;
    *field(w->edit, EDIT_CARET) = (int32_t)strlen((char *)w->edit + EDIT_TEXT);
    vcall0(w->edit, VT_REDRAW);
}

// ---- Construction ------------------------------------------------------------------------------------------

static void clear_names(struct game_filewidget *w, uint32_t dot) {
    w->path[0] = 0, w->file[0] = 0, w->name[0] = 0;
    w->pattern_count = 0;
    w->dir[0] = 0;
    cat(w->dir, text(dot));
}

static struct game_filewidget *UI_THIS filewidget_ctor(struct game_filewidget *w) {
    THIS(void *, 0x607cf0)(w->button_a);
    THIS(void *, 0x607cf0)(w->button_b);
    THIS(void *, 0x614e50)(w->edit);
    THIS(void *, 0x609db0, int)(w->list, 1);
    clear_names(w, S_DOT);
    w->owner = NULL;
    w->hwnd = NULL;
    return w;
}

static __attribute__((unused)) void UI_THIS filewidget_dtor(struct game_filewidget *w) {
    vcall0(w->button_a, VT_BUTTON_CLOSE);
    vcall0(w->button_b, VT_BUTTON_CLOSE);
    THIS(void, 0x614f30)(w->edit);
    list_close(w);
    clear_names(w, S_DOT_DTOR);
    THIS(void, 0x5e3820)(at(ICON_FOLDER));
    THIS(void, 0x5e3820)(at(ICON_FILE));
    THIS(void, 0x5e3820)(at(ICON_UP));
    w->owner = NULL;
    if (w->hwnd) {
        STD(int, IAT_DESTROY_WINDOW, void *)(w->hwnd);
        w->hwnd = NULL;
    }
}

// The three icons, cut from jackal.pcx (16 by 16 at x 1, 0x12 and 0x23), or made blank when the picture can't be read.
static int UI_THIS filewidget_load_pics(struct game_filewidget *w) {
    (void)w;
    static const uint32_t icons[] = {ICON_FOLDER, ICON_FILE, ICON_UP};
    static const int xs[] = {1, 0x12, 0x23};
    struct game_buffer pcx;
    THIS(void *, 0x5d7210)(&pcx);
    int r = 0;
    if (THIS(int, 0x5d7de0, const char *, int, int, int)(&pcx, text(S_JACKAL_PCX), 0, 10, 0xec)) {
        for (int i = 0; i < 3 && !r; i++) r = THIS(int, 0x5eaf3f, int, int, int)(at(icons[i]), 16, 16, 9);
    } else {
        for (int i = 0; i < 3 && !r; i++)
            r = THIS(int, 0x5e39a0, void *, int, int, int, int, int, int)(at(icons[i]), &pcx, 9, xs[i], 1, 16, 16, 0);
    }
    THIS(void, 0x5d7410)(&pcx);
    return r;
}

// The set-up, over the box `owner` with the layout block (the box's filebox_layout): the name line, the two buttons, the
// list and the hidden Windows list box. Answers 0, an error from a part, or 1 when the Windows list box can't be made.
static int UI_THIS filewidget_init(struct game_filewidget *w, int unused, uint8_t *owner, const int32_t *layout) {
    (void)unused;
    if (!layout || !owner) return 0x10;
    memcpy(at(LAYOUT), layout, 0x44);
    w->owner = owner;
    put_word(INIT_FLAG_A, 1);
    put_word(INIT_FLAG_B, 1);
    int r = filewidget_load_pics(w);
    if (r) return r;
    memcpy(&w->name_rect, layout + 5, sizeof w->name_rect);
    memcpy(&w->list_rect, layout + 1, sizeof w->list_rect);
    struct ui_rect n = w->name_rect;
    THIS(int, 0x614fe0, int, int, int, int, void *, int)(w->edit, n.left, n.top, n.right - n.left, n.bottom - n.top, owner, 0);
    *field(w->edit, EDIT_MAX) = 0x104;
    vcall1(w->edit, VT_SHOW, 0);
    static const uint32_t texts[] = {BUTTON_TEXT_A, BUTTON_TEXT_B};
    for (int i = 0; i < 2; i++) {
        const int32_t *b = layout + 9 + 4 * i;
        r = THIS(int, 0x607210, void *, int, int, int, int, int, void *, int)(i ? w->button_b : w->button_a,
                                                                           (void *)(uintptr_t)word(texts[i]), -1 - i, b[0],
                                                                           b[1], b[2] - b[0], b[3] - b[1], owner, 0);
        if (r) return r;
    }
    list_close(w);
    r = THIS(int, 0x609470, void *, int)(list_dlg(w), &w->list_rect, 0);
    if (r) return r;
    *field(w->list, LB_F08) = 1;
    *field(list_dlg(w), DLG_INDENT) = filewidget_indent(word(ICON_FILE + 0x18));
    *field(w->list, LB_ITEM_DRAW) = (int32_t)game_va(ITEM_DRAW);
    w->hwnd = STD(void *, IAT_CREATE_WINDOW_EX, uint32_t, const char *, const char *, uint32_t, int, int, int, int, void *,
                  void *, void *, void *)(0, text(S_LISTBOX), text(WINDOW_NAME), 0x40000040, 0, 0, (int)0x80000000,
                                         (int)0x80000000, (void *)(uintptr_t)word(MAIN_HWND), (void *)1,
                                         (void *)(uintptr_t)word(HINSTANCE), NULL);
    return w->hwnd == NULL;
}

// ---- Filling the list --------------------------------------------------------------------------------------

// The folder `dir` made current (or the current one kept when it can't be) and listed: its folders, "..", then the files
// with one of the widget's extensions. Answers 1, or 0 when `dir` could not be entered (or is NULL, or the current folder
// can't be entered again), and 1 when Windows can't list the folder or the list can't take its items.
static int UI_THIS filewidget_fill(struct game_filewidget *w, const char *dir) {
    int result = 1;
    if (!dir) return 0;
    get_cwd(w->cwd);
    if (!set_cwd(dir)) {
        result = 0;
        if (!set_cwd(w->cwd)) return 0;
    }
    uint8_t *dlg = list_dlg(w);
    THIS(void, 0x402970)(dlg + DLG_STRINGS);
    *field(dlg, DLG_SEL) = 0;
    *field(w->list, LB_F18) = 0;
    *field(w->list, LB_F20) = 0;

    char line[PATH], find[FIND_DATA];
    line[0] = 0;
    cat(line, text(S_DOT_FILL));
    if (!dlg_dir_list(line, DDL_FOLDERS)) {
        last_error();
        return 1;
    }
    int n = send(w->hwnd, LB_GETCOUNT, 0, NULL);
    for (int i = 0; i < n; i++) {
        send(w->hwnd, LB_GETTEXT, (uint32_t)i, line);
        if (strcmp(line, text(S_UP_BRACKETS))) {
            // "[NAME]": the folder's own name, as the file system spells it.
            line[strlen(line) - 1] = 0;
            find_close(find_first(line + 1, find));
            list_item(w, find + FIND_NAME, KIND_FOLDER);
        } else {
            list_item(w, text(S_UP_ITEM), KIND_UP);
        }
    }
    line[0] = 0;
    cat(line, text(S_DOT_FILES));
    if (!dlg_dir_list(line, DDL_FILES)) {
        last_error();
        return 1;
    }
    n = send(w->hwnd, LB_GETCOUNT, 0, NULL);
    for (int i = 0; i < n; i++) {
        send(w->hwnd, LB_GETTEXT, (uint32_t)i, line);
        const char *ext = rfind_char(line, '.');
        if (!ext) continue;
        for (int j = 0; j < w->pattern_count; j++) {
            if (stricmp_(ext, w->patterns[j])) continue;
            find_close(find_first(line, find));
            list_item(w, find + FIND_NAME, KIND_FILE);
            break;
        }
    }
    int r;
    if (!*field(list_win(w), WIN_ATTACHED)) {
        int32_t flags = word(LAYOUT);
        if (!flags) flags = 0x80060;
        r = THIS(int, 0x60a670, void *, int, int, int)(w->list + LB_DIALOG_FIXED, w->owner, *field(dlg, DLG_ATTACH_A),
                                                       *field(dlg, DLG_ATTACH_B), flags);
    } else {
        r = THIS(int, 0x60c9b0)(w->list);
    }
    if (r) return 1;
    *field(list_win(w), WIN_F964) = 0;
    vcall1(list_win(w), VT_SHOW, 0);
    return result;
}

// ---- Running -----------------------------------------------------------------------------------------------

// A run: the folder listed, the offered name checked against the extensions and either chosen in the list (a file of that
// name is there) or, for a save, put in the name line; the box run until the player chooses or cancels; the folder the
// player ended in kept for next time and the run's own folder made current again. Answers the chosen path, or NULL.
static char *run(struct game_filewidget *w, int mode) {
    if (!w->owner) return NULL;
    w->result = mode;
    get_cwd(w->start_dir);
    w->cwd[0] = 0;
    cat(w->cwd, w->start_dir);
    filewidget_fill(w, w->dir);
    if (w->name[0]) {
        const char *ext = rfind_char(w->name, '.');
        if (ext) {
            if (mode == RESULT_SAVE) {
                int j = 0;
                while (j < w->pattern_count && stricmp_(ext, w->patterns[j])) j++;
                if (j >= w->pattern_count) THIS(int, 0x6141c0, const char *)(w, NULL);
            } else {
                // A load clears the name at the first extension that differs, and goes on with what is left.
                for (int j = 0; j < w->pattern_count; j++) {
                    if (!stricmp_(ext, w->patterns[j])) break;
                    THIS(int, 0x6141c0, const char *)(w, NULL);
                }
            }
        } else {
            cat(w->name, w->patterns[0]);
        }
        char find[FIND_DATA];
        void *h = find_first(w->name, find);
        if (h != (void *)-1) {
            int i = list_find(w, find + FIND_NAME);
            if (i >= 0) {
                list_select(w, i);
                vcall0(list_win(w), VT_REDRAW);
            }
            find_close(h);
        } else if (mode == RESULT_SAVE) {
            THIS(void, 0x6151e0, const char *)(w->edit, w->name);
            edit_select_all(w);
        }
    }
    put_word(CURRENT, (int32_t)(uintptr_t)w);
    UI_VCALL(int(UI_THIS *)(void *, int, int, int), w->owner, VT_RUN, 1, 0, 0);
    vcall0(w->owner, VT_HIDE);
    if (w->result != RESULT_CANCEL) {
        get_cwd(w->cwd);
        if (strlen(w->cwd) <= PATH) {
            w->dir[0] = 0;
            cat(w->dir, w->cwd);
        }
    }
    set_cwd(w->start_dir);
    return w->result == RESULT_CANCEL ? NULL : w->path;
}

static char *UI_THIS filewidget_save_run(struct game_filewidget *w) { return run(w, RESULT_SAVE); }
static char *UI_THIS filewidget_load_run(struct game_filewidget *w) { return run(w, RESULT_LOAD); }

// ---- The callers' set-up -----------------------------------------------------------------------------------

// An extension added (four at most, each four characters at most, such as ".SAV"). Answers 0, 1 when there are four
// already, 0x10 for NULL and 3 when it is too long.
static int UI_THIS filewidget_add_pattern(struct game_filewidget *w, const char *ext) {
    int n = w->pattern_count;
    if (n == 4) return 1;
    if (!ext) return 0x10;
    w->patterns[n][0] = 0;
    if (strlen(ext) > 4) return 3;
    cat(w->patterns[n], ext);
    w->pattern_count = n + 1;
    return 0;
}

// The offered name, from a path: its folder (when it has one) becomes the folder to list; a bare name empties the folder.
// NULL empties the name alone. Answers 0, or 3 when the path is too long.
static int UI_THIS filewidget_set_name(struct game_filewidget *w, const char *path) {
    if (!path) {
        w->name[0] = 0;
        return 0;
    }
    if (strlen(path) > PATH) return 3;
    char tmp[PATH + 8];
    tmp[0] = 0;
    cat(tmp, path);
    char *name;
    char *dir = filewidget_split(tmp, &name);
    w->name[0] = 0;
    cat(w->name, name);
    if (!dir) {
        w->dir[0] = 0;
        return 0;
    }
    // A folder with a drive letter gets a backslash after it (the original appends one to "C:" and to "C:\SAVES" alike),
    // written over the name's first character, which has been copied by then.
    if (dir[1] == ':') cat(dir, "\\");
    if (strlen(dir) <= PATH) {
        w->dir[0] = 0;
        cat(w->dir, dir);
    }
    return 0;
}

// ---- Choosing ----------------------------------------------------------------------------------------------

// The popups' label: the folder the run began in, a backslash and "jackal" (jackal.txt there, or the game's).
static void popup_file(struct game_filewidget *w, char *out, uint32_t bs, uint32_t jackal) {
    out[0] = 0;
    cat(out, w->start_dir);
    cat(out, text(bs));
    cat(out, text(jackal));
}

static int popup(const char *file, uint32_t label, int flags) {
    return CDECL(int, 0x627260, const char *, const char *, int, int)(file, text(label), flags, 0);
}

static void say_name(const char *name) { CDECL(int, 0x625ec0, int, const char *, int, int)(0, name, -1, -1); }

// The accept handler (OK, Return, a double click in the list): the typed name (spaces taken out) is "..", a folder to go
// into, or a file, tried with each extension in turn when it has none. A file ends the run (a load of a file that isn't
// there, a save over one that is, or a new file whose name, the part after the last backslash, has a character Windows
// refuses asks first); the focus then goes back to the name line or the list, whichever had it.
static int UI_THIS filewidget_accept(struct game_filewidget *w) {
    uint8_t *ring = w->owner + RING;
    void *focus = *field(ring, RING_HEAD) ? *(void **)(uintptr_t)(*field(ring, RING_CUR) + NODE_ITEM) : NULL;
    int from_edit = focus == (void *)w->edit;
    char *typed = (char *)w->edit + EDIT_TEXT;
    edit_select_all(w);
    CDECL(void, 0x6007b0, char *)(typed);

    char buf[PATH + 8], find[FIND_DATA], file[PATH + 0x20];
    int kind = KIND_FOLDER;
    if (!strcmp(typed, text(S_UP_TYPED))) {
        kind = KIND_UP;
    } else {
        buf[0] = 0;
        cat(buf, typed);
        const char *ext = rfind_char(buf, '.');
        if (ext != buf) {
            for (int j = 0; j < w->pattern_count; j++) {
                if (!ext) {
                    char *dot = (char *)rfind_char(buf, '.');
                    if (dot) *dot = 0;
                    cat(buf, w->patterns[j]);
                }
                void *h = find_first(buf, find);
                if (h != (void *)-1) {
                    kind = KIND_FILE;
                    find_close(h);
                    break;
                }
                find_close(h);
            }
        }
    }

    switch (kind) {
    case KIND_UP:
        buf[0] = 0;
        cat(buf, text(S_UP_DIR));
        filewidget_fill(w, buf);
        goto done;
    case KIND_FOLDER:
        if (filewidget_fill(w, typed)) goto done;
        break;
    }
    {
        char cwd[PATH + 8] = {0};
        if (filewidget_needs_cwd(buf)) get_cwd(cwd);
        filewidget_full_path(buf, cwd, w->path, w->file);
    }
    void *h = find_first(buf, find);
    int exists = h != (void *)-1;
    if (exists) find_close(h);
    if (w->result == RESULT_LOAD) {
        if (exists) {
            vcall0(w->owner, VT_END);
        } else {
            say_name(buf);
            popup_file(w, file, S_BS_LOAD, S_JACKAL_LOAD);
            popup(file, S_FILEWIN_LOAD, 0x200000);
        }
    } else if (w->result == RESULT_SAVE) {
        if (exists) {
            say_name(buf);
            popup_file(w, file, S_BS_SAVE, S_JACKAL_SAVE);
            if (!popup(file, S_FILEWIN_SAVEEXISTS, 0x200040)) vcall0(w->owner, VT_END);
        } else if (strcspn(w->file, text(S_ILLEGAL)) != strlen(w->file)) {
            popup_file(w, file, S_BS_ILLEGAL, S_JACKAL_ILLEGAL);
            popup(file, S_FILEWIN_ILLEGALCHAR, 0x200040);
        } else {
            vcall0(w->owner, VT_END);
        }
    }
done:
    return vcall1(w->owner, VT_FOCUS_CHILD, (int)(uintptr_t)(from_edit ? w->edit : list_win(w)));
}

// The box's buttons: CANCEL (-2) ends the run cancelled; OK (-1) accepts, after making the name line the box's current child
// when the last key or click went to it; 3 goes up a folder.
static int UI_THIS filewidget_on_button(struct game_filewidget *w, int id) {
    if (id == -2) {
        w->result = RESULT_CANCEL;
        return vcall0(w->owner, VT_END);
    }
    if (id == -1) {
        if (word(KEY_WIN) == (int32_t)(uintptr_t)w->edit) {
            uint8_t *ring = w->owner + RING;
            int32_t head = *field(ring, RING_HEAD);
            if (head) {
                int n = *field(ring, RING_COUNT);
                *field(ring, RING_IDX) = 0;
                *field(ring, RING_CUR) = head;
                for (int k = 0; k < n; k++) {
                    uint8_t *node = (uint8_t *)(uintptr_t)*field(ring, RING_CUR);
                    if (*(void **)(node + NODE_ITEM) == (void *)w->edit) break;
                    ++*field(ring, RING_IDX);
                    *field(ring, RING_CUR) = *field(node, NODE_NEXT);
                }
            }
        }
        return filewidget_accept(w);
    }
    if (id == 3) {
        set_cwd(text(S_UP_BUTTON));
        return filewidget_fill(w, text(S_DOT_BUTTON));
    }
    return id;
}

static int UI_THIS filewidget_on_choose(struct game_filewidget *w, int unused) {
    (void)unused;
    return filewidget_accept(w);
}

// A list row's icon (the box's own item callback tiles the row's background first): the folder icon for kind 0, the file
// icon for 1 and the ".." icon for 2, each in its own colour, drawn only while a list box is being drawn.
static void UI_CDECL filewidget_item_draw(uint8_t *win, int kind, int pos, int x, int y, int h) {
    (void)pos;
    if (!word(LISTBOX_CUR)) return;
    static const uint32_t icons[] = {ICON_FOLDER, ICON_FILE, ICON_UP};
    if (kind < 0 || kind > 2) return;
    uint32_t icon = icons[kind];
    int ix, iy;
    filewidget_icon_at(x, y, h, word(ICON_FOLDER + 0x18), word(icon + 0x1c), &ix, &iy);
    THIS(void, 0x5e4b4a, void *, int, int, int, int, int)(at(icon), win ? win + 0x444 : NULL, word(icon + 8) & 0xff, ix, iy, 1, 1);
}

// ---- The class ---------------------------------------------------------------------------------------------

static void free_class_text(void) {
    void *p = (void *)(uintptr_t)word(CLASS_TEXT);
    if (p) {
        game_free(p);
        put_word(CLASS_TEXT, 0);
    }
}

// At start: jackal.txt's FILEWIN line kept in a copy of its own (nothing reads it). Answers 0, 6 when the label can't be
// opened, 1 when it has no line and 4 when there is no memory.
static int filewidget_class_init(void) {
    free_class_text();
    if (CDECL(int, 0x5fd550, const char *, const char *)(text(S_JACKAL), text(S_FILEWIN))) return 6;
    const char *s = CDECL(const char *, 0x5fd570, void)();
    if (!s) return 1;
    free_class_text();
    char *p = game_mem_get(strlen(s) + 1);
    put_word(CLASS_TEXT, (int32_t)(uintptr_t)p);
    if (!p) return 4;
    *p = 0;
    cat(p, s);
    return 0;
}

static void filewidget_class_close(void) { free_class_text(); }

// ---- Hooks -------------------------------------------------------------------------------------------------

// Each hooked function with the plant (a wrong value) that changed snaps of tests/scenes/filewidget.scene (fw) or
// tests/scenes/filebox.scene, and how many of the scene's 18 snaps it changed.
static const struct hook filewidget_hooks[] = {
    // The class set-up and close: class_life.scene (`host class_life` closes it, sets it up again and hashes the text).
    UI_HOOK(0x614d90, filewidget_class_init, 0xa1, 0xa8, 0x90, 0x9b, 0x00, 0x85, 0xc0),  // mov eax, [0x9b90a8]; test eax, eax
    UI_HOOK(0x614e30, filewidget_class_close, 0xa1, 0xa8, 0x90, 0x9b, 0x00, 0x85, 0xc0),
    // Five extensions counted from the start: every fw snap (18).
    UI_HOOK(0x613850, filewidget_ctor, 0x6a, 0xff, 0x68, 0x0a, 0x31, 0x66, 0x00),  // push -1; push handler
    // The list's indent 10 wider: 16 fw snaps.
    UI_HOOK(0x6139b0, filewidget_init, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x14),  // push ebx; push ebp; mov ebp, [esp+0x14]
    // The file and ".." icons cut from each other's place: 16 fw snaps.
    UI_HOOK(0x613ba0, filewidget_load_pics, 0x6a, 0xff, 0x68, 0x1f, 0x31, 0x66, 0x00),
    // The offered name not put in the name line: fw save-open.
    UI_HOOK(0x613d50, filewidget_save_run, 0x81, 0xec, 0x44, 0x01, 0x00, 0x00),  // sub esp, 0x144
    // The offered file not selected: fw load-open, load-typed, load-missing.
    UI_HOOK(0x613f60, filewidget_load_run, 0x81, 0xec, 0x44, 0x01, 0x00, 0x00),
    // The extension's count not raised: every fw snap.
    UI_HOOK(0x614140, filewidget_add_pattern, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x86, 0x14, 0x05, 0x00, 0x00),
    // The folder to list not set: every fw snap.
    UI_HOOK(0x6141c0, filewidget_set_name, 0x81, 0xec, 0x04, 0x01, 0x00, 0x00),
    // No ".." row: 16 fw snaps.
    UI_HOOK(0x614360, filewidget_fill, 0x81, 0xec, 0x54, 0x02, 0x00, 0x00),
    // The illegal character warning skipped (the file saved): fw save-illegal and the 7 after it.
    UI_HOOK(0x6146a0, filewidget_accept, 0x81, 0xec, 0x58, 0x03, 0x00, 0x00),
    // CANCEL doing nothing: fw save-cancel and the 5 after it.
    UI_HOOK(0x614b90, filewidget_on_button, 0x8b, 0x44, 0x24, 0x04, 0x57),  // mov eax, [esp+4]; push edi
    // A double click doing nothing: every fw snap.
    UI_HOOK_CALL(0x614c40, filewidget_on_choose, 0xe8, 0x5b, 0xfa, 0xff, 0xff),  // call accept
    // The icons 3 pixels to the right: 16 fw snaps.
    UI_HOOK(0x614c50, filewidget_item_draw, 0xa1, 0xe4, 0x8e, 0x9b, 0x00),  // mov eax, [0x9b8ee4]
};

struct hook_module filewidget_module = {"filewidget", filewidget_hooks, UI_HOOK_COUNT(filewidget_hooks), NULL, NULL, -1};
