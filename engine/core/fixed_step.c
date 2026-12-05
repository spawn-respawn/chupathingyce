#include "fixed_step.h"

#include <assert.h>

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
