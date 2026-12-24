#ifndef CHUPA_MEMORY_HASH_PROBE_H
#define CHUPA_MEMORY_HASH_PROBE_H

#include <stddef.h>

#ifdef CHUPA_BLOOD_MEMORY
#include "blood_abi.h"
#endif

enum chupa_hash_slot { CHUPA_HASH_EMPTY, CHUPA_HASH_OCCUPIED, CHUPA_HASH_MATCH };
enum chupa_hash_result { CHUPA_HASH_VACANT, CHUPA_HASH_FOUND, CHUPA_HASH_FULL };
typedef enum chupa_hash_slot (*chupa_hash_inspect)(void *context, size_t index);

/* Linear probing for a nonzero power-of-two capacity. Inspect classifies the
 * current slot for this search key. On FULL, index is not modified. */
static inline enum chupa_hash_result chupa_hash_probe(size_t capacity, size_t hash,
	chupa_hash_inspect inspect, void *context, size_t *index)
{
#ifdef CHUPA_BLOOD_MEMORY
	uint64_t out = 0;
	if (!index) return CHUPA_HASH_FULL;
	uint32_t result = chupa_blood_memory_hash_probe(capacity, hash,
		(uint64_t)(uintptr_t)inspect, (uint64_t)(uintptr_t)context, &out, 1);
	if (result != CHUPA_HASH_FULL) *index = (size_t)out;
	return (enum chupa_hash_result)result;
#else
	if (!capacity || (capacity & (capacity - 1)) || !inspect || !index)
		return CHUPA_HASH_FULL;

	const size_t mask = capacity - 1;
	size_t slot = hash & mask;
	for (size_t visited = 0; visited < capacity; ++visited, slot = (slot + 1) & mask)
	{
		enum chupa_hash_slot state = inspect(context, slot);
		if (state == CHUPA_HASH_EMPTY || state == CHUPA_HASH_MATCH)
		{
			*index = slot;
			return state == CHUPA_HASH_MATCH ? CHUPA_HASH_FOUND : CHUPA_HASH_VACANT;
		}
	}
	return CHUPA_HASH_FULL;
#endif
}

/* After deletion, move an entry back only if the hole lies on its probe path.
 * Mask must equal capacity - 1, and all three indices must be within capacity. */
static inline int chupa_hash_should_backshift(size_t mask, size_t home, size_t slot, size_t hole)
{
#ifdef CHUPA_BLOOD_MEMORY
	return (int)chupa_blood_memory_hash_should_backshift(mask, home, slot, hole);
#else
	return ((hole - home) & mask) < ((slot - home) & mask);
#endif
}

#endif
