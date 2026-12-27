"""How much of terranx.exe's code Chiron has replaced.

Reads your own copy of terranx.exe (the path given, else the game folder
from ~/.config/chiron/chiron.conf, else ~/.local/share/chiron/game) and
the hook tables in src/*/*.c, and prints, for each 64 KB block of the code, how
many bytes the hooked functions cover. A function runs from its address to the
next function start, so the totals are estimates. Starts are hook table
addresses and, after padding or a `ret`: the usual `push ebp; mov ebp, esp` on
a 16-byte boundary, the targets of direct calls, 16-byte-aligned code
addresses in the data sections (vtables, the CRT's tables), and any 16-byte
boundary after padding that follows a ret or jmp (code nothing refers to).

Written-but-unhooked tables, winmain.c and shadow-only hooks (QUIET_HOOK, entries with no replacement, REC_HOOK) leave the
game's code in place, so they mark a start but don't count as hooked.

    python3 tools/coverage.py [terranx.exe]

The game logic lies roughly in 0x4e0000-0x5cffff; below it are the
screens, above it the game's window, sprite, font and network library.
"""
import bisect
import glob
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOGIC = (0x4E0000, 0x5D0000)
LIBRARY = 0x644dc0  # the C runtime starts here, after the game's zlib 1.0.2 (0x63cf00-0x644dbf)
# That range is not all zlib: 0x63e540-0x63e85f is the Jackal video player's queue (called from 0x636300-0x637fff),
# 0x63e860 the Caviar engine's CPU check and 0x63e950-0x640a4f the engine's splats and fixed-point tables (caviar.c).
# They are real function starts, not false ones.
# Starts the heuristics find inside a function, checked by hand: 0x45a81a (a stray call
# target in the middle of an instruction, after a c3 byte) and 0x45a880 lie in
# maininterface_init (0x459680), and 0x5dcb19 in buffer_write_multi_font_raw_l (the
# target of a jne at 0x5dcafe). Both functions are hooked, so their bytes count as replaced.
# 0x594150 and 0x4e4550 are words of data tables that point into the middle of an instruction of the hooked
# 0x593a00 and 0x4e4430, and 0x408c08 is a stray call target inside the hooked basewin_draw_psych (0x408b20), before
# its only ret.
# 0x5d1fc5 is a stray call target (bytes elsewhere that decode as a call) inside TQI's 32-bit row writer 0x5d1b88,
# straight-line code from 0x5d1b88 to its only ret at 0x5d2036 that no instruction jumps or calls into.
# 0x62a71b is a nop of the padding (0x62a711..0x62a71f) between a lone ret (0x62a710) and the hooked
# flic_delta (0x62a720).
NOT_STARTS = {0x45A81A, 0x45A880, 0x5DCB19, 0x594150, 0x4E4550, 0x408C08, 0x5D1FC5, 0x62A71B}
# 0x4c895d is nop padding after 0x4c8950's `xor eax, eax; ret`: the "call" pointing there is the byte 0xe8 of the entry
# 0x004c3ce8 in WorldWin_right_menu's jump table at 0x4c3d10 (its rel32 is the next entry's low bytes).
NOT_STARTS |= {0x4C895D}


def find_exe():
    if len(sys.argv) > 1:
        return sys.argv[1]
    game = os.path.expanduser('~/.local/share/chiron/game')
    conf = os.path.expanduser('~/.config/chiron/chiron.conf')
    if os.path.exists(conf):
        for line in open(conf, encoding='utf-8', errors='replace'):
            key, _, value = line.strip().partition('=')
            if key.strip() == 'game' and value.strip():
                game = value.strip()
    for name in os.listdir(game):
        if name.lower() == 'terranx.exe':
            return os.path.join(game, name)
    sys.exit('terranx.exe not found; give its path')


def sections(path):
    """The .text section's address and bytes, and the bytes of the data sections."""
    data = open(path, 'rb').read()
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    count = struct.unpack_from('<H', data, pe + 6)[0]
    opt = struct.unpack_from('<H', data, pe + 20)[0]
    base = struct.unpack_from('<I', data, pe + 24 + 28)[0]
    text, others = None, []
    for i in range(count):
        name, _, va, size, raw = struct.unpack_from('<8sIIII', data, pe + 24 + opt + 40 * i)
        name = name.rstrip(b'\0')
        if name == b'.text':
            text = base + va, data[raw:raw + size]
        elif name not in (b'.rsrc', b'.reloc'):
            others.append(data[raw:raw + size])
    if not text:
        sys.exit('no .text section')
    return text[0], text[1], others


def hooked():
    """Addresses of the replaced functions, and of those only hooked for shadow mode."""
    replaced, shadow_only = set(), set()
    for path in glob.glob(os.path.join(ROOT, 'src', '*', '*.c')) + [os.path.join(ROOT, 'src', 'engine', 'statinit_list.h')]:
        if os.path.basename(path) == 'winmain.c':  # its module is left out of hooks.c's list
            continue
        src = open(path).read()
        # Tables of written-but-unhooked entries (`struct hook X_unhooked[]`) are never installed.
        src = re.sub(r'struct hook \w*(?:unhooked|unproven)\w*\[\][^=]*=\s*\{.*?\n\};', '', src, flags=re.S)
        for m in re.finditer(r'^\s*(?:UI_|PREFS_|TF_|SF_)?(?:HOOK|PLAIN|THUNK)(?:_CALL|_JCC8|_LATE)?\((0x[0-9a-fA-F]+)', src, re.M):
            replaced.add(int(m.group(1), 16))
        # statinit.c's table (statinit_list.h): an initializer and its atexit handler on each line.
        for m in re.finditer(r'^\s*SI_\w+\((0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+)', src, re.M):
            replaced.update((int(m.group(1), 16), int(m.group(2), 16)))
        for m in re.finditer(r'^\s*(?:QUIET_HOOK\(|REC_HOOK\(\s*\d+,\s*)(0x[0-9a-fA-F]+)', src, re.M):
            shadow_only.add(int(m.group(1), 16))
        # Hook table entries written out in full:
        # {0xaddr, (const uint8_t[]){...expected bytes}, length, replacement or NULL, ...}
        full = r'^\s*\{\s*(0x[0-9a-fA-F]+),\s*\(const uint8_t\[\]\)\s*\{[^{}]*\}\s*,[^,]*,\s*([^,]*),'
        for m in re.finditer(full, src, re.M):
            (shadow_only if m.group(2).strip() == 'NULL' else replaced).add(int(m.group(1), 16))
    return replaced, shadow_only - replaced


def function_starts(base, text, others):
    """Likely function starts in .text, by how each was found."""
    def padded(off):  # after nop or int3 padding, or a ret or ret n
        return text[off - 1] in (0x90, 0xCC, 0xC3) or text[off - 3] == 0xC2

    prologues = {base}
    for off in range(16, len(text) - 3, 16):
        if padded(off) and text[off:off + 3] == b'\x55\x8b\xec':
            prologues.add(base + off)
    calls = set()
    for off in range(len(text) - 4):
        if text[off] == 0xE8:
            target = off + 5 + struct.unpack_from('<i', text, off + 1)[0]
            if 16 <= target < len(text) and padded(target):
                calls.add(base + target)
    tables = set()
    for data in others:
        for off in range(0, len(data) - 3, 4):
            target = struct.unpack_from('<I', data, off)[0] - base
            if 16 <= target < len(text) and target % 16 == 0 and padded(target):
                tables.add(base + target)
    return prologues, calls, tables


def padding_starts(base, text):
    """16-byte boundaries after padding that follows a ret or jmp: code nothing refers to."""
    # Code nothing refers to (dead functions, and those reached only through a pointer built at run time) shows only by
    # the padding before it: a 16-byte boundary after nop or int3 padding that follows an instruction that doesn't fall
    # through (ret, ret n, a jmp into .text), where the code starts at once and the first word isn't an address in .text
    # (a switch's jump table, which the compiler also puts after padding).
    def flow_ends(k):
        if text[k] == 0xC3:
            return True
        if text[k - 2] == 0xC2 and text[k] == 0 and text[k - 1] % 4 == 0 and text[k - 1] < 0x40:
            return True
        if text[k - 4] == 0xE9:
            return 0 <= k + 1 + struct.unpack_from('<i', text, k - 3)[0] < len(text)
        return False
    padding = set()
    for off in range(16, len(text) - 4, 16):
        if text[off] in (0x90, 0xCC) or text[off - 1] not in (0x90, 0xCC):
            continue
        k = off - 1
        while k > 0 and text[k] in (0x90, 0xCC):
            k -= 1
        if flow_ends(k) and not 0 <= struct.unpack_from('<I', text, off)[0] - base < len(text):
            padding.add(base + off)
    return padding


def main():
    start, text, others = sections(find_exe())
    end = start + len(text)
    prologues, calls, tables = function_starts(start, text, others)
    padding = padding_starts(start, text)
    hooks, shadow_only = hooked()
    bounds = sorted((prologues | calls | tables | padding | hooks | shadow_only | {LIBRARY}) - NOT_STARTS)

    def size(a):
        i = bisect.bisect_right(bounds, a)
        return (bounds[i] if i < len(bounds) else end) - a

    blocks = {}
    for a in bounds:
        if a >= LIBRARY:
            continue
        b = blocks.setdefault(a >> 16, [0, 0, 0, 0])
        s = size(a)
        b[0] += 1
        b[1] += s
        if a in hooks:
            b[2] += 1
            b[3] += s
    game = {a for a in bounds if a < LIBRARY}
    by_prologue = game & prologues
    by_call = game & calls - by_prologue
    by_table = game & tables - by_prologue - by_call
    by_padding = game & padding - by_prologue - by_call - by_table
    print('starts: %d by prologue, %d more by direct call, %d by data table, %d by padding, %d only from hook tables'
          % (len(by_prologue), len(by_call), len(by_table), len(by_padding), len(game - prologues - calls - tables - padding)))
    print('block      functions   KB   hooked   KB  share')
    totals = {'logic': [0, 0, 0, 0], 'all': [0, 0, 0, 0]}
    for k in sorted(blocks):
        n, s, hn, hs = blocks[k]
        mark = '*' if LOGIC[0] <= k << 16 < LOGIC[1] else ' '
        print('%06x %s %6d %6d %6d %6d %5d%%' % (k << 16, mark, n, s // 1024, hn, hs // 1024, 100 * hs // max(s, 1)))
        for key in ('all', 'logic') if mark == '*' else ('all',):
            t = totals[key]
            for i, v in enumerate((n, s, hn, hs)):
                t[i] += v
    for key, label in (('logic', 'game logic (*)'), ('all', 'all game code')):
        n, s, hn, hs = totals[key]
        print('%-16s %d of %d functions, %d of %d KB (%d%%)' % (label, hn, n, hs // 1024, s // 1024, 100 * hs // s))


if __name__ == '__main__':
    main()
