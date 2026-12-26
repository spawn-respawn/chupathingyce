#ifndef CHUPA_ENTITIES_SNAPSHOT_H
#define CHUPA_ENTITIES_SNAPSHOT_H

#include "handle.h"

/* One complete presentation frame, in caller-selected world units. No game
 * addresses or GPU resources. Handle includes both slot and generation. */
struct chupa_entity_snapshot {
    uint32_t handle, definition;
    float world[16]; /* column-major local-to-world transform */
};

/* Caller owns both arrays and supplies generations. Clear drops all rows in
 * constant time. Removal moves the last row, invalidating dense indices.
 * Treat fields as read-only after initialization; find returns UINT32_MAX
 * on a stale or absent handle. At most 65536 addressable slots. */
struct chupa_entity_pool {
    struct chupa_entity_snapshot *dense;
    uint16_t *indices;
    uint32_t capacity, slots, count;
};
int chupa_entity_pool_init(struct chupa_entity_pool *pool, struct chupa_entity_snapshot *dense,
                           uint32_t capacity, uint16_t *indices, uint32_t slots);
static inline void chupa_entity_clear(struct chupa_entity_pool *pool) { pool->count = 0; }
uint32_t chupa_entity_find(const struct chupa_entity_pool *pool, uint32_t handle);
int chupa_entity_insert(struct chupa_entity_pool *pool, const struct chupa_entity_snapshot *entity);
int chupa_entity_remove(struct chupa_entity_pool *pool, uint32_t handle);

/* Caller preassigns a definition to each presentation slot and zeroes the
 * other fields. source is 1 + the current snapshot index, or 0 when hidden.
 * Reset slots on level changes. Each frame replaces all prior visibility. */
enum { CHUPA_ENTITY_BATCH_LIMIT = 256 };
struct chupa_entity_binding {
    uint32_t definition, handle, source;
};

/* Retain matching identities before assigning new ones. No allocations.
 * Insertion rejects duplicate slots and nonfinite transforms. Insufficient
 * matching capacity returns 0 without changing any binding. */
int chupa_entity_bind(struct chupa_entity_binding *slots, uint32_t capacity,
                      const struct chupa_entity_pool *pool);

#endif
