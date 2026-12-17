#ifndef HALO_DEVICE_GROUP_STORE_H
#define HALO_DEVICE_GROUP_STORE_H

#include <string.h> // IWYU pragma: keep
#include "device_group.h"
#include "device_group_definition.h"
#include "../../../../engine/entities/datum.h"

/* A map owns the rows. The legacy data array is only a checkpoint slot. */
struct device_group_store
{
	struct chupa_datum_pool pool;
	struct device_group_datum rows[DEVICE_GROUP_CAPACITY];
};

static inline int device_group_store_open(struct device_group_store *store, uint16_t seed)
{
	return chupa_datum_init(&store->pool, store->rows, sizeof(store->rows),
		DEVICE_GROUP_CAPACITY, sizeof(store->rows[0]), seed);
}

/* Only device placements and runtime device fields use unqualified slots. */
static inline uint32_t device_group_handle(const struct device_group_store *store, short slot)
{
	if ((unsigned)slot >= store->pool.end || !store->rows[slot].identifier)
		return UINT32_MAX;
	return chupa_entity_handle(slot, (uint16_t)store->rows[slot].identifier);
}

static inline struct device_group_datum *device_group_resolve(struct device_group_store *store, short slot)
{
	return chupa_datum_get(&store->pool, device_group_handle(store, slot));
}

/* Historical array: cursor/end/live/next at +44, guest data address at
 * +52, inline rows at +56. The generic image validator owns header checks.
 * Preserve the address and the existing allocation size/checksum. */
enum
{
	DEVICE_GROUP_COUNTS = 44,
	DEVICE_GROUP_HEADER = 56,
	DEVICE_GROUP_IMAGE = DEVICE_GROUP_HEADER + DEVICE_GROUP_CAPACITY * 8
};

static inline int device_group_capture(const struct device_group_store *store, void *slot, size_t size)
{
	const struct chupa_datum_pool *pool = &store->pool;
	uint16_t counts[4] = {pool->cursor, pool->end, pool->live, pool->next};
	unsigned char *image = slot;
	if (!image || size != DEVICE_GROUP_IMAGE || pool->records != (const unsigned char *)store->rows ||
		pool->capacity != DEVICE_GROUP_CAPACITY || pool->stride != 8 || !pool->next)
		return 0;
	memcpy(image + DEVICE_GROUP_COUNTS, counts, sizeof(counts));
	/* Vacant slots can still contain payload from a previous map. */
	{
		unsigned i;
		for (i = 0; i < DEVICE_GROUP_CAPACITY; ++i)
		{
			unsigned char *row = image + DEVICE_GROUP_HEADER + i * sizeof(store->rows[0]);
			if (store->rows[i].identifier)
				memcpy(row, &store->rows[i], sizeof(store->rows[i]));
			else
				memset(row, 0, sizeof(store->rows[i]));
		}
	}
	return 1;
}

/* Decode into an unshared candidate. No live pointers are taken from disk. */
static inline int device_group_stage(struct device_group_store *candidate, const void *slot, size_t size)
{
	const unsigned char *image = slot;
	uint16_t counts[4];
	unsigned i;
	if (!image || size != DEVICE_GROUP_IMAGE)
		return 0;
	memset(candidate, 0, sizeof(*candidate));
	memcpy(counts, image + DEVICE_GROUP_COUNTS, sizeof(counts));
	if (counts[0] > counts[2] || counts[2] > counts[1] || counts[1] > DEVICE_GROUP_CAPACITY ||
		!counts[3] || !device_group_store_open(candidate, counts[3]))
		return 0;
	for (i = 0; i < DEVICE_GROUP_CAPACITY; ++i)
	{
		struct device_group_datum row;
		uint32_t handle;
		memcpy(&row, image + DEVICE_GROUP_HEADER + i * sizeof(row), sizeof(row));
		if (!row.identifier)
		{
			if (i < counts[0]) return 0;
			continue;
		}
		if (row.flags & ~7u) return 0;
		handle = chupa_entity_handle(i, (uint16_t)row.identifier);
		if (chupa_datum_new_at(&candidate->pool, handle) != handle) return 0;
		candidate->rows[i] = row;
	}
	candidate->pool.cursor = counts[0];
	candidate->pool.next = counts[3];
	return candidate->pool.end == counts[1] && candidate->pool.live == counts[2];
}

static inline void device_group_publish(struct device_group_store *store,
	const struct device_group_store *candidate)
{
	*store = *candidate;
	store->pool.records = (unsigned char *)store->rows;
}

struct device_group_store *chupa_device_groups(void);
struct data_array *chupa_device_group_slot(void);

#endif
