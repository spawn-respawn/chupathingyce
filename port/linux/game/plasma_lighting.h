#ifndef PLASMA_LIGHTING_H
#define PLASMA_LIGHTING_H
#include <stdint.h>

union real_point3d;
union real_rgb_color;
#ifdef HALO_CONSOLE_NO_LIGHT_EFFECTS
/* (a console draws no Light effects: halo_port_features.h) */
static __inline void plasma_lighting_prepare(int32_t light_index, int32_t object_index, int32_t definition_index) { (void)light_index; (void)object_index; (void)definition_index; }
static __inline float plasma_lighting_radius(int32_t light_index, int32_t object_index, float radius) { (void)light_index; (void)object_index; return radius; }
static __inline void plasma_lighting_frame_end(void) {}
static __inline void plasma_lighting_window_begin(void) {}
static __inline void plasma_lighting_submitted(int32_t light_index, int32_t rasterizer_index) { (void)light_index; (void)rasterizer_index; }
static __inline void plasma_falloff_begin(int32_t rasterizer_index) { (void)rasterizer_index; }
static __inline void plasma_falloff_specular_begin(int32_t rasterizer_index) { (void)rasterizer_index; }
static __inline void plasma_specular_begin(int32_t rasterizer_index) { (void)rasterizer_index; }
static __inline uint32_t plasma_specular_color(uint32_t material) { return material; }
static __inline void plasma_falloff_end(void) {}
static __inline void plasma_lighting_update(void) {}
static __inline void plasma_lighting_forget(void) {}
static __inline int32_t plasma_lighting_unit_light(int32_t rasterizer_index, union real_point3d const *center) { (void)center; return rasterizer_index; }
static __inline void covenant_lighting_color(int32_t object_index, int32_t definition_index, union real_rgb_color *color) { (void)object_index; (void)definition_index; (void)color; }
#else

void plasma_lighting_prepare(int32_t light_index, int32_t object_index, int32_t definition_index);
float plasma_lighting_radius(int32_t light_index, int32_t object_index, float radius);
int light_port_attachment_radius(int32_t light_index, int32_t object_index, float *radius, int restore);
int plasma_lighting_vehicle_occlusion(int32_t light_index);
void plasma_lighting_frame_end(void);
void plasma_lighting_reset(void);
void plasma_lighting_window_begin(void);
void plasma_lighting_submitted(int32_t light_index, int32_t rasterizer_index);
int plasma_lighting_selected(int32_t rasterizer_index);
int plasma_lighting_prong_cone(int32_t rasterizer, float axis[3], float origin[3], float *radius);
void plasma_falloff_begin(int32_t rasterizer_index);
void plasma_falloff_specular_begin(int32_t rasterizer_index);
void plasma_specular_begin(int32_t rasterizer_index);
uint32_t plasma_specular_color(uint32_t material);
void plasma_falloff_end(void);
void plasma_falloff_dispose(void);

/* Chupathingy's way in: object_lights.c and main.c */
void plasma_lighting_update(void);
void plasma_lighting_forget(void);
int32_t plasma_lighting_unit_light(int32_t rasterizer_index, union real_point3d const *center);
void covenant_lighting_color(int32_t object_index, int32_t definition_index, union real_rgb_color *color);

/* object_lights.c: validate the owner before refreshing an attachment. */
int light_port_refresh_attachment(int32_t light_index, int32_t object_index);
int light_port_dynamic_set(int32_t light_index, int32_t object_index, int enabled);

#endif
#endif
