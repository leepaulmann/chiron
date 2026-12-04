// The map window class (MapWin): its pure parts, for the unit test. See mapwin.c.
#pragma once

// The square in the middle of a map `width` by `height` squares (MapWin_clear, 0x462870): half of each, the column moved by one
// where needed to share the row's parity (the map's squares lie on alternate columns of each row).
void mapwin_middle(int width, int height, int *x, int *y);
