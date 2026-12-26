#include "convex_clip.h"

#include <math.h>
#include <string.h>

#ifdef CHUPA_BLOOD_MATH
#include <assert.h>
#include <stdint.h>
struct clip_result { uint64_t count; bool clipped; };
extern struct clip_result chupa_blood_math_convex_clip3(const void *, size_t, void *, size_t,
	const struct chupa_clip_plane3 *, float, bool);
static_assert(CHUPA_CLIP_VERTICES_MAX == 512, "Blood clip status values follow maximum");
#endif

/* Use memcpy so callers can pass their own point type without aliasing it. */
typedef float point3[3];

static float plane_value(struct chupa_clip_plane3 plane, const point3 point)
{
	return (point[0]*plane.x + point[1]*plane.y + point[2]*plane.z) - plane.distance;
}

static bool nearby(const point3 a, const point3 b, float epsilon)
{
	return fabsf(a[0] - b[0]) < epsilon && fabsf(a[1] - b[1]) < epsilon &&
		fabsf(a[2] - b[2]) < epsilon;
}

static bool append_point(unsigned char *output, size_t capacity, size_t *count,
	const point3 point, float epsilon)
{
	point3 first, previous;

	/* Check capacity before merging, matching the legacy clipper. */
	if (*count == capacity)
		return false;
	if (*count != 0)
	{
		memcpy(first, output, sizeof(first));
		memcpy(previous, output + (*count - 1) * sizeof(point3), sizeof(previous));
		if (nearby(point, first, epsilon) || nearby(point, previous, epsilon))
			return true;
	}
	memcpy(output + *count * sizeof(point3), point, sizeof(point3));
	++*count;
	return true;
}

static int restore_input(const unsigned char *input, size_t count, unsigned char *output,
	size_t capacity, int result)
{
	if (count <= capacity)
		memcpy(output, input, count * sizeof(point3));
	else
		return CHUPA_CLIP_NO_SPACE;
	return result;
}

int chupa_convex_clip3(const void *points_xyz, size_t count, struct chupa_clip_plane3 plane,
	void *output_xyz, size_t capacity, float epsilon, bool keep_coplanar, bool *clipped)
{
	point3 storage[CHUPA_CLIP_VERTICES_MAX], previous;
	const unsigned char *input = points_xyz;
	unsigned char *output = output_xyz;
	bool any_front = false, any_back = false, previous_front;
	size_t index, written = 0;

	if (clipped)
		*clipped = false;
	if (!input || !output || count < 3 || count > CHUPA_CLIP_VERTICES_MAX ||
		capacity > CHUPA_CLIP_VERTICES_MAX || !(epsilon >= 0.f))
		return CHUPA_CLIP_NO_SPACE;
	if (points_xyz == output_xyz)
	{
		memcpy(storage, input, count * sizeof(point3));
		input = (const unsigned char *)storage;
	}

#ifdef CHUPA_BLOOD_MATH
	/* The byte-oriented API also accepts unaligned triples. Only borrow aligned
	 * disjoint storage as native Vec3 slices; retain memcpy for the rest. */
	if ((uintptr_t)input % _Alignof(float) == 0 && (uintptr_t)output % _Alignof(float) == 0)
	{
		struct clip_result result = chupa_blood_math_convex_clip3(input, count, output,
			capacity, &plane, epsilon, keep_coplanar);
		if (clipped)
			*clipped = result.clipped;
		if (result.count > CHUPA_CLIP_VERTICES_MAX)
			return restore_input(input, count, output, capacity,
				result.count == 514 ? (int)count : CHUPA_CLIP_NO_SPACE);
		return (int)result.count;
	}
#endif
	memcpy(previous, input + (count - 1) * sizeof(point3), sizeof(previous));
	previous_front = plane_value(plane, previous) >= 0.f;
	for (index = 0; index < count; index++)
	{
		point3 point;
		float distance;
		bool front;

		memcpy(point, input + index * sizeof(point3), sizeof(point));
		distance = plane_value(plane, point);
		front = distance >= 0.f;
		any_front |= distance > epsilon;
		any_back |= distance < -epsilon;
		if (front != previous_front)
		{
			point3 delta = {previous[0] - point[0], previous[1] - point[1], previous[2] - point[2]};
			float scale = distance / -(delta[0]*plane.x + delta[1]*plane.y + delta[2]*plane.z);
			point3 intersection;
			if (scale < 0.f) scale = 0.f;
			if (scale > 1.f) scale = 1.f;
			intersection[0] = delta[0]*scale + point[0];
			intersection[1] = delta[1]*scale + point[1];
			intersection[2] = delta[2]*scale + point[2];
			if (!append_point(output, capacity, &written, intersection, epsilon))
				return restore_input(input, count, output, capacity, CHUPA_CLIP_NO_SPACE);
			if (clipped)
				*clipped = true;
		}
		if (front && !append_point(output, capacity, &written, point, epsilon))
			return restore_input(input, count, output, capacity, CHUPA_CLIP_NO_SPACE);
		memcpy(previous, point, sizeof(previous));
		previous_front = front;
	}

	if (!any_front && (any_back || !keep_coplanar))
		return 0;
	if (!any_back)
		return restore_input(input, count, output, capacity, (int)count);
	return written < 3 ? 0 : (int)written;
}
