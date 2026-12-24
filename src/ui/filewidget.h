// The file box's file widget (FileWidget, our name): the list of files, the name line and the two buttons inside the Load /
// Save box (filebox.c). See filewidget.c.
#pragma once

#include <stdint.h>

#include "ui.h"

// set_name's split of a path into the file's name and its folder, in place: the last backslash past the first character ends
// the folder. Answers the folder (`path` itself) or NULL when there is none, and points `*name` at the name (the whole of
// `path` when there is no folder).
char *filewidget_split(char *path, char **name);

// Whether the accept handler asks Windows for the current folder before it makes the chosen file's full path from `typed`:
// always, unless the typed name has a backslash and a drive letter.
int filewidget_needs_cwd(const char *typed);

// The chosen file's full path and name from the typed name (`typed`, with any pattern added) and the current folder `cwd`
// (unused when filewidget_needs_cwd says no). Both outputs have room for 0x104 characters.
void filewidget_full_path(const char *typed, const char *cwd, char *full, char *file);

// Where a list row's icon is drawn: a quarter of the icon's width in from the row's left `x`, and centred in its height `h`
// (both halved toward zero, as the original's divisions do).
void filewidget_icon_at(int x, int y, int h, int icon_w, int icon_h, int *ix, int *iy);

// The list's indent, from the folder icon's width: one and a half times it, toward zero.
int filewidget_indent(int icon_w);
