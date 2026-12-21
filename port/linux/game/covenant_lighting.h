#ifndef COVENANT_LIGHTING_H
#define COVENANT_LIGHTING_H
#include <stdint.h>

void covenant_lighting_update(void);
void covenant_lighting_forget(void);
void covenant_lighting_frame_end(void);
void covenant_lighting_window_begin(void);
void covenant_lighting_submitted(int32_t light_index, int32_t rasterizer_index);
int covenant_lighting_selected(int32_t rasterizer_index);

float covenant_lighting_radius(int32_t light_index, int32_t object_index, float radius);

float covenant_lighting_scale(const char *name);
void covenant_lighting_color(int32_t object_index, int32_t definition_index, real_rgb_color *color);

int covenant_lighting_owns(int32_t light_index, int32_t object_index);

#endif
