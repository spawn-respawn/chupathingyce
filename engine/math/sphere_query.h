#ifndef CHUPA_MATH_SPHERE_QUERY_H
#define CHUPA_MATH_SPHERE_QUERY_H

#include "transform3.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef CHUPA_BLOOD_MATH
#include "blood_abi.h"
#endif

/* offset is start minus center; direction need not be normalized.
 * Ignore tangency. A start strictly inside hits at t=0, even for a zero
 * direction. Passing NULL tests the open-ended segment (t < 1); otherwise
 * return the first ray hit (t >= 0), leaving *ray_t unchanged on a miss.
 * The caller supplies finite values and a nonnegative radius. */
static inline bool chupa_sphere_query(struct chupa_vec3 offset, struct chupa_vec3 direction,
	float radius, float *ray_t)
{
#ifdef CHUPA_BLOOD_MATH
	struct chupa_blood_sphere_result result = chupa_blood_math_sphere_query(
		&offset, &direction, radius, ray_t != NULL);
	if (result.hit && ray_t)
		*ray_t = result.ray_t;
	return result.hit;
#else
	float c = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z - radius * radius;
	if (c < 0.0f)
	{
		if (ray_t)
			*ray_t = 0.0f;
		return true;
	}

	float b = direction.x * offset.x + direction.y * offset.y + direction.z * offset.z;
	if (b >= 0.0f)
		return false;
	float a = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
	float discriminant = b * b - a * c;
	if (discriminant <= 0.0f)
		return false;
	if (ray_t)
	{
		*ray_t = (-b - (float)sqrt(discriminant)) / a;
		return true;
	}

	/* Compare the first root to 1 without a square root or division. */
	float end = -a - b;
	return end < 0.0f || end * end < discriminant;
#endif
}

#endif
