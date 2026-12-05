#ifndef CHUPA_MATH_RANDOM_LCG_H
#define CHUPA_MATH_RANDOM_LCG_H

#include <stdint.h>

/* Deterministic 32-bit stream for simulation, not for secrets. Every seed,
 * including zero, is valid. Callers own the state and its lifetime. */
static inline uint32_t chupa_lcg32_advance(uint32_t state)
{
	return state * UINT32_C(1664525) + UINT32_C(1013904223); /* modulo 2^32 */
}

static inline uint16_t chupa_lcg32_next_u16(uint32_t *state)
{
	*state = chupa_lcg32_advance(*state);
	return (uint16_t)(*state >> 16);
}

#endif
