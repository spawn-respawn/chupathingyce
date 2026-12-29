#include "live_objects.h"

struct halo_live_objects chupa_objects;

int halo_live_init(struct halo_live_objects *world, struct object_header_datum *rows,
                   struct chupa_block *slots, uint16_t count, void *bytes, uint32_t capacity,
                   uint32_t prefix, uint16_t seed)
{
    if (!world || !prefix || prefix % 4 || prefix >= capacity || capacity > INT32_MAX) return 0;
    world->prefix = prefix;
    return chupa_blocks_init(&world->store.blocks, bytes, capacity, slots, count) &&
           chupa_datum_init(&world->store.headers, rows, sizeof(*rows)*count, count, sizeof(*rows), seed);
}

static void bind(struct halo_live_objects *world, uint16_t slot)
{
    const struct chupa_block_pool *blocks = &world->store.blocks;
    const struct chupa_block *block = blocks->slots + slot;
    struct object_header_datum *row = halo_live_rows(world) + slot;
    row->data_size = (int16_t)(block->length - world->prefix);
    row->datum = (struct object_datum *)(blocks->bytes + block->offset + world->prefix);
}

uint32_t halo_live_new(struct halo_live_objects *world, uint32_t requested, int16_t size)
{
    if (size <= 0) return UINT32_MAX;
    struct chupa_datum_pool *headers = &world->store.headers;
    uint32_t id = requested == UINT32_MAX ? chupa_datum_new(headers) : chupa_datum_new_at(headers, requested);
    if (id == UINT32_MAX) return id;
    /* A failed block allocation still consumes a generation in Halo. */
    if (!chupa_block_allocate(&world->store.blocks, id, world->prefix + size)) {
        chupa_datum_delete(headers, id);
        return UINT32_MAX;
    }
    bind(world, chupa_entity_slot(id));
    return id;
}

int halo_live_resize(struct halo_live_objects *world, uint32_t id, int16_t size)
{
    if (size <= 0 || !chupa_datum_get(&world->store.headers, id) ||
        !chupa_block_resize(&world->store.blocks, id, world->prefix + size)) return 0;
    bind(world, chupa_entity_slot(id));
    return 1;
}

int halo_live_delete(struct halo_live_objects *world, uint32_t id)
{
    struct object_header_datum *row = chupa_datum_get(&world->store.headers, id);
    if (!row || !chupa_block_free(&world->store.blocks, id)) return 0;
    row->datum = NULL;
    row->flags = 0;
    return chupa_datum_delete(&world->store.headers, id);
}

void halo_live_rebind(struct halo_live_objects *world)
{
    const struct chupa_block_pool *blocks = &world->store.blocks;
    for (uint16_t i = blocks->first; i != UINT16_MAX; i = blocks->slots[i].next) bind(world, i);
}

void halo_live_compact(struct halo_live_objects *world)
{
    struct chupa_block_pool *blocks = &world->store.blocks;
    if (blocks->end == blocks->capacity - blocks->free_bytes) return;
    chupa_blocks_compact(blocks);
    halo_live_rebind(world);
}
