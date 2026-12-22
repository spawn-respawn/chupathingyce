#ifndef CHUPA_BITMAP_CATALOG_H
#define CHUPA_BITMAP_CATALOG_H

#include "../../../../engine/assets/asset_source.h"
#include "records.h"
#include <stdbool.h>

/* Entries ordered by (resource, image). Physical order is reversed for KTX2.
 * Owns entries, borrows pixels. For KTX2 image is the mip (0 = full size).
 * Type 2 spans six contiguous, equally sized Xbox faces per mip. */
struct bitmap_catalog {
    struct chupa_asset_source pixels;
    struct chupa_bitmap *entries;
    uint32_t count;
};

int bitmap_catalog_ktx2(struct bitmap_catalog *out, uint32_t key, struct chupa_asset_source pixels);
struct chupa_texture3;
bool halo_texture_ktx2(uint32_t key, const void *bytes, size_t size,
                       size_t *remaining_pixels, struct chupa_texture3 *out);
void bitmap_catalog_close(struct bitmap_catalog *catalog);
const struct chupa_bitmap *bitmap_catalog_find(const struct bitmap_catalog *catalog,
                                               uint32_t tag, uint32_t image);
int bitmap_catalog_read(const struct bitmap_catalog *catalog, uint32_t offset, uint32_t size, void *out);

#endif
