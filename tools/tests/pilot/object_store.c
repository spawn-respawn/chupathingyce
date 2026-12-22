#include "object_store.h"

int halo_objects_init(struct halo_object_store *store, struct halo_object_header *headers,
                      struct chupa_block *blocks, uint16_t count, void *bytes, uint32_t capacity)
{
    return store && headers && chupa_blocks_init(&store->blocks, bytes, capacity, blocks, count) &&
           chupa_datum_init(&store->headers, headers, (size_t)count * sizeof(*headers),
                            count, sizeof(*headers), 0x8000);
}

uint32_t halo_object_new(struct halo_object_store *store, uint8_t type, uint16_t size)
{
    if (!size || size > store->blocks.capacity - store->blocks.end) return UINT32_MAX;
    uint32_t id = chupa_datum_new(&store->headers);
    if (id == UINT32_MAX) return id;
    if (!chupa_block_allocate(&store->blocks, id, size)) {
        if (!chupa_datum_delete(&store->headers, id)) return UINT32_MAX;
        return UINT32_MAX;
    }
    struct halo_object_header *header = chupa_datum_get(&store->headers, id);
    header->type = type;
    header->cluster = -1;
    header->size = size;
    return id;
}

int halo_object_resize(struct halo_object_store *store, uint32_t id, uint16_t size)
{
    struct halo_object_header *header = chupa_datum_get(&store->headers, id);
    if (!header || !chupa_block_resize(&store->blocks, id, size)) return 0;
    header->size = size;
    return 1;
}

int halo_object_delete(struct halo_object_store *store, uint32_t id)
{
    if (!chupa_datum_get(&store->headers, id) || !chupa_block_free(&store->blocks, id)) return 0;
    return chupa_datum_delete(&store->headers, id);
}
