/* Native executable bridge for the GLB parser's external requirements:
 * heap allocation while the parser still speaks numeric addresses, and the
 * third-party stb PNG/JPEG decoder. No C engine policy lives here. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include "../../../port/third_party/stb/stb_image.h"

uint64_t chupa_host_glb_alloc(uint64_t size)
{
    return (uint64_t)(uintptr_t)calloc(1, (size_t)size);
}

uint64_t chupa_host_glb_realloc(uint64_t ptr, uint64_t size)
{
    return (uint64_t)(uintptr_t)realloc((void *)(uintptr_t)ptr, (size_t)size);
}

void chupa_host_glb_free(uint64_t ptr)
{
    free((void *)(uintptr_t)ptr);
}

uint64_t chupa_host_glb_stb_decode(const unsigned char *bytes, size_t bytes_len,
                                   uint64_t limit_pixels, uint64_t *meta, size_t meta_len)
{
    int width = 0, height = 0, channels = 0;
    if (!bytes || meta_len < 2 ||
        !stbi_info_from_memory(bytes, (int)bytes_len, &width, &height, &channels) ||
        width <= 0 || height <= 0 ||
        (uint64_t)width > limit_pixels / (uint64_t)height) return 0;
    unsigned char *pixels = stbi_load_from_memory(bytes, (int)bytes_len,
        &width, &height, &channels, 4);
    if (!pixels) return 0;
    meta[0] = (uint64_t)width;
    meta[1] = (uint64_t)height;
    return (uint64_t)(uintptr_t)pixels;
}

bool chupa_host_glb_ktx2_decode(uint64_t token, uint32_t image,
                                const unsigned char *bytes, size_t bytes_len,
                                uint64_t *meta, size_t meta_len)
{
    (void)token; (void)image; (void)bytes; (void)bytes_len; (void)meta; (void)meta_len;
    return false;
}
