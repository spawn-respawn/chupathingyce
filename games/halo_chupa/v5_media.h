#ifndef HALO_V5_MEDIA_H
#define HALO_V5_MEDIA_H

#include "../halo/assets/media/bitmap_catalog.h"
#include "../halo/assets/media/sample_catalog.h"

/* Transitional tag readers. Native catalogs do not depend on tag layouts. */
int bitmap_catalog_open(struct bitmap_catalog *out, const unsigned char *tags,
                        uint32_t bytes, struct chupa_asset_source pixels);
int sample_catalog_open(struct sample_catalog *out, const unsigned char *tags, uint32_t bytes,
                        uint32_t bank_start, struct chupa_asset_source samples);

#endif
