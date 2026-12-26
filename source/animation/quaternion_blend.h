#ifndef CHUPA_ANIMATION_QUATERNION_BLEND_H
#define CHUPA_ANIMATION_QUATERNION_BLEND_H

struct chupa_quaternion
{
	float x, y, z, w;
};

/* Shortest-hemisphere linear blend, not normalized. Finite input and weight
 * are expected; a weight of 0 selects a, 1 selects the sign-adjusted b. */
struct chupa_quaternion chupa_quaternion_blend(struct chupa_quaternion a,
	struct chupa_quaternion b, float weight);

#endif
