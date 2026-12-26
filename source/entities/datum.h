#ifndef CHUPA_ENTITIES_DATUM_H
#define CHUPA_ENTITIES_DATUM_H

#include "handle.h"
#include <stddef.h>

/* Stable caller-owned slots. The first two bytes of each record are the
 * native-endian generation (zero = free); payload follows. Only reset and
 * explicit restore invalidate all handles. A generation eventually wraps.
 * UINT32_MAX is never allocated. Capacity is at most UINT16_MAX. */
struct chupa_datum_pool {
    unsigned char *records;
    uint32_t stride;
    uint16_t capacity, cursor, end, live, next;
};

int chupa_datum_init(struct chupa_datum_pool *pool, void *records, size_t bytes,
                     uint32_t capacity, uint32_t stride, uint16_t seed);
void chupa_datum_reset(struct chupa_datum_pool *pool, uint16_t seed);
uint32_t chupa_datum_new(struct chupa_datum_pool *pool);
uint32_t chupa_datum_new_at(struct chupa_datum_pool *pool, uint32_t handle);
void *chupa_datum_get(const struct chupa_datum_pool *pool, uint32_t handle);
int chupa_datum_delete(struct chupa_datum_pool *pool, uint32_t handle);
/* Inclusive start slot. Returns a full handle or UINT32_MAX. */
uint32_t chupa_datum_scan(const struct chupa_datum_pool *pool, int32_t start, int direction);

#endif
