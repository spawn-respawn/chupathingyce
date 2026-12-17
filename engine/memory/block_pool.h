#ifndef CHUPA_BLOCK_POOL_H
#define CHUPA_BLOCK_POOL_H

#include <stdint.h>

/* One movable byte span per full datum handle. Metadata and storage are
 * disjoint, caller-owned, and fixed for the pool lifetime. Allocation uses
 * the tail; compact explicitly to reclaim interior holes. Lengths are logical
 * bytes; storage charges round up to four. Borrow only until the next mutation. */
struct chupa_block {
    uint32_t owner, offset, length;
    uint16_t prev, next;
};

struct chupa_block_pool {
    unsigned char *bytes;
    struct chupa_block *slots;
    uint32_t capacity, free_bytes, end;
    uint16_t count, first, last;
};

int chupa_blocks_init(struct chupa_block_pool *p, void *bytes, uint32_t capacity,
                      struct chupa_block *slots, uint16_t count);
int chupa_block_allocate(struct chupa_block_pool *p, uint32_t owner, uint32_t length);
int chupa_block_resize(struct chupa_block_pool *p, uint32_t owner, uint32_t length);
int chupa_block_free(struct chupa_block_pool *p, uint32_t owner);
void *chupa_block_get(const struct chupa_block_pool *p, uint32_t owner, uint32_t *length);
void chupa_blocks_compact(struct chupa_block_pool *p);

#endif
