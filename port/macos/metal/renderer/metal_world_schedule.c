#include "metal_world_schedule.h"
#include <math.h>

bool metal_world_render_opaque_lighting(const struct metal_world_lighting_view *view)
{
	if (!view || !view->submit || !view->inputs)
		return false;
	const struct metal_world_lighting_inputs *inputs = view->inputs;
	if (!inputs->color || !inputs->depth_stencil || inputs->color == inputs->depth_stencil)
		return false;
	for (unsigned i = 0; i < 2; ++i)
		if (!isfinite(inputs->logical_size[i]) || inputs->logical_size[i] <= 0)
			return false;
	for (unsigned i = 0; i < 4; ++i)
		for (unsigned j = 0; j < 4; ++j)
			if (!isfinite(inputs->clip[i][j]))
				return false;

	void (*submit)(void *, enum metal_world_lighting_pass) = view->submit;
	void *scene = view->scene;
	const bool decals = view->decals;

	/* Flare queries see the baked depth. Shadows attenuate baked illumination,
	 * not dynamic lights; cutout decals set stencil before albedo consumes it. */
	submit(scene, METAL_WORLD_BAKED);
	submit(scene, METAL_WORLD_FLARE_OCCLUSION);
	submit(scene, METAL_WORLD_SHADOW_RECEIVERS);
	submit(scene, METAL_WORLD_DYNAMIC_DIFFUSE);
	if (decals)
	{
		submit(scene, METAL_WORLD_LIGHT_DECALS);
		submit(scene, METAL_WORLD_CUTOUT_DECALS);
	}
	submit(scene, METAL_WORLD_ALBEDO);
	if (view->finish_world)
	{
		if (decals)
		{
			submit(scene, METAL_WORLD_PRIMARY_DECALS);
			submit(scene, METAL_WORLD_SECONDARY_DECALS);
		}
		if (view->specular)
		{
			submit(scene, METAL_WORLD_DYNAMIC_SPECULAR);
			submit(scene, METAL_WORLD_BAKED_SPECULAR);
		}
		if (view->reflections)
		{
			submit(scene, METAL_WORLD_REFLECTION_MASK);
			submit(scene, METAL_WORLD_PLANAR_MIRROR);
			submit(scene, METAL_WORLD_REFLECTION);
		}
		submit(scene, METAL_WORLD_QUEUE_TRANSPARENT);
		submit(scene, METAL_WORLD_FOG);
	}
	return true;
}
