/* Reusable GLB image host bridge: stb PNG/JPEG decode into caller-owned
 * buffers and optional KTX2 decode callback bridge. Compile once per host
 * (STB_IMAGE_IMPLEMENTATION is defined here). */
#include "glb.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#include "../../port/third_party/stb/stb_image.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../../port/third_party/stb/stb_image.h"

bool chupa_host_glb_stb_measure(const unsigned char *bytes, size_t bytes_len,
                                uint64_t limit_pixels, uint64_t *meta, size_t meta_len)
{
    int width = 0, height = 0, channels = 0;
    if (!bytes || meta_len < 2 ||
        !stbi_info_from_memory(bytes, (int)bytes_len, &width, &height, &channels) ||
        width <= 0 || height <= 0 ||
        (uint64_t)width > limit_pixels / (uint64_t)height) return false;
    meta[0] = (uint64_t)width;
    meta[1] = (uint64_t)height;
    return true;
}

bool chupa_host_glb_stb_decode_into(const unsigned char *bytes, size_t bytes_len,
                                    uint64_t width, uint64_t height, uint64_t dest)
{
    int actual_width = 0, actual_height = 0, channels = 0;
    if (!bytes || !dest || width > 8192 || height > 8192) return false;
    unsigned char *pixels = stbi_load_from_memory(bytes, (int)bytes_len,
        &actual_width, &actual_height, &channels, 4);
    if (!pixels) return false;
    bool ok = (uint64_t)actual_width == width && (uint64_t)actual_height == height;
    if (ok) memcpy((void *)(uintptr_t)dest, pixels, (size_t)width * (size_t)height * 4);
    stbi_image_free(pixels);
    return ok;
}

bool chupa_host_glb_ktx2_decode(uint64_t token, uint32_t image, const unsigned char *bytes,
                                size_t bytes_len, uint64_t *meta, size_t meta_len)
{
    if (!token || !meta || meta_len < 5) return false;
    chupa_glb_ktx2 *decode = (chupa_glb_ktx2 *)(uintptr_t)token;
    size_t remaining = (size_t)meta[0];
    struct chupa_texture3 texture = {0};
    if (!decode(image, bytes, bytes_len, &remaining, &texture)) return false;
    meta[0] = remaining;
    meta[1] = (uint64_t)(uintptr_t)texture.rgba;
    meta[2] = texture.width;
    meta[3] = texture.height;
    meta[4] = texture.levels;
    return true;
}

void chupa_host_glb_ktx2_release(uint64_t pixels)
{
    free((void *)(uintptr_t)pixels);
}

/* Pack one decoded square cube face into the renderer's 3x2 mip atlas.
 * The mapping matches the KTX2 cube decoder: face order is caller-selected
 * and faces other than +Z are read in reversed pixel order. */
bool chupa_host_glb_pack_cube(const unsigned char *source, size_t source_len,
                              unsigned char *dest, size_t dest_len,
                              uint32_t width, uint32_t height, uint32_t face)
{
    if (!source || !dest || width == 0 || height == 0 || width != height ||
        face >= 6 || source_len != (size_t)width * height * 4 ||
        dest_len < (size_t)width * 3 * height * 2 * 4)
        return false;
    size_t n = width;
    size_t stride = n * 3;
    size_t pixels = n * n;
    for (size_t y = 0; y < n; y++)
        for (size_t x = 0; x < n; x++)
        {
            size_t source_pixel = x * n + y;
            if (face != 5) source_pixel = pixels - 1 - source_pixel;
            size_t dest_pixel = ((face / 3) * n + y) * stride + (face % 3) * n + x;
            memcpy(dest + dest_pixel * 4, source + source_pixel * 4, 4);
        }
    return true;
}

bool chupa_host_glb_copy_into(uint64_t dest, const unsigned char *source, size_t source_len,
                              uint64_t from, uint64_t length)
{
    if (!dest || !source || from > source_len || length > source_len - from)
        return false;
    memcpy((void *)(uintptr_t)dest, source + from, (size_t)length);
    return true;
}

#include <stdio.h>
#include <unistd.h>
void chupa_host_scene_trace(uint32_t value)
{
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "scene-trace %u\n", value);
    if (n > 0) { ssize_t ignored = write(2, buf, (size_t)n); (void)ignored; }
}

#define argb bc_argb
#define expand4 bc_expand4
#define expand5 bc_expand5
#define expand6 bc_expand6
#define decode_linear bc_decode_linear
#define decode_morton bc_decode_morton
#include "../render/bc_decode.c"
#undef argb
#undef expand4
#undef expand5
#undef expand6
#undef decode_linear
#undef decode_morton
#include "../render/texel_decode.c"

bool chupa_host_glb_decode_level(uint32_t format_code, uint32_t width, uint32_t height,
                                 uint32_t morton, const unsigned char *source, size_t source_len,
                                 const unsigned char *palette, size_t palette_len,
                                 unsigned char *dest, size_t dest_len)
{
    if (!source || !dest || width == 0 || height == 0 ||
        dest_len < (size_t)width * height * 4) return false;
    bool ok = false;
    if (format_code == 14 || format_code == 15 || format_code == 16) {
        enum chupa_bc_format bc = format_code == 14 ? CHUPA_BC1 :
            format_code == 15 ? CHUPA_BC2 : CHUPA_BC3;
        ok = chupa_bc_decode(bc, width, height, 1, source, source_len, dest, dest_len);
    } else {
        enum chupa_texel_format tf;
        uint32_t stride = 1;
        switch (format_code) {
        case 0: tf = CHUPA_TEXEL_A8; break;
        case 1: tf = CHUPA_TEXEL_L8; break;
        case 2: tf = CHUPA_TEXEL_AL8; break;
        case 3: tf = CHUPA_TEXEL_A8L8; stride = 2; break;
        case 6: tf = CHUPA_TEXEL_R5G6B5; stride = 2; break;
        case 8: tf = CHUPA_TEXEL_A1R5G5B5; stride = 2; break;
        case 9: tf = CHUPA_TEXEL_A4R4G4B4; stride = 2; break;
        case 10: tf = CHUPA_TEXEL_X8R8G8B8; stride = 4; break;
        case 11: tf = CHUPA_TEXEL_A8R8G8B8; stride = 4; break;
        case 17: tf = CHUPA_TEXEL_P8; break;
        default: return false;
        }
        struct chupa_texel_layout layout;
        layout.format = tf;
        layout.width = width;
        layout.height = height;
        layout.depth = 1;
        layout.order = morton ? CHUPA_TEXEL_MORTON : CHUPA_TEXEL_LINEAR;
        layout.pitch_bytes = morton ? 0 : (size_t)width * stride;
        const void *pal = (format_code == 17 && palette && palette_len >= 256 * 4) ? palette : NULL;
        ok = chupa_texel_decode(&layout, source, source_len, pal,
            pal ? palette_len : 0, dest, dest_len);
    }
    if (ok) {
        for (size_t i = 0; i + 3 < dest_len; i += 4) {
            unsigned char b = dest[i];
            dest[i] = dest[i + 2];
            dest[i + 2] = b;
        }
    }
    return ok;
}
