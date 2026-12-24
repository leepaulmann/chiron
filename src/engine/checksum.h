// The game's synchronisation checksums (see checksum.c).
#pragma once

#include <stdint.h>

#include "shadow.h"

// The NetDaemon's set of checksums of the game's state, a byte in each dword of `out`: 21, or 47 with the
// network turn's detail word set. `self` (the daemon) is not read. Answers 0.
int THISCALL checksum_all(void *self, int32_t *out);
// A set of checksums written to the debug log for a stage (0 to 4) of the network turn; stage 4 keeps the first 21.
// Only with the detail word set, or for stage 4.
void do_checksums(int stage);
// Clears the e-mail game's tamper record.
void tamper_reset(void);
