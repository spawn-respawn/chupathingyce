#ifdef CHUPA_BLOOD_MEMORY
#include "block_pool.h"
#include "../entities/handle.h"
#include <string.h>

struct chupa_blood_block_state {
    uint32_t capacity, free_bytes, end;
    uint16_t count, first, last;
};
struct chupa_blood_block_op {
    uint32_t ok, free_bytes, end, first, last;
};
struct chupa_blood_block_compact { uint32_t ok, end; };
struct chupa_blood_block_query { uint32_t ok, offset, length; };

extern uint32_t chupa_blood_memory_blocks_init(struct chupa_blood_block_state *,
    size_t, struct chupa_block *, size_t, uint32_t, uint16_t);
extern struct chupa_blood_block_query chupa_blood_memory_block_get(
    const struct chupa_block *, size_t, uint32_t, uint32_t);
extern struct chupa_blood_block_op chupa_blood_memory_block_allocate(
    struct chupa_blood_block_state *, size_t, unsigned char *, size_t,
    struct chupa_block *, size_t, uint32_t, uint32_t);
extern struct chupa_blood_block_op chupa_blood_memory_block_free(
    struct chupa_blood_block_state *, size_t, struct chupa_block *, size_t, uint32_t);
extern struct chupa_blood_block_op chupa_blood_memory_block_resize(
    struct chupa_blood_block_state *, size_t, unsigned char *, size_t,
    struct chupa_block *, size_t, uint32_t, uint32_t);
extern struct chupa_blood_block_compact chupa_blood_memory_blocks_compact(
    struct chupa_blood_block_state *, size_t, unsigned char *, size_t,
    struct chupa_block *, size_t);

static struct chupa_blood_block_state state_of(const struct chupa_block_pool *p)
{
    return (struct chupa_blood_block_state){
        .capacity = p->capacity, .free_bytes = p->free_bytes, .end = p->end,
        .count = p->count, .first = p->first, .last = p->last,
    };
}

static void store_state(struct chupa_block_pool *p, struct chupa_blood_block_state s)
{
    p->capacity = s.capacity;
    p->free_bytes = s.free_bytes;
    p->end = s.end;
    p->count = s.count;
    p->first = s.first;
    p->last = s.last;
}

int chupa_blocks_init(struct chupa_block_pool *p, void *bytes, uint32_t capacity,
                      struct chupa_block *slots, uint16_t count)
{
    if (!p || !bytes || !slots) return 0;
    struct chupa_blood_block_state state = {0};
    if (!chupa_blood_memory_blocks_init(&state, 1, slots, count, capacity, count))
        return 0;
    p->bytes = bytes;
    p->slots = slots;
    store_state(p, state);
    return 1;
}

struct chupa_blood_block_query block_get(const struct chupa_block_pool *p, uint32_t owner)
{
    struct chupa_blood_block_query q = {0};
    if (!p || !p->slots) return q;
    q = chupa_blood_memory_block_get(p->slots, p->count, p->count, owner);
    return q;
}

void *chupa_block_get(const struct chupa_block_pool *p, uint32_t owner, uint32_t *length)
{
    struct chupa_blood_block_query q = block_get(p, owner);
    if (!q.ok) return NULL;
    if (length) *length = q.length;
    return p->bytes + q.offset;
}

int chupa_block_allocate(struct chupa_block_pool *p, uint32_t owner, uint32_t length)
{
    if (!p || !p->bytes || !p->slots) return 0;
    struct chupa_blood_block_state state = state_of(p);
    struct chupa_blood_block_op result = chupa_blood_memory_block_allocate(
        &state, 1, p->bytes, p->capacity, p->slots, p->count, owner, length);
    if (!result.ok) return 0;
    store_state(p, state);
    return 1;
}

int chupa_block_free(struct chupa_block_pool *p, uint32_t owner)
{
    if (!p || !p->slots) return 0;
    struct chupa_blood_block_state state = state_of(p);
    struct chupa_blood_block_op result = chupa_blood_memory_block_free(
        &state, 1, p->slots, p->count, owner);
    if (!result.ok) return 0;
    store_state(p, state);
    return 1;
}

int chupa_block_resize(struct chupa_block_pool *p, uint32_t owner, uint32_t length)
{
    if (!p || !p->bytes || !p->slots) return 0;
    struct chupa_blood_block_state state = state_of(p);
    struct chupa_blood_block_op result = chupa_blood_memory_block_resize(
        &state, 1, p->bytes, p->capacity, p->slots, p->count, owner, length);
    if (!result.ok) return 0;
    store_state(p, state);
    return 1;
}

void chupa_blocks_compact(struct chupa_block_pool *p)
{
    if (!p || !p->bytes || !p->slots) return;
    struct chupa_blood_block_state state = state_of(p);
    struct chupa_blood_block_compact result = chupa_blood_memory_blocks_compact(
        &state, 1, p->bytes, p->capacity, p->slots, p->count);
    if (result.ok) store_state(p, state);
}

#else
#include "block_pool.h"
#include "../entities/handle.h"
#include <string.h>

static uint32_t charge(uint32_t length)
{
    return (length + 3u) & ~3u;
}

int chupa_blocks_init(struct chupa_block_pool *p, void *bytes, uint32_t capacity,
                      struct chupa_block *slots, uint16_t count)
{
    if (!p || !bytes || !capacity || capacity % 4 || !slots || !count) return 0;
    memset(slots, 0, sizeof(*slots) * count);
    *p = (struct chupa_block_pool){bytes, slots, capacity, capacity, 0, count, UINT16_MAX, UINT16_MAX};
    return 1;
}

static struct chupa_block *lookup(const struct chupa_block_pool *p, uint32_t owner)
{
    uint16_t id = chupa_entity_slot(owner);
    if (!chupa_entity_generation(owner) || id >= p->count || p->slots[id].owner != owner) return NULL;
    return &p->slots[id];
}

void *chupa_block_get(const struct chupa_block_pool *p, uint32_t owner, uint32_t *length)
{
    const struct chupa_block *block = lookup(p, owner);
    if (!block) return NULL;
    if (length) *length = block->length;
    return p->bytes + block->offset;
}

int chupa_block_allocate(struct chupa_block_pool *p, uint32_t owner, uint32_t length)
{
    uint16_t id = chupa_entity_slot(owner);
    if (!chupa_entity_generation(owner) || id >= p->count || p->slots[id].owner ||
        !length || length > p->capacity - p->end) return 0;
    p->slots[id] = (struct chupa_block){owner, p->end, length, p->last, UINT16_MAX};
    if (p->last == UINT16_MAX) p->first = id;
    else p->slots[p->last].next = id;
    p->last = id;
    memset(p->bytes + p->end, 0, length);
    p->end += charge(length);
    p->free_bytes -= charge(length);
    return 1;
}

int chupa_block_free(struct chupa_block_pool *p, uint32_t owner)
{
    struct chupa_block *block = lookup(p, owner);
    if (!block) return 0;
    if (block->prev == UINT16_MAX) p->first = block->next;
    else p->slots[block->prev].next = block->next;
    if (block->next == UINT16_MAX) {
        p->last = block->prev;
        p->end = 0;
        if (p->last != UINT16_MAX) {
            const struct chupa_block *tail = &p->slots[p->last];
            p->end = tail->offset + charge(tail->length);
        }
    } else p->slots[block->next].prev = block->prev;
    p->free_bytes += charge(block->length);
    *block = (struct chupa_block){0};
    return 1;
}

int chupa_block_resize(struct chupa_block_pool *p, uint32_t owner, uint32_t length)
{
    struct chupa_block *block = lookup(p, owner);
    if (!block || !length || length > p->capacity) return 0;
    uint32_t limit = block->next == UINT16_MAX ? p->capacity : p->slots[block->next].offset;
    uint32_t old = block->length;
    if (length > limit - block->offset) {
        /* Match the legacy move-to-tail policy. Check before unlinking so
         * failed growth never changes payloads, order or free space. */
        if (length > p->capacity - p->end) return 0;
        uint32_t source = block->offset;
        if (!chupa_block_free(p, owner) || !chupa_block_allocate(p, owner, length)) return 0;
        memcpy(p->bytes + block->offset, p->bytes + source, old);
        return 1;
    }
    if (length > old) memset(p->bytes + block->offset + old, 0, length - old);
    p->free_bytes = p->free_bytes + charge(old) - charge(length);
    block->length = length;
    if (block->next == UINT16_MAX) p->end = block->offset + charge(length);
    return 1;
}

void chupa_blocks_compact(struct chupa_block_pool *p)
{
    uint32_t end = 0;
    for (uint16_t id = p->first; id != UINT16_MAX; id = p->slots[id].next) {
        struct chupa_block *block = &p->slots[id];
        memmove(p->bytes + end, p->bytes + block->offset, block->length);
        block->offset = end;
        end += charge(block->length);
    }
    p->end = end;
}
#endif
