// The Model: the game's front end to the Caviar voxel engine, the object that holds a unit's 3-D parts and draws
// them (0x616a00..0x618e05). The map's unit drawing (one Model at 0x8cc828), the base screen's unit view, the
// production picker, the design workshop, the Datalink's part pages and the part picker each keep one. Its methods:
// the constructor (0x616da0), reset (0x616de0, which allocates the part slots' blocks) and close (0x617020); the part
// adders (0x617f20 add, 0x617920 add_at, 0x618080 add_tex, 0x617aa0 add_at_tex), which copy a model's frames into
// the next part slots; the camera (view 0x6182a0, light 0x618370, scale 0x6183b0 and its reader 0x6183c0); the Caviar
// engine's colour-table mode (0x618430); and the draws (0x617230, and the two that wrap it: 0x6171a0 with a colour
// remap, 0x617620 in one flat colour for the parts not yet available), which render through the engine into its
// two 256 by 256 work Buffers (0x9b9108 for the model, 0x9b96b0 for its shadow) and copy them onto the target
// Buffer, then clear what they drew (flush, 0x618470). Also here: the colour-table callback the engine calls for
// each part (0x618da0), the model file holder (CaviarData: constructor 0x616bc0, load 0x616bd0, close 0x616c60), the
// static initializers that build the two work Buffers (0x616aa0, 0x616ae0) and the labels reader (0x616a00, the
// "labels" section of labels.txt into the string table, which the game happens to keep with the Model's code).
// Reimplemented from terranx.exe 2.0's disassembly.
//
// The Caviar engine (model loading, the transforms, the rasterizer) is caviar.c's, called directly, but for its
// model free (0x638430), which is called by address, as are the C runtime's _open and _close. The engine's class
// set-up (0x6185a0, at start, which also hands the engine the colour-table callback and its memory and file
// callbacks 0x618e10..0x618e90) and tear-down (0x618d20, at exit) are hooked too, checked by caviar_life.scene
// (`host caviar_life 0` runs both again on the live engine); the set-up's error text (a failed CPU check) is walked
// by no scene. The methods no code calls (0x616b40, 0x616c80, 0x616d40, 0x617080, 0x617670..0x617800, 0x617c30, 0x617db0,
// 0x618340, 0x6183d0, 0x618520, 0x618560) and the callbacks 0x618e10..0x618e90 are toolrec.c's, checked by its sweep;
// the stubs among them (0x616d70, 0x616d90, 0x618250..0x618290, 0x6183a0) are shorter than a jump.
//
// The Model object (0x13d0 bytes; the fields this file names are listed in the enum below, many unaligned) has no
// vtable. Its part slots are 200 entries of three heap blocks (1, 12 and 36 bytes: a colour index, an offset and a
// 3 by 3 matrix) with a colour table pointer and a pair of words each.
//
// Floats. The draw's centring (flag 4) halves the sum of the engine's bounds (a float sum times the float 0.5 at
// 0x66fc18, stored as a float) and takes it from the Model's offset; flag 0x20 of the Model doubles its scale at
// every draw (fadd st, st). Both are long double arithmetic stored through a volatile float, as in vecmath.c.
//
// Where the original differs from what one might expect, kept here: reset works out a light vector from the C
// runtime's cos and sin of 1 and 0, then overwrites it with (0, 0, -1) normalized (the dead computation is left out
// here; it has no effect); a Model with flag 0x20 (no caller sets it) doubles its scale at each draw; CaviarData's
// load leaves the file open when the engine cannot read the model; the labels reader re-reads the count and the
// array from their globals on every line.
//
// The constructor (0x616da0), close (0x617020) and CaviarData's constructor and close (0x616bc0, 0x616c60) are hooked
// and checked by tests/scenes/model_life.scene, whose host step `model_life 0` (scene.c) runs them by the game's
// addresses on a scratch Model and CaviarData (made, reset, closed; made, loaded, closed) and keeps their fields as
// state (`model_life`). In the game's own runs no plant could show them (every Model is a static object in zeroed
// memory, reset sets everything the constructor does, and the game's calls of CaviarData's close are its exit
// handlers); in the scene each plant changed that state: the constructor's depth wrong, close leaving slot 7's
// pointers, close's flags left 1, CaviarData's constructor setting the file word to 1, and its close doing nothing. The static initializers and CaviarData's load are
// hooked, though what a plant in them changes shows only as a failed run (a work Buffer left unbuilt aborts at start;
// a model file opened in text mode hangs the art loader), not in a frame.
//
// Shadow checks. The part adders, the camera setters and the scale reader write only the Model (and its slots'
// blocks), so they are SHADOW_WRITERs over those; the model builders' own checks (vehdraw.c) call them from both
// runs, the original's builder reaching the original adders (hooks_nested) and Chiron's reaching these, so the
// vehdraw sweep compares them too. The rest allocate, free, open files or draw through the Caviar engine and the
// Buffers, so they have no check (the same code runs in on and shadow mode) and are compared by the scenes that
// draw models (mapdraw's md_ hashes, vehdraw_*, datalink_parts, designwin_*, basewin, artload).
#include "model.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bufdraw.h"
#include "buffer.h"
#include "bufobj.h"
#include "caviar.h"
#include "game.h"
#include "hooks.h"
#include "shadow.h"
#include "texlayer.h"
#include "vecmath.h"
#include "../ui/ui.h"

enum {
    // The Model's fields.
    M_ASPECT = 0x00,       // float, 2/3 after the constructor and close
    M_FLAGS = 0x04,        // 1 reset, 8 one flat colour (0x9b9c38), 0x10 one colour table (0x9bb474), 0x20 doubled scale
    M_BUFFER = 0x14,       // the Buffer being drawn into
    M_SCENE = 0x18,        // from here the engine's view of the Model: its first words are
    M_SCENE_COUNT = 0x1c,  // the part count,
    M_SCENE_ONE = 0x20,    // 1 while drawing,
    M_SCENE_SLOTS = 0x24,  // the slots' block pointers
    M_SCENE_PAIRS = 0x28,  // and pairs
    M_OFFSET = 0x2c,       // float[3], taken from every part's place
    M_LIGHT = 0x38,        // float[9], the light's rotation
    M_LIGHT_DIR = 0x60,    // float[3]
    M_LIGHT_VEC = 0x6c,    // float[3]
    M_SHADOW = 0xa4,       // byte: draw the shadow
    M_VIEW_POS = 0xa5,     // float[3], unaligned
    M_VIEW_MAT = 0xb1,     // float[9], unaligned
    M_SCALE = 0xd5,        // float, unaligned
    M_DEPTH = 0x108,       // float
    M_PAIRS = 0x10c,       // per slot two words, from the model's data
    M_SLOTS = 0x74c,       // per slot three block pointers: 1, 12 and 36 bytes
    M_TABLES = 0x10ac,     // per slot its colour table
    M_COUNT = 0x13cc,      // the slots in use
    M_SIZE = 0x13d0,
    SLOTS = 200,

    // The Caviar engine's globals and the work Buffers.
    CAVIAR = 0x9bb478,         // the engine's context
    DRAWING_MODEL = 0x9bb470,  // the Model being drawn, for the colour callback
    ONE_TABLE = 0x9bb474,      // the colour table of a flag 0x10 draw
    FLAT_TABLE = 0x9b9c38,     // 0x1800 bytes: the flat colour of a flag 8 draw
    MODEL_BUF = 0x9b9108,      // Buffer: the model drawn at 256 by 256
    SHADOW_BUF = 0x9b96b0,     // Buffer: its shadow
    DIRTY = 0x9b9690,          // rectangle: what the model's draws covered since the last flush
    SHADOW_DIRTY = 0x9bb438,   // rectangle: what their shadows covered
    DEPTH_BUF = 0x9b9100,      // 16-bit depth rows of 0x200 bytes
    STATIC_DONE = 0x9b9104,    // byte: bit 1 and 2, the work Buffers' destructors registered
    HALF = 0x66fc18,           // float 0.5
    LABELS = 0x9b90f8,         // char **, the labels
    LABEL_COUNT = 0x9b90fc,
    LABELS_FILE = 0x69720c,    // "labels"
    LABELS_SECTION = 0x697204, // "labels"

    // The engine's model free, which stays the original's (caviar.c).
    CAVIAR_FREE = 0x638430,    // (model)
    CRT_OPEN = 0x64cf73,       // _open(path, flags)
    CRT_CLOSE = 0x6493c6,      // _close(handle)
    CRT_ATEXIT = 0x645398,
    TEXT_STRING = 0x5fd5e0,    // the next line of a text section, kept in the string table
    BUF_DTOR_1 = 0x616ac0,     // the work Buffers' exit handlers (the original's)
    BUF_DTOR_2 = 0x616b00,
};

typedef long double ld;

static float rf(ld x) {
    volatile float f = (float)x;
    return f;
}
static int32_t *i32(void *m, int off) { return (int32_t *)((char *)m + off); }
static float getf(const void *m, int off) {
    float f;
    memcpy(&f, (const char *)m + off, 4);
    return f;
}
static void setf(void *m, int off, float f) { memcpy((char *)m + off, &f, 4); }
static void set32(void *m, int off, uint32_t v) { memcpy((char *)m + off, &v, 4); }
static void **slot(void *m, int i, int k) { return (void **)((char *)m + M_SLOTS + 12 * i + 4 * k); }
static char *caviar(void) { return *(char **)game_at(CAVIAR); }
static struct game_buffer *gbuf(uint32_t addr) { return (struct game_buffer *)game_at(addr); }
static int32_t *g32(uint32_t addr) { return (int32_t *)game_at(addr); }

// ---- Construction ------------------------------------------------------------------------------------------

void *MODEL_THIS model_ctor(void *m) {
    for (int i = 0; i < SLOTS; i++) *slot(m, i, 0) = *slot(m, i, 1) = *slot(m, i, 2) = NULL;
    set32(m, M_DEPTH, 0x461c4000);  // 10000.0
    *i32(m, M_COUNT) = 0;
    set32(m, M_ASPECT, 0x3f2aaaab);  // 2/3
    return m;
}

void MODEL_THIS model_close(void *m) {
    for (int i = 0; i < SLOTS; i++)
        for (int k = 0; k < 3; k++)
            if (*slot(m, i, k)) {
                game_free(*slot(m, i, k));
                *slot(m, i, k) = NULL;
            }
    *i32(m, M_FLAGS) = 0;
    set32(m, M_ASPECT, 0x3f2aaaab);
}

// Allocates every slot's blocks (4 if one fails, after freeing them all again) and puts the camera, the light
// and the engine's view at their defaults.
int MODEL_THIS model_reset(void *m) {
    static const size_t sizes[3] = {1, 12, 36};
    model_close(m);
    for (int i = 0; i < SLOTS; i++)
        for (int k = 0; k < 3; k++)
            if (!(*slot(m, i, k) = game_mem_get(sizes[k]))) {
                model_close(m);
                return 4;
            }
    static const struct {
        uint16_t off;
        uint32_t bits;
    } fields[] = {
        {M_COUNT, 0},     {M_DEPTH, 0x42c80000}, {0x2c, 0},          {0x30, 0},          {0x34, 0},
        {0x5c, 0x3f800000}, {0xd5, 0x3f800000}, {0xe5, 0},          {0xe9, 0x477fff00}, {0xed, 0},
        {0xf1, 0},        {0xf5, 0xff},          {0xf9, 0xff},       {0xfd, 0x100},      {0x101, 0x100},
        {0x7c, 0},        {0x80, 0},             {0x84, 0},          {0x88, 0},          {0x8c, 0},
        {0x90, 0x3f800000}, {0x94, 0},          {0x98, 0},          {0x9c, 0x3f800000}, {0xa0, 0x3f800000},
        {0xd9, 0},        {0xdd, 0xc77fff00},    {0xe1, 0x477fff00}, {0x1c, 0},          {0x20, 0},
        {0x60, 0},        {0x64, 0},             {0x68, 0xbf800000},
    };
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) set32(m, fields[i].off, fields[i].bits);
    set32(m, M_SCENE_SLOTS, (uint32_t)(uintptr_t)((char *)m + M_SLOTS));
    set32(m, M_SCENE_PAIRS, (uint32_t)(uintptr_t)((char *)m + M_PAIRS));
    float *dir = (float *)((char *)m + M_LIGHT_DIR);
    vec_normalize(dir, dir);
    static const struct {
        uint16_t off;
        uint32_t bits;
    } rest[] = {
        {0x38, 0x3f800000}, {0x3c, 0}, {0x40, 0}, {0x44, 0}, {0x4c, 0}, {0x50, 0}, {0x54, 0}, {0xb5, 0},
        {0xb9, 0},          {0xbd, 0}, {0xc5, 0}, {0xc9, 0}, {0xcd, 0}, {0x78, 0}, {0x48, 0x3f800000},
        {0x58, 0x3f800000}, {0xb1, 0x3f800000}, {0xc1, 0x3f800000}, {0xd1, 0x3f800000},
    };
    memcpy((char *)m + M_LIGHT_VEC, dir, 12);
    for (size_t i = 0; i < sizeof rest / sizeof rest[0]; i++) set32(m, rest[i].off, rest[i].bits);
    *((uint8_t *)m + M_SHADOW) = 1;
    *i32(m, M_FLAGS) |= 1;
    return 0;
}

// ---- Parts ------------------------------------------------------------------------------------------------

// A model's data (CaviarData): its loaded model at + 8, whose frame count is at + 0x20, part count at + 0x24,
// colour table at + 0x14 (the slot's table is 0x302 bytes in), pairs at + 0x2c and, at + 0x30, per part three
// arrays by frame: colour indices (bytes), offsets (3 floats) and matrices (9 floats).
struct caviar_model {
    uint8_t pad0[0x14];
    uint8_t *table;  // + 0x14
    uint8_t pad1[0x08];
    int32_t frames;  // + 0x20
    int32_t parts;   // + 0x24
    uint8_t pad2[0x04];
    uint32_t (*pairs)[2];  // + 0x2c
    struct {
        uint8_t *colour;
        float *offset;
        float *matrix;
    } *part;  // + 0x30
};
_Static_assert(offsetof(struct caviar_model, part) == 0x30, "caviar_model layout");

static struct caviar_model *model_of(const void *data) { return *(struct caviar_model *const *)((const char *)data + 8); }

// The shared loop of the four adders: each of the model's parts at `frame` (modulo its frame count) into the
// next slot, 1 once all 200 are used. `offset`, if given, is added to the part's place; `table`, if given, is
// its colour table instead of the model's.
static int add_parts(void *m, const void *data, const float *offset, const uint8_t *table, int frame) {
    struct caviar_model *cm = model_of(data);
    int f = frame % cm->frames, n = cm->parts;
    for (int i = 0; i < n; i++) {
        int c = *i32(m, M_COUNT);
        if (c == SLOTS) return 1;
        *(uint8_t *)*slot(m, c, 0) = cm->part[i].colour[f];
        if (offset)
            vec_add(cm->part[i].offset + 3 * f, offset, *slot(m, c, 1));
        else
            memcpy(*slot(m, c, 1), cm->part[i].offset + 3 * f, 12);
        memcpy(*slot(m, c, 2), cm->part[i].matrix + 9 * f, 36);
        set32(m, M_TABLES + 4 * *i32(m, M_COUNT), (uint32_t)(uintptr_t)(table ? table : cm->table + 0x302));
        int k = *i32(m, M_COUNT);
        memcpy((char *)m + M_PAIRS + 8 * k, cm->pairs[i], 8);
        *i32(m, M_COUNT) = k + 1;
    }
    return 0;
}

int MODEL_THIS model_add(void *m, const void *data, int frame) {
    if (!data) return 0x10;
    if (!model_of(data)) return 7;
    return add_parts(m, data, NULL, NULL, frame);
}

int MODEL_THIS model_add_tex(void *m, const void *data, const void *table, int frame) {
    if (!data) return 0x10;
    if (!model_of(data)) return 7;
    return add_parts(m, data, NULL, table, frame);
}

int MODEL_THIS model_add_at(void *m, const void *data, const float *offset, int frame) {
    if (!data || !offset) return 0x10;
    if (!model_of(data)) return 7;
    return add_parts(m, data, offset, NULL, frame);
}

int MODEL_THIS model_add_at_tex(void *m, const void *data, const void *table, const float *offset, int frame) {
    if (!data || !offset || !table) return 0x10;
    if (!model_of(data)) return 7;
    return add_parts(m, data, offset, table, frame);
}

// ---- The camera ----------------------------------------------------------------------------------------------

void MODEL_THIS model_view(void *m, const float *pos, const float *mat) {
    if (!pos || !mat) return;
    memcpy((char *)m + M_VIEW_POS, pos, 12);
    memcpy((char *)m + M_VIEW_MAT, mat, 36);
}

void MODEL_THIS model_light(void *m, float a, float b, float c) {
    float angles[3] = {a, b, c};
    mat_from_angles(angles, (float *)((char *)m + M_LIGHT));
}

void MODEL_THIS model_scale(void *m, uint32_t bits) { set32(m, M_SCALE, bits); }

float MODEL_THIS model_get_scaling(void *m) { return getf(m, M_SCALE); }

// The engine's 256-entry colour mode table, from `data`.
int MODEL_THIS model_set_mode(void *m, const void *data) {
    char *cv = caviar();
    if (!cv) return 7;
    void *t = *(void **)(cv + 0x54);
    if (!t) return 0x10;
    memcpy(t, data, 0x100);
    return 0;
}

// ---- Drawing ---------------------------------------------------------------------------------------------------

static void union_rect(uint32_t to, const int32_t *r) {
    game_union_rect((int *)game_at(to), (const int *)r, (const int *)game_at(to));
}

// After a draw: unless `keep`, the work Buffers are cleared where the draws since the last flush covered (the
// model's to colour 9, the shadow's wholly to 0) and, unless `keep`, so are the depth rows and both rectangles.
void MODEL_THIS model_flush(void *m, int keep) {
    uint16_t *depth = *(uint16_t **)game_at(DEPTH_BUF);
    if (!depth) return;
    int32_t *r = g32(DIRTY);
    int left = r[0], top = r[1], h = r[3] - top, w = r[2] - left;
    uint16_t *row = depth + ((top << 8) + left);
    buffer_fill(gbuf(MODEL_BUF), left, top, w, h, 9);
    buffer_fill_all(gbuf(SHADOW_BUF), 0);
    if (keep) return;
    for (; h > 0; h--, row += 0x100) caviar_fill16(row, 0xffff, w);
    memset(r, 0, 16);
    memset(g32(SHADOW_DIRTY), 0, 16);
}

// The draw: the Model's parts rendered by the engine into the work Buffers around (x, y) (a 256 by 256 square
// centred there, clipped to the target), the covered rectangles added to the dirty ones, the shadow copied onto
// the target first (unless flag 2), then the model (unless flag 8), then flushed (flag 1: keep). Flag 4 centres
// the model on its bounds first (flag 0x10: measured without the light's turn). 7 for a Model not reset or no
// Buffer; 0 otherwise, also for a Model with no parts, which draws nothing.
static int model_draw_body(void *m, struct game_buffer *buf, int x, int y, int flags) {
    if (!(*i32(m, M_FLAGS) & 1)) return 7;
    if (!buf) return 7;
    int count = *i32(m, M_COUNT);
    if (!count) return 0;
    if (*i32(m, M_FLAGS) & 0x20) {
        ld s = getf(m, M_SCALE);
        setf(m, M_SCALE, rf(s + s));
    }
    *i32(m, M_SCENE_COUNT) = count;
    set32(m, 0xf5, 0xff);
    set32(m, 0xf9, 0xff);
    set32(m, 0xed, 0);
    set32(m, 0xf1, 0);
    set32(m, 0xfd, 0x100);
    set32(m, 0x101, 0x100);
    set32(m, M_BUFFER, (uint32_t)(uintptr_t)buf);
    *i32(m, M_SCENE_ONE) = 1;
    *((uint8_t *)m + M_SHADOW) = (flags & 2) ? 0 : 1;

    int32_t clip[4];
    memcpy(clip, (char *)buf + 0x20, 16);
    int left = x - 0x80, top = y - 0x80;
    int32_t r[4] = {left, top, left + 0x100, top + 0x100};
    game_intersect_rect(r, r, clip);
    r[0] += 0x80 - x, r[2] += 0x80 - x;
    r[1] += 0x80 - y, r[3] += 0x80 - y;
    char *cv = caviar();
    memcpy(cv + 0x38, r, 16);
    *(int32_t *)(cv + 0x48) = r[2] - r[0];
    *(int32_t *)(cv + 0x4c) = r[3] - r[1];

    if (flags & 4) {
        float saved[9], lo[3], hi[3];
        float *light = (float *)((char *)m + M_LIGHT);
        memcpy(saved, light, 36);
        if (flags & 0x10) {
            static const float ident[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
            memcpy(light, ident, 36);
        }
        caviar_bounds((char *)m + M_SCENE, 0, lo, hi);
        float half = getf(game_at(HALF), 0);
        float mid0 = rf(((ld)hi[0] + lo[0]) * half);
        memcpy(light, saved, 36);
        float mid1 = rf(((ld)hi[1] + lo[1]) * half);
        float mid2 = rf(((ld)hi[2] + lo[2]) * half);
        setf(m, M_OFFSET, rf((ld)getf(m, M_OFFSET) - mid0));
        setf(m, M_OFFSET + 4, rf((ld)getf(m, M_OFFSET + 4) - mid1));
        setf(m, M_OFFSET + 8, rf((ld)getf(m, M_OFFSET + 8) - mid2));
    }

    *(void **)game_at(DRAWING_MODEL) = m;
    caviar_render(cv, (char *)m + M_SCENE, (char *)m + M_VIEW_POS, 0);
    *(void **)game_at(DRAWING_MODEL) = NULL;
    cv = caviar();
    int32_t *c = (int32_t *)cv;
    int32_t q[4] = {c[2], c[3], c[4] + 1, c[5] + 1};
    union_rect(DIRTY, q);
    uint8_t shadow = *((uint8_t *)m + M_SHADOW);
    if (shadow) {
        c = (int32_t *)caviar();
        int32_t s[4] = {c[8], c[9], c[10] + 1, c[11] + 1};
        union_rect(SHADOW_DIRTY, s);
        if (*((uint8_t *)m + M_SHADOW)) {
            const uint8_t *table = *(const uint8_t **)(caviar() + 0x54);
            if (*i32(m, M_FLAGS) & 0x20)
                buffer_draw_dest_source_2(gbuf(SHADOW_BUF), buf, 0, x - 0x40, y - 0x40, 1, 2, table);
            else
                buffer_draw_dest_source_2(gbuf(SHADOW_BUF), buf, 0, left, top, 1, 1, table);
        }
    }
    buffer_free_data(buf, 1);
    if (flags & 8) return 0;
    if (*i32(m, M_FLAGS) & 0x20)
        buffer_draw_2(gbuf(MODEL_BUF), buf, 9, x - 0x40, y - 0x40, 1, 2);
    else
        buffer_draw_2(gbuf(MODEL_BUF), buf, 9, left, top, 1, 1);
    buffer_free_data(buf, 1);
    model_flush(m, flags & 1);
    return 0;
}

// With the high-resolution layer on (CHIRON_TERRAIN_HIRES, win32/gdi32_terrain.c), a draw onto a Buffer the layer
// follows is made a second time onto the layer's plane, at the plane's scale: the Model as it was before the draw, its
// scale multiplied, drawn at (x, y) multiplied, so the voxels' finer detail shows. Everything that second draw writes
// (the Model, the work Buffers and depth rows, their rectangles, the engine's context) is put back as the first draw
// left it, so nothing the game sees changes. A draw that only renders into the work Buffer (flag 8, the colour-mapped
// draws) is not made again: its pixels keep the frame's own look.
static int layer_depth;

static void save_buffer(struct game_buffer *b, uint8_t *to, int restore) {
    int rows = -b->neg_height;
    for (int y = 0; y < rows; y++) {
        uint8_t *row = b->bits + (intptr_t)b->pitch * y;
        if (restore) memcpy(row, to + (size_t)y * b->width, (size_t)b->width);
        else memcpy(to + (size_t)y * b->width, row, (size_t)b->width);
    }
}

struct work_state {
    uint8_t model[M_SIZE], ctx[0x80], dirty[16], shadow_dirty[16];
    uint8_t *pix, *shadow_pix, *depth;
    size_t pix_size, shadow_size;
};

static int work_state(struct work_state *w, void *m, int restore) {
    struct game_buffer *mb = gbuf(MODEL_BUF), *sb = gbuf(SHADOW_BUF);
    uint16_t *depth = *(uint16_t **)game_at(DEPTH_BUF);
    if (!mb->bits || !sb->bits || !depth || mb->width <= 0 || sb->width <= 0) return 0;
    size_t ps = (size_t)mb->width * -mb->neg_height, ss = (size_t)sb->width * -sb->neg_height;
    if (!restore) {
        if (ps > w->pix_size) w->pix = realloc(w->pix, ps), w->pix_size = ps;
        if (ss > w->shadow_size) w->shadow_pix = realloc(w->shadow_pix, ss), w->shadow_size = ss;
        if (!w->depth) w->depth = malloc(0x200 * 0x100);
        if (!w->pix || !w->shadow_pix || !w->depth) return 0;
    }
#define KEEP(dst, src, n) (restore ? memcpy((src), (dst), (n)) : memcpy((dst), (src), (n)))
    KEEP(w->model, m, M_SIZE);
    KEEP(w->ctx, caviar(), 0x80);
    KEEP(w->dirty, g32(DIRTY), 16);
    KEEP(w->shadow_dirty, g32(SHADOW_DIRTY), 16);
    KEEP(w->depth, depth, 0x200 * 0x100);
#undef KEEP
    save_buffer(mb, w->pix, restore);
    save_buffer(sb, w->shadow_pix, restore);
    return 1;
}

int MODEL_THIS model_draw(void *m, struct game_buffer *buf, int x, int y, int flags) {
    if (!texture_layer || layer_depth || (flags & 8) || !buf || buf->dd || !buf->bits || !(*i32(m, M_FLAGS) & 1) ||
        !*i32(m, M_COUNT) || !caviar())
        return model_draw_body(m, buf, x, y, flags);
    int32_t r[4] = {x - 0x80, y - 0x80, x + 0x80, y + 0x80};
    game_intersect_rect(r, r, buf->clip);
    if (r[0] >= r[2] || r[1] >= r[3] || !texture_layer->begin(buf->bits, buf->pitch, buf->width, -buf->neg_height, r))
        return model_draw_body(m, buf, x, y, flags);
    static struct work_state before, after;
    int saved = work_state(&before, m, 0);
    layer_depth++;
    int ret = model_draw_body(m, buf, x, y, flags);
    int pitch, sc;
    int32_t clip[4];
    uint8_t *plane = saved && ret == 0 ? texture_layer->again(1, &pitch, &sc, clip) : NULL;
    if (plane && work_state(&after, m, 0)) {
        memcpy(m, before.model, M_SIZE);
        setf(m, M_SCALE, rf((ld)getf(m, M_SCALE) * sc));
        buffer_fill_all(gbuf(MODEL_BUF), 9);
        buffer_fill_all(gbuf(SHADOW_BUF), 0);
        uint16_t *depth = *(uint16_t **)game_at(DEPTH_BUF);
        for (int row = 0; row < 0x100; row++) caviar_fill16(depth + (row << 8), 0xffff, 0x100);
        memset(g32(DIRTY), 0, 16);
        memset(g32(SHADOW_DIRTY), 0, 16);
        struct game_buffer hb = *buf;
        hb.bits = plane;
        hb.base = NULL;
        hb.dd = NULL;
        hb.locks = 0;
        hb.pitch = pitch;
        hb.width = buf->width * sc;
        hb.neg_height = buf->neg_height * sc;
        memcpy(hb.clip, clip, sizeof(clip));
        for (int i = 0; i < 4; i++) hb.full[i] = buf->full[i] * sc;
        model_draw_body(m, &hb, x * sc, y * sc, flags & ~1);
        work_state(&after, m, 1);
    }
    layer_depth--;
    texture_layer->end();
    return ret;
}

// The model with its colours remapped by `table` (and `colour` as the key): the work Buffer is filled with
// `colour`, the model drawn into it without being copied (flag 8), then copied through the table, and the
// Buffer filled back with 9.
int MODEL_THIS model_draw_special(void *m, struct game_buffer *buf, int x, int y, int colour, const uint8_t *table,
                                  int flags) {
    buffer_fill_all(gbuf(MODEL_BUF), colour);
    int r = model_draw(m, buf, x, y, flags | 8);
    if (r) return r;
    buffer_draw_multi_table_dest(gbuf(MODEL_BUF), buf, colour, x - 0x80, y - 0x80, 1, 1, table);
    buffer_free_data(buf, 1);
    buffer_fill_all(gbuf(MODEL_BUF), 9);
    model_flush(m, flags & 1);
    return 0;
}

// The model in one flat colour (the low byte of `colour` in every entry of the flat table), as the part picker
// shows a part not yet available.
int MODEL_THIS model_draw_unavailable(void *m, struct game_buffer *buf, int x, int y, int colour, int flags) {
    memset(game_at(FLAT_TABLE), colour & 0xff, 0x1800);
    *i32(m, M_FLAGS) |= 8;
    int r = model_draw(m, buf, x, y, flags);
    *i32(m, M_FLAGS) &= ~8;
    return r;
}

// The engine's callback for a part's colours: the flat table, the one table, or the part's own, copied into the
// engine's part state (+ 0x50).
void model_part_colours(void *state, int part) {
    void *m = *(void **)game_at(DRAWING_MODEL);
    void *to = *(void **)((char *)state + 0x50);
    int32_t flags = *i32(m, M_FLAGS);
    if (flags & 8)
        memcpy(to, game_at(FLAT_TABLE), 0x1800);
    else if (flags & 0x10)
        memcpy(to, *(void **)game_at(ONE_TABLE), 0x1800);
    else
        memcpy(to, *(void **)((char *)m + M_TABLES + 4 * part), 0x1800);
}

// ---- Model files -------------------------------------------------------------------------------------------------

// CaviarData: 12 bytes, a word, the file handle while loading and the loaded model.
int32_t *MODEL_THIS caviar_data_ctor(int32_t *d) {
    d[0] = d[1] = d[2] = 0;
    return d;
}

void MODEL_THIS caviar_data_close(int32_t *d) {
    if (d[2]) {
        ((void (*)(int32_t))game_at(CAVIAR_FREE))(d[2]);
        d[2] = 0;
    }
}

// Loads the model file at `path` (freeing one loaded before): 0x10 for no path, 6 if it cannot be opened, 0x17 if
// the engine cannot read it (the file stays open), 0.
int MODEL_THIS caviar_data_init(int32_t *d, const char *path) {
    if (!path) return 0x10;
    caviar_data_close(d);
    d[1] = ((int (*)(const char *, int))game_at(CRT_OPEN))(path, 0x8000);
    if (d[1] == -1) return 6;
    d[2] = (int32_t)(uintptr_t)caviar_load(d[1]);
    if (!d[2]) return 0x17;
    if (d[1]) {
        ((int (*)(int32_t))game_at(CRT_CLOSE))(d[1]);
        d[1] = 0;
    }
    return 0;
}

// ---- The labels and the static initializers ----------------------------------------------------------------------

// The labels: every line of labels.txt's "labels" section, kept in the string table. 1 if the section is missing
// or memory runs out (the old array is freed first either way), 0.
int labels_init(void) {
    char ***labels = (char ***)game_at(LABELS);
    int32_t *count = g32(LABEL_COUNT);
    if (*labels) {
        game_free(*labels);
        *labels = NULL;
    }
    *count = 0;
    if (game_text_open((char *)game_at(LABELS_FILE), (char *)game_at(LABELS_SECTION))) return 1;
    game_text_get();
    *count = game_text_item_number();
    if (!(*labels = game_mem_get((size_t)*count * 4))) return 1;
    for (int i = 0; i < *count; i++) {
        char *s = ((char *(*)(void))game_at(TEXT_STRING))();
        (*labels)[i] = s;
    }
    game_text_close();
    return 0;
}

// The C runtime's initializers for the two work Buffers: each built, with the original's exit handler (which
// destroys it once, guarded by a bit of 0x9b9104) registered.
void model_static_init_1(void) {
    buffer_ctor(gbuf(MODEL_BUF));
    ((int (*)(void *))game_at(CRT_ATEXIT))(game_at(BUF_DTOR_1));
}
void model_static_init_2(void) {
    buffer_ctor(gbuf(SHADOW_BUF));
    ((int (*)(void *))game_at(CRT_ATEXIT))(game_at(BUF_DTOR_2));
}

// ---- Shadow checks ---------------------------------------------------------------------------------------------

extern struct hook_module model_module;

// What an adder may write: the Model and its slots' blocks, from the lowest to the end of the highest (allocated in
// a row by reset; left out with a note when they are not).
static void model_writes(struct hook_writes *w, void *m) {
    hooks_writes_add(w, m, M_SIZE);
    static const size_t sizes[3] = {1, 12, 36};
    uintptr_t lo = UINTPTR_MAX, hi = 0;
    for (int i = 0; i < SLOTS * 3; i++) {
        uintptr_t p = (uintptr_t)*slot(m, i / 3, i % 3);
        if (!p) continue;
        if (p < lo) lo = p;
        if (p + sizes[i % 3] > hi) hi = p + sizes[i % 3];
    }
    if (hi <= lo || hi - lo > 0x100000) return;
    hooks_writes_add(w, (void *)lo, hi - lo);
}

SHADOW_DECLARE_T(int, model_add, (void *m, const void *data, int frame))
SHADOW_WRITER_BODY(int, model_add, (void *m, const void *data, int frame), (m, data, frame), model_writes(&w_, m), "%p, %d",
                   data, frame)
SHADOW_ENTRY_T(&model_module, int, model_add, (void *m, const void *data, int frame), (m, data, frame))

SHADOW_DECLARE_T(int, model_add_tex, (void *m, const void *data, const void *table, int frame))
SHADOW_WRITER_BODY(int, model_add_tex, (void *m, const void *data, const void *table, int frame), (m, data, table, frame),
                   model_writes(&w_, m), "%p, %p, %d", data, table, frame)
SHADOW_ENTRY_T(&model_module, int, model_add_tex, (void *m, const void *data, const void *table, int frame),
               (m, data, table, frame))

SHADOW_DECLARE_T(int, model_add_at, (void *m, const void *data, const float *offset, int frame))
SHADOW_WRITER_BODY(int, model_add_at, (void *m, const void *data, const float *offset, int frame), (m, data, offset, frame),
                   model_writes(&w_, m), "%p, %p, %d", data, (const void *)offset, frame)
SHADOW_ENTRY_T(&model_module, int, model_add_at, (void *m, const void *data, const float *offset, int frame),
               (m, data, offset, frame))

SHADOW_DECLARE_T(int, model_add_at_tex, (void *m, const void *data, const void *table, const float *offset, int frame))
SHADOW_WRITER_BODY(int, model_add_at_tex, (void *m, const void *data, const void *table, const float *offset, int frame),
                   (m, data, table, offset, frame), model_writes(&w_, m), "%p, %p, %p, %d", data, table, (const void *)offset,
                   frame)
SHADOW_ENTRY_T(&model_module, int, model_add_at_tex,
               (void *m, const void *data, const void *table, const float *offset, int frame), (m, data, table, offset, frame))

SHADOW_DECLARE_T(void, model_view, (void *m, const float *pos, const float *mat))
SHADOW_WRITER_BODY(void, model_view, (void *m, const float *pos, const float *mat), (m, pos, mat), WRITES(m, M_SIZE), "%p, %p",
                   (const void *)pos, (const void *)mat)
SHADOW_ENTRY_T(&model_module, void, model_view, (void *m, const float *pos, const float *mat), (m, pos, mat))

SHADOW_DECLARE_T(void, model_light, (void *m, float a, float b, float c))
SHADOW_WRITER_BODY(void, model_light, (void *m, float a, float b, float c), (m, a, b, c), WRITES(m, M_SIZE), "%a, %a, %a",
                   (double)a, (double)b, (double)c)
SHADOW_ENTRY_T(&model_module, void, model_light, (void *m, float a, float b, float c), (m, a, b, c))

SHADOW_DECLARE_T(void, model_scale, (void *m, uint32_t bits))
SHADOW_WRITER_BODY(void, model_scale, (void *m, uint32_t bits), (m, bits), WRITES(m, M_SIZE), "%#x", (unsigned)bits)
SHADOW_ENTRY_T(&model_module, void, model_scale, (void *m, uint32_t bits), (m, bits))

SHADOW_DECLARE_T(float, model_get_scaling, (void *m))
static float check_model_get_scaling(void *m) {
    hooks_nested++;
    float want = orig_model_get_scaling(m);
    hooks_nested--;
    float got = model_get_scaling(m);
    if (memcmp(&got, &want, 4)) hooks_mismatch(&stats_model_get_scaling, "() = %a, original %a", (double)got, (double)want);
    return want;
}
SHADOW_ENTRY_T(&model_module, float, model_get_scaling, (void *m), (m))

// ---- The engine's class set-up and tear-down -------------------------------------------------------------------

// The engine's class set-up (0x6185a0, from WinMain at start): the engine's six memory and file callbacks handed over
// (0x618e10..0x618e90) and, should that fail (a callback missing, or the CPU check), the error text of the "CPU" label
// put together in the string buffer (the message box that showed it has been patched out of the 2.0 executable, so the
// text is left there); the "no MMX" profile switch read (set, it makes the engine use its plain span drawers), or
// written when absent; the work Buffers (the model and its shadow, 256 by 256) and the depth rows (0x20000 bytes, all
// 0xffff) made; and the engine's context over the model Buffer, with the colour callback, the clip rectangle and the
// row tables of the depth rows set. Answers 0, 4 when a Buffer or the depth rows can't be made, 0x17 when the context
// can't. Its BasePop (only for the error text) is taken apart the original's three ways.
enum {
    POP_SIZE = 0x3230,
    POP_LIST = 0x2180,       // a StringStruct of the popup's text lines: head +8, current +0xc, count +0x10, index +0x14
    STRBUF = 0x9b86a0,
    CPU_KIND = 0x9c0830,
    DRAW_DESC = 0x9bb448,    // the target the context draws into: the Buffer's bits, the depth rows, the sizes, ...
    S_CAVIAR = 0x697228, S_CPU = 0x697214,  // the error's script file and label
    S_INI_SECTION = 0x697260, S_INI_KEY = 0x697248, S_INI_FILE = 0x697230,
    S_INI_W_SECTION = 0x6972a0, S_INI_W_KEY = 0x697288, S_INI_W_VALUE = 0x697284, S_INI_W_FILE = 0x69726c,
    IMP_PROFILE_INT = 0x669148, IMP_PUT_PROFILE = 0x669104,
    S_SPACE = 0x682820,
};
typedef void(__attribute__((thiscall)) * pop_method)(void *);
static void pm(uint32_t addr, uint8_t *o) { ((pop_method)game_at(addr))(o); }
static char *crt_cat(char *d, const char *s) { return ((char *(*)(char *, const char *))game_at(0x645470))(d, s); }
static int crt_abs(int v) { return ((int (*)(int))game_at(0x644f3a))(v); }
static char *text(uint32_t a) { return (char *)game_at(a); }
static uint8_t *link(uint8_t *node, int off) { return *(uint8_t **)(node + off); }

// The popup's destructor as inlined after a failed Buffer (`lists` 1: the lists by their own destructors) or failed
// depth rows (0: the combined widget's).
static void setup_pop_end(uint8_t *pop, int lists) {
    *(uint32_t *)pop = game_va(0x6698d4);
    *(uint32_t *)(pop + 0x444) = game_va(0x6698cc);
    pm(0x600f00, pop);
    pm(0x5fa870, pop + 0x3098);
    if (lists) {
        pm(0x406910, pop + 0x2358);
        pm(0x608e10, pop + 0x2d70);
        pm(0x5d4dd0, pop + 0x2358);
    } else {
        pm(0x406af0, pop + 0x21d0);
    }
    pm(0x406820, pop + 0x2180);
    pm(0x406820, pop + 0x2150);
    pm(0x5e3820, pop + 0x2118);
    pm(0x406880, pop + 0x15a8);
    pm(0x406880, pop + 0xa5c);
    pm(0x5d45b0, pop + 0xa28);
    pm(0x5d4dd0, pop);
}

static int model_class_setup(void) {
    static uint8_t pop[POP_SIZE] __attribute__((aligned(16)));
    ((void *(__attribute__((thiscall)) *)(void *))game_at(0x600860))(pop);
    uint32_t cbs[6] = {game_va(0x618e10), game_va(0x618e20), game_va(0x618e30),
                       game_va(0x618e50), game_va(0x618e70), game_va(0x618e90)};
    char failed = (char)((int (*)(const uint32_t *, int))game_at(0x6392e0))(cbs, 1);
    uint8_t cpu = *(uint8_t *)game_at(CPU_KIND);
    if (failed && (cpu == 0 || cpu > 5)) {
        ((int(__attribute__((thiscall)) *)(void *, char *, char *, int, char *, int, void *))game_at(0x601bf0))(
            pop, text(S_CAVIAR), text(S_CPU), -1, NULL, 0, NULL);
        uint8_t *list = pop + POP_LIST;
        char *buf = text(STRBUF);
        int32_t *l = (int32_t *)list;  // [2] head, [3] current, [4] count, [5] index
        int count = l[4];
        buf[0] = 0;
        uint8_t *cur;
        // The list put on the line before its first (the inlined "go to -1"): from the head, one step back.
        if (count - 1 >= -1) {
            l[3] = l[2];
            if (crt_abs(-1) <= l[4]) {
                int n = crt_abs(-1);
                cur = (uint8_t *)(uintptr_t)l[3];
                for (; n > 0; n--) {
                    cur = link(cur, 0x10);
                    l[3] = (int32_t)(uintptr_t)cur;
                }
                count = l[4];
                l[5] = count - 1;
            } else {
                cur = (uint8_t *)(uintptr_t)l[3];
                count = l[4];
            }
        } else {
            cur = (uint8_t *)(uintptr_t)l[3];
        }
        for (int i = 0; i < count; i++) {
            if (i) cur = (uint8_t *)(uintptr_t)l[3];
            if (l[2]) {
                int idx = l[5] + 1;
                cur = link(cur, 0xc);
                l[3] = (int32_t)(uintptr_t)cur;
                l[5] = idx == count ? 0 : idx;
            }
            const char *line = NULL;
            if (cur) line = *(const char **)(((uint8_t *(__attribute__((thiscall)) *)(void *))game_at(0x402530))(list) + 4);
            crt_cat(buf, line);
            crt_cat(buf, text(S_SPACE));
            count = l[4];
        }
    }
    typedef int(__attribute__((stdcall)) * profile_int_fn)(const char *, const char *, int, const char *);
    typedef int(__attribute__((stdcall)) * put_profile_fn)(const char *, const char *, const char *, const char *);
    if ((*(profile_int_fn *)game_at(IMP_PROFILE_INT))(text(S_INI_SECTION), text(S_INI_KEY), 0, text(S_INI_FILE)))
        *(uint8_t *)game_at(CPU_KIND) = 1;
    else
        (*(put_profile_fn *)game_at(IMP_PUT_PROFILE))(text(S_INI_W_SECTION), text(S_INI_W_KEY), text(S_INI_W_VALUE),
                                                      text(S_INI_W_FILE));
    if (buffer_init(gbuf(MODEL_BUF), 0x100, 0x100, 0, NULL) || buffer_init(gbuf(SHADOW_BUF), 0x100, 0x100, 0, NULL)) {
        setup_pop_end(pop, 1);
        return 4;
    }
    void *depth = ((void *(*)(size_t))game_at(0x5d4510))(0x20000);
    *(void **)game_at(DEPTH_BUF) = depth;
    if (!depth) {
        setup_pop_end(pop, 0);
        return 4;
    }
    buffer_fill_all(gbuf(MODEL_BUF), 9);
    buffer_fill_all(gbuf(SHADOW_BUF), 0);
    caviar_fill16(depth, 0xffff, 0x10000);
    int32_t *d = g32(DRAW_DESC);
    d[1] = (int32_t)(uintptr_t)depth;
    d[0] = *g32(MODEL_BUF + 0x54);
    d[5] = *g32(SHADOW_BUF - 0x100);  // 0x9b95b0
    d[3] = 0x100, d[4] = 0x100;
    *(uint8_t *)(d + 8) = 1;
    d[2] = *g32(SHADOW_BUF + 0x54);
    d[7] = *g32(0x9b9b58);
    d[6] = 0x100;
    void *ctx = ((void *(*)(uint32_t, const void *, const void *, void *, int))game_at(0x6393c0))(
        0, game_at(FLAT_TABLE), game_at(FLAT_TABLE), d, 0x80);
    *(void **)game_at(CAVIAR) = ctx;
    if (!ctx) {
        pm(0x4064d0, pop);
        return 0x17;
    }
    *i32(caviar(), 0x58) = (int32_t)game_va(0x618da0);
    *i32(caviar(), 0x38) = 0;
    *i32(caviar(), 0x3c) = 0;
    *i32(caviar(), 0x40) = 0xff;
    *i32(caviar(), 0x44) = 0xff;
    *i32(caviar(), 0x48) = 0x100;
    *i32(caviar(), 0x4c) = 0x100;
    int32_t row = *g32(DEPTH_BUF), off = 0;
    for (int i = 0; i < 0x100; i++) {
        (*(int32_t **)(caviar() + 0x60))[i] = row;
        row += 0x100;
        (*(int32_t **)(caviar() + 0x64))[i] = off;
        off += 0x100;
    }
    g32(DIRTY)[0] = 0, g32(DIRTY)[2] = 0, g32(DIRTY)[3] = 0, g32(DIRTY)[1] = 0;
    g32(SHADOW_DIRTY)[0] = 0, g32(SHADOW_DIRTY)[2] = 0, g32(SHADOW_DIRTY)[3] = 0, g32(SHADOW_DIRTY)[1] = 0;
    pm(0x4064d0, pop);
    return 0;
}

// The tear-down (0x618d20, at exit): the work Buffers closed, the depth rows freed, the context's three callback words
// cleared and the context freed; then the engine's class close.
static void model_class_close(void) {
    if (caviar()) {
        buffer_close(gbuf(MODEL_BUF));
        buffer_close(gbuf(SHADOW_BUF));
        void *depth = *(void **)game_at(DEPTH_BUF);
        if (depth) {
            ((void (*)(void *))game_at(0x644ef2))(depth);
            *(void **)game_at(DEPTH_BUF) = NULL;
        }
        (*(int32_t **)(caviar() + 4))[0] = 0;
        (*(int32_t **)(caviar() + 4))[1] = 0;
        (*(int32_t **)(caviar() + 4))[2] = 0;
        ((void (*)(void *))game_at(0x639630))(caviar());
        *(void **)game_at(CAVIAR) = NULL;
    }
    ((void (*)(void))game_at(0x639380))();
}

// The sweep: the adders over the map's Model with the model data blocks the art loader fills (the CaviarData objects
// its constructor 0x44cbd0 builds, at these addresses), a few slot counts and frames, offsets and a table; the camera
// setters with made-up values. The Model is put back after.
enum { MAP_MODEL = 0x8cc828 };
static const uint32_t caviar_datas[] = {
    0x7592d0, 0x759310, 0x75ad78, 0x75aed0, 0x75aef0, 0x75af00, 0x75afc0, 0x75b848, 0x76ebd0, 0x76ebe0, 0x7765b0,
    0x779230, 0x7792a0, 0x779560, 0x7795a0, 0x779608, 0x7796a0, 0x77a578, 0x77a5b8, 0x7871c0, 0x787e48, 0x787e60,
    0x788028, 0x7880c0, 0x789a50, 0x789b58, 0x78a300, 0x78a490, 0x78a500, 0x78a510, 0x78a5e0, 0x78a600, 0x78a640,
    0x78b720, 0x78b740, 0x78e968, 0x791d68, 0x799228, 0x799e38, 0x79a640, 0x79a6a0, 0x79a6b0, 0x79a6f0, 0x79a700,
    0x7a6820, 0x7a7900, 0x7ab3f0, 0x7abfc0, 0x7ac030, 0x7acc10, 0x7acc90, 0x7acca0, 0x7accb0, 0x7accc0, 0x7acd60,
    0x7acf90, 0x7ad040, 0x7ad0e0, 0x7ad120, 0x7ad130, 0x7ad170,
};

// A model whose tables are all there (some of the blocks hold none, or a model of another layout).
static int usable(const struct caviar_model *cm) {
    if (!cm || cm->frames <= 0 || cm->parts <= 0 || cm->parts > SLOTS || !cm->pairs || !cm->part || !cm->table) return 0;
    for (int i = 0; i < cm->parts; i++)
        if (!cm->part[i].colour || !cm->part[i].offset || !cm->part[i].matrix) return 0;
    return 1;
}

static int model_ready(void *m) {
    for (int i = 0; i < SLOTS * 3; i++)
        if (!*slot(m, i / 3, i % 3)) return 0;
    return 1;
}

static void model_sweep(void) {
    static unsigned slice;
    unsigned s = slice++;
    void *m = game_at(MAP_MODEL);
    if (!model_ready(m)) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    static uint8_t saved[M_SIZE];
    memcpy(saved, m, M_SIZE);
    static const int32_t starts[] = {0, 1, 37, 150, 199, 200};
    float offset[3] = {(float)(int)(s % 7) - 3.0f, 0.25f * (float)(int)(s % 5), -1.5f};
    const uint8_t *table = game_at(FLAT_TABLE);
    for (size_t j = s % 4; j < sizeof caviar_datas / sizeof caviar_datas[0]; j += 4) {
        const void *data = game_at(caviar_datas[j]);
        struct caviar_model *cm = model_of(data);
        if (!usable(cm)) continue;
        for (int k = 0; k < 6; k++) {
            int frame = (int)(s * 3 + (unsigned)k);
            *i32(m, M_COUNT) = starts[k];
            check_model_add(m, data, frame);
            *i32(m, M_COUNT) = starts[(k + 1) % 6];
            check_model_add_tex(m, data, table, frame);
            *i32(m, M_COUNT) = starts[(k + 2) % 6];
            check_model_add_at(m, data, offset, frame);
            *i32(m, M_COUNT) = starts[(k + 3) % 6];
            check_model_add_at_tex(m, data, table, offset, frame);
        }
    }
    check_model_add(m, NULL, 0);
    check_model_add_at(m, game_at(caviar_datas[0]), NULL, 0);
    check_model_add_at_tex(m, game_at(caviar_datas[0]), NULL, offset, 0);
    float pos[3] = {1.0f, (float)s, -2.5f}, mat[9] = {0.5f, 1, 2, 3, 4, 5, 6, 7, (float)s};
    check_model_view(m, pos, mat);
    check_model_view(m, NULL, mat);
    for (int k = 0; k < 8; k++) check_model_light(m, (float)k * 0.785f, offset[1], (float)(int)(s % 13) * -0.3f);
    check_model_scale(m, 0x3f400000u + s);
    check_model_get_scaling(m);
    memcpy(m, saved, M_SIZE);
    hooks_sweeping = sweeping;
}

static const struct hook model_hooks[] = {
    UI_HOOK(0x616a00, labels_init, 0xa1, 0xf8, 0x90, 0x9b, 0x00),                         // mov eax, [0x9b90f8]
    UI_HOOK(0x616aa0, model_static_init_1, 0xb9, 0x08, 0x91, 0x9b, 0x00),                 // mov ecx, 0x9b9108
    UI_HOOK(0x616ae0, model_static_init_2, 0xb9, 0xb0, 0x96, 0x9b, 0x00),                 // mov ecx, 0x9b96b0
    UI_HOOK(0x616bd0, caviar_data_init, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),              // push esi; push edi; mov edi, [esp+12]
    UI_HOOK(0x616da0, model_ctor, 0x8b, 0xc1, 0x56, 0xbe, 0xc8, 0x00, 0x00, 0x00),           // mov eax, ecx; push esi; mov esi, 200
    UI_HOOK(0x617020, model_close, 0x53, 0x55, 0x8b, 0xe9, 0x56, 0x57),                     // push ebx; push ebp; mov ebp, ecx; ...
    UI_HOOK(0x616bc0, caviar_data_ctor, 0x8b, 0xc1, 0x33, 0xc9, 0x89, 0x08),                // mov eax, ecx; xor ecx, ecx; mov [eax], ecx
    UI_HOOK(0x616c60, caviar_data_close, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x08),               // push esi; mov esi, ecx; mov eax, [esi+8]
    UI_HOOK(0x616de0, model_reset, 0x83, 0xec, 0x0c, 0x53, 0x55, 0x56, 0x57),             // sub esp, 12; push ebx; push ebp; ...
    UI_HOOK(0x6171a0, model_draw_special, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x18),            // push ebx; push ebp; mov ebp, [esp+0x18]
    UI_HOOK(0x617230, model_draw, 0x83, 0xec, 0x74, 0x53, 0x55),                          // sub esp, 0x74; push ebx; push ebp
    UI_HOOK(0x617620, model_draw_unavailable, 0x8b, 0x44, 0x24, 0x10, 0x56),              // mov eax, [esp+16]; push esi
    HOOK(0x617920, model_add_at, 0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x57),               // sub esp, 8; push ebx; ...
    HOOK(0x617aa0, model_add_at_tex, 0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x57),           // sub esp, 8; push ebx; ...
    HOOK(0x617f20, model_add, 0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x10),                  // push ecx; push ebx; push ebp; mov ebp, [esp+16]
    HOOK(0x618080, model_add_tex, 0x51, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x14),        // push ecx; push ebx; ...; mov esi, [esp+20]
    HOOK(0x6182a0, model_view, 0x8b, 0x54, 0x24, 0x04, 0x85, 0xd2),                       // mov edx, [esp+4]; test edx, edx
    HOOK(0x618370, model_light, 0x83, 0xec, 0x0c, 0x8b, 0x44, 0x24, 0x10),                // sub esp, 12; mov eax, [esp+16]
    HOOK(0x6183b0, model_scale, 0x8b, 0x44, 0x24, 0x04, 0x89, 0x81, 0xd5, 0x00, 0x00, 0x00),  // mov eax, [esp+4]; mov [ecx+0xd5], eax
    HOOK(0x6183c0, model_get_scaling, 0xd9, 0x81, 0xd5, 0x00, 0x00, 0x00),                // fld dword [ecx+0xd5]
    UI_HOOK(0x618430, model_set_mode, 0xa1, 0x78, 0xb4, 0x9b, 0x00),                      // mov eax, [0x9bb478]
    UI_HOOK(0x618470, model_flush, 0x8b, 0x15, 0x00, 0x91, 0x9b, 0x00),                   // mov edx, [0x9b9100]
    UI_HOOK(0x618da0, model_part_colours, 0x8b, 0x0d, 0x70, 0xb4, 0x9b, 0x00),            // mov ecx, [0x9bb470]
    UI_HOOK(0x6185a0, model_class_setup, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00),             // mov eax, fs:[0]
    UI_HOOK(0x618d20, model_class_close, 0xa1, 0x78, 0xb4, 0x9b, 0x00),                   // mov eax, [0x9bb478]
};

struct hook_module model_module = {"model", model_hooks, HOOK_COUNT(model_hooks), model_sweep, NULL, -1};
