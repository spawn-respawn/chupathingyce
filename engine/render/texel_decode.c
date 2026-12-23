#include "texel_decode.h"

#include <assert.h>
#include <string.h>

#ifdef CHUPA_BLOOD_RENDER
#include "blood_abi.h"

bool chupa_texel_decode(const struct chupa_texel_layout *layout,
    const void *source, size_t source_bytes, const void *palette, size_t palette_bytes,
    void *destination, size_t destination_bytes)
{
    if (!layout || !destination || (!source && source_bytes != 0)) return false;
    if (layout->format == CHUPA_TEXEL_P8 && palette && palette_bytes < 256 * sizeof(uint32_t))
        return false;
    return chupa_blood_render_texel_decode((uint32_t)layout->format,
        layout->width, layout->height, layout->depth, (uint32_t)layout->order,
        (uint64_t)layout->pitch_bytes, source, source_bytes,
        palette, palette ? palette_bytes : 0, destination, destination_bytes);
}

#else

static const uint8_t texel_bytes[CHUPA_TEXEL_FORMAT_COUNT] = {
    [CHUPA_TEXEL_A8R8G8B8] = 4, [CHUPA_TEXEL_X8R8G8B8] = 4, [CHUPA_TEXEL_R5G6B5] = 2,
    [CHUPA_TEXEL_A1R5G5B5] = 2, [CHUPA_TEXEL_X1R5G5B5] = 2, [CHUPA_TEXEL_A4R4G4B4] = 2,
    [CHUPA_TEXEL_L8] = 1, [CHUPA_TEXEL_AL8] = 1, [CHUPA_TEXEL_A8] = 1, [CHUPA_TEXEL_A8L8] = 2,
    [CHUPA_TEXEL_P8] = 1, [CHUPA_TEXEL_G8B8] = 2, [CHUPA_TEXEL_R8B8] = 2,
    [CHUPA_TEXEL_R6G5B5] = 2, [CHUPA_TEXEL_L16] = 2, [CHUPA_TEXEL_V16U16] = 4,
    [CHUPA_TEXEL_A8B8G8R8] = 4, [CHUPA_TEXEL_B8G8R8A8] = 4, [CHUPA_TEXEL_R8G8B8A8] = 4,
    [CHUPA_TEXEL_R5G5B5A1] = 2, [CHUPA_TEXEL_R4G4B4A4] = 2, [CHUPA_TEXEL_YUY2] = 2,
    [CHUPA_TEXEL_UYVY] = 2, [CHUPA_TEXEL_D24S8] = 4, [CHUPA_TEXEL_D16] = 2,
};

static void decode_linear(const struct chupa_texel_layout *layout, size_t stride,
    size_t rows, bool paired, const uint8_t *source, size_t remaining,
    const uint8_t *palette, uint8_t *output);
static void decode_morton(const struct chupa_texel_layout *layout, size_t stride,
    const uint8_t *source, const uint8_t *palette, uint8_t *output);

static bool power_of_two(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

bool chupa_texel_decode(const struct chupa_texel_layout *layout,
    const void *source, size_t source_bytes, const void *palette, size_t palette_bytes,
    void *destination, size_t destination_bytes)
{
    if (!layout || !destination || (!source && source_bytes != 0) ||
        layout->format <= 0 || layout->format >= CHUPA_TEXEL_FORMAT_COUNT ||
        !layout->width || !layout->height || !layout->depth) {
        return false;
    }
    if (layout->format == CHUPA_TEXEL_P8 && palette && palette_bytes < 256 * sizeof(uint32_t)) {
        return false;
    }
    /* Bound the geometry by output capacity before doing any multiplication. */
    const size_t capacity = destination_bytes / sizeof(uint32_t);
    if (layout->height > capacity / layout->width / layout->depth) {
        return false;
    }
    const size_t rows = (size_t)layout->height * layout->depth;
    const size_t stride = texel_bytes[layout->format];
    const bool paired = layout->format == CHUPA_TEXEL_YUY2 || layout->format == CHUPA_TEXEL_UYVY;
    assert(stride > 0 && stride <= sizeof(uint32_t));

    if (layout->order == CHUPA_TEXEL_LINEAR && layout->pitch_bytes != 0) {
        decode_linear(layout, stride, rows, paired, source, source_bytes, palette, destination);
        return true;
    }
    if (layout->order == CHUPA_TEXEL_MORTON && !paired &&
        power_of_two(layout->width) && power_of_two(layout->height) &&
        power_of_two(layout->depth) && rows * layout->width <= source_bytes / stride) {
        decode_morton(layout, stride, source, palette, destination);
        return true;
    }
    return false;
}

static uint32_t argb(uint32_t a, uint32_t r, uint32_t g, uint32_t b)
{
    return (a << 24) | (r << 16) | (g << 8) | b;
}

static uint32_t expand4(uint32_t v) { return v * 0x11; }
static uint32_t expand5(uint32_t v) { return (v << 3) | (v >> 2); }
static uint32_t expand6(uint32_t v) { return (v << 2) | (v >> 4); }

static uint32_t load16(const uint8_t *source)
{
    return (uint32_t)source[0] | ((uint32_t)source[1] << 8);
}

static uint32_t load32(const uint8_t *source)
{
    return load16(source) | ((uint32_t)source[2] << 16) | ((uint32_t)source[3] << 24);
}

static uint32_t convert_texel(enum chupa_texel_format format, const uint8_t *source,
    const uint8_t *palette)
{
    uint32_t v;
    switch (format) {
    case CHUPA_TEXEL_A8R8G8B8: return load32(source);
    case CHUPA_TEXEL_X8R8G8B8: return load32(source) | 0xff000000u;
    case CHUPA_TEXEL_R5G6B5:
        v = load16(source);
        return argb(255, expand5(v >> 11), expand6((v >> 5) & 63), expand5(v & 31));
    case CHUPA_TEXEL_A1R5G5B5:
    case CHUPA_TEXEL_X1R5G5B5:
        v = load16(source);
        return argb((v & 0x8000) || format == CHUPA_TEXEL_X1R5G5B5 ? 255 : 0,
            expand5((v >> 10) & 31), expand5((v >> 5) & 31), expand5(v & 31));
    case CHUPA_TEXEL_A4R4G4B4:
        v = load16(source);
        return argb(expand4(v >> 12), expand4((v >> 8) & 15), expand4((v >> 4) & 15),
            expand4(v & 15));
    case CHUPA_TEXEL_L8: return argb(255, source[0], source[0], source[0]);
    case CHUPA_TEXEL_AL8: return argb(source[0], source[0], source[0], source[0]);
    case CHUPA_TEXEL_A8: return argb(source[0], 255, 255, 255);
    case CHUPA_TEXEL_A8L8: return argb(source[1], source[0], source[0], source[0]);
    case CHUPA_TEXEL_P8:
        if (palette) {
            memcpy(&v, palette + source[0] * sizeof(v), sizeof(v));
            return v;
        }
        return argb(255, source[0], source[0], source[0]);
    /* V8U8 shares G8B8: U (the low byte) reads as red, V as green. */
    case CHUPA_TEXEL_G8B8: return argb(255, source[0], source[1], 0);
    case CHUPA_TEXEL_R8B8: return argb(255, source[1], 0, source[0]);
    case CHUPA_TEXEL_R6G5B5:
        v = load16(source);
        return argb(255, expand6(v >> 10), expand5((v >> 5) & 31), expand5(v & 31));
    case CHUPA_TEXEL_L16:
    case CHUPA_TEXEL_D16: return argb(255, source[1], source[1], source[1]);
    case CHUPA_TEXEL_V16U16: return argb(255, source[1], source[3], 0);
    case CHUPA_TEXEL_A8B8G8R8: return argb(source[3], source[0], source[1], source[2]);
    case CHUPA_TEXEL_B8G8R8A8: return argb(source[0], source[1], source[2], source[3]);
    case CHUPA_TEXEL_R8G8B8A8: return argb(source[0], source[3], source[2], source[1]);
    case CHUPA_TEXEL_R5G5B5A1:
        v = load16(source);
        return argb((v & 1) ? 255 : 0, expand5(v >> 11), expand5((v >> 6) & 31),
            expand5((v >> 1) & 31));
    case CHUPA_TEXEL_R4G4B4A4:
        v = load16(source);
        return argb(expand4(v & 15), expand4(v >> 12), expand4((v >> 8) & 15),
            expand4((v >> 4) & 15));
    case CHUPA_TEXEL_D24S8: return argb(255, source[3], source[3], source[3]);
    default:
        assert(false); /* Packed YUV is handled by the linear row decoder. */
        return 0;
    }
}

static uint32_t yuv_channel(int32_t value)
{
    return value <= 0 ? 0 : value >= 255 * 256 ? 255 : (uint32_t)value >> 8;
}

static uint32_t convert_yuv(enum chupa_texel_format format, const uint8_t *pair, size_t x)
{
    const size_t luma_offset = format == CHUPA_TEXEL_UYVY ? 1 : 0;
    const int32_t c = pair[luma_offset + (x & 1) * 2] - 16;
    const int32_t d = pair[1 - luma_offset] - 128;
    const int32_t e = pair[3 - luma_offset] - 128;
    return argb(255, yuv_channel(298 * c + 409 * e + 128),
        yuv_channel(298 * c - 100 * d - 208 * e + 128),
        yuv_channel(298 * c + 516 * d + 128));
}

static void decode_linear(const struct chupa_texel_layout *layout, size_t stride,
    size_t rows, bool paired, const uint8_t *source, size_t remaining,
    const uint8_t *palette, uint8_t *output)
{
    assert(!paired || stride == 2);
    assert(layout->pitch_bytes > 0);
    for (size_t row = 0; row < rows; row++) {
        const size_t row_bytes = remaining < layout->pitch_bytes ? remaining : layout->pitch_bytes;
        size_t texels = row_bytes / stride;
        if (paired) {
            texels &= ~(size_t)1;
        }
        if (texels > layout->width) {
            texels = layout->width;
        }
        for (size_t x = 0; x < texels; x++) {
            const uint32_t texel = paired
                ? convert_yuv(layout->format, source + (x & ~(size_t)1) * stride, x)
                : convert_texel(layout->format, source + x * stride, palette);
            memcpy(output + x * sizeof(texel), &texel, sizeof(texel));
        }
        const size_t row_output_bytes = (size_t)layout->width * sizeof(uint32_t);
        const size_t written_bytes = texels * sizeof(uint32_t);
        memset(output + written_bytes, 0, row_output_bytes - written_bytes);
        output += row_output_bytes;
        if (row_bytes != 0) {
            source += row_bytes;
            remaining -= row_bytes;
        }
    }
}

static size_t morton_next(size_t offset, size_t mask)
{
    /* Subtracting the mask propagates the increment across the interleaved
     * bits. Unsigned wrap is intentional, including when an axis ends. */
    return (offset - mask) & mask;
}

static void decode_morton(const struct chupa_texel_layout *layout, size_t stride,
    const uint8_t *source, const uint8_t *palette, uint8_t *output)
{
    uint32_t axes[3] = { layout->width, layout->height, layout->depth };
    size_t masks[3] = { 0, 0, 0 };
    size_t bit = 1;
    assert(power_of_two(axes[0]) && power_of_two(axes[1]) && power_of_two(axes[2]));
    /* Interleave bits only while each axis has bits left. The combined mask
     * is texel_count - 1, bounded by the checked output capacity. */
    while (axes[0] > 1 || axes[1] > 1 || axes[2] > 1) {
        for (size_t axis = 0; axis < 3; axis++) {
            if (axes[axis] > 1) {
                masks[axis] |= bit;
                bit <<= 1;
                axes[axis] >>= 1;
            }
        }
    }
    for (size_t z = 0, mz = 0; z < layout->depth; z++, mz = morton_next(mz, masks[2])) {
        for (size_t y = 0, my = 0; y < layout->height; y++, my = morton_next(my, masks[1])) {
            const size_t row = my | mz;
            for (size_t x = 0, mx = 0; x < layout->width; x++, mx = morton_next(mx, masks[0])) {
                const uint32_t texel = convert_texel(layout->format, source + (row | mx) * stride,
                    palette);
                memcpy(output, &texel, sizeof(texel));
                output += sizeof(texel);
            }
        }
    }
}

#endif
