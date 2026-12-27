// `host cvr_life V` (cvr_life.scene): the Caviar engine's functions no drawn model reaches (src/engine/caviar.c), run by
// the game's addresses on made-up input, so that the original runs in one snapcheck mode and Chiron's in the other.
// The engine's six callbacks are set by the class set-up (0x6392e0) to recorders: allocation from a static pool (so
// both modes get the same blocks and the blocks can be hashed whole), a free that notes each block, and reads from a
// made-up .cvr file in memory (at most 37 bytes a read, so that the loader's read loops turn). Variant 0 runs the class
// set-up's refusals and the CPU check, variants 1-4 load and free made-up models (one with the extra and morph chunks
// and chunks to skip, one in the old format with the old palette, one that counts more parts than it has, one cut short),
// variant 5 makes contexts (both pixel depths, with and without the shade table and rows) and runs the row tables, the
// second span set-up and the context free on them, variant 6 the two view normals, variant 7 the error text,
// variants 8-11 the four per-frame set-ups that patch the span drawers' code (the drawers' code hashed). Each
// variant's answers, the pool, the allocation and free logs and the engine's words go into slot V of a state region
// `cvr`; the engine's words are put back afterwards.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "code.h"
#include "game.h"

void scene_live_state(const char *name, const void *p, size_t size);  // scene.c

static uint32_t h_;
static void note(uint32_t v) { h_ = (h_ ^ v) * 16777619u; }
static void note_block(const void *p, size_t n) {
    for (size_t i = 0; p && i < n; i++) note(((const uint8_t *)p)[i]);
}
static void *fn(uint32_t addr) { return (void *)(uintptr_t)game_va(addr); }
static uint32_t *w32(uint32_t addr) { return (uint32_t *)game_at(addr); }

// ---- The callbacks ---------------------------------------------------------------------------------------------

static uint8_t pool[0x30000] __attribute__((aligned(16)));
static uint32_t pool_used;
static int alloc_fail_at, allocs;
static void *cb_alloc(int n) {
    note(0xa110c), note((uint32_t)n);
    if (++allocs == alloc_fail_at) return NULL;
    uint32_t size = ((uint32_t)n + 15) & ~15u;
    if (n < 0 || pool_used + size > sizeof pool) return NULL;
    void *p = pool + pool_used;
    pool_used += size;
    return p;
}
static void cb_free(void *p) { note(0xf4ee), note(p ? (uint32_t)((uint8_t *)p - pool) : 0xffffffff); }
static const uint8_t *file;
static int file_size, file_pos;
static int cb_read(int h, void *buf, int n) {
    if (h != 7 || file_pos >= file_size) return -1;
    int k = n < 37 ? n : 37;
    if (k > file_size - file_pos) k = file_size - file_pos;
    memcpy(buf, file + file_pos, (size_t)k);
    file_pos += k;
    return k;
}
static int cb_seek(int h, int n, int whence) {
    note(0x5eec), note((uint32_t)n), note((uint32_t)whence);
    if (h != 7 || whence != 1 || file_pos + n > file_size) return -1;
    return file_pos += n;
}
static int cb_unused(void) { return 0; }

// ---- Made-up files -----------------------------------------------------------------------------------------------

static uint8_t buf[0x3000];
static int len;
static void put32(uint32_t v) { memcpy(buf + len, &v, 4), len += 4; }
static void put_bytes(const void *p, int n) { memcpy(buf + len, p, (size_t)n), len += n; }
static void put_pattern(int n, uint8_t seed) {
    for (int i = 0; i < n; i++) buf[len++] = (uint8_t)(seed + i * 7);
}
static int open_chunk(uint32_t id) {
    int at = len;
    put32(id), put32(0);
    return at;
}
static void close_chunk(int at) {
    uint32_t size = (uint32_t)(len - at);
    memcpy(buf + at + 4, &size, 4);
}
static void leaf(uint32_t id, const void *p, int n) {
    int c = open_chunk(id);
    put_bytes(p, n);
    close_chunk(c);
}
static void leaf32(uint32_t id, uint32_t v) { leaf(id, &v, 4); }
static void leaf_pattern(uint32_t id, int n, uint8_t seed) {
    int c = open_chunk(id);
    put_pattern(n, seed);
    close_chunk(c);
}

// kind 0: the new format with every chunk; 1: the old format; 2: parts without a count; 3: cut short.
static void make_model(int kind) {
    len = 0;
    int top = open_chunk(0x525643);
    float version = kind == 1 ? 7.0f : 8.0f;
    leaf(0x1000000, &version, 4);
    leaf(0x2000000, "made-up model", 13);
    int hdr = open_chunk(0x3000000);
    leaf(0x1010000, "header", 6);
    if (kind == 1) leaf_pattern(0x1020000, 2 + 0x300 + 0x1000, 3);
    else leaf_pattern(0x1020000, 16, 3);
    leaf_pattern(0x1030000, 8, 9);
    leaf_pattern(0x1099999, 4, 1);  // unknown: skipped
    close_chunk(hdr);
    int model = open_chunk(0x4000000);
    leaf(0x4010000, "body", 4);
    leaf32(0x4020000, kind == 2 ? 3 : 2);  // kind 2: more parts counted than come
    leaf32(0x4030000, 2);
    for (int part = 0; part < 2; part++) {
        int p = open_chunk(0x4040000);
        leaf(0x4040100, part ? "p1" : "p0", 2);
        int fh = open_chunk(0x4040200);
        if (!part) leaf32(0x4040202, 0x100);
        int blk = open_chunk(0x4040201);
        put32(0x11), put32(0x20);  // the block's words: its size at 4
        put_pattern(part ? 0x18 : 0x28, (uint8_t)(0x40 + part));
        close_chunk(blk);
        leaf_pattern(0x4040299, 3, 5);  // unknown
        close_chunk(fh);
        int fr = open_chunk(0x4040300);
        leaf_pattern(0x4040301, kind == 3 ? 8 : 2, 0x21);  // a byte a frame (the cut model's too long)
        leaf_pattern(0x4040302, 24, 0x22);
        leaf_pattern(0x4040303, 72, 0x23);
        leaf_pattern(0x4040399, 2, 0x24);
        close_chunk(fr);
        if (kind == 3 && part == 1) {
            close_chunk(p), close_chunk(model), close_chunk(top);
            len -= 20;  // cut inside the last part
            return;
        }
        int ex = open_chunk(0x4040400);
        if (!part) leaf32(0x4040401, 0x77);
        leaf_pattern(0x4040402, part ? 3 : 6, 0x31);
        if (!part) leaf_pattern(0x4040403, 10, 0x32);
        leaf_pattern(0x4040499, 1, 0x33);
        close_chunk(ex);
        leaf_pattern(0x4040999, 5, 0x34);  // unknown
        close_chunk(p);
    }
    if (kind == 0) {
        int mo = open_chunk(0x4050000);
        leaf32(0x4050001, 0);
        int d = open_chunk(0x4050002);
        put32(0x5151), put32(0x10);  // the head: the shift is its second word
        put_pattern(0x2a - 8 + 0x20, 0x51);
        close_chunk(d);
        leaf_pattern(0x4050099, 2, 0x52);
        close_chunk(mo);
    }
    leaf_pattern(0x4099999, 3, 0x61);
    close_chunk(model);
    leaf_pattern(0xf000000, 6, 0x71);
    leaf_pattern(0x5000000, 4, 0x72);
    close_chunk(top);
}

// ---- The step ----------------------------------------------------------------------------------------------------

static uint32_t cvr_state[16];
enum { ENGINE = 0x9c0800, ENGINE_SIZE = 0x600, CONTEXTS = 0x9be69c, ERROR_TEXT = 0x9c0d60 };

// The CPU check (0x63e860) replaced for a call by one that answers a chosen kind, since the class set-up and the
// contexts refuse a CPU the check doesn't know (any after the Pentium II's family 6, as this one is).
static uint8_t fake_kind;
static void fake_cpu_check(void) { *(uint8_t *)game_at(0x9c0830) = fake_kind; }
static uint8_t cpu_saved[5];
static void fake_cpu_on(uint8_t kind) {
    fake_kind = kind;
    memcpy(cpu_saved, game_at(0x63e860), 5);
    code_put_rel32(game_at(0x63e860), 0xe9, (uint32_t)(uintptr_t)fake_cpu_check);
}
static void fake_cpu_off(void) { memcpy(game_at(0x63e860), cpu_saved, 5); }

static int class_setup(const uint32_t *cb) { return ((int (*)(const uint32_t *, int))fn(0x6392e0))(cb, 1); }

int scene_cvr_life(int v, int b, int c, int d) {
    (void)b, (void)c, (void)d;
    if (v < 0 || v >= 16) return -1;
    static uint8_t saved[ENGINE_SIZE];
    memcpy(saved, game_at(ENGINE), sizeof saved);
    uint32_t saved_contexts = *w32(CONTEXTS);
    h_ = 2166136261u, pool_used = 0, alloc_fail_at = 0, allocs = 0;
    memset(pool, 0, sizeof pool);
    uint32_t cbs[6] = {(uint32_t)(uintptr_t)cb_alloc, (uint32_t)(uintptr_t)cb_free, (uint32_t)(uintptr_t)cb_read,
                       (uint32_t)(uintptr_t)cb_unused, (uint32_t)(uintptr_t)cb_seek, (uint32_t)(uintptr_t)cb_unused};
    int answer = 0;
    if (v == 0) {
        // Refusals: no table, a table with a hole; then a good one, with the words it clears set first.
        note((uint32_t)class_setup(NULL)), note_block(game_at(ERROR_TEXT), 32);
        uint32_t hole[6];
        memcpy(hole, cbs, sizeof hole);
        hole[4] = 0;
        note((uint32_t)class_setup(hole)), note_block(game_at(ERROR_TEXT), 32);
        *w32(0x9c0834) = 0x1234, *w32(0x9c0b78) = 0x5678;
        *(uint8_t *)game_at(0x9c0830) = 0xee, *(uint8_t *)game_at(0x9c0b70) = 0xee;
        answer = class_setup(cbs);  // this CPU's own kind
        note_block(game_at(0x9c0b78), 0x20), note(*w32(0x9c0834));
        note(*(uint8_t *)game_at(0x9c0830)), note(*(uint8_t *)game_at(0x9c0b70));
        static const uint8_t kinds[] = {4, 1, 5, 6, 0};
        for (int k = 0; k < 5; k++) {  // known kinds, then ones refused
            *w32(0x9c0834) = 0x1234, *w32(0x9c0b78) = 0x5678;
            fake_cpu_on(kinds[k]);
            note((uint32_t)class_setup(cbs));
            fake_cpu_off();
            note_block(game_at(0x9c0b78), 0x20), note(*w32(0x9c0834)), note_block(game_at(ERROR_TEXT), 32);
        }
        ((void (*)(void))fn(0x63e860))();  // the CPU check alone
        note(*(uint8_t *)game_at(0x9c0830)), note(*(uint8_t *)game_at(0x9c0b70));
    } else if (v >= 1 && v <= 4) {
        class_setup(cbs);
        make_model(v - 1);
        file = buf, file_size = len, file_pos = 0;
        void *m = ((void *(*)(int))fn(0x6381f0))(7);
        note(m ? (uint32_t)((uint8_t *)m - pool) : 0xffffffff), note((uint32_t)file_pos);
        note_block(game_at(ERROR_TEXT), 40);
        note_block(pool, pool_used);
        if (m) ((void (*)(void *))fn(0x638430))(m);
        ((void (*)(void *))fn(0x638430))(NULL);
        answer = m != NULL;
    } else if (v == 5) {
        fake_cpu_on(4);
        class_setup(cbs);
        fake_cpu_off();
        static uint8_t colours[0x3000], shades[0x20000];
        for (unsigned i = 0; i < sizeof colours; i++) colours[i] = (uint8_t)(i * 13 + 1);
        for (unsigned i = 0; i < sizeof shades; i++) shades[i] = (uint8_t)(i * 5 + 3);
        static uint8_t target[0x40];  // static: the context keeps its address
        // Contexts: 1 and 2 bytes a pixel, flag 1 clear and set, the shade table or none, rows or none, a refused
        // row table.
        static const int cases[][5] = {{1, 0, 1, 12, 0}, {2, 1, 0, 9, 0}, {2, 0, 1, 0, 0}, {1, 1, 1, 7, 4}};
        for (int k = 0; k < 4; k++) {
            memset(target, 0, sizeof target);
            uint32_t *t = (uint32_t *)target;
            t[1] = 0x20000000, t[3] = 16, t[4] = (uint32_t)cases[k][3], t[5] = 40, t[6] = 24;
            target[0x20] = (uint8_t)cases[k][0];
            *(uint8_t *)game_at(0x9c0830) = (uint8_t)(k == 1 ? 3 : 1 + k);  // the kinds choose the span set-up
            alloc_fail_at = cases[k][4] ? allocs + cases[k][4] : 0;
            uint8_t *ctx = ((void *(*)(uint32_t, const void *, const void *, void *, int))fn(0x6393c0))(
                (uint32_t)cases[k][1], colours, cases[k][2] ? shades : NULL, target, k);
            note(ctx ? (uint32_t)(ctx - pool) : 0xffffffff), note(*w32(CONTEXTS) - saved_contexts);
            if (!ctx) continue;
            alloc_fail_at = 0;
            if (k == 1) {
                t[4] = 5;
                note((uint32_t)((int (*)(void *))fn(0x63f9b0))(ctx));  // the row tables again, for 5 rows
                alloc_fail_at = allocs + 2;
                note((uint32_t)((int (*)(void *))fn(0x63f9b0))(ctx));  // refused
                note_block(game_at(ERROR_TEXT), 28);
                alloc_fail_at = 0;
            }
            target[0x20] = (uint8_t)(3 - cases[k][0]);
            ((void (*)(void *))fn(0x63ae20))(ctx);  // the other span set-up, at the other depth
            target[0x20] = 7;
            note_block(ctx, 0x80);
            ((void (*)(void *))fn(0x63ae20))(ctx);  // an unknown depth
            note_block(ctx, 0x80);
            note_block(pool, pool_used);
            ((void (*)(void *))fn(0x639630))(ctx);
            note(*w32(CONTEXTS) - saved_contexts);
        }
    } else if (v == 6) {
        // The view normals: the inverse the shade index keeps, for flag 1 clear and set, and the shadow's matrix.
        static const float mats[][9] = {{1, 0, 0, 0, 1, 0, 0, 0, 1},
                                        {0.6f, -0.8f, 0.1f, 0.8f, 0.6f, -0.3f, 0.05f, 0.2f, -0.97f},
                                        {-0.2f, 0.4f, 0.9f, 0.7f, -0.6f, 0.3f, 0.5f, 0.7f, -0.25f},
                                        {2, 0.5f, -1, 0.25f, -3, 0.5f, 1, 1, 0.125f}};
        for (int k = 0; k < 4; k++)
            for (int flag = 0; flag < 2; flag++) {
                memcpy(game_at(0x9c0aa0), mats[k], 36);
                uint8_t ctx[4] = {(uint8_t)(flag | 2), 0, 0, 0};
                ((void (*)(void *))fn(0x63fe00))(ctx);
                note_block(game_at(0x9c0a70), 12), note(*w32(0x9c0ac8)), note(*w32(0x9c0b74));
            }
        for (int k = 0; k < 4; k++) {
            ((void (*)(const float *))fn(0x63ffe0))(mats[k]);
            note_block(game_at(0x9c0aa0), 36), note(*w32(0x9c0ac4));
            note_block(game_at(0x9c0a70), 12), note(*w32(0x9c0ac8)), note(*w32(0x9c0b74));
        }
    } else if (v == 7) {
        ((void (*)(const char *))fn(0x639390))("made-up error");
        note_block(game_at(ERROR_TEXT), 16);
        ((void (*)(const char *))fn(0x639390))("");
        note_block(game_at(ERROR_TEXT), 16);
    } else if (v >= 8 && v <= 11) {
        // The four per-frame set-ups (0x63aee0, 0x63af00, 0x63af20, 0x63af40, one a variant), which write the
        // engine's words into the span drawers' instructions: each run on three patterns of those words, _SELFMOD
        // hashed after each and put back at the end.
        static const uint32_t words[] = {0x9be6a4, 0x9be6a8, 0x9be6ac, 0x9be6b0, 0x9be6b4, 0x9be6b8, 0x9be6bc,
                                         0x9c082c, 0x9c09f8, 0x9c0a18};
        enum { SELFMOD = 0x664000, SELFMOD_SIZE = 0x415d, NW = sizeof words / sizeof *words };
        static uint8_t code[SELFMOD_SIZE];
        uint32_t kept[NW];
        memcpy(code, game_at(SELFMOD), SELFMOD_SIZE);
        for (unsigned j = 0; j < NW; j++) kept[j] = *w32(words[j]);
        static const uint32_t setups[] = {0x63aee0, 0x63af00, 0x63af20, 0x63af40};
        for (int k = v - 8; k == v - 8; k++)
            for (uint32_t p = 0; p < 3; p++) {
                for (unsigned j = 0; j < NW; j++) *w32(words[j]) = 0x01000193u * (j + 1) * (p + 3 + (uint32_t)k);
                ((void (*)(void))fn(setups[k]))();
                note_block(game_at(SELFMOD), SELFMOD_SIZE);
            }
        memcpy(game_at(SELFMOD), code, SELFMOD_SIZE);
        for (unsigned j = 0; j < NW; j++) *w32(words[j]) = kept[j];
    }
    note((uint32_t)answer);
    memcpy(game_at(ENGINE), saved, sizeof saved);
    *w32(CONTEXTS) = saved_contexts;
    cvr_state[v] = h_;
    for (int i = 0; i < 16; i++) fprintf(stderr, "chiron: cvr slot %d %08x\n", i, cvr_state[i]);
    scene_live_state("cvr", cvr_state, sizeof cvr_state);
    return answer;
}


