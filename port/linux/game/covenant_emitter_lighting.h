#ifndef COVENANT_EMITTER_LIGHTING_H
#define COVENANT_EMITTER_LIGHTING_H
#include <stdint.h>

int covenant_emitter_lighting_enabled(void);
void covenant_emitter_lighting_update(void);
void covenant_emitter_lighting_frame_end(void);
void covenant_emitter_lighting_forget(void);
void covenant_emitter_lighting_window_begin(void);
void covenant_emitter_lighting_submitted(int32_t light, int32_t rasterizer);
int covenant_emitter_lighting_selected(int32_t rasterizer);
int covenant_emitter_lighting_vehicle_occlusion(int32_t light);
int32_t covenant_emitter_lighting_occlusion_ignore(int32_t light);
float covenant_emitter_lighting_radius(int32_t light, float radius);

/* Returns 0 for no mask, 1 for the AR screen, 2 for exposed needles. */
int covenant_emitter_lighting_cone(int32_t rasterizer, float axis[3], float origin[3], float *radius);

#endif
