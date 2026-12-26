#ifndef CHUPA_MATH_TRANSFORM3_H
#define CHUPA_MATH_TRANSFORM3_H

#include "transform3_types.h"

#ifdef CHUPA_BLOOD_MATH
#include "blood_abi.h"
#endif

static inline float chupa_mat3_determinant(struct chupa_mat3 matrix)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_mat3_determinant(&matrix);
#else
	struct chupa_vec3 x = matrix.x_axis, y = matrix.y_axis, z = matrix.z_axis;
	return z.x * x.y * y.z + x.z * y.x * z.y + z.z * x.x * y.y
		- x.x * z.y * y.z - z.z * x.y * y.x - z.x * x.z * y.y;
#endif
}

static inline struct chupa_vec3 chupa_mat3_apply(struct chupa_mat3 matrix, struct chupa_vec3 v)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_mat3_apply(&matrix, &v);
#else
	return (struct chupa_vec3){
		v.x * matrix.x_axis.x + v.y * matrix.y_axis.x + v.z * matrix.z_axis.x,
		v.x * matrix.x_axis.y + v.y * matrix.y_axis.y + v.z * matrix.z_axis.y,
		v.x * matrix.x_axis.z + v.y * matrix.y_axis.z + v.z * matrix.z_axis.z,
	};
#endif
}

static inline struct chupa_vec3 chupa_transform3_vector(struct chupa_transform3 transform,
	struct chupa_vec3 v)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_transform3_vector(&transform, &v);
#else
	if (transform.scale != 1.0f)
	{
		v.x *= transform.scale;
		v.y *= transform.scale;
		v.z *= transform.scale;
	}
	return chupa_mat3_apply(transform.basis, v);
#endif
}

static inline struct chupa_vec3 chupa_transform3_point(struct chupa_transform3 transform,
	struct chupa_vec3 p)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_transform3_point(&transform, &p);
#else
	if (transform.scale != 1.0f)
	{
		p.x *= transform.scale;
		p.y *= transform.scale;
		p.z *= transform.scale;
	}

	/* Preserve the legacy point transform's evaluation order. */
	struct chupa_mat3 basis = transform.basis;
	return (struct chupa_vec3){
		basis.z_axis.x * p.z + basis.y_axis.x * p.y + basis.x_axis.x * p.x + transform.translation.x,
		basis.z_axis.y * p.z + basis.y_axis.y * p.y + basis.x_axis.y * p.x + transform.translation.y,
		basis.z_axis.z * p.z + basis.y_axis.z * p.y + basis.x_axis.z * p.x + transform.translation.z,
	};
#endif
}

static inline struct chupa_mat3 chupa_mat3_transpose(struct chupa_mat3 m)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_mat3_transpose(&m);
#else
	return (struct chupa_mat3){
		{m.x_axis.x, m.y_axis.x, m.z_axis.x},
		{m.x_axis.y, m.y_axis.y, m.z_axis.y},
		{m.x_axis.z, m.y_axis.z, m.z_axis.z},
	};
#endif
}

/* The determinant must be nonzero. Accepting it lets callers reuse a
 * determinant they already computed and checked with their own tolerance. */
static inline struct chupa_mat3 chupa_mat3_inverse(struct chupa_mat3 m, float determinant)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_mat3_inverse(&m, determinant);
#else
	struct chupa_vec3 x = m.x_axis, y = m.y_axis, z = m.z_axis;
	float inv = 1.0f / determinant;
	return (struct chupa_mat3){
		{(y.y*z.z - y.z*z.y)*inv, (z.y*x.z - z.z*x.y)*inv, (x.y*y.z - x.z*y.y)*inv},
		{(y.z*z.x - y.x*z.z)*inv, (z.z*x.x - z.x*x.z)*inv, (x.z*y.x - x.x*y.z)*inv},
		{(y.x*z.y - y.y*z.x)*inv, (z.x*x.y - z.y*x.x)*inv, (x.x*y.y - x.y*y.x)*inv},
	};
#endif
}

/* These inverse operations require an orthonormal basis and nonzero scale. */
static inline struct chupa_vec3 chupa_transform3_inverse_vector(struct chupa_transform3 transform,
	struct chupa_vec3 v)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_transform3_inverse_vector(&transform, &v);
#else
	transform.basis = chupa_mat3_transpose(transform.basis);
	transform.scale = 1.0f / transform.scale;
	return chupa_transform3_vector(transform, v);
#endif
}

static inline struct chupa_vec3 chupa_transform3_inverse_point(struct chupa_transform3 transform,
	struct chupa_vec3 p)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_transform3_inverse_point(&transform, &p);
#else
	return chupa_transform3_inverse_vector(transform, (struct chupa_vec3){
		p.x - transform.translation.x, p.y - transform.translation.y, p.z - transform.translation.z,
	});
#endif
}

static inline struct chupa_transform3 chupa_transform3_inverse(struct chupa_transform3 transform)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_transform3_inverse(&transform);
#else
	struct chupa_transform3 inverse = {
		chupa_mat3_transpose(transform.basis), {0}, 1.0f / transform.scale,
	};
	inverse.translation = chupa_transform3_vector(inverse, (struct chupa_vec3){
		-transform.translation.x, -transform.translation.y, -transform.translation.z,
	});
	return inverse;
#endif
}

/* Composition applies b first and a second. */
static inline struct chupa_transform3 chupa_transform3_compose(struct chupa_transform3 a,
	struct chupa_transform3 b)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_transform3_compose(&a, &b);
#else
	struct chupa_transform3 result;
	result.basis.x_axis = chupa_mat3_apply(a.basis, b.basis.x_axis);
	result.basis.y_axis = chupa_mat3_apply(a.basis, b.basis.y_axis);
	result.basis.z_axis = chupa_mat3_apply(a.basis, b.basis.z_axis);
	struct chupa_vec3 offset = chupa_mat3_apply(a.basis, b.translation);
	result.translation = (struct chupa_vec3){
		offset.x * a.scale + a.translation.x,
		offset.y * a.scale + a.translation.y,
		offset.z * a.scale + a.translation.z,
	};
	result.scale = a.scale * b.scale;
	return result;
#endif
}

#endif
