#ifndef CHUPA_CORE_FIXED_STEP_H
#define CHUPA_CORE_FIXED_STEP_H

#include <stdint.h>

/* Start with zero remainder and use a fixed, nonzero tick_ns. Discard excess
 * whole ticks after a stall while preserving the fractional tick. */
struct chupa_fixed_step { uint32_t remainder_ns; };
uint32_t chupa_fixed_step_ticks(struct chupa_fixed_step *clock, uint64_t elapsed_ns,
	uint32_t tick_ns, uint32_t max_ticks);

#endif
