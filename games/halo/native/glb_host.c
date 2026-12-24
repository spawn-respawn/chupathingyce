/* Native executable bridge for the GLB parser's external image decoders:
 * stb PNG/JPEG decode into Blood-owned buffers, and KTX2 callback memory
 * release. Parser-owned arrays live in Blood arenas. No C engine policy lives here. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include "../../../port/third_party/stb/stb_image.h"

#pragma GCC visibility push(hidden)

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

bool chupa_host_glb_ktx2_decode(uint64_t token, uint32_t image,
                                const unsigned char *bytes, size_t bytes_len,
                                uint64_t *meta, size_t meta_len)
{
    (void)token; (void)image; (void)bytes; (void)bytes_len; (void)meta; (void)meta_len;
    return false;
}

void chupa_host_glb_ktx2_release(uint64_t pixels)
{
    free((void *)(uintptr_t)pixels);
}
