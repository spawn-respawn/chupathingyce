#ifndef HALO_V5_BLOOD_TEXTURE_H
#define HALO_V5_BLOOD_TEXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Blood-only v5 texture conversion: decode one catalogued bitmap into a
 * caller-owned RGBA8 KTX2 blob. Returns false on malformed resources or when
 * the optional Blood module is not compiled. The caller frees *out. */
bool halo_bitmap_ktx2(const unsigned char *tags, size_t tags_bytes,
                      const unsigned char *pixels, size_t pixels_bytes,
                      uint32_t tag, uint32_t image,
                      void **out, uint64_t *out_bytes);

/* Same shape rule as the Python --bc1 path: linear 2D DXT1 only. The
 * authored block chain stays in a BC1 KTX2 instead of expanding to RGBA8. */
bool halo_bitmap_ktx2_bc1(const unsigned char *tags, size_t tags_bytes,
                          const unsigned char *pixels, size_t pixels_bytes,
                          uint32_t tag, uint32_t image,
                          void **out, uint64_t *out_bytes);

#endif
