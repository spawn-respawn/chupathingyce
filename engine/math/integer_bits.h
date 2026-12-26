#ifndef CHUPA_MATH_INTEGER_BITS_H
#define CHUPA_MATH_INTEGER_BITS_H

#include <stdint.h>

#ifdef CHUPA_BLOOD_MATH
#include "blood_abi.h"
#endif

/* Both logarithms return zero for zero. A ceiling result can be 32. */
static inline unsigned chupa_floor_log2_u32(uint32_t value)
{
#ifdef CHUPA_BLOOD_MATH
	return (unsigned)chupa_blood_math_floor_log2_u32(value);
#else
	unsigned exponent = 0;
	while ((value >>= 1) != 0)
		++exponent;
	return exponent;
#endif
}

static inline unsigned chupa_ceil_log2_u32(uint32_t value)
{
#ifdef CHUPA_BLOOD_MATH
	return (unsigned)chupa_blood_math_ceil_log2_u32(value);
#else
	return value <= 1 ? 0 : 1 + chupa_floor_log2_u32(value - 1);
#endif
}

/* Nearest integer to sqrt(value), at most 65536. */
static inline uint32_t chupa_isqrt_nearest_u32(uint32_t value)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_isqrt_nearest_u32(value);
#else
	uint32_t root = 0;
	for (uint32_t bit = UINT32_C(1) << 30; bit != 0; bit >>= 2)
	{
		uint32_t trial = root + bit;
		if (value >= trial)
		{
			value -= trial;
			root = trial + bit;
		}
		root >>= 1;
	}
	/* The remaining value is n - root^2. Round up at root^2 + root + 1. */
	return root + (value > root);
#endif
}

#endif
