// The Model (model.c): the game's front end to the Caviar voxel engine, which holds a unit's 3-D parts and draws them.
#pragma once

#include <stdint.h>

struct game_buffer;

#define MODEL_THIS __attribute__((thiscall))

void *MODEL_THIS model_ctor(void *m);
int MODEL_THIS model_reset(void *m);
void MODEL_THIS model_close(void *m);
int MODEL_THIS model_add(void *m, const void *data, int frame);
int MODEL_THIS model_add_tex(void *m, const void *data, const void *table, int frame);
int MODEL_THIS model_add_at(void *m, const void *data, const float *offset, int frame);
int MODEL_THIS model_add_at_tex(void *m, const void *data, const void *table, const float *offset, int frame);
void MODEL_THIS model_view(void *m, const float *pos, const float *mat);
void MODEL_THIS model_light(void *m, float a, float b, float c);
void MODEL_THIS model_scale(void *m, uint32_t bits);
float MODEL_THIS model_get_scaling(void *m);
int MODEL_THIS model_set_mode(void *m, const void *data);
void MODEL_THIS model_flush(void *m, int keep);
int MODEL_THIS model_draw(void *m, struct game_buffer *buf, int x, int y, int flags);
int MODEL_THIS model_draw_special(void *m, struct game_buffer *buf, int x, int y, int colour, const uint8_t *table, int flags);
int MODEL_THIS model_draw_unavailable(void *m, struct game_buffer *buf, int x, int y, int colour, int flags);
void model_part_colours(void *state, int part);
int32_t *MODEL_THIS caviar_data_ctor(int32_t *d);
int MODEL_THIS caviar_data_init(int32_t *d, const char *path);
void MODEL_THIS caviar_data_close(int32_t *d);
int labels_init(void);
void model_static_init_1(void);
void model_static_init_2(void);
