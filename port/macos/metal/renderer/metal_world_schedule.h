/* Native world scheduling, independent of game tags and compatibility state. */
#ifndef HALO_METAL_WORLD_SCHEDULE_H
#define HALO_METAL_WORLD_SCHEDULE_H

#include <stdbool.h>
#include <stdint.h>

enum metal_world_lighting_pass
{
	METAL_WORLD_BAKED,
	METAL_WORLD_FLARE_OCCLUSION,
	METAL_WORLD_SHADOW_RECEIVERS,
	METAL_WORLD_DYNAMIC_DIFFUSE,
	METAL_WORLD_LIGHT_DECALS,
	METAL_WORLD_CUTOUT_DECALS,
	METAL_WORLD_ALBEDO,
	METAL_WORLD_PRIMARY_DECALS,
	METAL_WORLD_SECONDARY_DECALS,
	METAL_WORLD_DYNAMIC_SPECULAR,
	METAL_WORLD_BAKED_SPECULAR,
	METAL_WORLD_REFLECTION_MASK,
	METAL_WORLD_PLANAR_MIRROR,
	METAL_WORLD_REFLECTION,
	METAL_WORLD_QUEUE_TRANSPARENT,
	METAL_WORLD_FOG,
};

/* Borrowed scene targets; Metal uses one packed depth/stencil texture.
 * The viewport is in game pixels, not necessarily attachment pixels. */
struct metal_world_lighting_inputs
{
	uint32_t color, depth_stencil;
	float logical_size[2];
	float clip[4][4];
};

struct metal_world_lighting_view
{
	const struct metal_world_lighting_inputs *inputs;
	bool decals;
	bool finish_world, specular, reflections;
	void (*submit)(void *scene, enum metal_world_lighting_pass pass);
	void *scene;
};

/* Schedule opaque lighting for one prepared view, after opaque objects and
 * optionally through specular, reflections, and opaque fog. Every submit is synchronous. The adapter
 * must finish each pass (including its compatibility draws) before returning,
 * preserving the validated scene attachments (temporary shadow targets are
 * allowed). The inputs are borrowed for this call only.
 * False rejects the view before calling submit; it is safe to run the reference
 * schedule in that case. No view pointer is retained. */
bool metal_world_render_opaque_lighting(const struct metal_world_lighting_view *view);

#endif
