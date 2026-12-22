#include "bitmap_catalog.h"
#include "sample_catalog.h"
#include "../../../../engine/assets/media.h"
#include <stdlib.h>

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
            .width = m->width, .height = m->height, .depth = 1,
            .format = info.srgb ? CHUPA_RGBA8_SRGB : CHUPA_RGBA8_LINEAR
        };
    }
    *out = (struct bitmap_catalog){pixels, rows, info.count};
    return 1;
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
