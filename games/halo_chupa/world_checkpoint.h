#ifndef CHUPA_WORLD_CHECKPOINT_H
#define CHUPA_WORLD_CHECKPOINT_H

#include "object_store.h"
#include "../halo/gameplay/devices/device_group_store.h"
#include "../../engine/state/registry.h"

/* Native pilot, deliberately separate from the fixed legacy image. Initialize
 * both object stores with independent, equally sized buffers. Publication
 * swaps their backing allocations. Keep both alive for the session. */
struct halo_checkpoint {
    struct device_group_store *groups;
    struct device_group_store staged_groups;
    struct halo_object_store *objects, *staged_objects;
    void *scratch;
    size_t scratch_bytes;
    struct chupa_region regions[2];
    struct chupa_state state;
};

int halo_checkpoint_init(struct halo_checkpoint *checkpoint, struct device_group_store *groups,
                         struct halo_object_store *objects, struct halo_object_store *candidate,
                         void *scratch, size_t scratch_bytes);

#endif
