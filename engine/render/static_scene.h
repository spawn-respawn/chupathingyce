#ifndef CHUPA_STATIC_SCENE_H
#define CHUPA_STATIC_SCENE_H

#include "scene3.h"

/* Tightly packed RGBA8 levels, largest first. With <=1 level Metal generates mips. */
struct chupa_texture3 { const uint8_t *rgba; uint32_t width, height, levels; };
enum chupa_blend3 { CHUPA_SOLID, CHUPA_ALPHA, CHUPA_ADDITIVE, CHUPA_MULTIPLY,
	CHUPA_MAXIMUM, CHUPA_ALPHA_ADD, CHUPA_BLEND_COUNT };
struct chupa_surface3
{
	float fog[6]; /* RGB, start, end, maximum density */
	float motion[3]; /* UV units and radians per second */
	float reflection[7]; /* normal and grazing RGB, mask by diffuse alpha */
	float layers[2][6]; /* UV scale, scroll, additive, multiply alpha */
	float sky;
	float baked_highlight[3]; /* strength, sharp lobe, double intensity */
	float glow[15]; /* UV scale, seconds, phase, three RGB channels and pulse minimum */
	float reflection_curve[3]; /* normal and grazing strengths, minimum lightmap response */
};
/* Float records are copied from little-endian GLB streams at import.
 * Planes and positions are in the renderer's Z-up world space. */
enum chupa_stream3 { CHUPA_PLANES, CHUPA_ZONES, CHUPA_LIGHTS, CHUPA_PARTICLES,
	CHUPA_SKY_ROTATION, CHUPA_PROGRAMS, CHUPA_SUNS, CHUPA_VOLUMES, CHUPA_BINDINGS, CHUPA_RIGS, CHUPA_STREAM_COUNT };
enum { CHUPA_PROGRAM_FLOATS = 4 + 4*24 + 8*44 };
static const size_t chupa_stream_width[CHUPA_STREAM_COUNT] = {6,8,8,12,5,CHUPA_PROGRAM_FLOATS,7,10,3,3};
static const size_t chupa_stream_limit[CHUPA_STREAM_COUNT] = {131072,4096,1024,2048,4096,1024,128,4096,256,60};
struct chupa_stream_data3 { float *data; size_t count; };

struct chupa_material3
{
	size_t texture, lightmap, emission, glow_mask;
	float base_color[3], emissive[3], opacity, cutoff;
	enum chupa_blend3 blend;
	size_t reflection, specular, layers[2], normal;
	float bump_scale[2], program;
	struct chupa_surface3 surface;
};
struct chupa_bounds3 { float min[3], max[3]; };
struct chupa_primitive3
{
	/* Range in global indices if present, otherwise in vertices. */
	size_t first, count;
	struct chupa_bounds3 bounds;
	struct chupa_material3 material;
};
struct chupa_instance3 { size_t primitive; float world[16]; };
struct chupa_scene3
{
	struct chupa_mesh3 mesh;
	struct chupa_texture3 *textures;
	struct chupa_primitive3 *primitives;
	struct chupa_instance3 *instances;
	size_t texture_count, primitive_count, instance_count;
	struct chupa_stream_data3 streams[CHUPA_STREAM_COUNT];
	bool display_space; /* combine encoded colors, including fog and framebuffer blends */
	uint32_t *indices;
	size_t index_count;
};

/* Reject only if the entire local box lies outside a common clip plane.
 * Using clip rows directly accommodates nonuniform scales and nested transforms. */
static inline bool chupa_bounds_visible(struct chupa_bounds3 box, const float clip[16])
{
	for (int plane = 0; plane < 6; plane++)
	{
		int row = plane / 2;
		float sign = plane % 2 ? -1.f : 1.f;
		float w = plane == 4 ? 0.f : 1.f; /* near is z >= 0, not z >= -w */
		float distance = w*clip[15] + sign*clip[12+row];
		for (int i = 0; i < 3; i++)
		{
			float n = w*clip[4*i+3] + sign*clip[4*i+row];
			distance += n * (n < 0 ? box.min[i] : box.max[i]);
		}
		if (distance < 0)
			return false;
	}
	return true;
}

static inline struct chupa_bounds3 chupa_world_bounds(struct chupa_bounds3 box, const float world[16])
{
	struct chupa_bounds3 result;
	for (int axis = 0; axis < 3; axis++)
	{
		result.min[axis] = result.max[axis] = world[12+axis];
		for (int i = 0; i < 3; i++)
		{
			float a = world[4*i+axis] * box.min[i], b = world[4*i+axis] * box.max[i];
			result.min[axis] += fminf(a,b);
			result.max[axis] += fmaxf(a,b);
		}
	}
	return result;
}

#endif
