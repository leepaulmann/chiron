// The save and load dialogs, the map files, the autosaves and the scenario editor's undo files. See savedlg.c.
#pragma once

// The default save name's year brought up to date (0x5a9db0): every run of exactly four digits in `name` (no digit just before
// or after it) is overwritten by the first four characters of `year` written in decimal. A year of fewer than four digits writes
// its terminating NUL into the run (and, for fewer than three, characters past it that the original leaves as its stack held;
// here they are NULs).
void savedlg_name_year(char *name, int year);

// The file name part of a path, as the save dialog compares it: what follows the last backslash or, with none, the last colon,
// or the whole path.
const char *savedlg_file_part(const char *path);

// The label of the message a failed load shows (0x5aaab0, 0x5ab600): "LOAD" and the answer's suffix. A game's load answers 1 to
// 5 (NONE, NOT, OLD, ERROR, SECURITY; anything else adds nothing); a map's 1 to 3 (NONE, NOT, OLD; anything else ERROR).
void savedlg_load_label(char *out, int code, int map);
