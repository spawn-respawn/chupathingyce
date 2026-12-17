#ifndef HALO_DEVICE_GROUP_STORE_H
#define HALO_DEVICE_GROUP_STORE_H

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

#endif
