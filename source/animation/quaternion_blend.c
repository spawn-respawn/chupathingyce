#include "quaternion_blend.h"

struct chupa_quaternion chupa_quaternion_blend(struct chupa_quaternion a,
	struct chupa_quaternion b, float weight)
{
#ifdef CHUPA_BLOOD_ANIMATION
	extern struct chupa_quaternion chupa_blood_animation_quaternion_blend(
		const struct chupa_quaternion *, const struct chupa_quaternion *, float);
	return chupa_blood_animation_quaternion_blend(&a, &b, weight);
#else
	float inverse = 1.f - weight;
	struct chupa_quaternion result;

	if (a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w < 0.f)
		weight = -weight;
	result.x = a.x*inverse + b.x*weight;
	result.y = a.y*inverse + b.y*weight;
	result.z = a.z*inverse + b.z*weight;
	result.w = a.w*inverse + b.w*weight;
	return result;
#endif
}
