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
#endif
