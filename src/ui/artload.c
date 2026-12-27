// The game's art and resource loader: the functions (0x451030 to 0x455f0f) that, at the start and when a faction's art
// is needed again, read the picture sheets (interface.pcx, iface.pcx, the unit, icon, cursor and terrain sheets, each
// faction's own sheet), cut them into the sprites, textures and pattern Buffers every screen draws with, load the 3-D
// models of the unit renderer, apply the gamma, and read the text config's palette cycles and ocean offsets.
//
// Everything is loaded through the image Buffer at 0x798668 (whose own pixels the next load replaces; the help
// window's pictures use the same object) into objects at fixed addresses: the code is mostly a long list of
// rectangles. The drivers 0x455e80 (from the interface's set-up, 0x58f168) and 0x455eb0 (0x58f3dc) fix the order,
// which matters: a sheet's palette before the art cut with it, the faction colours read from PALETTE.PCX before the
// flags are coloured with them, the faction art pointer table after the sheets.
//
// Rebuilt as one module (`artload`, CHIRON_SKIP=artload gives it back) in the manner of the screens: no shadow
// checks (the loaders allocate from the game's heap and make GDI objects, which a check cannot rewind). The check
// is the scene artload.scene, whose `host art_hash` step hashes everything the loaders fill through the pixel
// pointers (src/engine/artstate.c), and the screens' scenes, which draw with it.
//
// The caption callback 0x4554c0 (0x455610 stores it at 0x9b33c0, but only windows built after that copy it, at +0xa0c,
// and none of the scenes tried, the Start Game dialogs, help, the New Tech window and the first turn, ever calls it) is
// hooked and checked by uirec.c's sweep against recorders of its Buffer calls.
// 0x453a20, the faction-art pointer table on its own, which nothing calls (0x455eb0 builds the table inline), is hooked in
// uirec.c and checked by its sweep. Left with the original's code: 0x455e50, which makes
// and unmakes a Buffer and nothing else, so no plant can show; and 0x455f10 and 0x456280 (help window, not ours).
// load_iface's loop over the windows that are up (0x7d3c40) is translated but never runs: the first driver is called
// only at the start (0x52aa39), before any of them exists.
//
// Not reproduced: the exception frames; the vector constructor iterators the original builds its local sprite arrays
// with are plain loops (constructed first to last, destroyed last to first, as they do). Two local sprite arrays are
// built and destroyed without being used, as in the original. Differences from OpenSMACX/Thinker: they have none of
// these bodies; the names are our own.
#include "artload.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/bufimg.h"
#include "../engine/bufobj.h"
#include "../engine/buffer.h"
#include "../engine/game.h"
#include "../engine/palette.h"
#include "../engine/sprite.h"
#include "../engine/text.h"
#include "../engine/texture.h"
#include "ui.h"

#define GAME_FN(type, addr) ((type)(uintptr_t)game_va(addr))
#define CDECL_FN(ret, addr, ...) GAME_FN(ret(*)(__VA_ARGS__), addr)
#define THIS_FN(ret, addr, ...) GAME_FN(ret(UI_THIS *)(__VA_ARGS__), addr)

// ---- Pure parts ------------------------------------------------------------------------------------------------

int artload_unit_row_count(int y) {
    if (y == 0xe9 || y == 0x4f || y == 0x136 || y == 0x183) return 7;
    if (y == 0x1d0) return 3;
    return 1;
}

int artload_pair_swap(int i) { return (i / 2) * 2 + (~i & 1); }

void artload_num_name(char *out, int i, const char *stem, const char *zero) {
    out[0] = 0;
    strcat(out, stem);
    if (i < 10) strcat(out, zero);
    char num[16];
    snprintf(num, sizeof(num), "%d", i);
    strcat(out, num);
}

void artload_fac_name(char *out, int i, const char *folder, const char *mark, const char *stem, const char *zero) {
    out[0] = 0;
    strcat(out, folder);
    if (i >= 34 && i <= 64) strcat(out, mark);
    strcat(out, stem);
    if (i < 10) strcat(out, zero);
    char num[16];
    snprintf(num, sizeof(num), "%d", i > 64 ? i - 31 : i);
    strcat(out, num);
}

void artload_ptr_table(uint32_t out[8 * 24], uint32_t sheet) {
    for (int f = 0; f < 8; f++)
        for (int i = 0; i < 24; i++) out[f * 24 + i] = sheet + (uint32_t)(f * 37 + i) * 0x2c;
}

void artload_hotspot(int (*px)(void *ctx, int x, int y), void *ctx, int x, int32_t *hx, int32_t *hy) {
    *hx = 0, *hy = 0;
    for (int i = 0; i < 32; i++)
        if (px(ctx, i + x, 0) == 5) *hx = i;
    for (int i = 0; i < 32; i++)
        if (px(ctx, x - 1, i + 1) == 5) *hy = i;
}

// ---- The game's objects ------------------------------------------------------------------------------------------

enum {
    IMAGE = 0x798668,       // the Buffer every sheet is loaded into
    NAME_BUF = 0x9b86a0,    // the name of the picture being loaded
    SCREEN_PALETTE = 0x94c590,
    GAMMA_PALETTE = 0x9523a0,
    GAMMA = 0x6846a8,       // the gamma, a float
    HUNDREDTH_F = 0x66c540, // 0.01f
    FACTION_DEFS = 0x946a50, FACTION_DEF_SIZE = 0x59c, FACTION_RULE_FLAGS = 0x508,
    FACTION_SHEET = 0x78e978, SHEET_SPRITES = 37,  // each faction's sprites, from its own sheet
    FACTION_PTRS = 0x76e590,                       // the pointer table to them
    COLOR_A = 0x68f9f0, COLOR_B = 0x68fa10, COLOR_C = 0x68fa30, COLOR_D = 0x68fa50,  // four colours per faction
    FLAGS = 0x78b778,       // 14 flag sprites per faction
    BOX_KEY = 0x696d14,     // the key colour of interface.pcx (a byte)
    CURSOR_OFF = 0x9bc494,  // set: no cursors loaded
};
enum { KEY = 0x109 };  // the key colour the sheets are cut with, after their marker colours 0x106 and 0x107 are made it

static struct game_buffer *image(void) { return game_at(IMAGE); }
static struct game_sprite *spr(uint32_t addr) { return game_at(addr); }
static struct game_texture *tex_at(uint32_t addr) { return game_at(addr); }
static int32_t *word(uint32_t addr) { return game_at(addr); }
static char *str(uint32_t addr) { return game_at(addr); }

static int load(uint32_t name) { return buffer_load_pcx(image(), str(name), NULL, 10, 0xec); }
static int px(int x, int y) { return buffer_get_pixel(image(), x, y); }
static void markers(void) {
    buffer_change_color(image(), 0x107, KEY);
    buffer_change_color(image(), 0x106, KEY);
}
// The usual cut: the sheet's two marker colours made the key, then the rectangle cut out with that key.
static void cut(uint32_t s, int x, int y, int w, int h) {
    markers();
    sprite_extract_2(spr(s), image(), KEY, x, y, w, h, NULL);
}
static void extract(struct game_sprite *s, int key, int x, int y, int w, int h) { sprite_extract_2(s, image(), key, x, y, w, h, NULL); }
static void tex(uint32_t t, int x, int y, int w, int h) { texture_extract_2(tex_at(t), image(), x, y, w, h, NULL); }

// ---- 0x453710: a faction's art ------------------------------------------------------------------------------------

// Loads the faction's sheet (its file name with .pcx, or faction.pcx when that fails) after its colour tables
// (0x423000, src/ui/colortables.c), reads its four colours off the sheet, and cuts its 37 sprites. Called for each faction at the start, by
// the rules reader and whenever a faction is set up.
static void UI_CDECL load_faction_art(int f) {
    CDECL_FN(int, 0x423000, int)(f);
    char *name = str(NAME_BUF);
    name[0] = 0;
    strcat(name, str(FACTION_DEFS + 4 + FACTION_DEF_SIZE * f));
    strcat(name, str(0x685000));
    if (buffer_load_pcx(image(), name, NULL, 10, 0xec)) load(0x685008);
    word(COLOR_A)[f] = px(4, 0x2e3);
    word(COLOR_B)[f] = px(4, 0x2eb);
    word(COLOR_C)[f] = px(4, 0x2f3);
    word(COLOR_D)[f] = px(4, 0x2fb);
    struct game_sprite *sheet = spr(FACTION_SHEET) + SHEET_SPRITES * f;
    // Two blocks of three rows of four (the base pictures by size), slots running down the columns; the rows of the
    // second block go on below the first's.
    int y = 1;
    for (int block = 0; block < 2; block++)
        for (int row = 0; row < 3; row++, y += 0x4c)
            for (int col = 0, x = 1; col < 4; col++, x += 0x65) extract(&sheet[block * 12 + row + 3 * col], 9, x, y, 0x64, 0x4b);
    for (int i = 0; i < 2; i++) extract(&sheet[24 + i], 9, 1, 0x1c9 + 0x49 * i, 0x56, 0x48);
    extract(&sheet[26], 9, 0x58, 0x1c9, 0x60, 0x73);
    extract(&sheet[27], 9, 0xb9, 0x1c9, 0x76, 0x90);
    extract(&sheet[28], 9, 0x130, 0x1c9, 0x83, 0x9d);
    extract(&sheet[29], 9, 0x1b4, 0x1c9, 0x41, 0x32);
    extract(&sheet[30], 9, 0x1f6, 0x1c9, 0xe9, 0x7c);
    extract(&sheet[31], 9, 0x213, 1, 0xa4, 0xc6);
    extract(&sheet[35], 9, 0x2bd, 1, 0x46, 0x46);
    extract(&sheet[36], 9, 0x2bd, 0x48, 0x46, 0x46);
    for (int i = 0, y2 = 1; y2 < 0x5b; i++, y2 += 0x1e) extract(&sheet[32 + i], 9, 0x304, y2, 0x25, 0x1d);
    buffer_close(image());
}

// ---- 0x453f70: the flags ------------------------------------------------------------------------------------------

// Cuts seven pairs of flag pictures from a sheet into the local sprites: the pair's two rows at y0 and y1.
static void cut_flags(struct game_sprite *tmp, int y0, int y1) {
    for (int i = 0, x = 1; i < 7; i++, x += 0x18) {
        markers();
        extract(&tmp[2 * i], KEY, x, y0, 0x17, 0x1e);
        markers();
        extract(&tmp[2 * i + 1], KEY, x, y1, 0x17, 0x1e);
    }
}
// Copies the 14 flag pictures to a faction's flag sprites, coloured with its colours A and B.
static void paint_flags(struct game_sprite *tmp, int f) {
    struct game_sprite *dst = spr(FLAGS) + 14 * f;
    for (int i = 0; i < 14; i++) {
        sprite_copy(&tmp[i], &dst[i]);
        sprite_change_color(&dst[i], 0x104, word(COLOR_A)[f]);
        sprite_change_color(&dst[i], 0x103, word(COLOR_B)[f]);
    }
}
// Every faction's flags from UNITS.PCX; then the alien factions' (rules flag 0x80) again from FLAGS.PCX. Also called
// on demand from outside (the game's set-up and load paths).
static void UI_CDECL load_flags(void) {
    struct game_sprite tmp[14];
    for (int i = 0; i < 14; i++) sprite_ctor(&tmp[i]);
    load(0x685024);
    cut_flags(tmp, 0x2bc, 0x2db);
    for (int f = 0; f < 8; f++) paint_flags(tmp, f);
    load(0x685030);
    cut_flags(tmp, 1, 0x20);
    for (int f = 0; f < 8; f++)
        if (*(uint8_t *)game_at(FACTION_DEFS + FACTION_DEF_SIZE * f + FACTION_RULE_FLAGS) & 0x80) paint_flags(tmp, f);
    buffer_close(image());
    for (int i = 13; i >= 0; i--) sprite_close(&tmp[i]);
}

// ---- 0x454270: the unit sheets ------------------------------------------------------------------------------------

// The offsets a unit picture is drawn at, read off its marker pixels (5 and 2) beside the picture: `rec` is the byte
// of the chassis table record (0x90 apart) the row writes, x and y the picture's corner.
static void unit_markers(uint8_t *rec, int x, int y) {
    rec[-8] = 0, rec[-0x10] = 0, rec[8] = 0, rec[0] = 0;
    rec[0x18] = 0x9d, rec[0x10] = 0x9d, rec[0x28] = 0x9d, rec[0x20] = 0x9d;
    for (int t = 0; t < 100; t++) {
        int xx = x + t;
        for (int yy = y - 2; yy <= y - 1; yy++) {
            px(xx, yy - 1);  // read and not used, as the original does
            if (px(xx, yy) == 5) rec[-0x10] = (uint8_t)t;
            if (px(xx, yy) == 2) rec[0] = (uint8_t)t;
        }
    }
    for (int t = 0; t < 0x4b; t++) {
        int yy = t + y;
        for (int xx = x - 2; xx <= x - 1; xx++) {
            if (px(xx, yy) == 5) rec[-8] = (uint8_t)t;
            if (px(xx, yy) == 2) rec[8] = (uint8_t)t;
        }
    }
}

static void UI_CDECL load_units(void) {
    struct game_sprite unused[2], tmp;
    for (int i = 0; i < 2; i++) sprite_ctor(&unused[i]);
    sprite_ctor(&tmp);
    // XI.PCX: 9 rows of 16 small unit pictures.
    buffer_load_pcx(image(), str(0x68503c), NULL, 0, 0x12);
    buffer_change_color(image(), 0xfd, 0xff);
    for (int row = 0, y = 2; row < 9; row++, y += 0x31)
        for (int i = 0, x = 2; i < 16; i++, x += 0x2d) extract(spr(0x7a9b30) + row * 16 + i, 0xff, x, y, 0x2b, 0x2f);
    // XF.PCX: four rows of eight pairs, each pair's second picture below its first.
    buffer_load_pcx(image(), str(0x685044), NULL, 0, 0x12);
    buffer_change_color(image(), 0xfd, 0xff);
    for (int row = 0, y = 2; row < 4; row++, y += 0x130) {
        uint32_t s = 0x7ab5c0 + 0x2c0 * row;
        for (int i = 0, x = 2; i < 8; i++, x += 0x66, s += 0x2c) {
            extract(spr(s - 0x160), 0xff, x, y, 0x64, 0x96);
            extract(spr(s), 0xff, x, y + 0x98, 0x64, 0x96);
        }
    }
    // PALETTE.PCX: the first faction's four colours (the original's loop over eight does only its first pass).
    load(0x68504c);
    word(COLOR_A)[0] = px(0x244, 0x17);
    word(COLOR_B)[0] = px(0x244, 0x1f);
    word(COLOR_C)[0] = px(0x244, 0x27);
    word(COLOR_D)[0] = px(0x244, 0x2f);
    // UNITS.PCX: ten rows of the chassis' pictures with the offsets they are drawn at, written into the chassis
    // table's records from 9 on. The last row's one picture lies elsewhere on the sheet.
    load(0x685058);
    int count = 0;
    for (int row = 0; row < 10; row++) {
        int y = 2 + 0x4d * row;
        uint8_t *rec = game_at(0x94a89e + 0x90 * row);
        uint32_t s = 0x778400 + 0x160 * row;
        count = artload_unit_row_count(y);
        for (int i = 0, x = 2; i < count; i++, x += 0x66, s += 0x2c) {
            int cx = x;
            if (row == 9) cx = 0x2cc, y = 0xe9;
            cut(s, cx, y, 0x64, 0x4b);
            unit_markers(rec + i, cx, y);
        }
    }
    // The same offsets of the chassis 0 to 8, from the column beside the sheet's right edge. The second marker's
    // byte follows the last row's picture count (one), as the original's does.
    for (int g = 0; g < 9; g++) {
        int y = 2 + 0x4d * g;
        uint8_t *a = game_at(0x94a37e + 0x90 * g), *b = game_at(0x94a386 + count + 0x90 * g);
        for (int t = 0; t < 100; t++)
            for (int yy = y - 1; yy <= y; yy++) {
                px(t + 0x396, yy - 1);  // read and not used
                if (px(t + 0x396, yy) == 5) *a = (uint8_t)t;
            }
        for (int t = 0; t < 0x4b; t++)
            for (int xx = 0x394; xx <= 0x395; xx++)
                if (px(xx, y + t + 1) == 5) *b = (uint8_t)t;
    }
    load_flags();
    buffer_close(image());
    buffer_close(image());
    sprite_close(&tmp);
    for (int i = 1; i >= 0; i--) sprite_close(&unused[i]);
}

// ---- 0x4547e0: the icon sheets ------------------------------------------------------------------------------------

static void UI_CDECL load_icons(void) {
    load(0x685064);  // NEWICONS.PCX
    for (int row = 0, y = 0xd; row < 4; row++, y += 0x17)
        for (int i = 0, x = 1; i < 4; i++, x += 0x17) cut(0x75b450 + 0x2c * (row * 4 + i), x, y, 0x16, 0x16);
    cut(0x78a520, 1, 0xae, 0x16, 0x16);
    for (int i = 0, y = 0xdc; i < 2; i++, y += 0x17) cut(0x75af10 + 0x2c * i, 1, y, 0x16, 0x16);
    for (int row = 0, y = 0x130; row < 4; row++, y += 0x29)
        for (int i = 0, x = 0xae; i < 8; i++, x += 0x29) cut(0x7a72a0 + 0x2c * (row * 8 + i), x, y, 0x28, 0x28);
    load(0x685074);  // TER1WRECK.PCX
    cut(0x791f98, 0x300, 0x94, 0x1c, 0x2a);
    load(0x685084);  // ICONS.PCX
    cut(0x776728, 1, 1, 0x64, 0x32);
    cut(0x75ad88, 0x2e, 0x12f, 0x21, 0x1e);
    for (int row = 0, y = 1; row < 4; row++, y += 0x19)
        for (int i = 0, x = 0x68; i < 3; i++, x += 0x19) cut(0x791d88 + 0x2c * (row * 3 + i), x, y, 0x18, 0x18);
    cut(0x79a5e8, 0x68, 0x65, 0x12, 0x12);
    for (int row = 0, y = 1; row < 4; row++, y += 0xb)
        for (int i = 0, x = 0xc0; i < 3; i++, x += 0xb) cut(0x78de30 + 0x2c * (row * 3 + i), x, y, 0xa, 0xa);
    cut(0x7796b0, 0xe1, 1, 0xa, 0xa);
    for (int i = 0, x = 0x140; i < 4; i++, x += 0x10) cut(0x75ae20 + 0x2c * i, x, 1, 0xf, 0xf);
    cut(0x75af68, 0x140, 0x14, 0x10, 0x10);
    cut(0x75af94, 0x151, 0x14, 0x10, 0x10);
    buffer_close(image());
}

// ---- 0x454d10: pictures loaded by name ----------------------------------------------------------------------------

// A sprite made one with a name only (its pixels are read when it is first drawn), its full size set.
static void named(uint32_t s, const char *name, int full_w, int full_h) {
    sprite_init(spr(s), name, 0, 0);
    spr(s)->full_w = full_w, spr(s)->full_h = full_h;
}
static void UI_CDECL load_named(void) {
    char *name = str(NAME_BUF);
    for (int i = 0; i < 89; i++) {  // techs\tech0NN
        artload_num_name(name, i, str(0x685090), str(0x68509c));
        named(0x759e28 + 0x2c * i, name, 0xd7, 0xd7);
    }
    for (int i = 0; i < 70; i++) {  // the base facilities and secret projects
        artload_fac_name(name, i, str(0x6850a0), str(0x6850a8), str(0x6850ac), str(0x6850b4));
        named(0x787200 + 0x2c * i, name, 0xd7, 0xd7);
    }
    for (int i = 0; i < 64; i++) {  // projs\proj0NN
        artload_num_name(name, i, str(0x6850b8), str(0x6850c4));
        named(0x759320 + 0x2c * i, name, 0xd7, 0xd7);
    }
    named(0x779200, str(0x6850c8), 0x60, 0x73);
    named(0x76dc30, str(0x6850d4), 0x60, 0x73);
    named(0x78a4a0, str(0x6850e0), 0x60, 0x73);
    named(0x787e70, str(0x6850ec), 0x60, 0x73);
    named(0x7ac000, str(0x6850fc), 0x60, 0x73);
    named(0x779570, str(0x68510c), 0x60, 0x73);
}

// ---- 0x454fc0: cursors, citizens --------------------------------------------------------------------------------

static int image_px(void *ctx, int x, int y) {
    (void)ctx;
    return px(x, y);
}
// A run of sprites cut from left to right: x goes on from where the last left it.
static int run(uint32_t s, int n, int x, int y, int w, int h, int step) {
    for (int i = 0; i < n; i++, x += step) cut(s + 0x2c * i, x, y, w, h);
    return x;
}
// Pairs of runs (each sprite's partner 0xb0 on): x goes along the pairs.
static int pairs(uint32_t s, int n, int x, int y, int w, int h, int step) {
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 2; k++, x += step) cut(s + 0x2c * i + 0xb0 * k, x, y, w, h);
    return x;
}
static void UI_CDECL load_cursors(void) {
    if (*word(CURSOR_OFF)) return;
    load(0x68511c);  // CURSOR.PCX
    for (int i = 0, x = 1; i < 12; i++, x += 0x21) {
        int32_t hx, hy;
        artload_hotspot(image_px, NULL, x, &hx, &hy);
        cut(0x93aa70 + 0x2c * i, x, 1, 0x20, 0x20);
        word(0x93aa10)[i] = hx;
        word(0x93aa40)[i] = hy;
    }
    load(0x685128);  // NEWICONS.PCX: the citizens
    int x = pairs(0x78cad0, 4, 1, 0x1f5, 0x26, 0x30, 0x27);
    run(0x7765c0, 7, x, 0x1f5, 0x26, 0x30, 0x27);
    x = pairs(0x776420, 4, 0x2c, 0x1ca, 0x1e, 0x26, 0x1f);
    run(0x779b78, 7, x, 0x1ca, 0x1e, 0x26, 0x1f);
    load(0x685138);  // ALIENCIT.PCX
    x = run(0x75b180, 4, 1, 1, 0x1e, 0x26, 0x1f);
    run(0x75b710, 7, x, 1, 0x1e, 0x26, 0x1f);
    x = run(0x7ad1b0, 4, 1, 0x29, 0x26, 0x30, 0x27);
    run(0x798cd0, 7, x, 0x29, 0x26, 0x30, 0x27);
    buffer_close(image());
}

// ---- 0x455400: the text config ----------------------------------------------------------------------------------

static char *text_get(void) { return CDECL_FN(char *, 0x5fd570, void)(); }
// The palette cycles (#cycling: the count, then a cycle's first entry less ten, its count and its speed per line), set
// on the screen palette and started; then the ocean offsets (#oceanoffsets: the lines that begin with a digit, a
// number each, at most 80).
static void UI_CDECL load_text_config(void) {
    if (game_text_open(str(0x685150), str(0x685148))) return;
    text_get();
    int n = game_text_item_number();
    void *pal = game_at(SCREEN_PALETTE);
    for (int i = 0; i < n; i++) {
        text_get();
        int first = game_text_item_number();
        int count = game_text_item_number();
        int speed = game_text_item_number();
        THIS_FN(int, 0x5fe700, void *, int, int, int, int)(pal, i, first + 10, count, speed);
        THIS_FN(int, 0x5fe8b0, void *, int)(pal, i);
    }
    if (game_text_open(str(0x685168), str(0x685158))) return;
    char *p = text_get();
    if (!p) return;
    for (int32_t *out = word(0x6861f0); out < word(0x686330);) {
        if (*p >= '0' && *p <= '9') *out++ = game_text_item_number();
        p = text_get();
        if (!p) break;
    }
}

// ---- 0x4554c0: the caption callback -----------------------------------------------------------------------------

// Draws a window's caption on its frame, in the window's title colours and font, left, right or centred by its style
// (0x10000 left, 0x40000 right), inside the frame less the corner sprites' margins. The world map's window has none.
// 0x455610 stores it at 0x9b33c0, where the windows' frame drawing calls it.
// (The Buffer calls go by the game's addresses, as the original makes them, so that uirec.c's recorders see them.)
static void UI_CDECL draw_caption(uint8_t *win, const char *text, struct game_buffer *b) {
    if (win == game_at(0x8e9f60) || !text) return;
    int32_t r[4] = {b->full[0], b->full[1], b->full[2], b->full[3]};
    r[2] -= 0x28;
    r[0] = r[0] + (*(struct game_sprite **)(win + 0x9dc))->left + 0x23;
    r[1] = r[1] + (*(struct game_sprite **)(win + 0x9e8))->top + 0xb;
    r[3] -= 0xc;
    int32_t *color = (int32_t *)(win + 0x104);
    ((void(UI_THIS *)(void *, int, int, int, int))game_at(0x5dacb0))(b, color[0], color[1], color[2], color[3]);
    ((void(UI_THIS *)(void *, void *, void *, void *, void *))game_at(0x5dac70))(b, *(void **)(win + 0xf8), NULL, NULL, NULL);
    ((void(UI_THIS *)(void *, int32_t *))game_at(0x5d8000))(b, r);
    uint32_t style = *(uint32_t *)(win + 0x98);
    int n = ((int(UI_CDECL *)(const char *))game_at(0x6453e0))(text);
    uint32_t write = style & 0x10000 ? 0x5dcf40 : style & 0x40000 ? 0x5dd450 : 0x5dd130;
    ((void(UI_THIS *)(void *, const char *, int32_t *, int))game_at(write))(b, text, r, n);
    ((void(UI_THIS *)(void *, int32_t *))game_at(0x5d8000))(b, b->full);
}

static void UI_CDECL load_interface(void);

// ---- 0x455610: iface.pcx --------------------------------------------------------------------------------------------

static void set_word(uint32_t addr, uint32_t value) { *(uint32_t *)game_at(addr) = value; }
static uint32_t va(uint32_t addr) { return (uint32_t)(uintptr_t)game_at(addr); }

// The window frame's pictures, the frame tables built from them, the windows' caption font and layout, the small
// buttons; then interface.pcx (0x453a70).
static void UI_CDECL load_iface(int unused) {
    (void)unused;
    set_word(0x9b33c0, va(0x4554c0));
    load(0x685170);
    for (int i = 0, y = 2; i < 10; i++, y += 0xb) word(0x68a5a0)[i] = px(0x3a3, y);
    buffer_change_color(image(), 0x108, KEY);
    cut(0x78dd50, 0x223, 0x26, 0x4d, 0x42);
    cut(0x789bc8, 0x296, 0x26, 0x3d, 0x42);
    cut(0x776580, 0x223, 0x90, 0x4d, 0x29);
    cut(0x7abfd0, 0x296, 0x90, 0x3d, 0x29);
    cut(0x78e070, 0x271, 0x26, 0x24, 0x42);
    cut(0x78a550, 0x271, 0x90, 0x24, 0x29);
    cut(0x787f88, 0x223, 0x69, 0x4d, 0x26);
    cut(0x78a2d0, 0x296, 0x69, 0x3d, 0x26);
    cut(0x75b150, 0x223, 0xc3, 0x23, 0x1f);
    cut(0x789bf8, 0x247, 0xc3, 0x30, 0x1f);
    cut(0x7ad180, 0x278, 0xc3, 0x24, 0x1f);
    // The default frame (0x5d6a50 copies it to the frame globals; 0x5d6f50 hands it to every open framed window).
    uint32_t frame[11] = {va(0x78dd50), va(0x789bc8), va(0x776580), va(0x7abfd0), va(0x78e070), va(0x787f88),
                          va(0x78a2d0), va(0x78a550), va(0x789bf8), va(0x75b150), va(0x7ad180)};
    CDECL_FN(void, 0x5d6a50, uint32_t *)(frame);
    CDECL_FN(void, 0x5d6f50, void)();
    // Three tables of frame sprites (the 27 cut below, three to a button, at 0x77a5c8), with their blank slots.
    set_word(0x9b8d40, va(0x77a8e0)), set_word(0x9b8d44, va(0x77a964)), set_word(0x9b8d48, va(0x77a9e8));
    set_word(0x9b8d4c, va(0x77a938)), set_word(0x9b8d50, va(0x77a9bc)), set_word(0x9b8d54, va(0x77aa40));
    set_word(0x9b8d28, va(0x77a90c)), set_word(0x9b8d2c, va(0x77a990)), set_word(0x9b8d30, va(0x77aa14));
    set_word(0x9bc128, va(0x77a8e0)), set_word(0x9bc14c, va(0x77a9e8)), set_word(0x9bc120, va(0x77a90c));
    set_word(0x9bc144, va(0x77aa14)), set_word(0x9bc12c, va(0x77a938)), set_word(0x9bc150, va(0x77aa40));
    static const uint32_t zero_a[] = {0x9bc130, 0x9bc154, 0x9bc134, 0x9bc158, 0x9bc124, 0x9bc148,
                                      0x9bc118, 0x9bc13c, 0x9bc11c, 0x9bc140, 0x9bc138, 0x9bc15c};
    for (size_t i = 0; i < sizeof(zero_a) / sizeof(zero_a[0]); i++) set_word(zero_a[i], 0);
    set_word(0x9b8e74, va(0x77a8e0)), set_word(0x9b8e78, va(0x77a964)), set_word(0x9b8e7c, va(0x77a9e8));
    set_word(0x9b8e5c, va(0x77a90c)), set_word(0x9b8e88, va(0x77aa40)), set_word(0x9b8e64, va(0x77aa14));
    set_word(0x9b8e80, va(0x77a938));
    // Sizes taken from the pictures (fields of sprites and of the window caption fonts at 0x6a71ac on).
    set_word(0x79a5e4, *word(0x7acff4) + *word(0x7ad004));
    set_word(0x7acd2c, *word(0x79a660) + *word(0x79a670));
    set_word(0x76dc90, *word(0x7a792c) - *word(0x7a7934));
    set_word(0x75ade8, *word(0x78e084) + *word(0x78e094));
    set_word(0x759e20, *word(0x787f98) + *word(0x787fa8));
    set_word(0x779644, *word(0x78a56c) - *word(0x78a574));
    set_word(0x791d60, *word(0x6a7264) + *word(0x6a7274));
    set_word(0x7acf04, *word(0x6a71ac) - *word(0x6a71b4));
    uint32_t a = *word(0x6a73e0) + *word(0x6a73f0), c = *word(0x6a735c) - *word(0x6a7364);
    set_word(0x9b8e60, va(0x77a990)), set_word(0x9b8e84, va(0x77a9bc));
    static const uint32_t zero_b[] = {0x9b8e8c, 0x9b8e90, 0x9b8e94, 0x9b8e98, 0x9b8e9c, 0x9b8ea0, 0x9b8e68, 0x9b8e6c, 0x9b8e70,
                                      0x9b8e44, 0x9b8e48, 0x9b8e4c, 0x9b8e50, 0x9b8e54, 0x9b8e58, 0x9b8ea4, 0x9b8ea8, 0x9b8eac};
    for (size_t i = 0; i < sizeof(zero_b) / sizeof(zero_b[0]); i++) set_word(zero_b[i], 0);
    set_word(0x76dc8c, 0x2d);
    set_word(0x78dd7c, 10);
    set_word(0x78a30c, 10);
    set_word(0x77970c, a);
    set_word(0x7ace78, c);
    // The windows that are up (seven at 0x7d3c40) take the caption font and are measured and laid out again.
    for (uint32_t p = 0x7d3c40; p < 0x7d3c5c; p += 4) {
        uint8_t *w = (uint8_t *)(uintptr_t)*word(p);
        if (!w || !*(int32_t *)(w + 0x1dd74)) continue;
        uint8_t *win = w + (*(int32_t **)w)[1];
        *(uint32_t *)(win + 0x9d4) = va(0x779240);
        THIS_FN(void, 0x5d7030, void *)(win);
        UI_VCALL(void(UI_THIS *)(void *, int, int), win, 0x10c, 0, -1);
    }
    *word(0x696d48) = *word(0x759e20);
    *word(0x696d38) = *word(0x75ade8);
    buffer_load_pcx(image(), str(0x68517c), NULL, 10, 0xec);
    // The 27 frame sprites: nine groups of three (left, middle, right), the groups 0x84 apart.
    for (int k = 0, y = 1; k < 9; k++, y += 0x15) {
        uint32_t s = 0x77a5c8 + 0x84 * (uint32_t)k;
        cut(s, 0x40, y, 3, 0x14);
        cut(s + 0x2c, 0x44, y, 0x43, 0x14);
        cut(s + 0x58, 0x88, y, 3, 0x14);
    }
    for (int i = 0, y = 1; i < 3; i++, y += 0x13) cut(0x7794d8 + 0x2c * i, 0xe3, y, 0x12, 0x12);
    buffer_close(image());
    load_interface();
}

// ---- 0x453a70: interface.pcx ------------------------------------------------------------------------------------------

static void box_cut(uint32_t s, int x, int y, int w, int h) { extract(spr(s), *(uint8_t *)game_at(BOX_KEY), x, y, w, h); }

// The buttons and markers of the interface sheet, cut with its own key colour; the 51 box frames (17 rows of three):
// each a sprite per corner and edge, a pattern Buffer from the frame's middle (dropped when its corner pixel is the
// key, 9) and the frame record (0x78d528) pointing to them; more buttons and a pattern Buffer.
static void UI_CDECL load_interface(void) {
    load(0x685014);
    box_cut(0x7ac040, 0xf7, 0x47, 0xf, 0x13);
    box_cut(0x7ac06c, 0x107, 0x47, 0xf, 0x13);
    box_cut(0x7f67c8, 0x267, 0x212, 0x10, 0xf);
    for (int i = 0, x = 0x216; i < 3; i++, x += 8) box_cut(0x788038 + 0x2c * i, x, 0x219, 7, 0xd);
    struct game_box_frame *frame = game_at(0x78d528);
    struct game_buffer *fill = game_at(0x75c218);
    int k = 0;
    for (int row = 0, y = 0xe5; row < 17; row++, y += 0x27)
        for (int x = 0x21; x < 0x96; x += 0x27, k++) {
            uint32_t o = 0x2c * (uint32_t)k;
            box_cut(0x7ac290 + o, x - 0x20, y, 6, 6);
            box_cut(0x76dc98 + o, x, y, 6, 6);
            box_cut(0x78ae58 + o, x - 0x20, y + 0x20, 6, 6);
            box_cut(0x78cc60 + o, x, y + 0x20, 6, 6);
            box_cut(0x779cb0 + o, x - 0x19, y, 0x18, 6);
            box_cut(0x7a6978 + o, x - 0x19, y + 0x20, 0x18, 6);
            box_cut(0x78e0a0 + o, x - 0x20, y + 7, 6, 0x18);
            box_cut(0x75b950 + o, x, y + 7, 6, 0x18);
            buffer_init(&fill[k], 0x18, 0x18, 0, NULL);
            buffer_copy_full(image(), &fill[k], x - 0x19, y + 7, 0, 0, 0x18, 0x18);
            struct game_box_frame *f = &frame[k];
            f->top_left = spr(0x7ac290 + o), f->top_right = spr(0x76dc98 + o);
            f->bottom_left = spr(0x78ae58 + o), f->bottom_right = spr(0x78cc60 + o);
            f->top = spr(0x779cb0 + o), f->bottom = spr(0x7a6978 + o);
            f->left = spr(0x78e0a0 + o), f->right = spr(0x75b950 + o);
            if (buffer_get_pixel(&fill[k], 0, 0) == 9) {
                f->fill = NULL;
                buffer_close(&fill[k]);
            } else
                f->fill = &fill[k];
            f->fill_key = 7;
        }
    box_cut(0x7921e8, 0x128, 0x2c7, 0x3d, 0x2c);
    box_cut(0x7793f0, 0x166, 0x2c7, 0x3d, 0x2c);
    box_cut(0x779478, 0x1a4, 0x2c7, 0x3d, 0x2c);
    box_cut(0x7acfb0, 0x128, 0x2f4, 0x3d, 0x2c);
    box_cut(0x75b058, 0x1a4, 0x2f4, 0x3d, 0x2c);
    box_cut(0x7ac1c0, 0x128, 0x321, 0x3d, 0x2c);
    box_cut(0x7871d0, 0x166, 0x321, 0x3d, 0x2c);
    box_cut(0x7ab400, 0x1a4, 0x321, 0x3d, 0x2c);
    struct game_buffer *pattern = game_at(0x77aa70);
    buffer_init(pattern, 0x3d, 0x2c, 0, NULL);
    buffer_copy_full(image(), pattern, 0x166, 0x2f4, 0, 0, 0x3d, 0x2c);
    for (int i = 0, x = 0x8c; x < 0xa4; i++, x += 8) box_cut(0x75afd0 + 0x2c * i, x, 0x25, 7, 0xd);
    for (int row = 0, x = 0x187; row < 2; row++, x += 0x1d)
        for (int i = 0, y = 0x236; i < 3; i++, y += 0x23) box_cut(0x822610 + 0x2c * (row * 3 + i), x, y, 0x1c, 0x22);
    buffer_close(image());
}

// ---- 0x451c50: the terrain textures ---------------------------------------------------------------------------------

// A block of textures cut row by row: n of them, per_row to a row, from (x0, y) on, 0x39 apart both ways.
static void tex_rows(uint32_t t, int n, int per_row, int x0, int y) {
    for (int i = 0; i < n; y += 0x39)
        for (int j = 0, x = x0; j < per_row; j++, i++, x += 0x39) tex(t + 0x70 * (uint32_t)i, x, y, 0x38, 0x38);
}
// Four rows of four with the last left out.
static void tex_15(uint32_t t, int x0, int y) {
    for (int i = 0; i < 4; i++, y += 0x39)
        for (int j = 0, x = x0; j < 4; j++, x += 0x39) {
            if (i == 3 && j == 3) break;
            tex(t + 0x70 * (uint32_t)(4 * i + j), x, y, 0x38, 0x38);
        }
}
// A colour table that maps the given colours (plus ten) to their positions, everything else to 0.
static void position_table(uint8_t table[256], const uint8_t *colors, int n) {
    memset(table, 0, 256);
    for (int i = 0; i < n; i++) table[(uint8_t)(colors[i] + 10)] = (uint8_t)i;
}

// TEXTURE.PCX's terrain textures; RAINFALL.PCX's pictures, two of them drawn through colour tables into textures;
// glow.pcx, TER1WRECK.PCX and TER1.PCX's pictures (the map's features, bases, fungus, rivers and so on).
static void UI_CDECL load_textures(void) {
    struct game_sprite unused[4], tmp[4];
    for (int i = 0; i < 4; i++) sprite_ctor(&unused[i]);
    for (int i = 0; i < 4; i++) sprite_ctor(&tmp[i]);
    struct game_buffer buf;
    buffer_ctor(&buf);
    *word(0x9bb548) = 9;
    load(0x684fbc);  // TEXTURE.PCX
    buffer_init(&buf, 0x1c, 0x1c, 0, NULL);
    tex(0x787fb8, 1, 0x23b, 0x38, 0x38);
    tex(0x75b858, 0x3a, 0x23b, 0x38, 0x38);
    for (int o = 0, x = 1; o < 2; o++)
        for (int i = 0; i < 2; i++, x += 0x39) tex(0x76e9e0 + 0x70 * o + 0xe0 * i, x, 1, 0x38, 0x38);
    for (int i = 0; i < 2; i++) tex(0x7a7820 + 0x70 * i, 0x118, 0x4f + 0x39 * i, 0x38, 0x38);
    tex(0x799e48, 1, 0x3a, 0x38, 0x38);
    tex_rows(0x799eb8, 16, 4, 1, 0x73);
    tex_rows(0x799738, 16, 4, 1, 0x157);
    tex_15(0x789c28, 0x20e, 0x103);
    tex(0x7ac220, 0xe5, 1, 0x38, 0x38);
    tex_rows(0x7797f8, 8, 4, 0x300, 0xf);
    tex_rows(0x792218, 9, 3, 0x307, 0x18b);
    tex_rows(0x798e08, 9, 3, 0x307, 0x236);
    tex_rows(0x7a7aa0, 16, 4, 0x118, 0x103);
    for (int i = 0, x = 1; i < 3; i++, x += 0x39) tex(0x78a340 + 0x70 * i, x, 0x274, 0x38, 0x38);
    for (int i = 0, x = 1; i < 3; i++, x += 0x39) tex(0x788100 + 0x70 * i, x, 0x2ad, 0x38, 0x38);
    tex_15(0x776a80, 0x118, 0x204);
    tex_15(0x777110, 0x1fc, 0x204);
    tex_rows(0x799238, 9, 3, 0x307, 0xdb);
    tex_rows(0x78a758, 16, 4, 0x20e, 6);
    load(0x684fc8);  // RAINFALL.PCX
    cut(0x7acbb8, 1, 0x34, 0x64, 0x64);
    extract(&tmp[0], KEY, 2, 0x14d, 0x71, 0x38);
    uint8_t *shade = game_at(0x787e54);
    for (int y = 0x158; y < 0x18b; y += 0x11)
        for (int x = 0x82; x < 0xba; x += 0xe) *shade++ = (uint8_t)px(x, y);
    // The rainfall picture drawn through a table of the 53 colours at 0x6846f8, into two textures.
    uint8_t table[256];
    position_table(table, game_at(0x6846f8), 0x35);
    buffer_init(&buf, 0xaa, 0x3c, 0, NULL);
    sprite_draw_4(&tmp[0], &buf, tmp[0].key, 0, 0, table);
    texture_extract_2(tex_at(0x76e8a0), &buf, 0, 0, 0x38, 0x38, NULL);
    texture_extract_2(tex_at(0x76e910), &buf, 0x39, 0, 0x38, 0x38, NULL);
    // Another picture through a table of nine colours, into one texture.
    extract(&tmp[0], KEY, 2, 0xfe, 0x3c, 0x3c);
    static const uint8_t nine[9] = {0xd3, 0xd0, 0x29, 0x8f, 0x74, 0x97, 0xce, 0x5f, 0xc0};
    position_table(table, nine, 9);
    buffer_fill_all(&buf, 9);
    sprite_draw_4(&tmp[0], &buf, tmp[0].key, 0, 0, table);
    texture_extract_2(tex_at(0x78dd80), &buf, 0, 0, 0x3c, 0x3c, NULL);
    buffer_load_pcx(image(), str(0x684fd8), NULL, 0, 0x100);  // glow.pcx
    cut(0x779770, 0x1, 0x1, 0x64, 0x3e);
    cut(0x77979c, 0x66, 0x1, 0x64, 0x3e);
    load(0x684fe4);  // TER1WRECK.PCX
    cut(0x776994, 0x1a, 0x15, 0x64, 0x3e);
    cut(0x776910, 0x7f, 0x15, 0x64, 0x3e);
    cut(0x7769c0, 0xe4, 0x15, 0x64, 0x3e);
    cut(0x776860, 0x1a, 0x54, 0x64, 0x3e);
    cut(0x77688c, 0x7f, 0x54, 0x64, 0x3e);
    cut(0x7768b8, 0xe4, 0x54, 0x64, 0x3e);
    cut(0x776834, 0x1a, 0x93, 0x64, 0x3e);
    cut(0x776758, 0x7f, 0x93, 0x64, 0x3e);
    cut(0x776784, 0xe4, 0x93, 0x64, 0x3e);
    cut(0x776808, 0x1a, 0xd2, 0x64, 0x3e);
    cut(0x7767dc, 0x7f, 0xd2, 0x64, 0x3e);
    cut(0x7767b0, 0xe4, 0xd2, 0x64, 0x3e);
    cut(0x776968, 0x1a, 0x111, 0x64, 0x3e);
    cut(0x7768e4, 0x7f, 0x111, 0x64, 0x3e);
    cut(0x77693c, 0xe4, 0x111, 0x64, 0x3e);
    cut(0x799658, 0x149, 0x93, 0x64, 0x3e);
    cut(0x799684, 0x1ae, 0x93, 0x64, 0x3e);
    cut(0x7996b0, 0x149, 0xd2, 0x64, 0x3e);
    cut(0x7996dc, 0x1ae, 0xd2, 0x64, 0x3e);
    cut(0x7ace4c, 0x149, 0x15, 0x64, 0x3e);
    cut(0x7acd70, 0x1ae, 0x15, 0x64, 0x3e);
    cut(0x7acd9c, 0x213, 0x15, 0x64, 0x3e);
    cut(0x7ace20, 0x149, 0x54, 0x64, 0x3e);
    cut(0x7acdf4, 0x1ae, 0x54, 0x64, 0x3e);
    cut(0x7acdc8, 0x213, 0x54, 0x64, 0x3e);
    load(0x684ff4);  // TER1.PCX
    buffer_init(&buf, 0x64, 0x3e, 0, NULL);
    for (int i = 0, x = 1; i < 3; i++, x += 0x65) {
        cut(0x791c58 + 0x58 * i, x, 0x1bf, 0x64, 0x3e);
        cut(0x791c84 + 0x58 * i, x, 0x243, 0x64, 0x3e);
    }
    for (int i = 0, x = 1; i < 3; i++, x += 0x65) {
        cut(0x7a99a0 + 0x84 * i, x, 0x1fe, 0x64, 0x3e);
        cut(0x7a99cc + 0x84 * i, x, 0x282, 0x64, 0x3e);
        cut(0x7a99f8 + 0x84 * i, x, 0x2c1, 0x64, 0x3e);
    }
    cut(0x77944c, 0x1fa, 0x1, 0x64, 0x3e);
    cut(0x776a50, 0x25f, 0x40, 0x64, 0x3e);
    cut(0x789b68, 0x1fa, 0x40, 0x64, 0x3e);
    cut(0x7991f8, 0x25f, 0x7f, 0x64, 0x3e);
    cut(0x78a5b0, 0x1fa, 0x7f, 0x64, 0x3e);
    cut(0x798c40, 0x1fa, 0xbe, 0x64, 0x3e);
    cut(0x7a6860, 0x25f, 0xbe, 0x64, 0x3e);
    cut(0x7ad010, 0x1fa, 0x13c, 0x64, 0x3e);
    cut(0x7acc60, 0x25f, 0x13c, 0x64, 0x3e);
    cut(0x7a6830, 0x2c4, 0x13c, 0x64, 0x3e);
    for (int i = 0, y = 0x1c5; i < 5; i++, y += 0x3f) {
        cut(0x7792b0 + 0x2c * i, 0x26c, y, 0x64, 0x3e);
        cut(0x79a710 + 0x2c * i, 0x336, y, 0x64, 0x3e);
        cut(0x791fc8 + 0x2c * i, 0x39b, y, 0x64, 0x3e);
    }
    cut(0x779390, 0x1fa, 0xfd, 0x64, 0x3e);
    cut(0x7abf60, 0x25f, 0xfd, 0x64, 0x3e);
    cut(0x78dd20, 0x2c4, 0xfd, 0x64, 0x3e);
    cut(0x7acb88, 0x2c4, 0xbe, 0x64, 0x3e);
    cut(0x78a700, 0x336, 0xfd, 0x64, 0x3e);
    cut(0x78a72c, 0x336, 0xbe, 0x64, 0x3e);
    cut(0x7ac11c, 0x1de, 0x278, 0x64, 0x3e);
    cut(0x7ac0f0, 0x1de, 0x2b7, 0x64, 0x3e);
    cut(0x7ac148, 0x243, 0x278, 0x64, 0x3e);
    cut(0x7ac098, 0x243, 0x2b7, 0x64, 0x3e);
    cut(0x7ac174, 0x2a8, 0x278, 0x64, 0x3e);
    cut(0x7ac0c4, 0x2a8, 0x2b7, 0x64, 0x3e);
    for (int i = 0, y = 0xfd; i < 3; i++, y += 0x3f) {
        uint32_t s = 0x75b230 + 0xb0 * i;
        cut(s + 0x58, 1, y, 0x64, 0x3e);
        cut(s + 0x84, 0x66, y, 0x64, 0x3e);
        cut(s, 0xcb, y, 0x64, 0x3e);
        cut(s + 0x2c, 0x130, y, 0x64, 0x3e);
    }
    for (int i = 0, x = 0x1a2; i < 6; i++, x += 0x65) cut(0x77aff8 + 0x2c * artload_pair_swap(i), x, 0x17b, 0x64, 0x3e);
    cut(0x75b098, 0x130, 1, 0x64, 0x3e);
    buffer_close(image());
    buffer_dtor(&buf);
    for (int i = 3; i >= 0; i--) sprite_close(&tmp[i]);
    for (int i = 3; i >= 0; i--) sprite_close(&unused[i]);
}

// ---- 0x451030: the 3-D models -----------------------------------------------------------------------------------------

// Each model object (three words: a flag, the file while it is open, the model) and the name of its .cvr file; an
// object of 0 is a model loaded into a local object for a vector between two of its points (out; the local model let
// go after it when `close` is set, or replaced by the next load).
static const struct {
    uint32_t obj, name, out, close;
} models[] = {
    {0x7acca0, 0x684974}, {0x79a6a0, 0x68497c}, {0x787e48, 0x684984}, {0x799228, 0x68498c}, {0x7acc90, 0x684994},
    {0x77a578, 0x68499c}, {0x79a6b0, 0x6849a8}, {0x7765b0, 0x6849b0}, {0x78a5e0, 0x6849b8}, {0x78a300, 0x6849c0},
    {0x7ac030, 0x6849c8}, {0x7accc0, 0x6849d4}, {0x7a7900, 0x6849e4}, {0x7acc10, 0x6849f0}, {0x788028, 0x6849fc},
    {0x7ad130, 0x684a08}, {0x799e38, 0x684a1c}, {0x7792a0, 0x684a2c}, {0x75aef0, 0x684a3c}, {0x7ad040, 0x684a4c},
    {0x75afc0, 0x684a58}, {0x779288, 0x684a68}, {0x779294, 0x684a78}, {0x78a610, 0x684a84}, {0x78a61c, 0x684a90},
    {0x78a628, 0x684a9c}, {0x78a634, 0x684aa8}, {0x789a50, 0x684ab4}, {0x78a510, 0x684abc}, {0x79a640, 0x684ac8},
    {0x7871c0, 0x684ad4}, {0x79a700, 0x684ae0}, {0x7ab3f0, 0x684af0}, {0x7795a0, 0x684b00}, {0x799628, 0x684b10},
    {0x799634, 0x684b1c}, {0x799640, 0x684b28}, {0x79964c, 0x684b34}, {0x7791d0, 0x684b40}, {0x7791dc, 0x684b4c},
    {0x78a500, 0x684b58}, {0x7592d0, 0x684b64}, {0x75af00, 0x684b6c}, {0x78a490, 0x684b74}, {0x7accb0, 0x684b80},
    {0x7ad120, 0x684b8c}, {0x779230, 0x684b98}, {0x78e968, 0x684ba0}, {0x75aed0, 0x684ba8}, {0x76ebe0, 0x684bb4},
    {0x75b848, 0x684bc0}, {0x7ad0e0, 0x684bcc}, {0x76e560, 0x684bd8}, {0x76e56c, 0x684be4}, {0x76e578, 0x684bf0},
    {0x76e584, 0x684bfc}, {0x779560, 0x684c08}, {0x75adb8, 0x684c10}, {0x75adc4, 0x684c1c}, {0x75add0, 0x684c28},
    {0x75addc, 0x684c34}, {0x78b740, 0x684c40}, {0x77a5b8, 0x684c48}, {0x78b720, 0x684c54}, {0x787100, 0x684c60},
    {0x78710c, 0x684c6c}, {0x787118, 0x684c78}, {0x787124, 0x684c84}, {0x787130, 0x684c90}, {0x78713c, 0x684c9c},
    {0x787148, 0x684ca8}, {0x787154, 0x684cb4}, {0x787160, 0x684cc0}, {0x78716c, 0x684ccc}, {0x787178, 0x684cd8},
    {0x787184, 0x684ce4}, {0x78719c, 0x684cf0}, {0x7871a8, 0x684cfc}, {0x79a6f0, 0x684d08}, {0x78a600, 0x684d10},
    {0x787e60, 0x684d1c}, {0x7880c0, 0x684d24}, {0x7abfc0, 0x684d2c}, {0, 0x684d34, 0x7ac1b0, 1}, {0x7acd60, 0x684d44},
    {0x76ebd0, 0x684d50}, {0, 0x684d5c, 0x79a618, 1}, {0x7796a0, 0x684d68}, {0x75ad78, 0x684d74}, {0x7ad170, 0x684d7c},
    {0x789b58, 0x684d84}, {0x7a6820, 0x684d90}, {0x779270, 0x684d98}, {0x77927c, 0x684da4}, {0x7a7290, 0x684db0},
    {0x7a7280, 0x684dbc}, {0x779608, 0x684dc8}, {0x78a640, 0x684dd4}, {0x779648, 0x684de0}, {0x779654, 0x684dec},
    {0x759310, 0x684df8}, {0x78b750, 0x684e04}, {0x78b75c, 0x684e10}, {0, 0x684e1c, 0x798c30, 0}, {0, 0x684e34, 0x789b48, 0},
    {0x7acc50, 0x684e50}, {0x7a7240, 0x684e58}, {0x798bf0, 0x684e60}, {0x7795b0, 0x684e6c}, {0x78a2b8, 0x684e78},
    {0x78a2c4, 0x684e84}, {0x75aee0, 0x684e90}, {0x75b440, 0x684e98}, {0x78cab8, 0x684ea4}, {0x78cac4, 0x684eb0},
    {0x75b088, 0x684ebc}, {0x79a680, 0x684ec8}, {0x7acfa0, 0x684ed0}, {0x79a628, 0x684edc}, {0x79a634, 0x684ee8},
    {0x76e890, 0x684ef4}, {0x78b730, 0x684f00}, {0x78de20, 0x684f0c}, {0x7ac1a0, 0x684f18}, {0x76e9b0, 0x684f24},
    {0x76e9bc, 0x684f30}, {0x76e9c8, 0x684f3c}, {0x76e9d4, 0x684f48}, {0x791d78, 0x684f54}, {0x78a5f0, 0x684f5c},
    {0x79a690, 0x684f68}, {0x7791c0, 0x684f70}, {0x779660, 0x684f78},
};

// The difference of a model's first and second point (when it is one of kind 2), or zero for a model not loaded.
static void model_vector(uint32_t *m, float *out) {
    uint8_t *model = (uint8_t *)(uintptr_t)m[2];
    if (!model) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    if (*(int32_t *)(model + 0x20) != 2) return;
    float *p = *(float **)(*(uint8_t **)(model + 0x30) + 4);
    game_vec_sub(p + 3, p, out);
}

// The model system reset, the slope tables built (0x4c1d10), the models loaded; the light direction from the text config
// (#VEH_LIGHT_DIR_MAP, three numbers, normalised); a shade table of 24 rows of 256 bytes, row r all r.
static void UI_CDECL load_models(void) {
    uint32_t local[3];
    THIS_FN(void, 0x616bc0, void *)(local);
    game_model_reset(game_at(0x8cc828));
    CDECL_FN(void, 0x4c1d10, void)();
    for (size_t i = 0; i < sizeof(models) / sizeof(models[0]); i++) {
        if (models[i].obj) {
            THIS_FN(int, 0x616bd0, void *, const char *)(game_at(models[i].obj), str(models[i].name));
            continue;
        }
        THIS_FN(int, 0x616bd0, void *, const char *)(local, str(models[i].name));
        model_vector(local, game_at(models[i].out));
        if (models[i].close) THIS_FN(void, 0x616c60, void *)(local);
    }
    if (!game_text_open(str(0x684f94), str(0x684f80))) {
        text_get();
        float *light = game_at(0x687ad8);
        light[0] = (float)game_text_item_number();
        light[1] = (float)game_text_item_number();
        light[2] = (float)game_text_item_number();
        game_vec_normalize(light, light);
    }
    uint8_t *shades = game_at(0x7a81a0);
    for (int r = 0; r < 24; r++) memset(shades + 0x100 * r, r, 0x100);
    THIS_FN(void, 0x616c60, void *)(local);
}

// ---- 0x451a10: the gamma ----------------------------------------------------------------------------------------------

enum { NUMDLG_SIZE = 0x5200 };
// The gamma from the preferences (a hundredth of the number kept), PALETTE.PCX's palette loaded as the screen's and
// copied, and the gamma applied to it by the number dialog without showing it (its flag set).
static void UI_CDECL load_gamma(void) {
    struct game_buffer b;
    uint8_t numdlg[NUMDLG_SIZE] __attribute__((aligned(16)));
    buffer_ctor(&b);
    game_numdlg_ctor(numdlg);
    int pref = game_prefs_get_2(str(0x684f9c), 100, 0);
    *(float *)game_at(GAMMA) = (float)pref * *(float *)game_at(HUNDREDTH_F);
    buffer_load_pcx(&b, str(0x684fb0), game_at(SCREEN_PALETTE), 10, 0xec);
    palette_assign(game_at(GAMMA_PALETTE), game_at(SCREEN_PALETTE));
    game_numdlg_run(numdlg, game_at(SCREEN_PALETTE), *(float *)game_at(GAMMA), 1);
    game_numdlg_dtor(numdlg);
    buffer_dtor(&b);
}

// ---- The drivers ----------------------------------------------------------------------------------------------------

// The faction-art pointer table (0x76e590). 0x453a20 builds it alone and is never called (uirec.c's); 0x455eb0
// builds it inline.
static void faction_ptrs(void) { artload_ptr_table(game_at(FACTION_PTRS), va(FACTION_SHEET)); }

// The first part (0x58f168): gamma, named pictures, iface.pcx and interface.pcx, models, the colour tables (0x423570,
// src/ui/colortables.c, called by its address so that CHIRON_SKIP=colortables gives it back), the text config.
static void UI_CDECL load_art_1(void) {
    load_gamma();
    load_named();
    load_iface(0);
    load_models();
    CDECL_FN(void, 0x455e50, void)();  // a Buffer made and unmade, nothing else (left unhooked)
    CDECL_FN(void, 0x423570, void)();
    load_text_config();
}
// The second part (0x58f3dc): units and flags, textures, the faction-art pointers, icons, cursors.
static void UI_CDECL load_art_2(void) {
    load_units();
    load_textures();
    faction_ptrs();
    load_icons();
    load_cursors();
}

// ---- Hooks ----------------------------------------------------------------------------------------------------------

#define SEH(h1, h2) 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, h1, h2, 0x65, 0x00  // push ebp; mov ebp, esp; push -1; push handler

static const struct hook artload_hooks[] = {
    UI_HOOK(0x451030, load_models, SEH(0x38, 0x50)),
    UI_HOOK(0x451a10, load_gamma, 0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),  // ...; mov eax, fs:[0]
    UI_HOOK(0x451c50, load_textures, SEH(0x30, 0x51)),
    UI_HOOK(0x453710, load_faction_art, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),               // ...; sub esp, 0x10
    UI_HOOK(0x453a70, load_interface, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c),
    UI_HOOK(0x453f70, load_flags, SEH(0x50, 0x51)),
    UI_HOOK(0x454270, load_units, SEH(0x78, 0x51)),
    UI_HOOK(0x4547e0, load_icons, 0x55, 0x8b, 0xec, 0x51, 0x53),                           // ...; push ecx; push ebx
    UI_HOOK(0x454d10, load_named, 0x55, 0x8b, 0xec, 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00),
    UI_HOOK(0x454fc0, load_cursors, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    UI_HOOK(0x455400, load_text_config, 0x55, 0x8b, 0xec, 0x51, 0x56),
    UI_HOOK(0x455610, load_iface, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x30),
    // No scene reaches the caption callback (see the header); uirec.c's sweep checks it against recorders.
    UI_HOOK(0x4554c0, draw_caption, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x10),
    UI_HOOK_CALL(0x455e80, load_art_1, 0xe8, 0x8b, 0xbb, 0xff, 0xff),                      // call gamma
    UI_HOOK_CALL(0x455eb0, load_art_2, 0x53, 0x56, 0x57, 0xe8, 0xb8, 0xe3, 0xff, 0xff),    // push ebx; push esi; push edi; call units
};

struct hook_module artload_module = {"artload", artload_hooks, UI_HOOK_COUNT(artload_hooks), NULL, NULL, -1};
