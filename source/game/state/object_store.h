#ifndef HALO_OBJECT_STORAGE_H
#define HALO_OBJECT_STORAGE_H

#include "../../../engine/entities/datum.h"
#include "../../../engine/memory/block_pool.h"

struct halo_object_store {
    struct chupa_datum_pool headers;
    struct chupa_block_pool blocks;
};

#endif
