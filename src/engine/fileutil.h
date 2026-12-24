// The game's file utilities: the folder search (filefind), the opener that uses it (env_open), the file-mapping object
// (mfile) and the wrapper of the Windows file dialog (WindowsFileBox). See fileutil.c.
#pragma once

#include <stdint.h>

// The alternate folder filefind looks in first: `dir` as it is when it has a drive or starts with a backslash, else after
// `cwd` (which ends in a backslash); empty for NULL. `alt` has room for 0x100 characters.
void fileutil_alternate(char *alt, const char *dir, const char *cwd);

// The Windows file dialog's wrapper (the class of 0x634be0), on the save and load dialogs' stacks.
struct game_windlg {
    char path[0x104];   // 0x0: the chosen file (a run's answer)
    char name[0x104];   // 0x104: the offered name
    char title[0x104];  // 0x208
    char filter[0x104]; // 0x30c: pairs of label and pattern, each ended by a NUL, the list by another
    char *filter_end;   // 0x410: where the next pair goes
    char ext[4];        // 0x414: the default extension (three characters)
    char dir[0x104];    // 0x418: the folder to start in
};
_Static_assert(sizeof(struct game_windlg) == 0x51c, "layout of the game's Windows file dialog wrapper");

struct game_windlg *__attribute__((thiscall)) windlg_ctor(struct game_windlg *d);
int __attribute__((thiscall)) windlg_set_filter(struct game_windlg *d, const char *pattern, const char *label);
int __attribute__((thiscall)) windlg_set_ext(struct game_windlg *d, const char *ext);
int __attribute__((thiscall)) windlg_set_name(struct game_windlg *d, const char *name);
