#include "blood_texture.h"
#include <stdlib.h>

#ifdef CHUPA_BLOOD_BITMAPS
extern uint64_t chupa_blood_halo_bitmap_ktx2(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    uint32_t tag, uint32_t image, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_bitmap_ktx2_bc1(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    uint32_t tag, uint32_t image, unsigned char *out, size_t out_bytes);

static bool alloc_ktx2(uint64_t (*convert)(
                           const unsigned char *, size_t, const unsigned char *, size_t,
                           uint32_t, uint32_t, unsigned char *, size_t),
                       const unsigned char *tags, size_t tags_bytes,
                       const unsigned char *pixels, size_t pixels_bytes,
                       uint32_t tag, uint32_t image, void **out, uint64_t *out_bytes)
{
    if (!out || !out_bytes || (!tags && tags_bytes) || (!pixels && pixels_bytes)) return false;
    *out = NULL;
    *out_bytes = 0;
    uint64_t required = convert(tags, tags_bytes, pixels, pixels_bytes, tag, image, NULL, 0);
    if (!required || required > SIZE_MAX) return false;
    unsigned char *data = malloc((size_t)required);
    if (!data) return false;
    uint64_t written = convert(tags, tags_bytes, pixels, pixels_bytes, tag, image, data, (size_t)required);
    if (written != required) {
        free(data);
        return false;
    }
    *out = data;
    *out_bytes = required;
    return true;
}

bool halo_bitmap_ktx2(const unsigned char *tags, size_t tags_bytes,
                      const unsigned char *pixels, size_t pixels_bytes,
                      uint32_t tag, uint32_t image, void **out, uint64_t *out_bytes)
{
    return alloc_ktx2(chupa_blood_halo_bitmap_ktx2, tags, tags_bytes, pixels, pixels_bytes,
                      tag, image, out, out_bytes);
}

bool halo_bitmap_ktx2_bc1(const unsigned char *tags, size_t tags_bytes,
                          const unsigned char *pixels, size_t pixels_bytes,
                          uint32_t tag, uint32_t image, void **out, uint64_t *out_bytes)
{
    return alloc_ktx2(chupa_blood_halo_bitmap_ktx2_bc1, tags, tags_bytes, pixels, pixels_bytes,
                      tag, image, out, out_bytes);
}
#else
bool halo_bitmap_ktx2(const unsigned char *tags, size_t tags_bytes,
                      const unsigned char *pixels, size_t pixels_bytes,
                      uint32_t tag, uint32_t image,
                      void **out, uint64_t *out_bytes)
{
    (void)tags; (void)tags_bytes; (void)pixels; (void)pixels_bytes;
    (void)tag; (void)image;
    if (out) *out = NULL;
    if (out_bytes) *out_bytes = 0;
    return false;
}

bool halo_bitmap_ktx2_bc1(const unsigned char *tags, size_t tags_bytes,
                          const unsigned char *pixels, size_t pixels_bytes,
                          uint32_t tag, uint32_t image, void **out, uint64_t *out_bytes)
{
    (void)tags; (void)tags_bytes; (void)pixels; (void)pixels_bytes;
    (void)tag; (void)image;
    if (out) *out = NULL;
    if (out_bytes) *out_bytes = 0;
    return false;
}
#endif
