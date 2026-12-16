#include "snapshot.h"
#include <math.h>

int chupa_entity_pool_init(struct chupa_entity_pool *pool, struct chupa_entity_snapshot *dense,
                           uint32_t capacity, uint16_t *indices, uint32_t slots)
{
    if (!pool || !dense || !indices || !capacity || capacity > slots || slots > 65536) return 0;
    for (uint32_t i=0; i<slots; i++) indices[i] = 0;
    *pool = (struct chupa_entity_pool){dense,indices,capacity,slots,0};
    return 1;
}

/* Stale indices after clear/removal are harmless: check the reverse mapping. */
static uint32_t occupied(const struct chupa_entity_pool *pool, uint16_t slot)
{
    if (slot >= pool->slots) return UINT32_MAX;
    uint32_t i = pool->indices[slot];
    return i < pool->count && chupa_entity_slot(pool->dense[i].handle) == slot ? i : UINT32_MAX;
}

uint32_t chupa_entity_find(const struct chupa_entity_pool *pool, uint32_t handle)
{
    uint32_t i = occupied(pool,chupa_entity_slot(handle));
    return i != UINT32_MAX && pool->dense[i].handle == handle ? i : UINT32_MAX;
}

int chupa_entity_insert(struct chupa_entity_pool *pool, const struct chupa_entity_snapshot *entity)
{
    if (!entity || pool->count >= pool->capacity) return 0;
    uint16_t slot = chupa_entity_slot(entity->handle);
    if (slot >= pool->slots || occupied(pool,slot) != UINT32_MAX) return 0;
    for (unsigned i=0; i<16; i++) if (!isfinite(entity->world[i])) return 0;
    pool->indices[slot] = (uint16_t)pool->count;
    pool->dense[pool->count++] = *entity;
    return 1;
}

int chupa_entity_remove(struct chupa_entity_pool *pool, uint32_t handle)
{
    uint32_t i = chupa_entity_find(pool,handle);
    if (i == UINT32_MAX) return 0;
    if (i != --pool->count) {
        pool->dense[i] = pool->dense[pool->count];
        pool->indices[chupa_entity_slot(pool->dense[i].handle)] = (uint16_t)i;
    }
    return 1;
}

int chupa_entity_bind(struct chupa_entity_binding *slots, uint32_t capacity,
                      const struct chupa_entity_pool *pool)
{
    uint32_t next[CHUPA_ENTITY_BATCH_LIMIT] = {0};
    unsigned char retained[CHUPA_ENTITY_BATCH_LIMIT] = {0};
    if (!pool || capacity > CHUPA_ENTITY_BATCH_LIMIT || pool->count > capacity ||
        (capacity && !slots)) return 0;
    const struct chupa_entity_snapshot *frame = pool->dense;
    uint32_t j;
    for (j=0; j<capacity; j++) {
        if (!slots[j].source) continue;
        uint32_t i = chupa_entity_find(pool,slots[j].handle);
        if (i == UINT32_MAX || retained[i] || slots[j].definition != frame[i].definition) continue;
        next[j] = i+1;
        retained[i] = 1;
    }
    /* New arrivals cannot steal a slot from a later retained entity. */
    for (uint32_t i=0; i<pool->count; i++) {
        if (retained[i]) continue;
        j = 0;
        while (j < capacity && (next[j] || slots[j].definition != frame[i].definition)) j++;
        if (j == capacity) return 0;
        next[j] = i+1;
    }
    for (j=0; j<capacity; j++) {
        slots[j].source = next[j];
        slots[j].handle = next[j] ? frame[next[j]-1].handle : 0;
    }
    return 1;
}
