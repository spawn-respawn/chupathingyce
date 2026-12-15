#ifndef CHUPA_BITMAP_CATALOG_H
#define CHUPA_BITMAP_CATALOG_H

#include "../../engine/assets/asset_source.h"
#include "chupa_library.h"

/* Entries are ordered by both (tag slot, image) and pixel bank offset.
 * The catalog owns its entries but borrows the verified pixel source. */
struct bitmap_catalog {
    struct chupa_asset_source pixels;
    struct chupa_bitmap *entries;
    uint32_t count;
};

int bitmap_catalog_open(struct bitmap_catalog *out, const unsigned char *tags,
                        uint32_t bytes, struct chupa_asset_source pixels);
void bitmap_catalog_close(struct bitmap_catalog *catalog);
const struct chupa_bitmap *bitmap_catalog_find(const struct bitmap_catalog *catalog,
                                               uint32_t tag, uint32_t image);
int bitmap_catalog_read(const struct bitmap_catalog *catalog, uint32_t offset, uint32_t size, void *out);

#endif
