/* Only this adapter needs v5 bitmap field offsets. No guest address survives open. */
#include "bitmap_catalog.h"
#include "banks.h"
#include <stdlib.h>

enum { HEADER = 36, TAG_ENTRY = 32, GROUP = 108, IMAGE = 48 };

static const unsigned char *resolve(const unsigned char *tags, uint32_t bytes,
                                    uint32_t address, uint32_t length)
{
    uint32_t base = content_u32le(tags) - HEADER;
    if (address < base || !chupa_asset_range_valid(bytes,address-base,length)) return NULL;
    return tags + (address-base);
}

/* First pass sizes the allocation. A second pass decodes the immutable records.
 * Limit total work even if many groups alias the same image array. */
static int scan(struct bitmap_catalog *catalog, const unsigned char *tags, uint32_t bytes)
{
    uint32_t groups = content_u32le(tags+12), count = 0, cursor = 0;
    if (groups > UINT16_MAX || groups > (bytes-HEADER)/TAG_ENTRY) return 0;
    for (uint32_t tag = 0; tag < groups; tag++) {
        const unsigned char *entry = tags + HEADER + tag*TAG_ENTRY;
        if (memcmp(entry,"mtib",4)) continue;
        const unsigned char *group = resolve(tags,bytes,content_u32le(entry+20),GROUP);
        if (!group) return 0;
        uint32_t n = content_u32le(group+96);
        if (!n) continue;
        if (n > UINT16_MAX || n > bytes/IMAGE-count) return 0;
        const unsigned char *items = resolve(tags,bytes,content_u32le(group+100),n*IMAGE);
        if (!items) return 0;
        if (!catalog->entries) {
            count += n;
            continue;
        }
        if (n > catalog->count-count) return 0;
        for (uint32_t image = 0; image < n; image++) {
            const unsigned char *p = items + image*IMAGE;
            struct chupa_bitmap b = {
                .tag=tag, .image=image, .offset=cursor, .bytes=content_u32le(p+28),
                .width=content_u16le(p+4), .height=content_u16le(p+6), .depth=content_u16le(p+8),
                .type=content_u16le(p+10), .format=content_u16le(p+12),
                .flags=content_u16le(p+14), .mipmaps=content_u16le(p+20)
            };
            /* The importer appends nonempty payloads in tag/image order. */
            if (memcmp(p,"mtib",4) || !b.width || !b.height || !b.depth ||
                (b.bytes && content_u32le(p+24) != BANK_BASE+cursor) ||
                !chupa_asset_range_valid(catalog->pixels.bytes,cursor,b.bytes)) return 0;
            catalog->entries[count++] = b;
            cursor += b.bytes;
        }
    }
    if (catalog->entries) return count == catalog->count && cursor == catalog->pixels.bytes;
    catalog->count = count;
    return count || !catalog->pixels.bytes;
}

int bitmap_catalog_open(struct bitmap_catalog *out, const unsigned char *tags,
                        uint32_t bytes, struct chupa_asset_source pixels)
{
    struct bitmap_catalog catalog = {.pixels=pixels};
    if (!out || !tags || bytes < HEADER || bytes > TAG_LIMIT || memcmp(tags+32,"sgat",4) ||
        content_u32le(tags) < HEADER || pixels.bytes > BANK_LIMIT-BANK_BASE || !pixels.read_at ||
        !scan(&catalog,tags,bytes)) return 0;
    if (catalog.count) {
        catalog.entries = calloc(catalog.count,sizeof(*catalog.entries));
        if (!catalog.entries || !scan(&catalog,tags,bytes)) {
            free(catalog.entries);
            return 0;
        }
    }
    *out = catalog;
    return 1;
}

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
        const struct chupa_bitmap *b = &catalog->entries[mid];
        if (offset < b->offset) hi = mid;
        else if (offset-b->offset >= b->bytes) lo = mid+1;
        else return size && size <= b->bytes-(offset-b->offset) &&
                    chupa_asset_read(&catalog->pixels,offset,out,size);
    }
    return 0;
}
