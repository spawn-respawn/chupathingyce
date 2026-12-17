#ifndef CHUPA_HALO_OBJECT_STORE_H
#define CHUPA_HALO_OBJECT_STORE_H

#include "../../engine/entities/datum.h"
#include "../../engine/memory/block_pool.h"

/* Prototype only. The header handle also owns its block; no back-pointer.
 * Payloads are pointer-free bytes, NOT legacy object_datum images. */
struct halo_object_header {
    uint16_t generation;
    uint8_t flags, type;
    int16_t cluster;
    uint16_t size;
};

struct halo_object_store {
    struct chupa_datum_pool headers;
    struct chupa_block_pool blocks;
};

int halo_objects_init(struct halo_object_store *store, struct halo_object_header *headers,
                      struct chupa_block *blocks, uint16_t count, void *bytes, uint32_t capacity);
uint32_t halo_object_new(struct halo_object_store *store, uint8_t type, uint16_t size);
int halo_object_resize(struct halo_object_store *store, uint32_t id, uint16_t size);
int halo_object_delete(struct halo_object_store *store, uint32_t id);

#endif
