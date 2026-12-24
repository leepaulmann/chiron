// The game's synchronisation checksums: checksum_all (0x52f8e0), which folds pieces of the game's state into
// bytes with the network's xor checksum (relations.c, 0x539090), and do_checksums (0x51e760), which takes a set
// and writes it to the debug log. Reimplemented from terranx.exe 2.0's disassembly; neither OpenSMACX nor Thinker
// has their bodies.
//
// checksum_all is a method of the NetDaemon (0x93cd90, which it never reads) and fills the caller's array of
// dwords, one byte each. The first 21 always: the rules, counts, human factions, secret projects and the techs'
// bits weighted by their place; the factions 1 to 7 (a few words, and the diplomacy words masked with 0xb1d3c7f and
// 0x1e68); the whole map; every unit, faction by faction; every base; and the map in 16 bands of rows (the last
// band takes the rows left over). With the detail word (0x93a94c, which only the network turn sets) 26 more follow,
// each over a smaller piece and from a seed of 0: the globals in two parts and the techs, each faction with its
// diplomacy words unmasked, each of six fields of every map square, the map's settings, the units of each faction,
// and the bases again. The seed carried between the pieces is the low byte of a dword whose upper bytes are never
// set; the checksum keeps only the seed's low byte, so they change nothing.
//
// do_checksums(stage) returns at once unless the detail word is set or the stage is 4 (the network turn's last). It
// takes a set, writes a heading and the stage with the turn to the log (log_say), and for stage 4 keeps the first 21
// in 0x93a008, which the network turn compares with the other players'. Then it writes each of the 47 to the log as
// a line "<value> <label>" with log_say_hex_2: the map bands' labels are made in the game's string buffer (0x9b86a0)
// as "<text><band><text>", and the factions' and the units' from the faction's name in that buffer, so the buffer
// is left with the last unit label. The game calls it only from the network turn and from world_climate (stages 2
// and 3), where it returns at once outside a network game. Where the original differs: for stage 4 without the
// detail word it logs entries 21 to 46 from stack it never set; ours logs zeros there. The log is off in play.
//
// Shadow checks. checksum_all is a SHADOW_WRITER over the 47 dwords of its output, do_checksums one over the string
// buffer and the kept set (its log_say lines are held and compared by quiet.c). The sweep, chained from the
// relations module, runs checksum_all on the game's state each turn with and without the detail word, and
// do_checksums both ways for stage 4 and for another stage in turn; every eighth turn it also switches the log on
// into scratch files, runs do_checksums for a stage with the original and with ours, and compares the files, which
// hold the lines' texts and numbers.
//
// The e-mail game's tamper record: tamper_reset (0x51e390) clears the per-faction words of the check against a
// replayed turn (0x93a9b8, 0x93a9d8) and the three words of the current check (0x93a9ac..0x93a9b4). A writer, checked
// on each call and by the sweep.
#include "checksum.h"

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "relations.h"
#include "shadow.h"

enum {
    RULES = 0x9a649c,         // the rules' bits; the 16 bytes from 0x9a64c8 are the counts of units, bases ...
    A_VEH_COUNT = 0x9a64c8,
    A_BASE_COUNT = 0x9a64cc,
    HUMANS = 0x9a64e8,        // the human factions' bits (2 bytes are summed)
    PROJECTS = 0x9a6514,      // the secret projects' bases (0x100 bytes)
    TECHS = 0x9a6670,         // the factions' bits of each tech, a byte each
    A_TECH_COUNT = 0x59,
    FACTIONS = 0x96c9e0,
    FACTION_SIZE = 0x20cc,
    FACTION_DEFS = 0x946a50,  // the factions' definitions; a name at +0x304
    FACTION_DEF_SIZE = 0x59c,
    FACTION_DEF_NAME = 0x304,
    MAP = 0x94a30c,           // pointer to the map squares
    MAP_WIDTH = 0x949870,
    MAP_HEIGHT = 0x949874,
    MAP_AREA = 0x949884,
    MAP_HALF_WIDTH = 0x68faf0,
    MAP_SETTINGS = 0x94a2a0,  // 0x1c bytes
    SQUARE_SIZE = 0x2c,
    VEHS = 0x952828,
    VEH_SIZE = 0x34,
    VEH_FACTION = 0xe,
    BASES = 0x97d040,
    BASE_SIZE = 0x134,
    TURN = 0x9a64d4,
    DETAIL = 0x93a94c,        // non-zero: the full set (the network turn's debug word)
    KEPT = 0x93a008,          // the first 21 of the last stage-4 set
    STRBUF = 0x9b86a0,
    NET_DAEMON = 0x93cd90,
    // The log's texts.
    T_HEAD = 0x68ae34,
    T_STAGE0 = 0x68ae38, T_STAGE1 = 0x68ae54, T_STAGE2 = 0x68ae6c, T_STAGE3 = 0x68ae8c, T_STAGE4 = 0x68aea8,
    T_SPACE = 0x682820,
    T_GLOBALS = 0x68aec8, T_FACTIONS = 0x68aedc, T_MAP = 0x68aef0, T_VEHS = 0x68af00, T_BASES = 0x68af18,
    T_DETAIL = 0x68af2c,
    T_ROW = 0x68af30, T_ROW_END = 0x68af40,
    T_GLOBALS_A = 0x68af44, T_GLOBALS_B = 0x68af58, T_TECHS = 0x68af70,
    T_FACTION = 0x68af84,
    T_SQ0 = 0x68af94, T_SQ3 = 0x68afac, T_SQ8 = 0x68afc4, T_SQ1 = 0x68afd8, T_SQ7 = 0x68aff0, T_SQC = 0x68b008,
    T_SETTINGS = 0x68b024,
    T_UNITS = 0x68b038,
    T_BASES_B = 0x68b050,
    // The tamper record.
    TAMPER_A = 0x93a9b8,      // 8 dwords
    TAMPER_B = 0x93a9d8,      // 8 dwords
    TAMPER_CUR = 0x93a9ac,    // 3 dwords
};

static uint8_t *at(uint32_t addr) { return game_at(addr); }
static int32_t word(uint32_t addr) { return *(int32_t *)at(addr); }
static char *text(uint32_t addr) { return (char *)at(addr); }

// One piece folded into the running byte.
static uint8_t sum(uint8_t seed, const uint8_t *p, int n) { return (uint8_t)checksum(p, n, seed); }

static uint8_t *faction(int f) { return at(FACTIONS) + f * FACTION_SIZE; }
static uint8_t *square(int i) { return *(uint8_t **)at(MAP) + i * SQUARE_SIZE; }
static uint8_t *veh(int i) { return at(VEHS) + i * VEH_SIZE; }

// The techs' bits: each byte's count of bits times its place (from 1), in a byte.
static uint8_t sum_techs(uint8_t s) {
    for (int i = 0; i < A_TECH_COUNT; i++) {
        uint8_t n = 0;
        for (uint8_t b = at(TECHS)[i]; b; b &= (uint8_t)(b - 1)) n++;
        s ^= (uint8_t)(n * (i + 1));
    }
    return s;
}

// A map square's fields, as the whole-map sum takes them (with the byte at +0xc) or the bands (without).
static uint8_t sum_square(uint8_t s, const uint8_t *q, int with_c) {
    s = sum(s, q, 1);
    s = sum(s, q + 3, 1);
    s = sum(s, q + 8, 4);
    s = sum(s, q + 1, 1);
    s = sum(s, q + 7, 1);
    if (with_c) s = sum(s, q + 0xc, 1);
    return s;
}

static uint8_t sum_base(uint8_t s, const uint8_t *b) {
    s = sum(s, b, 7);
    s = sum(s, b + 0x3c, 4);
    s = sum(s, b + 0x40, 4);
    s = sum(s, b + 0x4c, 4);
    s = sum(s, b + 0x50, 4);
    s = sum(s, b + 0x78, 4);
    s = sum(s, b + 0x84, 8);
    return sum(s, b + 0x8c, 9);
}
static uint8_t sum_bases(void) {
    uint8_t s = 0;
    for (int i = 0; i < word(A_BASE_COUNT); i++) s = sum_base(s, at(BASES) + i * BASE_SIZE);
    return s;
}

// The faction's words both sums start with.
static uint8_t sum_faction_head(uint8_t s, const uint8_t *f) {
    s = sum(s, f + 0x3c8, 4);
    s = sum(s, f + 0x3cc, 4);
    s = sum(s, f + 0x464, 4);
    s = sum(s, f + 0x220, 4);
    s = sum(s, f + 0x228, 0x10);
    return sum(s, f + 0x808, 0x10);
}

int THISCALL checksum_all(void *self, int32_t *out) {
    (void)self;
    int k = 0;
    uint8_t s = sum(0, at(RULES), 4);
    s = sum(s, at(A_VEH_COUNT), 0x10);
    s = sum(s, at(HUMANS), 2);
    s = sum(s, at(PROJECTS), 0x100);
    out[k++] = sum_techs(s);

    s = 0;
    for (int f = 1; f < 8; f++) {
        const uint8_t *p = faction(f);
        s = sum_faction_head(s, p);
        uint32_t masked_a[8], masked_b[8];
        for (int i = 0; i < 8; i++) {
            masked_a[i] = *(const uint32_t *)(p + 0x18 + 4 * i) & 0xb1d3c7f;
            masked_b[i] = *(const uint32_t *)(p + 0x38 + 4 * i) & 0x1e68;
        }
        s = sum(s, (const uint8_t *)masked_a, 0x20);
        s = sum(s, (const uint8_t *)masked_b, 0x20);
        s = sum(s, p + 0x124, 4);
    }
    out[k++] = s;

    s = 0;
    for (int i = 0; i < word(MAP_AREA); i++) s = sum_square(s, square(i), 1);
    out[k++] = s;

    s = 0;
    for (int f = 0; f < 8; f++)
        for (int i = 0; i < word(A_VEH_COUNT); i++) {
            const uint8_t *v = veh(i);
            if (v[VEH_FACTION] != f) continue;
            s = sum(s, v, 2);
            s = sum(s, v + 2, 2);
            s = sum(s, v + 0xa, 2);
            s = sum(s, v + 0xe, 1);
            s = sum(s, v + 0x10, 1);
            s = sum(s, v + 0x24, 1);
            s = sum(s, v + 0x28, 1);
            s = sum(s, v + 0x2e, 2);
        }
    out[k++] = s;

    out[k++] = sum_bases();

    // Sixteen bands of rows; the last takes the remainder too.
    int height = word(MAP_HEIGHT), rows = height / 16, left = height - rows * 16;
    for (int band = 0; band < 16; band++) {
        int first = band * rows;
        if (band == 15 && left) rows += left;
        int count = (word(MAP_WIDTH) >> 1) * rows;
        s = 0;
        if (rows) {
            const uint8_t *q = square(word(MAP_HALF_WIDTH) * first);
            for (int i = 0; i < count; i++, q += SQUARE_SIZE) s = sum_square(s, q, 0);
        }
        out[k++] = s;
    }

    if (!word(DETAIL)) return 0;

    s = sum(0, at(RULES), 4);
    s = sum(s, at(A_VEH_COUNT), 0x10);
    out[k++] = sum(s, at(HUMANS), 2);
    out[k++] = sum(0, at(PROJECTS), 0x100);
    out[k++] = sum_techs(0);

    for (int f = 1; f < 8; f++) {
        const uint8_t *p = faction(f);
        s = sum_faction_head(0, p);
        static const uint16_t blocks[] = {0x18, 0x38, 0x58, 0xb8, 0x98, 0x78, 0x14c};
        for (int i = 0; i < 7; i++) s = sum(s, p + blocks[i], 0x20);
        out[k++] = sum(s, p + 0x124, 4);
    }

    static const uint8_t fields[6][2] = {{0, 1}, {3, 1}, {8, 4}, {1, 1}, {7, 1}, {0xc, 1}};
    for (int j = 0; j < 6; j++) {
        s = 0;
        for (int i = 0; i < word(MAP_AREA); i++) s = sum(s, square(i) + fields[j][0], fields[j][1]);
        out[k++] = s;
    }

    out[k++] = sum(0, at(MAP_SETTINGS), 0x1c);

    for (int f = 0; f < 8; f++) {
        s = 0;
        for (int i = 0; i < word(A_VEH_COUNT); i++) {
            const uint8_t *v = veh(i);
            if (v[VEH_FACTION] != f) continue;
            s = sum(s, v, 2);
            s = sum(s, v + 2, 2);
            s = sum(s, v + 0xa, 3);
            s = sum(s, v + 0x24, 1);
            s = sum(s, v + 0x28, 1);
            s = sum(s, v + 0x2e, 2);
        }
        out[k++] = s;
    }

    out[k++] = sum_bases();
    return 0;
}

// ---- do_checksums ----------------------------------------------------------------------------------------------------

static void log_say(uint32_t t, int a) { game_log_say(text(t), a, 0, 0); }
static void log_hex(char *line, int a) { game_log_say_hex_2(line, a, 0, 0); }

// "<value> <label>" to the log, with the value in hex after it.
static void log_value(int32_t value, const char *label) {
    char line[0x100], digits[0x50];
    snprintf(digits, sizeof digits, "%d", value);
    line[0] = 0;
    strcat(line, digits);
    strcat(line, text(T_SPACE));
    strcat(line, label);
    log_hex(line, value);
}

// A label of a faction's or units' line in the string buffer: the faction's name and a text.
static void name_label(int f, uint32_t t) {
    char *buf = text(STRBUF);
    buf[0] = 0;
    strcat(buf, text(FACTION_DEFS + f * FACTION_DEF_SIZE + FACTION_DEF_NAME));
    strcat(buf, text(t));
}

void do_checksums(int stage) {
    if (!word(DETAIL) && stage != 4) return;
    int32_t sums[47] = {0};
    checksum_all(at(NET_DAEMON), sums);
    log_say(T_HEAD, 0);
    static const uint32_t stages[5] = {T_STAGE0, T_STAGE1, T_STAGE2, T_STAGE3, T_STAGE4};
    if (stage >= 0 && stage <= 4) log_say(stages[stage], word(TURN));
    if (stage == 4) memcpy(at(KEPT), sums, 21 * 4);

    static const uint32_t first[5] = {T_GLOBALS, T_FACTIONS, T_MAP, T_VEHS, T_BASES};
    for (int i = 0; i < 5; i++) log_value(sums[i], text(first[i]));
    log_say(T_DETAIL, 0);
    char *buf = text(STRBUF);
    for (int i = 0; i < 16; i++) {
        char digits[0x50];
        buf[0] = 0;
        strcat(buf, text(T_ROW));
        snprintf(digits, sizeof digits, "%d", i);
        strcat(buf, digits);
        strcat(buf, text(T_ROW_END));
        log_value(sums[5 + i], buf);
    }
    static const uint32_t globals[3] = {T_GLOBALS_A, T_GLOBALS_B, T_TECHS};
    for (int i = 0; i < 3; i++) log_value(sums[21 + i], text(globals[i]));
    for (int f = 1; f < 8; f++) {
        name_label(f, T_FACTION);
        log_value(sums[23 + f], buf);
    }
    static const uint32_t squares[7] = {T_SQ0, T_SQ3, T_SQ8, T_SQ1, T_SQ7, T_SQC, T_SETTINGS};
    for (int i = 0; i < 7; i++) log_value(sums[31 + i], text(squares[i]));
    for (int f = 0; f < 8; f++) {
        name_label(f, T_UNITS);
        log_value(sums[38 + f], buf);
    }
    log_value(sums[46], text(T_BASES_B));
}

// ---- The e-mail game's tamper record ---------------------------------------------------------------------------------

void tamper_reset(void) {
    memset(at(TAMPER_B), 0, 0x20);
    memset(at(TAMPER_A), 0, 0x20);
    memset(at(TAMPER_CUR), 0, 0xc);
}

// ---- Shadow mode ------------------------------------------------------------------------------------------------------

extern struct hook_module checksum_module;
#define CHK (&checksum_module)

SHADOW_WRITER_T(CHK, int, checksum_all, (void *self, int32_t *out), (self, out), WRITES(out, 47 * 4), "%p", (void *)out)
SHADOW_WRITER(CHK, void, do_checksums, (int stage), (stage), (WRITES(at(STRBUF), 0x100), WRITES(at(KEPT), 21 * 4)), "%d",
              stage)
SHADOW_WRITER(CHK, void, tamper_reset, (void), (), (WRITES(at(TAMPER_A), 0x40), WRITES(at(TAMPER_CUR), 0xc)), "%s", "")

// The log, as textfile.c names its words.
enum { LOG_NAME = 0x9bbff8, LOG_OFF = 0x9bbffc, LOG_STOP = 0x9bc004 };

static int read_file(const char *name, char *buf, int max) {
    void *f = game_env_open(name, "rb");
    if (!f) return -1;
    int n = (int)game_fread(buf, 1, (size_t)max, f);
    game_fclose(f);
    return n;
}

// do_checksums with the log on, into a file: the original's run and ours from the same state, the files and the
// buffer and kept set compared.
static void log_compare(int stage) {
    static char name_a[] = "chiron_chk_a.txt", name_b[] = "chiron_chk_b.txt";
    static char want_buf[0x100], want_kept[21 * 4], da[0x2000], db[0x2000];
    char **name_word = (char **)at(LOG_NAME);
    char *keep_name = *name_word;
    int32_t keep_off = word(LOG_OFF), keep_stop = word(LOG_STOP);
    char keep_buf[0x100], keep_kept[21 * 4];
    memcpy(keep_buf, at(STRBUF), sizeof keep_buf);
    memcpy(keep_kept, at(KEPT), sizeof keep_kept);
    *(int32_t *)at(LOG_OFF) = 0, *(int32_t *)at(LOG_STOP) = 0;

    game_remove(name_a), game_remove(name_b);
    *name_word = name_a;
    hooks_nested++;
    orig_do_checksums(stage);
    hooks_nested--;
    memcpy(want_buf, at(STRBUF), sizeof want_buf);
    memcpy(want_kept, at(KEPT), sizeof want_kept);
    memcpy(at(STRBUF), keep_buf, sizeof keep_buf);
    memcpy(at(KEPT), keep_kept, sizeof keep_kept);
    *name_word = name_b;
    do_checksums(stage);
    *name_word = keep_name;
    *(int32_t *)at(LOG_OFF) = keep_off, *(int32_t *)at(LOG_STOP) = keep_stop;

    int na = read_file(name_a, da, sizeof da), nb = read_file(name_b, db, sizeof db);
    game_remove(name_a), game_remove(name_b);
    if (na != nb || (na > 0 && memcmp(da, db, (size_t)na)))
        hooks_mismatch(&stats_do_checksums, "(sweep %d, detail %d) the log files differ (%d bytes, original %d)", stage,
                       word(DETAIL), nb, na);
    if (memcmp(want_buf, at(STRBUF), sizeof want_buf) || memcmp(want_kept, at(KEPT), sizeof want_kept))
        hooks_mismatch(&stats_do_checksums, "(sweep %d, detail %d) the buffer or the kept set differ", stage, word(DETAIL));
    memcpy(at(STRBUF), keep_buf, sizeof keep_buf);
    memcpy(at(KEPT), keep_kept, sizeof keep_kept);
}

static void checksum_sweep(void) {
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    int32_t *detail = (int32_t *)at(DETAIL), keep = *detail;
    static int32_t out[47];
    for (int d = 0; d < 2; d++) {
        *detail = d;
        memset(out, 0x5a, sizeof out);
        check_checksum_all(at(NET_DAEMON), out);
        // Stage 4 and another in turn (5 is past the stages' table); without the detail word, the others return at once.
        // Stage 4 without the detail word logs the original's unset stack, so it is left out where the log is read.
        check_do_checksums(4);
        check_do_checksums(*game_turn % 6 == 4 ? 5 : *game_turn % 6);
        if (d && *game_turn % 8 == 0) log_compare(*game_turn / 8 % 5);
    }
    *detail = keep;
    // The record is all zeros outside an e-mail game: made up for the check, then put back.
    uint8_t keep_tamper[0x40], keep_cur[0xc];
    memcpy(keep_tamper, at(TAMPER_A), sizeof keep_tamper);
    memcpy(keep_cur, at(TAMPER_CUR), sizeof keep_cur);
    for (int i = 0; i < 0x40; i++) at(TAMPER_A)[i] = (uint8_t)(*game_turn * 7 + i * 13 + 1);
    for (int i = 0; i < 0xc; i++) at(TAMPER_CUR)[i] = (uint8_t)(i * 29 + 3);
    check_tamper_reset();
    memcpy(at(TAMPER_A), keep_tamper, sizeof keep_tamper);
    memcpy(at(TAMPER_CUR), keep_cur, sizeof keep_cur);
    hooks_sweeping = sweeping;
}

static const struct hook checksum_hooks[] = {
    HOOK(0x52f8e0, checksum_all, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x50),                  // push ebp; mov ebp, esp; sub esp, 0x50
    HOOK(0x51e760, do_checksums, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xa0, 0x05, 0x00, 0x00),  // ...; sub esp, 0x5a0
    HOOK(0x51e390, tamper_reset, 0x57, 0x33, 0xc0, 0xb9, 0x08, 0x00, 0x00, 0x00),      // push edi; xor eax, eax; mov ecx, 8
};

// The game seldom calls the network wrappers (netwrap.c), so their sweep comes with this one.
extern struct hook_module netwrap_module;
struct hook_module checksum_module = {"checksum", checksum_hooks, HOOK_COUNT(checksum_hooks), checksum_sweep, &netwrap_module,
                                      -1};
