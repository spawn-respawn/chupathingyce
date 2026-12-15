/* Boundary shared by the host ABI and the port's 32-bit game types. */
#ifndef CHUPA_LIBRARY_H
#define CHUPA_LIBRARY_H
#include <stdint.h>
struct chupa_level {
    char build[32];
    unsigned int type, checksum, extent, tags_start, tags_size;
};
int chupa_level_info(const char *name, struct chupa_level *level);
int chupa_level_open(const char *name, struct chupa_level *level);
int chupa_level_read(int offset, int size, void *data);
void chupa_level_close(void);

/* Level-local keys, not Xbox datum handles. Offsets are relative to pixels.
 * Type, format and flags retain their v5 numeric meanings. */
struct chupa_bitmap {
    uint32_t tag, image, offset, bytes;
    uint16_t width, height, depth, type, format, flags, mipmaps;
};
int chupa_bitmap_info(uint32_t tag, uint32_t image, struct chupa_bitmap *out);
int chupa_bitmap_read(uint32_t tag, uint32_t image, void *out, uint32_t capacity);

/* One encoded permutation. Offset is relative to samples; compression is the
 * v5 codec number. next is local to this pitch range, or -1 at the end. */
struct chupa_sample {
    uint32_t tag, range, permutation, offset, bytes, rate_hz;
    uint16_t channels, compression;
    int32_t next;
};
int chupa_sample_info(uint32_t tag, uint32_t range, uint32_t permutation, struct chupa_sample *out);
int chupa_sample_read(uint32_t tag, uint32_t range, uint32_t permutation, void *out, uint32_t capacity);
#endif
