#ifndef CHUPA_SAMPLE_CATALOG_H
#define CHUPA_SAMPLE_CATALOG_H

#include "../../../../engine/assets/asset_source.h"
#include "records.h"

/* Owns the decoded entries, borrows only the sample bank after open. */
struct sample_catalog {
    struct chupa_asset_source samples;
    struct chupa_sample *entries;
    uint32_t count;
};

int sample_catalog_wave(struct sample_catalog *out, uint32_t key, struct chupa_asset_source samples);
void sample_catalog_close(struct sample_catalog *catalog);
const struct chupa_sample *sample_catalog_find(const struct sample_catalog *catalog,
                                              uint32_t tag, uint32_t range, uint32_t permutation);
int sample_catalog_read(const struct sample_catalog *catalog, uint32_t offset, uint32_t size, void *out);

#endif
