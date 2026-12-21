#ifndef AMBIENT_EMITTER_LIGHTING_H
#define AMBIENT_EMITTER_LIGHTING_H
#include <stdint.h>

/* Render samples share the existing bounded emitter pool. */
struct emitter_sample
{
	int kind;
	real strength, radius, view_gain;
	real_rgb_color color;
	real_point3d position;
	real_vector3d direction;
};
enum { EMITTER_VEHICLE = 5, EMITTER_WORLD, EMITTER_FLAME };
int ambient_emitter_lighting_enabled(void);
/* Build bounded stream samples and return only the object types worth scanning. */
uint32_t ambient_emitter_lighting_begin(void);
void ambient_emitter_lighting_forget(void);
int ambient_emitter_lighting_sample(int32_t object, int component, struct emitter_sample *sample);

#endif
