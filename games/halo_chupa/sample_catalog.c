/* Decode v5 sound definitions once. Playback and codec selection stay with the caller. */
#include "sample_catalog.h"
#include "v5_tags.h"
#include <stdlib.h>

enum { SOUND = 164, PITCH_RANGE = 72, PERMUTATION = 124 };

/* Count first, then populate in importer order. Bound both nested walks even
 * when several definitions refer to the same range or permutation array. */
static int scan(struct sample_catalog *catalog, const struct v5_tags *tags, uint32_t bank_start)
{
    uint32_t count = 0, cursor = 0, ranges_left = tags->bytes/PITCH_RANGE;
    for (uint32_t tag = 0; tag < tags->count; tag++) {
        const unsigned char *entry = tags->data + V5_HEADER + tag*V5_ENTRY;
        if (memcmp(entry,"!dns",4)) continue;
        const unsigned char *sound = v5_resolve(tags,content_u32le(entry+20),SOUND);
        if (!sound) return 0;
        uint32_t ranges = content_u32le(sound+152);
        if (!ranges) continue;
        if (ranges > UINT16_MAX || ranges > ranges_left) return 0;
        ranges_left -= ranges;
        const unsigned char *pitch = v5_resolve(tags,content_u32le(sound+156),ranges*PITCH_RANGE);
        uint16_t rate = content_u16le(sound+6), encoding = content_u16le(sound+108);
        if (!pitch || rate > 1 || encoding > 1) return 0;
        for (uint32_t range = 0; range < ranges; range++) {
            const unsigned char *r = pitch + range*PITCH_RANGE;
            uint32_t n = content_u32le(r+60);
            if (!n) continue;
            if (n > UINT16_MAX || n > tags->bytes/PERMUTATION-count) return 0;
            const unsigned char *items = v5_resolve(tags,content_u32le(r+64),n*PERMUTATION);
            if (!items) return 0;
            if (!catalog->entries) {
                count += n;
                continue;
            }
            if (n > catalog->count-count) return 0;
            for (uint32_t i = 0; i < n; i++) {
                const unsigned char *p = items + i*PERMUTATION;
                uint16_t next = content_u16le(p+42);
                uint32_t bytes = content_u32le(p+64);
                if (next != UINT16_MAX && (next > INT16_MAX || next >= n)) return 0;
                if (bytes && content_u32le(p+72) != bank_start+cursor) return 0;
                if (!chupa_asset_range_valid(catalog->samples.bytes,cursor,bytes)) return 0;
                catalog->entries[count++] = (struct chupa_sample){
                    .tag=tag, .range=range, .permutation=i, .offset=cursor, .bytes=bytes,
                    .rate_hz=rate ? 44100 : 22050, .channels=encoding+1,
                    .compression=content_u16le(p+40), .next=next == UINT16_MAX ? -1 : (int32_t)next
                };
                cursor += bytes;
            }
        }
    }
    if (catalog->entries) return count == catalog->count && cursor == catalog->samples.bytes;
    catalog->count = count;
    return count || !catalog->samples.bytes;
}

int sample_catalog_open(struct sample_catalog *out, const unsigned char *tags, uint32_t bytes,
                        uint32_t bank_start, struct chupa_asset_source samples)
{
    struct v5_tags view;
    struct sample_catalog catalog = {.samples=samples};
    if (!out || !v5_tags_open(&view,tags,bytes) || bank_start < BANK_BASE || !samples.read_at ||
        !chupa_asset_range_valid(BANK_LIMIT,bank_start,samples.bytes) || !scan(&catalog,&view,bank_start)) return 0;
    if (catalog.count) {
        catalog.entries = calloc(catalog.count,sizeof(*catalog.entries));
        if (!catalog.entries || !scan(&catalog,&view,bank_start)) {
            free(catalog.entries);
            return 0;
        }
    }
    *out = catalog;
    return 1;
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
