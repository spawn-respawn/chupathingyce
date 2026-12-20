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

#include "../../../halo_chupa/simulation_pools.h"
enum
{
	DEVICE_GROUP_COUNTS = HALO_DATUM_COUNTS,
	DEVICE_GROUP_HEADER = HALO_DATUM_HEADER,
	DEVICE_GROUP_IMAGE = DEVICE_GROUP_HEADER + DEVICE_GROUP_CAPACITY * 8
};

static inline int device_group_capture(const struct device_group_store *store, void *slot, size_t size)
{
	return store->pool.records == (const unsigned char *)store->rows &&
		size == DEVICE_GROUP_IMAGE && halo_pool_capture(&store->pool, &halo_group_codec, slot, size);
}

static inline int device_group_stage(struct device_group_store *candidate, const void *slot, size_t size)
{
	return device_group_store_open(candidate, 1) &&
		halo_pool_stage(&candidate->pool, &halo_group_codec, slot, size);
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
