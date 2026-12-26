#ifndef MUZZLE_LIGHTING_H
#define MUZZLE_LIGHTING_H
#include <stdint.h>
#ifdef HALO_CONSOLE_NO_LIGHT_EFFECTS
/* (a console draws no Light effects: halo_port_features.h) */
static __inline void muzzle_lighting_shot(int32_t weapon_index, short trigger_index) { (void)weapon_index; (void)trigger_index; }
#else

void muzzle_lighting_shot(int32_t weapon_index, short trigger_index);
void muzzle_lighting_update(void);
void muzzle_lighting_frame_end(void);
void muzzle_lighting_forget(void);
void muzzle_lighting_window_begin(void);
void muzzle_lighting_submitted(int32_t light_index, int32_t rasterizer_index);
int muzzle_lighting_selected(int32_t rasterizer_index);
float muzzle_lighting_radius(int32_t light_index, float radius);

int muzzle_lighting_vehicle_occlusion(int32_t light);

#endif
#endif
