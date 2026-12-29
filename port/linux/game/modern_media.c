#include "bitmap_catalog.h"
#include "sample_catalog.h"
#include "../../../../engine/assets/media.h"
#include "../../../../engine/render/static_scene.h"
#include <stdlib.h>
#ifdef CHUPA_BLOOD_ASSETS
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

extern uint32_t chupa_blood_media_bitmap_catalog_ktx2(
    uint64_t token, uint64_t source_bytes, uint32_t key,
    unsigned char *out, size_t out_bytes);
extern bool chupa_blood_media_sample_catalog_wave(
    uint64_t token, uint64_t source_bytes, uint32_t key,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_media_texture_ktx2(
    uint64_t token, uint64_t source_bytes, uint32_t key, uint64_t remaining_pixels,
    uint32_t *meta, size_t meta_count, unsigned char *pixels, size_t pixels_bytes);

int bitmap_catalog_ktx2(struct bitmap_catalog *out, uint32_t key, struct chupa_asset_source pixels)
{
    if (!out || key == UINT32_MAX) return 0;
    uint64_t token = (uint64_t)(uintptr_t)&pixels;
    uint32_t count = chupa_blood_media_bitmap_catalog_ktx2(
        token, pixels.bytes, key, NULL, 0);
    if (!count) return 0;
    struct chupa_bitmap *rows = calloc(count, sizeof(*rows));
    if (!rows) return 0;
    uint32_t filled = chupa_blood_media_bitmap_catalog_ktx2(
        token, pixels.bytes, key, (unsigned char *)rows, (size_t)count * sizeof(*rows));
    if (filled != count) {
        free(rows);
        return 0;
    }
    *out = (struct bitmap_catalog){pixels, rows, count};
    return 1;
}

bool halo_texture_ktx2(uint32_t key, const void *bytes, size_t size,
                       size_t *remaining_pixels, struct chupa_texture3 *out)
{
    if (!bytes || !out || !remaining_pixels) return false;
    struct chupa_asset_source source = chupa_asset_memory(bytes, size);
    uint64_t token = (uint64_t)(uintptr_t)&source;
    uint32_t meta[4] = {0, 0, 0, 0};
    uint64_t allocation = chupa_blood_media_texture_ktx2(
        token, size, key, (uint64_t)*remaining_pixels, meta, 4, NULL, 0);
    if (!allocation || allocation > SIZE_MAX) return false;
    uint8_t *pixels = malloc((size_t)allocation);
    if (!pixels) return false;
    uint64_t written = chupa_blood_media_texture_ktx2(
        token, size, key, (uint64_t)*remaining_pixels, meta, 4, pixels, (size_t)allocation);
    if (written != allocation) {
        free(pixels);
        return false;
    }
    *out = (struct chupa_texture3){pixels, meta[0], meta[1], meta[2]};
    *remaining_pixels -= meta[3];
    return true;
}

int sample_catalog_wave(struct sample_catalog *out, uint32_t key, struct chupa_asset_source samples)
{
    if (!out || key == UINT32_MAX) return 0;
    struct chupa_sample *row = malloc(sizeof(*row));
    if (!row) return 0;
    uint64_t token = (uint64_t)(uintptr_t)&samples;
    if (!chupa_blood_media_sample_catalog_wave(token, samples.bytes, key,
                                               (unsigned char *)row, sizeof(*row))) {
        free(row);
        return 0;
    }
    *out = (struct sample_catalog){samples, row, 1};
    return 1;
}
#else
int bitmap_catalog_ktx2(struct bitmap_catalog *out, uint32_t key, struct chupa_asset_source pixels)
{
    struct chupa_texture_info info;
    if (!out || key == UINT32_MAX || !chupa_ktx2(&pixels, &info)) return 0;
    struct chupa_bitmap *rows = calloc(info.count, sizeof(*rows));
    if (!rows) return 0;
    for (unsigned i = 0; i < info.count; ++i) {
        const struct chupa_mip *m = &info.mips[i];
        rows[i] = (struct chupa_bitmap){
            .tag = key, .image = i, .offset = m->offset, .bytes = m->bytes,
            .width = m->width, .height = m->height, .depth = 1, .type = info.faces == 6 ? 2 : 0,
            .format = info.srgb ? CHUPA_RGBA8_SRGB : CHUPA_RGBA8_LINEAR
        };
    }
    *out = (struct bitmap_catalog){pixels, rows, info.count};
    return 1;
}

/* Keep the established shader's 3x2 atlas convention (halo_preview.cube_atlas).
 * Xbox +X,+Y,-X,-Y,+Z,-Z -> engine +X,-X,+Y,-Y,+Z,-Z. Transform each
 * mip independently, including the one-texel faces. Keep all four channels. */
static void cube_atlas(uint8_t *dst, const uint8_t *src, uint32_t n)
{
    static const uint8_t order[6] = {1, 3, 0, 2, 4, 5};
    for (unsigned i = 0; i < 6; i++) {
        const uint8_t *face = src + order[i] * n * n * 4;
        for (uint32_t y = 0; y < n; y++) {
            uint8_t *row = dst + ((i/3*n + y)*3*n + i%3*n)*4;
            for (uint32_t x = 0; x < n; x++) {
                uint32_t p = x*n + y;
                if (i != 5) p = n*n - 1 - p;
                memcpy(row + x*4, face + p*4, 4);
            }
        }
    }
}

bool halo_texture_ktx2(uint32_t key, const void *bytes, size_t size,
                       size_t *remaining_pixels, struct chupa_texture3 *out)
{
    struct bitmap_catalog catalog = {0};
    if (!bytes || !out || !remaining_pixels ||
        !bitmap_catalog_ktx2(&catalog, key, chupa_asset_memory(bytes, size))) return false;

    const struct chupa_bitmap *base = catalog.entries;
    bool cube = base->type == 2;
    uint32_t w = base->width * (cube ? 3u : 1u);
    uint32_t h = base->height * (cube ? 2u : 1u);
    bool ok = false;
    size_t total = 0;
    for (uint32_t i = 0; i < catalog.count; i++) total += catalog.entries[i].bytes;
    /* Odd cube sides would not halve to the Metal atlas dimensions. */
    if (w > 16384 || h > 16384 || total/4 > *remaining_pixels ||
        (cube && (base->width & (base->width - 1)))) goto done;
    uint8_t *pixels = malloc(total);
    if (!pixels) goto done;
    uint8_t *dst = pixels;
    for (uint32_t i = 0; i < catalog.count; i++) {
        const struct chupa_bitmap *m = &catalog.entries[i];
        const uint8_t *src = (const uint8_t *)bytes + m->offset;
        if (cube) cube_atlas(dst, src, m->width);
        else memcpy(dst, src, m->bytes);
        dst += m->bytes;
    }
    *out = (struct chupa_texture3){pixels, w, h, catalog.count};
    *remaining_pixels -= total/4;
    ok = true;
done:
    bitmap_catalog_close(&catalog);
    return ok;
}

int sample_catalog_wave(struct sample_catalog *out, uint32_t key, struct chupa_asset_source samples)
{
    struct chupa_pcm_info info;
    if (!out || key == UINT32_MAX || !chupa_wave(&samples, &info)) return 0;
    struct chupa_sample *row = malloc(sizeof(*row));
    if (!row) return 0;
    *row = (struct chupa_sample){
        .tag = key, .offset = info.offset, .bytes = info.bytes, .rate_hz = info.rate_hz,
        .channels = info.channels, .compression = 0, .next = -1
    };
    *out = (struct sample_catalog){samples, row, 1};
    return 1;
}
#endif
