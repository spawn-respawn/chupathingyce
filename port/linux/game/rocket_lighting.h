#ifndef ROCKET_LIGHTING_H
#define ROCKET_LIGHTING_H
#include <stdint.h>

void rocket_lighting_update(void);
void rocket_lighting_forget(void);
void rocket_lighting_frame_end(void);
void rocket_lighting_window_begin(void);
void rocket_lighting_submitted(int32_t light_index, int32_t rasterizer_index);
int rocket_lighting_selected(int32_t rasterizer_index);

float rocket_lighting_radius(int32_t light_index, int32_t object_index, float radius);

#endif
