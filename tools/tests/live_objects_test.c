#include "../../source/game/state/live_objects.h"
#include <assert.h>
#include <stdalign.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum { COUNT = 8192, BYTES = 8 * 1024 * 1024, PREFIX = 40 };
static struct object_header_datum rows[COUNT];
static struct chupa_block slots[COUNT];
static alignas(8) unsigned char storage[BYTES];

int main(void)
{
    struct halo_live_objects world = {0};
    struct chupa_datum_pool *headers = &world.store.headers;
    struct chupa_block_pool *blocks = &world.store.blocks;
    assert(halo_live_init(&world, rows, slots, 5, storage, 256, PREFIX, 0xffff));
    uint32_t a = halo_live_new(&world, UINT32_MAX, 7);
    uint32_t b = halo_live_new(&world, 0x12340004, 8);
    assert(a == 0xffff0000 && b == 0x12340004 && headers->next == 0x8001);
    assert(headers->cursor == 1 && headers->end == 5 && headers->live == 2);
    assert(blocks->free_bytes == 160 && blocks->end == 96);
    assert(halo_live_new(&world, b, 8) == UINT32_MAX && headers->next == 0x8001);
    memcpy(rows[0].datum, "payload", 7);
    memset(rows[4].datum, 0x31, 8);
    assert(halo_live_resize(&world, a, 15)); /* cannot grow past b */
    assert((void *)rows[0].datum == storage+96+PREFIX && rows[0].data_size == 15);
    assert(!memcmp(rows[0].datum, "payload\0\0\0\0\0\0\0\0", 15));
    assert(blocks->end == 152 && blocks->free_bytes == 152);
    assert(!halo_live_resize(&world, b, 128));
    assert(halo_live_new(&world, UINT32_MAX, 128) == UINT32_MAX);
    assert(headers->cursor == 1 && headers->next == 0x8002 && headers->live == 2);
    assert(blocks->end == 152 && blocks->free_bytes == 152 && rows[4].data_size == 8);
    halo_live_compact(&world);
    assert(blocks->end == 104 && blocks->free_bytes == 152);
    assert((void *)rows[4].datum == storage+PREFIX && (void *)rows[0].datum == storage+48+PREFIX);
    assert(!memcmp(rows[0].datum, "payload", 7) && !memcmp(rows[4].datum, "11111111", 8));
    assert(halo_live_delete(&world, b) && !rows[4].datum && headers->end == 1);
    assert(halo_live_delete(&world, a) && !rows[0].datum && blocks->end == 0);
    assert(halo_live_new(&world, UINT32_MAX, 32) == 0x80020000);
    assert(!halo_live_resize(&world, a, 8) && !halo_live_delete(&world, a));
    assert(halo_live_resize(&world, 0x80020000, 8) && blocks->end == 48);
    assert(halo_live_init(&world, rows, slots, COUNT, storage, BYTES, PREFIX, 0xe26f));
    enum { RUNS = 50 };
    clock_t start = clock();
    for (unsigned pass = 0; pass < RUNS; ++pass) {
        for (unsigned i = 0; i < COUNT; ++i) {
            uint32_t id = halo_live_new(&world, UINT32_MAX, 512);
            assert(chupa_entity_slot(id) == i);
            assert(halo_live_resize(&world, id, 640));
        }
        assert(halo_live_new(&world, UINT32_MAX, 1) == UINT32_MAX);
        for (unsigned i = 0; i < COUNT; i += 2) assert(halo_live_delete(&world, slots[i].owner));
        halo_live_compact(&world);
        assert(blocks->end == COUNT/2*(PREFIX+640));
        for (unsigned i = 1; i < COUNT; i += 2) assert(halo_live_delete(&world, slots[i].owner));
        assert(!blocks->end && blocks->free_bytes == BYTES && !headers->live);
    }
    printf("live objects: %zu bytes, %u create/grow/delete + compact: %.1f us CPU\n",
           sizeof(rows)+sizeof(slots)+sizeof(storage), COUNT, 1e6*(clock()-start)/CLOCKS_PER_SEC/RUNS);
    return 0;
}
