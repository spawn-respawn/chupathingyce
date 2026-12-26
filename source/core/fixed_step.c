#include "fixed_step.h"

#include <assert.h>

#ifdef CHUPA_BLOOD_CORE
#include "blood_abi.h"

uint32_t chupa_fixed_step_ticks(struct chupa_fixed_step *clock, uint64_t elapsed_ns,
	uint32_t tick_ns, uint32_t max_ticks)
{
	uint64_t packed;

	assert(clock && tick_ns);
	assert(clock->remainder_ns < tick_ns);
	packed = chupa_blood_core_fixed_step_ticks(clock->remainder_ns, elapsed_ns, tick_ns, max_ticks);
	clock->remainder_ns = (uint32_t)(packed >> 32);
	return (uint32_t)packed;
}

#else

uint32_t chupa_fixed_step_ticks(struct chupa_fixed_step *clock, uint64_t elapsed_ns,
	uint32_t tick_ns, uint32_t max_ticks)
{
	uint64_t ticks, remainder;

	assert(clock && tick_ns);
	assert(clock->remainder_ns < tick_ns);
	ticks = elapsed_ns / tick_ns;
	remainder = elapsed_ns % tick_ns + clock->remainder_ns;
	/* With a 1 ns period there is no remainder to add to UINT64_MAX. */
	ticks += remainder / tick_ns;
	clock->remainder_ns = (uint32_t)(remainder % tick_ns);
	return ticks > max_ticks ? max_ticks : (uint32_t)ticks;
}

#endif
