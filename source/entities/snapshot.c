#ifdef CHUPA_BLOOD_ENTITIES
#include "snapshot.h"
#include <math.h>
#include <stddef.h>

struct chupa_blood_entity_state { uint32_t capacity, slots, count; };

extern uint32_t chupa_blood_entities_pool_init(struct chupa_blood_entity_state *, size_t,
    struct chupa_entity_snapshot *, size_t, uint32_t, uint16_t *, size_t, uint32_t);
extern uint32_t chupa_blood_entities_find(const struct chupa_blood_entity_state *, size_t,
    const struct chupa_entity_snapshot *, size_t, const uint16_t *, size_t, uint32_t);
extern uint32_t chupa_blood_entities_insert(struct chupa_blood_entity_state *, size_t,
    struct chupa_entity_snapshot *, size_t, uint16_t *, size_t,
    const struct chupa_entity_snapshot *);
extern uint32_t chupa_blood_entities_remove(struct chupa_blood_entity_state *, size_t,
    struct chupa_entity_snapshot *, size_t, uint16_t *, size_t, uint32_t);
extern uint32_t chupa_blood_entities_bind(struct chupa_entity_binding *, size_t,
    uint32_t, const struct chupa_blood_entity_state *, size_t,
    const struct chupa_entity_snapshot *, size_t, const uint16_t *, size_t);

static struct chupa_blood_entity_state state_of(const struct chupa_entity_pool *pool)
{
    return (struct chupa_blood_entity_state){pool->capacity, pool->slots, pool->count};
}

static void store_state(struct chupa_entity_pool *pool, struct chupa_blood_entity_state s)
{
    pool->capacity = s.capacity;
    pool->slots = s.slots;
    pool->count = s.count;
}

int chupa_entity_pool_init(struct chupa_entity_pool *pool, struct chupa_entity_snapshot *dense,
                           uint32_t capacity, uint16_t *indices, uint32_t slots)
{
    if (!pool || !dense || !indices) return 0;
    struct chupa_blood_entity_state state = {0};
    if (!chupa_blood_entities_pool_init(&state, 1, dense, capacity, capacity,
                                        indices, slots, slots))
        return 0;
    pool->dense = dense;
    pool->indices = indices;
    store_state(pool, state);
    return 1;
}

uint32_t chupa_entity_find(const struct chupa_entity_pool *pool, uint32_t handle)
{
    if (!pool || !pool->dense || !pool->indices) return UINT32_MAX;
    struct chupa_blood_entity_state state = state_of(pool);
    return chupa_blood_entities_find(&state, 1, pool->dense, pool->capacity,
                                     pool->indices, pool->slots, handle);
}

int chupa_entity_insert(struct chupa_entity_pool *pool, const struct chupa_entity_snapshot *entity)
{
    if (!pool || !entity || !pool->dense || !pool->indices) return 0;
    struct chupa_blood_entity_state state = state_of(pool);
    uint32_t ok = chupa_blood_entities_insert(&state, 1, pool->dense, pool->capacity,
        pool->indices, pool->slots, entity);
    store_state(pool, state);
    return (int)ok;
}

int chupa_entity_remove(struct chupa_entity_pool *pool, uint32_t handle)
{
    if (!pool || !pool->dense || !pool->indices) return 0;
    struct chupa_blood_entity_state state = state_of(pool);
    uint32_t ok = chupa_blood_entities_remove(&state, 1, pool->dense, pool->capacity,
        pool->indices, pool->slots, handle);
    store_state(pool, state);
    return (int)ok;
}

int chupa_entity_bind(struct chupa_entity_binding *slots, uint32_t capacity,
                      const struct chupa_entity_pool *pool)
{
    if (!pool || !pool->dense || !pool->indices) return 0;
    struct chupa_blood_entity_state state = state_of(pool);
    return (int)chupa_blood_entities_bind(slots, capacity, capacity, &state, 1,
        pool->dense, pool->capacity, pool->indices, pool->slots);
}

#else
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
#endif
