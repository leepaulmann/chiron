// The EA movie library's container, threads and frame pump (eacontainer.c): the pure parts, kept apart so that a test
// can check them without the game.
#ifndef CHIRON_EACONTAINER_H
#define CHIRON_EACONTAINER_H

#include <stdint.h>

#include "hooks.h"

// What the chunk reader (0x5c9ec0) does with a chunk of the given id (its first four bytes as a little-endian word):
// 1 to 7 a video chunk of that codec type (1 TGV key frame, 2 TGV, 3 TGQ, 4 TQI, 5 to 7 MAD), or one of these.
enum {
    EAC_BAD = 0,      // not known: the reader answers -2
    EAC_HEADER = 8,   // the sound header (SCHl): the sound format parsed from its tags
    EAC_SOUND = 9,    // a sound chunk (SCDl), decoded when the stream has sound
    EAC_SKIP = 10,    // read and dropped (SCCl, SCLl)
    EAC_END = 11,     // the end of the stream (SCEl, SEND): the reader answers -1
    EAC_SEAD = 12,    // an old sound header: the default format
};
int eacontainer_chunk_kind(uint32_t id);

// The sound header's tags (0x5ca6c0), from the chunk's body: the tags up to the 0xfd marker skipped (from byte 4 on),
// then each tag after it until 0x8a: 0x81 bits per sample, 0x82 channels, 0x83 compression, 0x84 rate, each a length
// byte and that many bytes big-endian, sign-extended from 1, 2 or 3 bytes. `fmt` is the four words the player keeps:
// channels, rate, bits, compression; they are set to 1, 22050, 16, 0 first.
void eacontainer_parse_header(const uint8_t *body, int32_t fmt[4]);

// TGQ's quantizer table (the frame pump's type 3, computed inline): 64 entries from the base matrix by the frame's
// quality, in the library's 16.16 fixed point.
void eacontainer_tgq_qtable(int quality, const int32_t *base, int32_t *out);

// The frame pump's placement of a frame in the target (0x5cc940): from the player's flags, the screen's size, the
// frame's size and the parameter block's offsets and forced sizes, the drawn width and height and the left and top
// offsets (out: w, h, x, y).
void eacontainer_place(uint32_t flags, int32_t screen_w, int32_t screen_h, int32_t frame_w, int32_t frame_h,
                       const int32_t offsets[2], const int32_t forced[2], int32_t out[4]);

// How far the video is behind the sound after the pacing wait of the play loop (0x5caab0, 0x5cb220): the sound's frame
// clock less 5, less the frames shown, never below 0. Frames of TQI are skipped while it is above 2.
int32_t eacontainer_behind(int32_t clock, int32_t frames);

extern struct hook_module eacontainer_module;

#endif
