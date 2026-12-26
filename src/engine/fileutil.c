// The game's file utilities, small functions of three groups the survey put together (none of them in OpenSMACX or Thinker):
//
// - filefind: where the game looks for a file it opens by a relative name. filefind_init (0x600400, from control_game at
//   start) keeps the current folder (with a backslash) at 0x9b8498 and looks for a CD-ROM drive holding the file it is given
//   (Chiron's GetDriveTypeA has none, so the CD folder at 0x9b8198 stays empty; the original then starts the FILEFIND_NOCD
//   popup, whose run the GOG build has taken out, and stops). filefind_set_alternate (0x6003b0) sets the alternate folder at
//   0x9b8298 (a scenario's folder), tried first. filefind_get (0x6005d0) answers the path of the first of the alternate, the
//   current and the CD folder that has the file (written at 0x9b8398), or NULL; a name with a drive letter is only checked.
// - env_open (0x634bb0): fopen of the path filefind_get finds, or of the name as given. The save and map files, the rules
//   and the art go through it.
// - mfile (0x628380 on): the game's object for a file mapped into memory (view, file handle, mapping handle, size), with an
//   open for reading (the PCX pictures, the script files), one for reading and writing and a create (the colour tables'
//   cache files and pictures written), the end of a written file (finish: the file cut to what was used) and two identical
//   closes (close and release). The opens go through filefind_get; create takes the name as it is.
// - the Windows file dialog's wrapper (WindowsFileBox, the class of 0x634be0, struct game_windlg): its constructor and the
//   setters of the offered name, the default extension and the filter list, which the save and load dialogs (savedlg.c)
//   call every time, though they open the Windows dialog only away from the main screen.
//
// Checks: filefind_get and filefind_set_alternate write one global path each and are shadow-checked (the Windows searches
// they make change nothing in game memory); the wrapper's functions write only the object and are shadow-checked over it.
// filefind_init (it allocates a popup on the game's heap), env_open (fopen allocates the FILE) and mfile's finish (it closes
// Windows objects and cuts files) can't be rewound: they are hooked like a screen (the same code in on and shadow mode) and
// checked by the scenes: tests/scenes/filewidget.scene keeps the filefind globals as state, and the saves of filebox.scene
// go through env_open.
//
// The mfile constructor, the two closes, the open for reading, the open for reading and writing and the create (0x628380,
// 0x6283e0, 0x6287c0, 0x628430, 0x628540, 0x628650) are hooked like a screen and checked by tests/scenes/mfile.scene, whose
// host step `mfile 0` (scene.c) runs them by the game's addresses on a scratch file in the user folder (create, fill,
// finish, release, close, open for writing, open, the second close, a missing file) and keeps the object's fields and the
// file's bytes after each as state (`mfile`). Each plant changed that state: the constructor's file handle left 0, a close
// or a release that does nothing, an open whose size is one short, an open for writing whose view starts a byte late and a
// create one byte longer. In the game's own runs no plant showed (filewidget.scene, filebox.scene: Chiron's loaders read
// the pictures and texts themselves, and the colour tables' caches are made again when they differ).
//
// Written but not hooked: the wrapper's two runs (0x634c30 save, 0x634cf0 load), which call GetSaveFileNameA and
// GetOpenFileNameA, which Chiron does not provide, so no run reaches them; its destructor (0x634c20), a lone `ret` shorter
// than a jump; and bodies nothing calls (the mfile constructors with a name, 0x6283a0 and 0x6283c0; the wrapper's folder
// setter 0x634f20 and reset 0x634f70; 0x634fb0 to 0x635050, a list of names nothing makes).
//
// The rest of 0x635000..0x6362ff is not file code and stays the original's: two arena-list takes (0x635370, 0x6353c0)
// reached only from the pool paths of sprite_extract_2 and texture_extract_2, which Chiron leaves to the original; and a
// DirectDraw display wrapper (0x635410..0x6362ff: its vtable, the mode set reached from 0x5f2c40, the release reached
// from the network library's start 0x62d3a0), used only with the DirectDraw preference, which switches the display mode.
//
// Quirks kept: the closes set the file handle to 0, not to the invalid handle, and close it only when it isn't the invalid
// handle (so a second close closes handle 0); finish closes the handle only when it isn't 0; filefind_get closes the search
// handle without looking at it (FindClose of the invalid handle) in two of its three tries; a drive letter's name is never
// looked for in the other folders.
#include "fileutil.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../ui/ui.h"
#include "game.h"
#include "hooks.h"
#include "shadow.h"

// The module has no sweep (the game's own calls are checked), so the checks name no module to tick.
#define FU NULL

// The C runtime's strcat, as the original calls it: written by hand, so that a path that runs into the next field does
// what the original's does rather than stop a fortified build.
static char *cat(char *d, const char *s) {
    char *p = d;
    while (*p) p++;
    while ((*p++ = *s++)) {}
    return d;
}

// ---- Pure parts --------------------------------------------------------------------------------------------

void fileutil_alternate(char *alt, const char *dir, const char *cwd) {
    alt[0] = 0;
    if (!dir) return;
    if (!strchr(dir, ':') && dir[0] != '\\') cat(alt, cwd);
    cat(alt, dir);
}

// ---- The game's data and code ------------------------------------------------------------------------------

enum {
    FF_CD = 0x9b8198,       // the CD-ROM drive's root that had the file filefind_init was given
    FF_ALT = 0x9b8298,      // the alternate folder (with a trailing backslash when the caller gave one)
    FF_FOUND = 0x9b8398,    // the last path found
    FF_CWD = 0x9b8498,      // the current folder at start, with a backslash
    FF_NAME = 0x9b8598,     // the file filefind_init looked for
    FF_SIZE = 0x100,
    POP_NEW = 0x696ecc,     // the popup's allocator (a function pointer)
    POP_RESULT = 0x3100,    // the popup's answer
};
enum { S_BACKSLASH = 0x696ea0, S_DRIVE_A = 0x696ea4, S_NOCD = 0x696ea8, S_JACKAL = 0x696eb8 };
enum {
    IAT_GET_CURRENT_DIRECTORY = 0x6690e4, IAT_SET_CURRENT_DIRECTORY = 0x669114, IAT_FIND_FIRST_FILE = 0x6690e0,
    IAT_FIND_CLOSE = 0x66911c, IAT_GET_DRIVE_TYPE = 0x669140, IAT_GET_LAST_ERROR = 0x669144, IAT_CLOSE_HANDLE = 0x66914c,
    IAT_UNMAP_VIEW = 0x669150, IAT_MAP_VIEW = 0x669154, IAT_CREATE_MAPPING = 0x669158, IAT_CREATE_FILE = 0x66915c,
    IAT_SET_END_OF_FILE = 0x669160, IAT_SET_FILE_POINTER = 0x669164, IAT_GET_FILE_SIZE = 0x669130,
};

static char *text(uint32_t addr) { return (char *)game_at(addr); }

#define FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL(ret, addr, ...) FN(ret(*)(__VA_ARGS__), addr)
#define STD(ret, iat, ...) ((ret(__attribute__((stdcall)) *)(__VA_ARGS__))(*(void **)game_at(iat)))

#define INVALID ((void *)-1)

static void *find_first(const char *spec, void *data) { return STD(void *, IAT_FIND_FIRST_FILE, const char *, void *)(spec, data); }
static void find_close(void *h) { STD(int, IAT_FIND_CLOSE, void *)(h); }
static void last_error(void) { STD(uint32_t, IAT_GET_LAST_ERROR, void)(); }
static void close_handle(void *h) { STD(int, IAT_CLOSE_HANDLE, void *)(h); }
static void unmap(void *v) { STD(int, IAT_UNMAP_VIEW, void *)(v); }
static uint32_t set_pointer(void *h, uint32_t pos) {
    return STD(uint32_t, IAT_SET_FILE_POINTER, void *, uint32_t, void *, uint32_t)(h, pos, NULL, 0);
}
static void *filefind_get_game(const char *name) { return CDECL(void *, 0x6005d0, const char *)(name); }

// ---- filefind ----------------------------------------------------------------------------------------------

static void filefind_set_alternate(const char *dir) { fileutil_alternate(text(FF_ALT), dir, text(FF_CWD)); }

// The path at FF_FOUND: `folder` then `name`, if such a file is there.
static int found_in(const char *folder, const char *name, int close_always) {
    char find[0x140];
    char *found = text(FF_FOUND);
    found[0] = 0;
    cat(found, folder);
    cat(found, name);
    void *h = find_first(found, find);
    if (close_always || h != INVALID) find_close(h);
    return h != INVALID;
}

// Answers FF_FOUND's address as an int (the check compares answers as ints).
static int filefind_get(const char *name) {
    char *found = text(FF_FOUND);
    if (!name) return 0;
    if (name == found) return (int)(uintptr_t)found;
    if (name[1] == ':') {
        char find[0x140];
        found[0] = 0;
        cat(found, name);
        void *h = find_first(found, find);
        find_close(h);
        return h != INVALID ? (int)(uintptr_t)found : 0;
    }
    if (*text(FF_ALT) && found_in(text(FF_ALT), name, 1)) return (int)(uintptr_t)found;
    if (found_in(text(FF_CWD), name, 1)) return (int)(uintptr_t)found;
    if (*text(FF_CD) && found_in(text(FF_CD), name, 0)) return (int)(uintptr_t)found;
    return 0;
}

// At start: the current folder kept and a CD-ROM drive with `name` looked for, asking for the CD (unless `no_ask`) until one
// is found or the player gives up. Answers 0, 0x10 for NULL, 4 when the popup can't be made, or the popup's error.
static int filefind_init(const char *name, int no_ask) {
    if (!name) return 0x10;
    *text(FF_ALT) = 0;
    void *pop = ((void *(*)(void))(*(void **)game_at(POP_NEW)))();
    if (!pop) return 4;
    text(FF_NAME)[0] = 0;
    cat(text(FF_NAME), name);
    *text(FF_CD) = 0, *text(FF_CWD) = 0, *text(FF_FOUND) = 0;
    STD(uint32_t, IAT_GET_CURRENT_DIRECTORY, uint32_t, char *)(0x100, text(FF_CWD));
    char start[0x110];
    start[0] = 0;
    cat(start, text(FF_CWD));
    cat(text(FF_CWD), text(S_BACKSLASH));
    int r = 0;
    for (;;) {
        char drive[0x10];
        drive[0] = 0;
        cat(drive, text(S_DRIVE_A));
        int found = 0;
        for (int i = 0; i < 26 && !found; i++) {
            if (STD(uint32_t, IAT_GET_DRIVE_TYPE, const char *)(drive) == 5 && found_in(drive, name, 0)) {
                cat(text(FF_CD), drive);
                found = 1;
            } else {
                drive[0]++;
            }
        }
        if (found) break;
        if (no_ask) goto done;
        r = FN(int(UI_THIS *)(void *, const char *, const char *, int, int, int, int), 0x601bf0)(pop, text(S_JACKAL), text(S_NOCD),
                                                                                                  -1, 0, 0, 0);
        if (r) goto done;
        if (*(int32_t *)((uint8_t *)pop + POP_RESULT) != 1) break;
    }
    STD(int, IAT_SET_CURRENT_DIRECTORY, const char *)(start);
done:
    UI_VCALL(void(UI_THIS *)(void *, int), pop, 0, 1);
    return r;
}

// ---- env_open ----------------------------------------------------------------------------------------------

static void *env_open(const char *name, const char *mode) {
    const char *path = filefind_get_game(name);
    if (!path) path = name;
    return CDECL(void *, 0x645646, const char *, const char *)(path, mode);
}

// ---- mfile -------------------------------------------------------------------------------------------------

static struct game_mfile *UI_THIS mfile_ctor(struct game_mfile *f) {
    f->view = NULL;
    f->handle = INVALID;
    f->mapping = NULL;
    return f;
}

// What every failure path and the closes do: the view unmapped, the mapping and the file closed (and the file's handle set
// to 0, not to the invalid handle).
static void mfile_drop(struct game_mfile *f) {
    if (f->view) {
        unmap(f->view);
        f->view = NULL;
    }
    if (f->mapping) {
        close_handle(f->mapping);
        f->mapping = NULL;
    }
    if (f->handle != INVALID) {
        close_handle(f->handle);
        f->handle = NULL;
    }
}

static void UI_THIS mfile_close(struct game_mfile *f) { mfile_drop(f); }
static void UI_THIS mfile_release(struct game_mfile *f) { mfile_drop(f); }

// The file's attributes: sequential reading when `sequential` is set, random access otherwise.
static uint32_t attrs(int sequential) { return sequential ? 0x08000080 : 0x10000080; }

// An existing file mapped, for reading (`write` 0) or for reading and writing. Answers the view, or NULL.
static uint8_t *map_existing(struct game_mfile *f, const char *name, int sequential, int write) {
    uint32_t attr = attrs(sequential);
    mfile_drop(f);
    const char *path = filefind_get_game(name);
    if (!path) path = name;
    f->handle = STD(void *, IAT_CREATE_FILE, const char *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *)(
        path, write ? 0xc0000000 : 0x80000000, 0, NULL, 3, attr, NULL);
    if (f->handle == INVALID) {
        last_error();
        return NULL;
    }
    f->mapping = STD(void *, IAT_CREATE_MAPPING, void *, void *, uint32_t, uint32_t, uint32_t, const char *)(
        f->handle, NULL, write ? 4 : 2, 0, 0, NULL);
    if (!f->mapping) {
        mfile_drop(f);
        return NULL;
    }
    f->view = STD(void *, IAT_MAP_VIEW, void *, uint32_t, uint32_t, uint32_t, uint32_t)(f->mapping, write ? 0xf001f : 4, 0, 0, 0);
    if (!f->view) {
        mfile_drop(f);
        return NULL;
    }
    f->size = STD(uint32_t, IAT_GET_FILE_SIZE, void *, uint32_t *)(f->handle, NULL);
    return f->view;
}

static uint8_t *UI_THIS mfile_open(struct game_mfile *f, const char *name, int sequential) {
    return map_existing(f, name, sequential, 0);
}
static uint8_t *UI_THIS mfile_open_rw(struct game_mfile *f, const char *name, int sequential) {
    return map_existing(f, name, sequential, 1);
}

// A new file of `size` bytes (replacing any of that name) mapped for writing and cleared. Answers the view, or NULL.
static uint8_t *UI_THIS mfile_create(struct game_mfile *f, const char *name, uint32_t size, int sequential) {
    uint32_t attr = attrs(sequential);
    mfile_drop(f);
    f->size = size;
    f->handle = STD(void *, IAT_CREATE_FILE, const char *, uint32_t, uint32_t, void *, uint32_t, uint32_t, void *)(
        name, 0xc0000000, 0, NULL, 2, attr, NULL);
    if (f->handle == INVALID) {
        last_error();
        return NULL;
    }
    if (set_pointer(f->handle, size) == 0xffffffff) goto fail;
    STD(int, IAT_SET_END_OF_FILE, void *)(f->handle);
    if (set_pointer(f->handle, 0) == 0xffffffff) goto fail;
    f->mapping = STD(void *, IAT_CREATE_MAPPING, void *, void *, uint32_t, uint32_t, uint32_t, const char *)(
        f->handle, NULL, 4, 0, 0, NULL);
    if (!f->mapping) goto fail;
    f->view = STD(void *, IAT_MAP_VIEW, void *, uint32_t, uint32_t, uint32_t, uint32_t)(f->mapping, 0xf001f, 0, 0, 0);
    if (!f->view) goto fail;
    CDECL(void *, 0x6465f0, void *, int, uint32_t)(f->view, 0, size);
    return f->view;
fail:
    mfile_drop(f);
    return NULL;
}

// A written file ended at `end` (a place in its view): the view and mapping dropped and the file cut there. An `end`
// before the view drops everything.
static void UI_THIS mfile_finish(struct game_mfile *f, const uint8_t *end) {
    if (end < (const uint8_t *)f->view) {
        mfile_drop(f);
        return;
    }
    uint32_t used = (uint32_t)(end - (const uint8_t *)f->view);
    if (f->view) {
        unmap(f->view);
        f->view = NULL;
    }
    if (f->mapping) {
        close_handle(f->mapping);
        f->mapping = NULL;
    }
    if (set_pointer(f->handle, used) == 0xffffffff) {
        mfile_drop(f);
        return;
    }
    STD(int, IAT_SET_END_OF_FILE, void *)(f->handle);
    if (f->handle) {
        close_handle(f->handle);
        f->handle = NULL;
    }
}

// ---- The Windows file dialog's wrapper ---------------------------------------------------------------------

struct game_windlg *__attribute__((thiscall)) windlg_ctor(struct game_windlg *d) {
    d->filter[1] = 0;
    d->filter_end = d->filter;
    d->path[0] = 0;
    d->filter[0] = 0;
    d->name[0] = 0;
    d->title[0] = 0;
    d->ext[0] = 0;
    d->dir[0] = 0;
    return d;
}

// A filter added: the label, then the pattern, each ended by a NUL, and the list's end after them. Answers 0, 3 for a
// NULL, or 4 when the pair doesn't fit (the room left is counted from what is used, as the original does).
int __attribute__((thiscall)) windlg_set_filter(struct game_windlg *d, const char *pattern, const char *label) {
    if (!pattern || !label) return 3;
    int room = 0x104 - (int)strlen(pattern) - (int)strlen(label);
    if (room < (int)(d->filter_end - d->filter)) return 4;
    cat(d->filter_end, label);
    d->filter_end += strlen(d->filter_end) + 1;
    *d->filter_end = 0;
    cat(d->filter_end, pattern);
    d->filter_end += strlen(d->filter_end) + 1;
    *d->filter_end = 0;
    return 0;
}

int __attribute__((thiscall)) windlg_set_ext(struct game_windlg *d, const char *ext) {
    if (!ext) {
        d->ext[0] = 0;
        return 0;
    }
    if (strlen(ext) > 3) return 3;
    d->ext[0] = 0;
    cat(d->ext, ext);
    return 0;
}

int __attribute__((thiscall)) windlg_set_name(struct game_windlg *d, const char *name) {
    if (!name) {
        d->name[0] = 0;
        return 0;
    }
    if (strlen(name) > 0x104) return 3;
    d->name[0] = 0;
    cat(d->name, name);
    return 0;
}

// ---- Hooks -------------------------------------------------------------------------------------------------

#define P(x) ((int)(uintptr_t)(x))

SHADOW_WRITER(FU, void, filefind_set_alternate, (const char *a), (a), WRITES(game_at(FF_ALT), FF_SIZE), "%s", a ? a : "(null)")
SHADOW_WRITER(FU, int, filefind_get, (const char *a), (a), WRITES(game_at(FF_FOUND), FF_SIZE), "%s", a ? a : "(null)")

SHADOW_DECLARE_T(int, windlg_ctor_, (struct game_windlg * d))
static int THISCALL windlg_ctor_(struct game_windlg *d) { return P(windlg_ctor(d)); }
SHADOW_WRITER_BODY(int, windlg_ctor_, (struct game_windlg * d), (d), WRITES(d, sizeof *d), "%#x", P(d))
SHADOW_ENTRY_T(FU, int, windlg_ctor_, (struct game_windlg * d), (d))
SHADOW_WRITER_T(FU, int, windlg_set_filter, (struct game_windlg * d, const char *pattern, const char *label), (d, pattern, label),
                WRITES(d, sizeof *d), "%#x, %s, %s", P(d), pattern ? pattern : "(null)", label ? label : "(null)")
SHADOW_WRITER_T(FU, int, windlg_set_ext, (struct game_windlg * d, const char *ext), (d, ext), WRITES(d, sizeof *d), "%#x, %s",
                P(d), ext ? ext : "(null)")
SHADOW_WRITER_T(FU, int, windlg_set_name, (struct game_windlg * d, const char *name), (d, name), WRITES(d, sizeof *d), "%#x, %s",
                P(d), name ? name : "(null)")

// Each hooked function with the plant (a wrong value) that was caught, and what caught it (fw: tests/scenes/filewidget.scene;
// shadow: its run in shadow mode).
static const struct hook fileutil_hooks[] = {
    // A relative folder taken without the current folder: a shadow mismatch at the load.
    HOOK(0x6003b0, filefind_set_alternate, 0x56, 0x8b, 0x74, 0x24, 0x08),  // push esi; mov esi, [esp+8]
    // The current folder kept without its backslash: the filefind state of every fw snap.
    UI_HOOK(0x600400, filefind_init, 0x81, 0xec, 0x4c, 0x02, 0x00, 0x00),  // sub esp, 0x24c
    // A path found in the current folder answered with its first letter changed: shadow mismatches from the start on.
    HOOK(0x6005d0, filefind_get, 0x81, 0xec, 0x40, 0x01, 0x00, 0x00),      // sub esp, 0x140
    // No file for writing: filebox.scene's saved and the 7 snaps after it (the save fails).
    UI_HOOK(0x634bb0, env_open, 0x56, 0x8b, 0x74, 0x24, 0x08),
    // A written file cut 16 bytes short: 12 fw snaps (the list's rows).
    UI_HOOK(0x628810, mfile_finish, 0x53, 0x56, 0x8b, 0xf1, 0x57),
    UI_HOOK(0x628380, mfile_ctor, 0x8b, 0xc1, 0xc7, 0x00, 0x00, 0x00, 0x00, 0x00),  // mov eax, ecx; mov dword [eax], 0
    UI_HOOK(0x6283e0, mfile_close, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x06),             // push esi; mov esi, ecx; push edi; mov eax, [esi]
    UI_HOOK(0x6287c0, mfile_release, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x06),
    UI_HOOK(0x628430, mfile_open, 0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14),       // push ebx, esi, edi; mov edi, [esp+0x14]
    UI_HOOK(0x628540, mfile_open_rw, 0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14),
    UI_HOOK(0x628650, mfile_create, 0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x1c),  // push ebx, ebp, esi, edi; mov edi, [esp+0x1c]
    // The wrapper's four, each with a byte of the object changed: shadow mismatches at every Save and Load box (3 each).
    HOOK(0x634be0, windlg_ctor_, 0x8b, 0xc1, 0x32, 0xd2, 0x8d, 0x88, 0x0c, 0x03, 0x00, 0x00),  // mov eax, ecx; xor dl, dl; lea ecx, [eax+0x30c]
    HOOK(0x634db0, windlg_set_filter, 0x8b, 0x44, 0x24, 0x04, 0x53),  // mov eax, [esp+4]; push ebx
    HOOK(0x634e80, windlg_set_ext, 0x56, 0x8b, 0x74, 0x24, 0x08),
    HOOK(0x634ed0, windlg_set_name, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),
};

struct hook_module fileutil_module = {"fileutil", fileutil_hooks, HOOK_COUNT(fileutil_hooks), NULL, NULL, -1};
