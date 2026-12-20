#include "map_arrays.h"
#include <string.h>

/* Fixed for the shell's lifetime. Each array reserves its maximum once,
 * then reuses that storage across maps, just like the registered image. */
static unsigned char storage[12 * 1024 * 1024];
struct chupa_arena halo_map_arena = {storage, sizeof(storage), 0};
struct halo_map_array halo_map_arrays[HALO_MAP_COUNT];

int halo_map_rows_valid(const void *rows, uint16_t count, uint16_t stride,
                        uint16_t cursor, uint16_t end, uint16_t live, uint16_t next)
{
    if (!rows || !count || stride < 2 || !next || cursor > live || live > end || end > count) return 0;
    unsigned used = 0, last = 0;
    for (unsigned i = 0; i < count; ++i) {
        uint16_t generation;
        memcpy(&generation, (const unsigned char *)rows + (size_t)i*stride, 2);
        if (generation) {
            ++used;
            last = i+1;
        } else if (i < cursor) return 0;
    }
    return used == live && last == end;
}
