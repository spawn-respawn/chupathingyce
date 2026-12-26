#ifndef CHUPA_RENDER_TEXEL_DECODE_H
#define CHUPA_RENDER_TEXEL_DECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum chupa_texel_format {
    CHUPA_TEXEL_A8R8G8B8 = 1, CHUPA_TEXEL_X8R8G8B8, CHUPA_TEXEL_R5G6B5,
    CHUPA_TEXEL_A1R5G5B5, CHUPA_TEXEL_X1R5G5B5, CHUPA_TEXEL_A4R4G4B4,
    CHUPA_TEXEL_L8, CHUPA_TEXEL_AL8, CHUPA_TEXEL_A8, CHUPA_TEXEL_A8L8,
    CHUPA_TEXEL_P8, CHUPA_TEXEL_G8B8, CHUPA_TEXEL_R8B8, CHUPA_TEXEL_R6G5B5,
    CHUPA_TEXEL_L16, CHUPA_TEXEL_V16U16, CHUPA_TEXEL_A8B8G8R8,
    CHUPA_TEXEL_B8G8R8A8, CHUPA_TEXEL_R8G8B8A8, CHUPA_TEXEL_R5G5B5A1,
    CHUPA_TEXEL_R4G4B4A4, CHUPA_TEXEL_YUY2, CHUPA_TEXEL_UYVY,
    CHUPA_TEXEL_D24S8, CHUPA_TEXEL_D16,
    CHUPA_TEXEL_FORMAT_COUNT
};

enum chupa_texel_order { CHUPA_TEXEL_LINEAR, CHUPA_TEXEL_MORTON };

struct chupa_texel_layout {
    enum chupa_texel_format format;
    uint32_t width, height, depth;
    enum chupa_texel_order order;
    size_t pitch_bytes; /* Linear row stride, including between slices. Ignored for Morton. */
};

/* Decode one mip from little-endian texels to tightly packed native-endian
 * 0xAARRGGBB words in slice/row order. Buffers need not be aligned; the output
 * must not overlap the input or palette. P8 uses a 256-word native-endian
 * palette, or opaque grayscale if palette is NULL. Other formats ignore it.
 * Linear rows with a short pitch or source are zero-filled where complete
 * texels (complete pairs for packed YUV) are missing. Morton requires
 * power-of-two dimensions and a complete level; packed YUV is linear only.
 * Invalid arguments return false without writing output. */
bool chupa_texel_decode(const struct chupa_texel_layout *layout,
    const void *source, size_t source_bytes, const void *palette, size_t palette_bytes,
    void *destination, size_t destination_bytes);

#endif
