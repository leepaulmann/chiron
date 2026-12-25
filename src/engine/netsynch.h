// The NetDaemon's synch (see netsynch.c).
#pragma once

#include "shadow.h"

// 0x532e00: a block of the game's state sent to the other players, or one received chunk of it put in place.
// `this` is the NetDaemon at 0x93cd90.
int THISCALL net_daemon_synch(void *d, int code, int a, int b, int c, void *packet, int send, int type);
