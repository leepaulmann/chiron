// The Caviar voxel engine, the library that loads the 3-D unit models (.cvr files) and draws them for the Model
// (model.c): the model loader and its chunk readers (0x6381f0..0x6392db), the class and context set-up and
// tear-down (0x6392e0..0x639693, 0x63ad60..0x63af4f, 0x63f9b0), the camera (0x6396a0), the render pass
// (0x639e60) with its extent pass (0x63a280) and the per-object splat set-up (0x63e950 for the model, 0x63f000
// for its shadow, 0x63f5e0 for the extent), the bounds of a scene (0x63a6f0, 0x63a9d0), the fixed-point matrix
// and step tables (0x63fa80, 0x6401b0, 0x6404f0), the light's shade index (0x63fca0, 0x63fe00, 0x63ffe0) and the
// 16-bit row fill (0x63af60) and the CPU check (0x63e860). Reimplemented from terranx.exe 2.0's disassembly.
//
// What stays the original's: the span drawers the splat set-up calls through the context (0x664000..0x668069, in the
// self-modifying section _SELFMOD, hand-written assembly that draws the voxels into the work Buffers and the depth
// rows; the context's set-up stores their addresses, as the original's does, and the render pass calls the
// context's per-frame set-up through it) and the C runtime's floor (0x647851), the
// two-argument math call (0x650231, the shadow's lengths) and the one-argument intrinsic (0x647ab0, the light's
// elevation), all called by address so that their results are bit for bit the original's.
//
// Floats. All of the engine's arithmetic is x87 code. As in vecmath.c, the arithmetic here is long double in the
// original's order of operations, and every float the original stores and reloads goes through rf() (a store to
// a volatile float). The original often keeps a product on the stack after storing it and goes on with the
// unrounded value (the camera's scale and the shadow's light factors, the bounds' corner sums, the shadow
// extent's radius); those stay long double here. Truncations are the C runtime's _ftol (ftol(): fistp of a
// 64-bit integer with the rounding mode set to chop, the low half kept), and the 8.8 fixed-point roundings add
// 0.5 or -0.5 by the sign before it (rnd()). fpatan and the CRT calls are inline assembly or calls by address.
// Comparisons keep the original's treatment of NaN (x87 sets C0 and C3 for an unordered compare, so a test of C0
// alone is "less than or unordered").
//
// Where the original differs from what one might expect, kept here: the render pass spins for ever if it is
// entered again while running (a busy flag, never cleared on a re-entry); the loader leaks the model when a chunk
// fails to read, and its "model" chunk checks the count of parts against a counter that starts as the model's
// address (so a file whose part list has no count chunk fails the check); a part's frame-header chunk allocates
// the size the header gives but reads the chunk's size; the old-format palette chunk (version 7 or less)
// expands 16 shade rows into 24 by taking row 2k/3; the 16-bit fill rotates its pattern by one bit, not eight,
// when it starts at an odd address (the game only fills with 0xffff); the extent and bounds of a shadow scale only
// the first two rows of its matrix; the shadow's off-screen test uses the radius both unrounded and rounded to a
// float; the bounds' third edge is scaled by a factor rounded to a float, the first two by unrounded ones; a
// single-block object's screen rectangle is offset by the truncated position, not the position its voxels are
// placed at. The morph chunk (0x4050002) reads its part index from a stack word that only an earlier index chunk
// sets (here it starts at 0), and its shift is the head's second word; a part's colour chunk (0x4040301) reads a
// byte a frame, whatever the chunk's size.
//
// Hooks. The game reaches the engine through a few entry points; five are hooked here as UI_HOOKs (no shadow
// check: the same code runs in on and shadow mode): the loader (from the Model's CaviarData), the context set-up
// (from the engine's class set-up at start, 0x6185a0, which is model.c's), the render pass, the bounds and
// the 16-bit fill (from model.c, which calls them directly, and at start). The pieces under them are reached only
// from these, which call Chiron's code directly; they are hooked too where a planted wrong value showed in a scene:
// the loader's lod pick, allocation, reads and its version, name, header, model, part, frame-header and part-frame
// chunks (artload's art_models), the camera, the extent, the box, the splat set-ups, the fixed-point matrix, block
// rectangle and step tables and the shade index (selpart_armor's pixels, or mapdraw's pixels and md_ hashes; the
// splats call the block rectangle 0x6401b0 and the steps 0x6404f0 by their game addresses, so that their hooks
// run, and datalink_parts' unit pictures show a plant in either), and
// the span set-up 0x63ad60 that the game's CPU kind picks (Alpha Centauri.ini's ForceOldVoxelAlgorithm=1 makes the
// kind 1 whatever the CPU check finds). The rest, which no game model reaches (the part's extra chunk 0x638f30,
// the morph chunk 0x639090 and the old palette 0x6391f0, which no model file has; the two view normals 0x63fe00 and
// 0x63ffe0; the other span set-up 0x63ae20, CPU kinds 3 and 5 only; the row tables 0x63f9b0, which the class set-up
// writes over; the error text 0x639390; the class set-up 0x6392e0 and the CPU check 0x63e860, at start; the model
// free 0x638430 and the context free 0x639630; the per-frame set-ups 0x63aee0, 0x63af00, 0x63af20 and 0x63af40 that
// the span set-up stores in the context, which write the engine's words into the span drawers' code, and of which
// only 0x63aee0 is reached by the game's 16-bit models), is hooked and checked by cvr_life.scene (`host cvr_life V`,
// cvrstate.c), which runs them by the game's addresses with recorder callbacks and made-up model files; the class
// set-up and the free are also reached by caviar_life.scene. The class close (0x639380) is a lone ret, too short
// to hook.

// Checks. The loader and the context set-up allocate and read files, and the render pass and the splats draw
// through the span drawers into the work Buffers, so they have no shadow check and are compared by the scenes that
// draw models (mapdraw's md_ hashes, vehdraw_*, vehanim, datalink_parts, designwin_*, selpart_armor) and by
// artload's art_hash (the loaded models). Every function here was also compared with the original bit for bit, by
// a harness outside the repository that maps terranx.exe and runs both on the same memory at both precision
// controls (0x27f and 0x37f): the loader and free on every model file, the rest on random scenes, cameras,
// matrices and objects from those models (game globals, the arguments' memory and the calls into the span drawers
// compared).
#include "caviar.h"

#include <stddef.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "vecmath.h"
#include "../ui/ui.h"

typedef long double ld;

enum {
    // The engine's callbacks, set by caviar_init: allocate, free, read, (unused), seek, (unused).
    CB_ALLOC = 0x9c0b80,
    CB_FREE = 0x9c0b84,
    CB_READ = 0x9c0b88,
    CB_SEEK = 0x9c0b90,
    CHUNK_HOOK = 0x9c0834,  // a callback for the 0xf000000 chunk, cleared by caviar_init
    CB_UNUSED = 0x9c0b78,   // cleared by caviar_init
    CPU_KIND = 0x9c0830,    // byte, 1..5, from the CPU check
    ERROR_TEXT = 0x9c0d60,  // the last error's text
    CONTEXTS = 0x9be69c,    // contexts made and not freed
    BUSY = 0x9be6c4,        // byte: the render pass is running

    // Error texts: pointers to strings, and strings.
    ERR_FORMAT = 0x6989d0,  // char *: not a model file / bad chunk
    ERR_READ = 0x6989d4,
    ERR_MEMORY = 0x6989d8,
    ERR_HOOK = 0x6989e0,
    ERR_DEPTH = 0x698a9c,   // char *: an unknown pixel depth
    TXT_COUNT = 0x698a58,   // the part count does not match
    TXT_NO_CALLBACKS = 0x698afc,
    TXT_CALLBACK = 0x698ad8,
    TXT_CPU = 0x698ae8,
    TXT_NO_COLOURS = 0x698b58,
    TXT_NO_CONTEXT = 0x698b44,
    TXT_NO_TABLE = 0x698b2c,
    TXT_NO_SHADES = 0x698b10,
    TXT_NO_ROWS = 0x698df0,  // 27 bytes, copied by caviar_rows

    // The camera's globals.
    G_MAT = 0x9c0ad8,       // float[9]: the view's rotation times the scene's, scaled
    G_POS = 0x9c0acc,       // float[3]: the scene's place in the view
    G_PERSP = 0x9c0afc,     // float: the perspective factor
    G_SCALE = 0x9c0b00,     // float: screen pixels per unit
    G_DEPTH = 0x9c0b04,     // float: depth units per unit
    G_CLIP = 0x9c0b08,      // int[6]: the model's clip rectangle (left, top, right, bottom, width, height)
    G_SPOS = 0x9c0b20,      // float[3]: the shadow's place
    G_SMAT = 0x9c0b2c,      // float[9]: the shadow's matrix
    G_SX = 0x9c0b50,        // float: the shadow's horizontal and vertical lengths
    G_SY = 0x9c0b54,
    G_SCLIP = 0x9c0b58,     // int[6]: the shadow's clip rectangle
    SHADOW_MAT = 0x698a78,  // float[9]: the shadow's projection, two of whose elements the camera sets

    // The splats' globals.
    G_FMAT = 0x9c0a7c,      // float[9]: the matrix times 256
    G_FIX = 0x9c0a40,       // short[6] and int[3]: the matrix in 8.8 fixed point
    G_FIX_Z = 0x9c0a4c,
    G_INV = 0x9c0aa0,       // float[9]: the matrix's inverse
    G_INV_SET = 0x9c0ac4,
    G_NORMAL_SET = 0x9c0ac8,
    G_LIGHT = 0x9c0a64,     // float[3]: the light in the object's space
    G_NORMAL = 0x9c0a70,    // int[3]: the view direction in the object's space, times 256
    G_OCTANT = 0x9c0b74,    // the view direction's octant bit
    G_SHADE = 0x9be6a0,     // the light's shade index
    G_SHADE_TABLE = 0x6a5a00,
    G_STEPS = 0x9c0840,     // the 26 neighbour steps, 16 bytes each
    G_STEP_FLOATS = 0x9c09e0,
    G_STEP_PACKED = 0x9c0ba0,
    G_SHADOW_TABLE = 0x9be6c0,

    // The render pass's copies of the context and target.
    G_COLOURS = 0x9be6bc,
    G_ROWS = 0x9c0a18,
    G_ROW_OFFSETS = 0x9c082c,
    G_DEPTH_FLAG = 0x9c0a1c,
    G_SPAN = 0x9c09f8,
    G_PITCH = 0x9be6b0,
    G_DEPTH_PITCH = 0x9be6b4,
    G_T1C = 0x9be6b8,
    G_T0 = 0x9be6a8,
    G_T4 = 0x9be6a4,
    G_T8 = 0x9be6ac,

    // Constants.
    C_LOD = 0x670fe8,       // 1.4142
    C_OLD_FORMAT = 0x670fec,  // 7.0
    C_ZERO = 0x670ff8,
    C_MINUS_ONE = 0x670ffc,
    C_ONE = 0x671000,
    C_MINUS_HALF = 0x671004,
    C_MINUS_TINY = 0x671008,  // -1e-6
    C_TINY = 0x67100c,        // 1e-6
    C_HALF = 0x671010,
    C_128 = 0x671014,
    C_256 = 0x671038,
    C_ZERO_2 = 0x67103c,
    C_ROUND_NEG = 0x671040,  // -0.5
    C_ROUND_POS = 0x671044,  // 0.5
    C_ONE_2 = 0x671048,
    C_MINUS_2PI = 0x67104c,
    C_ELEVATION = 0x671050,
    C_AZIMUTH = 0x671054,

    // Game code called by address.
    CPU_CHECK = 0x63e860,
    CRT_FLOOR = 0x647851,
    CRT_MATH2 = 0x650231,
    CRT_MATH1 = 0x647ab0,
};

#define TINY_POS 0x358637bdu  // 1e-6
#define TINY_NEG 0xb58637bdu  // -1e-6

// ---- Helpers --------------------------------------------------------------------------------------------------

static float rf(ld x) {
    volatile float f = (float)x;
    return f;
}
static double rd(ld x) {
    volatile double d = (double)x;
    return d;
}
static float getf(const void *p, int off) {
    float f;
    memcpy(&f, (const char *)p + off, 4);
    return f;
}
static void setf(void *p, int off, float f) { memcpy((char *)p + off, &f, 4); }
static int32_t get32(const void *p, int off) {
    int32_t v;
    memcpy(&v, (const char *)p + off, 4);
    return v;
}
static void set32(void *p, int off, int32_t v) { memcpy((char *)p + off, &v, 4); }
static int16_t get16(const void *p, int off) {
    int16_t v;
    memcpy(&v, (const char *)p + off, 2);
    return v;
}
static void *getp(const void *p, int off) { return (void *)(uintptr_t)(uint32_t)get32(p, off); }
static float gf(uint32_t addr) { return getf(game_at(addr), 0); }
static void sgf(uint32_t addr, float f) { setf(game_at(addr), 0, f); }
static int32_t g32(uint32_t addr) { return get32(game_at(addr), 0); }
static void sg32(uint32_t addr, int32_t v) { set32(game_at(addr), 0, v); }
static float *gfp(uint32_t addr) { return (float *)game_at(addr); }

// _ftol: truncation toward zero through a 64-bit integer, the low half kept.
static int32_t ftol(ld x) {
    uint16_t cw, chop;
    int64_t r;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    chop = cw | 0xc00;
    __asm__ volatile("fldcw %1\n\tfistpll %0\n\tfldcw %2" : "=m"(r) : "m"(chop), "m"(cw), "t"(x) : "st");
    return (int32_t)r;
}
// x plus 0.5 or -0.5 by its sign (a NaN takes -0.5), truncated.
static int32_t rnd(ld x) {
    ld h = !(x >= (ld)gf(C_ZERO_2)) ? gf(C_ROUND_NEG) : gf(C_ROUND_POS);
    return ftol(x + h);
}
// A float times 256, rounded so.
static int32_t rnd256(float v) { return rnd((ld)v * gf(C_256)); }

static ld x87_fpatan(ld y, ld x) {
    ld r;
    __asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)");
    return r;
}
static ld crt_floor(ld x) { return ((ld(*)(double))game_at(CRT_FLOOR))(rd(x)); }
static ld crt_math2(float a, float b) { return ((ld(*)(double, double))game_at(CRT_MATH2))(a, b); }
// The intrinsic takes its argument on the x87 stack and leaves its answer there.
static ld crt_math1(ld x) {
    void *fn = game_at(CRT_MATH1);
    __asm__ volatile("call *%1" : "+t"(x) : "r"(fn) : "eax", "ecx", "edx", "memory");
    return x;
}

typedef void *(*alloc_fn)(int);
typedef void (*free_fn)(void *);
typedef int (*read_fn)(int, void *, int);
typedef int (*seek_fn)(int, int, int);
static void *cb_alloc(int n) { return ((alloc_fn)getp(game_at(CB_ALLOC), 0))(n); }
static void cb_free(void *p) { ((free_fn)getp(game_at(CB_FREE), 0))(p); }
static int cb_read(int h, void *buf, int n) { return ((read_fn)getp(game_at(CB_READ), 0))(h, buf, n); }
static int cb_seek(int h, int n, int whence) { return ((seek_fn)getp(game_at(CB_SEEK), 0))(h, n, whence); }

// ---- Loading --------------------------------------------------------------------------------------------------

// 0x639390: the error text.
static void set_error(const char *text) { strcpy((char *)game_at(ERROR_TEXT), text); }
static const char *text_at(uint32_t addr) { return (const char *)game_at(addr); }
static const char *text_ptr(uint32_t addr) { return (const char *)getp(game_at(addr), 0); }

// 0x638620: allocates n bytes into *out; -1 (with the error text) if it cannot.
static int alloc_into(int n, void *out) {
    void *p = cb_alloc(n);
    set32(out, 0, (int32_t)(uintptr_t)p);
    if (!p) {
        set_error(text_ptr(ERR_MEMORY));
        return -1;
    }
    return 0;
}

// 0x638650: reads n bytes, as many calls as it takes (a read of nothing tries again); -1 on an error.
static int read_all(int h, void *buf, int n) {
    for (int got = 0; got < n;) {
        int r = cb_read(h, (char *)buf + got, n - got);
        if (r < 0) {
            set_error(text_ptr(ERR_READ));
            return -1;
        }
        got += r;
    }
    return 0;
}

// A chunk's header.
struct chunk {
    int32_t id, size;
};

// 0x6386b0: the version.
static int read_version(int h, char *m) { return read_all(h, m + 8, 4) ? -1 : 0; }

// A text chunk's body into a new block, ended by a 0.
static int read_text(int h, void *slot, int n) {
    if (alloc_into(n + 1, slot)) return -1;
    if (read_all(h, getp(slot, 0), n)) return -1;
    ((char *)getp(slot, 0))[n] = 0;
    return 0;
}
// A chunk's body into a new block of `alloc` bytes, `n` read.
static int read_block(int h, void *slot, int alloc, int n) {
    if (alloc_into(alloc, slot)) return -1;
    return read_all(h, getp(slot, 0), n) ? -1 : 0;
}
// An unknown chunk is skipped.
static int skip_chunk(int h, int n) {
    if (cb_seek(h, n, 1) < 0) {
        set_error(text_ptr(ERR_FORMAT));
        return -1;
    }
    return 0;
}
// The next chunk's header, and what is left of the enclosing chunk after it (-1, with the error text, if it
// overruns).
static int next_chunk(int h, struct chunk *c, int *left) {
    if (read_all(h, c, 8)) return -1;
    *left -= c->size;
    if (*left < 0) {
        set_error(text_ptr(ERR_FORMAT));
        return -1;
    }
    return 0;
}

// 0x6391f0: an old-format palette: two bytes, 0x300 of colours, 16 rows of shades read and 24 written, row k of
// the 24 being row 2k/3 of the 16.
static int read_old_palette(int h, uint8_t *dst) {
    uint8_t rows[0x1000];
    if (read_all(h, dst, 1)) return -1;
    if (read_all(h, dst + 1, 1)) return -1;
    if (read_all(h, dst + 2, 0x300)) return -1;
    if (read_all(h, rows, 0x1000)) return -1;
    for (int c = 0; c < 0x100; c++)
        for (int k = 0; k < 24; k++) dst[0x302 + c + 0x100 * k] = rows[(2 * k / 3) * 0x100 + c];
    return 0;
}

// 0x6386d0: the model's name.
static int read_name(int h, char *m, int size) { return read_text(h, m + 0xc, size - 8); }

// 0x638720: the header chunk's parts: a text, the palette and another block.
static int read_header(int h, char *m, int size) {
    int left = size - 8;
    while (left) {
        struct chunk c;
        if (next_chunk(h, &c, &left)) return -1;
        int n = c.size - 8;
        switch (c.id) {
        case 0x1010000:
            if (read_text(h, m + 0x10, n)) return -1;
            break;
        case 0x1020000:
            if (!((ld)getf(m, 8) > (ld)gf(C_OLD_FORMAT))) {
                if (alloc_into(0x1b02, m + 0x14)) return -1;
                if (read_old_palette(h, getp(m, 0x14))) return -1;
            } else if (read_block(h, m + 0x14, n, n))
                return -1;
            break;
        case 0x1030000:
            if (read_block(h, m + 0x18, n, n)) return -1;
            break;
        default:
            if (skip_chunk(h, n)) return -1;
        }
    }
    return 0;
}

// 0x638cc0: a part's frame header (two words: a size and a block).
static int read_frame_header(int h, char *rec, int size) {
    int left = size - 8;
    while (left) {
        struct chunk c;
        if (next_chunk(h, &c, &left)) return -1;
        int n = c.size - 8;
        switch (c.id) {
        case 0x4040201: {
            int want = get32(rec, 0);
            if (read_block(h, rec + 4, want ? want : n, n)) return -1;
            break;
        }
        case 0x4040202:
            if (read_all(h, rec, n)) return -1;
            break;
        default:
            if (skip_chunk(h, n)) return -1;
        }
    }
    return 0;
}

// 0x638de0: a part's colours, offsets (12 bytes a frame) and matrices (36 bytes a frame).
static int read_part_frames(int h, char *rec, int size, int frames) {
    int left = size - 8;
    while (left) {
        struct chunk c;
        if (next_chunk(h, &c, &left)) return -1;
        int n = c.size - 8;
        switch (c.id) {
        case 0x4040301:  // a byte a frame, whatever the chunk's size
            if (read_block(h, rec, frames, frames)) return -1;
            break;
        case 0x4040302:
            if (read_block(h, rec + 4, frames * 12, frames * 12)) return -1;
            break;
        case 0x4040303:
            if (read_block(h, rec + 8, frames * 36, frames * 36)) return -1;
            break;
        default:
            if (skip_chunk(h, n)) return -1;
        }
    }
    return 0;
}

// 0x638f30: a part's extra record (12 bytes: a word and two blocks); the table of them is allocated, not
// cleared, by the first.
static int read_part_extra(int h, char *m, int index, int size) {
    if (!get32(m, 0x34) && alloc_into(get32(m, 0x24) * 12, m + 0x34)) return -1;
    char *rec = (char *)getp(m, 0x34) + index * 12;
    int left = size - 8;
    while (left) {
        struct chunk c;
        if (next_chunk(h, &c, &left)) return -1;
        int n = c.size - 8;
        switch (c.id) {
        case 0x4040401:
            if (read_all(h, rec, n)) return -1;
            break;
        case 0x4040402:
            if (read_block(h, rec + 4, n, n)) return -1;
            break;
        case 0x4040403:
            if (read_block(h, rec + 8, n, n)) return -1;
            break;
        default:
            if (skip_chunk(h, n)) return -1;
        }
    }
    return 0;
}

// 0x638ad0: one part: its name, its frame header (which sets or clears the model's flag 1, by whether the
// header's size word is set, and fills the size from the block when not), frames and extra record.
static int read_part(int h, char *m, int index, int size) {
    int left = size - 8;
    while (left) {
        struct chunk c;
        if (next_chunk(h, &c, &left)) return -1;
        int n = c.size - 8;
        switch (c.id) {
        case 0x4040100:
            if (read_text(h, (char *)getp(m, 0x28) + 4 * index, n)) return -1;
            break;
        case 0x4040200: {
            if (!get32(m, 0x2c)) {
                int bytes = get32(m, 0x24) * 8;
                if (alloc_into(bytes, m + 0x2c)) return -1;
                memset(getp(m, 0x2c), 0, (size_t)bytes);
            }
            char *rec = (char *)getp(m, 0x2c) + 8 * index;
            if (read_frame_header(h, rec, c.size)) return -1;
            if (get32(rec, 0))
                set32(m, 0, get32(m, 0) | 1);
            else {
                set32(m, 0, get32(m, 0) & ~1);
                set32(rec, 0, get32(getp(rec, 4), 4));
            }
            break;
        }
        case 0x4040300:
            if (read_part_frames(h, (char *)getp(m, 0x30) + 12 * index, c.size, get32(m, 0x20))) return -1;
            break;
        case 0x4040400:
            if (read_part_extra(h, m, index, c.size)) return -1;
            break;
        default:
            if (skip_chunk(h, n)) return -1;
        }
    }
    return 0;
}

// 0x639090: a morph: a part index, then a 42-byte header that replaces the start of that part's voxel block,
// whose old contents move up by the header's first word, and the new data after it.
static int read_morph(int h, char *m, int size) {
    int32_t index = 0;
    int left = size - 8;
    while (left) {
        struct chunk c;
        if (next_chunk(h, &c, &left)) return -1;
        int n = c.size - 8;
        switch (c.id) {
        case 0x4050001:
            if (read_all(h, &index, n)) return -1;
            break;
        case 0x4050002: {
            uint8_t head[0x2a];
            char *p = getp(getp(m, 0x2c), 8 * index + 4);
            if (read_all(h, head, 0x2a)) return -1;
            int32_t shift = get32(head, 4), len = get32(p, 4);  // the head's second word
            int32_t total = shift + len;
            memmove(p + shift, p, (size_t)len);
            memcpy(p, head, 0x2a);
            if (read_all(h, p + 0x2a, n - 0x2a)) return -1;
            set32(p, 4, total);
            break;
        }
        default:
            if (skip_chunk(h, n)) return -1;
        }
    }
    return 0;
}

// 0x6388c0: the model chunk: a text, the part count (which allocates the name table and the frame table), the
// frame count, the parts and the morphs. The count must match the parts read; the counter it is checked against
// starts as the model's address and is only zeroed by the count chunk, as is the count itself (the chunk's size
// until then).
static int read_model(int h, char *m, int size) {
    int32_t count = size, index = (int32_t)(uintptr_t)m;
    int left = size - 8;
    while (left) {
        struct chunk c;
        if (next_chunk(h, &c, &left)) return -1;
        int n = c.size - 8;
        switch (c.id) {
        case 0x4010000:
            if (read_text(h, m + 0x1c, n)) return -1;
            break;
        case 0x4020000:
            if (read_all(h, &count, 4)) return -1;
            if (alloc_into(count * 4, m + 0x28)) return -1;
            memset(getp(m, 0x28), 0, (size_t)(count * 4));
            if (alloc_into(count * 12, m + 0x30)) return -1;
            memset(getp(m, 0x30), 0, (size_t)(count * 12));
            index = 0;
            set32(m, 0x24, count);
            break;
        case 0x4030000:
            if (read_all(h, m + 0x20, 4)) return -1;
            break;
        case 0x4040000:
            if (read_part(h, m, index, c.size)) return -1;
            index++;
            break;
        case 0x4050000:
            if (read_morph(h, m, c.size)) return -1;
            break;
        default:
            if (skip_chunk(h, n)) return -1;
        }
    }
    if (count != index) {
        set_error(text_at(TXT_COUNT));
        return -1;
    }
    return 0;
}

// 0x6381f0: a model from a .cvr file: the "CVR" header, then the version, name, header and model chunks, and
// an optional chunk 0xf000000 handed to a callback if one is set (none is). 0 on an error (the model is not freed).
void *caviar_load(int h) {
    struct chunk c;
    if (read_all(h, &c, 8)) return NULL;
    if (c.id != 0x525643) {
        set_error(text_ptr(ERR_FORMAT));
        return NULL;
    }
    char *m;
    if (alloc_into(0x44, &m)) return NULL;
    memset(m, 0, 0x44);
    int left = c.size - 8;
    while (left) {
        if (read_all(h, &c, 8)) return NULL;
        left -= c.size;
        if (left < 0) {
            set_error(text_ptr(ERR_FORMAT));
            return NULL;
        }
        switch (c.id) {
        case 0x1000000:
            if (read_version(h, m)) return NULL;
            break;
        case 0x2000000:
            if (read_name(h, m, c.size)) return NULL;
            break;
        case 0x3000000:
            if (read_header(h, m, c.size)) return NULL;
            break;
        case 0x4000000:
            if (read_model(h, m, c.size)) return NULL;
            break;
        case 0xf000000: {
            void *hook = getp(game_at(CHUNK_HOOK), 0);
            *(char *)game_at(ERROR_TEXT) = 0;
            if (!hook) {
                if (cb_seek(h, c.size - 8, 1) < 0) {
                    set_error(text_ptr(ERR_FORMAT));
                    return NULL;
                }
            } else if (((uint8_t(*)(int, void *, struct chunk *))hook)(h, m, &c)) {
                if (!*(char *)game_at(ERROR_TEXT)) set_error(text_ptr(ERR_HOOK));
                return NULL;
            } else
                set32(m, 0x40, c.size - 8);
            break;
        }
        default:
            if (cb_seek(h, c.size - 8, 1) < 0) {
                set_error(text_ptr(ERR_FORMAT));
                return NULL;
            }
        }
    }
    set32(m, 4, 3);
    return m;
}

// 0x638430: a model and all its blocks.
void caviar_free(void *mp) {
    char *m = mp;
    if (!m) return;
    for (int off = 0xc; off <= 0x1c; off += 4)
        if (get32(m, off)) cb_free(getp(m, off));
    if (get32(m, 0x28)) {
        for (int i = 0; i < get32(m, 0x24); i++) cb_free(getp(getp(m, 0x28), 4 * i));
        cb_free(getp(m, 0x28));
    }
    if (get32(m, 0x30)) {
        for (int i = 0; i < get32(m, 0x24); i++)
            for (int k = 0; k < 3; k++) {
                void *p = getp(getp(m, 0x30), 12 * i + 4 * k);
                if (p) cb_free(p);
            }
        cb_free(getp(m, 0x30));
    }
    if (get32(m, 0x2c)) {
        for (int i = 0; i < get32(m, 0x24); i++) {
            void *p = getp(getp(m, 0x2c), 8 * i + 4);
            if (p) cb_free(p);
        }
        cb_free(getp(m, 0x2c));
    }
    if (get32(m, 0x34)) {
        for (int i = 0; i < get32(m, 0x24); i++)
            for (int k = 1; k < 3; k++) {
                void *p = getp(getp(m, 0x34), 12 * i + 4 * k);
                if (p) cb_free(p);
            }
        cb_free(getp(m, 0x34));
    }
    cb_free(m);
}

// ---- Class and context ----------------------------------------------------------------------------------------

// 0x6392e0: the six callbacks (all must be set), the CPU check; 1 on failure.
int caviar_init(const uint32_t *cb) {
    if (!cb) {
        set_error(text_at(TXT_NO_CALLBACKS));
        return 1;
    }
    for (int i = 0; i < 6; i++)
        if (!cb[i]) {
            set_error(text_at(TXT_CALLBACK));
            return 1;
        }
    memcpy(game_at(CB_ALLOC), cb, 24);
    ((void (*)(void))game_at(CPU_CHECK))();  // by address: it is hooked
    uint8_t cpu = *(uint8_t *)game_at(CPU_KIND);
    if (cpu == 0 || cpu > 5) {
        set_error(text_at(TXT_CPU));
        return 1;
    }
    sg32(CHUNK_HOOK, 0);
    sg32(CB_UNUSED, 0);
    return 0;
}

// 0x63e860: the CPU check: kind 0 when the AC flag can't be toggled (a 386); else 1, and when the ID flag can be
// toggled, CPUID's vendor (1 Intel, 2 AMD, into 0x9c0b70) and, given leaf 1, the family: 5 gives 2 (3 with MMX), 6
// gives 4 (5 with MMX), any other 0. As in the original, the ID flag is left toggled. Every register is kept.
static uint32_t eflags_toggle(uint32_t mask, int restore) {
    uint32_t changed;
    __asm__ volatile("pushfl\n\t"
                     "popl %%eax\n\t"
                     "movl %%eax, %%ecx\n\t"
                     "xorl %1, %%eax\n\t"
                     "pushl %%eax\n\t"
                     "popfl\n\t"
                     "pushfl\n\t"
                     "popl %%eax\n\t"
                     "xorl %%ecx, %%eax\n\t"
                     "testl %2, %2\n\t"
                     "jz 1f\n\t"
                     "pushl %%ecx\n\t"
                     "popfl\n"
                     "1:"
                     : "=&a"(changed)
                     : "r"(mask), "r"(restore)
                     : "ecx", "cc", "memory");
    return changed;
}
static void cpuid_regs(uint32_t leaf, uint32_t *r) {
    __asm__ volatile("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf));
}
__attribute__((used)) void UI_CDECL cpu_check(void);
__attribute__((used)) void UI_CDECL cpu_check(void) {
    uint8_t *kind = game_at(CPU_KIND), *vendor = game_at(0x9c0b70);
    uint32_t ac = eflags_toggle(0x40000, 1);
    *kind = 0, *vendor = 0;
    if (!ac) return;
    *kind = 1;
    if (!eflags_toggle(0x200000, 0)) return;
    uint32_t r[4];
    cpuid_regs(0, r);
    const uint32_t *intel = game_at(0x698dd8), *amd = game_at(0x698de4);
    if (r[1] == intel[0] && r[3] == intel[1] && r[2] == intel[2]) *vendor = 1;
    else if (r[1] == amd[0] && r[3] == amd[1] && r[2] == amd[2]) *vendor = 2;
    if ((int32_t)r[0] < 1) return;
    cpuid_regs(1, r);
    uint32_t family = r[0] >> 8 & 0xf, mmx = r[3] & 0x800000;
    if (family == 5) *kind = mmx ? 3 : 2;
    else if (family == 6) *kind = mmx ? 5 : 4;
    else *kind = 0;
}

// The check keeps every register, as the original does.
__asm__(".globl cpu_check_entry\ncpu_check_entry:\n"
        "    pushl %eax\n"
        "    pushl %ecx\n"
        "    pushl %edx\n"
        "    call cpu_check\n"
        "    popl %edx\n"
        "    popl %ecx\n"
        "    popl %eax\n"
        "    ret\n");
void cpu_check_entry(void);

// 0x639390's entry: the error text copied, answering the bytes copied (the original leaves them in eax).
static int UI_CDECL set_error_entry(const char *text) {
    set_error(text);
    return (int)strlen(text) + 1;
}

// 0x639380: nothing.
void caviar_close(void) {}

// 0x63ad60 and 0x63ae20 (the same code, chosen by CPU kind): the span drawers for the target's pixel depth and
// the context's flag 1, and the per-frame set-up that goes with them.
static void frame_setups_bind(void);
static void spans(char *ctx) {
    frame_setups_bind();  // the per-frame set-ups' callees, before any render can call one
    static const uint32_t table[2][2][3] = {
        {{0x6647f0, 0x664000, 0x63af00}, {0x665640, 0x664e50, 0x63af40}},  // 1 byte a pixel, flag 1 clear / set
        {{0x666440, 0x665ca0, 0x63aee0}, {0x667b20, 0x667380, 0x63af20}},  // 2 bytes
    };
    int depth = *((uint8_t *)getp(ctx, 4) + 0x20);
    if (depth == 1 || depth == 2) {
        const uint32_t *t = table[depth - 1][get32(ctx, 0) & 1];
        set32(ctx, 0x6c, (int32_t)t[0]);
        set32(ctx, 0x70, (int32_t)t[1]);
        set32(ctx, 0x7c, (int32_t)t[2]);
    }
    set32(ctx, 0x74, 0x666fd0);
    set32(ctx, 0x78, 0x666a80);
}
void caviar_spans_a(void *ctx) { spans(ctx); }

// 0x63aee0, 0x63af00, 0x63af20 and 0x63af40: the four per-frame set-ups the span set-up picks (2 bytes a pixel with
// the context's flag 1 clear, 1 byte clear, 2 bytes set, 1 byte set). Each calls the set-ups of its pair of span
// drawers and the shared tail in _SELFMOD, which write the engine's words (the target's pitches and offsets, the
// depth rows) into the drawers' own instructions, then jumps to the last; none takes an argument or keeps a register
// the drawers need, but the entries keep every register they don't touch, as the original's do.
uint32_t frame_setup_calls[4][4] __attribute__((used));
#define FRAME_SETUP(name, k)                                                                                        \
    void name(void);                                                                                               \
    __asm__(".text\n" #name ":\n"                                                                                  \
            "    call *" "frame_setup_calls+" #k "*16\n"                                                            \
            "    call *" "frame_setup_calls+" #k "*16+4\n"                                                          \
            "    call *" "frame_setup_calls+" #k "*16+8\n"                                                          \
            "    jmp *" "frame_setup_calls+" #k "*16+12\n");
FRAME_SETUP(caviar_frame_w2, 0)
FRAME_SETUP(caviar_frame_w1, 1)
FRAME_SETUP(caviar_frame_w2_flag, 2)
FRAME_SETUP(caviar_frame_w1_flag, 3)
static void frame_setups_bind(void) {
    static const uint32_t calls[4][4] = {{0x666989, 0x66638f, 0x666f68, 0x66731c},
                                         {0x664d51, 0x6646fb, 0x666f68, 0x66731c},
                                         {0x668069, 0x667a6f, 0x666f68, 0x66731c},
                                         {0x665ba1, 0x66554b, 0x666f68, 0x66731c}};
    for (int k = 0; k < 4; k++)
        for (int j = 0; j < 4; j++) frame_setup_calls[k][j] = game_va(calls[k][j]);
}
void caviar_spans_b(void *ctx) { spans(ctx); }

// 0x63f9b0: the target's row tables: each row's depth row (two bytes a pixel of the depth pitch) and pixel offset.
int caviar_rows(void *cp) {
    char *ctx = cp;
    if (get32(ctx, 0x60)) cb_free(getp(ctx, 0x60));
    if (get32(ctx, 0x64)) cb_free(getp(ctx, 0x64));
    set32(ctx, 0x60, (int32_t)(uintptr_t)cb_alloc(get32(getp(ctx, 4), 0x10) * 4));
    set32(ctx, 0x64, (int32_t)(uintptr_t)cb_alloc(get32(getp(ctx, 4), 0x10) * 4));
    if (!get32(ctx, 0x60) || !get32(ctx, 0x64)) {
        memcpy(game_at(ERROR_TEXT), game_at(TXT_NO_ROWS), 27);
        return 1;
    }
    char *t = getp(ctx, 4);
    int32_t depth = get32(t, 4);
    if (!depth) return 0;
    int32_t step = get32(t, 0x18) * 2, offset = 0;
    for (int i = 0; i < get32(getp(ctx, 4), 0x10); i++) {
        set32(getp(ctx, 0x60), 4 * i, depth);
        depth += step;
        set32(getp(ctx, 0x64), 4 * i, offset);
        offset += get32(getp(ctx, 4), 0x14);
    }
    return 0;
}

// 0x6393c0: a context for drawing into `target` with a copy of the colour table (and of the shade table, if
// given), the rectangles cleared, the clip rectangle the target's size; 0 on failure. The game's one context (made
// by the engine's class set-up, 0x6185a0) has its clip rectangle and row tables written over by that set-up, and its
// colour table by the Model's per-part callback, so of what this writes the span drawers it picks are what shows.
void *caviar_context(uint32_t flags, const void *colours, const void *shades, void *target, int depth_flag) {
    if (!colours) {
        set_error(text_at(TXT_NO_COLOURS));
        return NULL;
    }
    char *ctx = cb_alloc(0x80);
    if (!ctx) {
        set_error(text_at(TXT_NO_CONTEXT));
        return NULL;
    }
    memset(ctx, 0, 0x80);
    set32(ctx, 0, (int32_t)flags);
    set32(ctx, 4, (int32_t)(uintptr_t)target);
    ctx[0x68] = (char)depth_flag;
    int pixel = *((uint8_t *)target + 0x20);
    if (pixel != 1 && pixel != 2) {
        set_error(text_ptr(ERR_DEPTH));
        return NULL;
    }
    int ctable = pixel == 1 ? 0x1800 : 0x3000, stable = pixel == 1 ? 0x100 : 0x20000;
    void *p = cb_alloc(ctable);
    set32(ctx, 0x50, (int32_t)(uintptr_t)p);
    if (!p) {
        set_error(text_at(TXT_NO_TABLE));
        return NULL;
    }
    memcpy(p, colours, (size_t)ctable);
    if (shades) {
        p = cb_alloc(stable);
        set32(ctx, 0x54, (int32_t)(uintptr_t)p);
        if (!p) {
            set_error(text_at(TXT_NO_SHADES));
            cb_free(getp(ctx, 0x50));
            return NULL;
        }
        memcpy(p, shades, (size_t)stable);
    }
    static const int32_t rects[12] = {0x7fff, 0x7fff, -0x7fff, -0x7fff, 0, 0, 0x7fff, 0x7fff, -0x7fff, -0x7fff, 0, 0};
    memcpy(ctx + 8, rects, sizeof rects);
    set32(ctx, 0x38, 0);
    set32(ctx, 0x3c, 0);
    set32(ctx, 0x40, get16(target, 0xc) - 1);
    set32(ctx, 0x44, get16(target, 0x10) - 1);
    if (get32(ctx, 0x40) >= 0 && get32(ctx, 0x44) >= 0) {
        set32(ctx, 0x48, get32(ctx, 0x40) + 1);
        set32(ctx, 0x4c, get32(ctx, 0x44) + 1);
    } else {
        set32(ctx, 0x48, 0);
        set32(ctx, 0x4c, 0);
    }
    switch (*(uint8_t *)game_at(CPU_KIND)) {
    case 1: case 2: case 4: caviar_spans_a(ctx); break;
    case 3: case 5: caviar_spans_b(ctx); break;
    default:
        set_error(text_at(TXT_CPU));
        return NULL;
    }
    set32(ctx, 0x60, 0);
    set32(ctx, 0x64, 0);
    if (get32(target, 0xc) && get32(target, 0x10) && caviar_rows(ctx)) return NULL;
    sg32(CONTEXTS, g32(CONTEXTS) + 1);
    return ctx;
}

// 0x639630: a context and its tables.
void caviar_context_free(void *cp) {
    char *ctx = cp;
    for (int off = 0x50; off <= 0x64; off += 4) {
        if (off == 0x58) off = 0x60;
        if (get32(ctx, off)) cb_free(getp(ctx, off));
    }
    cb_free(ctx);
    if (g32(CONTEXTS)) sg32(CONTEXTS, g32(CONTEXTS) - 1);
}

// ---- The 16-bit fill ------------------------------------------------------------------------------------------

// 0x63af60: count 16-bit words of value from dst; from an odd address the pattern is written bytewise, rotated
// right one bit after the first byte.
void caviar_fill16(void *dst, int value, int count) {
    uint8_t *p = dst;
    uint32_t v = ((uint32_t)(value & 0xffff) << 16) + (uint32_t)(value & 0xffff);
    if ((uintptr_t)p & 1) {
        uint32_t n = (uint32_t)count * 2 - 1;
        *p++ = (uint8_t)v;
        v = (v >> 1) | (v << 31);
        uint32_t tail = n & 3;
        for (n >>= 2; n; n--, p += 4) memcpy(p, &v, 4);
        if (tail & 2) memcpy(p, &v, 2), p += 2;
        if (tail & 1) *p = (uint8_t)v;
        return;
    }
    uint32_t n = (uint32_t)count;
    if ((uintptr_t)p & 2) memcpy(p, &v, 2), n--, p += 2;
    uint32_t odd = n & 1;
    for (n >>= 1; n; n--, p += 4) memcpy(p, &v, 4);
    if (odd) memcpy(p, &v, 2);
}

// ---- Level of detail, box and bounds --------------------------------------------------------------------------

// 0x6385d0: the level of detail to draw at `scale`: the next level while this one is under 1.4142 pixels a voxel
// and the next is not over it.
const void *caviar_lod(const void *obj, float scale) {
    const char *p = obj;
    ld limit = gf(C_LOD);
    while (*(const uint8_t *)p & 1) {
        if ((ld)getf(p, 8) * scale >= limit) break;
        const char *next = p + get32(p, 0xc);
        if ((ld)getf(next, 8) * scale > limit) break;
        p = next;
    }
    return p;
}

// The box's minimum and maximum, by the original's tests: a corner value under the minimum or unordered, over the
// maximum and ordered.
static void lo_hi(float *lo, float *hi, int k, ld v) {
    if (!(v >= (ld)lo[k])) lo[k] = rf(v);
    if (v > (ld)hi[k]) hi[k] = rf(v);
}

// 0x63a9d0: the bounds of the box with corner o and edges a, b, c, walking its corners o, o+a, o+a+b, o+b,
// o+b+c, o+a+b+c, o+a+c, o+c; the sums stay on the x87 stack between corners, but for the few the original stores.
void caviar_box(const float *o, const float *a, const float *b, const float *c, float *lo, float *hi) {
    float t[3];
    lo[0] = o[0], lo[1] = o[1], lo[2] = o[2];
    hi[0] = o[0], hi[1] = o[1], hi[2] = o[2];
    vec_add(o, a, t);
    for (int k = 0; k < 3; k++) {
        if (!((ld)t[k] >= (ld)lo[k])) lo[k] = t[k];
    }
    for (int k = 0; k < 3; k++)
        if ((ld)t[k] > (ld)hi[k]) hi[k] = t[k];
    ld x = (ld)b[0] + t[0], y = (ld)t[1] + b[1], z = (ld)t[2] + b[2];  // o+a+b
    lo_hi(lo, hi, 0, x);
    lo_hi(lo, hi, 1, y);
    lo_hi(lo, hi, 2, z);
    x -= a[0], y -= a[1], z -= a[2];  // o+b
    float zs = rf(z);
    lo_hi(lo, hi, 0, x);
    lo_hi(lo, hi, 1, y);
    lo_hi(lo, hi, 2, zs);
    x += c[0], y += c[1];
    ld z2 = (ld)c[2] + zs;  // o+b+c
    lo_hi(lo, hi, 0, x);
    lo_hi(lo, hi, 1, y);
    lo_hi(lo, hi, 2, z2);
    x += a[0], y += a[1], z2 += a[2];  // o+a+b+c
    lo_hi(lo, hi, 0, x);
    lo_hi(lo, hi, 1, y);
    lo_hi(lo, hi, 2, z2);
    x -= b[0], y -= b[1], z2 -= b[2];  // o+a+c
    lo_hi(lo, hi, 0, x);
    lo_hi(lo, hi, 1, y);
    lo_hi(lo, hi, 2, z2);
    x -= a[0];
    float ys = rf(y - a[1]), zs2 = rf(z2 - a[2]);  // o+c
    lo_hi(lo, hi, 0, x);
    lo_hi(lo, hi, 1, ys);
    lo_hi(lo, hi, 2, zs2);
}

// 0x63a6f0: the bounds of a scene at a frame: each part's level 0 box (its origin and size, times the object's
// scale and the scene's) turned by the part's matrix and the scene's rotation and placed at its offset.
void caviar_bounds(void *scene, int frame, float *low, float *high) {
    char *s = scene;
    for (int i = 0; i < get32(s, 4); i++) {
        char *slot = (char *)getp(s, 0xc) + 12 * i;
        const char *obj = getp(getp(s, 0x10), 8 * i + 4);
        float k = rf((ld)getf(obj, 8) * getf(s, 0x44));
        float pos[3], spos[3], mat[9], v[3], lo[3], hi[3], a[3], b[3], c[3];
        mat_apply((float *)(s + 0x20), (float *)getp(slot, 4) + 3 * frame, pos);
        vec_scale(pos, getf(s, 0x44), spos);
        vec_add(spos, (float *)(s + 0x14), pos);
        mat_multiply((float *)(s + 0x20), (float *)getp(slot, 8) + 9 * frame, mat);
        v[0] = rf((ld)get16(obj, 0x1a) * k);
        v[1] = rf((ld)get16(obj, 0x1c) * k);
        v[2] = rf((ld)get16(obj, 0x1e) * k);
        mat_apply(mat, v, lo);
        vec_add(lo, pos, spos);
        ld ka = (ld)get16(obj, 0x14) * k;
        a[0] = rf(mat[0] * ka), a[1] = rf(mat[3] * ka), a[2] = rf(mat[6] * ka);
        ld kb = (ld)get16(obj, 0x16) * k;
        b[0] = rf(mat[1] * kb), b[1] = rf(mat[4] * kb), b[2] = rf(mat[7] * kb);
        float kc = rf((ld)get16(obj, 0x18) * k);
        c[0] = rf((ld)mat[2] * kc), c[1] = rf((ld)mat[5] * kc), c[2] = rf((ld)mat[8] * kc);
        caviar_box(spos, a, b, c, lo, hi);
        if (i) {
            for (int j = 0; j < 3; j++)
                if (!((ld)lo[j] >= (ld)low[j])) low[j] = lo[j];
            for (int j = 0; j < 3; j++)
                if ((ld)hi[j] > (ld)high[j]) high[j] = hi[j];
        } else {
            memcpy(low, lo, 12);
            memcpy(high, hi, 12);
        }
    }
}

// ---- Fixed point ----------------------------------------------------------------------------------------------

// The original's rounding of a float that is already times 256.
static int32_t rnd_float(float v) {
    ld h = !((ld)v >= (ld)gf(C_ZERO_2)) ? gf(C_ROUND_NEG) : gf(C_ROUND_POS);
    return ftol((ld)v + h);
}

// 0x63fa80: the matrix times 256, kept as floats and rounded to 8.8 fixed point: the first two rows as shorts,
// the third as ints.
void caviar_fixed_matrix(const float *mat) {
    float *f = gfp(G_FMAT);
    for (int i = 0; i < 9; i++) f[i] = rf((ld)mat[i] * gf(C_256));
    int16_t *s = game_at(G_FIX);
    for (int i = 0; i < 6; i++) s[i] = (int16_t)rnd_float(f[i]);
    for (int i = 0; i < 3; i++) sg32(G_FIX_Z + 4 * i, rnd_float(f[6 + i]));
    sg32(G_INV_SET, 0);
    sg32(G_NORMAL_SET, 0);
}

static int32_t round8(int32_t v) { return (int32_t)((uint32_t)v + (v >= 0 ? 0x80u : 0xffffff80u)) >> 8; }

// 0x6401b0: the screen rectangle of a block at `origin` with sides `dims` (shorts) under the fixed-point matrix:
// the extremes of its eight corners, widened by 2.
void caviar_block_rect(const int16_t *origin, const int16_t *dims, int32_t *r) {
    const int16_t *m = game_at(G_FIX);
    int32_t o0 = origin[0], o1 = origin[1], o2 = origin[2];
    int32_t x = round8((int32_t)((uint32_t)(m[0] * o0) + (uint32_t)(m[2] * o2) + (uint32_t)(m[1] * o1)));
    int32_t y = round8((int32_t)((uint32_t)(m[3] * o0) + (uint32_t)(m[5] * o2) + (uint32_t)(m[4] * o1)));
    int16_t ax = (int16_t)round8(dims[0] * m[0]), ay = (int16_t)round8(dims[0] * m[3]);
    int16_t bx = (int16_t)round8(dims[1] * m[1]), by = (int16_t)round8(dims[1] * m[4]);
    int16_t cx = (int16_t)round8(dims[2] * m[2]), cy = (int16_t)round8(dims[2] * m[5]);
    r[4] = r[5] = 0;
    r[0] = r[1] = 0x7fff;
    r[2] = r[3] = -0x7fff;
    // The corners o+a, o+a+b, o+b, o, o+c, o+c+a, o+c+a+b, o+c+b, each a step (as ints) from the last.
    const int32_t steps[8][2] = {{ax, ay}, {bx, by}, {-ax, -ay}, {-bx, -by}, {cx, cy}, {ax, ay}, {bx, by}, {-ax, -ay}};
    for (int k = 0; k < 8; k++) {
        x += steps[k][0], y += steps[k][1];
        if (x < r[0]) r[0] = x;
        if (x > r[2]) r[2] = x;
        if (y < r[1]) r[1] = y;
        if (y > r[3]) r[3] = y;
    }
    r[0] -= 2, r[1] -= 2, r[2] += 2, r[3] += 2;
    if (r[2] >= 0 && r[3] >= 0) {
        r[4] = r[2] - r[0] + 1;
        r[5] = r[3] - r[1] + 1;
    } else
        r[4] = r[5] = 0;
}

// 0x6404f0: the 26 steps to a voxel's neighbours (each combination of -1, 0 and 1 along the three axes but
// none, in order) under the fixed-point matrix: x, y and z times 256 (16 bytes each), the axes as floats, and
// each step packed for the span drawers (its fraction bytes, its whole pixel offset in the depth rows, and its z
// with the halves swapped).
void caviar_steps(void) {
    const int16_t *m = game_at(G_FIX);
    int32_t ax[3] = {m[0], m[1], m[2]}, ay[3] = {m[3], m[4], m[5]};
    int32_t az[3] = {g32(G_FIX_Z), g32(G_FIX_Z + 4), g32(G_FIX_Z + 8)};
    char *steps = game_at(G_STEPS);
    int k = 0;
    for (int c0 = -1; c0 <= 1; c0++)
        for (int c1 = -1; c1 <= 1; c1++)
            for (int c2 = -1; c2 <= 1; c2++) {
                if (!c0 && !c1 && !c2) continue;
                uint32_t x = (uint32_t)(c0 * ax[0] + c1 * ax[1] + c2 * ax[2]);
                uint32_t y = (uint32_t)(c0 * ay[0] + c1 * ay[1] + c2 * ay[2]);
                uint32_t z = (uint32_t)(c0 * az[0] + c1 * az[1] + c2 * az[2]);
                set32(steps, 16 * k, (int32_t)x);
                set32(steps, 16 * k + 4, (int32_t)y);
                set32(steps, 16 * k + 8, (int32_t)(z << 8));
                k++;
            }
    float *f = gfp(G_STEP_FLOATS);  // 0x9c09e0: y2, y1, y0, x2, x1, x0, z2, z1, z0 (z times 256)
    f[3] = rf((ld)ax[2]), f[0] = rf((ld)ay[2]), f[7] = rf((ld)(int32_t)((uint32_t)az[2] << 8));
    f[4] = rf((ld)ax[1]), f[1] = rf((ld)ay[1]), f[8] = rf((ld)(int32_t)((uint32_t)az[1] << 8));
    f[5] = rf((ld)ax[0]), f[2] = rf((ld)ay[0]), f[9] = rf((ld)(int32_t)((uint32_t)az[0] << 8));
    char *packed = game_at(G_STEP_PACKED);
    int32_t pitch = g32(G_DEPTH_PITCH);
    for (k = 0; k < 26; k++) {
        int32_t x = get32(steps, 16 * k), y = get32(steps, 16 * k + 4);
        uint32_t z = (uint32_t)get32(steps, 16 * k + 8);
        set32(packed, 16 * k + 4, (y >> 8) * pitch + (x >> 8));
        set32(packed, 16 * k, (int32_t)(((uint32_t)x << 24) + ((uint32_t)y & 0xff)));
        set32(packed, 16 * k + 8, (int32_t)(((z >> 16) + (z << 16)) & 0xff00ffffu));
    }
}

// ---- Light and view direction ---------------------------------------------------------------------------------

// 0x63fca0: the shade index for the light: the light direction (the view's rotation of `light`, scaled by the
// object's pixel and depth scales) in the object's space (the matrix's inverse, which is kept), turned to face
// up, then its elevation and azimuth rounded into the shade table.
void caviar_shade(const float *mat, const float *light, float scale, const void *view_mat) {
    float kxy = rf((ld)scale * gf(G_SCALE));
    float kz = rf((ld)scale * gf(G_DEPTH));
    float v[3];
    mat_inverse(mat, gfp(G_INV));
    sg32(G_INV_SET, 1);
    mat_apply(view_mat, light, v);
    v[0] = rf((ld)kxy * v[0]);
    v[1] = rf((ld)kxy * v[1]);
    v[2] = rf((ld)kz * v[2]);
    float *l = gfp(G_LIGHT);
    mat_apply(gfp(G_INV), v, l);
    if (!((ld)l[2] >= (ld)gf(C_ZERO_2))) {
        l[0] = -l[0];
        l[1] = -l[1];
        l[2] = -l[2];
    }
    ld e = !((ld)l[2] >= (ld)gf(C_ONE_2)) ? crt_math1(l[2]) : (ld)gf(C_ZERO_2);
    ld az = x87_fpatan(l[1], l[0]);
    if (!(az >= (ld)gf(C_ZERO_2))) az -= gf(C_MINUS_2PI);
    int32_t row = ftol((ld)gf(C_ROUND_POS) - e * gf(C_ELEVATION));
    int32_t col = ftol((ld)gf(C_ROUND_POS) - az * gf(C_AZIMUTH));
    if (col == 0x59) col = 0;
    sg32(G_SHADE, g32(G_SHADE_TABLE + 4 * row) - col + 0x59);
}

// The view direction (a column of the inverse, flipped for a context with flag 1) normalized and times 256,
// rounded, and which of the 32 directions it is nearest: its octant by signs (bits 2..4) and whether it leans to
// x, to y, or neither (bits 0..1), as a bit.
static void view_direction(const float *d) {
    float n[3], v[3];
    vec_normalize(d, n);
    vec_scale(n, 256.0f, v);
    int32_t x = rnd_float(v[0]), y = rnd_float(v[1]), z = rnd_float(v[2]);
    sg32(G_NORMAL, x);
    sg32(G_NORMAL + 4, y);
    sg32(G_NORMAL + 8, z);
    int32_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, az = z < 0 ? -z : z;
    ld k = (ld)gf(C_256) / (ld)(az + ay + ax);
    int32_t oct = y > 0 ? (x <= 0) : (x > 0) + 2;
    if (z < 0) oct += 4;
    int32_t px = ftol((ld)ax * k), py = ftol((ld)ay * k);
    int32_t lean = px > 0x80 ? 2 : py > 0x80 ? 3 : py <= 0x80 - px;
    sg32(G_NORMAL_SET, 1);
    sg32(G_OCTANT, (int32_t)(1u << (((oct * 4) | lean) & 31)));
}

// 0x63fe00: the view direction from the inverse the shade index kept.
void caviar_normal(const void *ctx) {
    const float *inv = gfp(G_INV);
    float d[3];
    if (*(const uint8_t *)ctx & 1) {
        d[0] = rf(-(ld)inv[2]);
        d[1] = rf(-(ld)inv[5]);
        d[2] = rf(-(ld)inv[8]);
    } else
        d[0] = inv[2], d[1] = inv[5], d[2] = inv[8];
    view_direction(d);
}

// 0x63ffe0: the same for the shadow's matrix, whose inverse it makes.
void caviar_normal_shadow(const float *mat) {
    mat_inverse(mat, gfp(G_INV));
    const float *inv = gfp(G_INV);
    float d[3] = {inv[2], inv[5], inv[8]};
    sg32(G_INV_SET, 1);
    view_direction(d);
}

// ---- Splats ---------------------------------------------------------------------------------------------------

typedef void (*span_fn)(int32_t, int32_t, int32_t, int32_t, const void *, int32_t);
typedef void (*span_clip_fn)(int32_t, int32_t, int32_t, const int32_t *, int32_t, const void *, int32_t);
typedef void (*shadow_fn)(int32_t, int32_t, int32_t, const void *, int32_t);
typedef void (*shadow_clip_fn)(int32_t, int32_t, const int32_t *, int32_t, const void *, int32_t);

// The context's clip rectangle, cut to the camera's when that has a size; its width and height after.
static void clip_rect(const char *ctx, uint32_t cam, int32_t *c) {
    memcpy(c, ctx + 0x38, 24);
    if (g32(cam + 0x10) && g32(cam + 0x14)) {
        if (c[0] < g32(cam)) c[0] = g32(cam);
        if (c[1] < g32(cam + 4)) c[1] = g32(cam + 4);
        if (c[2] > g32(cam + 8)) c[2] = g32(cam + 8);
        if (c[3] > g32(cam + 0xc)) c[3] = g32(cam + 0xc);
    }
    if (c[2] >= 0 && c[3] >= 0) {
        c[4] = c[2] - c[0] + 1;
        c[5] = c[3] - c[1] + 1;
    } else
        c[4] = c[5] = 0;
}

// A block's place: its origin plus offset, as floats, turned by the matrix and added to `pos`; its corner for the
// rectangle (the far corner less the offset, as shorts).
static void block_place(const char *blk, const float *pos, const float *mat, float *v, int16_t *d) {
    float t[3];
    v[0] = rf((ld)(get16(blk, 0) + get16(blk, 0x12)));
    v[1] = rf((ld)(get16(blk, 2) + get16(blk, 0x14)));
    v[2] = rf((ld)(get16(blk, 4) + get16(blk, 0x16)));
    mat_apply(mat, v, t);
    vec_add(pos, t, v);
    d[0] = (int16_t)(get16(blk, 6) - get16(blk, 0x12));
    d[1] = (int16_t)(get16(blk, 8) - get16(blk, 0x14));
    d[2] = (int16_t)(get16(blk, 0xa) - get16(blk, 0x16));
}
static const char *next_block(const char *blk) {
    int32_t n = get32(blk, 0x18);
    return blk[0x1c] & 1 ? blk + get32(blk, 0x20) + 0x20 : blk + 3 * n + 0x20;
}
static void offset_rect(int32_t *r, int32_t tx, int32_t ty) {
    if (r[4] && r[5]) r[0] += tx, r[1] += ty, r[2] += tx, r[3] += ty;
}
static int rect_off(const int32_t *r, const int32_t *c) {
    return r[2] < c[0] || r[3] < c[1] || r[0] > c[2] || r[1] > c[3];
}
static int rect_inside(const int32_t *r, const int32_t *c) {
    return r[0] >= c[0] && r[1] >= c[1] && r[2] <= c[2] && r[3] <= c[3];
}
// The single-block object's place: its position, or (unless flag 4) its origin turned and added to it.
static void object_place(const char *obj, const float *pos, const float *mat, float *v) {
    if (*obj & 4) {
        memcpy(v, pos, 12);
        return;
    }
    float t[3];
    v[0] = rf((ld)get16(obj, 0x20));
    v[1] = rf((ld)get16(obj, 0x22));
    v[2] = rf((ld)get16(obj, 0x24));
    mat_apply(mat, v, t);
    vec_add(pos, t, v);
}

// 0x6401b0's and 0x6404f0's hook entries: cdecl, answering what the originals leave in eax (the rectangle, and 0
// from the steps' loop count).
__attribute__((used)) static int32_t *caviar_block_rect_entry(const int16_t *origin, const int16_t *dims, int32_t *r) {
    caviar_block_rect(origin, dims, r);
    return r;
}
__attribute__((used)) static int caviar_steps_entry(void) {
    caviar_steps();
    return 0;
}
// The splats reach the two by the game's addresses, as the original does, so that their hooks (or, skipped, the
// originals) are what runs; without a game (the unit tests) they call them directly.
static void block_rect(const int16_t *origin, const int16_t *dims, int32_t *r) {
    if (game_test_image) caviar_block_rect(origin, dims, r);
    else ((int32_t * (*)(const int16_t *, const int16_t *, int32_t *)) game_at(0x6401b0))(origin, dims, r);
}
static void steps(void) {
    if (game_test_image) caviar_steps();
    else ((int (*)(void))game_at(0x6404f0))();
}

// 0x63e950: an object's voxels drawn by the span drawers, each block (or the whole object) at its place in 8.8
// fixed point, unclipped when its rectangle is inside the clip rectangle, clipped when it overlaps, skipped when
// it is off. The flags passed: 1 the caller's flag, 0x10 the block has normals (the view direction is worked out
// for the first), 0x20 the object's flag 8.
void caviar_splat(void *cp, const void *op, const float *pos, const float *mat, const void *view_mat,
                  const float *light, float scale, int flag) {
    char *ctx = cp;
    const char *obj = op;
    int32_t c[6], r[6];
    caviar_fixed_matrix(mat);
    caviar_shade(mat, light, scale, view_mat);
    clip_rect(ctx, G_CLIP, c);
    steps();
    sg32(G_NORMAL_SET, 0);
    int32_t flags = flag != 0;
    if (*obj & 2) {
        r[0] = r[1] = 0x7fff, r[2] = r[3] = -0x7fff, r[4] = r[5] = 0;
        const char *blk = obj + 0x2a;
        for (uint32_t n = 0; n < (uint32_t)get32(obj, 0x26); n += (uint32_t)get32(blk, 0x18), blk = next_block(blk)) {
            float v[3];
            int16_t d[3];
            block_place(blk, pos, mat, v, d);
            block_rect(d, (const int16_t *)(blk + 0xc), r);
            int32_t x = rnd256(v[0]), y = rnd256(v[1]), z = rnd256(v[2]);
            int32_t tx = ftol(v[0]), ty = ftol(v[1]);
            offset_rect(r, tx, ty);
            if (blk[0x1c] & 1) {
                if (!g32(G_NORMAL_SET)) caviar_normal(ctx);
                flags |= 0x10;
            } else
                flags &= ~0x10;
            if (rect_off(r, c)) continue;
            flags = *obj & 8 ? flags | 0x20 : flags & ~0x20;
            if (rect_inside(r, c))
                ((span_fn)getp(ctx, 0x6c))(x, y, z, get32(blk, 0x18), blk + 0x20, flags);
            else
                ((span_clip_fn)getp(ctx, 0x70))(x, y, z, c, get32(blk, 0x18), blk + 0x20, flags);
        }
        return;
    }
    float v[3];
    object_place(obj, pos, mat, v);
    int32_t x = rnd256(v[0]), y = rnd256(v[1]), z = rnd256(v[2]);
    int32_t tx = ftol(pos[0]), ty = ftol(pos[1]);
    block_rect((const int16_t *)(obj + 0x1a), (const int16_t *)(obj + 0x14), r);
    offset_rect(r, tx, ty);
    if (*obj & 4) {
        caviar_normal(ctx);
        flags |= 0x10;
    } else
        flags &= ~0x10;
    if (rect_off(r, c)) return;
    flags = *obj & 8 ? flags | 0x20 : flags & ~0x20;
    if (rect_inside(r, c))
        ((span_fn)getp(ctx, 0x6c))(x, y, z, get32(obj, 0x26), obj + 0x2a, flags);
    else
        ((span_clip_fn)getp(ctx, 0x70))(x, y, z, c, get32(obj, 0x26), obj + 0x2a, flags);
}

// 0x63f000: the same for the object's shadow, flat (no depth) into the shadow's clip rectangle with the shadow
// table, by the shadow span drawers.
void caviar_splat_shadow(void *cp, const void *op, const float *pos, const float *mat, int flag) {
    char *ctx = cp;
    const char *obj = op;
    int32_t c[6], r[6];
    caviar_fixed_matrix(mat);
    clip_rect(ctx, G_SCLIP, c);
    sg32(G_SHADOW_TABLE, get32(ctx, 0x54));
    steps();
    sg32(G_NORMAL_SET, 0);
    int32_t flags = flag != 0;
    if (*obj & 2) {
        r[0] = r[1] = 0x7fff, r[2] = r[3] = -0x7fff, r[4] = r[5] = 0;
        const char *blk = obj + 0x2a;
        for (uint32_t n = 0; n < (uint32_t)get32(obj, 0x26); n += (uint32_t)get32(blk, 0x18), blk = next_block(blk)) {
            float v[3];
            int16_t d[3];
            block_place(blk, pos, mat, v, d);
            block_rect(d, (const int16_t *)(blk + 0xc), r);
            int32_t x = rnd256(v[0]), y = rnd256(v[1]);
            int32_t tx = ftol(v[0]), ty = ftol(v[1]);
            offset_rect(r, tx, ty);
            if (blk[0x1c] & 1) {
                if (!g32(G_NORMAL_SET)) caviar_normal_shadow(mat);
                flags |= 0x10;
            } else
                flags &= ~0x10;
            if (rect_off(r, c)) continue;
            flags = *obj & 8 ? flags | 0x20 : flags & ~0x20;
            if (rect_inside(r, c))
                ((shadow_fn)getp(ctx, 0x74))(x, y, get32(blk, 0x18), blk + 0x20, flags);
            else
                ((shadow_clip_fn)getp(ctx, 0x78))(x, y, c, get32(blk, 0x18), blk + 0x20, flags);
        }
        return;
    }
    float v[3];
    object_place(obj, pos, mat, v);
    int32_t x = rnd256(v[0]), y = rnd256(v[1]);
    int32_t tx = ftol(pos[0]), ty = ftol(pos[1]);
    block_rect((const int16_t *)(obj + 0x1a), (const int16_t *)(obj + 0x14), r);
    offset_rect(r, tx, ty);
    if (*obj & 4) {
        caviar_normal_shadow(mat);
        flags |= 0x10;
    } else
        flags &= ~0x10;
    if (rect_off(r, c)) return;
    flags = *obj & 8 ? flags | 0x20 : flags & ~0x20;
    if (rect_inside(r, c))
        ((shadow_fn)getp(ctx, 0x74))(x, y, get32(obj, 0x26), obj + 0x2a, flags);
    else
        ((shadow_clip_fn)getp(ctx, 0x78))(x, y, c, get32(obj, 0x26), obj + 0x2a, flags);
}

// 0x63f5e0: the screen rectangle an object covers, cut to the context's clip rectangle and `clip` (when that has a
// size): of the blocks that show, for a many-block object.
void caviar_splat_rect(void *cp, const void *op, const float *pos, const float *mat, const int32_t *clip, int32_t *out) {
    char *ctx = cp;
    const char *obj = op;
    int32_t c[6], r[6];
    out[4] = out[5] = 0;
    out[0] = out[1] = 0x7fff;
    out[2] = out[3] = -0x7fff;
    caviar_fixed_matrix(mat);
    memcpy(c, ctx + 0x38, 24);
    if (clip[4] && clip[5]) {
        if (c[0] < clip[0]) c[0] = clip[0];
        if (c[1] < clip[1]) c[1] = clip[1];
        if (c[2] > clip[2]) c[2] = clip[2];
        if (c[3] > clip[3]) c[3] = clip[3];
    }
    if (*obj & 2) {
        r[0] = r[1] = 0x7fff, r[2] = r[3] = -0x7fff, r[4] = r[5] = 0;
        const char *blk = obj + 0x2a;
        for (uint32_t n = 0; n < (uint32_t)get32(obj, 0x26); n += (uint32_t)get32(blk, 0x18), blk = next_block(blk)) {
            float v[3];
            int16_t d[3];
            block_place(blk, pos, mat, v, d);
            block_rect(d, (const int16_t *)(blk + 0xc), r);
            int32_t tx = ftol(v[0]), ty = ftol(v[1]);
            offset_rect(r, tx, ty);
            if (rect_off(r, c)) continue;
            if (r[0] < c[0]) r[0] = c[0];
            if (r[1] < c[1]) r[1] = c[1];
            if (r[2] > c[2]) r[2] = c[2];
            if (r[3] > c[3]) r[3] = c[3];
            if (r[2] >= 0 && r[3] >= 0) {
                r[4] = r[2] - r[0] + 1;
                r[5] = r[3] - r[1] + 1;
            } else
                r[4] = r[5] = 0;
            if (!r[4] || !r[5]) continue;
            if (out[0] > r[0]) out[0] = r[0];
            if (out[1] > r[1]) out[1] = r[1];
            if (out[2] < r[2]) out[2] = r[2];
            if (out[3] < r[3]) out[3] = r[3];
        }
    } else {
        int32_t tx = ftol(pos[0]), ty = ftol(pos[1]);
        block_rect((const int16_t *)(obj + 0x1a), (const int16_t *)(obj + 0x14), out);
        offset_rect(out, tx, ty);
        if (rect_off(out, c)) {
            out[2] = out[3] = -0x7fff;
            out[0] = out[1] = 0x7fff;
            out[4] = out[5] = 0;
            return;
        }
        if (out[0] < c[0]) out[0] = c[0];
        if (out[1] < c[1]) out[1] = c[1];
        if (out[2] > c[2]) out[2] = c[2];
        if (out[3] > c[3]) out[3] = c[3];
    }
    if (out[2] >= 0 && out[3] >= 0) {
        out[4] = out[2] - out[0] + 1;
        out[5] = out[3] - out[1] + 1;
    } else
        out[4] = out[5] = 0;
}

// ---- Camera and render ----------------------------------------------------------------------------------------

// floor(v) truncated, as the camera rounds its clip rectangles.
static int32_t floor_int(ld v) { return ftol(crt_floor(v)); }

// 0x6396a0: the camera for a scene: the combined rotation and the scene's place in the view (scaled to pixels,
// with the perspective factor for the first part's depth), the pixel and depth scales, the model's clip
// rectangle, and for a scene with a shadow and a target with a depth row table the shadow's projection, place,
// matrix, lengths (also into out1 and out2) and clip rectangle. Answers the pixel scale.
long double caviar_camera(void *cp, void *sp, void *view, int frame, float *out1, float *out2) {
    char *ctx = cp, *s = sp;
    char *v = view;
    float *vm = (float *)(v + 0xc), *rot = (float *)(s + 0x20);
    float *m = gfp(G_MAT), *p = gfp(G_POS);
    float t[3], u[3], mm[9];
    mat_multiply(vm, rot, m);
    for (int i = 0; i < 9; i++) m[i] = rf((ld)getf(s, 0x44) * m[i]);
    vec_sub((float *)(s + 0x14), (float *)v, u);
    mat_apply(vm, u, p);
    mat_apply(m, (float *)getp(getp(s, 0xc), 4) + 3 * frame, t);
    vec_add(t, p, t);
    if (!((ld)t[2] > (ld)gf(C_ZERO)) || !((ld)getf(v, 0x34) > (ld)gf(C_ZERO)))
        sgf(G_PERSP, 1.0f);
    else
        sgf(G_PERSP, rf((ld)gf(C_ONE) / ((ld)t[2] * getf(v, 0x34) - gf(C_MINUS_ONE))));
    float m2 = m[2], m0 = m[0], m1 = m[1];
    sgf(G_SCALE, rf((ld)getf(v, 0x30) * getf(s, 0x78) * gf(G_PERSP)));
    ld dz = ((ld)getf(v, 0x44) - getf(v, 0x40)) / ((ld)getf(v, 0x3c) - getf(v, 0x38));
    sgf(G_DEPTH, rf(dz));
    float sc = gf(G_SCALE);
    float m3 = m[3], m4 = m[4], m5 = m[5], p0 = p[0], p1 = p[1];
    m[0] = rf((ld)m0 * sc);
    m[1] = rf((ld)m1 * sc);
    m[2] = rf((ld)m2 * sc);
    m[3] = rf((ld)m3 * sc);
    m[4] = rf((ld)m4 * sc);
    m[5] = rf((ld)m5 * sc);
    p[0] = rf((ld)p0 * sc);
    p[1] = rf((ld)p1 * sc);
    float p2 = p[2];
    char *target = getp(ctx, 4);
    float wf = rf((ld)(get32(target, 0xc) >> 1) - gf(C_MINUS_HALF));
    p[0] = rf((ld)getf(s, 0x64) * getf(s, 0x78) + getf(s, 0x70) + wf + p[0]);
    float hf = rf((ld)(get32(target, 0x10) >> 1) - gf(C_MINUS_HALF));
    p[1] = rf((ld)getf(s, 0x68) * getf(s, 0x78) + getf(s, 0x74) + hf + p[1]);
    p[2] = rf((ld)p2 - getf(v, 0x38));
    float m6 = m[6], m7 = m[7], m8 = m[8];
    float dk = gf(G_DEPTH);
    ld z;
    if (get32(ctx, 0) & 1) {
        m[6] = rf(-((ld)m6 * dk));
        m[7] = rf(-((ld)m7 * dk));
        m[8] = rf(-((ld)m8 * dk));
        p[2] = rf(-((ld)p[2] * dk));
        z = (ld)getf(s, 0x6c) + getf(v, 0x44);
    } else {
        m[6] = rf((ld)m6 * dk);
        m[7] = rf((ld)m7 * dk);
        m[8] = rf((ld)m8 * dk);
        p[2] = rf((ld)p[2] * dk);
        z = (ld)getf(s, 0x6c) + getf(v, 0x40);
    }
    p[2] = rf(z + p[2]);
    sgf(G_SCALE, rf((ld)getf(s, 0x44) * gf(G_SCALE)));
    sgf(G_DEPTH, rf((ld)getf(s, 0x44) * gf(G_DEPTH)));
    float k78 = getf(s, 0x78);
    sg32(G_CLIP, floor_int((ld)get32(v, 0x48) * k78));
    sg32(G_CLIP + 4, floor_int((ld)get32(v, 0x4c) * k78));
    sg32(G_CLIP + 0x10, floor_int((ld)(get32(v, 0x58) + 1) * k78) + 1);
    sg32(G_CLIP + 0x14, floor_int((ld)(get32(v, 0x5c) + 1) * k78) + 1);
    sg32(G_CLIP + 8, g32(G_CLIP) + g32(G_CLIP + 0x10) - 1);
    sg32(G_CLIP + 0xc, g32(G_CLIP + 4) + g32(G_CLIP + 0x14) - 1);
    if (s[0x8c] && get32(target, 8)) {
        // The light's slope, kept away from 0.
        float sl = getf(s, 0x5c);
        if (!((ld)gf(C_MINUS_TINY) >= (ld)sl) && !((ld)sl >= (ld)gf(C_ZERO)))
            set32(s, 0x5c, (int32_t)TINY_NEG);
        else if (!((ld)gf(C_ZERO) > (ld)sl) && !((ld)sl >= (ld)gf(C_TINY)))
            set32(s, 0x5c, (int32_t)TINY_POS);
        ld rcp = (ld)gf(C_ONE) / getf(s, 0x5c);
        ld lx = (ld)getf(s, 0x54) * rcp, ly = (ld)getf(s, 0x58) * rcp;
        float fx = rf(lx), fy = rf(ly);
        float *proj = gfp(SHADOW_MAT);
        proj[2] = rf(-lx);
        proj[5] = rf(-ly);
        float *sp3 = gfp(G_SPOS), *sm = gfp(G_SMAT);
        mat_apply(proj, (float *)(s + 0x14), sp3);
        sp3[0] = rf((ld)fx * getf(s, 0x60) + sp3[0]);
        sp3[1] = rf((ld)fy * getf(s, 0x60) + sp3[1]);
        sp3[2] = rf((ld)getf(s, 0x60) + sp3[2]);
        vec_sub(sp3, (float *)v, u);
        mat_apply(vm, u, sp3);
        mat_multiply(vm, proj, mm);
        mat_multiply(mm, rot, sm);
        ld k = (ld)getf(s, 0x44) * getf(v, 0x30) * gf(G_PERSP);
        ld kx = k * getf(s, 0x84);
        sp3[0] = rf(kx * sp3[0]);
        sm[0] = rf(kx * sm[0]);
        sm[1] = rf(kx * sm[1]);
        sm[2] = rf(kx * sm[2]);
        ld ky = k * getf(s, 0x88);
        sp3[1] = rf(ky * sp3[1]);
        sm[3] = rf(ky * sm[3]);
        sm[4] = rf(ky * sm[4]);
        sm[5] = rf(ky * sm[5]);
        float a = sm[0], b = sm[2];
        sp3[0] = rf((ld)getf(s, 0x64) * getf(s, 0x84) + getf(s, 0x7c) + wf + sp3[0]);
        sp3[1] = rf((ld)getf(s, 0x68) * getf(s, 0x88) + getf(s, 0x80) + hf + sp3[1]);
        ld lx2 = crt_math2(a, b);
        float c4 = sm[4], c5 = sm[5];
        sgf(G_SX, rf(lx2));
        ld ly2 = crt_math2(c4, c5);
        sgf(G_SY, rf(ly2));
        if (!((ld)gf(G_SX) >= (ld)gf(C_TINY))) set32(game_at(G_SX), 0, (int32_t)TINY_POS);
        if (!(ly2 >= (ld)gf(C_TINY))) set32(game_at(G_SY), 0, (int32_t)TINY_POS);
        *out1 = gf(G_SX);
        *out2 = gf(G_SY);
        float k84 = getf(s, 0x84), k88 = getf(s, 0x88);
        sg32(G_SCLIP, floor_int((ld)get32(v, 0x48) * k84));
        sg32(G_SCLIP + 4, floor_int((ld)get32(v, 0x4c) * k88));
        sg32(G_SCLIP + 0x10, floor_int((ld)(get32(v, 0x58) + 1) * k84) + 1);
        sg32(G_SCLIP + 0x14, floor_int((ld)(get32(v, 0x5c) + 1) * k88) + 1);
        sg32(G_SCLIP + 8, g32(G_SCLIP) + g32(G_SCLIP + 0x10) - 1);
        sg32(G_SCLIP + 0xc, g32(G_SCLIP + 4) + g32(G_SCLIP + 0x14) - 1);
    }
    return gf(G_SCALE);
}

// A part's level of detail, place and matrix for the model's pass (the camera's rotation and place) or the
// shadow's (its own), and whether the level is coarse (its scaled voxel under half a pixel).
struct part {
    const char *obj;
    float pos[3], mat[9];
    int coarse;
};
static void part_place(const char *slot, int frame, uint32_t rot, uint32_t at, float *pos) {
    mat_apply(gfp(rot), (float *)getp(slot, 4) + 3 * frame, pos);
    vec_add(pos, gfp(at), pos);
}
static void part_matrix(const char *slot, int frame, uint32_t rot, const char *obj, float *mat, int rows) {
    mat_multiply(gfp(rot), (float *)getp(slot, 8) + 9 * frame, mat);
    float k = getf(obj, 8);
    for (int i = 0; i < rows * 3; i++) mat[i] = rf((ld)mat[i] * k);
}
// Whether the shadow at pos is off the view, by the object's radius (128 voxels) times the shadow's lengths: the
// horizontal tests use the radius unrounded, the vertical ones rounded to a float, as the original's do.
static int shadow_off(const float *pos, const char *obj, const char *view) {
    ld k = (ld)getf(obj, 8) * gf(C_128);
    float kf = rf(k);
    ld r = k * gf(G_SX);
    if (-r > (ld)pos[0]) return 1;
    if ((ld)pos[0] > (ld)get32(view, 0x58) + r) return 1;
    ld r2 = (ld)kf * gf(G_SY);
    if (!((ld)pos[1] >= -r2)) return 1;
    if ((ld)pos[1] > (ld)get32(view, 0x5c) + r2) return 1;
    return 0;
}
static void union_into(int32_t *u, const int32_t *r) {
    if (u[0] > r[0]) u[0] = r[0];
    if (u[1] > r[1]) u[1] = r[1];
    if (u[2] < r[2]) u[2] = r[2];
    if (u[3] < r[3]) u[3] = r[3];
}
static void rect_size(int32_t *u) {
    if (u[2] >= 0 && u[3] >= 0) {
        u[4] = u[2] - u[0] + 1;
        u[5] = u[3] - u[1] + 1;
    } else
        u[4] = u[5] = 0;
}

// 0x63a280: the rectangles the scene's model and shadow will cover (into the context's fields 8 and 0x20).
void caviar_extent(void *cp, void *sp, void *view, int frame) {
    char *ctx = cp, *s = sp;
    int32_t model[6] = {0x7fff, 0x7fff, -0x7fff, -0x7fff}, shadow[6] = {0x7fff, 0x7fff, -0x7fff, -0x7fff};
    for (int i = 0; i < get32(s, 4); i++) {
        const char *slot = (char *)getp(s, 0xc) + 12 * i;
        if (((uint8_t *)getp(slot, 0))[frame] & 0x80) continue;
        float pos[3], mat[9];
        int32_t r[6];
        part_place(slot, frame, G_MAT, G_POS, pos);
        const char *obj = caviar_lod(getp(getp(s, 0x10), 8 * i + 4), gf(G_SCALE));
        if (!vec_off_view(pos, getf(obj, 8), view)) {
            part_matrix(slot, frame, G_MAT, obj, mat, 3);
            caviar_splat_rect(ctx, obj, pos, mat, game_at(G_CLIP), r);
            if (r[4] && r[5]) union_into(model, r);
        }
        if (!s[0x8c] || !get32(getp(ctx, 4), 8)) continue;
        part_place(slot, frame, G_SMAT, G_SPOS, pos);
        if (shadow_off(pos, obj, view)) continue;
        part_matrix(slot, frame, G_SMAT, obj, mat, 2);
        caviar_splat_rect(ctx, obj, pos, mat, game_at(G_SCLIP), r);
        if (r[4] && r[5]) union_into(shadow, r);
    }
    rect_size(model);
    memcpy(ctx + 8, model, 24);
    rect_size(shadow);
    memcpy(ctx + 0x20, shadow, 24);
}

// 0x639e60: draws a scene: the camera, the extent, the context's and target's fields into the span drawers'
// globals and their per-frame set-up, then each part not hidden at the frame (its colour byte's bit 7): its model
// at its level of detail unless off the view (with the context's callbacks before and after, if set), and its
// shadow unless off.
void caviar_render(void *cp, void *sp, void *view, int frame) {
    char *ctx = cp, *s = sp;
    if (*(uint8_t *)game_at(BUSY))
        for (;;) {
        }
    float dummy;
    *(uint8_t *)game_at(BUSY) = 1;
    caviar_camera(ctx, s, view, frame, &dummy, &dummy);
    caviar_extent(ctx, s, view, frame);
    char *t = getp(ctx, 4);
    sg32(G_COLOURS, get32(ctx, 0x50));
    sg32(G_ROWS, get32(ctx, 0x60));
    sg32(G_ROW_OFFSETS, get32(ctx, 0x64));
    *(uint8_t *)game_at(G_DEPTH_FLAG) = (uint8_t)ctx[0x68];
    sg32(G_SPAN, get32(t, 0) - get32(t, 4));
    sg32(G_PITCH, get32(t, 0x14));
    sg32(G_DEPTH_PITCH, get32(t, 0x18));
    sg32(G_T1C, get32(t, 0x1c));
    sg32(G_T0, get32(t, 0));
    sg32(G_T4, get32(t, 4));
    sg32(G_T8, get32(t, 8));
    ((void (*)(void))getp(ctx, 0x7c))();
    for (int i = 0; i < get32(s, 4); i++) {
        const char *slot = (char *)getp(s, 0xc) + 12 * i;
        if (((uint8_t *)getp(slot, 0))[frame] & 0x80) continue;
        float pos[3], mat[9];
        part_place(slot, frame, G_MAT, G_POS, pos);
        const char *obj = caviar_lod(getp(getp(s, 0x10), 8 * i + 4), gf(G_SCALE));
        int coarse = !((ld)gf(G_SCALE) * getf(obj, 8) > (ld)gf(C_HALF));
        if (!vec_off_view(pos, getf(obj, 8), view)) {
            part_matrix(slot, frame, G_MAT, obj, mat, 3);
            void (*before)(void *, int, float *, float *, void *, void *) = getp(ctx, 0x58);
            if (before) before(ctx, i, pos, mat, (char *)view + 0x48, s + 0x48);
            caviar_splat(ctx, obj, pos, mat, (char *)view + 0xc, (float *)(s + 0x48), getf(obj, 8), coarse);
            void (*after)(void *, int) = getp(ctx, 0x5c);
            if (after) after(ctx, i);
        }
        if (!s[0x8c] || !get32(getp(ctx, 4), 8)) continue;
        part_place(slot, frame, G_SMAT, G_SPOS, pos);
        if (shadow_off(pos, obj, view)) continue;
        part_matrix(slot, frame, G_SMAT, obj, mat, 2);
        caviar_splat_shadow(ctx, obj, pos, mat, coarse);
    }
    *(uint8_t *)game_at(BUSY) = 0;
}

// ---- Hooks ----------------------------------------------------------------------------------------------------

static const struct hook caviar_hooks[] = {
    UI_HOOK(0x638430, caviar_free, 0x56, 0x8b, 0x74, 0x24, 0x08),                  // push esi; mov esi, [esp+8]
    UI_HOOK(0x638f30, read_part_extra, 0x8b, 0x44, 0x24, 0x08, 0x83, 0xec, 0x08),  // mov eax, [esp+8]; sub esp, 8
    UI_HOOK(0x639090, read_morph, 0x8b, 0x44, 0x24, 0x0c, 0x83, 0xec, 0x3c),       // mov eax, [esp+12]; sub esp, 0x3c
    UI_HOOK(0x6391f0, read_old_palette, 0xb8, 0x00, 0x10, 0x00, 0x00),             // mov eax, 0x1000
    UI_HOOK(0x6392e0, caviar_init, 0x56, 0x8b, 0x74, 0x24, 0x08),                  // push esi; mov esi, [esp+8]
    UI_HOOK(0x639390, set_error_entry, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c),        // push esi; push edi; mov edi, [esp+12]
    UI_HOOK(0x639630, caviar_context_free, 0x56, 0x8b, 0x74, 0x24, 0x08),          // push esi; mov esi, [esp+8]
    UI_HOOK(0x63ae20, caviar_spans_b, 0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2),         // mov eax, [esp+4]; xor edx, edx
    UI_HOOK(0x63e860, cpu_check_entry, 0x55, 0x8b, 0xec, 0x50, 0x53),                    // push ebp; mov ebp, esp; push eax; push ebx
    UI_HOOK(0x63f9b0, caviar_rows, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x10),      // push ebx..esi; mov esi, [esp+16]
    UI_HOOK(0x63fe00, caviar_normal, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x20),    // mov eax, [esp+4]; sub esp, 0x20
    UI_HOOK(0x63ffe0, caviar_normal_shadow, 0x83, 0xec, 0x20, 0x8b, 0x44, 0x24, 0x24),  // sub esp, 0x20; mov eax, [esp+0x24]
    UI_HOOK(0x6381f0, caviar_load, 0x83, 0xec, 0x08, 0x8d, 0x44, 0x24, 0x00),      // sub esp, 8; lea eax, [esp]
    UI_HOOK(0x6393c0, caviar_context, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x14),   // push ebx; push ebp; push esi; mov esi, [esp+20]
    UI_HOOK(0x639e60, caviar_render, 0xa0, 0xc4, 0xe6, 0x9b, 0x00),                // mov al, [0x9be6c4]
    UI_HOOK(0x63a6f0, caviar_bounds, 0x83, 0xec, 0x7c, 0x53, 0x57),                // sub esp, 0x7c; push ebx; push edi
    UI_HOOK_CALL(0x63aee0, caviar_frame_w2, 0xe8, 0xa4, 0xba, 0x02, 0x00),            // call 0x666989
    UI_HOOK_CALL(0x63af00, caviar_frame_w1, 0xe8, 0x4c, 0x9e, 0x02, 0x00),            // call 0x664d51
    UI_HOOK_CALL(0x63af20, caviar_frame_w2_flag, 0xe8, 0x44, 0xd1, 0x02, 0x00),       // call 0x668069
    UI_HOOK_CALL(0x63af40, caviar_frame_w1_flag, 0xe8, 0x5c, 0xac, 0x02, 0x00),       // call 0x665ba1
    UI_HOOK(0x63af60, caviar_fill16, 0x53, 0x66, 0x8b, 0x44, 0x24, 0x0c),          // push ebx; mov ax, [esp+12]
    // The pieces, reached only from the entry points above (whose callers are Chiron's), hooked so that the
    // original's bodies are Chiron's too; each has the original's cdecl arguments.
    UI_HOOK(0x6385d0, caviar_lod, 0x8b, 0x54, 0x24, 0x04, 0xf6, 0x02, 0x01),       // mov edx, [esp+4]; test byte [edx], 1
    UI_HOOK(0x638620, alloc_into, 0x8b, 0x44, 0x24, 0x04, 0x50),                   // mov eax, [esp+4]; push eax
    UI_HOOK(0x638650, read_all, 0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x1c),   // push ebx..edi; mov edi, [esp+0x1c]
    UI_HOOK(0x6386b0, read_version, 0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04),  // mov eax, [esp+8]; mov ecx, [esp+4]
    UI_HOOK(0x6386d0, read_name, 0x8b, 0x44, 0x24, 0x08, 0x56),                    // mov eax, [esp+8]; push esi
    UI_HOOK(0x638720, read_header, 0x8b, 0x44, 0x24, 0x0c, 0x83, 0xec, 0x08),      // mov eax, [esp+12]; sub esp, 8
    UI_HOOK(0x6388c0, read_model, 0x8b, 0x44, 0x24, 0x0c, 0x83, 0xec, 0x08),       // mov eax, [esp+12]; sub esp, 8
    UI_HOOK(0x638ad0, read_part, 0x8b, 0x44, 0x24, 0x10, 0x83, 0xec, 0x08),        // mov eax, [esp+16]; sub esp, 8
    UI_HOOK(0x638cc0, read_frame_header, 0x8b, 0x44, 0x24, 0x0c, 0x83, 0xec, 0x08),  // mov eax, [esp+12]; sub esp, 8
    UI_HOOK(0x638de0, read_part_frames, 0x8b, 0x44, 0x24, 0x0c, 0x83, 0xec, 0x08),   // mov eax, [esp+12]; sub esp, 8
    UI_HOOK(0x6396a0, caviar_camera, 0x83, 0xec, 0x3c, 0x53, 0x55),                // sub esp, 0x3c; push ebx; push ebp
    UI_HOOK(0x63a280, caviar_extent, 0x81, 0xec, 0x84, 0x00, 0x00, 0x00),          // sub esp, 0x84
    UI_HOOK(0x63a9d0, caviar_box, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x0c),       // mov eax, [esp+4]; sub esp, 12
    UI_HOOK(0x63ad60, caviar_spans_a, 0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2),         // mov eax, [esp+4]; xor edx, edx
    UI_HOOK(0x63e950, caviar_splat, 0x83, 0xec, 0x50, 0x53, 0x55),                 // sub esp, 0x50; push ebx; push ebp
    UI_HOOK(0x63f000, caviar_splat_shadow, 0x83, 0xec, 0x58, 0x53, 0x55),          // sub esp, 0x58; push ebx; push ebp
    UI_HOOK(0x63f5e0, caviar_splat_rect, 0x83, 0xec, 0x50, 0x33, 0xc0),            // sub esp, 0x50; xor eax, eax
    UI_HOOK(0x63fa80, caviar_fixed_matrix, 0x8b, 0x44, 0x24, 0x04, 0xb9, 0x7c, 0x0a, 0x9c, 0x00),  // mov eax, [esp+4]; mov ecx, 0x9c0a7c
    UI_HOOK(0x63fca0, caviar_shade, 0x83, 0xec, 0x10, 0xd9, 0x44, 0x24, 0x1c),     // sub esp, 16; fld dword [esp+0x1c]
    UI_HOOK(0x6401b0, caviar_block_rect_entry, 0x83, 0xec, 0x18, 0x8b, 0x44, 0x24, 0x1c),  // sub esp, 0x18; mov eax, [esp+0x1c]
    UI_HOOK(0x6404f0, caviar_steps_entry, 0x83, 0xec, 0x34, 0x0f, 0xbf, 0x15, 0x42, 0x0a, 0x9c, 0x00),  // sub esp, 0x34; movsx edx, ...
};

struct hook_module caviar_module = {"caviar", caviar_hooks, UI_HOOK_COUNT(caviar_hooks), NULL, NULL, -1};
