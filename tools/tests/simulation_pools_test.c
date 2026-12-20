#include "../../games/halo_chupa/simulation_pools.h"
#include "../../games/halo/gameplay/devices/device_group_store.h"
#include "../../engine/serialization/crc32.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>

enum { VOLUMES = 2048, BOLTS = 256, IMAGE = HALO_DATUM_HEADER + 8 * VOLUMES };
struct volume { uint16_t generation, unused; uint32_t definition; };
struct fixture {
    struct device_group_store groups;
    struct volume volumes[VOLUMES], bolts[BOLTS];
    struct chupa_datum_pool volume_pool, bolt_pool;
    struct halo_pool_region pools[HALO_POOL_COUNT];
    struct chupa_region regions[HALO_POOL_COUNT];
    struct chupa_state state;
    unsigned char group_stage[DEVICE_GROUP_CAPACITY * 8], volume_stage[VOLUMES * 8], bolt_stage[BOLTS * 8];
};

static void open_map(struct fixture *f)
{
    assert(device_group_store_open(&f->groups, 0xe564));
    assert(chupa_datum_init(&f->volume_pool, f->volumes, sizeof(f->volumes), VOLUMES, 8, 0xffff));
    f->pools[0].live = &f->groups.pool;
    f->pools[0].codec = &halo_group_codec;
    f->pools[1].live = &f->volume_pool;
    f->pools[1].codec = &halo_volume_codec;
    assert(chupa_datum_init(&f->pools[0].candidate, f->group_stage, sizeof(f->group_stage),
                            DEVICE_GROUP_CAPACITY, 8, 1));
    assert(chupa_datum_init(&f->pools[1].candidate, f->volume_stage, sizeof(f->volume_stage),
                            VOLUMES, 8, 1));
    assert(chupa_datum_init(&f->bolt_pool, f->bolts, sizeof(f->bolts), BOLTS, 8, 0xe96c));
    f->pools[HALO_LIGHTNINGS].live = &f->bolt_pool;
    f->pools[HALO_LIGHTNINGS].codec = &halo_lightning_codec;
    assert(chupa_datum_init(&f->pools[HALO_LIGHTNINGS].candidate, f->bolt_stage, sizeof(f->bolt_stage),
                            BOLTS, 8, 1));
    assert(halo_pool_regions(&f->state, f->regions, f->pools));
}

static void seal(unsigned char *wire, size_t size)
{
    uint32_t crc = chupa_crc32_update(chupa_crc32_begin(), wire, size-4) ^ UINT32_MAX;
    for (unsigned i = 0; i < 4; ++i) wire[size-4+i] = (unsigned char)(crc >> (8*i));
}

int main(void)
{
    static struct fixture a, b;
    static unsigned char wire[32768], again[32768], image[IMAGE];
    open_map(&a);
    open_map(&b);
    uint32_t group = chupa_datum_new(&a.groups.pool);
    a.groups.rows[0].actual_value = 0.625f;
    uint32_t first = chupa_datum_new(&a.volume_pool);
    uint32_t hole = chupa_datum_new(&a.volume_pool);
    uint32_t last = chupa_datum_new(&a.volume_pool);
    assert(first == 0xffff0000u && hole == 0x80000001u && last == 0x80010002u);
    a.volumes[0].unused = 0xffff;
    a.volumes[0].definition = 0x81234567;
    a.volumes[2].definition = 0x82345678;
    assert(chupa_datum_delete(&a.volume_pool, hole));
    uint32_t bolt = chupa_datum_new(&a.bolt_pool);
    assert(bolt == 0xe96c0000u);
    a.bolts[0].definition = 0x87654321;
    size_t bytes = chupa_state_save(&a.state, wire, sizeof(wire));
    assert(bytes == 44 + 24 + 10 + 24 + 16 + 24 + 8);
    assert(!chupa_state_save(&a.state, again, bytes-1));
    assert(chupa_state_restore(&b.state, wire, bytes));
    assert(chupa_datum_get(&b.volume_pool, first) == &b.volumes[0]);
    assert(chupa_datum_get(&b.bolt_pool, bolt) == &b.bolts[0]);
    assert(b.bolts[0].definition == 0x87654321);
    assert(!b.volumes[0].unused && b.volumes[0].definition == 0x81234567);
    assert(chupa_datum_scan(&b.volume_pool, 1, 1) == last);
    assert(chupa_datum_get(&b.groups.pool, group) == &b.groups.rows[0]);
    assert(b.groups.rows[0].actual_value == 0.625f);
    assert(chupa_state_save(&b.state, again, sizeof(again)) == bytes && !memcmp(wire, again, bytes));

    /* NONE in the last definition must fail after staging the first region. */
    b.groups.rows[0].actual_value = 1;
    b.volumes[2].definition = 7;
    memset(wire+bytes-12, 0xff, 4);
    size_t bolt_bytes = 24 + 8;
    seal(wire+bytes-4-bolt_bytes, bolt_bytes);
    seal(wire, bytes);
    assert(!chupa_state_restore(&b.state, wire, bytes) && !chupa_state_publish(&b.state));
    assert(b.groups.rows[0].actual_value == 1 && b.volumes[2].definition == 7);
    memset(image, 0xa5, sizeof(image));
    assert(halo_pool_capture(&a.volume_pool, &halo_volume_codec, image, sizeof(image)));
    assert(image[52] == 0xa5 && !image[58] && !image[59] && !image[68]);
    assert(halo_pool_stage(&b.pools[1].candidate, &halo_volume_codec, image, sizeof(image)));
    halo_pool_publish(&b.pools[1]);
    assert(b.volumes[2].definition == a.volumes[2].definition);
    assert(!chupa_datum_get(&b.volume_pool, hole));
    for (unsigned i = 2; i < VOLUMES; ++i) {
        uint32_t next = chupa_datum_new(&a.volume_pool);
        assert(next == chupa_datum_new(&b.volume_pool));
        if (i == 2) assert(next == 0x80020001u);
        assert(next != UINT32_MAX && !chupa_datum_get(&b.volume_pool, hole));
    }
    assert(chupa_datum_new(&b.volume_pool) == UINT32_MAX);
    for (unsigned i = 1; i < DEVICE_GROUP_CAPACITY; ++i)
        assert(chupa_datum_new(&a.groups.pool) != UINT32_MAX);
    for (unsigned i = 1; i < BOLTS; ++i)
        assert(chupa_datum_new(&a.bolt_pool) != UINT32_MAX);
    assert(chupa_datum_new(&a.bolt_pool) == UINT32_MAX);
    enum { ITERATIONS = 100 };
    clock_t start = clock();
    for (unsigned i = 0; i < ITERATIONS; ++i) {
        bytes = chupa_state_save(&a.state, wire, sizeof(wire));
        assert(bytes == 44 + 72 + 10 * DEVICE_GROUP_CAPACITY + 8 * (VOLUMES + BOLTS));
        assert(chupa_state_restore(&b.state, wire, bytes));
    }
    printf("full pools: live rows=%zu candidate rows=%zu wire=%zu save+restore=%.1f us CPU\n",
           sizeof(a.groups.rows)+sizeof(a.volumes)+sizeof(a.bolts),
           sizeof(a.group_stage)+sizeof(a.volume_stage)+sizeof(a.bolt_stage),
           bytes, 1e6*(clock()-start)/CLOCKS_PER_SEC/ITERATIONS);
    return 0;
}
