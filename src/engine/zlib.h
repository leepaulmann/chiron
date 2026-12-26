// The game's zlib 1.0.2 (zlib.c): the stream, and the functions the game's build has, named zl_ after zlib's names.
#pragma once

#include <stdint.h>

typedef void *(*zl_alloc_func)(void *opaque, unsigned items, unsigned size);
typedef void (*zl_free_func)(void *opaque, void *address);

// zlib 1.0.2's z_stream, 0x38 bytes.
typedef struct zl_stream {
    const uint8_t *next_in;  // next input byte
    uint32_t avail_in;       // number of bytes available at next_in
    uint32_t total_in;       // total number of input bytes read so far
    uint8_t *next_out;       // next output byte should be put there
    uint32_t avail_out;      // remaining free space at next_out
    uint32_t total_out;      // total number of bytes output so far
    char *msg;               // last error message, a string of the game's, or NULL
    struct internal_state *state;
    zl_alloc_func zalloc;
    zl_free_func zfree;
    void *opaque;
    int32_t data_type;  // best guess about the data type: ascii or binary
    uint32_t adler;     // adler32 value of the uncompressed data
    uint32_t reserved;
} zl_stream;
_Static_assert(sizeof(zl_stream) == 0x38, "z_stream");

struct internal_state;
typedef struct internal_state zl_deflate_state;
typedef struct zl_inflate_huft zl_inflate_huft;
typedef struct zl_inflate_blocks_state zl_inflate_blocks_state;
typedef struct zl_inflate_codes_state zl_inflate_codes_state;
typedef uint32_t (*zl_check_func)(uint32_t check, const uint8_t *buf, unsigned len);

// deflate.c
int zl_deflateInit_(zl_stream *strm, int level, const char *version, int stream_size);  // 0x63cf00
int zl_deflateInit2_(zl_stream *strm, int level, int method, int window_bits, int mem_level, int strategy,
                     const char *version, int stream_size);  // 0x63cf30
int zl_deflateReset(zl_stream *strm);                         // 0x63d120
int zl_deflate(zl_stream *strm, int flush);                   // 0x63d1a0
void zl_putShortMSB(zl_deflate_state *s, unsigned b);         // 0x63d420
void zl_flush_pending(zl_stream *strm);                       // 0x63d450
int zl_deflateEnd(zl_stream *strm);                           // 0x63d4d0
void zl_lm_init(zl_deflate_state *s);                         // 0x63d560
int zl_deflate_stored(zl_deflate_state *s, int flush);        // 0x63d600
void zl_fill_window(zl_deflate_state *s);                     // 0x63d6f0
int zl_read_buf(zl_stream *strm, char *buf, unsigned size);   // 0x63d820
int zl_deflate_fast(zl_deflate_state *s, int flush);          // 0x63d8a0
unsigned zl_longest_match(zl_deflate_state *s, unsigned cur_match);  // 0x63dad0
int zl_deflate_slow(zl_deflate_state *s, int flush);          // 0x63dc40
// inflate.c
int zl_inflateReset(zl_stream *z);                                                // 0x63df40
int zl_inflateEnd(zl_stream *z);                                                  // 0x63df90
int zl_inflateInit2_(zl_stream *z, int w, const char *version, int stream_size);  // 0x63dfe0
int zl_inflateInit_(zl_stream *z, const char *version, int stream_size);          // 0x63e0f0
int zl_inflate(zl_stream *z, int f);                                              // 0x63e110
// zutil.c, adler32.c
void *zl_zcalloc(void *opaque, unsigned items, unsigned size);                // 0x640a50
void zl_zcfree(void *opaque, void *ptr);                                      // 0x640a70
uint32_t zl_adler32(uint32_t adler, const uint8_t *buf, unsigned len);        // 0x640a80
// trees.c
void zl_tr_init(zl_deflate_state *s);                                          // 0x640bb0
void zl_tr_static_init(void);                                                 // 0x640c30
void zl_init_block(zl_deflate_state *s);                                       // 0x640e50
void zl_tr_stored_block(zl_deflate_state *s, char *buf, uint32_t stored_len, int eof);  // 0x640f40
void zl_tr_align(zl_deflate_state *s);                                         // 0x641000
uint32_t zl_tr_flush_block(zl_deflate_state *s, char *buf, uint32_t stored_len, int eof);  // 0x641280
int zl_tr_tally(zl_deflate_state *s, unsigned dist, unsigned lc);              // 0x642350
unsigned zl_bi_reverse(unsigned code, int len);                                // 0x642940
// infblock.c, inftrees.c, infcodes.c, infutil.c, inffast.c
void zl_inflate_blocks_reset(zl_inflate_blocks_state *s, zl_stream *z, uint32_t *c);         // 0x642b10
zl_inflate_blocks_state *zl_inflate_blocks_new(zl_stream *z, zl_check_func c, unsigned w);  // 0x642bb0
int zl_inflate_blocks(zl_inflate_blocks_state *s, zl_stream *z, int r);                       // 0x642c20
int zl_inflate_blocks_free(zl_inflate_blocks_state *s, zl_stream *z, uint32_t *c);           // 0x643950
int zl_inflate_trees_free(zl_inflate_huft *t, zl_stream *z);                                // 0x644100
void *zl_falloc(void *q, unsigned n, unsigned s);                                           // 0x6440e0
int zl_inflate_flush(zl_inflate_blocks_state *s, zl_stream *z, int r);                        // 0x644930

// Reads huft_build made past the code values it set (an incomplete code set; see zlib.c).
extern int zl_stale_reads;
// Inputs on which the original would read or write outside its window, stopped here (see zlib.c).
extern int zl_wild;

// The game's addresses the code reads: its tables (computed at start or constant) and its strings.
enum {
    ZG_VERSION = 0x697f28,         // "1.0.2"
    ZG_CONFIG_TABLE = 0x698cf0,    // deflate's configuration_table[10] (good, lazy, nice, chain, func)
    ZG_ERRMSG = 0x698e10,          // z_errmsg[10]
    ZG_EXTRA_LBITS = 0x698ea8,     // int[29]
    ZG_EXTRA_DBITS = 0x698f1c,     // int[30]
    ZG_EXTRA_BLBITS = 0x698f94,    // int[19]
    ZG_BL_ORDER = 0x698fe0,        // uch[19]
    ZG_STATIC_L_DESC = 0x698ff8,   // static_tree_desc
    ZG_STATIC_D_DESC = 0x699010,
    ZG_STATIC_BL_DESC = 0x699028,
    ZG_BORDER = 0x69903c,          // uInt[19]
    ZG_CPLENS = 0x6a5a90,          // uInt[31]
    ZG_CPLEXT = 0x6a5b0c,          // uInt[31]
    ZG_CPDIST = 0x6a5b88,          // uInt[30]
    ZG_CPDEXT = 0x6a5c00,          // uInt[30]
    ZG_INFLATE_MASK = 0x6a5d3c,    // uInt[17]
    ZG_LENGTH_CODE = 0x9beb1c,     // uch[256]: computed by tr_static_init, like the five below
    ZG_BASE_LENGTH = 0x9bec1c,     // int[29]
    ZG_DIST_CODE = 0x9bec90,       // uch[512]
    ZG_STATIC_LTREE = 0x9bee90,    // ct_data[288]
    ZG_STATIC_DTREE = 0x9bf310,    // ct_data[30]
    ZG_BASE_DIST = 0x9bf388,       // int[30]
    ZG_STATIC_INIT_DONE = 0x9bf400,
    ZG_FIXED_TD = 0x9bf408,        // inflate_trees_fixed's tables, built once
    ZG_FIXED_TL = 0x9bf40c,
    ZG_FIXED_MEM = 0x9bf410,       // inflate_huft[530]
    ZG_FIXED_BD = 0x9c04a0,
    ZG_FIXED_BL = 0x9c04a4,
    ZG_FIXED_BUILT = 0x9c04a8,
    ZG_GLOBALS_END = 0x9c04ac,     // the computed tables and flags run from ZG_LENGTH_CODE to here
    ZG_MSG_DICT = 0x698d68,        // "need dictionary"
    ZG_MSG_CHECK = 0x698d78,       // "incorrect data check"
    ZG_MSG_HEADER = 0x698d90,      // "incorrect header check"
    ZG_MSG_WINDOW = 0x698da8,      // "invalid window size"
    ZG_MSG_METHOD = 0x698dbc,      // "unknown compression method"
    ZG_MSG_REPEAT = 0x699088,      // "invalid bit length repeat"
    ZG_MSG_SYMBOLS = 0x6990a4,     // "too many length or distance symbols"
    ZG_MSG_STORED = 0x6990c8,      // "invalid stored block lengths"
    ZG_MSG_BLOCK_TYPE = 0x6990e8,  // "invalid block type"
    ZG_MSG_BITS_INCOMPLETE = 0x6a5c78,  // "incomplete dynamic bit lengths tree"
    ZG_MSG_BITS_OVER = 0x6a5c9c,        // "oversubscribed dynamic bit lengths tree"
    ZG_MSG_LIT_INCOMPLETE = 0x6a5cc4,   // "incomplete literal/length tree"
    ZG_MSG_LIT_OVER = 0x6a5ce4,         // "oversubscribed literal/length tree"
    ZG_MSG_DIST_CODE = 0x6a5d08,        // "invalid distance code"
    ZG_MSG_LIT_CODE = 0x6a5d20,         // "invalid literal/length code"
    // Functions whose addresses the code stores (the defaults it puts in a stream, the check function, the fixed
    // tables' allocator): a call through one reaches Chiron's code by its hook.
    ZG_ZCALLOC = 0x640a50, ZG_ZCFREE = 0x640a70, ZG_ADLER32 = 0x640a80, ZG_FALLOC = 0x6440e0,
};
