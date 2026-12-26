#ifndef CHUPA_RENDER_VIEW_GEOMETRY_H
#define CHUPA_RENDER_VIEW_GEOMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include "../math/transform3.h"
#ifdef CHUPA_BLOOD_RENDER
#include "blood_abi.h"
#endif

struct chupa_render_point2 { float x, y; };
struct chupa_viewport { float x, y, width, height; };
/* Coefficients of x and z in clip x, and of y and z in clip y. */
struct chupa_perspective_xy { float xx, xz, yy, yz; };

enum chupa_projection_result { CHUPA_BEHIND_EYE, CHUPA_OFFSCREEN, CHUPA_ONSCREEN };

/* View space looks down -Z. Pixels have a top-left origin. Offscreen
 * results are returned in normalized, Y-down coordinates, not pixels.
 * Behind-eye results leave out unchanged. No near/far depth test. */
static inline enum chupa_projection_result chupa_view_project(struct chupa_perspective_xy projection,
	struct chupa_viewport viewport, struct chupa_vec3 point, struct chupa_render_point2 *out)
{
#ifdef CHUPA_BLOOD_RENDER
	struct chupa_render_point2 value = {0};
	uint32_t result = chupa_blood_render_view_project(projection.xx, projection.xz,
		projection.yy, projection.yz, viewport.x, viewport.y, viewport.width,
		viewport.height, point.x, point.y, point.z, &value, 1);
	if (result != CHUPA_BEHIND_EYE) *out = value;
	return (enum chupa_projection_result)result;
#else
	if (!(point.z < 0.0f))
		return CHUPA_BEHIND_EYE;

	float inverse_depth = -1.0f / point.z;
	float x = (projection.xx * point.x + projection.xz * point.z) * inverse_depth;
	float y = -(projection.yy * point.y + projection.yz * point.z) * inverse_depth;
	if (x >= -1.0f && x <= 1.0f && y >= -1.0f && y <= 1.0f)
	{
		*out = (struct chupa_render_point2){
			viewport.width * ((x + 1.0f) * 0.5f) + viewport.x,
			((y + 1.0f) * 0.5f) * viewport.height + viewport.y,
		};
		return CHUPA_ONSCREEN;
	}
	*out = (struct chupa_render_point2){x, y};
	return CHUPA_OFFSCREEN;
#endif
}

struct chupa_view_box { struct chupa_vec3 min, max; };
struct chupa_view_plane { struct chupa_vec3 normal; float distance; };

enum chupa_visibility { CHUPA_CULLED, CHUPA_INTERSECTING, CHUPA_INSIDE };
enum { CHUPA_VIEW_PLANES = 6 };

/* Conservative broad-phase test; touching the AABB is not disjoint. */
static inline bool chupa_view_box_overlaps_sphere(struct chupa_view_box bounds,
	struct chupa_vec3 center, float radius)
{
#ifdef CHUPA_BLOOD_RENDER
	return chupa_blood_render_view_box_overlaps_sphere(
		bounds.min.x, bounds.min.y, bounds.min.z,
		bounds.max.x, bounds.max.y, bounds.max.z,
		center.x, center.y, center.z, radius);
#else
	return !(bounds.max.x < center.x - radius || bounds.max.y < center.y - radius ||
		bounds.max.z < center.z - radius || bounds.min.x > center.x + radius ||
		bounds.min.y > center.y + radius || bounds.min.z > center.z + radius);
#endif
}

/* Unit outward normals, finite values, nonnegative radius. The optional
 * reject_only mask selects planes that can cull but don't affect INSIDE.
 * INSIDE is strict for all other planes; touching counts as intersecting. */
static inline enum chupa_visibility chupa_view_classify_sphere(
	const struct chupa_view_plane planes[CHUPA_VIEW_PLANES], unsigned reject_only,
	struct chupa_vec3 center, float radius)
{
#ifdef CHUPA_BLOOD_RENDER
	return (enum chupa_visibility)chupa_blood_render_view_classify_sphere(
		planes, CHUPA_VIEW_PLANES, (uint32_t)reject_only,
		center.x, center.y, center.z, radius);
#else
	enum chupa_visibility visibility = CHUPA_INSIDE;
	for (size_t i = 0; i < CHUPA_VIEW_PLANES; ++i)
	{
		struct chupa_vec3 n = planes[i].normal;
		float distance = (center.x*n.x + center.y*n.y + center.z*n.z) - planes[i].distance;
		if (distance > radius)
			return CHUPA_CULLED;
		if (!(reject_only & (1u << i)) && !(distance < -radius))
			visibility = CHUPA_INTERSECTING;
	}
	return visibility;
#endif
}

#endif
