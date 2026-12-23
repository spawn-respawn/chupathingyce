#ifndef CHUPA_MATH_TRANSFORM3_TYPES_H
#define CHUPA_MATH_TRANSFORM3_TYPES_H

struct chupa_vec3
{
	float x, y, z;
};

/* Column basis: x_axis * x + y_axis * y + z_axis * z. */
struct chupa_mat3
{
	struct chupa_vec3 x_axis, y_axis, z_axis;
};

/* Apply uniform scale, then the basis, then translation. */
struct chupa_transform3
{
	struct chupa_mat3 basis;
	struct chupa_vec3 translation;
	float scale;
};

#endif
