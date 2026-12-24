// The scene step `host art_hash`: a hash of everything the art loader (src/ui/artload.c) fills, written at every
// later snap as one state region per loader, so that snapcheck compares what the original's loader and Chiron's
// leave behind. The art lives in sprites, textures and Buffers whose pixels are blocks of the game's heap, which no
// `state` line can reach: each object here is hashed through its pointers (the pixels, a sprite's name), with the
// pointers themselves left out (the heap need not hand out the same addresses). A region holds one 32-bit hash per
// object (per element of a run of sprites, say), so "state: art_icons differs at ... offset 0x14" is the sixth
// object of the icons' list below. Tables of plain numbers the loaders write are hashed as they are.
//
// The lists are the objects each loader writes, read off its disassembly; addresses only, no game data.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

void scene_live_state(const char *name, const void *p, size_t size);

enum { SPR, TEX, BUF, RAW, RAWS, PAL_RGB, PAL_CYCLES, MODEL, WIN9D4 };

struct ent {
    uint8_t region;    // index into regions[]
    uint8_t kind;
    uint32_t addr;     // the game's address
    int count;         // objects (bytes for RAW, blocks for RAWS)
    int stride;        // bytes from one object to the next (0: the object's size)
};

enum { R_GAMMA, R_NAMED, R_IFACE, R_INTERFACE, R_ICONS, R_CURSOR, R_UNITS, R_FACTION, R_TEXT, R_TEX, R_MODELS, R_COLORS, N_REGIONS };
static const char *const region_names[N_REGIONS] = {"art_gamma", "art_named", "art_iface", "art_interface", "art_icons", "art_cursor",
                                                    "art_units", "art_faction", "art_text", "art_tex", "art_models", "art_colors"};

#define S(r, a, n) {r, SPR, a, n, 0}
#define SS(r, a, n, st) {r, SPR, a, n, st}
#define T(r, a, n) {r, TEX, a, n, 0}
#define B(r, a, n) {r, BUF, a, n, 0}
#define W(r, a, bytes) {r, RAW, a, bytes, 0}

static const struct ent ents[] = {
    // 0x451a10, the gamma: the float, and the palette copy it makes.
    W(R_GAMMA, 0x6846a8, 4), {R_GAMMA, PAL_RGB, 0x9523a0, 1, 0},
    // 0x454d10: pictures loaded by name, their sizes; and the name buffer (shared with the faction art).
    {R_NAMED, SPR, 0x759e28, 89, 0}, S(R_NAMED, 0x787200, 70), S(R_NAMED, 0x759320, 64), S(R_NAMED, 0x779200, 1), S(R_NAMED, 0x76dc30, 1),
    S(R_NAMED, 0x78a4a0, 1), S(R_NAMED, 0x787e70, 1), S(R_NAMED, 0x7ac000, 1), S(R_NAMED, 0x779570, 1),
    // 0x455610 (iface.pcx) and the caption callback it stores.
    W(R_IFACE, 0x9b33c0, 4), W(R_IFACE, 0x68a5a0, 0x28), S(R_IFACE, 0x78dd50, 1), S(R_IFACE, 0x789bc8, 1), S(R_IFACE, 0x776580, 1),
    S(R_IFACE, 0x7abfd0, 1), S(R_IFACE, 0x78e070, 1), S(R_IFACE, 0x78a550, 1), S(R_IFACE, 0x787f88, 1), S(R_IFACE, 0x78a2d0, 1),
    S(R_IFACE, 0x75b150, 1), S(R_IFACE, 0x789bf8, 1), S(R_IFACE, 0x7ad180, 1), W(R_IFACE, 0x79a5e4, 4), W(R_IFACE, 0x7acd2c, 4),
    W(R_IFACE, 0x76dc8c, 8), W(R_IFACE, 0x75ade8, 4), W(R_IFACE, 0x759e20, 4), W(R_IFACE, 0x779644, 4), W(R_IFACE, 0x791d60, 4),
    W(R_IFACE, 0x7acf04, 4), W(R_IFACE, 0x78dd7c, 4), W(R_IFACE, 0x78a30c, 4), W(R_IFACE, 0x77970c, 4), W(R_IFACE, 0x7ace78, 4),
    W(R_IFACE, 0x9b8d28, 0x30), W(R_IFACE, 0x9bc118, 0x48), W(R_IFACE, 0x9b8e44, 0x6c), W(R_IFACE, 0x696d38, 4), W(R_IFACE, 0x696d48, 4),
    S(R_IFACE, 0x77a5c8, 27), S(R_IFACE, 0x7794d8, 3), {R_IFACE, WIN9D4, 0x7d3c40, 7, 4},
    W(R_IFACE, 0x9b3394, 0x2c),  // the default frame, set by 0x5d6a50
    // 0x453a70 (interface.pcx): buttons, the 51 box frames (eight sprites, a pattern Buffer and the frame record each), more.
    S(R_INTERFACE, 0x7ac040, 2), S(R_INTERFACE, 0x7f67c8, 1), S(R_INTERFACE, 0x788038, 3), S(R_INTERFACE, 0x7ac290, 51),
    S(R_INTERFACE, 0x76dc98, 51), S(R_INTERFACE, 0x78ae58, 51), S(R_INTERFACE, 0x78cc60, 51), S(R_INTERFACE, 0x779cb0, 51),
    S(R_INTERFACE, 0x7a6978, 51), S(R_INTERFACE, 0x78e0a0, 51), S(R_INTERFACE, 0x75b950, 51), B(R_INTERFACE, 0x75c218, 51),
    W(R_INTERFACE, 0x78d528, 51 * 0x28), S(R_INTERFACE, 0x7921e8, 1), S(R_INTERFACE, 0x7793f0, 1), S(R_INTERFACE, 0x779478, 1),
    S(R_INTERFACE, 0x7acfb0, 1), S(R_INTERFACE, 0x75b058, 1), S(R_INTERFACE, 0x7ac1c0, 1), S(R_INTERFACE, 0x7871d0, 1),
    S(R_INTERFACE, 0x7ab400, 1), B(R_INTERFACE, 0x77aa70, 1), S(R_INTERFACE, 0x75afd0, 3), S(R_INTERFACE, 0x822610, 6),
    // 0x4547e0 (the icon sheets).
    S(R_ICONS, 0x75b450, 16), S(R_ICONS, 0x78a520, 1), S(R_ICONS, 0x75af10, 2), S(R_ICONS, 0x7a72a0, 32), S(R_ICONS, 0x791f98, 1),
    S(R_ICONS, 0x776728, 1), S(R_ICONS, 0x75ad88, 1), S(R_ICONS, 0x791d88, 12), S(R_ICONS, 0x79a5e8, 1), S(R_ICONS, 0x78de30, 12),
    S(R_ICONS, 0x7796b0, 1), S(R_ICONS, 0x75ae20, 4), S(R_ICONS, 0x75af68, 2),
    // 0x454fc0 (cursors and citizens): the cursors with their hot spots.
    S(R_CURSOR, 0x93aa70, 12), W(R_CURSOR, 0x93aa10, 0x60), S(R_CURSOR, 0x78cad0, 8), S(R_CURSOR, 0x7765c0, 7), S(R_CURSOR, 0x776420, 8),
    S(R_CURSOR, 0x779b78, 7), S(R_CURSOR, 0x75b180, 4), S(R_CURSOR, 0x75b710, 7), S(R_CURSOR, 0x7ad1b0, 4), S(R_CURSOR, 0x798cd0, 7),
    // 0x454270 and 0x453f70 (the unit sheets, the faction colours, the flags).
    S(R_UNITS, 0x7a9b30, 144), S(R_UNITS, 0x7ab460, 64), W(R_UNITS, 0x68f9f0, 0x80), S(R_UNITS, 0x778400, 80), 
    // the chassis table's art offsets (0x94a330, records of 0x90): rows 9 to 18, then 0 to 8
    W(R_UNITS, 0x94a88e, 0x40), W(R_UNITS, 0x94a91e, 0x40), W(R_UNITS, 0x94a9ae, 0x40), W(R_UNITS, 0x94aa3e, 0x40), W(R_UNITS, 0x94aace, 0x40), W(R_UNITS, 0x94ab5e, 0x40), W(R_UNITS, 0x94abee, 0x40), W(R_UNITS, 0x94ac7e, 0x40), W(R_UNITS, 0x94ad0e, 0x40), W(R_UNITS, 0x94ad9e, 0x40),
    W(R_UNITS, 0x94a37e, 10), W(R_UNITS, 0x94a40e, 10), W(R_UNITS, 0x94a49e, 10), W(R_UNITS, 0x94a52e, 10), W(R_UNITS, 0x94a5be, 10), W(R_UNITS, 0x94a64e, 10), W(R_UNITS, 0x94a6de, 10), W(R_UNITS, 0x94a76e, 10), W(R_UNITS, 0x94a7fe, 10),
   
    S(R_UNITS, 0x78b778, 112),
    // 0x453710 (each faction's picture sheet) and the pointer table the drivers fill.
    S(R_FACTION, 0x78e978, 8 * 37), W(R_FACTION, 0x76e590, 0x300),
    // 0x455400 (the text config: palette cycles and the ocean offsets).
    {R_TEXT, PAL_CYCLES, 0x94c590, 1, 0}, W(R_TEXT, 0x6861f0, 0x140),
    // 0x451c50 (the terrain textures and the map's pictures).
    W(R_TEX, 0x9bb548, 4), T(R_TEX, 0x787fb8, 1), T(R_TEX, 0x75b858, 1), T(R_TEX, 0x76e9e0, 4), T(R_TEX, 0x7a7820, 2), T(R_TEX, 0x799e48, 1),
    T(R_TEX, 0x799eb8, 16), T(R_TEX, 0x799738, 16), T(R_TEX, 0x789c28, 15), T(R_TEX, 0x7ac220, 1), T(R_TEX, 0x7797f8, 8),
    T(R_TEX, 0x792218, 9), T(R_TEX, 0x798e08, 9), T(R_TEX, 0x7a7aa0, 16), T(R_TEX, 0x78a340, 3), T(R_TEX, 0x788100, 3),
    T(R_TEX, 0x776a80, 15), T(R_TEX, 0x777110, 15), T(R_TEX, 0x799238, 9), T(R_TEX, 0x78a758, 16), T(R_TEX, 0x76e8a0, 2),
    T(R_TEX, 0x78dd80, 1), S(R_TEX, 0x7acbb8, 1), W(R_TEX, 0x787e54, 12), S(R_TEX, 0x779770, 2), S(R_TEX, 0x776758, 15),
    S(R_TEX, 0x799658, 4), S(R_TEX, 0x7acd70, 6), S(R_TEX, 0x791c58, 6), S(R_TEX, 0x7a99a0, 9), S(R_TEX, 0x77944c, 1), S(R_TEX, 0x776a50, 1),
    S(R_TEX, 0x789b68, 1), S(R_TEX, 0x7991f8, 1), S(R_TEX, 0x78a5b0, 1), S(R_TEX, 0x798c40, 1), S(R_TEX, 0x7a6860, 1), S(R_TEX, 0x7ad010, 1),
    S(R_TEX, 0x7acc60, 1), S(R_TEX, 0x7a6830, 1), S(R_TEX, 0x7792b0, 5), S(R_TEX, 0x79a710, 5), S(R_TEX, 0x791fc8, 5), S(R_TEX, 0x779390, 1),
    S(R_TEX, 0x7abf60, 1), S(R_TEX, 0x78dd20, 1), S(R_TEX, 0x7acb88, 1), S(R_TEX, 0x78a700, 2), S(R_TEX, 0x7ac098, 6), S(R_TEX, 0x75b230, 12),
    S(R_TEX, 0x77aff8, 6), S(R_TEX, 0x75b098, 1),
    // 0x451030 (the 3-D models): the vectors and the shade table it builds. The models are listed by artload.c.
    W(R_MODELS, 0x7ac1b0, 12), W(R_MODELS, 0x79a618, 12), W(R_MODELS, 0x798c30, 12), W(R_MODELS, 0x789b48, 12), W(R_MODELS, 0x687ad8, 12),
    W(R_MODELS, 0x7a81a0, 0x1800),
    // The colour tables (src/ui/colortables.c): territory, reddish, shadow, red tint, fade, blue tint, the 13 explosion
    // sets, spotlight, then the gradients (eight factions' bodies, four armors, the armor overlay) and the overlay's rows.
    W(R_COLORS, 0x6f077c, 0x800), W(R_COLORS, 0x6f0f7c, 0x100), W(R_COLORS, 0x6f107c, 0x100), W(R_COLORS, 0x6f117c, 0x100),
    W(R_COLORS, 0x6f127c, 0x800), W(R_COLORS, 0x6f1a7c, 0x100), {R_COLORS, RAWS, 0x6f1b7c, 13, 0x1000}, W(R_COLORS, 0x6feb7c, 0x100),
    {R_COLORS, RAWS, 0x79a7ec, 8, 0x1800}, {R_COLORS, RAWS, 0x792664, 4, 0x1800}, W(R_COLORS, 0x6eef7c, 0x1800),
    W(R_COLORS, 0x788250, 0x1800),
};

// The model objects 0x451030 loads (three words: a flag, the file while it is open, the model).
const uint32_t artstate_models[] = {
    0x7592d0, 0x759310, 0x75ad78, 0x75adb8, 0x75adc4, 0x75add0, 0x75addc, 0x75aed0, 0x75aee0, 0x75aef0, 0x75af00, 0x75afc0, 0x75b088,
    0x75b440, 0x75b848, 0x76e560, 0x76e56c, 0x76e578, 0x76e584, 0x76e890, 0x76e9b0, 0x76e9bc, 0x76e9c8, 0x76e9d4, 0x76ebd0, 0x76ebe0,
    0x7765b0, 0x7791c0, 0x7791d0, 0x7791dc, 0x779230, 0x779270, 0x77927c, 0x779288, 0x779294, 0x7792a0, 0x779560, 0x7795a0, 0x7795b0,
    0x779608, 0x779648, 0x779654, 0x779660, 0x7796a0, 0x77a578, 0x77a5b8, 0x787100, 0x78710c, 0x787118, 0x787124, 0x787130, 0x78713c,
    0x787148, 0x787154, 0x787160, 0x78716c, 0x787178, 0x787184, 0x78719c, 0x7871a8, 0x7871c0, 0x787e48, 0x787e60, 0x788028, 0x7880c0,
    0x789a50, 0x789b58, 0x78a2b8, 0x78a2c4, 0x78a300, 0x78a490, 0x78a500, 0x78a510, 0x78a5e0, 0x78a5f0, 0x78a600, 0x78a610, 0x78a61c,
    0x78a628, 0x78a634, 0x78a640, 0x78b720, 0x78b730, 0x78b740, 0x78b750, 0x78b75c, 0x78cab8, 0x78cac4, 0x78de20, 0x78e968, 0x791d78,
    0x798bf0, 0x799228, 0x799628, 0x799634, 0x799640, 0x79964c, 0x799e38, 0x79a628, 0x79a634, 0x79a640, 0x79a680, 0x79a690, 0x79a6a0,
    0x79a6b0, 0x79a6f0, 0x79a700, 0x7a6820, 0x7a7240, 0x7a7280, 0x7a7290, 0x7a7900, 0x7ab3f0, 0x7abfc0, 0x7ac030, 0x7ac1a0, 0x7acc10,
    0x7acc50, 0x7acc90, 0x7acca0, 0x7accb0, 0x7accc0, 0x7acd60, 0x7acfa0, 0x7ad040, 0x7ad0e0, 0x7ad120, 0x7ad130, 0x7ad170,
};

static uint32_t fnv(uint32_t h, const void *p, size_t n) {
    const uint8_t *b = p;
    while (n--) h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t fnv32(uint32_t h, uint32_t v) { return fnv(h, &v, 4); }

static uint32_t hash_sprite(const struct game_sprite *s) {
    uint32_t h = 2166136261u;
    h = fnv(h, &s->key, 1);
    h = fnv(h, &s->stride, 0x2c - 0xc);
    h = fnv32(h, s->name != NULL);
    if ((uintptr_t)s->name >= 0x10000) h = fnv(h, s->name, strlen(s->name));
    h = fnv32(h, s->data != NULL);
    if ((uintptr_t)s->data >= 0x10000 && s->stride > 0 && s->height > 0 && (int64_t)s->stride * s->height < (1 << 24))
        h = fnv(h, s->data, (size_t)s->stride * s->height);
    return h;
}
static uint32_t hash_texture(const struct game_texture *t) {
    uint32_t h = fnv(2166136261u, &t->pitch, sizeof(*t) - 4);
    h = fnv32(h, t->data != NULL);
    if ((uintptr_t)t->data >= 0x10000 && t->pitch > 0 && t->height > 0 && (int64_t)t->pitch * t->height < (1 << 24))
        h = fnv(h, t->data, (size_t)t->pitch * t->height);
    return h;
}
static uint32_t hash_buffer(const struct game_buffer *b) {
    uint32_t h = fnv(2166136261u, b->clip, sizeof(b->clip) + sizeof(b->full));
    h = fnv32(h, (uint32_t)b->width), h = fnv32(h, (uint32_t)b->neg_height), h = fnv32(h, (uint32_t)b->pitch);
    h = fnv32(h, b->bits != NULL);
    int rows = -b->neg_height;
    if ((uintptr_t)b->bits >= 0x10000 && b->pitch > 0 && rows > 0 && (int64_t)b->pitch * rows < (1 << 24)) h = fnv(h, b->bits, (size_t)b->pitch * rows);
    return h;
}
// A model: its flag and file words, whether it is loaded, and what of the model can be read without knowing the sizes
// of its blocks (the layout as the game's model free, 0x638430, walks it): the root's plain words (kind 0x20, part
// count 0x24 and the rest that are not pointers), each part's first word in the tables at 0x2c (8 bytes a part) and
// 0x34 (12), and the first two points (six floats) of each part's point list (the second word of its entry in 0x30).
static uint32_t hash_model(const uint32_t *m) {
    uint32_t h = fnv32(fnv32(2166136261u, m[0]), m[1]);
    h = fnv32(h, m[2] != 0);
    if (m[2] < 0x10000) return h;
    const uint32_t *root = (const uint32_t *)(uintptr_t)m[2];
    static const int plain[] = {0, 1, 2, 8, 9, 14, 15, 16};
    for (size_t i = 0; i < sizeof(plain) / sizeof(plain[0]); i++) h = fnv32(h, root[plain[i]]);
    int n = (int)root[9];
    if (n < 0 || n > 4096) return h;
    const uint32_t *t2c = (const uint32_t *)(uintptr_t)root[11], *t30 = (const uint32_t *)(uintptr_t)root[12],
                   *t34 = (const uint32_t *)(uintptr_t)root[13];
    for (int k = 0; k < n; k++) {
        if ((uintptr_t)t2c >= 0x10000) h = fnv32(h, t2c[2 * k]);
        if ((uintptr_t)t34 >= 0x10000) h = fnv32(h, t34[3 * k]);
        if ((uintptr_t)t30 >= 0x10000 && t30[3 * k + 1] >= 0x10000) h = fnv(h, (const void *)(uintptr_t)t30[3 * k + 1], 24);
    }
    return h;
}

enum { MAX_HASHES = 2048 };
static uint32_t hashes[N_REGIONS][MAX_HASHES];

int artstate_hash(void) {
    int n[N_REGIONS] = {0};
    for (size_t i = 0; i < sizeof(ents) / sizeof(ents[0]); i++) {
        const struct ent *e = &ents[i];
        uint32_t *out = hashes[e->region];
        int *k = &n[e->region];
        const uint8_t *p = game_at(e->addr);
        switch (e->kind) {
        case SPR:
            for (int j = 0; j < e->count && *k < MAX_HASHES; j++) out[(*k)++] = hash_sprite((const void *)(p + j * (e->stride ? e->stride : 0x2c)));
            break;
        case TEX:
            for (int j = 0; j < e->count && *k < MAX_HASHES; j++) out[(*k)++] = hash_texture((const void *)(p + j * 0x70));
            break;
        case BUF:
            for (int j = 0; j < e->count && *k < MAX_HASHES; j++) out[(*k)++] = hash_buffer((const void *)(p + j * 0x588));
            break;
        case RAW:
            if (*k < MAX_HASHES) out[(*k)++] = fnv(2166136261u, p, (size_t)e->count);
            break;
        case RAWS:
            for (int j = 0; j < e->count && *k < MAX_HASHES; j++) out[(*k)++] = fnv(2166136261u, p + j * e->stride, (size_t)e->stride);
            break;
        case PAL_RGB:
            if (*k < MAX_HASHES) out[(*k)++] = fnv(2166136261u, p, 0x400);
            break;
        case PAL_CYCLES: {
            const struct palette *pal = (const void *)p;
            uint32_t h = 2166136261u;
            for (int c = 0; c < 5; c++) {
                h = fnv32(h, (uint32_t)pal->cycle[c].id);
                h = fnv(h, &pal->cycle[c].start, 2);
                h = fnv32(h, pal->cycle[c].timer != NULL);
            }
            if (*k < MAX_HASHES) out[(*k)++] = h;
            break;
        }
        case WIN9D4:
            // A window pointer table: each window's (virtual base) word at 0x9d4, where 0x455610 sets the caption font.
            for (int j = 0; j < e->count && *k < MAX_HASHES; j++) {
                const uint8_t *w = (const uint8_t *)(uintptr_t) * (const uint32_t *)(p + j * 4);
                uint32_t h = 2166136261u;
                if (w) {
                    int32_t vb = ((const int32_t *)(uintptr_t) * (const uint32_t *)w)[1];
                    h = fnv(h, w + vb + 0x9d4, 4);
                }
                out[(*k)++] = h;
            }
            break;
        }
    }
    for (size_t i = 0; i < sizeof(artstate_models) / sizeof(artstate_models[0]) && n[R_MODELS] < MAX_HASHES; i++)
        hashes[R_MODELS][n[R_MODELS]++] = hash_model(game_at(artstate_models[i]));
    // CHIRON_ART_DUMP=1: every hash, one line each, appended to art.txt in the user folder, for finding the object
    // behind a differing chunk.
    const char *user = getenv("CHIRON_USER_DIR");
    char path[512];
    FILE *f = NULL;
    if (getenv("CHIRON_ART_DUMP") && user) {
        snprintf(path, sizeof(path), "%s/art.txt", user);
        f = fopen(path, "a");
    }
    int total = 0;
    for (int r = 0; r < N_REGIONS; r++) {
        for (int i = 0; f && i < n[r]; i++) fprintf(f, "%s %d %08x\n", region_names[r], i, hashes[r][i]);
        scene_live_state(region_names[r], hashes[r], (size_t)n[r] * 4);
        total += n[r];
    }
    if (f) fclose(f);
    return total;
}
