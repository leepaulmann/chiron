// The game's sound front end (sound.c): effects, voice lines, the faction's ambient set and its moods.
#pragma once

#include <stdint.h>

// The pure parts (tested in tests/engine_sound.c).
int sound_ramp_next(int r);
int sound_mood_slot(int id);
int sound_veh_effect(int plan, int chassis, int proto, int native, int offense, int speed, int triad, int *always);
void sound_fx_file(char *out, const char *prefix, const char *name, const char *ext);

void sound_wave_it(int id);
void sound_tick(void);
int sound_passover(void);
void sound_amb_tick(void);
void sound_veh_wave(void *obj);
void sound_voice_start(int faction);
void __attribute__((thiscall)) sound_fx_play_name(void *w, const char *name, int flags);
void __attribute__((thiscall)) sound_fx_init(void *fx);
int __attribute__((thiscall)) sound_fx_play(void *fx, int id);
int __attribute__((thiscall)) sound_fx_play_loc(void *fx, int id, int x, int y);
int __attribute__((thiscall)) sound_fx_stop(void *fx, int id);
int __attribute__((thiscall)) sound_fx_stop2(void *fx, int id);
int __attribute__((thiscall)) sound_fx_fade(void *fx, int id);
int __attribute__((thiscall)) sound_fx_set_volume(void *fx, int id, int v);
int __attribute__((thiscall)) sound_fx_engine_pitch(void *fx, int pitch);
int sound_ambience(int id);
void sound_ambience_veh(int veh);
void *__attribute__((thiscall)) sound_fx_bank_ctor(void *fx);

// The sound-engine call log (for scenes): while on, every call the game thread makes into the engine entry points
// the front end uses (and fopen, fclose, operator new and delete) is added to a hash, with its arguments (strings by
// content) and what it answered. `install` puts the log's entries in place (once; in shadow mode hooks_apply has
// already). The log's state is {calls, hash}.
struct sound_log {
    uint32_t calls, hash, state;
};
void sound_log_install(void);
// While set, the recorder hands the C runtime's operator new (is_new 1, args[0] the size) and delete (args[0] the
// pointer) to this function when it is not recording itself; an answer of 0 means taken (*answer is what new returns),
// -1 passes the call on. The sound engine's sweep (soundeng.c) uses it.
extern int (*sound_rec_divert)(int is_new, const uint32_t *args, uint32_t *answer);
void sound_log_start(struct sound_log *log);
void sound_log_stop(void);
// A call into the front end by number (see sound.c), logged, with the engine's questions answered no and the clock
// held at `time`; `state` is then a hash of the front end's words.
int sound_log_call(struct sound_log *log, int which, int a, int b, int c, uint32_t time);
