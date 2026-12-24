// The colour tables the game builds at the start (0x422f20 to 0x4243cf): the 256-entry tables that send a palette
// colour to a shaded, tinted or blended one (the map's shadow and spotlight, the red and blue tints, eight steps of fade
// to white, the explosions' 13 sets of 16, each faction's territory colour) and the larger gradient tables the unit
// renderer colours units with (24 rows of 256 for each faction's body colour, for the four armor colours and for the
// armor overlay). Building them takes a while on the machines of 1999, so each set is kept in a cache file of its own in
// the current folder (shadow.tmp, explosions0.tmp, ..., bodygrads.tmp, ANGELS.tmp, ANGELSvals.tmp ...), checked against
// what the tables are made from and made again when that differs.
//
// - compare_palettes (0x422f20): palcheck.tmp against the screen palette's 256 entries. Answers 0 when they are the
//   same; otherwise the file is (re)written with the palette and the answer is 1, so only the first caller after a
//   palette change sees it changed (the faction calls after colortables_init see the palette as it was cached).
// - colortables_init (0x423570, from the art loader's first driver): the fixed tables (from their files when the palette
//   is unchanged and all six files are there, else made and written), then the numbers in system.txt's sections
//   (energyglow, explosions0 to 12, VEHICLECOLORING, ARMORCOLORING, ARMORCOLORING_TRANS, boundarypercents) and eight
//   colours read off palette.PCX, which are compared with colorvals.tmp. When they match the explosions, territory,
//   body and armor tables are read from their files (a missing explosions file makes them all again, a missing
//   territory file only the territory tables, a missing armor file the armor tables); otherwise colorvals.tmp is
//   written and everything made and written again. Then the 24 rows of the armor overlay table (0x788250), each filled
//   with its row number, and the armor overlay gradient, from armorgrads_trans.tmp unless anything was made.
// - colortables_init_faction (0x423000, from the art loader's faction art, for each faction): the faction's sheet (its
//   name with .pcx) gives its territory colour, its share of it and its body colour; <name>vals.tmp holds the three,
//   <name>.tmp the territory table and the body gradient. A missing or stale vals file is written again, and then the
//   tables are made and <name>.tmp written.
//
// A gradient (grads below) is the picture whose pixels the Buffer at *0x78e970 points to (from 0x302 on, 24 rows of
// 256), each pixel's palette colour multiplied channel by channel by the colour (over 255) and the nearest colour of the
// palette taken. The original does the multiplication on the x87, trunc(a * b * (float)(1/255)): the product of two
// bytes and that float is exact in 53 or 64 bits, and in 24 bits its rounding never crosses an integer, since 1/255f is a
// little over 1/255 and a product near an integer from above can only round to it; so it is a * b / 255, and
// tests/ui_colortables.c checks every pair at all three precisions. The FPU control word therefore does not matter here.
//
// Rebuilt in the manner of the screens (module `colortables`, CHIRON_SKIP=colortables gives the three back): no shadow
// checks, since they make and cut files, make Windows objects for the file mappings, and allocate (a Buffer, a Palette).
// The check is the tables as scene state (`host art_hash` hashes them into the region art_colors) and the cache files
// (`host tmp_hash` hashes every .tmp file the three read or write, as the game sees them, into tmp_files), with scenes
// that start from no stale files (the game folder's own caches) and from stale ones (colortables_*.scene, whose `file`
// lines make files in the run's user folder before the start).
//
// Quirks kept: the files are opened, made and read again and again through one file object without letting go of the
// earlier view (the mapping functions leak the earlier view and handles, as in the original); the cached tables are
// read without a check that the file is there (bodygrads.tmp), and the explosions files and territory.tmp are written
// without a check that the file could be made; <name>.tmp holds the territory table and 0xc000 bytes of the body
// gradients from the faction's own on (so the other factions' and what lies past them), and only its first 0x100 bytes
// of gradient are read back; when <name>.tmp cannot be made, the faction call goes back to making <name>vals.tmp under
// the name <name>.tmp, 0x80 bytes, and tries again, for as long as 3 seconds of timeGetTime from the start (a clock that
// does not move would make that for ever, as in the original); the armor overlay's third number is never compared with
// the cache.
//
// Not reproduced: the original leaves the energyglow and explosion numbers to stale stack when system.txt lacks their
// section (here they are 0), and passes stale stack in the unused upper bytes of the channels it gives the nearest-colour
// search (which looks only at the low byte). The stack Palette each call makes and unmakes without using is made here too
// (its constructor takes a new serial number). Differences from OpenSMACX/Thinker: neither has these bodies; the names
// are our own.
#include "colortables.h"

#include <stdint.h>
#include <string.h>

#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/buffer.h"
#include "../engine/game.h"
#include "../engine/palette.h"
#include "ui.h"

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret(*)(__VA_ARGS__), addr)

// ---- Pure parts ------------------------------------------------------------------------------------------------

int colortables_shade(int a, int b) { return a * b / 255; }

int colortables_share(int v) { return ((v - 10) & 0xff) * 100 / 255; }

int colortables_trans_weight(int i, int from, int to) { return ((24 - i) * from + i * to) / 24; }

// ---- The game's data -------------------------------------------------------------------------------------------

enum {
    SCREEN_PALETTE = 0x94c590,
    NAME_BUF = 0x9b86a0,     // the file name being built
    FACTION_DEFS = 0x946a50, FACTION_DEF_SIZE = 0x59c,  // a faction's file name at +4
    BOX_KEY = 0x696d14,      // the key colour of the sheets (a byte): a sheet showing it has no colours
    GRAD_SOURCE = 0x78e970,  // the gradient picture: a pointer to an object whose pixel pointer is at +0x14
    // The tables.
    TERRITORY = 0x6f077c,    // 8 x 0x100: each faction's territory colour
    REDDISH = 0x6f0f7c, SHADOW = 0x6f107c, REDTINT = 0x6f117c,
    FADE = 0x6f127c,         // 8 x 0x100: steps of fade to white
    BLUETINT = 0x6f1a7c,
    EXPLOSIONS = 0x6f1b7c,   // 13 x 16 x 0x100
    SPOTLIGHT = 0x6feb7c,
    BODY = 0x79a7ec,         // 8 x 24 x 0x100: each faction's body gradient
    ARMOR = 0x792664,        // 4 x 24 x 0x100: the armor colours' gradients
    ARMOR_TRANS = 0x6eef7c,  // 24 x 0x100: the armor overlay's gradient
    ROWS = 0x788250,         // 24 x 0x100: each row filled with its number
    // The strings (the original's own copy at each use).
    S_PALCHECK_OPEN = 0x682ecc, S_PALCHECK_MAKE = 0x682edc,
    S_PCX = 0x682eec, S_VALS = 0x682ef4, S_TMP = 0x682f00,
    S_SHADOW_MAKE = 0x682f08, S_SPOTLIGHT_MAKE = 0x682f14, S_REDDISH_MAKE = 0x682f24, S_REDTINT_MAKE = 0x682f30,
    S_BLUETINT_MAKE = 0x682f3c, S_FADE_MAKE = 0x682f4c,
    S_SHADOW_OPEN = 0x682f58, S_SPOTLIGHT_OPEN = 0x682f64, S_REDDISH_OPEN = 0x682f74, S_REDTINT_OPEN = 0x682f80,
    S_BLUETINT_OPEN = 0x682f8c, S_FADE_OPEN = 0x682f9c,
    S_ENERGYGLOW = 0x682fa8, S_SYSTEM_1 = 0x682fb4, S_EXPLOSIONS_1 = 0x682fbc, S_SYSTEM_2 = 0x682fc8,
    S_VEHICLECOLORING = 0x682fd0, S_SYSTEM_3 = 0x682fe0, S_ARMORCOLORING = 0x682fe8, S_SYSTEM_4 = 0x682ff8,
    S_ARMORCOLORING_TRANS = 0x683000, S_SYSTEM_5 = 0x683014, S_BOUNDARY = 0x68301c, S_SYSTEM_6 = 0x683030,
    S_PALETTE_PCX = 0x683038, S_COLORVALS_OPEN = 0x683044, S_COLORVALS_MAKE = 0x683054,
    S_EXPLOSIONS_MAKE = 0x683064, S_TMP_MAKE = 0x683070, S_EXPLOSIONS_OPEN = 0x683078, S_TMP_OPEN = 0x683084,
    S_TERRITORY_MAKE = 0x68308c, S_TERRITORY_OPEN = 0x68309c, S_BODY_MAKE = 0x6830ac, S_BODY_OPEN = 0x6830bc,
    S_ARMOR_MAKE = 0x6830cc, S_ARMOR_OPEN = 0x6830dc, S_TRANS_MAKE = 0x6830ec, S_TRANS_OPEN = 0x683104,
};
enum { FIRST = 10, COUNT = 0xec };  // the colours a table maps (the others send themselves)
enum { WAIT_MS = 3000 };

static struct palette *pal(void) { return game_at(SCREEN_PALETTE); }
static uint8_t *at(uint32_t addr) { return game_at(addr); }
static char *str(uint32_t addr) { return game_at(addr); }

static uint8_t *open_rw(struct game_mfile *f, uint32_t name) { return game_mfile_open_rw(f, str(name), 1); }
static uint8_t *make(struct game_mfile *f, uint32_t name, int size) { return game_mfile_create(f, str(name), size, 1); }

// The name buffer made of a string and a number written by the C runtime's itoa, then another string.
static void name_num(uint32_t stem, int n, uint32_t tail) {
    char num[16];
    char *name = str(NAME_BUF);
    name[0] = 0;
    strcat(name, str(stem));
    CDECL_FN(char *, 0x64fc88, int, char *, int)(n, num, 10);
    strcat(name, num);
    if (tail) strcat(name, str(tail));
}

// 24 rows of the gradient picture tinted by palette colour `color` into dst (see the header). The colour's HSV is
// worked out first and not used, as in the original.
static void grads(uint8_t *dst, int color) {
    uint8_t c[4];
    struct hsv hsv;
    memcpy(c, pal()->rgb[color], 4);
    rgb_to_hsv(c, &hsv);
    for (int row = 0; row < 24; row++) {
        const uint8_t *src = *(uint8_t **)(*(uint8_t **)at(GRAD_SOURCE) + 0x14) + row * 0x100 + 0x302;
        for (int i = 0; i < 0x100; i++) {
            const uint8_t *e = pal()->rgb[src[i]];
            int r = colortables_shade(c[0], e[0]), g = colortables_shade(c[1], e[1]), b = colortables_shade(c[2], e[2]);
            dst[row * 0x100 + i] = (uint8_t)palette_nearest(pal(), r, g, b, 0);
        }
    }
}

// ---- 0x422f20: compare_palettes --------------------------------------------------------------------------------

static int UI_CDECL compare_palettes(void) {
    struct game_mfile f;
    game_mfile_ctor(&f);
    uint8_t *p = open_rw(&f, S_PALCHECK_OPEN);
    if (p) {
        if (!memcmp(p, pal(), 0x400)) {
            game_mfile_close(&f);
            return 0;
        }
        memcpy(p, pal(), 0x400);
    } else if ((p = make(&f, S_PALCHECK_MAKE, 0x400))) {
        memcpy(p, pal(), 0x400);
    }
    game_mfile_release(&f);
    game_mfile_close(&f);
    return 1;
}

// ---- 0x423000: a faction's tables ------------------------------------------------------------------------------

static void UI_CDECL colortables_init_faction(int f) {
    struct palette scratch;
    palette_ctor(&scratch);
    struct game_mfile mf;
    game_mfile_ctor(&mf);
    // The three numbers, one slot per faction; only the faction's own is read or written.
    int32_t share[8] = {0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50};
    int32_t color[8] = {0x60, 0x69, 0x9c, 0, 0x55, 0x2f, 0x59, 0xe3};
    int32_t body[8] = {0x60, 0x69, 0x9c, 0, 0x55, 0x2f, 0x59, 0xe3};
    struct game_buffer buf;
    buffer_ctor(&buf);
    int changed = compare_palettes();
    const char *stem = str(FACTION_DEFS + 4 + FACTION_DEF_SIZE * f);
    char *name = str(NAME_BUF);
    name[0] = 0;
    strcat(name, stem);
    strcat(name, str(S_PCX));
    if (buffer_load_pcx(&buf, name, NULL, 10, 0xec)) goto done;
    color[f] = buffer_get_pixel(&buf, 0xa1, 0x2eb);
    uint8_t v = (uint8_t)buffer_get_pixel(&buf, 0xa1, 0x2f5);
    if (v == *at(BOX_KEY)) goto done;
    share[f] = colortables_share(v);
    v = (uint8_t)buffer_get_pixel(&buf, 0x1b3, 0x2e9);
    if (v == *at(BOX_KEY)) goto done;
    body[f] = v;
    name[0] = 0;
    strcat(name, stem);
    strcat(name, str(S_VALS));
    int made = 0;
    uint8_t *p = game_mfile_open_rw(&mf, name, 1);
    uint32_t start = game_time_get_time();
vals:
    if (p && !changed) {
        if (memcmp(&share[f], p, 4)) {
            p = NULL;
            goto vals;
        }
        p += 4;
        if (memcmp(&color[f], p, 4)) {
            p = NULL;
            goto vals;
        }
        p += 4;
        if (memcmp(&body[f], p, 4)) {
            p = NULL;
            goto vals;
        }
        goto tables;
    }
    p = game_mfile_create(&mf, name, 0x80, 1);
    if (!p) {
        if (game_time_get_time() - start < WAIT_MS) goto vals;
        goto remade;
    }
    memcpy(p, &share[f], 4);
    memcpy(p + 4, &color[f], 4);
    memcpy(p + 8, &body[f], 4);
    game_mfile_finish(&mf, p + 12);
remade:
    made = 1;
tables:
    name[0] = 0;
    strcat(name, stem);
    strcat(name, str(S_TMP));
    if (made) {
        start = game_time_get_time();
    } else if ((p = game_mfile_open_rw(&mf, name, 1)) && game_get_file_size(mf.handle, NULL) >= 0xc100) {
        memcpy(at(TERRITORY) + f * 0x100, p, 0x100);
        memcpy(at(BODY) + f * 0x1800, p + 0x100, 0x100);
        goto release;
    }
    p = game_mfile_create(&mf, name, 0xc100, 1);
    if (!p) {
        if (game_time_get_time() - start < WAIT_MS) goto vals;  // p is NULL: back to making the vals file, under this name
        goto release;
    }
    uint8_t *territory = at(TERRITORY) + f * 0x100;
    palette_table_from_color(pal(), color[f], territory, FIRST, COUNT, 100 - share[f], share[f]);
    memcpy(p, territory, 0x100);
    grads(at(BODY) + f * 0x1800, body[f]);
    memcpy(p + 0x100, at(BODY) + f * 0x1800, 0xc000);
release:
    game_mfile_release(&mf);
done:
    buffer_dtor(&buf);
    game_mfile_close(&mf);
    palette_dtor(&scratch);
}

// ---- 0x423570: the tables at the start -------------------------------------------------------------------------

// A section of a text file opened (0 if it is there), and its next line read.
static int section(uint32_t file, uint32_t label) { return game_text_open(str(file), str(label)); }
static void next_line(void) { CDECL_FN(char *, 0x5fd570, void)(); }

static void UI_CDECL colortables_init(void) {
    struct palette scratch;
    palette_ctor(&scratch);
    struct game_mfile mf;
    game_mfile_ctor(&mf);
    int32_t vehicle[8] = {0x60, 0x69, 0x9c, 0, 0x55, 0x2f, 0x59, 0xe3};  // VEHICLECOLORING: the factions' body colours
    int32_t samples[8] = {0x60, 0x69, 0x9c, 0, 0x55, 0x2f, 0x59, 0xe3};  // off palette.PCX: the territory colours
    int32_t bound[8] = {0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50};  // boundarypercents: their shares
    int32_t armor[4] = {0, 0, 0, 0};                                        // ARMORCOLORING
    int32_t trans_color = 0, trans_from = 0x32, trans_to = 0x64;            // ARMORCOLORING_TRANS
    int32_t glow_a[3] = {0}, glow_b[3] = {0};                               // energyglow (only cached)
    int32_t expl_color[13][16] = {{0}}, expl_share[13][16] = {{0}};         // explosions0 to 12
    struct game_buffer buf;
    buffer_ctor(&buf);
    uint8_t *p;
    int changed = compare_palettes();
    if (!changed) {
        static const uint32_t names[6] = {S_SHADOW_OPEN, S_SPOTLIGHT_OPEN, S_REDDISH_OPEN, S_REDTINT_OPEN,
                                          S_BLUETINT_OPEN, S_FADE_OPEN};
        static const uint32_t tables[6] = {SHADOW, SPOTLIGHT, REDDISH, REDTINT, BLUETINT, FADE};
        int i;
        for (i = 0; i < 6; i++) {
            if (!(p = open_rw(&mf, names[i]))) break;
            memcpy(at(tables[i]), p, i == 5 ? 0x800 : 0x100);
        }
        if (i < 6) changed = 1;
    }
    if (changed) {
        palette_create_table(pal(), at(SHADOW), 0, 0x100, -0x2b);
        palette_create_table(pal(), at(SPOTLIGHT), 0, 0x100, 0x32);
        palette_table_from_color(pal(), 0x83, at(REDDISH), 0, 0x100, 0x4b, 0x32);
        palette_table_from_color(pal(), 0x22, at(REDTINT), 0, 0x100, 0x14, 0x50);
        palette_table_from_color(pal(), 0xb3, at(BLUETINT), 0, 0x100, 0x14, 0x50);
        uint8_t *t = at(FADE);
        for (int k = 100; k > 4; k -= 12, t += 0x100) palette_table_from_color(pal(), 0xff, t, 0, 0x100, 100, k);
        static const uint32_t names[6] = {S_SHADOW_MAKE, S_SPOTLIGHT_MAKE, S_REDDISH_MAKE, S_REDTINT_MAKE,
                                          S_BLUETINT_MAKE, S_FADE_MAKE};
        static const uint32_t tables[6] = {SHADOW, SPOTLIGHT, REDDISH, REDTINT, BLUETINT, FADE};
        for (int i = 0; i < 6; i++) {
            int size = i == 5 ? 0x800 : 0x100;
            if ((p = make(&mf, names[i], size))) memcpy(p, at(tables[i]), size);
        }
    }

    // The numbers of system.txt.
    if (!section(S_SYSTEM_1, S_ENERGYGLOW))
        for (int i = 0; i < 3; i++) {
            next_line();
            glow_a[i] = game_text_item_number();
            glow_b[i] = game_text_item_number();
        }
    for (int j = 0; j < 13; j++) {
        name_num(S_EXPLOSIONS_1, j, 0);
        if (game_text_open(str(S_SYSTEM_2), str(NAME_BUF))) continue;
        for (int i = 0; i < 16; i++) {
            next_line();
            expl_color[j][i] = game_text_item_number();
            expl_share[j][i] = game_text_item_number();
        }
    }
    if (!section(S_SYSTEM_3, S_VEHICLECOLORING))
        for (int i = 0; i < 8; i++) next_line(), vehicle[i] = (uint8_t)(game_text_item_number() + 10);
    if (!section(S_SYSTEM_4, S_ARMORCOLORING))
        for (int i = 0; i < 4; i++) next_line(), armor[i] = (uint8_t)(game_text_item_number() + 10);
    if (!section(S_SYSTEM_5, S_ARMORCOLORING_TRANS)) {
        next_line();
        trans_color = (uint8_t)(game_text_item_number() + 10);
        trans_from = game_text_item_number();
        trans_to = game_text_item_number();
    }
    if (!section(S_SYSTEM_6, S_BOUNDARY))
        for (int i = 0; i < 8; i++) next_line(), bound[i] = game_text_item_number();
    buffer_load_pcx(&buf, str(S_PALETTE_PCX), NULL, 10, 0xec);
    for (int i = 0; i < 8; i++) samples[i] = buffer_get_pixel(&buf, 0x244 + 8 * i, 0x38);

    // colorvals.tmp: the numbers as they were when the tables were cached, in this order.
    struct { void *v; int size; } vals[2 + 2 * 13 + 6];
    int n = 0;
    vals[n++] = (typeof(vals[0])){glow_a, 12};
    vals[n++] = (typeof(vals[0])){glow_b, 12};
    for (int j = 0; j < 13; j++) {
        vals[n++] = (typeof(vals[0])){expl_color[j], 0x40};
        vals[n++] = (typeof(vals[0])){expl_share[j], 0x40};
    }
    vals[n++] = (typeof(vals[0])){vehicle, 0x20};
    vals[n++] = (typeof(vals[0])){bound, 0x20};
    vals[n++] = (typeof(vals[0])){samples, 0x20};
    vals[n++] = (typeof(vals[0])){armor, 0x10};
    vals[n++] = (typeof(vals[0])){&trans_color, 4};
    vals[n++] = (typeof(vals[0])){&trans_from, 4};
    int made = 0;
    p = open_rw(&mf, S_COLORVALS_OPEN);
    int same = p && !changed;
    for (int k = 0; same && k < n; p += vals[k].size, k++) same = !memcmp(vals[k].v, p, vals[k].size);
    if (same) goto read_explosions;
    if ((p = make(&mf, S_COLORVALS_MAKE, 0x800))) {
        for (int k = 0; k < n; p += vals[k].size, k++) memcpy(p, vals[k].v, vals[k].size);
        game_mfile_finish(&mf, p);
    }
make_explosions:
    made = 1;
    for (int j = 0; j < 13; j++) {
        uint8_t *t = at(EXPLOSIONS) + j * 0x1000;
        for (int i = 0; i < 16; i++)
            palette_table_from_color(pal(), expl_color[j][i] + 10, t + i * 0x100, FIRST, COUNT, 100 - expl_share[j][i],
                                     expl_share[j][i]);
        name_num(S_EXPLOSIONS_MAKE, j, S_TMP_MAKE);
        p = game_mfile_create(&mf, str(NAME_BUF), 0x1000, 1);
        memcpy(p, t, 0x1000);
        game_mfile_release(&mf);
    }
    goto make_territory;
read_explosions:
    for (int j = 0; j < 13; j++) {
        name_num(S_EXPLOSIONS_OPEN, j, S_TMP_OPEN);
        if (!(p = game_mfile_open_rw(&mf, str(NAME_BUF), 1))) goto make_explosions;
        memcpy(at(EXPLOSIONS) + j * 0x1000, p, 0x1000);
        game_mfile_release(&mf);
    }
    if ((p = open_rw(&mf, S_TERRITORY_OPEN))) {
        memcpy(at(TERRITORY), p, 0x800);
        game_mfile_release(&mf);
        goto read_body;
    }
make_territory:
    p = make(&mf, S_TERRITORY_MAKE, 0x800);
    for (int i = 0; i < 8; i++) {
        uint8_t *t = at(TERRITORY) + i * 0x100;
        palette_table_from_color(pal(), samples[i], t, FIRST, COUNT, 100 - bound[i], bound[i]);
        memcpy(p + i * 0x100, t, 0x100);
    }
    game_mfile_release(&mf);
    if (!made) goto read_body;
    for (int f = 0; f < 8; f++) grads(at(BODY) + f * 0x1800, vehicle[f]);
    p = make(&mf, S_BODY_MAKE, 0xc000);
    memcpy(p, at(BODY), 0xc000);
    game_mfile_release(&mf);
    goto make_armor;
read_body:
    p = open_rw(&mf, S_BODY_OPEN);
    memcpy(at(BODY), p, 0xc000);
    game_mfile_release(&mf);
    if ((p = open_rw(&mf, S_ARMOR_OPEN))) {
        memcpy(at(ARMOR), p, 0x6000);
        goto armor_done;
    }
    made = 1;
make_armor:
    for (int a = 0; a < 4; a++) grads(at(ARMOR) + a * 0x1800, armor[a]);
    p = make(&mf, S_ARMOR_MAKE, 0x6000);
    memcpy(p, at(ARMOR), 0x6000);
armor_done:
    game_mfile_release(&mf);
    for (int k = 0; k < 24; k++) memset(at(ROWS) + k * 0x100, k, 0x100);
    if (made || !(p = open_rw(&mf, S_TRANS_OPEN))) {
        for (int i = 0; i < 24; i++) {
            int w = colortables_trans_weight(i, trans_from, trans_to);
            palette_table_from_color(pal(), trans_color, at(ARMOR_TRANS) + i * 0x100, FIRST, COUNT, 100 - w, w);
        }
        p = make(&mf, S_TRANS_MAKE, 0x1800);
        memcpy(p, at(ARMOR_TRANS), 0x1800);
    } else {
        memcpy(at(ARMOR_TRANS), p, 0x1800);
    }
    game_mfile_release(&mf);
    buffer_dtor(&buf);
    game_mfile_close(&mf);
    palette_dtor(&scratch);
}

// ---- Hooks ----------------------------------------------------------------------------------------------------------

static const struct hook colortables_hooks[] = {
    UI_HOOK(0x422f20, compare_palettes, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xd8, 0x2b, 0x65, 0x00),  // ...; push -1; push handler
    UI_HOOK(0x423000, colortables_init_faction, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x00, 0x2c, 0x65, 0x00),
    UI_HOOK(0x423570, colortables_init, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),       // ...; mov eax, fs:[0]
};

struct hook_module colortables_module = {"colortables", colortables_hooks, UI_HOOK_COUNT(colortables_hooks), NULL, NULL, -1};
