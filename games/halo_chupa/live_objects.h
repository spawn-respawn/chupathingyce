#ifndef HALO_LIVE_OBJECTS_H
#define HALO_LIVE_OBJECTS_H

#include "../halo/gameplay/objects/object_header.h"
#include "object_store.h"

/* Keep the game's pointer-bearing header ABI. Only a handle owns a block;
 * the pointer is derived. The historical block prefix remains charged so
 * that allocation failures, fragmentation and GC thresholds do not change. */
struct halo_live_objects {
    struct halo_object_store store;
    struct data_array *image_headers;
    struct memory_pool *image_blocks;
    uint32_t prefix;
};

extern struct halo_live_objects chupa_objects;

int halo_live_init(struct halo_live_objects *world, struct object_header_datum *rows,
                   struct chupa_block *slots, uint16_t count, void *bytes, uint32_t capacity,
                   uint32_t prefix, uint16_t seed);
uint32_t halo_live_new(struct halo_live_objects *world, uint32_t requested, int16_t size);
int halo_live_resize(struct halo_live_objects *world, uint32_t id, int16_t size);
int halo_live_delete(struct halo_live_objects *world, uint32_t id);
void halo_live_compact(struct halo_live_objects *world);
void halo_live_rebind(struct halo_live_objects *world);

static inline struct object_header_datum *halo_live_rows(const struct halo_live_objects *world)
{
    return (struct object_header_datum *)world->store.headers.records;
}

/* HOB1: same-map object region, including physical holes. The wire buffer
 * must be disjoint from live storage and immutable throughout restore.
 * Call only at a simulation barrier with the matching external pools. */
size_t halo_objects_save(unsigned char *out, size_t capacity);
int halo_objects_restore(const unsigned char *in, size_t bytes);

/* Register after widgets, actors and effects. The shared object scratch and borrowed
 * wire remain reserved until publication or abandonment at this barrier. */
struct chupa_region;
struct halo_object_candidate {
    const struct chupa_datum_pool *widgets, *actors, *swarms;
    const struct chupa_datum_pool *live_effects, *effects;
    const unsigned char *wire;
    size_t bytes;
    uint32_t high, used;
};
void halo_objects_region(struct chupa_region *region, struct halo_object_candidate *candidate);

/* Converted shell image boundary, after generic array and pool validation. */
int halo_objects_capture_image(void);
int halo_objects_validate_image(const struct data_array *array, const struct memory_pool *pool,
                                const struct chupa_datum_pool *widgets, const struct chupa_datum_pool *actors);
void halo_objects_publish_image(void);

#endif
