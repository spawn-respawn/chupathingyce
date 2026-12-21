/*
CE_SOUND_POOL.H
Where a Custom Edition map's decoded sounds lie in the file they are decoded
into (ce_resources.c, z:\ce_sounds.pcm), which holds no more than its
budget: each sound one piece of the file, in it or not. A sound to be put
in it goes in the lowest gap it fits; while none is big enough, the sound
read longest ago that is not busy (playing, or with a read of it still in
flight) is moved out, and its piece is free again. Whole in this header, so that its test
(port/linux/tests/ce_sound_pool_test.c) builds it alone.
*/
#ifndef CE_SOUND_POOL_H
#define CE_SOUND_POOL_H
#include <stdint.h>

#include <stdlib.h>

struct ce_sound_pool_entry
{
	/* its piece of the file, while it is in it */
	uint32_t base;
	uint32_t length;
	/* when it was last read (any clock that only goes up) */
	uint32_t last_used;
	int resident;
	/* reads of it issued and not finished (the cache's thread finishes
	them): never moved out while there are any */
	int32_t in_flight;
	/* it could not be decoded again: not tried again this map */
	int failed;
};

/* whether an entry may not be moved out now */
typedef int (*ce_sound_pool_busy_proc)(int32_t entry, void *context);

static struct ce_sound_pool_entry const *ce_sound_pool_sorting;

/* a read of an entry issued, and finished (on the cache's thread) */
static inline void ce_sound_pool_read_issued(struct ce_sound_pool_entry *entry)
{
	__atomic_add_fetch(&entry->in_flight, 1, __ATOMIC_SEQ_CST);
}

static inline void ce_sound_pool_read_finished(struct ce_sound_pool_entry *entry)
{
	if (__atomic_sub_fetch(&entry->in_flight, 1, __ATOMIC_SEQ_CST) < 0)
		__atomic_store_n(&entry->in_flight, 0, __ATOMIC_SEQ_CST);
}

static inline int ce_sound_pool_reading(struct ce_sound_pool_entry const *entry)
{
	return __atomic_load_n(&entry->in_flight, __ATOMIC_SEQ_CST) > 0;
}

/* whether a read of size bytes at offset lies within [start, start + length):
where it is from start, in *at */
static inline int ce_sound_pool_read_within(uint32_t start, uint32_t length, int32_t offset, int32_t size,
	uint32_t *at)
{
	uint32_t from;

	if (offset < 0 || size < 0 || (uint32_t)offset < start)
		return 0;
	from = (uint32_t)offset - start;
	if (from > length || (uint32_t)size > length - from)
		return 0;
	if (at)
		*at = from;
	return 1;
}

static inline int ce_sound_pool_by_base(void const *a, void const *b)
{
	uint32_t base_a = ce_sound_pool_sorting[*(int32_t const *)a].base;
	uint32_t base_b = ce_sound_pool_sorting[*(int32_t const *)b].base;

	return base_a < base_b ? -1 : base_a > base_b ? 1 : 0;
}

/* the lowest gap of length bytes in [0, capacity) between the resident
entries but `placing`, or -1 (order: scratch room for count entries) */
static inline int32_t ce_sound_pool_gap(struct ce_sound_pool_entry const *entries, int32_t count, int32_t placing,
	uint32_t capacity, uint32_t length, int32_t *order)
{
	int32_t resident = 0, index;
	uint32_t at = 0;

	if (length > capacity)
		return -1;
	for (index = 0; index < count; index++)
	{
		if (index != placing && entries[index].resident)
			order[resident++] = index;
	}
	ce_sound_pool_sorting = entries;
	qsort(order, (size_t)resident, sizeof(*order), ce_sound_pool_by_base);
	for (index = 0; index < resident; index++)
	{
		struct ce_sound_pool_entry const *entry = &entries[order[index]];

		if (entry->base >= at && entry->base - at >= length)
			return (int32_t)at;
		if (entry->base + entry->length > at)
			at = entry->base + entry->length;
	}
	return at <= capacity && capacity - at >= length ? (int32_t)at : -1;
}

/* entry `placing` put in the file: its base, or -1 if no room can be made.
*evicted counts the entries moved out for it */
static inline int32_t ce_sound_pool_place(struct ce_sound_pool_entry *entries, int32_t count, int32_t placing,
	uint32_t capacity, ce_sound_pool_busy_proc busy, void *context, int32_t *evicted)
{
	int32_t *order = malloc((size_t)(count ? count : 1) * sizeof(*order));
	int32_t base = -1;

	if (!order)
		return -1;
	for (;;)
	{
		int32_t index, oldest = -1;

		base = ce_sound_pool_gap(entries, count, placing, capacity, entries[placing].length, order);
		if (base >= 0)
			break;
		for (index = 0; index < count; index++)
		{
			if (index == placing || !entries[index].resident || ce_sound_pool_reading(&entries[index]) ||
				(busy && busy(index, context)))
			{
				continue;
			}
			if (oldest < 0 || entries[index].last_used < entries[oldest].last_used)
				oldest = index;
		}
		if (oldest < 0)
			break;
		entries[oldest].resident = 0;
		if (evicted)
			(*evicted)++;
	}
	free(order);
	if (base >= 0)
	{
		entries[placing].base = (uint32_t)base;
		entries[placing].resident = 1;
	}
	return base;
}

#endif
