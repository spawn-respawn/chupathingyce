/* Shared by native media and the transitional v5 importers. */
#include "bitmap_catalog.h"
#include "sample_catalog.h"
#include <stdlib.h>

void bitmap_catalog_close(struct bitmap_catalog *catalog)
{
    free(catalog->entries);
    *catalog = (struct bitmap_catalog){0};
}

const struct chupa_bitmap *bitmap_catalog_find(const struct bitmap_catalog *catalog,
                                               uint32_t tag, uint32_t image)
{
    uint32_t lo = 0, hi = catalog->count;
    while (lo < hi) {
        uint32_t mid = lo+(hi-lo)/2;
        const struct chupa_bitmap *b = &catalog->entries[mid];
        if (b->tag == tag && b->image == image) return b;
        if (b->tag < tag || (b->tag == tag && b->image < image)) lo = mid+1;
        else hi = mid;
    }
    return NULL;
}

int bitmap_catalog_read(const struct bitmap_catalog *catalog, uint32_t offset, uint32_t size, void *out)
{
    uint32_t lo = 0, hi = catalog->count;
    while (lo < hi) {
        uint32_t mid = lo+(hi-lo)/2;
        uint32_t index = catalog->entries[0].offset > catalog->entries[catalog->count-1].offset ?
            catalog->count-1-mid : mid;
        const struct chupa_bitmap *b = &catalog->entries[index];
        if (offset < b->offset) hi = mid;
        else if (offset-b->offset >= b->bytes) lo = mid+1;
        else return size && size <= b->bytes-(offset-b->offset) &&
                    chupa_asset_read(&catalog->pixels,offset,out,size);
    }
    return 0;
}

void sample_catalog_close(struct sample_catalog *catalog)
{
    free(catalog->entries);
    *catalog = (struct sample_catalog){0};
}

const struct chupa_sample *sample_catalog_find(const struct sample_catalog *catalog,
                                              uint32_t tag, uint32_t range, uint32_t permutation)
{
    uint32_t lo = 0, hi = catalog->count;
    while (lo < hi) {
        uint32_t mid = lo+(hi-lo)/2;
        const struct chupa_sample *s = &catalog->entries[mid];
        if (s->tag == tag && s->range == range && s->permutation == permutation) return s;
        if (s->tag != tag ? s->tag < tag : s->range != range ? s->range < range : s->permutation < permutation)
            lo = mid+1;
        else hi = mid;
    }
    return NULL;
}

int sample_catalog_read(const struct sample_catalog *catalog, uint32_t offset, uint32_t size, void *out)
{
    uint32_t lo = 0, hi = catalog->count;
    while (lo < hi) {
        uint32_t mid = lo+(hi-lo)/2;
        const struct chupa_sample *s = &catalog->entries[mid];
        if (offset < s->offset) hi = mid;
        else if (offset-s->offset >= s->bytes) lo = mid+1;
        else return size && size <= s->bytes-(offset-s->offset) &&
                    chupa_asset_read(&catalog->samples,offset,out,size);
    }
    return 0;
}
