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
