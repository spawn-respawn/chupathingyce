#ifdef CHUPA_BLOOD_ASSETS
#include "bitmap_catalog.h"
#include "sample_catalog.h"
#include <stdint.h>

extern int chupa_blood_media_bitmap_read(uint64_t catalog, uint32_t offset,
    uint32_t size, uint64_t out);
extern uint64_t chupa_blood_media_bitmap_find(uint64_t catalog, uint32_t tag,
    uint32_t image);
extern int chupa_blood_media_sample_read(uint64_t catalog, uint32_t offset,
    uint32_t size, uint64_t out);
extern uint64_t chupa_blood_media_sample_find(uint64_t catalog, uint32_t tag,
    uint32_t range, uint32_t permutation);
extern uint64_t chupa_blood_media_bitmap_close(uint64_t catalog);
extern uint64_t chupa_blood_media_sample_close(uint64_t catalog);

void bitmap_catalog_close(struct bitmap_catalog *catalog)
{
    free((void *)(uintptr_t)chupa_blood_media_bitmap_close(
        (uint64_t)(uintptr_t)catalog));
}

const struct chupa_bitmap *bitmap_catalog_find(const struct bitmap_catalog *catalog,
                                               uint32_t tag, uint32_t image)
{
    return (const struct chupa_bitmap *)(uintptr_t)chupa_blood_media_bitmap_find(
        (uint64_t)(uintptr_t)catalog, tag, image);
}

int bitmap_catalog_read(const struct bitmap_catalog *catalog, uint32_t offset, uint32_t size, void *out)
{
    return chupa_blood_media_bitmap_read((uint64_t)(uintptr_t)catalog, offset, size,
        (uint64_t)(uintptr_t)out) ? 1 : 0;
}

void sample_catalog_close(struct sample_catalog *catalog)
{
    free((void *)(uintptr_t)chupa_blood_media_sample_close(
        (uint64_t)(uintptr_t)catalog));
}

const struct chupa_sample *sample_catalog_find(const struct sample_catalog *catalog,
                                               uint32_t tag, uint32_t range, uint32_t permutation)
{
    return (const struct chupa_sample *)(uintptr_t)chupa_blood_media_sample_find(
        (uint64_t)(uintptr_t)catalog, tag, range, permutation);
}

int sample_catalog_read(const struct sample_catalog *catalog, uint32_t offset, uint32_t size, void *out)
{
    return chupa_blood_media_sample_read((uint64_t)(uintptr_t)catalog, offset, size,
        (uint64_t)(uintptr_t)out) ? 1 : 0;
}
#else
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
    free((void *)(uintptr_t)chupa_blood_media_sample_close(
        (uint64_t)(uintptr_t)catalog));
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
#endif
