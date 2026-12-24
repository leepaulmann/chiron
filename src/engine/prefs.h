// The preferences file's reads and writes (see prefs.c).
#pragma once

#include <stdint.h>

// The binary digits of `bits` appended to `out`, from bit 31 down, the leading zeros left out down to bit 7 (so at
// least eight digits), each digit the text `one` or `zero`.
void prefs_binary(char *out, uint32_t bits, const char *one, const char *zero);
