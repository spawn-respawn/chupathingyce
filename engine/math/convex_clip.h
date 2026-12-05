#ifndef CHUPA_MATH_CONVEX_CLIP_H
#define CHUPA_MATH_CONVEX_CLIP_H

#include <stdbool.h>
#include <stddef.h>

enum { CHUPA_CLIP_VERTICES_MAX = 512, CHUPA_CLIP_NO_SPACE = -1 };

struct chupa_clip_plane3
{
	float x, y, z, distance;
};

/* Clip a convex polygon against dot(normal, point) - distance >= 0. Vertices
 * are tightly packed native float triples; counts are in vertices. Exact
 * in-place operation is supported; otherwise the two ranges must not overlap.
 * Provide 3..CHUPA_CLIP_VERTICES_MAX input vertices and at most that many
 * output slots. Coordinates and plane coefficients must be finite, with
 * intermediate arithmetic representable. Epsilon is nonnegative and in
 * plane-value units for side classification and coordinate units for merging.
 *
 * Returns the vertex count (0 for discarded polygons), or CHUPA_CLIP_NO_SPACE
 * for invalid arguments or exhausted capacity. On exhaustion, the input is
 * copied to the output if it fits; otherwise only the written prefix is
 * defined. The optional clipped flag reports whether an edge intersection
 * passed the capacity check, even if it merged with an existing vertex or
 * the final polygon was discarded or did not fit. */
int chupa_convex_clip3(const void *points_xyz, size_t count, struct chupa_clip_plane3 plane,
	void *output_xyz, size_t capacity, float epsilon, bool keep_coplanar, bool *clipped);

#endif
