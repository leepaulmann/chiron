// The game's FLIC player (flic.c).
#pragma once

#include <stdint.h>

#include "game.h"

struct game_flic {
    uint8_t key;                 // 0x0: the colour that shows the background in transparent mode
    uint8_t pad_1[3];
    struct game_buffer back;     // 0x4: the background under the movie, saved when it is loaded
    int32_t rect[4];             // 0x58c: what the last frame changed (left, top, right, bottom)
    int32_t width, height;       // 0x59c
    int32_t offset;              // 0x5a4: added to every pixel (as a byte)
    struct game_buffer *target;  // 0x5a8
    int32_t x, y;                // 0x5ac: where the movie goes in the target
    uint32_t flags;              // 0x5b4: 1 loaded, 2 transparent
    void *file;                  // 0x5b8: the open file (the C runtime's FILE)
    struct palette palette;      // 0x5bc
    int32_t frame;               // 0xa10: frames drawn since the start (or the ring frame)
    uint8_t header[0x80];        // 0xa14: the file's header
    uint8_t pad_a94[0x20];
    uint8_t chunk[16];           // 0xab4: the header of the frame being drawn
    uint8_t first[16], second[16];  // 0xac4: the first two frames' headers
};
_Static_assert(sizeof(struct game_flic) == 0xae4, "layout of the game's FLIC player");
GAME_AT(struct game_flic, back, 0x4);
GAME_AT(struct game_flic, rect, 0x58c);
GAME_AT(struct game_flic, offset, 0x5a4);
GAME_AT(struct game_flic, file, 0x5b8);
GAME_AT(struct game_flic, palette, 0x5bc);
GAME_AT(struct game_flic, frame, 0xa10);
GAME_AT(struct game_flic, header, 0xa14);
GAME_AT(struct game_flic, chunk, 0xab4);
GAME_AT(struct game_flic, first, 0xac4);

void *__attribute__((thiscall)) flic_ctor(struct game_flic *f);
void __attribute__((thiscall)) flic_dtor(struct game_flic *f);
int __attribute__((thiscall)) flic_load(struct game_flic *f, struct game_buffer *target, const char *name, int x, int y,
                                        int transparent);
int __attribute__((thiscall)) flic_frame(struct game_flic *f, int x, int y);
int __attribute__((thiscall)) flic_rewind(struct game_flic *f);
void __attribute__((thiscall)) flic_chunk(struct game_flic *f, const uint8_t *head);
void __attribute__((thiscall)) flic_brun(struct game_flic *f);
void __attribute__((thiscall)) flic_copy(struct game_flic *f);
void __attribute__((thiscall)) flic_delta(struct game_flic *f);
void __attribute__((thiscall)) flic_brun_keyed(struct game_flic *f);
void __attribute__((thiscall)) flic_copy_keyed(struct game_flic *f);
void __attribute__((thiscall)) flic_delta_keyed(struct game_flic *f);
