#include "../../games/halo_chupa/map_arrays.h"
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
    memcpy(second, first, bytes);
    b = a;
    b.records = second;
    assert(chupa_datum_get(&b, id) == second && !chupa_datum_get(&b, hole));
    assert(chupa_datum_new(&a) == chupa_datum_new(&b));
    assert(chupa_arena_rewind(&halo_map_arena, 0) && !halo_map_owns(first));
    return 0;
}
