/* The game's zlib 1.0.2, altered for Chiron (see below); the original notice follows.

  zlib.h -- interface of the 'zlib' general purpose compression library
  version 1.0.2, May 23rd, 1996.

  Copyright (C) 1995-1996 Jean-loup Gailly and Mark Adler

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

  Jean-loup Gailly        Mark Adler
  gzip@prep.ai.mit.edu    madler@alumni.caltech.edu
*/

// ALTERED SOURCE. terranx.exe links zlib 1.0.2 (deflate 0x63cf00..0x63df3f, inflate 0x63df40..0x63e53f, zcalloc,
// zcfree and adler32 0x640a50..0x640baf, trees 0x640bb0..0x642b0f, infblock, inftrees, infcodes, infutil and inffast
// 0x642b10..0x644dbf). This file is zlib 1.0.2's deflate.c, trees.c, adler32.c, inflate.c, infblock.c,
// inftrees.c, infcodes.c, infutil.c and inffast.c (with the types of their headers) as the game's build compiles
// them (no DEBUG, no ASMV, no UNALIGNED_OK, no PKZIP_BUG_WORKAROUND), changed so:
// - the functions are prefixed zl_ (zlib's own names would clash with a system zlib), keep only what the game's
//   build has (no deflateSetDictionary, deflateParams, deflateCopy, inflateSetDictionary, inflateSync or
//   inflate_set_dictionary: the linker dropped them), and are written with prototypes;
// - every table and flag is the game's own, read through game_at(): the constant tables (configuration_table,
//   extra bits, bl_order, the tree descriptors, border, cplens/cplext/cpdist/cpdext, inflate_mask, z_errmsg),
//   the tables tr_static_init computes (length_code, base_length, dist_code, static_ltree, static_dtree,
//   base_dist and its done flag) and inflate_trees_fixed's (fixed_mem and the rest), since the original's code
//   shares them; messages are the game's strings;
// - the function addresses it stores are the game's (the default zalloc and zfree, adler32 as the blocks' check
//   function, falloc in the fixed tables' stream), and it calls deflate's compress function through the game's
//   configuration_table, so those calls reach Chiron's code through the hooks;
// - the two state structs zlib names internal_state are split: deflate's keeps the name (it is what z_stream
//   points to), inflate's is inflate_internal; inflate's and infblock's modes are prefixed I_ and B_;
// - huft_build's table entries: the original builds each entry in a local struct whose bytes 2 and 3 (padding
//   beside exop and bits) it never sets and copies all eight bytes into the table, so those two bytes come from its
//   stack frame; here they are 0. Nothing reads them; the checks leave them out;
// - for an incomplete code set huft_build reads values past those it set in its v[] (corrupt input only): the
//   original reads its stack there, this one zeros (zl_stale_reads);
// - two inputs on which the original reads or writes outside its window are stopped with Z_DATA_ERROR (zl_wild).
// Bugs of zlib 1.0.2 itself that the game's copy has and this one keeps (the game always packs at the default level
// and strategy with a 15-bit window, so it never meets them): deflate with an 8-bit window reads and writes outside
// its buffers; Z_HUFFMAN_ONLY at the lazy levels (4 to 9) can write a stream that does not decode (seen with the
// input in small pieces, or a small window); and at level 0 with a window smaller than 15 bits the last stored
// block is not marked as the last.

#include "zlib.h"

#include <stdint.h>
#include <string.h>

#include "game.h"
#include "hooks.h"
#include "shadow.h"

// zconf.h, zlib.h and zutil.h, as far as this file needs them.
typedef unsigned char Byte;
typedef unsigned int uInt;
typedef uint32_t uLong;
typedef Byte Bytef;
typedef char charf;
typedef int intf;
typedef uInt uIntf;
typedef uLong uLongf;
typedef void *voidpf;
typedef unsigned char uch;
typedef uch uchf;
typedef unsigned short ush;
typedef ush ushf;
typedef uint32_t ulg;
typedef zl_stream z_stream;
typedef zl_check_func check_func;
#define FAR
#define OF(args) args
#define local static

#define Z_NO_FLUSH 0
#define Z_PARTIAL_FLUSH 1
#define Z_SYNC_FLUSH 2
#define Z_FULL_FLUSH 3
#define Z_FINISH 4
#define Z_OK 0
#define Z_STREAM_END 1
#define Z_NEED_DICT 2
#define Z_STREAM_ERROR (-2)
#define Z_DATA_ERROR (-3)
#define Z_MEM_ERROR (-4)
#define Z_BUF_ERROR (-5)
#define Z_VERSION_ERROR (-6)
#define Z_DEFAULT_COMPRESSION (-1)
#define Z_HUFFMAN_ONLY 2
#define Z_DEFAULT_STRATEGY 0
#define Z_FILTERED 1
#define Z_BINARY 0
#define Z_ASCII 1
#define Z_UNKNOWN 2
#define Z_DEFLATED 8
#define Z_NULL 0
#define MAX_MEM_LEVEL 9
#define MAX_WBITS 15
#define DEF_WBITS MAX_WBITS
#define DEF_MEM_LEVEL 8
#define STORED_BLOCK 0
#define STATIC_TREES 1
#define DYN_TREES 2
#define MIN_MATCH 3
#define MAX_MATCH 258
#define PRESET_DICT 0x20

// A string of the game's, and z_errmsg[] (indexed by 2 - error).
static char *zg_str(uint32_t addr) { return (char *)game_at(addr); }
#define ERR_MSG(err) (((char **)game_at(ZG_ERRMSG))[Z_NEED_DICT - (err)])
#define ERR_RETURN(strm, err) return (strm->msg = ERR_MSG(err), (err))
#define ZLIB_VERSION ((const char *)game_at(ZG_VERSION))

#define zmemcpy memcpy
#define zmemzero(dest, len) memset(dest, 0, len)
#define ZALLOC(strm, items, size) (*((strm)->zalloc))((strm)->opaque, (items), (size))
#define ZFREE(strm, addr) (*((strm)->zfree))((strm)->opaque, (voidpf)(addr))
#define TRY_FREE(s, p) {if (p) ZFREE(s, p);}

// The function addresses the original stores, as Chiron's game image has them.
#define zcalloc ((zl_alloc_func)(uintptr_t)game_va(ZG_ZCALLOC))
#define zcfree ((zl_free_func)(uintptr_t)game_va(ZG_ZCFREE))
#define adler32 ((check_func)(uintptr_t)game_va(ZG_ADLER32))
#define falloc ((zl_alloc_func)(uintptr_t)game_va(ZG_FALLOC))

// inftrees.h
struct zl_inflate_huft {
  union {
    struct {
      Byte Exop;        /* number of extra bits or operation */
      Byte Bits;        /* number of bits in this code or subcode */
    } what;
    Bytef *pad;         /* pad structure to a power of 2 (4 bytes for */
  } word;               /*  16-bit, 8 bytes for 32-bit machines) */
  union {
    uInt Base;          /* literal, length base, or distance base */
    zl_inflate_huft *Next; /* pointer to next level of table */
  } more;
};
typedef zl_inflate_huft inflate_huft;
_Static_assert(sizeof(inflate_huft) == 8, "inflate_huft");

// infcodes.h, infblock.h, infutil.h
typedef zl_inflate_codes_state inflate_codes_statef;
typedef zl_inflate_blocks_state inflate_blocks_statef;

typedef enum {
      TYPE,     /* get type bits (3, including end bit) */
      LENS,     /* get lengths for stored */
      STORED,   /* processing stored block */
      TABLE,    /* get table lengths */
      BTREE,    /* get bit lengths tree for a dynamic block */
      DTREE,    /* get length, distance trees for a dynamic block */
      CODES,    /* processing fixed or dynamic block */
      DRY,      /* output remaining window bytes */
      B_DONE,   /* finished last block, done */
      B_BAD}    /* got a data error--stuck here */
inflate_block_mode;

/* inflate blocks semi-private state */
struct zl_inflate_blocks_state {

  /* mode */
  inflate_block_mode  mode;     /* current inflate_block mode */

  /* mode dependent information */
  union {
    uInt left;          /* if STORED, bytes left to copy */
    struct {
      uInt table;               /* table lengths (14 bits) */
      uInt index;               /* index into blens (or border) */
      uIntf *blens;             /* bit lengths of codes */
      uInt bb;                  /* bit length tree depth */
      inflate_huft *tb;         /* bit length decoding tree */
    } trees;            /* if DTREE, decoding info for trees */
    struct {
      inflate_huft *tl;
      inflate_huft *td;         /* trees to free */
      inflate_codes_statef
         *codes;
    } decode;           /* if CODES, current state */
  } sub;                /* submode */
  uInt last;            /* true if this block is the last block */

  /* mode independent information */
  uInt bitk;            /* bits in bit buffer */
  uLong bitb;           /* bit buffer */
  Bytef *window;        /* sliding window */
  Bytef *end;           /* one byte after sliding window */
  Bytef *read;          /* window read pointer */
  Bytef *write;         /* window write pointer */
  check_func checkfn;   /* check function */
  uLong check;          /* check on output */

};
_Static_assert(sizeof(struct zl_inflate_blocks_state) == 0x3c, "inflate_blocks_state");

#define inflate_mask ((const uInt *)game_at(ZG_INFLATE_MASK))

/* defines for inflate input/output */
/*   update pointers and return */
#define UPDBITS {s->bitb=b;s->bitk=k;}
#define UPDIN {z->avail_in=n;z->total_in+=p-z->next_in;z->next_in=p;}
#define UPDOUT {s->write=q;}
#define UPDATE {UPDBITS UPDIN UPDOUT}
#define LEAVE {UPDATE return zl_inflate_flush(s,z,r);}
/*   get bytes and bits */
#define LOADIN {p=(Bytef *)z->next_in;n=z->avail_in;b=s->bitb;k=s->bitk;}
#define NEEDBYTE {if(n)r=Z_OK;else LEAVE}
#define NEXTBYTE (n--,*p++)
#define NEEDBITS(j) {while(k<(j)){NEEDBYTE;b|=((uLong)NEXTBYTE)<<k;k+=8;}}
#define DUMPBITS(j) {b>>=(j);k-=(j);}
/*   output bytes */
#define WAVAIL (uInt)(q<s->read?s->read-q-1:s->end-q)
#define LOADOUT {q=s->write;m=(uInt)WAVAIL;}
#define WRAP {if(q==s->end&&s->read!=s->window){q=s->window;m=(uInt)WAVAIL;}}
#define FLUSH {UPDOUT r=zl_inflate_flush(s,z,r); LOADOUT}
#define NEEDOUT {if(m==0){WRAP if(m==0){FLUSH WRAP if(m==0) LEAVE}}r=Z_OK;}
#define OUTBYTE(a) {*q++=(Byte)(a);m--;}
/*   load local pointers */
#define LOAD {LOADIN LOADOUT}

// deflate.h
#define LENGTH_CODES 29
/* number of length codes, not counting the special END_BLOCK code */

#define LITERALS  256
/* number of literal bytes 0..255 */

#define L_CODES (LITERALS+1+LENGTH_CODES)
/* number of Literal or Length codes, including the END_BLOCK code */

#define D_CODES   30
/* number of distance codes */

#define BL_CODES  19
/* number of codes used to transfer the bit lengths */

#define HEAP_SIZE (2*L_CODES+1)
/* maximum heap size */

#define MAX_BITS 15
/* All codes must not exceed MAX_BITS bits */

#define INIT_STATE    42
#define BUSY_STATE   113
#define FINISH_STATE 666
/* Stream status */


/* Data structure describing a single value and its code string. */
typedef struct ct_data_s {
    union {
        ush  freq;       /* frequency count */
        ush  code;       /* bit string */
    } fc;
    union {
        ush  dad;        /* father node in Huffman tree */
        ush  len;        /* length of bit string */
    } dl;
} FAR ct_data;

#define Freq fc.freq
#define Code fc.code
#define Dad  dl.dad
#define Len  dl.len

typedef struct static_tree_desc_s  static_tree_desc;

typedef struct tree_desc_s {
    ct_data *dyn_tree;           /* the dynamic tree */
    int     max_code;            /* largest code with non zero frequency */
    static_tree_desc *stat_desc; /* the corresponding static tree */
} FAR tree_desc;

typedef ush Pos;
typedef Pos FAR Posf;
typedef unsigned IPos;

/* A Pos is an index in the character window. We use short instead of int to
 * save space in the various tables. IPos is used only for parameter passing.
 */

typedef struct internal_state {
    z_stream *strm;      /* pointer back to this zlib stream */
    int   status;        /* as the name implies */
    Bytef *pending_buf;  /* output still pending */
    Bytef *pending_out;  /* next pending byte to output to the stream */
    int   pending;       /* nb of bytes in the pending buffer */
    int   noheader;      /* suppress zlib header and adler32 */
    Byte  data_type;     /* UNKNOWN, BINARY or ASCII */
    Byte  method;        /* STORED (for zip only) or DEFLATED */
    int   last_flush;    /* value of flush param for previous deflate call */

                /* used by deflate.c: */

    uInt  w_size;        /* LZ77 window size (32K by default) */
    uInt  w_bits;        /* log2(w_size)  (8..16) */
    uInt  w_mask;        /* w_size - 1 */

    Bytef *window;
    /* Sliding window. Input bytes are read into the second half of the window,
     * and move to the first half later to keep a dictionary of at least wSize
     * bytes. With this organization, matches are limited to a distance of
     * wSize-MAX_MATCH bytes, but this ensures that IO is always
     * performed with a length multiple of the block size. Also, it limits
     * the window size to 64K, which is quite useful on MSDOS.
     * To do: use the user input buffer as sliding window.
     */

    ulg window_size;
    /* Actual size of window: 2*wSize, except when the user input buffer
     * is directly used as sliding window.
     */

    Posf *prev;
    /* Link to older string with same hash index. To limit the size of this
     * array to 64K, this link is maintained only for the last 32K strings.
     * An index in this array is thus a window index modulo 32K.
     */

    Posf *head; /* Heads of the hash chains or NIL. */

    uInt  ins_h;          /* hash index of string to be inserted */
    uInt  hash_size;      /* number of elements in hash table */
    uInt  hash_bits;      /* log2(hash_size) */
    uInt  hash_mask;      /* hash_size-1 */

    uInt  hash_shift;
    /* Number of bits by which ins_h must be shifted at each input
     * step. It must be such that after MIN_MATCH steps, the oldest
     * byte no longer takes part in the hash key, that is:
     *   hash_shift * MIN_MATCH >= hash_bits
     */

    long block_start;
    /* Window position at the beginning of the current output block. Gets
     * negative when the window is moved backwards.
     */

    uInt match_length;           /* length of best match */
    IPos prev_match;             /* previous match */
    int match_available;         /* set if previous match exists */
    uInt strstart;               /* start of string to insert */
    uInt match_start;            /* start of matching string */
    uInt lookahead;              /* number of valid bytes ahead in window */

    uInt prev_length;
    /* Length of the best match at previous step. Matches not greater than this
     * are discarded. This is used in the lazy match evaluation.
     */

    uInt max_chain_length;
    /* To speed up deflation, hash chains are never searched beyond this
     * length.  A higher limit improves compression ratio but degrades the
     * speed.
     */

    uInt max_lazy_match;
    /* Attempt to find a better match only when the current match is strictly
     * smaller than this value. This mechanism is used only for compression
     * levels >= 4.
     */
#   define max_insert_length  max_lazy_match
    /* Insert new strings in the hash table only if the match length is not
     * greater than this length. This saves time but degrades compression.
     * max_insert_length is used only for compression levels <= 3.
     */

    int level;    /* compression level (1..9) */
    int strategy; /* favor or force Huffman coding*/

    uInt good_match;
    /* Use a faster search when the previous match is longer than this */

    int nice_match; /* Stop searching when current match exceeds this */

                /* used by trees.c: */
    /* Didn't use ct_data typedef below to supress compiler warning */
    struct ct_data_s dyn_ltree[HEAP_SIZE];   /* literal and length tree */
    struct ct_data_s dyn_dtree[2*D_CODES+1]; /* distance tree */
    struct ct_data_s bl_tree[2*BL_CODES+1];  /* Huffman tree for bit lengths */

    struct tree_desc_s l_desc;               /* desc. for literal tree */
    struct tree_desc_s d_desc;               /* desc. for distance tree */
    struct tree_desc_s bl_desc;              /* desc. for bit length tree */

    ush bl_count[MAX_BITS+1];
    /* number of codes at each bit length for an optimal tree */

    int heap[2*L_CODES+1];      /* heap used to build the Huffman trees */
    int heap_len;               /* number of elements in the heap */
    int heap_max;               /* element of largest frequency */
    /* The sons of heap[n] are heap[2*n] and heap[2*n+1]. heap[0] is not used.
     * The same heap array is used to build all trees.
     */

    uch depth[2*L_CODES+1];
    /* Depth of each subtree used as tie breaker for trees of equal frequency
     */

    uchf *l_buf;          /* buffer for literals or lengths */

    uInt  lit_bufsize;
    /* Size of match buffer for literals/lengths.  There are 4 reasons for
     * limiting lit_bufsize to 64K:
     *   - frequencies can be kept in 16 bit counters
     *   - if compression is not successful for the first block, all input
     *     data is still in the window so we can still emit a stored block even
     *     when input comes from standard input.  (This can also be done for
     *     all blocks if lit_bufsize is not greater than 32K.)
     *   - if compression is not successful for a file smaller than 64K, we can
     *     even emit a stored file instead of a stored block (saving 5 bytes).
     *     This is applicable only for zip (not gzip or zlib).
     *   - creating new Huffman trees less frequently may not provide fast
     *     adaptation to changes in the input data statistics. (Take for
     *     example a binary file with poorly compressible code followed by
     *     a highly compressible string table.) Smaller buffer sizes give
     *     fast adaptation but have of course the overhead of transmitting
     *     trees more frequently.
     *   - I can't count above 4
     */

    uInt last_lit;      /* running index in l_buf */

    ushf *d_buf;
    /* Buffer for distances. To simplify the code, d_buf and l_buf have
     * the same number of elements. To use different lengths, an extra flag
     * array would be necessary.
     */

    ulg opt_len;        /* bit length of current block with optimal trees */
    ulg static_len;     /* bit length of current block with static trees */
    ulg compressed_len; /* total bit length of compressed file */
    uInt matches;       /* number of string matches in current block */
    int last_eob_len;   /* bit length of EOB code for last block */


    ush bi_buf;
    /* Output buffer. bits are inserted starting at the bottom (least
     * significant bits).
     */
    int bi_valid;
    /* Number of valid bits in bi_buf.  All bits above the last valid bit
     * are always zero.
     */

} FAR deflate_state;

/* Output a byte on the stream.
 * IN assertion: there is enough room in pending_buf.
 */
#define put_byte(s, c) {s->pending_buf[s->pending++] = (c);}



#define MAX_DIST(s)  ((s)->w_size-MIN_LOOKAHEAD)
/* In order to simplify the code, particularly on 16 bit machines, match
 * distances are limited to MAX_DIST instead of WSIZE.
 */

        /* in trees.c */


// An incomplete code set (corrupt input) makes huft_build go past the values it set in v[], up to n: the original
// reads what its stack frame held there and uses it as a value (an index into the extra-bits list, which can
// fault); here those values are 0, and each such read is counted, so that a check can leave the case out.
int zl_stale_reads;

// Two inputs make the original read or write outside its window, where it is undefined (and, for the first,
// certain to crash): a corrupt fixed block's length code 286 or 287, whose table entry zlib 1.0.2 builds as a
// length of 0 with no extra bits (cplext's 192 for "invalid" plus 16 + 64 wraps to 16 in the byte; zlib 1.0.4 changed
// it to 112), so inflate_fast's copy counts down from 0 past the end of everything; and a distance past the window
// (possible only with a window narrower than 15 bits), from which inflate_codes reads before the window and
// inflate_fast also writes past its end. Here each stops with Z_DATA_ERROR and is counted, so that a check can
// leave the case out.
int zl_wild;

// Every function, as the game's build has it.
int zl_deflateInit_(z_stream *strm, int level, const char *version, int stream_size);
int zl_deflateInit2_(z_stream *strm, int level, int method, int windowBits, int memLevel, int strategy,
                     const char *version, int stream_size);
int zl_deflateReset(z_stream *strm);
void zl_putShortMSB(deflate_state *s, uInt b);
void zl_flush_pending(z_stream *strm);
int zl_deflate(z_stream *strm, int flush);
int zl_deflateEnd(z_stream *strm);
int zl_read_buf(z_stream *strm, charf *buf, unsigned size);
void zl_lm_init(deflate_state *s);
uInt zl_longest_match(deflate_state *s, IPos cur_match);
void zl_fill_window(deflate_state *s);
int zl_deflate_stored(deflate_state *s, int flush);
int zl_deflate_fast(deflate_state *s, int flush);
int zl_deflate_slow(deflate_state *s, int flush);
void zl_tr_static_init(void);
void zl_tr_init(deflate_state *s);
void zl_init_block(deflate_state *s);
void zl_pqdownheap(deflate_state *s, ct_data *tree, int k);
void zl_gen_bitlen(deflate_state *s, tree_desc *desc);
void zl_gen_codes(ct_data *tree, int max_code, ushf *bl_count);
void zl_build_tree(deflate_state *s, tree_desc *desc);
void zl_scan_tree(deflate_state *s, ct_data *tree, int max_code);
void zl_send_tree(deflate_state *s, ct_data *tree, int max_code);
int zl_build_bl_tree(deflate_state *s);
void zl_send_all_trees(deflate_state *s, int lcodes, int dcodes, int blcodes);
void zl_tr_stored_block(deflate_state *s, charf *buf, ulg stored_len, int eof);
void zl_tr_align(deflate_state *s);
ulg zl_tr_flush_block(deflate_state *s, charf *buf, ulg stored_len, int eof);
int zl_tr_tally(deflate_state *s, unsigned dist, unsigned lc);
void zl_compress_block(deflate_state *s, ct_data *ltree, ct_data *dtree);
void zl_set_data_type(deflate_state *s);
unsigned zl_bi_reverse(unsigned code, int len);
void zl_bi_flush(deflate_state *s);
void zl_bi_windup(deflate_state *s);
void zl_copy_block(deflate_state *s, charf *buf, unsigned len, int header);
uLong zl_adler32(uLong adler, const Bytef *buf, uInt len);
int zl_inflateReset(z_stream *z);
int zl_inflateEnd(z_stream *z);
int zl_inflateInit2_(z_stream *z, int w, const char *version, int stream_size);
int zl_inflateInit_(z_stream *z, const char *version, int stream_size);
int zl_inflate(z_stream *z, int f);
void zl_inflate_blocks_reset(inflate_blocks_statef *s, z_stream *z, uLongf *c);
inflate_blocks_statef *zl_inflate_blocks_new(z_stream *z, check_func c, uInt w);
int zl_inflate_blocks(inflate_blocks_statef *s, z_stream *z, int r);
int zl_inflate_blocks_free(inflate_blocks_statef *s, z_stream *z, uLongf *c);
int zl_huft_build(uIntf *b, uInt n, uInt s, uIntf *d, uIntf *e, inflate_huft **t, uIntf *m, z_stream *zs);
int zl_inflate_trees_bits(uIntf *c, uIntf *bb, inflate_huft * FAR *tb, z_stream *z);
int zl_inflate_trees_dynamic(uInt nl, uInt nd, uIntf *c, uIntf *bl, uIntf *bd, inflate_huft * FAR *tl, inflate_huft * FAR *td, z_stream *z);
voidpf zl_falloc(voidpf q, uInt n, uInt s);
int zl_inflate_trees_fixed(uIntf *bl, uIntf *bd, inflate_huft * FAR *tl, inflate_huft * FAR *td);
int zl_inflate_trees_free(inflate_huft *t, z_stream *z);
inflate_codes_statef *zl_inflate_codes_new(uInt bl, uInt bd, inflate_huft *tl, inflate_huft *td, z_stream *z);
int zl_inflate_codes(inflate_blocks_statef *s, z_stream *z, int r);
void zl_inflate_codes_free(inflate_codes_statef *c, z_stream *z);
int zl_inflate_flush(inflate_blocks_statef *s, z_stream *z, int r);
int zl_inflate_fast(uInt bl, uInt bd, inflate_huft *tl, inflate_huft *td, inflate_blocks_statef *s, z_stream *z);

// ==== deflate.c ====
#define NIL 0
/* Tail of hash chains */

#  define TOO_FAR 4096
/* Matches of length 3 are discarded if their distance exceeds TOO_FAR */

#define MIN_LOOKAHEAD (MAX_MATCH+MIN_MATCH+1)
/* Minimum amount of lookahead, except at the end of the input file.
 * See deflate.c for comments about the MIN_MATCH+1.
 */

typedef int (*compress_func) OF((deflate_state *s, int flush));
/* Compressing function */

/* Values for max_lazy_match, good_match and max_chain_length, depending on
 * the desired pack level (0..9). The values given below have been tuned to
 * exclude worst case performance for pathological files. Better values may be
 * found for specific files.
 */
typedef struct config_s {
   ush good_length; /* reduce lazy search above this match length */
   ush max_lazy;    /* do not perform lazy search above this match length */
   ush nice_length; /* quit search above this match length */
   ush max_chain;
   compress_func func;
} config;

#define configuration_table ((const config *)game_at(ZG_CONFIG_TABLE))

/* Note: the zl_deflate() code requires max_lazy >= MIN_MATCH and max_chain >= 4
 * For zl_deflate_fast() (levels <= 3) good is ignored and lazy has a different
 * meaning.
 */

#define EQUAL 0
/* result of memcmp for equal strings */


/* ===========================================================================
 * Update a hash value with the given input byte
 * IN  assertion: all calls to to UPDATE_HASH are made with consecutive
 *    input characters, so that a running hash key can be computed from the
 *    previous key instead of complete recalculation each time.
 */
#define UPDATE_HASH(s,h,c) (h = (((h)<<s->hash_shift) ^ (c)) & s->hash_mask)


/* ===========================================================================
 * Insert string str in the dictionary and set match_head to the previous head
 * of the hash chain (the most recent string with same hash key). Return
 * the previous length of the hash chain.
 * IN  assertion: all calls to to INSERT_STRING are made with consecutive
 *    input characters and the first MIN_MATCH bytes of str are valid
 *    (except for the last MIN_MATCH-1 bytes of the input file).
 */
#define INSERT_STRING(s, str, match_head) \
   (UPDATE_HASH(s, s->ins_h, s->window[(str) + (MIN_MATCH-1)]), \
    s->prev[(str) & s->w_mask] = match_head = s->head[s->ins_h], \
    s->head[s->ins_h] = (Pos)(str))

/* ===========================================================================
 * Initialize the hash table (avoiding 64K overflow for 16 bit systems).
 * prev[] will be initialized on the fly.
 */
#define CLEAR_HASH(s) \
    s->head[s->hash_size-1] = NIL; \
    zmemzero((charf *)s->head, (unsigned)(s->hash_size-1)*sizeof(*s->head));

/* ========================================================================= */
int zl_deflateInit_(z_stream *strm, int level, const char *version, int stream_size)
{
    return zl_deflateInit2_(strm, level, Z_DEFLATED, MAX_WBITS, DEF_MEM_LEVEL,
			 Z_DEFAULT_STRATEGY, version, stream_size);
    /* To do: ignore strm->next_in if we use it as window */
}

/* ========================================================================= */
int zl_deflateInit2_(z_stream *strm, int level, int method, int windowBits, int memLevel, int strategy,
                     const char *version, int stream_size)
{
    deflate_state *s;
    int noheader = 0;

    ushf *overlay;
    /* We overlay pending_buf and d_buf+l_buf. This works since the average
     * output size for (length,distance) codes is <= 24 bits.
     */

    if (version == Z_NULL || version[0] != ZLIB_VERSION[0] ||
        stream_size != sizeof(z_stream)) {
	return Z_VERSION_ERROR;
    }
    if (strm == Z_NULL) return Z_STREAM_ERROR;

    strm->msg = Z_NULL;
    if (strm->zalloc == Z_NULL) {
	strm->zalloc = zcalloc;
	strm->opaque = (voidpf)0;
    }
    if (strm->zfree == Z_NULL) strm->zfree = zcfree;

    if (level == Z_DEFAULT_COMPRESSION) level = 6;

    if (windowBits < 0) { /* undocumented feature: suppress zlib header */
        noheader = 1;
        windowBits = -windowBits;
    }
    if (memLevel < 1 || memLevel > MAX_MEM_LEVEL || method != Z_DEFLATED ||
        windowBits < 8 || windowBits > 15 || level < 0 || level > 9 ||
	strategy < 0 || strategy > Z_HUFFMAN_ONLY) {
        return Z_STREAM_ERROR;
    }
    s = (deflate_state *) ZALLOC(strm, 1, sizeof(deflate_state));
    if (s == Z_NULL) return Z_MEM_ERROR;
    strm->state = (struct internal_state FAR *)s;
    s->strm = strm;

    s->noheader = noheader;
    s->w_bits = windowBits;
    s->w_size = 1 << s->w_bits;
    s->w_mask = s->w_size - 1;

    s->hash_bits = memLevel + 7;
    s->hash_size = 1 << s->hash_bits;
    s->hash_mask = s->hash_size - 1;
    s->hash_shift =  ((s->hash_bits+MIN_MATCH-1)/MIN_MATCH);

    s->window = (Bytef *) ZALLOC(strm, s->w_size, 2*sizeof(Byte));
    s->prev   = (Posf *)  ZALLOC(strm, s->w_size, sizeof(Pos));
    s->head   = (Posf *)  ZALLOC(strm, s->hash_size, sizeof(Pos));

    s->lit_bufsize = 1 << (memLevel + 6); /* 16K elements by default */

    overlay = (ushf *) ZALLOC(strm, s->lit_bufsize, sizeof(ush)+2);
    s->pending_buf = (uchf *) overlay;

    if (s->window == Z_NULL || s->prev == Z_NULL || s->head == Z_NULL ||
        s->pending_buf == Z_NULL) {
        strm->msg = ERR_MSG(Z_MEM_ERROR);
        zl_deflateEnd (strm);
        return Z_MEM_ERROR;
    }
    s->d_buf = overlay + s->lit_bufsize/sizeof(ush);
    s->l_buf = s->pending_buf + (1+sizeof(ush))*s->lit_bufsize;

    s->level = level;
    s->strategy = strategy;
    s->method = (Byte)method;

    return zl_deflateReset(strm);
}


/* ========================================================================= */
int zl_deflateReset(z_stream *strm)
{
    deflate_state *s;
    
    if (strm == Z_NULL || strm->state == Z_NULL ||
        strm->zalloc == Z_NULL || strm->zfree == Z_NULL) return Z_STREAM_ERROR;

    strm->total_in = strm->total_out = 0;
    strm->msg = Z_NULL; /* use zfree if we ever allocate msg dynamically */
    strm->data_type = Z_UNKNOWN;

    s = (deflate_state *)strm->state;
    s->pending = 0;
    s->pending_out = s->pending_buf;

    if (s->noheader < 0) {
        s->noheader = 0; /* was set to -1 by zl_deflate(..., Z_FINISH); */
    }
    s->status = s->noheader ? BUSY_STATE : INIT_STATE;
    strm->adler = 1;
    s->last_flush = Z_NO_FLUSH;

    zl_tr_init(s);
    zl_lm_init(s);

    return Z_OK;
}


/* =========================================================================
 * Put a short in the pending buffer. The 16-bit value is put in MSB order.
 * IN assertion: the stream state is correct and there is enough room in
 * pending_buf.
 */
void zl_putShortMSB(deflate_state *s, uInt b)
{
    put_byte(s, (Byte)(b >> 8));
    put_byte(s, (Byte)(b & 0xff));
}   

/* =========================================================================
 * Flush as much pending output as possible. All zl_deflate() output goes
 * through this function so some applications may wish to modify it
 * to avoid allocating a large strm->next_out buffer and copying into it.
 * (See also zl_read_buf()).
 */
void zl_flush_pending(z_stream *strm)
{
    unsigned len = strm->state->pending;

    if (len > strm->avail_out) len = strm->avail_out;
    if (len == 0) return;

    zmemcpy(strm->next_out, strm->state->pending_out, len);
    strm->next_out  += len;
    strm->state->pending_out  += len;
    strm->total_out += len;
    strm->avail_out  -= len;
    strm->state->pending -= len;
    if (strm->state->pending == 0) {
        strm->state->pending_out = strm->state->pending_buf;
    }
}

/* ========================================================================= */
int zl_deflate(z_stream *strm, int flush)
{
    int old_flush; /* value of flush param for previous deflate call */
    deflate_state *s;

    if (strm == Z_NULL || strm->state == Z_NULL) return Z_STREAM_ERROR;
    
    s = strm->state;

    if (strm->next_out == Z_NULL ||
        (strm->next_in == Z_NULL && strm->avail_in != 0) ||
	(s->status == FINISH_STATE && flush != Z_FINISH)) {
        ERR_RETURN(strm, Z_STREAM_ERROR);
    }
    if (strm->avail_out == 0) ERR_RETURN(strm, Z_BUF_ERROR);

    s->strm = strm; /* just in case */
    old_flush = s->last_flush;
    s->last_flush = flush;

    /* Write the zlib header */
    if (s->status == INIT_STATE) {

        uInt header = (Z_DEFLATED + ((s->w_bits-8)<<4)) << 8;
        uInt level_flags = (s->level-1) >> 1;

        if (level_flags > 3) level_flags = 3;
        header |= (level_flags << 6);
	if (s->strstart != 0) header |= PRESET_DICT;
        header += 31 - (header % 31);

        s->status = BUSY_STATE;
        zl_putShortMSB(s, header);

	/* Save the adler32 of the preset dictionary: */
	if (s->strstart != 0) {
	    zl_putShortMSB(s, (uInt)(strm->adler >> 16));
	    zl_putShortMSB(s, (uInt)(strm->adler & 0xffff));
	    strm->adler = 1L;
	}
    }

    /* Flush as much pending output as possible */
    if (s->pending != 0) {
        zl_flush_pending(strm);
        if (strm->avail_out == 0) return Z_OK;

    /* Make sure there is something to do and avoid duplicate consecutive
     * flushes. For repeated and useless calls with Z_FINISH, we keep
     * returning Z_STREAM_END instead of Z_BUFF_ERROR.
     */
    } else if (strm->avail_in == 0 && flush <= old_flush &&
	       flush != Z_FINISH) {
        ERR_RETURN(strm, Z_BUF_ERROR);
    }

    /* User must not provide more input after the first FINISH: */
    if (s->status == FINISH_STATE && strm->avail_in != 0) {
        ERR_RETURN(strm, Z_BUF_ERROR);
    }

    /* Start a new block or continue the current one.
     */
    if (strm->avail_in != 0 || s->lookahead != 0 ||
        (flush != Z_NO_FLUSH && s->status != FINISH_STATE)) {
        int quit;

        if (flush == Z_FINISH) {
            s->status = FINISH_STATE;
        }
	quit = (*(configuration_table[s->level].func))(s, flush);

        if (quit || strm->avail_out == 0) return Z_OK;
        /* If flush != Z_NO_FLUSH && avail_out == 0, the next call
         * of deflate should use the same flush parameter to make sure
         * that the flush is complete. So we don't have to output an
         * empty block here, this will be done at next call. This also
         * ensures that for a very small output buffer, we emit at most
         * one empty block.
         */
        if (flush != Z_NO_FLUSH && flush != Z_FINISH) {
            if (flush == Z_PARTIAL_FLUSH) {
                zl_tr_align(s);
            } else { /* FULL_FLUSH or SYNC_FLUSH */
                zl_tr_stored_block(s, (char*)0, 0L, 0);
                /* For a full flush, this empty block will be recognized
                 * as a special marker by inflate_sync().
                 */
                if (flush == Z_FULL_FLUSH) {
                    CLEAR_HASH(s);             /* forget history */
                }
            }
            zl_flush_pending(strm);
            if (strm->avail_out == 0) return Z_OK;
        }
    }

    if (flush != Z_FINISH) return Z_OK;
    if (s->noheader) return Z_STREAM_END;

    /* Write the zlib trailer (adler32) */
    zl_putShortMSB(s, (uInt)(strm->adler >> 16));
    zl_putShortMSB(s, (uInt)(strm->adler & 0xffff));
    zl_flush_pending(strm);
    /* If avail_out is zero, the application will call deflate again
     * to flush the rest.
     */
    s->noheader = -1; /* write the trailer only once! */
    return s->pending != 0 ? Z_OK : Z_STREAM_END;
}

/* ========================================================================= */
int zl_deflateEnd(z_stream *strm)
{
    int status;

    if (strm == Z_NULL || strm->state == Z_NULL) return Z_STREAM_ERROR;

    /* Deallocate in reverse order of allocations: */
    TRY_FREE(strm, strm->state->pending_buf);
    TRY_FREE(strm, strm->state->head);
    TRY_FREE(strm, strm->state->prev);
    TRY_FREE(strm, strm->state->window);

    status = strm->state->status;
    ZFREE(strm, strm->state);
    strm->state = Z_NULL;

    return status == BUSY_STATE ? Z_DATA_ERROR : Z_OK;
}


/* ===========================================================================
 * Read a new buffer from the current input stream, update the adler32
 * and total number of bytes read.  All zl_deflate() input goes through
 * this function so some applications may wish to modify it to avoid
 * allocating a large strm->next_in buffer and copying from it.
 * (See also zl_flush_pending()).
 */
int zl_read_buf(z_stream *strm, charf *buf, unsigned size)
{
    unsigned len = strm->avail_in;

    if (len > size) len = size;
    if (len == 0) return 0;

    strm->avail_in  -= len;

    if (!strm->state->noheader) {
        strm->adler = zl_adler32(strm->adler, strm->next_in, len);
    }
    zmemcpy(buf, strm->next_in, len);
    strm->next_in  += len;
    strm->total_in += len;

    return (int)len;
}

/* ===========================================================================
 * Initialize the "longest match" routines for a new zlib stream
 */
void zl_lm_init(deflate_state *s)
{
    s->window_size = (ulg)2L*s->w_size;

    CLEAR_HASH(s);

    /* Set the default configuration parameters:
     */
    s->max_lazy_match   = configuration_table[s->level].max_lazy;
    s->good_match       = configuration_table[s->level].good_length;
    s->nice_match       = configuration_table[s->level].nice_length;
    s->max_chain_length = configuration_table[s->level].max_chain;

    s->strstart = 0;
    s->block_start = 0L;
    s->lookahead = 0;
    s->match_length = s->prev_length = MIN_MATCH-1;
    s->match_available = 0;
    s->ins_h = 0;
}

/* ===========================================================================
 * Set match_start to the longest match starting at the given string and
 * return its length. Matches shorter or equal to prev_length are discarded,
 * in which case the result is equal to prev_length and match_start is
 * garbage.
 * IN assertions: cur_match is the head of the hash chain for the current
 *   string (strstart) and its distance is <= MAX_DIST, and prev_length >= 1
 * OUT assertion: the match length is not greater than s->lookahead.
 */
/* For 80x86 and 680x0, an optimized version will be provided in match.asm or
 * match.S. The code will be functionally equivalent.
 */
uInt zl_longest_match(deflate_state *s, IPos cur_match)
{
    unsigned chain_length = s->max_chain_length;/* max hash chain length */
    register Bytef *scan = s->window + s->strstart; /* current string */
    register Bytef *match;                       /* matched string */
    register int len;                           /* length of current match */
    int best_len = s->prev_length;              /* best match length so far */
    int nice_match = s->nice_match;             /* stop if match long enough */
    IPos limit = s->strstart > (IPos)MAX_DIST(s) ?
        s->strstart - (IPos)MAX_DIST(s) : NIL;
    /* Stop when cur_match becomes <= limit. To simplify the code,
     * we prevent matches with the string of window index 0.
     */
    Posf *prev = s->prev;
    uInt wmask = s->w_mask;

    register Bytef *strend = s->window + s->strstart + MAX_MATCH;
    register Byte scan_end1  = scan[best_len-1];
    register Byte scan_end   = scan[best_len];

    /* The code is optimized for HASH_BITS >= 8 and MAX_MATCH-2 multiple of 16.
     * It is easy to get rid of this optimization if necessary.
     */

    /* Do not waste too much time if we already have a good match: */
    if (s->prev_length >= s->good_match) {
        chain_length >>= 2;
    }
    /* Do not look for matches beyond the end of the input. This is necessary
     * to make deflate deterministic.
     */
    if ((uInt)nice_match > s->lookahead) nice_match = s->lookahead;


    do {
        match = s->window + cur_match;

        /* Skip to next match if the match length cannot increase
         * or if the match length is less than 2:
         */

        if (match[best_len]   != scan_end  ||
            match[best_len-1] != scan_end1 ||
            *match            != *scan     ||
            *++match          != scan[1])      continue;

        /* The check at best_len-1 can be removed because it will be made
         * again later. (This heuristic is not always a win.)
         * It is not necessary to compare scan[2] and match[2] since they
         * are always equal when the other bytes match, given that
         * the hash keys are equal and that HASH_BITS >= 8.
         */
        scan += 2, match++;

        /* We check for insufficient lookahead only every 8th comparison;
         * the 256th check will be made at strstart+258.
         */
        do {
        } while (*++scan == *++match && *++scan == *++match &&
                 *++scan == *++match && *++scan == *++match &&
                 *++scan == *++match && *++scan == *++match &&
                 *++scan == *++match && *++scan == *++match &&
                 scan < strend);


        len = MAX_MATCH - (int)(strend - scan);
        scan = strend - MAX_MATCH;


        if (len > best_len) {
            s->match_start = cur_match;
            best_len = len;
            if (len >= nice_match) break;
            scan_end1  = scan[best_len-1];
            scan_end   = scan[best_len];
        }
    } while ((cur_match = prev[cur_match & wmask]) > limit
             && --chain_length != 0);

    if ((uInt)best_len <= s->lookahead) return best_len;
    return s->lookahead;
}

#  define check_match(s, start, match, length)

/* ===========================================================================
 * Fill the window when the lookahead becomes insufficient.
 * Updates strstart and lookahead.
 *
 * IN assertion: lookahead < MIN_LOOKAHEAD
 * OUT assertions: strstart <= window_size-MIN_LOOKAHEAD
 *    At least one byte has been read, or avail_in == 0; reads are
 *    performed for at least two bytes (required for the zip translate_eol
 *    option -- not supported here).
 */
void zl_fill_window(deflate_state *s)
{
    register unsigned n, m;
    register Posf *p;
    unsigned more;    /* Amount of free space at the end of the window. */
    uInt wsize = s->w_size;

    do {
        more = (unsigned)(s->window_size -(ulg)s->lookahead -(ulg)s->strstart);

        /* Deal with !@#$% 64K limit: */
        if (more == 0 && s->strstart == 0 && s->lookahead == 0) {
            more = wsize;

        } else if (more == (unsigned)(-1)) {
            /* Very unlikely, but possible on 16 bit machine if strstart == 0
             * and lookahead == 1 (input done one byte at time)
             */
            more--;

        /* If the window is almost full and there is insufficient lookahead,
         * move the upper half to the lower one to make room in the upper half.
         */
        } else if (s->strstart >= wsize+MAX_DIST(s)) {

            zmemcpy((charf *)s->window, (charf *)s->window+wsize,
                   (unsigned)wsize);
            s->match_start -= wsize;
            s->strstart    -= wsize; /* we now have strstart >= MAX_DIST */

            s->block_start -= (long) wsize;

            /* Slide the hash table (could be avoided with 32 bit values
               at the expense of memory usage):
             */
            n = s->hash_size;
            p = &s->head[n];
            do {
                m = *--p;
                *p = (Pos)(m >= wsize ? m-wsize : NIL);
            } while (--n);

            n = wsize;
            p = &s->prev[n];
            do {
                m = *--p;
                *p = (Pos)(m >= wsize ? m-wsize : NIL);
                /* If n is not on any hash chain, prev[n] is garbage but
                 * its value will never be used.
                 */
            } while (--n);

            more += wsize;
        }
        if (s->strm->avail_in == 0) return;

        /* If there was no sliding:
         *    strstart <= WSIZE+MAX_DIST-1 && lookahead <= MIN_LOOKAHEAD - 1 &&
         *    more == window_size - lookahead - strstart
         * => more >= window_size - (MIN_LOOKAHEAD-1 + WSIZE + MAX_DIST-1)
         * => more >= window_size - 2*WSIZE + 2
         * In the BIG_MEM or MMAP case (not yet supported),
         *   window_size == input_size + MIN_LOOKAHEAD  &&
         *   strstart + s->lookahead <= input_size => more >= MIN_LOOKAHEAD.
         * Otherwise, window_size == 2*WSIZE so more >= 2.
         * If there was sliding, more >= WSIZE. So in all cases, more >= 2.
         */

        n = zl_read_buf(s->strm, (charf *)s->window + s->strstart + s->lookahead,
                     more);
        s->lookahead += n;

        /* Initialize the hash value now that we have some input: */
        if (s->lookahead >= MIN_MATCH) {
            s->ins_h = s->window[s->strstart];
            UPDATE_HASH(s, s->ins_h, s->window[s->strstart+1]);
        }
        /* If the whole input has less than MIN_MATCH bytes, ins_h is garbage,
         * but this is not important since only literal bytes will be emitted.
         */

    } while (s->lookahead < MIN_LOOKAHEAD && s->strm->avail_in != 0);
}

/* ===========================================================================
 * Flush the current block, with given end-of-file flag.
 * IN assertion: strstart is set to the end of the current match.
 */
#define FLUSH_BLOCK_ONLY(s, eof) { \
   zl_tr_flush_block(s, (s->block_start >= 0L ? \
                   (charf *)&s->window[(unsigned)s->block_start] : \
                   (charf *)Z_NULL), \
		(ulg)((long)s->strstart - s->block_start), \
		(eof)); \
   s->block_start = s->strstart; \
   zl_flush_pending(s->strm); \
\
}

/* Same but force premature exit if necessary. */
#define FLUSH_BLOCK(s, eof) { \
   FLUSH_BLOCK_ONLY(s, eof); \
   if (s->strm->avail_out == 0) return 1; \
}

/* ===========================================================================
 * Copy without compression as much as possible from the input stream, return
 * true if processing was terminated prematurely (no more input or output
 * space).  This function does not insert new strings in the dictionary
 * since uncompressible data is probably not useful. This function is used
 * only for the level=0 compression option.
 * NOTE: this function should be optimized to avoid extra copying.
 */
int zl_deflate_stored(deflate_state *s, int flush)
{
    for (;;) {
        /* Fill the window as much as possible: */
        if (s->lookahead <= 1) {


            zl_fill_window(s);
            if (s->lookahead == 0 && flush == Z_NO_FLUSH) return 1;

            if (s->lookahead == 0) break; /* flush the current block */
        }

	s->strstart += s->lookahead;
	s->lookahead = 0;

        /* Stored blocks are limited to 0xffff bytes: */
        if (s->strstart == 0 || s->strstart > 0xfffe) {
	    /* strstart == 0 is possible when wraparound on 16-bit machine */
	    s->lookahead = s->strstart - 0xffff;
	    s->strstart = 0xffff;
	}

	/* Emit a stored block if it is large enough: */
        if (s->strstart - (uInt)s->block_start >= MAX_DIST(s)) {
            FLUSH_BLOCK(s, 0);
	}
    }
    FLUSH_BLOCK(s, flush == Z_FINISH);
    return 0; /* normal exit */
}

/* ===========================================================================
 * Compress as much as possible from the input stream, return true if
 * processing was terminated prematurely (no more input or output space).
 * This function does not perform lazy evaluation of matches and inserts
 * new strings in the dictionary only for unmatched strings or for short
 * matches. It is used only for the fast compression options.
 */
int zl_deflate_fast(deflate_state *s, int flush)
{
    IPos hash_head = NIL; /* head of the hash chain */
    int bflush;           /* set if current block must be flushed */

    for (;;) {
        /* Make sure that we always have enough lookahead, except
         * at the end of the input file. We need MAX_MATCH bytes
         * for the next match, plus MIN_MATCH bytes to insert the
         * string following the next match.
         */
        if (s->lookahead < MIN_LOOKAHEAD) {
            zl_fill_window(s);
            if (s->lookahead < MIN_LOOKAHEAD && flush == Z_NO_FLUSH) return 1;

            if (s->lookahead == 0) break; /* flush the current block */
        }

        /* Insert the string window[strstart .. strstart+2] in the
         * dictionary, and set hash_head to the head of the hash chain:
         */
        if (s->lookahead >= MIN_MATCH) {
            INSERT_STRING(s, s->strstart, hash_head);
        }

        /* Find the longest match, discarding those <= prev_length.
         * At this point we have always match_length < MIN_MATCH
         */
        if (hash_head != NIL && s->strstart - hash_head <= MAX_DIST(s)) {
            /* To simplify the code, we prevent matches with the string
             * of window index 0 (in particular we have to avoid a match
             * of the string with itself at the start of the input file).
             */
            if (s->strategy != Z_HUFFMAN_ONLY) {
                s->match_length = zl_longest_match (s, hash_head);
            }
            /* zl_longest_match() sets match_start */
        }
        if (s->match_length >= MIN_MATCH) {
            check_match(s, s->strstart, s->match_start, s->match_length);

            bflush = zl_tr_tally(s, s->strstart - s->match_start,
                               s->match_length - MIN_MATCH);

            s->lookahead -= s->match_length;

            /* Insert new strings in the hash table only if the match length
             * is not too large. This saves time but degrades compression.
             */
            if (s->match_length <= s->max_insert_length &&
                s->lookahead >= MIN_MATCH) {
                s->match_length--; /* string at strstart already in hash table */
                do {
                    s->strstart++;
                    INSERT_STRING(s, s->strstart, hash_head);
                    /* strstart never exceeds WSIZE-MAX_MATCH, so there are
                     * always MIN_MATCH bytes ahead.
                     */
                } while (--s->match_length != 0);
                s->strstart++; 
            } else {
                s->strstart += s->match_length;
                s->match_length = 0;
                s->ins_h = s->window[s->strstart];
                UPDATE_HASH(s, s->ins_h, s->window[s->strstart+1]);
                /* If lookahead < MIN_MATCH, ins_h is garbage, but it does not
                 * matter since it will be recomputed at next deflate call.
                 */
            }
        } else {
            /* No match, output a literal byte */
            bflush = zl_tr_tally (s, 0, s->window[s->strstart]);
            s->lookahead--;
            s->strstart++; 
        }
        if (bflush) FLUSH_BLOCK(s, 0);
    }
    FLUSH_BLOCK(s, flush == Z_FINISH);
    return 0; /* normal exit */
}

/* ===========================================================================
 * Same as above, but achieves better compression. We use a lazy
 * evaluation for matches: a match is finally adopted only if there is
 * no better match at the next window position.
 */
int zl_deflate_slow(deflate_state *s, int flush)
{
    IPos hash_head = NIL;    /* head of hash chain */
    int bflush;              /* set if current block must be flushed */

    /* Process the input block. */
    for (;;) {
        /* Make sure that we always have enough lookahead, except
         * at the end of the input file. We need MAX_MATCH bytes
         * for the next match, plus MIN_MATCH bytes to insert the
         * string following the next match.
         */
        if (s->lookahead < MIN_LOOKAHEAD) {
            zl_fill_window(s);
            if (s->lookahead < MIN_LOOKAHEAD && flush == Z_NO_FLUSH) return 1;

            if (s->lookahead == 0) break; /* flush the current block */
        }

        /* Insert the string window[strstart .. strstart+2] in the
         * dictionary, and set hash_head to the head of the hash chain:
         */
        if (s->lookahead >= MIN_MATCH) {
            INSERT_STRING(s, s->strstart, hash_head);
        }

        /* Find the longest match, discarding those <= prev_length.
         */
        s->prev_length = s->match_length, s->prev_match = s->match_start;
        s->match_length = MIN_MATCH-1;

        if (hash_head != NIL && s->prev_length < s->max_lazy_match &&
            s->strstart - hash_head <= MAX_DIST(s)) {
            /* To simplify the code, we prevent matches with the string
             * of window index 0 (in particular we have to avoid a match
             * of the string with itself at the start of the input file).
             */
            if (s->strategy != Z_HUFFMAN_ONLY) {
                s->match_length = zl_longest_match (s, hash_head);
            }
            /* zl_longest_match() sets match_start */

            if (s->match_length <= 5 && (s->strategy == Z_FILTERED ||
                 (s->match_length == MIN_MATCH &&
                  s->strstart - s->match_start > TOO_FAR))) {

                /* If prev_match is also MIN_MATCH, match_start is garbage
                 * but we will ignore the current match anyway.
                 */
                s->match_length = MIN_MATCH-1;
            }
        }
        /* If there was a match at the previous step and the current
         * match is not better, output the previous match:
         */
        if (s->prev_length >= MIN_MATCH && s->match_length <= s->prev_length) {
            uInt max_insert = s->strstart + s->lookahead - MIN_MATCH;
            /* Do not insert strings in hash table beyond this. */

            check_match(s, s->strstart-1, s->prev_match, s->prev_length);

            bflush = zl_tr_tally(s, s->strstart -1 - s->prev_match,
                               s->prev_length - MIN_MATCH);

            /* Insert in hash table all strings up to the end of the match.
             * strstart-1 and strstart are already inserted. If there is not
             * enough lookahead, the last two strings are not inserted in
             * the hash table.
             */
            s->lookahead -= s->prev_length-1;
            s->prev_length -= 2;
            do {
                if (++s->strstart <= max_insert) {
                    INSERT_STRING(s, s->strstart, hash_head);
                }
            } while (--s->prev_length != 0);
            s->match_available = 0;
            s->match_length = MIN_MATCH-1;
            s->strstart++;

            if (bflush) FLUSH_BLOCK(s, 0);

        } else if (s->match_available) {
            /* If there was no match at the previous position, output a
             * single literal. If there was a match but the current match
             * is longer, truncate the previous match to a single literal.
             */
            if (zl_tr_tally (s, 0, s->window[s->strstart-1])) {
                FLUSH_BLOCK_ONLY(s, 0);
            }
            s->strstart++;
            s->lookahead--;
            if (s->strm->avail_out == 0) return 1;
        } else {
            /* There is no previous match to compare with, wait for
             * the next step to decide.
             */
            s->match_available = 1;
            s->strstart++;
            s->lookahead--;
        }
    }
    if (s->match_available) {
        zl_tr_tally (s, 0, s->window[s->strstart-1]);
        s->match_available = 0;
    }
    FLUSH_BLOCK(s, flush == Z_FINISH);
    return 0;
}




// ==== trees.c ====
#define MAX_BL_BITS 7
/* Bit length codes must not exceed MAX_BL_BITS bits */

#define END_BLOCK 256
/* end of block literal code */

#define REP_3_6      16
/* repeat previous bit length 3-6 times (2 bits of repeat count) */

#define REPZ_3_10    17
/* repeat a zero length 3-10 times  (3 bits of repeat count) */

#define REPZ_11_138  18
/* repeat a zero length 11-138 times  (7 bits of repeat count) */

#define extra_lbits ((const int *)game_at(ZG_EXTRA_LBITS))
#define extra_dbits ((const int *)game_at(ZG_EXTRA_DBITS))
#define bl_order ((const uch *)game_at(ZG_BL_ORDER))
/* The lengths of the bit length codes are sent in order of decreasing
 * probability, to avoid transmitting the lengths for unused bit length codes.
 */

#define Buf_size (8 * 2*sizeof(char))
/* Number of bits used within bi_buf. (bi_buf might be implemented on
 * more than 16 bits on some systems.)
 */

/* ===========================================================================
 * Local data. These are initialized only once.
 */

#define static_ltree ((ct_data *)game_at(ZG_STATIC_LTREE))
#define static_dtree ((ct_data *)game_at(ZG_STATIC_DTREE))
#define dist_code ((uch *)game_at(ZG_DIST_CODE))
#define length_code ((uch *)game_at(ZG_LENGTH_CODE))
#define base_length ((int *)game_at(ZG_BASE_LENGTH))
#define base_dist ((int *)game_at(ZG_BASE_DIST))
struct static_tree_desc_s {
    ct_data *static_tree;        /* static tree or NULL */
    intf    *extra_bits;         /* extra bits for each code or NULL */
    int     extra_base;          /* base index for extra_bits */
    int     elems;               /* max number of elements in the tree */
    int     max_length;          /* max bit length for the codes */
};
#define static_init_done (*(int *)game_at(ZG_STATIC_INIT_DONE))
#define static_l_desc (*(static_tree_desc *)game_at(ZG_STATIC_L_DESC))
#define static_d_desc (*(static_tree_desc *)game_at(ZG_STATIC_D_DESC))
#define static_bl_desc (*(static_tree_desc *)game_at(ZG_STATIC_BL_DESC))

/* ===========================================================================
 * Local (static) routines in this file.
 */


#  define send_code(s, c, tree) send_bits(s, tree[c].Code, tree[c].Len)
   /* Send a code of the given tree. c and tree must not have side effects */


#define d_code(dist) \
   ((dist) < 256 ? dist_code[dist] : dist_code[256+((dist)>>7)])
/* Mapping from a distance to a distance code. dist is the distance - 1 and
 * must not have side effects. dist_code[256] and dist_code[257] are never
 * used.
 */

/* ===========================================================================
 * Output a short LSB first on the stream.
 * IN assertion: there is enough room in pendingBuf.
 */
#define put_short(s, w) { \
    put_byte(s, (uch)((w) & 0xff)); \
    put_byte(s, (uch)((ush)(w) >> 8)); \
}

/* ===========================================================================
 * Send a value on a given number of bits.
 * IN assertion: length <= 16 and value fits in length bits.
 */

#define send_bits(s, value, length) \
{ int len = length;\
  if (s->bi_valid > (int)Buf_size - len) {\
    int val = value;\
    s->bi_buf |= (val << s->bi_valid);\
    put_short(s, s->bi_buf);\
    s->bi_buf = (ush)val >> (Buf_size - s->bi_valid);\
    s->bi_valid += len - Buf_size;\
  } else {\
    s->bi_buf |= (value) << s->bi_valid;\
    s->bi_valid += len;\
  }\
}


#define MAX(a,b) (a >= b ? a : b)
/* the arguments must not have side effects */

/* ===========================================================================
 * Initialize the various 'constant' tables. In a multi-threaded environment,
 * this function may be called by two threads concurrently, but this is
 * harmless since both invocations do exactly the same thing.
 */
void zl_tr_static_init(void)
{
    int n;        /* iterates over tree elements */
    int bits;     /* bit counter */
    int length;   /* length value */
    int code;     /* code value */
    int dist;     /* distance index */
    ush bl_count[MAX_BITS+1];
    /* number of codes at each bit length for an optimal tree */

    if (static_init_done) return;

    /* Initialize the mapping length (0..255) -> length code (0..28) */
    length = 0;
    for (code = 0; code < LENGTH_CODES-1; code++) {
        base_length[code] = length;
        for (n = 0; n < (1<<extra_lbits[code]); n++) {
            length_code[length++] = (uch)code;
        }
    }
    /* Note that the length 255 (match length 258) can be represented
     * in two different ways: code 284 + 5 bits or code 285, so we
     * overwrite length_code[255] to use the best encoding:
     */
    length_code[length-1] = (uch)code;

    /* Initialize the mapping dist (0..32K) -> dist code (0..29) */
    dist = 0;
    for (code = 0 ; code < 16; code++) {
        base_dist[code] = dist;
        for (n = 0; n < (1<<extra_dbits[code]); n++) {
            dist_code[dist++] = (uch)code;
        }
    }
    dist >>= 7; /* from now on, all distances are divided by 128 */
    for ( ; code < D_CODES; code++) {
        base_dist[code] = dist << 7;
        for (n = 0; n < (1<<(extra_dbits[code]-7)); n++) {
            dist_code[256 + dist++] = (uch)code;
        }
    }

    /* Construct the codes of the static literal tree */
    for (bits = 0; bits <= MAX_BITS; bits++) bl_count[bits] = 0;
    n = 0;
    while (n <= 143) static_ltree[n++].Len = 8, bl_count[8]++;
    while (n <= 255) static_ltree[n++].Len = 9, bl_count[9]++;
    while (n <= 279) static_ltree[n++].Len = 7, bl_count[7]++;
    while (n <= 287) static_ltree[n++].Len = 8, bl_count[8]++;
    /* Codes 286 and 287 do not exist, but we must include them in the
     * tree construction to get a canonical Huffman tree (longest code
     * all ones)
     */
    zl_gen_codes((ct_data *)static_ltree, L_CODES+1, bl_count);

    /* The static distance tree is trivial: */
    for (n = 0; n < D_CODES; n++) {
        static_dtree[n].Len = 5;
        static_dtree[n].Code = zl_bi_reverse((unsigned)n, 5);
    }
    static_init_done = 1;
}

/* ===========================================================================
 * Initialize the tree data structures for a new zlib stream.
 */
void zl_tr_init(deflate_state *s)
{
    zl_tr_static_init();

    s->compressed_len = 0L;

    s->l_desc.dyn_tree = s->dyn_ltree;
    s->l_desc.stat_desc = &static_l_desc;

    s->d_desc.dyn_tree = s->dyn_dtree;
    s->d_desc.stat_desc = &static_d_desc;

    s->bl_desc.dyn_tree = s->bl_tree;
    s->bl_desc.stat_desc = &static_bl_desc;

    s->bi_buf = 0;
    s->bi_valid = 0;
    s->last_eob_len = 8; /* enough lookahead for inflate */

    /* Initialize the first block of the first file: */
    zl_init_block(s);
}

/* ===========================================================================
 * Initialize a new block.
 */
void zl_init_block(deflate_state *s)
{
    int n; /* iterates over tree elements */

    /* Initialize the trees. */
    for (n = 0; n < L_CODES;  n++) s->dyn_ltree[n].Freq = 0;
    for (n = 0; n < D_CODES;  n++) s->dyn_dtree[n].Freq = 0;
    for (n = 0; n < BL_CODES; n++) s->bl_tree[n].Freq = 0;

    s->dyn_ltree[END_BLOCK].Freq = 1;
    s->opt_len = s->static_len = 0L;
    s->last_lit = s->matches = 0;
}

#define SMALLEST 1
/* Index within the heap array of least frequent node in the Huffman tree */


/* ===========================================================================
 * Remove the smallest element from the heap and recreate the heap with
 * one less element. Updates heap and heap_len.
 */
#define pqremove(s, tree, top) \
{\
    top = s->heap[SMALLEST]; \
    s->heap[SMALLEST] = s->heap[s->heap_len--]; \
    zl_pqdownheap(s, tree, SMALLEST); \
}

/* ===========================================================================
 * Compares to subtrees, using the tree depth as tie breaker when
 * the subtrees have equal frequency. This minimizes the worst case length.
 */
#define smaller(tree, n, m, depth) \
   (tree[n].Freq < tree[m].Freq || \
   (tree[n].Freq == tree[m].Freq && depth[n] <= depth[m]))

/* ===========================================================================
 * Restore the heap property by moving down the tree starting at node k,
 * exchanging a node with the smallest of its two sons if necessary, stopping
 * when the heap property is re-established (each father smaller than its
 * two sons).
 */
void zl_pqdownheap(deflate_state *s, ct_data *tree, int k)
{
    int v = s->heap[k];
    int j = k << 1;  /* left son of k */
    while (j <= s->heap_len) {
        /* Set j to the smallest of the two sons: */
        if (j < s->heap_len &&
            smaller(tree, s->heap[j+1], s->heap[j], s->depth)) {
            j++;
        }
        /* Exit if v is smaller than both sons */
        if (smaller(tree, v, s->heap[j], s->depth)) break;

        /* Exchange v with the smallest son */
        s->heap[k] = s->heap[j];  k = j;

        /* And continue down the tree, setting j to the left son of k */
        j <<= 1;
    }
    s->heap[k] = v;
}

/* ===========================================================================
 * Compute the optimal bit lengths for a tree and update the total bit length
 * for the current block.
 * IN assertion: the fields freq and dad are set, heap[heap_max] and
 *    above are the tree nodes sorted by increasing frequency.
 * OUT assertions: the field len is set to the optimal bit length, the
 *     array bl_count contains the frequencies for each bit length.
 *     The length opt_len is updated; static_len is also updated if stree is
 *     not null.
 */
void zl_gen_bitlen(deflate_state *s, tree_desc *desc)
{
    ct_data *tree  = desc->dyn_tree;
    int max_code   = desc->max_code;
    ct_data *stree = desc->stat_desc->static_tree;
    intf *extra    = desc->stat_desc->extra_bits;
    int base       = desc->stat_desc->extra_base;
    int max_length = desc->stat_desc->max_length;
    int h;              /* heap index */
    int n, m;           /* iterate over the tree elements */
    int bits;           /* bit length */
    int xbits;          /* extra bits */
    ush f;              /* frequency */
    int overflow = 0;   /* number of elements with bit length too large */

    for (bits = 0; bits <= MAX_BITS; bits++) s->bl_count[bits] = 0;

    /* In a first pass, compute the optimal bit lengths (which may
     * overflow in the case of the bit length tree).
     */
    tree[s->heap[s->heap_max]].Len = 0; /* root of the heap */

    for (h = s->heap_max+1; h < HEAP_SIZE; h++) {
        n = s->heap[h];
        bits = tree[tree[n].Dad].Len + 1;
        if (bits > max_length) bits = max_length, overflow++;
        tree[n].Len = (ush)bits;
        /* We overwrite tree[n].Dad which is no longer needed */

        if (n > max_code) continue; /* not a leaf node */

        s->bl_count[bits]++;
        xbits = 0;
        if (n >= base) xbits = extra[n-base];
        f = tree[n].Freq;
        s->opt_len += (ulg)f * (bits + xbits);
        if (stree) s->static_len += (ulg)f * (stree[n].Len + xbits);
    }
    if (overflow == 0) return;

    /* This happens for example on obj2 and pic of the Calgary corpus */

    /* Find the first bit length which could increase: */
    do {
        bits = max_length-1;
        while (s->bl_count[bits] == 0) bits--;
        s->bl_count[bits]--;      /* move one leaf down the tree */
        s->bl_count[bits+1] += 2; /* move one overflow item as its brother */
        s->bl_count[max_length]--;
        /* The brother of the overflow item also moves one step up,
         * but this does not affect bl_count[max_length]
         */
        overflow -= 2;
    } while (overflow > 0);

    /* Now recompute all bit lengths, scanning in increasing frequency.
     * h is still equal to HEAP_SIZE. (It is simpler to reconstruct all
     * lengths instead of fixing only the wrong ones. This idea is taken
     * from 'ar' written by Haruhiko Okumura.)
     */
    for (bits = max_length; bits != 0; bits--) {
        n = s->bl_count[bits];
        while (n != 0) {
            m = s->heap[--h];
            if (m > max_code) continue;
            if (tree[m].Len != (unsigned) bits) {
                s->opt_len += ((long)bits - (long)tree[m].Len)
                              *(long)tree[m].Freq;
                tree[m].Len = (ush)bits;
            }
            n--;
        }
    }
}

/* ===========================================================================
 * Generate the codes for a given tree and bit counts (which need not be
 * optimal).
 * IN assertion: the array bl_count contains the bit length statistics for
 * the given tree and the field len is set for all tree elements.
 * OUT assertion: the field code is set for all tree elements of non
 *     zero code length.
 */
void zl_gen_codes(ct_data *tree, int max_code, ushf *bl_count)
{
    ush next_code[MAX_BITS+1]; /* next code value for each bit length */
    ush code = 0;              /* running code value */
    int bits;                  /* bit index */
    int n;                     /* code index */

    /* The distribution counts are first used to generate the code values
     * without bit reversal.
     */
    for (bits = 1; bits <= MAX_BITS; bits++) {
        next_code[bits] = code = (code + bl_count[bits-1]) << 1;
    }
    /* Check that the bit counts in bl_count are consistent. The last code
     * must be all ones.
     */

    for (n = 0;  n <= max_code; n++) {
        int len = tree[n].Len;
        if (len == 0) continue;
        /* Now reverse the bits */
        tree[n].Code = zl_bi_reverse(next_code[len]++, len);

    }
}

/* ===========================================================================
 * Construct one Huffman tree and assigns the code bit strings and lengths.
 * Update the total bit length for the current block.
 * IN assertion: the field freq is set for all tree elements.
 * OUT assertions: the fields len and code are set to the optimal bit length
 *     and corresponding code. The length opt_len is updated; static_len is
 *     also updated if stree is not null. The field max_code is set.
 */
void zl_build_tree(deflate_state *s, tree_desc *desc)
{
    ct_data *tree   = desc->dyn_tree;
    ct_data *stree  = desc->stat_desc->static_tree;
    int elems       = desc->stat_desc->elems;
    int n, m;          /* iterate over heap elements */
    int max_code = -1; /* largest code with non zero frequency */
    int node;          /* new node being created */

    /* Construct the initial heap, with least frequent element in
     * heap[SMALLEST]. The sons of heap[n] are heap[2*n] and heap[2*n+1].
     * heap[0] is not used.
     */
    s->heap_len = 0, s->heap_max = HEAP_SIZE;

    for (n = 0; n < elems; n++) {
        if (tree[n].Freq != 0) {
            s->heap[++(s->heap_len)] = max_code = n;
            s->depth[n] = 0;
        } else {
            tree[n].Len = 0;
        }
    }

    /* The pkzip format requires that at least one distance code exists,
     * and that at least one bit should be sent even if there is only one
     * possible code. So to avoid special checks later on we force at least
     * two codes of non zero frequency.
     */
    while (s->heap_len < 2) {
        node = s->heap[++(s->heap_len)] = (max_code < 2 ? ++max_code : 0);
        tree[node].Freq = 1;
        s->depth[node] = 0;
        s->opt_len--; if (stree) s->static_len -= stree[node].Len;
        /* node is 0 or 1 so it does not have extra bits */
    }
    desc->max_code = max_code;

    /* The elements heap[heap_len/2+1 .. heap_len] are leaves of the tree,
     * establish sub-heaps of increasing lengths:
     */
    for (n = s->heap_len/2; n >= 1; n--) zl_pqdownheap(s, tree, n);

    /* Construct the Huffman tree by repeatedly combining the least two
     * frequent nodes.
     */
    node = elems;              /* next internal node of the tree */
    do {
        pqremove(s, tree, n);  /* n = node of least frequency */
        m = s->heap[SMALLEST]; /* m = node of next least frequency */

        s->heap[--(s->heap_max)] = n; /* keep the nodes sorted by frequency */
        s->heap[--(s->heap_max)] = m;

        /* Create a new node father of n and m */
        tree[node].Freq = tree[n].Freq + tree[m].Freq;
        s->depth[node] = (uch) (MAX(s->depth[n], s->depth[m]) + 1);
        tree[n].Dad = tree[m].Dad = (ush)node;
        /* and insert the new node in the heap */
        s->heap[SMALLEST] = node++;
        zl_pqdownheap(s, tree, SMALLEST);

    } while (s->heap_len >= 2);

    s->heap[--(s->heap_max)] = s->heap[SMALLEST];

    /* At this point, the fields freq and dad are set. We can now
     * generate the bit lengths.
     */
    zl_gen_bitlen(s, (tree_desc *)desc);

    /* The field len is now set, we can generate the bit codes */
    zl_gen_codes ((ct_data *)tree, max_code, s->bl_count);
}

/* ===========================================================================
 * Scan a literal or distance tree to determine the frequencies of the codes
 * in the bit length tree.
 */
void zl_scan_tree(deflate_state *s, ct_data *tree, int max_code)
{
    int n;                     /* iterates over all tree elements */
    int prevlen = -1;          /* last emitted length */
    int curlen;                /* length of current code */
    int nextlen = tree[0].Len; /* length of next code */
    int count = 0;             /* repeat count of the current code */
    int max_count = 7;         /* max repeat count */
    int min_count = 4;         /* min repeat count */

    if (nextlen == 0) max_count = 138, min_count = 3;
    tree[max_code+1].Len = (ush)0xffff; /* guard */

    for (n = 0; n <= max_code; n++) {
        curlen = nextlen; nextlen = tree[n+1].Len;
        if (++count < max_count && curlen == nextlen) {
            continue;
        } else if (count < min_count) {
            s->bl_tree[curlen].Freq += count;
        } else if (curlen != 0) {
            if (curlen != prevlen) s->bl_tree[curlen].Freq++;
            s->bl_tree[REP_3_6].Freq++;
        } else if (count <= 10) {
            s->bl_tree[REPZ_3_10].Freq++;
        } else {
            s->bl_tree[REPZ_11_138].Freq++;
        }
        count = 0; prevlen = curlen;
        if (nextlen == 0) {
            max_count = 138, min_count = 3;
        } else if (curlen == nextlen) {
            max_count = 6, min_count = 3;
        } else {
            max_count = 7, min_count = 4;
        }
    }
}

/* ===========================================================================
 * Send a literal or distance tree in compressed form, using the codes in
 * bl_tree.
 */
void zl_send_tree(deflate_state *s, ct_data *tree, int max_code)
{
    int n;                     /* iterates over all tree elements */
    int prevlen = -1;          /* last emitted length */
    int curlen;                /* length of current code */
    int nextlen = tree[0].Len; /* length of next code */
    int count = 0;             /* repeat count of the current code */
    int max_count = 7;         /* max repeat count */
    int min_count = 4;         /* min repeat count */

    /* tree[max_code+1].Len = -1; */  /* guard already set */
    if (nextlen == 0) max_count = 138, min_count = 3;

    for (n = 0; n <= max_code; n++) {
        curlen = nextlen; nextlen = tree[n+1].Len;
        if (++count < max_count && curlen == nextlen) {
            continue;
        } else if (count < min_count) {
            do { send_code(s, curlen, s->bl_tree); } while (--count != 0);

        } else if (curlen != 0) {
            if (curlen != prevlen) {
                send_code(s, curlen, s->bl_tree); count--;
            }
            send_code(s, REP_3_6, s->bl_tree); send_bits(s, count-3, 2);

        } else if (count <= 10) {
            send_code(s, REPZ_3_10, s->bl_tree); send_bits(s, count-3, 3);

        } else {
            send_code(s, REPZ_11_138, s->bl_tree); send_bits(s, count-11, 7);
        }
        count = 0; prevlen = curlen;
        if (nextlen == 0) {
            max_count = 138, min_count = 3;
        } else if (curlen == nextlen) {
            max_count = 6, min_count = 3;
        } else {
            max_count = 7, min_count = 4;
        }
    }
}

/* ===========================================================================
 * Construct the Huffman tree for the bit lengths and return the index in
 * bl_order of the last bit length code to send.
 */
int zl_build_bl_tree(deflate_state *s)
{
    int max_blindex;  /* index of last bit length code of non zero freq */

    /* Determine the bit length frequencies for literal and distance trees */
    zl_scan_tree(s, (ct_data *)s->dyn_ltree, s->l_desc.max_code);
    zl_scan_tree(s, (ct_data *)s->dyn_dtree, s->d_desc.max_code);

    /* Build the bit length tree: */
    zl_build_tree(s, (tree_desc *)(&(s->bl_desc)));
    /* opt_len now includes the length of the tree representations, except
     * the lengths of the bit lengths codes and the 5+5+4 bits for the counts.
     */

    /* Determine the number of bit length codes to send. The pkzip format
     * requires that at least 4 bit length codes be sent. (appnote.txt says
     * 3 but the actual value used is 4.)
     */
    for (max_blindex = BL_CODES-1; max_blindex >= 3; max_blindex--) {
        if (s->bl_tree[bl_order[max_blindex]].Len != 0) break;
    }
    /* Update opt_len to include the bit length tree and counts */
    s->opt_len += 3*(max_blindex+1) + 5+5+4;

    return max_blindex;
}

/* ===========================================================================
 * Send the header for a block using dynamic Huffman trees: the counts, the
 * lengths of the bit length codes, the literal tree and the distance tree.
 * IN assertion: lcodes >= 257, dcodes >= 1, blcodes >= 4.
 */
void zl_send_all_trees(deflate_state *s, int lcodes, int dcodes, int blcodes)
{
    int rank;                    /* index in bl_order */

    send_bits(s, lcodes-257, 5); /* not +255 as stated in appnote.txt */
    send_bits(s, dcodes-1,   5);
    send_bits(s, blcodes-4,  4); /* not -3 as stated in appnote.txt */
    for (rank = 0; rank < blcodes; rank++) {
        send_bits(s, s->bl_tree[bl_order[rank]].Len, 3);
    }

    zl_send_tree(s, (ct_data *)s->dyn_ltree, lcodes-1); /* literal tree */

    zl_send_tree(s, (ct_data *)s->dyn_dtree, dcodes-1); /* distance tree */
}

/* ===========================================================================
 * Send a stored block
 */
void zl_tr_stored_block(deflate_state *s, charf *buf, ulg stored_len, int eof)
{
    send_bits(s, (STORED_BLOCK<<1)+eof, 3);  /* send block type */
    s->compressed_len = (s->compressed_len + 3 + 7) & (ulg)~7L;
    s->compressed_len += (stored_len + 4) << 3;

    zl_copy_block(s, buf, (unsigned)stored_len, 1); /* with header */
}

/* ===========================================================================
 * Send one empty static block to give enough lookahead for inflate.
 * This takes 10 bits, of which 7 may remain in the bit buffer.
 * The current inflate code requires 9 bits of lookahead. If the
 * last two codes for the previous block (real code plus EOB) were coded
 * on 5 bits or less, inflate may have only 5+3 bits of lookahead to decode
 * the last real code. In this case we send two empty static blocks instead
 * of one. (There are no problems if the previous block is stored or fixed.)
 * To simplify the code, we assume the worst case of last real code encoded
 * on one bit only.
 */
void zl_tr_align(deflate_state *s)
{
    send_bits(s, STATIC_TREES<<1, 3);
    send_code(s, END_BLOCK, static_ltree);
    s->compressed_len += 10L; /* 3 for block type, 7 for EOB */
    zl_bi_flush(s);
    /* Of the 10 bits for the empty block, we have already sent
     * (10 - bi_valid) bits. The lookahead for the last real code (before
     * the EOB of the previous block) was thus at least one plus the length
     * of the EOB plus what we have just sent of the empty static block.
     */
    if (1 + s->last_eob_len + 10 - s->bi_valid < 9) {
        send_bits(s, STATIC_TREES<<1, 3);
        send_code(s, END_BLOCK, static_ltree);
        s->compressed_len += 10L;
        zl_bi_flush(s);
    }
    s->last_eob_len = 7;
}

/* ===========================================================================
 * Determine the best encoding for the current block: dynamic trees, static
 * trees or store, and output the encoded block to the zip file. This function
 * returns the total compressed length for the file so far.
 */
ulg zl_tr_flush_block(deflate_state *s, charf *buf, ulg stored_len, int eof)
{
    ulg opt_lenb, static_lenb; /* opt_len and static_len in bytes */
    int max_blindex = 0;  /* index of last bit length code of non zero freq */

    /* Build the Huffman trees unless a stored block is forced */
    if (s->level > 0) {

	 /* Check if the file is ascii or binary */
	if (s->data_type == Z_UNKNOWN) zl_set_data_type(s);

	/* Construct the literal and distance trees */
	zl_build_tree(s, (tree_desc *)(&(s->l_desc)));

	zl_build_tree(s, (tree_desc *)(&(s->d_desc)));
	/* At this point, opt_len and static_len are the total bit lengths of
	 * the compressed block data, excluding the tree representations.
	 */

	/* Build the bit length tree for the above two trees, and get the index
	 * in bl_order of the last bit length code to send.
	 */
	max_blindex = zl_build_bl_tree(s);

	/* Determine the best encoding. Compute first the block length in bytes*/
	opt_lenb = (s->opt_len+3+7)>>3;
	static_lenb = (s->static_len+3+7)>>3;


	if (static_lenb <= opt_lenb) opt_lenb = static_lenb;

    } else {
	opt_lenb = static_lenb = stored_len + 5; /* force a stored block */
    }

    /* If compression failed and this is the first and last block,
     * and if the .zip file can be seeked (to rewrite the local header),
     * the whole file is transformed into a stored file:
     */

    if (stored_len+4 <= opt_lenb && buf != (char*)0) {
                       /* 4: two words for the lengths */
        /* The test buf != NULL is only necessary if LIT_BUFSIZE > WSIZE.
         * Otherwise we can't have processed more than WSIZE input bytes since
         * the last block flush, because compression would have been
         * successful. If LIT_BUFSIZE <= WSIZE, it is never too late to
         * transform a block into a stored block.
         */
        zl_tr_stored_block(s, buf, stored_len, eof);

    } else if (static_lenb == opt_lenb) {
        send_bits(s, (STATIC_TREES<<1)+eof, 3);
        zl_compress_block(s, (ct_data *)static_ltree, (ct_data *)static_dtree);
        s->compressed_len += 3 + s->static_len;
    } else {
        send_bits(s, (DYN_TREES<<1)+eof, 3);
        zl_send_all_trees(s, s->l_desc.max_code+1, s->d_desc.max_code+1,
                       max_blindex+1);
        zl_compress_block(s, (ct_data *)s->dyn_ltree, (ct_data *)s->dyn_dtree);
        s->compressed_len += 3 + s->opt_len;
    }
    zl_init_block(s);

    if (eof) {
        zl_bi_windup(s);
        s->compressed_len += 7;  /* align on byte boundary */
    }

    return s->compressed_len >> 3;
}

/* ===========================================================================
 * Save the match info and tally the frequency counts. Return true if
 * the current block must be flushed.
 */
int zl_tr_tally(deflate_state *s, unsigned dist, unsigned lc)
{
    s->d_buf[s->last_lit] = (ush)dist;
    s->l_buf[s->last_lit++] = (uch)lc;
    if (dist == 0) {
        /* lc is the unmatched char */
        s->dyn_ltree[lc].Freq++;
    } else {
        s->matches++;
        /* Here, lc is the match length - MIN_MATCH */
        dist--;             /* dist = match distance - 1 */

        s->dyn_ltree[length_code[lc]+LITERALS+1].Freq++;
        s->dyn_dtree[d_code(dist)].Freq++;
    }

    /* Try to guess if it is profitable to stop the current block here */
    if (s->level > 2 && (s->last_lit & 0xfff) == 0) {
        /* Compute an upper bound for the compressed length */
        ulg out_length = (ulg)s->last_lit*8L;
        ulg in_length = (ulg)((long)s->strstart - s->block_start);
        int dcode;
        for (dcode = 0; dcode < D_CODES; dcode++) {
            out_length += (ulg)s->dyn_dtree[dcode].Freq *
                (5L+extra_dbits[dcode]);
        }
        out_length >>= 3;
        if (s->matches < s->last_lit/2 && out_length < in_length/2) return 1;
    }
    return (s->last_lit == s->lit_bufsize-1);
    /* We avoid equality with lit_bufsize because of wraparound at 64K
     * on 16 bit machines and because stored blocks are restricted to
     * 64K-1 bytes.
     */
}

/* ===========================================================================
 * Send the block data compressed using the given Huffman trees
 */
void zl_compress_block(deflate_state *s, ct_data *ltree, ct_data *dtree)
{
    unsigned dist;      /* distance of matched string */
    int lc;             /* match length or unmatched char (if dist == 0) */
    unsigned lx = 0;    /* running index in l_buf */
    unsigned code;      /* the code to send */
    int extra;          /* number of extra bits to send */

    if (s->last_lit != 0) do {
        dist = s->d_buf[lx];
        lc = s->l_buf[lx++];
        if (dist == 0) {
            send_code(s, lc, ltree); /* send a literal byte */
        } else {
            /* Here, lc is the match length - MIN_MATCH */
            code = length_code[lc];
            send_code(s, code+LITERALS+1, ltree); /* send the length code */
            extra = extra_lbits[code];
            if (extra != 0) {
                lc -= base_length[code];
                send_bits(s, lc, extra);       /* send the extra length bits */
            }
            dist--; /* dist is now the match distance - 1 */
            code = d_code(dist);

            send_code(s, code, dtree);       /* send the distance code */
            extra = extra_dbits[code];
            if (extra != 0) {
                dist -= base_dist[code];
                send_bits(s, dist, extra);   /* send the extra distance bits */
            }
        } /* literal or match pair ? */

        /* Check that the overlay between pending_buf and d_buf+l_buf is ok: */

    } while (lx < s->last_lit);

    send_code(s, END_BLOCK, ltree);
    s->last_eob_len = ltree[END_BLOCK].Len;
}

/* ===========================================================================
 * Set the data type to ASCII or BINARY, using a crude approximation:
 * binary if more than 20% of the bytes are <= 6 or >= 128, ascii otherwise.
 * IN assertion: the fields freq of dyn_ltree are set and the total of all
 * frequencies does not exceed 64K (to fit in an int on 16 bit machines).
 */
void zl_set_data_type(deflate_state *s)
{
    int n = 0;
    unsigned ascii_freq = 0;
    unsigned bin_freq = 0;
    while (n < 7)        bin_freq += s->dyn_ltree[n++].Freq;
    while (n < 128)    ascii_freq += s->dyn_ltree[n++].Freq;
    while (n < LITERALS) bin_freq += s->dyn_ltree[n++].Freq;
    s->data_type = (Byte)(bin_freq > (ascii_freq >> 2) ? Z_BINARY : Z_ASCII);
}

/* ===========================================================================
 * Reverse the first len bits of a code, using straightforward code (a faster
 * method would use a table)
 * IN assertion: 1 <= len <= 15
 */
unsigned zl_bi_reverse(unsigned code, int len)
{
    register unsigned res = 0;
    do {
        res |= code & 1;
        code >>= 1, res <<= 1;
    } while (--len > 0);
    return res >> 1;
}

/* ===========================================================================
 * Flush the bit buffer, keeping at most 7 bits in it.
 */
void zl_bi_flush(deflate_state *s)
{
    if (s->bi_valid == 16) {
        put_short(s, s->bi_buf);
        s->bi_buf = 0;
        s->bi_valid = 0;
    } else if (s->bi_valid >= 8) {
        put_byte(s, (Byte)s->bi_buf);
        s->bi_buf >>= 8;
        s->bi_valid -= 8;
    }
}

/* ===========================================================================
 * Flush the bit buffer and align the output on a byte boundary
 */
void zl_bi_windup(deflate_state *s)
{
    if (s->bi_valid > 8) {
        put_short(s, s->bi_buf);
    } else if (s->bi_valid > 0) {
        put_byte(s, (Byte)s->bi_buf);
    }
    s->bi_buf = 0;
    s->bi_valid = 0;
}

/* ===========================================================================
 * Copy a stored block, storing first the length and its
 * one's complement if requested.
 */
void zl_copy_block(deflate_state *s, charf *buf, unsigned len, int header)
{
    zl_bi_windup(s);        /* align on byte boundary */
    s->last_eob_len = 8; /* enough lookahead for inflate */

    if (header) {
        put_short(s, (ush)len);   
        put_short(s, (ush)~len);
    }
    while (len--) {
        put_byte(s, *buf++);
    }
}



// ==== adler32.c ====
#define BASE 65521L /* largest prime smaller than 65536 */
#define NMAX 5552
/* NMAX is the largest n such that 255n(n+1)/2 + (n+1)(BASE-1) <= 2^32-1 */

#define DO1(buf,i)  {s1 += buf[i]; s2 += s1;}
#define DO2(buf,i)  DO1(buf,i); DO1(buf,i+1);
#define DO4(buf,i)  DO2(buf,i); DO2(buf,i+2);
#define DO8(buf,i)  DO4(buf,i); DO4(buf,i+4);
#define DO16(buf)   DO8(buf,0); DO8(buf,8);

/* ========================================================================= */
uLong zl_adler32(uLong adler, const Bytef *buf, uInt len)
{
    unsigned long s1 = adler & 0xffff;
    unsigned long s2 = (adler >> 16) & 0xffff;
    int k;

    if (buf == Z_NULL) return 1L;

    while (len > 0) {
        k = len < NMAX ? len : NMAX;
        len -= k;
        while (k >= 16) {
            DO16(buf);
	    buf += 16;
            k -= 16;
        }
        if (k != 0) do {
            s1 += *buf++;
	    s2 += s1;
        } while (--k);
        s1 %= BASE;
        s2 %= BASE;
    }
    return (s2 << 16) | s1;
}



// ==== inflate.c ====
struct inflate_internal {

  /* mode */
  enum {
      I_METHOD,   /* waiting for method byte */
      I_FLAG,     /* waiting for flag byte */
      I_DICT4,    /* four dictionary check bytes to go */
      I_DICT3,    /* three dictionary check bytes to go */
      I_DICT2,    /* two dictionary check bytes to go */
      I_DICT1,    /* one dictionary check byte to go */
      I_DICT0,    /* waiting for inflateSetDictionary */
      I_BLOCKS,   /* decompressing blocks */
      I_CHECK4,   /* four check bytes to go */
      I_CHECK3,   /* three check bytes to go */
      I_CHECK2,   /* two check bytes to go */
      I_CHECK1,   /* one check byte to go */
      I_DONE,     /* finished check, done */
      I_BAD}      /* got an error--stay here */
    mode;               /* current inflate mode */

  /* mode dependent information */
  union {
    uInt method;        /* if FLAGS, method byte */
    struct {
      uLong was;                /* computed check value */
      uLong need;               /* stream check value */
    } check;            /* if CHECK, check values to compare */
    uInt marker;        /* if I_BAD, inflateSync's marker bytes count */
  } sub;        /* submode */

  /* mode independent information */
  int  nowrap;          /* flag for no wrapper */
  uInt wbits;           /* log2(window size)  (8..15, defaults to 15) */
  inflate_blocks_statef 
    *blocks;            /* current inflate_blocks state */

};
#define IS(z) ((struct inflate_internal *)(z)->state)


int zl_inflateReset(z_stream *z)
{
  uLong c;

  if (z == Z_NULL || z->state == Z_NULL)
    return Z_STREAM_ERROR;
  z->total_in = z->total_out = 0;
  z->msg = Z_NULL;
  IS(z)->mode = IS(z)->nowrap ? I_BLOCKS : I_METHOD;
  zl_inflate_blocks_reset(IS(z)->blocks, z, &c);
  return Z_OK;
}


int zl_inflateEnd(z_stream *z)
{
  uLong c;

  if (z == Z_NULL || z->state == Z_NULL || z->zfree == Z_NULL)
    return Z_STREAM_ERROR;
  if (IS(z)->blocks != Z_NULL)
    zl_inflate_blocks_free(IS(z)->blocks, z, &c);
  ZFREE(z, z->state);
  z->state = Z_NULL;
  return Z_OK;
}


int zl_inflateInit2_(z_stream *z, int w, const char *version, int stream_size)
{
  if (version == Z_NULL || version[0] != ZLIB_VERSION[0] ||
      stream_size != sizeof(z_stream))
      return Z_VERSION_ERROR;

  /* initialize state */
  if (z == Z_NULL)
    return Z_STREAM_ERROR;
  z->msg = Z_NULL;
  if (z->zalloc == Z_NULL)
  {
    z->zalloc = zcalloc;
    z->opaque = (voidpf)0;
  }
  if (z->zfree == Z_NULL) z->zfree = zcfree;
  if ((z->state = (struct internal_state FAR *)
       ZALLOC(z,1,sizeof(struct inflate_internal))) == Z_NULL)
    return Z_MEM_ERROR;
  IS(z)->blocks = Z_NULL;

  /* handle undocumented nowrap option (no zlib header or check) */
  IS(z)->nowrap = 0;
  if (w < 0)
  {
    w = - w;
    IS(z)->nowrap = 1;
  }

  /* set window size */
  if (w < 8 || w > 15)
  {
    zl_inflateEnd(z);
    return Z_STREAM_ERROR;
  }
  IS(z)->wbits = (uInt)w;

  /* create inflate_blocks state */
  if ((IS(z)->blocks =
      zl_inflate_blocks_new(z, IS(z)->nowrap ? Z_NULL : adler32, (uInt)1 << w))
      == Z_NULL)
  {
    zl_inflateEnd(z);
    return Z_MEM_ERROR;
  }

  /* reset state */
  zl_inflateReset(z);
  return Z_OK;
}


int zl_inflateInit_(z_stream *z, const char *version, int stream_size)
{
  return zl_inflateInit2_(z, DEF_WBITS, version, stream_size);
}


#undef NEEDBYTE
#undef NEXTBYTE
#define NEEDBYTE {if(z->avail_in==0)return r;r=Z_OK;}
#define NEXTBYTE (z->avail_in--,z->total_in++,*z->next_in++)

int zl_inflate(z_stream *z, int f)
{
  int r;
  uInt b;

  if (z == Z_NULL || z->state == Z_NULL || z->next_in == Z_NULL || f < 0)
    return Z_STREAM_ERROR;
  r = Z_BUF_ERROR;
  while (1) switch (IS(z)->mode)
  {
    case I_METHOD:
      NEEDBYTE
      if (((IS(z)->sub.method = NEXTBYTE) & 0xf) != Z_DEFLATED)
      {
        IS(z)->mode = I_BAD;
        z->msg = zg_str(ZG_MSG_METHOD);
        IS(z)->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      if ((IS(z)->sub.method >> 4) + 8 > IS(z)->wbits)
      {
        IS(z)->mode = I_BAD;
        z->msg = zg_str(ZG_MSG_WINDOW);
        IS(z)->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      IS(z)->mode = I_FLAG;
    case I_FLAG:
      NEEDBYTE
      b = NEXTBYTE;
      if (((IS(z)->sub.method << 8) + b) % 31)
      {
        IS(z)->mode = I_BAD;
        z->msg = zg_str(ZG_MSG_HEADER);
        IS(z)->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      if (!(b & PRESET_DICT))
      {
        IS(z)->mode = I_BLOCKS;
	break;
      }
      IS(z)->mode = I_DICT4;
    case I_DICT4:
      NEEDBYTE
      IS(z)->sub.check.need = (uLong)NEXTBYTE << 24;
      IS(z)->mode = I_DICT3;
    case I_DICT3:
      NEEDBYTE
      IS(z)->sub.check.need += (uLong)NEXTBYTE << 16;
      IS(z)->mode = I_DICT2;
    case I_DICT2:
      NEEDBYTE
      IS(z)->sub.check.need += (uLong)NEXTBYTE << 8;
      IS(z)->mode = I_DICT1;
    case I_DICT1:
      NEEDBYTE
      IS(z)->sub.check.need += (uLong)NEXTBYTE;
      z->adler = IS(z)->sub.check.need;
      IS(z)->mode = I_DICT0;
      return Z_NEED_DICT;
    case I_DICT0:
      IS(z)->mode = I_BAD;
      z->msg = zg_str(ZG_MSG_DICT);
      IS(z)->sub.marker = 0;       /* can try inflateSync */
      return Z_STREAM_ERROR;
    case I_BLOCKS:
      r = zl_inflate_blocks(IS(z)->blocks, z, r);
      if (r == Z_DATA_ERROR)
      {
        IS(z)->mode = I_BAD;
        IS(z)->sub.marker = 0;       /* can try inflateSync */
        break;
      }
      if (r != Z_STREAM_END)
        return r;
      r = Z_OK;
      zl_inflate_blocks_reset(IS(z)->blocks, z, &IS(z)->sub.check.was);
      if (IS(z)->nowrap)
      {
        IS(z)->mode = I_DONE;
        break;
      }
      IS(z)->mode = I_CHECK4;
    case I_CHECK4:
      NEEDBYTE
      IS(z)->sub.check.need = (uLong)NEXTBYTE << 24;
      IS(z)->mode = I_CHECK3;
    case I_CHECK3:
      NEEDBYTE
      IS(z)->sub.check.need += (uLong)NEXTBYTE << 16;
      IS(z)->mode = I_CHECK2;
    case I_CHECK2:
      NEEDBYTE
      IS(z)->sub.check.need += (uLong)NEXTBYTE << 8;
      IS(z)->mode = I_CHECK1;
    case I_CHECK1:
      NEEDBYTE
      IS(z)->sub.check.need += (uLong)NEXTBYTE;

      if (IS(z)->sub.check.was != IS(z)->sub.check.need)
      {
        IS(z)->mode = I_BAD;
        z->msg = zg_str(ZG_MSG_CHECK);
        IS(z)->sub.marker = 5;       /* can't try inflateSync */
        break;
      }
      IS(z)->mode = I_DONE;
    case I_DONE:
      return Z_STREAM_END;
    case I_BAD:
      return Z_DATA_ERROR;
    default:
      return Z_STREAM_ERROR;
  }
}







// NEEDBYTE and NEXTBYTE for the blocks (infutil.h).
#undef NEEDBYTE
#undef NEXTBYTE
#define NEEDBYTE {if(n)r=Z_OK;else LEAVE}
#define NEXTBYTE (n--,*p++)

// ==== infblock.c ====
#define border ((const uInt *)game_at(ZG_BORDER))

/*
   Notes beyond the 1.93a appnote.txt:

   1. Distance pointers never point before the beginning of the output
      stream.
   2. Distance pointers can point back across blocks, up to 32k away.
   3. There is an implied maximum of 7 bits for the bit length table and
      15 bits for the actual data.
   4. If only one code exists, then it is encoded using one bit.  (Zero
      would be more efficient, but perhaps a little confusing.)  If two
      codes exist, they are coded using one bit each (0 and 1).
   5. There is no way of sending zero distance codes--a dummy must be
      sent if there are none.  (History: a pre 2.0 version of PKZIP would
      store blocks with no distance codes, but this was discovered to be
      too harsh a criterion.)  Valid only for 1.93a.  2.04c does allow
      zero distance codes, which is sent as one code of zero bits in
      length.
   6. There are up to 286 literal/length codes.  Code 256 represents the
      end-of-block.  Note however that the static length tree defines
      288 codes just to fill out the Huffman codes.  Codes 286 and 287
      cannot be used though, since there is no length base or extra bits
      defined for them.  Similarily, there are up to 30 distance codes.
      However, static trees define 32 codes (all 5 bits) to fill out the
      Huffman codes, but the last two had better not show up in the data.
   7. Unzip can check dynamic Huffman blocks for complete code sets.
      The exception is that a single code would not be complete (see #4).
   8. The five bits following the block type is really the number of
      literal codes sent minus 257.
   9. Length codes 8,16,16 are interpreted as 13 length codes of 8 bits
      (1+6+6).  Therefore, to output three times the length, you output
      three codes (1+1+1), whereas to output four times the same length,
      you only need two codes (1+3).  Hmm.
  10. In the tree reconstruction algorithm, Code = Code + Increment
      only if BitLength(i) is not zero.  (Pretty obvious.)
  11. Correction: 4 Bits: # of Bit Length codes - 4     (4 - 19)
  12. Note: length code 284 can represent 227-258, but length code 285
      really is 258.  The last length deserves its own, short code
      since it gets used a lot in very redundant files.  The length
      258 is special since 258 - 3 (the min match length) is 255.
  13. The literal/length and distance code bit lengths are read as a
      single stream of lengths.  It is possible (and advantageous) for
      a repeat code (16, 17, or 18) to go across the boundary between
      the two sets of lengths.
 */


void zl_inflate_blocks_reset(inflate_blocks_statef *s, z_stream *z, uLongf *c)
{
  if (s->checkfn != Z_NULL)
    *c = s->check;
  if (s->mode == BTREE || s->mode == DTREE)
    ZFREE(z, s->sub.trees.blens);
  if (s->mode == CODES)
  {
    zl_inflate_codes_free(s->sub.decode.codes, z);
    zl_inflate_trees_free(s->sub.decode.td, z);
    zl_inflate_trees_free(s->sub.decode.tl, z);
  }
  s->mode = TYPE;
  s->bitk = 0;
  s->bitb = 0;
  s->read = s->write = s->window;
  if (s->checkfn != Z_NULL)
    z->adler = s->check = (*s->checkfn)(0L, Z_NULL, 0);
}


inflate_blocks_statef *zl_inflate_blocks_new(z_stream *z, check_func c, uInt w)
{
  inflate_blocks_statef *s;

  if ((s = (inflate_blocks_statef *)ZALLOC
       (z,1,sizeof(struct zl_inflate_blocks_state))) == Z_NULL)
    return s;
  if ((s->window = (Bytef *)ZALLOC(z, 1, w)) == Z_NULL)
  {
    ZFREE(z, s);
    return Z_NULL;
  }
  s->end = s->window + w;
  s->checkfn = c;
  s->mode = TYPE;
  zl_inflate_blocks_reset(s, z, &s->check);
  return s;
}


int zl_inflate_blocks(inflate_blocks_statef *s, z_stream *z, int r)
{
  uInt t;               /* temporary storage */
  uLong b;              /* bit buffer */
  uInt k;               /* bits in bit buffer */
  Bytef *p;             /* input data pointer */
  uInt n;               /* bytes available there */
  Bytef *q;             /* output window write pointer */
  uInt m;               /* bytes to end of window or read pointer */

  /* copy input/output information to locals (UPDATE macro restores) */
  LOAD

  /* process input based on current state */
  while (1) switch (s->mode)
  {
    case TYPE:
      NEEDBITS(3)
      t = (uInt)b & 7;
      s->last = t & 1;
      switch (t >> 1)
      {
        case 0:                         /* stored */
          DUMPBITS(3)
          t = k & 7;                    /* go to byte boundary */
          DUMPBITS(t)
          s->mode = LENS;               /* get length of stored block */
          break;
        case 1:                         /* fixed */
          {
            uInt bl, bd;
            inflate_huft *tl, *td;

            zl_inflate_trees_fixed(&bl, &bd, &tl, &td);
            s->sub.decode.codes = zl_inflate_codes_new(bl, bd, tl, td, z);
            if (s->sub.decode.codes == Z_NULL)
            {
              r = Z_MEM_ERROR;
              LEAVE
            }
            s->sub.decode.tl = Z_NULL;  /* don't try to free these */
            s->sub.decode.td = Z_NULL;
          }
          DUMPBITS(3)
          s->mode = CODES;
          break;
        case 2:                         /* dynamic */
          DUMPBITS(3)
          s->mode = TABLE;
          break;
        case 3:                         /* illegal */
          DUMPBITS(3)
          s->mode = B_BAD;
          z->msg = zg_str(ZG_MSG_BLOCK_TYPE);
          r = Z_DATA_ERROR;
          LEAVE
      }
      break;
    case LENS:
      NEEDBITS(32)
      if ((((~b) >> 16) & 0xffff) != (b & 0xffff))
      {
        s->mode = B_BAD;
        z->msg = zg_str(ZG_MSG_STORED);
        r = Z_DATA_ERROR;
        LEAVE
      }
      s->sub.left = (uInt)b & 0xffff;
      b = k = 0;                      /* dump bits */
      s->mode = s->sub.left ? STORED : (s->last ? DRY : TYPE);
      break;
    case STORED:
      if (n == 0)
        LEAVE
      NEEDOUT
      t = s->sub.left;
      if (t > n) t = n;
      if (t > m) t = m;
      zmemcpy(q, p, t);
      p += t;  n -= t;
      q += t;  m -= t;
      if ((s->sub.left -= t) != 0)
        break;
      s->mode = s->last ? DRY : TYPE;
      break;
    case TABLE:
      NEEDBITS(14)
      s->sub.trees.table = t = (uInt)b & 0x3fff;
      if ((t & 0x1f) > 29 || ((t >> 5) & 0x1f) > 29)
      {
        s->mode = B_BAD;
        z->msg = zg_str(ZG_MSG_SYMBOLS);
        r = Z_DATA_ERROR;
        LEAVE
      }
      t = 258 + (t & 0x1f) + ((t >> 5) & 0x1f);
      if (t < 19)
        t = 19;
      if ((s->sub.trees.blens = (uIntf*)ZALLOC(z, t, sizeof(uInt))) == Z_NULL)
      {
        r = Z_MEM_ERROR;
        LEAVE
      }
      DUMPBITS(14)
      s->sub.trees.index = 0;
      s->mode = BTREE;
    case BTREE:
      while (s->sub.trees.index < 4 + (s->sub.trees.table >> 10))
      {
        NEEDBITS(3)
        s->sub.trees.blens[border[s->sub.trees.index++]] = (uInt)b & 7;
        DUMPBITS(3)
      }
      while (s->sub.trees.index < 19)
        s->sub.trees.blens[border[s->sub.trees.index++]] = 0;
      s->sub.trees.bb = 7;
      t = zl_inflate_trees_bits(s->sub.trees.blens, &s->sub.trees.bb,
                             &s->sub.trees.tb, z);
      if (t != Z_OK)
      {
        r = t;
        if (r == Z_DATA_ERROR)
          s->mode = B_BAD;
        LEAVE
      }
      s->sub.trees.index = 0;
      s->mode = DTREE;
    case DTREE:
      while (t = s->sub.trees.table,
             s->sub.trees.index < 258 + (t & 0x1f) + ((t >> 5) & 0x1f))
      {
        inflate_huft *h;
        uInt i, j, c;

        t = s->sub.trees.bb;
        NEEDBITS(t)
        h = s->sub.trees.tb + ((uInt)b & inflate_mask[t]);
        t = h->word.what.Bits;
        c = h->more.Base;
        if (c < 16)
        {
          DUMPBITS(t)
          s->sub.trees.blens[s->sub.trees.index++] = c;
        }
        else /* c == 16..18 */
        {
          i = c == 18 ? 7 : c - 14;
          j = c == 18 ? 11 : 3;
          NEEDBITS(t + i)
          DUMPBITS(t)
          j += (uInt)b & inflate_mask[i];
          DUMPBITS(i)
          i = s->sub.trees.index;
          t = s->sub.trees.table;
          if (i + j > 258 + (t & 0x1f) + ((t >> 5) & 0x1f) ||
              (c == 16 && i < 1))
          {
            s->mode = B_BAD;
            z->msg = zg_str(ZG_MSG_REPEAT);
            r = Z_DATA_ERROR;
            LEAVE
          }
          c = c == 16 ? s->sub.trees.blens[i - 1] : 0;
          do {
            s->sub.trees.blens[i++] = c;
          } while (--j);
          s->sub.trees.index = i;
        }
      }
      zl_inflate_trees_free(s->sub.trees.tb, z);
      s->sub.trees.tb = Z_NULL;
      {
        uInt bl, bd;
        inflate_huft *tl, *td;
        inflate_codes_statef *c;

        bl = 9;         /* must be <= 9 for lookahead assumptions */
        bd = 6;         /* must be <= 9 for lookahead assumptions */
        t = s->sub.trees.table;
        t = zl_inflate_trees_dynamic(257 + (t & 0x1f), 1 + ((t >> 5) & 0x1f),
                                  s->sub.trees.blens, &bl, &bd, &tl, &td, z);
        if (t != Z_OK)
        {
          if (t == (uInt)Z_DATA_ERROR)
            s->mode = B_BAD;
          r = t;
          LEAVE
        }
        if ((c = zl_inflate_codes_new(bl, bd, tl, td, z)) == Z_NULL)
        {
          zl_inflate_trees_free(td, z);
          zl_inflate_trees_free(tl, z);
          r = Z_MEM_ERROR;
          LEAVE
        }
        ZFREE(z, s->sub.trees.blens);
        s->sub.decode.codes = c;
        s->sub.decode.tl = tl;
        s->sub.decode.td = td;
      }
      s->mode = CODES;
    case CODES:
      UPDATE
      if ((r = zl_inflate_codes(s, z, r)) != Z_STREAM_END)
        return zl_inflate_flush(s, z, r);
      r = Z_OK;
      zl_inflate_codes_free(s->sub.decode.codes, z);
      zl_inflate_trees_free(s->sub.decode.td, z);
      zl_inflate_trees_free(s->sub.decode.tl, z);
      LOAD
      if (!s->last)
      {
        s->mode = TYPE;
        break;
      }
      if (k > 7)              /* return unused byte, if any */
      {
        k -= 8;
        n++;
        p--;                    /* can always return one */
      }
      s->mode = DRY;
    case DRY:
      FLUSH
      if (s->read != s->write)
        LEAVE
      s->mode = B_DONE;
    case B_DONE:
      r = Z_STREAM_END;
      LEAVE
    case B_BAD:
      r = Z_DATA_ERROR;
      LEAVE
    default:
      r = Z_STREAM_ERROR;
      LEAVE
  }
}


int zl_inflate_blocks_free(inflate_blocks_statef *s, z_stream *z, uLongf *c)
{
  zl_inflate_blocks_reset(s, z, c);
  ZFREE(z, s->window);
  ZFREE(z, s);
  return Z_OK;
}





// ==== inftrees.c ====
#define base more.Base
#define next more.Next
#define exop word.what.Exop
#define bits word.what.Bits


#define cplens ((uInt *)game_at(ZG_CPLENS))
#define cplext ((uInt *)game_at(ZG_CPLEXT))
#define cpdist ((uInt *)game_at(ZG_CPDIST))
#define cpdext ((uInt *)game_at(ZG_CPDEXT))

/*
   Huffman code decoding is performed using a multi-level table lookup.
   The fastest way to decode is to simply build a lookup table whose
   size is determined by the longest code.  However, the time it takes
   to build this table can also be a factor if the data being decoded
   is not very long.  The most common codes are necessarily the
   shortest codes, so those codes dominate the decoding time, and hence
   the speed.  The idea is you can have a shorter table that decodes the
   shorter, more probable codes, and then point to subsidiary tables for
   the longer codes.  The time it costs to decode the longer codes is
   then traded against the time it takes to make longer tables.

   This results of this trade are in the variables lbits and dbits
   below.  lbits is the number of bits the first level table for literal/
   length codes can decode in one step, and dbits is the same thing for
   the distance codes.  Subsequent tables are also less than or equal to
   those sizes.  These values may be adjusted either when all of the
   codes are shorter than that, in which case the longest code length in
   bits is used, or when the shortest code is *longer* than the requested
   table size, in which case the length of the shortest code in bits is
   used.

   There are two different values for the two tables, since they code a
   different number of possibilities each.  The literal/length table
   codes 286 possible values, or in a flat code, a little over eight
   bits.  The distance table codes 30 possible values, or a little less
   than five bits, flat.  The optimum values for speed end up being
   about one bit more than those, so lbits is 8+1 and dbits is 5+1.
   The optimum values may differ though from machine to machine, and
   possibly even between compilers.  Your mileage may vary.
 */


/* If BMAX needs to be larger than 16, then h and x[] should be uLong. */
#define BMAX 15         /* maximum bit length of any code */
#define N_MAX 288       /* maximum number of codes in any set */


int zl_huft_build(uIntf *b, uInt n, uInt s, uIntf *d, uIntf *e, inflate_huft **t, uIntf *m, z_stream *zs)
/* Given a list of code lengths and a maximum table size, make a set of
   tables to decode that set of codes.  Return Z_OK on success, Z_BUF_ERROR
   if the given code set is incomplete (the tables are still built in this
   case), Z_DATA_ERROR if the input is invalid (all zero length codes or an
   over-subscribed set of lengths), or Z_MEM_ERROR if not enough memory. */
{

  uInt a;                       /* counter for codes of length k */
  uInt c[BMAX+1];               /* bit length count table */
  uInt f;                       /* i repeats in table every f entries */
  int g;                        /* maximum code length */
  int h;                        /* table level */
  register uInt i;              /* counter, current code */
  register uInt j;              /* counter */
  register int k;               /* number of bits in current code */
  int l;                        /* bits per table (returned in m) */
  register uIntf *p;            /* pointer into c[], b[], or v[] */
  inflate_huft *q;              /* points to current table */
  struct zl_inflate_huft r;      /* table entry for structure assignment */
  inflate_huft *u[BMAX];        /* table stack */
  uInt v[N_MAX];                /* values in order of bit length */
  uInt nset;                    /* how many of them are set */
  register int w;               /* bits before this table == (l * h) */
  uInt x[BMAX+1];               /* bit offsets, then code stack */
  uIntf *xp;                    /* pointer into x */
  int y;                        /* number of dummy codes added */
  uInt z;                       /* number of entries in current table */


  memset(&r, 0, sizeof r);      /* Chiron: the original leaves bytes 2 and 3 as its stack had them */

  /* Generate counts for each bit length */
  p = c;
#define C0 *p++ = 0;
#define C2 C0 C0 C0 C0
#define C4 C2 C2 C2 C2
  C4                            /* clear c[]--assume BMAX+1 is 16 */
  p = b;  i = n;
  do {
    c[*p++]++;                  /* assume all entries <= BMAX */
  } while (--i);
  nset = n - c[0];
  memset(v + nset, 0, (N_MAX - nset) * sizeof(uInt));  /* Chiron: see zl_stale_reads */
  if (c[0] == n)                /* null input--all zero length codes */
  {
    *t = (inflate_huft *)Z_NULL;
    *m = 0;
    return Z_OK;
  }


  /* Find minimum and maximum length, bound *m by those */
  l = *m;
  for (j = 1; j <= BMAX; j++)
    if (c[j])
      break;
  k = j;                        /* minimum code length */
  if ((uInt)l < j)
    l = j;
  for (i = BMAX; i; i--)
    if (c[i])
      break;
  g = i;                        /* maximum code length */
  if ((uInt)l > i)
    l = i;
  *m = l;


  /* Adjust last length count to fill out codes, if needed */
  for (y = 1 << j; j < i; j++, y <<= 1)
    if ((y -= c[j]) < 0)
      return Z_DATA_ERROR;
  if ((y -= c[i]) < 0)
    return Z_DATA_ERROR;
  c[i] += y;


  /* Generate starting offsets into the value table for each length */
  x[1] = j = 0;
  p = c + 1;  xp = x + 2;
  while (--i) {                 /* note that i == g from above */
    *xp++ = (j += *p++);
  }


  /* Make a table of values in order of bit lengths */
  p = b;  i = 0;
  do {
    if ((j = *p++) != 0)
      v[x[j]++] = i;
  } while (++i < n);


  /* Generate the Huffman codes and for each, make the table entries */
  x[0] = i = 0;                 /* first Huffman code is zero */
  p = v;                        /* grab values in bit order */
  h = -1;                       /* no tables yet--level -1 */
  w = -l;                       /* bits decoded == (l * h) */
  u[0] = (inflate_huft *)Z_NULL;        /* just to keep compilers happy */
  q = (inflate_huft *)Z_NULL;   /* ditto */
  z = 0;                        /* ditto */

  /* go through the bit lengths (k already is bits in shortest code) */
  for (; k <= g; k++)
  {
    a = c[k];
    while (a--)
    {
      /* here i is the Huffman code of length k bits for value *p */
      /* make tables up to required level */
      while (k > w + l)
      {
        h++;
        w += l;                 /* previous table always l bits */

        /* compute minimum size table less than or equal to l bits */
        z = g - w;
        z = z > (uInt)l ? l : z;        /* table size upper limit */
        if ((f = 1 << (j = k - w)) > a + 1)     /* try a k-w bit table */
        {                       /* too few codes for k-w bit table */
          f -= a + 1;           /* deduct codes from patterns left */
          xp = c + k;
          if (j < z)
            while (++j < z)     /* try smaller tables up to z bits */
            {
              if ((f <<= 1) <= *++xp)
                break;          /* enough codes to use up j bits */
              f -= *xp;         /* else deduct codes from patterns */
            }
        }
        z = 1 << j;             /* table entries for j-bit table */

        /* allocate and link in new table */
        if ((q = (inflate_huft *)ZALLOC
             (zs,z + 1,sizeof(inflate_huft))) == Z_NULL)
        {
          if (h)
            zl_inflate_trees_free(u[0], zs);
          return Z_MEM_ERROR;   /* not enough memory */
        }
        *t = q + 1;             /* link to list for huft_free() */
        *(t = &(q->next)) = Z_NULL;
        u[h] = ++q;             /* table starts after link */

        /* connect to last table, if there is one */
        if (h)
        {
          x[h] = i;             /* save pattern for backing up */
          r.bits = (Byte)l;     /* bits to dump before this table */
          r.exop = (Byte)j;     /* bits in this table */
          r.next = q;           /* pointer to this table */
          j = i >> (w - l);     /* (get around Turbo C bug) */
          u[h-1][j] = r;        /* connect to last table */
        }
      }

      /* set up table entry in r */
      r.bits = (Byte)(k - w);
      if (p >= v + nset && p < v + n)
        zl_stale_reads++;       /* Chiron: the original reads its stack here */
      if (p >= v + n)
        r.exop = 128 + 64;      /* out of values--invalid code */
      else if (*p < s)
      {
        r.exop = (Byte)(*p < 256 ? 0 : 32 + 64);     /* 256 is end-of-block */
        r.base = *p++;          /* simple code is just the value */
      }
      else
      {
        r.exop = (Byte)(e[*p - s] + 16 + 64);/* non-simple--look up in lists */
        r.base = d[*p++ - s];
      }

      /* fill code-like entries with r */
      f = 1 << (k - w);
      for (j = i >> w; j < z; j += f)
        q[j] = r;

      /* backwards increment the k-bit code i */
      for (j = 1 << (k - 1); i & j; j >>= 1)
        i ^= j;
      i ^= j;

      /* backup over finished tables */
      while ((i & ((1 << w) - 1)) != x[h])
      {
        h--;                    /* don't need to update q */
        w -= l;
      }
    }
  }


  /* Return Z_BUF_ERROR if we were given an incomplete table */
  return y != 0 && g != 1 ? Z_BUF_ERROR : Z_OK;
}


int zl_inflate_trees_bits(uIntf *c, uIntf *bb, inflate_huft * FAR *tb, z_stream *z)
{
  int r;

  r = zl_huft_build(c, 19, 19, (uIntf*)Z_NULL, (uIntf*)Z_NULL, tb, bb, z);
  if (r == Z_DATA_ERROR)
    z->msg = zg_str(ZG_MSG_BITS_OVER);
  else if (r == Z_BUF_ERROR)
  {
    zl_inflate_trees_free(*tb, z);
    z->msg = zg_str(ZG_MSG_BITS_INCOMPLETE);
    r = Z_DATA_ERROR;
  }
  return r;
}


int zl_inflate_trees_dynamic(uInt nl, uInt nd, uIntf *c, uIntf *bl, uIntf *bd, inflate_huft * FAR *tl, inflate_huft * FAR *td, z_stream *z)
{
  int r;

  /* build literal/length tree */
  if ((r = zl_huft_build(c, nl, 257, cplens, cplext, tl, bl, z)) != Z_OK)
  {
    if (r == Z_DATA_ERROR)
      z->msg = zg_str(ZG_MSG_LIT_OVER);
    else if (r == Z_BUF_ERROR)
    {
      zl_inflate_trees_free(*tl, z);
      z->msg = zg_str(ZG_MSG_LIT_INCOMPLETE);
      r = Z_DATA_ERROR;
    }
    return r;
  }

  /* build distance tree */
  if ((r = zl_huft_build(c + nl, nd, 0, cpdist, cpdext, td, bd, z)) != Z_OK)
  {
    if (r == Z_DATA_ERROR)
      z->msg = zg_str(ZG_MSG_LIT_OVER);
    else if (r == Z_BUF_ERROR) {
      zl_inflate_trees_free(*td, z);
      z->msg = zg_str(ZG_MSG_LIT_INCOMPLETE);
      r = Z_DATA_ERROR;
    }
    zl_inflate_trees_free(*tl, z);
    return r;
  }

  /* done */
  return Z_OK;
}


/* build fixed tables only once--keep them here */
#define FIXEDH 530      /* number of hufts used by fixed tables */
#define fixed_built (*(int *)game_at(ZG_FIXED_BUILT))
#define fixed_mem ((inflate_huft *)game_at(ZG_FIXED_MEM))
#define fixed_bl (*(uInt *)game_at(ZG_FIXED_BL))
#define fixed_bd (*(uInt *)game_at(ZG_FIXED_BD))
#define fixed_tl (*(inflate_huft **)game_at(ZG_FIXED_TL))
#define fixed_td (*(inflate_huft **)game_at(ZG_FIXED_TD))


voidpf zl_falloc(voidpf q, uInt n, uInt s)
{
  *(intf *)q -= n+s-s; /* s-s to avoid warning */
  return (voidpf)(fixed_mem + *(intf *)q);
}


int zl_inflate_trees_fixed(uIntf *bl, uIntf *bd, inflate_huft * FAR *tl, inflate_huft * FAR *td)
{
  /* build fixed tables if not already (multiple overlapped executions ok) */
  if (!fixed_built)
  {
    int k;              /* temporary variable */
    unsigned c[288];    /* length list for huft_build */
    z_stream z;         /* for falloc function */
    int f = FIXEDH;     /* number of hufts left in fixed_mem */

    /* set up fake z_stream for memory routines */
    z.zalloc = falloc;
    z.zfree = Z_NULL;
    z.opaque = (voidpf)&f;

    /* literal table */
    for (k = 0; k < 144; k++)
      c[k] = 8;
    for (; k < 256; k++)
      c[k] = 9;
    for (; k < 280; k++)
      c[k] = 7;
    for (; k < 288; k++)
      c[k] = 8;
    fixed_bl = 7;
    zl_huft_build(c, 288, 257, cplens, cplext, &fixed_tl, &fixed_bl, &z);

    /* distance table */
    for (k = 0; k < 30; k++)
      c[k] = 5;
    fixed_bd = 5;
    zl_huft_build(c, 30, 0, cpdist, cpdext, &fixed_td, &fixed_bd, &z);

    /* done */
    fixed_built = 1;
  }
  *bl = fixed_bl;
  *bd = fixed_bd;
  *tl = fixed_tl;
  *td = fixed_td;
  return Z_OK;
}


int zl_inflate_trees_free(inflate_huft *t, z_stream *z)
/* Free the malloc'ed tables built by zl_huft_build(), which makes a linked
   list of the tables it made, with the links in a dummy first entry of
   each table. */
{
  register inflate_huft *p, *q, *r;

  /* Reverse linked list */
  p = Z_NULL;
  q = t;
  while (q != Z_NULL)
  {
    r = (q - 1)->next;
    (q - 1)->next = p;
    p = q;
    q = r;
  }
  /* Go through linked list, freeing from the malloced (t[-1]) address. */
  while (p != Z_NULL)
  {
    q = (--p)->next;
    ZFREE(z,p);
    p = q;
  } 
  return Z_OK;
}



// ==== infcodes.c ====
#define base more.Base
#define next more.Next
#define exop word.what.Exop
#define bits word.what.Bits

/* inflate codes private state */
struct zl_inflate_codes_state {

  /* mode */
  enum {        /* waiting for "i:"=input, "o:"=output, "x:"=nothing */
      START,    /* x: set up for LEN */
      LEN,      /* i: get length/literal/eob next */
      LENEXT,   /* i: getting length extra (have base) */
      DIST,     /* i: get distance next */
      DISTEXT,  /* i: getting distance extra */
      COPY,     /* o: copying bytes in window, waiting for space */
      LIT,      /* o: got literal, waiting for output space */
      WASH,     /* o: got eob, possibly still output waiting */
      END,      /* x: got eob and all data flushed */
      BADCODE}  /* x: got error */
    mode;               /* current inflate_codes mode */

  /* mode dependent information */
  uInt len;
  union {
    struct {
      inflate_huft *tree;       /* pointer into tree */
      uInt need;                /* bits needed */
    } code;             /* if LEN or DIST, where in tree */
    uInt lit;           /* if LIT, literal */
    struct {
      uInt get;                 /* bits to get for extra */
      uInt dist;                /* distance back to copy from */
    } copy;             /* if EXT or COPY, where and how much */
  } sub;                /* submode */

  /* mode independent information */
  Byte lbits;           /* ltree bits decoded per branch */
  Byte dbits;           /* dtree bits decoder per branch */
  inflate_huft *ltree;          /* literal/length/eob tree */
  inflate_huft *dtree;          /* distance tree */

};


inflate_codes_statef *zl_inflate_codes_new(uInt bl, uInt bd, inflate_huft *tl, inflate_huft *td, z_stream *z)
{
  inflate_codes_statef *c;

  if ((c = (inflate_codes_statef *)
       ZALLOC(z,1,sizeof(struct zl_inflate_codes_state))) != Z_NULL)
  {
    c->mode = START;
    c->lbits = (Byte)bl;
    c->dbits = (Byte)bd;
    c->ltree = tl;
    c->dtree = td;
  }
  return c;
}


int zl_inflate_codes(inflate_blocks_statef *s, z_stream *z, int r)
{
  uInt j;               /* temporary storage */
  inflate_huft *t;      /* temporary pointer */
  uInt e;               /* extra bits or operation */
  uLong b;              /* bit buffer */
  uInt k;               /* bits in bit buffer */
  Bytef *p;             /* input data pointer */
  uInt n;               /* bytes available there */
  Bytef *q;             /* output window write pointer */
  uInt m;               /* bytes to end of window or read pointer */
  Bytef *f;             /* pointer to copy strings from */
  inflate_codes_statef *c = s->sub.decode.codes;  /* codes state */

  /* copy input/output information to locals (UPDATE macro restores) */
  LOAD

  /* process input and output based on current state */
  while (1) switch (c->mode)
  {             /* waiting for "i:"=input, "o:"=output, "x:"=nothing */
    case START:         /* x: set up for LEN */
      if (m >= 258 && n >= 10)
      {
        UPDATE
        r = zl_inflate_fast(c->lbits, c->dbits, c->ltree, c->dtree, s, z);
        LOAD
        if (r != Z_OK)
        {
          c->mode = r == Z_STREAM_END ? WASH : BADCODE;
          break;
        }
      }
      c->sub.code.need = c->lbits;
      c->sub.code.tree = c->ltree;
      c->mode = LEN;
    case LEN:           /* i: get length/literal/eob next */
      j = c->sub.code.need;
      NEEDBITS(j)
      t = c->sub.code.tree + ((uInt)b & inflate_mask[j]);
      DUMPBITS(t->bits)
      e = (uInt)(t->exop);
      if (e == 0)               /* literal */
      {
        c->sub.lit = t->base;
        c->mode = LIT;
        break;
      }
      if (e & 16)               /* length */
      {
        c->sub.copy.get = e & 15;
        c->len = t->base;
        c->mode = LENEXT;
        break;
      }
      if ((e & 64) == 0)        /* next table */
      {
        c->sub.code.need = e;
        c->sub.code.tree = t->next;
        break;
      }
      if (e & 32)               /* end of block */
      {
        c->mode = WASH;
        break;
      }
      c->mode = BADCODE;        /* invalid code */
      z->msg = zg_str(ZG_MSG_LIT_CODE);
      r = Z_DATA_ERROR;
      LEAVE
    case LENEXT:        /* i: getting length extra (have base) */
      j = c->sub.copy.get;
      NEEDBITS(j)
      c->len += (uInt)b & inflate_mask[j];
      DUMPBITS(j)
      c->sub.code.need = c->dbits;
      c->sub.code.tree = c->dtree;
      c->mode = DIST;
    case DIST:          /* i: get distance next */
      j = c->sub.code.need;
      NEEDBITS(j)
      t = c->sub.code.tree + ((uInt)b & inflate_mask[j]);
      DUMPBITS(t->bits)
      e = (uInt)(t->exop);
      if (e & 16)               /* distance */
      {
        c->sub.copy.get = e & 15;
        c->sub.copy.dist = t->base;
        c->mode = DISTEXT;
        break;
      }
      if ((e & 64) == 0)        /* next table */
      {
        c->sub.code.need = e;
        c->sub.code.tree = t->next;
        break;
      }
      c->mode = BADCODE;        /* invalid code */
      z->msg = zg_str(ZG_MSG_DIST_CODE);
      r = Z_DATA_ERROR;
      LEAVE
    case DISTEXT:       /* i: getting distance extra */
      j = c->sub.copy.get;
      NEEDBITS(j)
      c->sub.copy.dist += (uInt)b & inflate_mask[j];
      DUMPBITS(j)
      c->mode = COPY;
    case COPY:          /* o: copying bytes in window, waiting for space */
      if (c->sub.copy.dist > (uInt)(s->end - s->window))
      {                 /* Chiron: see zl_wild */
        zl_wild++;
        c->mode = BADCODE;
        z->msg = zg_str(ZG_MSG_DIST_CODE);
        r = Z_DATA_ERROR;
        LEAVE
      }
      f = (uInt)(q - s->window) < c->sub.copy.dist ?
          s->end - (c->sub.copy.dist - (q - s->window)) :
          q - c->sub.copy.dist;
      while (c->len)
      {
        NEEDOUT
        OUTBYTE(*f++)
        if (f == s->end)
          f = s->window;
        c->len--;
      }
      c->mode = START;
      break;
    case LIT:           /* o: got literal, waiting for output space */
      NEEDOUT
      OUTBYTE(c->sub.lit)
      c->mode = START;
      break;
    case WASH:          /* o: got eob, possibly more output */
      FLUSH
      if (s->read != s->write)
        LEAVE
      c->mode = END;
    case END:
      r = Z_STREAM_END;
      LEAVE
    case BADCODE:       /* x: got error */
      r = Z_DATA_ERROR;
      LEAVE
    default:
      r = Z_STREAM_ERROR;
      LEAVE
  }
}


void zl_inflate_codes_free(inflate_codes_statef *c, z_stream *z)
{
  ZFREE(z, c);
}



// ==== infutil.c ====


/* copy as much as possible from the sliding window to the output area */
int zl_inflate_flush(inflate_blocks_statef *s, z_stream *z, int r)
{
  uInt n;
  Bytef *p;
  Bytef *q;

  /* local copies of source and destination pointers */
  p = z->next_out;
  q = s->read;

  /* compute number of bytes to copy as far as end of window */
  n = (uInt)((q <= s->write ? s->write : s->end) - q);
  if (n > z->avail_out) n = z->avail_out;
  if (n && r == Z_BUF_ERROR) r = Z_OK;

  /* update counters */
  z->avail_out -= n;
  z->total_out += n;

  /* update check information */
  if (s->checkfn != Z_NULL)
    z->adler = s->check = (*s->checkfn)(s->check, q, n);

  /* copy as far as end of window */
  zmemcpy(p, q, n);
  p += n;
  q += n;

  /* see if more to copy at beginning of window */
  if (q == s->end)
  {
    /* wrap pointers */
    q = s->window;
    if (s->write == s->end)
      s->write = s->window;

    /* compute bytes to copy */
    n = (uInt)(s->write - q);
    if (n > z->avail_out) n = z->avail_out;
    if (n && r == Z_BUF_ERROR) r = Z_OK;

    /* update counters */
    z->avail_out -= n;
    z->total_out += n;

    /* update check information */
    if (s->checkfn != Z_NULL)
      z->adler = s->check = (*s->checkfn)(s->check, q, n);

    /* copy */
    zmemcpy(p, q, n);
    p += n;
    q += n;
  }

  /* update pointers */
  z->next_out = p;
  s->read = q;

  /* done */
  return r;
}



// ==== inffast.c ====
#define base more.Base
#define next more.Next
#define exop word.what.Exop
#define bits word.what.Bits

/* macros for bit input with no checking and for returning unused bytes */
#define GRABBITS(j) {while(k<(j)){b|=((uLong)NEXTBYTE)<<k;k+=8;}}
#define UNGRAB {n+=(c=k>>3);p-=c;k&=7;}

/* Called with number of bytes left to write in window at least 258
   (the maximum string length) and number of input bytes available
   at least ten.  The ten bytes are six bytes for the longest length/
   distance pair plus four bytes for overloading the bit buffer. */

int zl_inflate_fast(uInt bl, uInt bd, inflate_huft *tl, inflate_huft *td, inflate_blocks_statef *s, z_stream *z)
{
  inflate_huft *t;      /* temporary pointer */
  uInt e;               /* extra bits or operation */
  uLong b;              /* bit buffer */
  uInt k;               /* bits in bit buffer */
  Bytef *p;             /* input data pointer */
  uInt n;               /* bytes available there */
  Bytef *q;             /* output window write pointer */
  uInt m;               /* bytes to end of window or read pointer */
  uInt ml;              /* mask for literal/length tree */
  uInt md;              /* mask for distance tree */
  uInt c;               /* bytes to copy */
  uInt d;               /* distance back to copy from */
  Bytef *r;             /* copy source pointer */

  /* load input, output, bit values */
  LOAD

  /* initialize masks */
  ml = inflate_mask[bl];
  md = inflate_mask[bd];

  /* do until not enough input or output space for fast loop */
  do {                          /* assume called with m >= 258 && n >= 10 */
    /* get literal/length code */
    GRABBITS(20)                /* max bits for literal/length code */
    if ((e = (t = tl + ((uInt)b & ml))->exop) == 0)
    {
      DUMPBITS(t->bits)
      *q++ = (Byte)t->base;
      m--;
      continue;
    }
    do {
      DUMPBITS(t->bits)
      if (e & 16)
      {
        /* get extra bits for length */
        e &= 15;
        c = t->base + ((uInt)b & inflate_mask[e]);
        DUMPBITS(e)

        /* decode distance base of block to copy */
        GRABBITS(15);           /* max bits for distance code */
        e = (t = td + ((uInt)b & md))->exop;
        do {
          DUMPBITS(t->bits)
          if (e & 16)
          {
            /* get extra bits to add to distance base */
            e &= 15;
            GRABBITS(e)         /* get extra bits (up to 13) */
            d = t->base + ((uInt)b & inflate_mask[e]);
            DUMPBITS(e)
            if (c == 0 || d > (uInt)(s->end - s->window))
            {                   /* Chiron: see zl_wild */
              zl_wild++;
              z->msg = zg_str(c == 0 ? ZG_MSG_LIT_CODE : ZG_MSG_DIST_CODE);
              UNGRAB
              UPDATE
              return Z_DATA_ERROR;
            }

            /* do the copy */
            m -= c;
            if ((uInt)(q - s->window) >= d)     /* offset before dest */
            {                                   /*  just copy */
              r = q - d;
              *q++ = *r++;  c--;        /* minimum count is three, */
              *q++ = *r++;  c--;        /*  so unroll loop a little */
            }
            else                        /* else offset after destination */
            {
              e = d - (uInt)(q - s->window); /* bytes from offset to end */
              r = s->end - e;           /* pointer to offset */
              if (c > e)                /* if source crosses, */
              {
                c -= e;                 /* copy to end of window */
                do {
                  *q++ = *r++;
                } while (--e);
                r = s->window;          /* copy rest from start of window */
              }
            }
            do {                        /* copy all or what's left */
              *q++ = *r++;
            } while (--c);
            break;
          }
          else if ((e & 64) == 0)
            e = (t = t->next + ((uInt)b & inflate_mask[e]))->exop;
          else
          {
            z->msg = zg_str(ZG_MSG_DIST_CODE);
            UNGRAB
            UPDATE
            return Z_DATA_ERROR;
          }
        } while (1);
        break;
      }
      if ((e & 64) == 0)
      {
        if ((e = (t = t->next + ((uInt)b & inflate_mask[e]))->exop) == 0)
        {
          DUMPBITS(t->bits)
          *q++ = (Byte)t->base;
          m--;
          break;
        }
      }
      else if (e & 32)
      {
        UNGRAB
        UPDATE
        return Z_STREAM_END;
      }
      else
      {
        z->msg = zg_str(ZG_MSG_LIT_CODE);
        UNGRAB
        UPDATE
        return Z_DATA_ERROR;
      }
    } while (1);
  } while (m >= 258 && n >= 10);

  /* not enough input or output--restore pointers and return */
  UNGRAB
  UPDATE
  return Z_OK;
}



// ==== zutil.c's allocators ====

// 0x640a50 and 0x640a70: the CRT's calloc and free (0x646ed0, 0x644ef2). Hooked in uilife2.c's early module (listed
// before this one, so the sweep's pool chains in front of them) and checked there against spies on calloc and free;
// the game's calls run the original in shadow mode.
void *zl_zcalloc(void *opaque, unsigned items, unsigned size) {
  return ((void *(*)(size_t, size_t))game_at(0x646ed0))(items, size);
}
void zl_zcfree(void *opaque, void *ptr) { ((void (*)(void *))game_at(0x644ef2))(ptr); }

#ifndef ZL_HARNESS

// ==== Chiron: hooks and the sweep ====
//
// The game calls zlib only through the network library's compress and uncompress (jacknet_lib.c, 0x634280 and
// 0x634330), and those only in a network game. The library allocates on the game's heap, so in shadow mode the
// game's calls run the original (counted). Each function's entry runs the original while the original is running
// (its own calls between zlib's functions, and calls through the addresses it stores) and Chiron's code in a check
// or a sweep, so whichever side a run starts on, it stays on.
//
// The sweep (chained from jacknet_lib's, chaining nethandler's) runs whole made-up streams through the API (deflate
// and inflate sessions of init, many calls with random chunks of input and output room and random flush modes, now
// and then a reset, then end; inflate on the original's packings, now and then spoilt or cut short), once with the
// original's code and once with Chiron's, from the same start: the same pool (a bump allocator in a static block,
// standing in for zalloc and zfree, with failures injected; a stream with no allocator gets the default zcalloc and
// zcfree, whose game entries go to the same pool while the sweep runs), the same stream, output buffer and game
// globals (the computed tables either fresh or already built). After every call it compares the answer and a hash
// of the pool, the stream, the output, the allocation log and the globals. Every internal function is reached
// only through these sessions. huft_build's two unset bytes per table entry (see the top) are zeroed in both runs
// before hashing, in the pool's huft tables and in fixed_mem. An inflate session whose input makes huft_build read
// past its values (zl_stale_reads), or makes the original read or write outside its window (zl_wild), is left out:
// the original reads its own stack or wild memory there and may fault, so Chiron's code runs first, and the
// original only if Chiron's run met neither. adler32 and bi_reverse, which
// are pure, are also compared directly.
//
// deflate with an 8-bit window (smaller than MIN_LOOKAHEAD) reads and writes outside its buffers, in the original
// as here; the game always asks for 15, and the sweep asks for 9 instead of 8. Inflate's two wild cases (zl_wild)
// are stopped here; the sweep inflates spoilt streams with a 15-bit window, where no distance can pass the window,
// and others with one no narrower than the packing's, so only the fixed block's codes 286 and 287 are left out.

extern struct hook_module zlib_module;
#define ZLM (&zlib_module)

#define ZL_PASS(ret, name, params, args)            \
  static ret(*orig_##name) params;                  \
  static struct hook_stats stats_##name = {#name};  \
  static ret shadow_##name params {                 \
    if (hooks_nested) return orig_##name args;      \
    if (shadow_bypass()) return name args;          \
    stats_##name.calls++;                           \
    shadow_tick(ZLM);                               \
    hooks_nested++;                                 \
    ret r_ = orig_##name args;                      \
    hooks_nested--;                                 \
    return r_;                                      \
  }
#define ZL_PASS_V(name, params, args)               \
  static void(*orig_##name) params;                 \
  static struct hook_stats stats_##name = {#name};  \
  static void shadow_##name params {                \
    if (hooks_nested) { orig_##name args; return; } \
    if (shadow_bypass()) { name args; return; }     \
    stats_##name.calls++;                           \
    shadow_tick(ZLM);                               \
    hooks_nested++;                                 \
    orig_##name args;                               \
    hooks_nested--;                                 \
  }

ZL_PASS(int, zl_deflateInit_, (z_stream *strm, int level, const char *version, int stream_size),
        (strm, level, version, stream_size))
ZL_PASS(int, zl_deflateInit2_,
        (z_stream *strm, int level, int method, int windowBits, int memLevel, int strategy, const char *version,
         int stream_size),
        (strm, level, method, windowBits, memLevel, strategy, version, stream_size))
ZL_PASS(int, zl_deflateReset, (z_stream *strm), (strm))
ZL_PASS(int, zl_deflate, (z_stream *strm, int flush), (strm, flush))
ZL_PASS_V(zl_putShortMSB, (deflate_state *s, uInt b), (s, b))
ZL_PASS_V(zl_flush_pending, (z_stream *strm), (strm))
ZL_PASS(int, zl_deflateEnd, (z_stream *strm), (strm))
ZL_PASS_V(zl_lm_init, (deflate_state *s), (s))
ZL_PASS(int, zl_deflate_stored, (deflate_state *s, int flush), (s, flush))
ZL_PASS_V(zl_fill_window, (deflate_state *s), (s))
ZL_PASS(int, zl_read_buf, (z_stream *strm, charf *buf, unsigned size), (strm, buf, size))
ZL_PASS(int, zl_deflate_fast, (deflate_state *s, int flush), (s, flush))
ZL_PASS(uInt, zl_longest_match, (deflate_state *s, IPos cur_match), (s, cur_match))
ZL_PASS(int, zl_deflate_slow, (deflate_state *s, int flush), (s, flush))
ZL_PASS(int, zl_inflateReset, (z_stream *z), (z))
ZL_PASS(int, zl_inflateEnd, (z_stream *z), (z))
ZL_PASS(int, zl_inflateInit2_, (z_stream *z, int w, const char *version, int stream_size), (z, w, version, stream_size))
ZL_PASS(int, zl_inflateInit_, (z_stream *z, const char *version, int stream_size), (z, version, stream_size))
ZL_PASS(int, zl_inflate, (z_stream *z, int f), (z, f))
ZL_PASS(uLong, zl_adler32, (uLong adler, const Bytef *buf, uInt len), (adler, buf, len))
ZL_PASS_V(zl_tr_init, (deflate_state *s), (s))
ZL_PASS_V(zl_tr_static_init, (void), ())
ZL_PASS_V(zl_init_block, (deflate_state *s), (s))
ZL_PASS_V(zl_gen_codes, (ct_data *tree, int max_code, ushf *bl_count), (tree, max_code, bl_count))
ZL_PASS_V(zl_tr_stored_block, (deflate_state *s, charf *buf, ulg stored_len, int eof), (s, buf, stored_len, eof))
ZL_PASS_V(zl_tr_align, (deflate_state *s), (s))
ZL_PASS(ulg, zl_tr_flush_block, (deflate_state *s, charf *buf, ulg stored_len, int eof), (s, buf, stored_len, eof))
ZL_PASS_V(zl_build_tree, (deflate_state *s, tree_desc *desc), (s, desc))
ZL_PASS_V(zl_pqdownheap, (deflate_state *s, ct_data *tree, int k), (s, tree, k))
ZL_PASS_V(zl_gen_bitlen, (deflate_state *s, tree_desc *desc), (s, desc))
ZL_PASS(int, zl_build_bl_tree, (deflate_state *s), (s))
ZL_PASS_V(zl_scan_tree, (deflate_state *s, ct_data *tree, int max_code), (s, tree, max_code))
ZL_PASS_V(zl_send_all_trees, (deflate_state *s, int lcodes, int dcodes, int blcodes), (s, lcodes, dcodes, blcodes))
ZL_PASS_V(zl_send_tree, (deflate_state *s, ct_data *tree, int max_code), (s, tree, max_code))
ZL_PASS(int, zl_tr_tally, (deflate_state *s, unsigned dist, unsigned lc), (s, dist, lc))
ZL_PASS_V(zl_compress_block, (deflate_state *s, ct_data *ltree, ct_data *dtree), (s, ltree, dtree))
ZL_PASS_V(zl_set_data_type, (deflate_state *s), (s))
ZL_PASS(unsigned, zl_bi_reverse, (unsigned code, int len), (code, len))
ZL_PASS_V(zl_bi_flush, (deflate_state *s), (s))
ZL_PASS_V(zl_bi_windup, (deflate_state *s), (s))
ZL_PASS_V(zl_copy_block, (deflate_state *s, charf *buf, unsigned len, int header), (s, buf, len, header))
ZL_PASS_V(zl_inflate_blocks_reset, (inflate_blocks_statef *s, z_stream *z, uLongf *c), (s, z, c))
ZL_PASS(inflate_blocks_statef *, zl_inflate_blocks_new, (z_stream *z, check_func c, uInt w), (z, c, w))
ZL_PASS(int, zl_inflate_blocks, (inflate_blocks_statef *s, z_stream *z, int r), (s, z, r))
ZL_PASS(int, zl_inflate_blocks_free, (inflate_blocks_statef *s, z_stream *z, uLongf *c), (s, z, c))
ZL_PASS(int, zl_inflate_trees_bits, (uIntf *c, uIntf *bb, inflate_huft **tb, z_stream *z), (c, bb, tb, z))
ZL_PASS(int, zl_huft_build,
        (uIntf *b, uInt n, uInt s, uIntf *d, uIntf *e, inflate_huft **t, uIntf *m, z_stream *zs),
        (b, n, s, d, e, t, m, zs))
ZL_PASS(int, zl_inflate_trees_dynamic,
        (uInt nl, uInt nd, uIntf *c, uIntf *bl, uIntf *bd, inflate_huft **tl, inflate_huft **td, z_stream *z),
        (nl, nd, c, bl, bd, tl, td, z))
ZL_PASS(int, zl_inflate_trees_fixed, (uIntf *bl, uIntf *bd, inflate_huft **tl, inflate_huft **td), (bl, bd, tl, td))
ZL_PASS(voidpf, zl_falloc, (voidpf q, uInt n, uInt s), (q, n, s))
ZL_PASS(int, zl_inflate_trees_free, (inflate_huft *t, z_stream *z), (t, z))
ZL_PASS(inflate_codes_statef *, zl_inflate_codes_new,
        (uInt bl, uInt bd, inflate_huft *tl, inflate_huft *td, z_stream *z), (bl, bd, tl, td, z))
ZL_PASS(int, zl_inflate_codes, (inflate_blocks_statef *s, z_stream *z, int r), (s, z, r))
ZL_PASS_V(zl_inflate_codes_free, (inflate_codes_statef *c, z_stream *z), (c, z))
ZL_PASS(int, zl_inflate_flush, (inflate_blocks_statef *s, z_stream *z, int r), (s, z, r))
ZL_PASS(int, zl_inflate_fast,
        (uInt bl, uInt bd, inflate_huft *tl, inflate_huft *td, inflate_blocks_statef *s, z_stream *z),
        (bl, bd, tl, td, s, z))

// ---- The sweep's pool ----

enum { ZP_SIZE = 0x68000, ZP_LOG = 256, ZS_STEPS = 160, ZS_IN = 0x4000, ZS_OUT = 0x5000 };
static uint8_t zp[ZP_SIZE] __attribute__((aligned(16)));
static uint32_t zp_used, zp_allocs, zp_fail_at, zp_events, zp_fill;
static struct { uint32_t off, n, size; } zp_log[ZP_LOG];
static int zp_nlog, zl_sweep_on, zp_zero;

static uint32_t zl_mix(uint32_t h, uint32_t v) {
  h ^= v;
  h *= 0x01000193u;
  return h ^ (h >> 15);
}
static void *zp_alloc(void *opaque, unsigned items, unsigned size) {
  zp_allocs++;
  zp_events = zl_mix(zl_mix(zl_mix(zp_events, 0xa1), items), size);
  if (zp_fail_at && zp_allocs == zp_fail_at) return NULL;
  uint32_t n = items * size;
  if (n > ZP_SIZE || zp_used + n > ZP_SIZE) return NULL;
  void *p = zp + zp_used;
  if (zp_nlog < ZP_LOG) zp_log[zp_nlog].off = zp_used, zp_log[zp_nlog].n = n, zp_log[zp_nlog].size = size, zp_nlog++;
  if (zp_zero) memset(p, 0, n);  // as calloc (zcalloc), or as an allocator that leaves the block as it was
  zp_used += (n + 15) & ~15u;
  return p;
}
static void zp_free(void *opaque, void *p) {
  zp_events = zl_mix(zl_mix(zp_events, 0xf3), p ? (uint32_t)((uint8_t *)p - zp) : 0xffffffffu);
}

// The default allocators' entries while the sweep runs (shadow mode only).
static void *(*orig_m_zcalloc)(void *, unsigned, unsigned);
static struct hook_stats stats_m_zcalloc = {"(zlib mock zcalloc)"};
static void *shadow_m_zcalloc(void *o, unsigned items, unsigned size) {
  return zl_sweep_on ? zp_alloc(o, items, size) : orig_m_zcalloc(o, items, size);
}
static void (*orig_m_zcfree)(void *, void *);
static struct hook_stats stats_m_zcfree = {"(zlib mock zcfree)"};
static void shadow_m_zcfree(void *o, void *p) {
  if (zl_sweep_on) zp_free(o, p);
  else orig_m_zcfree(o, p);
}

// ---- Sessions ----

static z_stream zs_strm;
static uint8_t zs_in[ZS_IN], zs_out[ZS_OUT], zs_packed[ZS_OUT];
static uint32_t zs_in_len, zs_packed_len;
static uint8_t zs_g0[ZG_GLOBALS_END - ZG_LENGTH_CODE], zs_built[ZG_GLOBALS_END - ZG_LENGTH_CODE];
static int zs_have_built;
static int32_t zs_ret[2][ZS_STEPS];
static uint32_t zs_hash[2][ZS_STEPS];
static int zs_n[2];
static uint32_t zs_seed;
static int zs_rand(int n) {
  zs_seed = zs_seed * 1103515245u + 12345u;
  return n > 0 ? (int)((zs_seed >> 16) % (unsigned)n) : 0;
}

static void zs_normalise(void) {
  for (int i = 0; i < zp_nlog; i++)
    if (zp_log[i].size == 8)
      for (uint32_t k = 8; k + 8 <= zp_log[i].n; k += 8) zp[zp_log[i].off + k + 2] = zp[zp_log[i].off + k + 3] = 0;
  uint8_t *fm = game_at(ZG_FIXED_MEM);
  for (int k = 0; k < (ZG_FIXED_BD - ZG_FIXED_MEM); k += 8) fm[k + 2] = fm[k + 3] = 0;
}
static uint32_t zs_words(uint32_t h, const void *p, size_t n) {
  const uint32_t *w = p;
  for (size_t i = 0; i < n / 4; i++) h = zl_mix(h, w[i]);
  return h;
}
static uint32_t zs_state(void) {
  zs_normalise();
  uint32_t h = zs_words(0x811c9dc5u, zp, zp_used);
  h = zs_words(h, &zs_strm, sizeof zs_strm);
  h = zs_words(h, zs_out, sizeof zs_out);
  h = zs_words(h, game_at(ZG_LENGTH_CODE), sizeof zs_g0);
  return zl_mix(zl_mix(h, zp_events), zp_used);
}

struct zs_params {
  int inflate, level, method, wbits, mem, strategy, version_bad, size_bad, init1, default_alloc, nozero;
  uint32_t fail_at, seed;
};

// Each call through one side's API: the original's with the original's code all the way down.
#define ZS_CALL(side, ret, name, ...) \
  ((side) ? zl_##name(__VA_ARGS__) : (hooks_nested++, ret = orig_zl_##name(__VA_ARGS__), hooks_nested--, ret))

static void zs_start(const struct zs_params *p) {
  zs_seed = p->seed;
  memset(zp, (int)(zp_fill & 0xff), ZP_SIZE);
  zp_used = zp_allocs = zp_events = 0, zp_nlog = 0, zp_fail_at = p->fail_at, zp_zero = !p->nozero;
  memcpy(game_at(ZG_LENGTH_CODE), zs_g0, sizeof zs_g0);
  memset(zs_out, 0xcc, sizeof zs_out);
  memset(&zs_strm, 0, sizeof zs_strm);
  zs_strm.opaque = (void *)0x1234;
  if (!(p->default_alloc & 1)) zs_strm.zalloc = zp_alloc;
  if (!(p->default_alloc & 2)) zs_strm.zfree = zp_free;
}
#define ZS_STEP(side, r)                                    \
  do {                                                      \
    if (zs_n[side] < ZS_STEPS) {                            \
      zs_ret[side][zs_n[side]] = (r);                       \
      zs_hash[side][zs_n[side]] = zs_state();               \
      zs_n[side]++;                                         \
    }                                                       \
  } while (0)

static void check_zl_deflate(int side, const struct zs_params *p) {
  int t;
  zs_start(p);
  zs_n[side] = 0;
  char ver[8] = "1.0.2";
  if (p->version_bad) ver[0] = '2';
  int size = p->size_bad ? 0x34 : 0x38;
  int r = p->init1 ? ZS_CALL(side, t, deflateInit_, &zs_strm, p->level, ver, size)
                   : ZS_CALL(side, t, deflateInit2_, &zs_strm, p->level, p->method, p->wbits, p->mem, p->strategy, ver,
                             size);
  ZS_STEP(side, r);
  if (r != Z_OK) return;
  uint32_t in_at = 0, out_at = 0;
  while (zs_n[side] < ZS_STEPS - 2) {
    uint32_t give = zs_rand(4) ? (uint32_t)zs_rand(1 + zs_rand(4) * 1500) : 0;
    if (in_at + give > zs_in_len) give = zs_in_len - in_at;
    uint32_t room = (uint32_t)(zs_rand(3) ? 1 + zs_rand(zs_rand(2) ? 64 : 3000) : zs_rand(3));
    if (out_at + room > ZS_OUT) room = ZS_OUT - out_at;
    zs_strm.next_in = zs_rand(50) || give ? zs_in + in_at : NULL;
    zs_strm.avail_in = give;
    zs_strm.next_out = zs_rand(100) ? zs_out + out_at : NULL;
    zs_strm.avail_out = room;
    int flush = in_at + give >= zs_in_len ? (zs_rand(4) ? Z_FINISH : zs_rand(5)) : (zs_rand(6) ? 0 : zs_rand(5));
    r = ZS_CALL(side, t, deflate, &zs_strm, flush);
    if (zs_strm.next_in) in_at = (uint32_t)(zs_strm.next_in - zs_in);
    if (zs_strm.next_out) out_at = (uint32_t)(zs_strm.next_out - zs_out);
    ZS_STEP(side, r);
    if (r == Z_STREAM_END || (r < 0 && zs_rand(3) == 0)) break;
    if (r == Z_OK && zs_rand(60) == 0) {
      r = ZS_CALL(side, t, deflateReset, &zs_strm);
      ZS_STEP(side, r);
      in_at = out_at = 0;
    }
  }
  r = ZS_CALL(side, t, deflateEnd, &zs_strm);
  ZS_STEP(side, r);
}

static void check_zl_inflate(int side, const struct zs_params *p) {
  int t;
  zs_start(p);
  zs_n[side] = 0;
  char ver[8] = "1.0.2";
  if (p->version_bad) ver[0] = '0';
  int size = p->size_bad ? 0x30 : 0x38;
  int r = p->init1 ? ZS_CALL(side, t, inflateInit_, &zs_strm, ver, size)
                   : ZS_CALL(side, t, inflateInit2_, &zs_strm, p->wbits, ver, size);
  ZS_STEP(side, r);
  if (r != Z_OK) return;
  uint32_t in_at = 0, out_at = 0;
  while (zs_n[side] < ZS_STEPS - 2) {
    uint32_t give = (uint32_t)(zs_rand(3) ? zs_rand(1 + zs_rand(3) * 200) : zs_rand(3000));
    if (in_at + give > zs_packed_len) give = zs_packed_len - in_at;
    uint32_t room = (uint32_t)(zs_rand(3) ? 1 + zs_rand(zs_rand(2) ? 64 : 4000) : zs_rand(3));
    if (out_at + room > ZS_OUT) room = ZS_OUT - out_at;
    zs_strm.next_in = zs_rand(300) ? zs_packed + in_at : NULL;
    zs_strm.avail_in = give;
    zs_strm.next_out = zs_out + out_at;
    zs_strm.avail_out = room;
    int flush = zs_rand(2) ? 0 : zs_rand(5);
    r = ZS_CALL(side, t, inflate, &zs_strm, flush);
    if (zs_strm.next_in) in_at = (uint32_t)(zs_strm.next_in - zs_packed);
    out_at = (uint32_t)(zs_strm.next_out - zs_out);
    ZS_STEP(side, r);
    if (r == Z_STREAM_END || r == Z_DATA_ERROR || (r == Z_BUF_ERROR && in_at >= zs_packed_len && zs_rand(3) == 0))
      break;
    if (zs_rand(150) == 0) {
      r = ZS_CALL(side, t, inflateReset, &zs_strm);
      ZS_STEP(side, r);
      in_at = out_at = 0;
    }
  }
  r = ZS_CALL(side, t, inflateEnd, &zs_strm);
  ZS_STEP(side, r);
}

static void zs_compare(const struct zs_params *p) {
  int m = zs_n[0] < zs_n[1] ? zs_n[0] : zs_n[1];
  int at = -1;
  for (int i = 0; i < m && at < 0; i++)
    if (zs_ret[0][i] != zs_ret[1][i] || zs_hash[0][i] != zs_hash[1][i]) at = i;
  if (at < 0 && zs_n[0] != zs_n[1]) at = m;
  if (at < 0) return;
  hooks_mismatch(p->inflate ? &stats_zl_inflate : &stats_zl_deflate,
                 "(sweep: %s %u bytes, level %d method %d wbits %d mem %d strategy %d init%s%s%s alloc %d fail %u) "
                 "call %d of %d: answer %d%s, original %d of %d calls",
                 p->inflate ? "inflate" : "deflate", p->inflate ? zs_packed_len : zs_in_len, p->level, p->method,
                 p->wbits, p->mem, p->strategy, p->init1 ? "_" : "2_", p->version_bad ? " bad version" : "",
                 p->size_bad ? " bad size" : "", p->default_alloc, p->fail_at, at, zs_n[1],
                 at < zs_n[1] ? zs_ret[1][at] : 0, at < m && zs_hash[0][at] != zs_hash[1][at] ? " (memory differs)" : "",
                 at < zs_n[0] ? zs_ret[0][at] : 0, zs_n[0]);
}

static void zs_input(uint32_t n) {
  int kind = zs_rand(6), alpha = 1 + zs_rand(255);
  for (uint32_t i = 0; i < n; i++) {
    switch (kind) {
    case 0: zs_in[i] = (uint8_t)zs_rand(256); break;
    case 1: zs_in[i] = (uint8_t)('a' + zs_rand(alpha % 26 + 1)); break;
    case 2: zs_in[i] = (uint8_t)(i % (1 + alpha)); break;
    case 3: zs_in[i] = i > 64 && zs_rand(4) ? zs_in[i - 1 - zs_rand(64)] : (uint8_t)zs_rand(256); break;
    case 4: zs_in[i] = 0; break;
    default: zs_in[i] = i > 300 && zs_rand(8) ? zs_in[i - 1 - zs_rand((int)i - 1)] : (uint8_t)zs_rand(alpha); break;
    }
  }
}

// The globals a session starts from: fresh (so both runs compute the tables) or as a run left them.
static void zs_pick_globals(void) {
  if (zs_have_built && zs_rand(2)) memcpy(zs_g0, zs_built, sizeof zs_g0);
  else memset(zs_g0, 0, sizeof zs_g0);
}
static void zs_keep_globals(void) {
  zs_normalise();
  memcpy(zs_built, game_at(ZG_LENGTH_CODE), sizeof zs_built);
  zs_have_built = 1;
}

// One deflate session and one inflate session on the original's packing of the same input.
static void zs_round(void) {
  struct zs_params p = {0};
  zs_in_len = (uint32_t)(zs_rand(4) ? zs_rand(zs_rand(3) ? 1500 : ZS_IN) : zs_rand(40));
  zs_input(zs_in_len);
  // The pool's bytes before an allocation: 2 now and then, which an allocator that does not zero leaves in the
  // state's data_type (Z_UNKNOWN), the only way to reach set_data_type (zcalloc's zeros never do).
  zp_fill = (uint32_t)(zs_rand(3) ? zs_rand(256) : 2);
  // Deflate: mostly valid parameters, with smaller windows and hashes more often (they are cheaper).
  p.level = zs_rand(12) - 1;
  p.method = zs_rand(40) ? 8 : zs_rand(10);
  p.wbits = zs_rand(30) ? 9 + zs_rand(zs_rand(4) ? 4 : 7) : zs_rand(20) - 16;
  if (zs_rand(8) == 0) p.wbits = -(9 + zs_rand(7));
  if (p.wbits == 8 || p.wbits == -8) p.wbits += p.wbits > 0 ? 1 : -1;
  p.mem = zs_rand(30) ? 1 + zs_rand(zs_rand(4) ? 6 : 9) : zs_rand(12);
  p.strategy = zs_rand(30) ? zs_rand(3) : zs_rand(5) - 1;
  p.version_bad = zs_rand(60) == 0, p.size_bad = zs_rand(60) == 0, p.init1 = zs_rand(10) == 0;
  p.default_alloc = zs_rand(6) ? 0 : 1 + zs_rand(3);
  p.nozero = zs_rand(3) == 0;
  p.fail_at = zs_rand(15) ? 0 : 1 + (uint32_t)zs_rand(5);
  p.seed = (uint32_t)zs_rand(0x7fffffff);
  zs_pick_globals();
  check_zl_deflate(1, &p);
  check_zl_deflate(0, &p);
  zs_compare(&p);
  zs_keep_globals();

  // A whole stream packed by the original, now and then raw, spoilt or cut short.
  struct zs_params q = {0};
  q.inflate = 1;
  int wb = 9 + zs_rand(7);
  {
    int t;
    uint32_t seed = zs_seed;  // zs_start sets the seed to q's, still 0 here: keep the sweep's own sequence going
    zs_start(&q);
    zs_seed = seed;
    zs_strm.zalloc = zp_alloc, zs_strm.zfree = zp_free;
    zp_fail_at = 0;
    (void)ZS_CALL(0, t, deflateInit2_, &zs_strm, zs_rand(10), 8, wb, 1 + zs_rand(9), zs_rand(3), game_at(ZG_VERSION), 0x38);
    zs_strm.next_in = zs_in, zs_strm.avail_in = zs_in_len, zs_strm.next_out = zs_packed, zs_strm.avail_out = ZS_OUT;
    (void)ZS_CALL(0, t, deflate, &zs_strm, Z_FINISH);
    zs_packed_len = zs_strm.total_out;
    (void)ZS_CALL(0, t, deflateEnd, &zs_strm);
  }
  int flips = zs_rand(3) ? 0 : 1 + zs_rand(6);
  // A window narrower than 15 only for an unspoilt stream packed no wider (see the top), or one init refuses.
  q.wbits = zs_rand(20) ? (flips || zs_rand(6) ? 15 : wb + zs_rand(16 - wb)) : zs_rand(2) ? 4 + zs_rand(4) : 16 + zs_rand(3);
  if (zs_rand(8) == 0 && zs_packed_len > 2) {
    q.wbits = -q.wbits;
    memmove(zs_packed, zs_packed + 2, zs_packed_len - 2), zs_packed_len -= 2;
  }
  for (int i = 0; i < flips && zs_packed_len; i++) zs_packed[zs_rand((int)zs_packed_len)] ^= (uint8_t)(1 << zs_rand(8));
  if (zs_rand(6) == 0 && zs_packed_len) zs_packed_len = (uint32_t)zs_rand((int)zs_packed_len);
  q.version_bad = zs_rand(60) == 0, q.size_bad = zs_rand(60) == 0, q.init1 = zs_rand(3) == 0;
  q.default_alloc = zs_rand(6) ? 0 : 1 + zs_rand(3);
  q.nozero = zs_rand(3) == 0;
  q.fail_at = zs_rand(15) ? 0 : 1 + (uint32_t)zs_rand(4);
  q.seed = (uint32_t)zs_rand(0x7fffffff);
  zs_pick_globals();
  zl_stale_reads = zl_wild = 0;
  check_zl_inflate(1, &q);
  if (zl_stale_reads || zl_wild) return;  // the original would read its stack or outside its window (see above)
  check_zl_inflate(0, &q);
  zs_compare(&q);
  zs_keep_globals();
}

// The pure ones, directly.
static void check_zl_adler32(void) {
  for (int i = 0; i < 6; i++) {
    uint32_t len = (uint32_t)(zs_rand(4) ? zs_rand(ZS_IN) : zs_rand(20));
    uint32_t a = zs_rand(3) ? 1 : (uint32_t)zs_rand(0x10000) | (uint32_t)zs_rand(0x10000) << 16;
    const Bytef *buf = zs_rand(20) ? zs_in : NULL;
    hooks_nested++;
    uLong want = orig_zl_adler32(a, buf, len);
    hooks_nested--;
    uLong got = zl_adler32(a, buf, len);
    if (got != want)
      hooks_mismatch(&stats_zl_adler32, "(sweep: adler32 0x%x, %u bytes%s) 0x%x, original 0x%x", a, len,
                     buf ? "" : ", no buffer", got, want);
  }
}
static void check_zl_bi_reverse(void) {
  for (int i = 0; i < 16; i++) {
    unsigned code = (unsigned)zs_rand(0x10000);
    int len = 1 + zs_rand(15);
    hooks_nested++;
    unsigned want = orig_zl_bi_reverse(code, len);
    hooks_nested--;
    unsigned got = zl_bi_reverse(code, len);
    if (got != want) hooks_mismatch(&stats_zl_bi_reverse, "(sweep: bi_reverse 0x%x, %d) 0x%x, original 0x%x", code, len, got, want);
  }
}

static void zlib_sweep(void) {
  if (!orig_zl_deflate || hooks_mode != HOOKS_SHADOW) return;
  static uint8_t keep[ZG_GLOBALS_END - ZG_LENGTH_CODE];
  memcpy(keep, game_at(ZG_LENGTH_CODE), sizeof keep);
  int sweeping = hooks_sweeping;
  hooks_sweeping = 1, zl_sweep_on = 1;
  zs_seed = (uint32_t)*game_turn * 2654435761u + 0x5a17u;
  for (int round = 0; round < 10; round++) zs_round();
  check_zl_adler32();
  check_zl_bi_reverse();
  zl_sweep_on = 0, hooks_sweeping = sweeping;
  memcpy(game_at(ZG_LENGTH_CODE), keep, sizeof keep);
}

#define ZL_MOCK(addr, id, ...)                                                                              \
  {addr, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), (void *)shadow_m_##id, \
   (void *)shadow_m_##id, (void **)&orig_m_##id, &stats_m_##id, 1}
static const struct hook zlib_hooks[] = {
  HOOK(0x63cf00, zl_deflateInit_, 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c),
  HOOK(0x63cf30, zl_deflateInit2_, 0x8b, 0x44, 0x24, 0x1c, 0x53),
  HOOK(0x63d120, zl_deflateReset, 0x8b, 0x44, 0x24, 0x04, 0x33, 0xc9),
  HOOK(0x63d1a0, zl_deflate, 0x53, 0x8b, 0x5c, 0x24, 0x08),
  HOOK(0x63d420, zl_putShortMSB, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
  HOOK(0x63d450, zl_flush_pending, 0x8b, 0x44, 0x24, 0x04, 0x56),
  HOOK(0x63d4d0, zl_deflateEnd, 0x56, 0x8b, 0x74, 0x24, 0x08),
  HOOK(0x63d560, zl_lm_init, 0x8b, 0x54, 0x24, 0x04, 0x53),
  HOOK(0x63d600, zl_deflate_stored, 0x55, 0x8b, 0x6c, 0x24, 0x0c),
  HOOK(0x63d6f0, zl_fill_window, 0x53, 0x8b, 0x5c, 0x24, 0x08),
  HOOK(0x63d820, zl_read_buf, 0x8b, 0x4c, 0x24, 0x0c, 0x53),
  HOOK(0x63d8a0, zl_deflate_fast, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x10),
  HOOK(0x63dad0, zl_longest_match, 0x83, 0xec, 0x14, 0x53, 0x55),
  HOOK(0x63dc40, zl_deflate_slow, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x10),
  HOOK(0x63df40, zl_inflateReset, 0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2),
  HOOK(0x63df90, zl_inflateEnd, 0x56, 0x8b, 0x74, 0x24, 0x08),
  HOOK(0x63dfe0, zl_inflateInit2_, 0x8b, 0x44, 0x24, 0x0c, 0x56),
  HOOK(0x63e0f0, zl_inflateInit_, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),
  HOOK(0x63e110, zl_inflate, 0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x10),
  HOOK(0x640a80, zl_adler32, 0x56, 0x8b, 0x74, 0x24, 0x0c),
  HOOK_CALL(0x640bb0, zl_tr_init, 0xe8, 0x7b, 0x00, 0x00, 0x00),
  HOOK(0x640c30, zl_tr_static_init, 0xa1, 0x00, 0xf4, 0x9b, 0x00),
  HOOK(0x640e50, zl_init_block, 0x8b, 0x54, 0x24, 0x04, 0x56),
  HOOK(0x640ec0, zl_gen_codes, 0x8b, 0x54, 0x24, 0x0c, 0x83, 0xec, 0x20),
  HOOK(0x640f40, zl_tr_stored_block, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x88, 0xb4, 0x16, 0x00, 0x00),
  HOOK(0x641000, zl_tr_align, 0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c),
  HOOK(0x641280, zl_tr_flush_block, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x14),
  HOOK(0x6414b0, zl_build_tree, 0x83, 0xec, 0x08, 0x8b, 0x44, 0x24, 0x10),
  HOOK(0x6416f0, zl_pqdownheap, 0x8b, 0x44, 0x24, 0x04, 0x53),
  HOOK(0x6417d0, zl_gen_bitlen, 0x83, 0xec, 0x1c, 0x8b, 0x44, 0x24, 0x24),
  HOOK(0x641a00, zl_build_bl_tree, 0x56, 0x8b, 0x74, 0x24, 0x08),
  HOOK(0x641a70, zl_scan_tree, 0x51, 0x8b, 0x44, 0x24, 0x0c),
  HOOK(0x641b60, zl_send_all_trees, 0x53, 0x55, 0x8b, 0x44, 0x24, 0x10),
  HOOK(0x641dd0, zl_send_tree, 0x83, 0xec, 0x08, 0x8b, 0x44, 0x24, 0x10),
  HOOK(0x642350, zl_tr_tally, 0x8b, 0x44, 0x24, 0x04, 0x53),
  HOOK(0x642480, zl_compress_block, 0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x08),
  HOOK(0x6428c0, zl_set_data_type, 0x53, 0x8b, 0x5c, 0x24, 0x08),
  HOOK(0x642940, zl_bi_reverse, 0x8b, 0x54, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04),
  HOOK(0x642960, zl_bi_flush, 0x8b, 0x44, 0x24, 0x04, 0x53),
  HOOK(0x6429f0, zl_bi_windup, 0x8b, 0x44, 0x24, 0x04, 0x53),
  HOOK(0x642a70, zl_copy_block, 0x56, 0x8b, 0x74, 0x24, 0x08),
  HOOK(0x642b10, zl_inflate_blocks_reset, 0x56, 0x8b, 0x74, 0x24, 0x08),
  HOOK(0x642bb0, zl_inflate_blocks_new, 0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10),
  HOOK(0x642c20, zl_inflate_blocks, 0x83, 0xec, 0x30, 0x8b, 0x44, 0x24, 0x38),
  HOOK(0x643950, zl_inflate_blocks_free, 0x8b, 0x44, 0x24, 0x0c, 0x56),
  HOOK(0x643990, zl_inflate_trees_bits, 0x8b, 0x44, 0x24, 0x08, 0x56),
  HOOK(0x6439f0, zl_huft_build, 0x81, 0xec, 0x78, 0x05, 0x00, 0x00),
  HOOK(0x643eb0, zl_inflate_trees_dynamic, 0x8b, 0x44, 0x24, 0x10, 0x53),
  HOOK(0x643fa0, zl_inflate_trees_fixed, 0xa1, 0xa8, 0x04, 0x9c, 0x00),
  HOOK(0x6440e0, zl_falloc, 0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08),
  HOOK(0x644100, zl_inflate_trees_free, 0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0),
  HOOK(0x644140, zl_inflate_codes_new, 0x8b, 0x44, 0x24, 0x14, 0x6a, 0x1c),
  HOOK(0x644180, zl_inflate_codes, 0x83, 0xec, 0x10, 0x53, 0x55),
  HOOK(0x644910, zl_inflate_codes_free, 0x8b, 0x44, 0x24, 0x04, 0x50),
  HOOK(0x644930, zl_inflate_flush, 0x51, 0x53, 0x8b, 0x5c, 0x24, 0x0c),
  HOOK(0x644a70, zl_inflate_fast, 0x83, 0xec, 0x14, 0x8b, 0x4c, 0x24, 0x28),
  // The sweep's pool behind the default allocators (shadow mode only).
  ZL_MOCK(0x640a50, zcalloc, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08),
  ZL_MOCK(0x640a70, zcfree, 0x8b, 0x44, 0x24, 0x08, 0x50),
};

// Chained from jacknet_lib's sweep, and chaining nethandler's in turn.
extern struct hook_module nethandler_module;
struct hook_module zlib_module = {"zlib", zlib_hooks, HOOK_COUNT(zlib_hooks), zlib_sweep, &nethandler_module, -1};

#endif  // ZL_HARNESS
