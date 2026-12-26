/* Bounded, render-only collision visibility for plasma lights. */
#ifndef PLASMA_OCCLUSION_H
#define PLASMA_OCCLUSION_H
#include <stdint.h>
#ifdef HALO_CONSOLE_NO_LIGHT_EFFECTS
/* (a console draws no Light effects: halo_port_features.h) */
struct plasma_occlusion_uniforms { int enabled; };
static __inline void plasma_occlusion_model_initialize(uint32_t program, struct plasma_occlusion_uniforms *uniforms) { (void)program; uniforms->enabled = -1; }
static __inline void plasma_occlusion_bind_model(struct plasma_occlusion_uniforms *uniforms) { (void)uniforms; }
#else
void plasma_occlusion_reset(void);
void plasma_occlusion_window(void);
void plasma_occlusion_submit(int32_t light, int32_t rasterizer_index);
void plasma_occlusion_model_slot(int32_t rasterizer_index, short slot);
void *plasma_occlusion_texture(int32_t rasterizer_index, int specular);
void *plasma_occlusion_model_texture(int slot, float transform[4]);
uint32_t plasma_occlusion_view_serial(void);
/* Owned by the linked program; locations cannot outlive or alias its GL name. */
struct plasma_occlusion_uniforms
{
	int enabled, transform[2];
	unsigned int known;
	float last_transform[2][4], last_enabled[2];
};
void plasma_occlusion_model_initialize(uint32_t program, struct plasma_occlusion_uniforms *uniforms);
void plasma_occlusion_bind_model(struct plasma_occlusion_uniforms *uniforms);
float plasma_occlusion_specular_scale(int32_t rasterizer_index);
#endif
#endif
