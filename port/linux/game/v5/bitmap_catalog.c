/* Only this adapter needs v5 bitmap field offsets. No guest address survives open. */
#include "v5_media.h"
#include "v5_tags.h"
#include <stdlib.h>
#ifdef CHUPA_BLOOD_BITMAPS
#include <stdbool.h>
#include <stddef.h>

/* Must match @repr(C) chupa.halo_banks.CatalogResult: bool then u32. */
struct chupa_blood_catalog_result {
    bool valid;
    uint32_t count;
};
extern struct chupa_blood_catalog_result chupa_blood_halo_bitmap_catalog_prepare(
    const unsigned char *tags, size_t tags_bytes, uint64_t pixels_read_at,
    uint64_t pixels_bytes, unsigned char *out, size_t out_bytes);

int bitmap_catalog_open(struct bitmap_catalog *out, const unsigned char *tags,
                        uint32_t bytes, struct chupa_asset_source pixels)
{
    if (!out || !tags) return 0;
    struct chupa_blood_catalog_result result =
        chupa_blood_halo_bitmap_catalog_prepare(tags, bytes,
            pixels.read_at != NULL, pixels.bytes, NULL, 0);
    if (!result.valid) return 0;
    struct bitmap_catalog catalog = {.pixels = pixels};
    if (result.count) {
        catalog.entries = calloc(result.count, sizeof(*catalog.entries));
        if (!catalog.entries) return 0;
        struct chupa_blood_catalog_result filled = chupa_blood_halo_bitmap_catalog_prepare(
            tags, bytes, pixels.read_at != NULL, pixels.bytes,
            (unsigned char *)catalog.entries,
            (size_t)result.count * sizeof(*catalog.entries));
        if (!filled.valid || filled.count != result.count) {
            free(catalog.entries);
            return 0;
        }
        catalog.count = result.count;
    }
    *out = catalog;
    return 1;
}
#else

enum { GROUP = 108, IMAGE = 48 };

/* First pass sizes the allocation. A second pass decodes the immutable records.
 * Limit total work even if many groups alias the same image array. */
static int scan(struct bitmap_catalog *catalog, const struct v5_tags *tags)
{
    uint32_t count = 0, cursor = 0;
    for (uint32_t tag = 0; tag < tags->count; tag++) {
        const unsigned char *entry = tags->data + V5_HEADER + tag*V5_ENTRY;
        if (memcmp(entry,"mtib",4)) continue;
        const unsigned char *group = v5_resolve(tags,content_u32le(entry+20),GROUP);
        if (!group) return 0;
        uint32_t n = content_u32le(group+96);
        if (!n) continue;
        if (n > UINT16_MAX || n > tags->bytes/IMAGE-count) return 0;
        const unsigned char *items = v5_resolve(tags,content_u32le(group+100),n*IMAGE);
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
    struct v5_tags view;
    if (!out || !v5_tags_open(&view,tags,bytes) || pixels.bytes > BANK_LIMIT-BANK_BASE ||
        !pixels.read_at || !scan(&catalog,&view)) return 0;
    if (catalog.count) {
        catalog.entries = calloc(catalog.count,sizeof(*catalog.entries));
        if (!catalog.entries || !scan(&catalog,&view)) {
            free(catalog.entries);
            return 0;
        }
    }
    *out = catalog;
    return 1;
}

#endif
