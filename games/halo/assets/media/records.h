#ifndef HALO_MEDIA_RECORDS_H
#define HALO_MEDIA_RECORDS_H

#include <stdint.h>

/* Level-local keys, not Xbox datum handles. Offsets are relative to pixels.
 * Legacy entries retain their v5 numbers; native RGBA8 uses distinct IDs. */
enum { CHUPA_RGBA8_LINEAR = 0x8000, CHUPA_RGBA8_SRGB };
struct chupa_bitmap {
    uint32_t tag, image, offset, bytes;
    uint16_t width, height, depth, type, format, flags, mipmaps;
};

/* One encoded permutation. Offset is relative to samples; compression is the
 * v5 codec number. next is local to this pitch range, or -1 at the end. */
struct chupa_sample {
    uint32_t tag, range, permutation, offset, bytes, rate_hz;
    uint16_t channels, compression;
    int32_t next;
};

#endif
