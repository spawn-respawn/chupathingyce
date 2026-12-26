#ifndef CHUPA_ASSETS_MEDIA_H
#define CHUPA_ASSETS_MEDIA_H

#include "asset_source.h"
#include <stdbool.h>

/* Immutable source spans. No decoding, allocation or retained source pointers.
 * Only 2D or six square faces, unsupercompressed RGBA8 and interleaved signed PCM16LE. */
enum { CHUPA_MIP_LIMIT = 15 };
struct chupa_mip {
    uint32_t offset, bytes;
    uint16_t width, height;
};
struct chupa_texture_info {
    struct chupa_mip mips[CHUPA_MIP_LIMIT];
    uint16_t count, faces; /* Each mip span includes all faces in file order. */
    bool srgb;
};
struct chupa_pcm_info {
    uint32_t offset, bytes, rate_hz;
    uint16_t channels;
};

bool chupa_ktx2(const struct chupa_asset_source *source, struct chupa_texture_info *out);
bool chupa_wave(const struct chupa_asset_source *source, struct chupa_pcm_info *out);

#endif
