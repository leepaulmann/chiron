// The twin checks of uilife.c, shared with uilife2.c: two objects built alike with the game's constructor, one taken
// apart by the original's destructor and one by ours, compared word by word (see uilife.c's header).
#pragma once

#include <stdint.h>

#include "../engine/hooks.h"

// A class: its size, the game's constructor (thiscall, `this` only, or with a most-derived flag of 1), and the words that
// hold heap blocks after construction (compared by whether they are set).
struct twin_class {
    const char *name;
    uint32_t size;
    uint32_t ctor;
    int ctor_most;  // the constructor takes a most-derived flag (pass 1)
    const uint32_t *slots;  // words that hold heap pointers (compared by whether they are set), 0-terminated
    const uint32_t *lists;  // the string lists the sweep fills with nodes, 0-terminated
    int nargs;              // or the constructor's arguments after `this`
    uint32_t args[3];
    uint32_t ctor2, ctor2_off;  // a member's constructor run after the object's (its offset)
    // What the sweep gives the new object so that its destructor has work to do: blocks filled with 0x5a (offset and
    // length; button groups, which their close clears), and Sprites given pixels (offset and count, 0x2c bytes apart).
    const uint32_t *scribble;
    const uint32_t *sprites;
};

typedef uint32_t (*twin_fn)(void *o);

int uilife_twins_room(uint32_t size);
void uilife_twin_build(const struct twin_class *c, uint8_t fill);
int uilife_twin_check(struct hook_stats *s, const struct twin_class *c, twin_fn orig, twin_fn ours, void (*after)(void *));
void *uilife_sprite_pixels(uint8_t *s);
uint8_t *uilife_twin(int which);  // twin A (0) or B (1)
