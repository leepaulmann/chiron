// The game's FLIC player: an Autodesk FLC file played a frame at a time into a part of a Buffer. The game builds one for each
// leader portrait and talking animation of the comm window (diplopop.c), the end-turn button's movie (maininterface.c), the
// Monuments sheet, the planetfall pods (events.c), the satellite report and the set-up screen. Reimplemented from terranx.exe
// 2.0's disassembly; OpenSMACX names the class Flic (GPL-3.0-or-later).
//
// The object (0xae4 bytes) holds a key colour, a Buffer of its own (the background the movie is drawn over, saved from the
// target when the file is loaded), the rectangle the last frame changed, the movie's size, a colour offset added to every pixel,
// the target Buffer and place, flags (1 loaded, 2 drawn with the key colour transparent), the open file, a Palette, the frame
// number, the file's 128-byte header and the headers of the frame being drawn and of the first two frames.
//
// Of the file's chunks only four are drawn: DELTA_FLC (7), BLACK (13), BYTE_RUN (15) and FLI_COPY (16); the colour chunks are
// skipped, so the movie is drawn in whatever palette the target has. In transparent mode a pixel of the key colour (after the
// offset is added) is taken from the saved background instead, and BLACK puts the background back when the key is not 0.
//
// Like a screen (see CLAUDE.md), the class is one module with no shadow checks: it reads files and takes memory from the game's
// heap, so the same code runs in on and shadow mode, and it is checked by scenes (`host flic_play`, scene.c, drives a player
// frame by frame and hashes what each frame leaves). What the original does that is kept: the file's chunk dispatch reads a
// frame's sub-chunk header into 8 bytes of which it fills 6 (only a nested 0xf1fa type would read the rest; here they are 0);
// the distance to a chunk's end is taken as its absolute value, so a decoder that overran its chunk seeks further on, not back;
// a prefix chunk (anything but 0xf1fa where a frame should be) is skipped by its size less 6, though 16 bytes of it were read;
// the transparent DELTA_FLC writes, for a word run whose low byte alone is the key colour, the high byte low and the
// background's high byte high (and the mirror image when only the high byte is the key); the plain DELTA_FLC's "last byte"
// opcode sets the changed rectangle's right edge to the movie's width, the transparent one does not; the transparent BYTE_RUN
// takes a line buffer from the heap when the colour offset is set and never uses it.
//
// Functions no code calls are toolrec.c's, checked by its sweep: a frame drawn with the transparent flag set for the one call
// (0x62a120), a frame skipped (0x62a210), a seek to frame n (0x62a2c0), the background copied back (0x62b780), and the BLACK
// chunk on its own (0x62ab10, 0x62b600; the dispatch has them inline).
#include <stdlib.h>
#include <string.h>

#include "../ui/ui.h"
#include "buffer.h"
#include "bufimg.h"
#include "bufobj.h"
#include "flic.h"
#include "game.h"
#include "palette.h"

enum {
    FLIC_LOADED = 1, FLIC_TRANSPARENT = 2,
    FLC_MAGIC = 0xaf12, FRAME_TYPE = 0xf1fa,
    CHUNK_DELTA = 7, CHUNK_BLACK = 13, CHUNK_BRUN = 15, CHUNK_COPY = 16,
    ERR_NOT_LOADED = 7, ERR_NO_TARGET = 0x10, ERR_NO_FILE = 6, ERR_NOT_FLC = 0x18,
    S_READ_BINARY = 0x697470,  // "rb"
};

static void *file_of(struct game_flic *f) { return f->file; }
static void rd(struct game_flic *f, void *p, size_t size, size_t n) { game_fread(p, size, n, file_of(f)); }
static void seek(struct game_flic *f, long off, int origin) { game_fseek(file_of(f), off, origin); }
static uint16_t word_at(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static int32_t dword_at(const uint8_t *p) { int32_t v; memcpy(&v, p, 4); return v; }
static int frames_of(struct game_flic *f) { return word_at(f->header + 6); }
static long frame1_of(struct game_flic *f) { return dword_at(f->header + 0x50); }
static long frame2_of(struct game_flic *f) { return dword_at(f->header + 0x54); }
static int stride(struct game_buffer *b) { return b->pitch; }
static uint8_t *at_xy(struct game_flic *f) { return (uint8_t *)(intptr_t)buffer_get_data_2(f->target, f->x, f->y); }
static uint8_t *back_data(struct game_flic *f) { return (uint8_t *)(intptr_t)buffer_get_data(&f->back); }
static void whole_rect(struct game_flic *f) {
    f->rect[0] = f->x, f->rect[1] = f->y, f->rect[2] = f->x + f->width, f->rect[3] = f->y + f->height;
}

// The fields the destructor and load clear, and the file closed.
static void reset(struct game_flic *f) {
    void *file = f->file;
    f->x = 0, f->y = 0, f->flags = 0, f->frame = 0, f->target = NULL, f->key = 0, f->offset = 0, f->width = 0, f->height = 0;
    if (file) {
        game_fclose(file);
        f->file = NULL;
    }
}

void *UI_THIS flic_ctor(struct game_flic *f) {
    buffer_ctor(&f->back);
    palette_ctor(&f->palette);
    f->x = 0, f->y = 0, f->flags = 0, f->file = NULL, f->frame = 0, f->target = NULL, f->key = 0, f->offset = 0;
    f->width = 0, f->height = 0;
    return f;
}

void UI_THIS flic_dtor(struct game_flic *f) { reset(f); }

// Opens a movie to be drawn into a Buffer at (x, y): 0, or 0x10 with no name, 6 when the file cannot be opened, 0x18 when it is
// not an FLC file. The background under it is saved into the player's own Buffer.
int UI_THIS flic_load(struct game_flic *f, struct game_buffer *target, const char *name, int x, int y, int transparent) {
    reset(f);
    if (!name) return ERR_NO_TARGET;
    palette_init(&f->palette);
    f->x = x, f->y = y, f->target = target;
    f->file = game_env_open(name, game_at(S_READ_BINARY));
    if (!f->file) return ERR_NO_FILE;
    rd(f, f->header, 0x80, 1);
    if (word_at(f->header + 4) != FLC_MAGIC) {
        game_fclose(f->file);
        f->file = NULL;
        return ERR_NOT_FLC;
    }
    f->width = word_at(f->header + 8), f->height = word_at(f->header + 0xa);
    f->flags |= FLIC_LOADED;
    seek(f, frame1_of(f), 0);
    rd(f, f->first, 16, 1);
    seek(f, frame2_of(f), 0);
    rd(f, f->second, 16, 1);
    memcpy(f->chunk, f->first, 16);
    seek(f, frame1_of(f), 0);
    buffer_init(&f->back, f->width, f->height, 0, NULL);
    buffer_sync_to_palette(&f->back, *game_palette_now);
    buffer_copy_full(target, &f->back, f->x, f->y, 0, 0, f->width, f->height);
    if (transparent) f->flags |= FLIC_TRANSPARENT;
    return 0;
}

// ---- The chunk decoders ---------------------------------------------------------------------------------------------

// A line buffer for the colour offset (the target's pitch), or NULL with no offset; *fail when the heap had none.
static uint8_t *line_buffer(struct game_flic *f, int *fail) {
    *fail = 0;
    if (!f->offset) return NULL;
    uint8_t *p = game_mem_get((size_t)stride(f->target));
    if (!p) *fail = 1;
    return p;
}

// BYTE_RUN into the target: each line a packet count (ignored) and packets of a signed count, a run of one byte when positive,
// that many literal bytes when not.
void UI_THIS flic_brun(struct game_flic *f) {
    uint8_t *row = at_xy(f);
    int fail;
    uint8_t *line = line_buffer(f, &fail);
    if (fail) return;
    whole_rect(f);
    for (int y = 0; y < f->height; y++) {
        uint8_t *p = row, count = 0, value = 0;
        int left = f->width;
        rd(f, &count, 1, 1);  // the packet count
        while (left > 0) {
            rd(f, &count, 1, 1);
            if ((int8_t)count > 0) {
                rd(f, &value, 1, 1);
                if (f->offset) value += (uint8_t)f->offset;
                memset(p, value, count);
            } else {
                count = (uint8_t)abs((int8_t)count);
                if (!f->offset) {
                    rd(f, p, 1, count);
                } else {
                    rd(f, line, 1, count);
                    for (int i = 0; i < count; i++) p[i] = (uint8_t)(line[i] + f->offset);
                }
            }
            left -= count, p += count;
        }
        row += stride(f->target);
    }
    if (line) game_free(line);
}

// FLI_COPY into the target: the movie's pixels, a line at a time.
void UI_THIS flic_copy(struct game_flic *f) {
    int fail;
    uint8_t *line = line_buffer(f, &fail);
    if (fail) return;
    whole_rect(f);
    uint8_t *row = at_xy(f);
    for (int y = 0; y < f->height; y++) {
        if (!f->offset) {
            rd(f, row, 1, (size_t)f->width);
        } else {
            rd(f, line, 1, (size_t)f->width);
            for (int i = 0; i < f->width; i++) row[i] = (uint8_t)(line[i] + f->offset);
        }
        row += stride(f->target);
    }
    if (line) game_free(line);
}

// What a DELTA_FLC frame changed: the first packet's start nearest the left, the furthest any line's packets reached, and the
// first and last lines' rows. The original keeps them in unsigned compares that start from -1 and 0.
struct delta_box {
    uint32_t min_x, max_x;
    int32_t min_y, max_y;
};
static void delta_rect(struct game_flic *f, const struct delta_box *b) {
    f->rect[0] = f->x + (int32_t)b->min_x, f->rect[1] = f->y + b->min_y;
    f->rect[2] = f->x + (int32_t)b->max_x + 1, f->rect[3] = f->y + b->max_y + 1;
}
static int32_t row_of(struct game_flic *f, uint8_t *p) {
    return (int32_t)(p - at_xy(f)) / stride(f->target);
}

// DELTA_FLC into the target: a count of lines, each opened by words that skip lines (0xc000 set), set the line's last byte
// (0x8000) or give its packet count; a packet is a column skip and a signed count of words, literal when positive, one word
// repeated when negative.
void UI_THIS flic_delta(struct game_flic *f) {
    int fail;
    uint8_t *line = line_buffer(f, &fail);
    if (fail) return;
    uint8_t *row = at_xy(f);
    uint16_t lines = 0, op = 0, word = 0;
    uint8_t skip = 0, count = 0;
    rd(f, &lines, 2, 1);
    struct delta_box box = {0xffffffffu, 0, -1, 0};
    for (int l = 0; l < lines; l++) {
        for (;;) {
            rd(f, &op, 2, 1);
            if ((op & 0xc000) != 0xc000) break;
            row += abs((int16_t)op) * stride(f->target);
        }
        if (l == 0) box.min_y = row_of(f, row);
        if (l == lines - 1) box.max_y = row_of(f, row);
        if (op & 0x8000) {
            box.max_x = (uint32_t)f->width;
            row[f->width - 1] = (uint8_t)(op + f->offset);
            rd(f, &op, 2, 1);
        }
        uint8_t *p = row;
        for (int k = 0; k < op; k++) {
            rd(f, &skip, 1, 1);
            p += skip;
            if (k == 0 && (uint32_t)(p - row) < box.min_x) box.min_x = (uint32_t)(p - row);
            rd(f, &count, 1, 1);
            if ((int8_t)count > 0) {
                if (!f->offset) {
                    rd(f, p, 2, count);
                } else {
                    rd(f, line, 2, count);
                    for (int i = 0; i < count * 2; i++) p[i] = (uint8_t)(line[i] + f->offset);
                }
                p += count * 2;
            } else if ((int8_t)count < 0) {
                rd(f, &word, 2, 1);
                count = (uint8_t)abs((int8_t)count);
                uint8_t lo = (uint8_t)(word + f->offset), hi = (uint8_t)((word >> 8) + f->offset);
                for (int i = 0; i < count; i++, p += 2) p[0] = lo, p[1] = hi;
            }
        }
        if ((uint32_t)(p - row) > box.max_x) box.max_x = (uint32_t)(p - row);
        row += stride(f->target);
    }
    if (line) game_free(line);
    delta_rect(f, &box);
}

// The transparent decoders: a pixel of the key colour (after the offset) shows the saved background.
static uint8_t keyed(struct game_flic *f, uint8_t v) { return (uint8_t)(v + f->offset); }

void UI_THIS flic_brun_keyed(struct game_flic *f) {
    int fail;
    uint8_t *unused = line_buffer(f, &fail);
    if (fail) return;
    whole_rect(f);
    uint8_t *row = at_xy(f), *back_row = back_data(f);
    for (int y = 0; y < f->height; y++) {
        uint8_t *p = row, *b = back_row, count = 0, value = 0;
        int left = f->width;
        rd(f, &count, 1, 1);
        while (left > 0) {
            rd(f, &count, 1, 1);
            if ((int8_t)count > 0) {
                rd(f, &value, 1, 1);
                value = keyed(f, value);
                if (value == f->key) memcpy(p, b, count);
                else memset(p, value, count);
                p += count, b += count;
            } else {
                count = (uint8_t)abs((int8_t)count);
                for (int i = 0; i < count; i++, p++, b++) {
                    rd(f, &value, 1, 1);
                    value = keyed(f, value);
                    *p = value == f->key ? *b : value;
                }
            }
            left -= count;
        }
        row += stride(f->target);
        back_row += stride(&f->back);
    }
    if (unused) game_free(unused);
}

void UI_THIS flic_copy_keyed(struct game_flic *f) {
    whole_rect(f);
    uint8_t *p = at_xy(f), *b = back_data(f), value = 0;
    for (int y = 0; y < f->height; y++) {
        for (int x = 0; x < f->width; x++, p++, b++) {
            rd(f, &value, 1, 1);
            value = keyed(f, value);
            *p = value == f->key ? *b : value;
        }
        p += stride(f->target) - f->width;
        b += stride(&f->back) - f->width;
    }
}

void UI_THIS flic_delta_keyed(struct game_flic *f) {
    uint8_t *row = at_xy(f), *back_row = back_data(f);
    uint16_t lines = 0, op = 0, word = 0;
    uint8_t skip = 0, count = 0, value = 0;
    rd(f, &lines, 2, 1);
    struct delta_box box = {0xffffffffu, 0, -1, 0};
    for (int l = 0; l < lines; l++) {
        for (;;) {
            rd(f, &op, 2, 1);
            if ((op & 0xc000) != 0xc000) break;
            int n = abs((int16_t)op);
            row += n * stride(f->target), back_row += n * stride(&f->back);
        }
        if (l == 0) box.min_y = row_of(f, row);
        if (l == lines - 1) box.max_y = row_of(f, row);
        if (op & 0x8000) {
            uint8_t v = keyed(f, (uint8_t)op);
            row[f->width - 1] = v == f->key ? back_row[f->width - 1] : v;
            rd(f, &op, 2, 1);
        }
        uint8_t *p = row, *b = back_row;
        for (int k = 0; k < op; k++) {
            rd(f, &skip, 1, 1);
            p += skip, b += skip;
            if (k == 0 && (uint32_t)(p - row) < box.min_x) box.min_x = (uint32_t)(p - row);
            rd(f, &count, 1, 1);
            if ((int8_t)count > 0) {
                int n = (uint8_t)(count << 1);
                for (int i = 0; i < n; i++, p++, b++) {
                    rd(f, &value, 1, 1);
                    value = keyed(f, value);
                    *p = value == f->key ? *b : value;
                }
            } else if ((int8_t)count < 0) {
                rd(f, &word, 2, 1);
                count = (uint8_t)abs((int8_t)count);
                uint8_t lo = (uint8_t)(word + f->offset), hi = (uint8_t)((word >> 8) + f->offset);
                if (lo != f->key && hi != f->key) {
                    for (int i = 0; i < count; i++, p += 2, b += 2) p[0] = lo, p[1] = hi;
                } else if (lo != f->key) {  // the high byte is the key: the original writes the background's low byte low
                    for (int i = 0; i < count; i++, p += 2, b += 2) p[0] = b[0], p[1] = lo;
                } else if (hi != f->key) {  // the low byte is the key: the high byte goes low, the background's high byte high
                    for (int i = 0; i < count; i++, p += 2, b += 2) p[0] = hi, p[1] = b[1];
                } else {
                    for (int i = 0; i < count; i++, p += 2, b += 2) memcpy(p, b, 2);
                }
            }
        }
        if ((uint32_t)(p - row) > box.max_x) box.max_x = (uint32_t)(p - row);
        row += stride(f->target);
        back_row += stride(&f->back);
    }
    delta_rect(f, &box);
}

// ---- Frames -----------------------------------------------------------------------------------------------------------

// One chunk (by its 6-byte header) or a whole frame (a 16-byte header of type 0xf1fa, whose sub-chunks are read and drawn in
// turn). The file is left at the chunk's end.
void UI_THIS flic_chunk(struct game_flic *f, const uint8_t *head) {
    if (word_at(head + 4) == FRAME_TYPE) {
        int n = word_at(head + 6);
        for (; n > 0; n--) {
            uint8_t sub[8] = {0};
            rd(f, sub, 6, 1);
            flic_chunk(f, sub);
        }
        return;
    }
    int32_t size = dword_at(head);
    long end = game_ftell(file_of(f)) + size - 6;
    int type = word_at(head + 4);
    if (f->flags & FLIC_TRANSPARENT) {
        switch (type) {
        case CHUNK_DELTA: flic_delta_keyed(f); break;
        case CHUNK_BRUN: flic_brun_keyed(f); break;
        case CHUNK_BLACK:
            whole_rect(f);
            if (f->key) buffer_copy_full(&f->back, f->target, 0, 0, f->x, f->y, f->width, f->height);
            break;
        case CHUNK_COPY: flic_copy_keyed(f); break;
        default: seek(f, size - 6, 1); break;
        }
    } else {
        switch (type) {
        case CHUNK_DELTA: flic_delta(f); break;
        case CHUNK_BRUN: flic_brun(f); break;
        case CHUNK_BLACK:
            whole_rect(f);
            buffer_fill(f->target, f->x, f->y, f->width, f->height, 0);
            break;
        case CHUNK_COPY: flic_copy(f); break;
        default: seek(f, size - 6, 1); break;
        }
    }
    long left = labs(end - game_ftell(file_of(f)));
    if (left) seek(f, left, 1);
}

// The next frame, drawn at (x, y): after the last the file goes back to the second frame (the ring frame takes the first's
// place). 7 before a movie is loaded, 0x10 when the target has no pixels.
int UI_THIS flic_frame(struct game_flic *f, int x, int y) {
    if (!(f->flags & FLIC_LOADED)) return ERR_NOT_LOADED;
    if (!buffer_get_data(f->target)) return ERR_NO_TARGET;
    f->x = x, f->y = y;
    if (f->frame == frames_of(f)) {
        seek(f, frame2_of(f), 0);
        f->frame = 0;
    }
    rd(f, f->chunk, 16, 1);
    flic_chunk(f, f->chunk);
    f->frame++;
    return 0;
}

// Back to the first frame.
int UI_THIS flic_rewind(struct game_flic *f) {
    if (!(f->flags & FLIC_LOADED)) return ERR_NOT_LOADED;
    seek(f, frame1_of(f), 0);
    f->frame = 0;
    return 0;
}

// ---- Hooks ------------------------------------------------------------------------------------------------------------

static const struct hook flic_hooks[] = {
    UI_HOOK(0x629d60, flic_ctor, 0x6a, 0xff, 0x68, 0x2b, 0x33, 0x66, 0x00),             // push -1; push handler
    UI_HOOK(0x629df0, flic_dtor, 0x53, 0x56, 0x8b, 0xf1, 0x33, 0xdb),                    // push ebx; push esi; mov esi, ecx; xor ebx, ebx
    UI_HOOK(0x629e50, flic_load, 0x53, 0x55, 0x56, 0x8b, 0xf1, 0x33, 0xdb),              // push ebx; push ebp; push esi; mov esi, ecx; xor ebx, ebx
    UI_HOOK(0x62a070, flic_frame, 0x56, 0x8b, 0xf1, 0xf6, 0x86, 0xb4, 0x05, 0x00, 0x00, 0x01),  // push esi; mov esi, ecx; test byte [esi+0x5b4], 1
    UI_HOOK(0x62a280, flic_rewind, 0x56, 0x8b, 0xf1, 0xf6, 0x86, 0xb4, 0x05, 0x00, 0x00, 0x01),
    UI_HOOK(0x62acd0, flic_chunk, 0x83, 0xec, 0x08, 0x56, 0x57),                         // sub esp, 8; push esi; push edi
    UI_HOOK(0x62a500, flic_brun, 0x83, 0xec, 0x14, 0x53, 0x56),                          // sub esp, 0x14; push ebx; push esi
    UI_HOOK(0x62a720, flic_delta, 0x83, 0xec, 0x34, 0x53, 0x56),                         // sub esp, 0x34; push ebx; push esi
    UI_HOOK(0x62ab80, flic_copy, 0x51, 0x53, 0x56, 0x8b, 0xf1),                          // push ecx; push ebx; push esi; mov esi, ecx
    UI_HOOK(0x62af40, flic_brun_keyed, 0x83, 0xec, 0x1c, 0x56, 0x8b, 0xf1),              // sub esp, 0x1c; push esi; mov esi, ecx
    UI_HOOK(0x62b190, flic_delta_keyed, 0x83, 0xec, 0x38, 0x53, 0x55),                   // sub esp, 0x38; push ebx; push ebp
    UI_HOOK(0x62b670, flic_copy_keyed, 0x83, 0xec, 0x08, 0x53, 0x56),                    // sub esp, 8; push ebx; push esi
};

struct hook_module flic_module = {"flic", flic_hooks, UI_HOOK_COUNT(flic_hooks), NULL, NULL, -1};
