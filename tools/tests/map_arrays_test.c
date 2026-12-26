#include "../../source/game/state/map_arrays.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    enum { STRIDE = 1788, COUNT = 1024 };
    struct chupa_datum_pool a, b;
    size_t bytes = STRIDE * COUNT;
    unsigned char *first = chupa_arena_allocate(&halo_map_arena, bytes, 8);
    unsigned char *second = chupa_arena_allocate(&halo_map_arena, bytes, 8);
    assert(first && second && first != second && halo_map_owns(second));
    assert(!halo_map_owns(second + bytes) && !halo_map_owns(&a));
    assert(chupa_datum_init(&a, first, bytes, COUNT, STRIDE, 0xffff));
    assert(chupa_datum_init(&b, second, bytes, COUNT, STRIDE, 1));
    assert(halo_map_rows_valid(first, COUNT, STRIDE, 0, 0, 0, a.next));
    uint32_t id = chupa_datum_new(&a);
    uint32_t hole = chupa_datum_new(&a);
    assert(chupa_datum_new_at(&a, 0xaced03ff) == 0xaced03ff);
    assert(chupa_datum_delete(&a, hole));
    assert(halo_map_rows_valid(first, COUNT, STRIDE, 1, COUNT, 2, a.next));
    assert(!halo_map_rows_valid(first, COUNT, STRIDE, 2, COUNT, 2, a.next));
    assert(!halo_map_rows_valid(first, COUNT, STRIDE, 1, COUNT-1, 2, a.next));
    assert(!halo_map_rows_valid(first, COUNT, STRIDE, 1, COUNT, 3, a.next));
    assert(!halo_map_rows_valid(first, COUNT, STRIDE, 1, COUNT, 2, 0));
    struct chupa_datum_pool arrays[HALO_MAP_COUNT] = {0}, nodes;
    unsigned char rows[24];
    assert(chupa_datum_init(&nodes, rows, sizeof(rows), 2, 12, 1));
    for (unsigned type = 0; type < 3; ++type) {
        arrays[HALO_FLAGS+type] = a;
        chupa_datum_reset(&nodes, 1);
        for (unsigned i = 0; i < 2; ++i) {
            unsigned char *node = chupa_datum_get(&nodes, chupa_datum_new(&nodes));
            node[2] = (unsigned char)type;
            memcpy(node+4, &id, 4);
            assert(halo_widget_children_valid(&nodes, arrays) == (i == 0));
            node[6] ^= 1;
            assert(!halo_widget_children_valid(&nodes, arrays));
            node[6] ^= 1;
        }
    }
    memcpy(second, first, bytes);
    b = a;
    b.records = second;
    assert(chupa_datum_get(&b, id) == second && !chupa_datum_get(&b, hole));
    assert(chupa_datum_new(&a) == chupa_datum_new(&b));
    assert(chupa_arena_rewind(&halo_map_arena, 0) && !halo_map_owns(first));
    return 0;
}
