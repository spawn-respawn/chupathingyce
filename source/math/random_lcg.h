#ifndef CHUPA_MATH_RANDOM_LCG_H
#define CHUPA_MATH_RANDOM_LCG_H

#include <stdint.h>

#ifdef CHUPA_BLOOD_MATH
#include "blood_abi.h"
#endif

/* Deterministic 32-bit stream for simulation, not for secrets. Every seed,
 * including zero, is valid. Callers own the state and its lifetime. */
static inline uint32_t chupa_lcg32_advance(uint32_t state)
{
#ifdef CHUPA_BLOOD_MATH
	return chupa_blood_math_lcg32_advance(state);
#else
	return state * UINT32_C(1664525) + UINT32_C(1013904223); /* modulo 2^32 */
#endif
}

static inline uint16_t chupa_lcg32_next_u16(uint32_t *state)
{
#ifdef CHUPA_BLOOD_MATH
	uint64_t packed = chupa_blood_math_lcg32_next_u16_packed(*state);
	*state = (uint32_t)(packed >> 32);
	return (uint16_t)packed;
#else
	*state = chupa_lcg32_advance(*state);
	return (uint16_t)(*state >> 16);
#endif
}

#endif
