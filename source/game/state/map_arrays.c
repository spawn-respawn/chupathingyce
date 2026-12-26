#include "map_arrays.h"
#include "simulation_pools.h"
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

/* The other two child types are staged with the logical widget region. */
int halo_widget_children_valid(const struct chupa_datum_pool *nodes, const struct chupa_datum_pool *arrays)
{
    static const enum halo_map_id children[] = {HALO_FLAGS, HALO_ANTENNAS, HALO_GLOWS};
    unsigned char owned[HALO_WIDGET_LIMIT] = {0};
    if (nodes->stride != 12 || nodes->end > HALO_WIDGET_LIMIT) return 0;
    for (unsigned i = 0; i < nodes->end; ++i) {
        const unsigned char *row = nodes->records + i*nodes->stride;
        if (!row[0] && !row[1]) continue;
        uint16_t type;
        uint32_t id;
        memcpy(&type, row+2, 2);
        memcpy(&id, row+4, 4);
        if (type >= HALO_WIDGET_TYPES) return 0;
        if (type >= HALO_WIDGET_VOLUME) continue;
        unsigned slot = chupa_entity_slot(id), bit = 1u << type;
        if (slot >= HALO_WIDGET_LIMIT || (owned[slot] & bit) ||
            !chupa_datum_get(arrays + children[type], id)) return 0;
        owned[slot] |= bit;
    }
    return 1;
}
