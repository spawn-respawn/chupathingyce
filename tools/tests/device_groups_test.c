#include "../../games/halo/gameplay/devices/device_group_definition.h"
#include "../../games/halo/gameplay/devices/device_group_store.h"
#include <assert.h>
#include <stddef.h>
#include <string.h>

static void import_groups(void)
{
    struct scenario_device_group source[DEVICE_GROUP_CAPACITY] = {0};
    struct device_group_catalog catalog;
    static_assert(sizeof(*source) == 0x34 && offsetof(struct scenario_device_group, flags) == 0x24,
                   "scenario device group layout");
    device_group_import(&catalog, NULL, 0);
    assert(!catalog.count);
    source[0].initial_value = 0.75f;
    source[0].flags = 0xfe;
    source[1023].initial_value = 0.25f;
    source[1023].flags = 3;
    device_group_import(&catalog, source, DEVICE_GROUP_CAPACITY + 1);
    memset(source, 0, sizeof(source));
    assert(catalog.count == 1024);
    assert(catalog.groups[0].initial_value == 0.75f && !catalog.groups[0].change_once);
    assert(catalog.groups[1023].initial_value == 0.25f && catalog.groups[1023].change_once);
}

static void native_slots(void)
{
    struct device_group_store store;
    assert(device_group_store_open(&store, 0xe564));
    assert(!device_group_resolve(&store, -1));
    for (int i = 0; i < DEVICE_GROUP_CAPACITY; ++i) {
        uint32_t id = chupa_datum_new(&store.pool);
        assert(chupa_entity_slot(id) == i && device_group_handle(&store, i) == id);
        device_group_resolve(&store, i)->actual_value = (float)i;
    }
    assert(chupa_datum_new(&store.pool) == UINT32_MAX);
    assert(!device_group_resolve(&store, DEVICE_GROUP_CAPACITY));
    uint32_t old = device_group_handle(&store, 7);
    assert(chupa_datum_delete(&store.pool, old));
    assert(!device_group_resolve(&store, 7));
    assert(chupa_entity_slot(chupa_datum_new(&store.pool)) == 7);
    assert(!chupa_datum_get(&store.pool, old));
    assert(device_group_resolve(&store, 7)->actual_value == 0);
    assert(device_group_resolve(&store, 8)->actual_value == 8);
    assert(device_group_store_open(&store, 0xe564));
    assert(!device_group_resolve(&store, 8));
}

/* Independent fixture for the converted shell's little-endian 0x38 header.
 * Exercise a legacy hole with stale payload and a non-default generation. */
static void legacy_fixture(void)
{
    unsigned char image[8248] = {
        [44] = 1, [46] = 3, [48] = 2, [50] = 0x67, [51] = 0xe5,
        [52] = 0x38, [55] = 0x40,
        [56] = 0x64, [57] = 0xe5, [58] = 3, [62] = 0x40, [63] = 0x3f,
        [66] = 0xff,
        [72] = 0x66, [73] = 0xe5, [74] = 4, [79] = 0x3f
    };
    struct device_group_store candidate;
    assert(device_group_stage(&candidate, image, sizeof(image)));
    assert(candidate.rows[0].actual_value == 0.75f && candidate.rows[0].flags == 3);
    assert(!device_group_resolve(&candidate, 1));
    assert(candidate.rows[2].actual_value == 0.5f && candidate.rows[2].flags == 4);
    assert(chupa_datum_new(&candidate.pool) == 0xe5670001u);
    assert(device_group_capture(&candidate, image, sizeof(image)));
    assert(image[44] == 2 && image[48] == 3 && image[50] == 0x68);
    assert(image[52] == 0x38 && image[55] == 0x40 && !image[66]);
}

static void legacy_checkpoint(void)
{
    struct device_group_store live = {0}, candidate = {0}, moved = {0};
    unsigned char image[8248], again[8248];
    memset(image, 0xa5, sizeof(image));
    assert(sizeof(image) == DEVICE_GROUP_IMAGE);
    assert(device_group_store_open(&live, 0xe564));
    for (unsigned i = 0; i < DEVICE_GROUP_CAPACITY; ++i) {
        assert(chupa_entity_slot(chupa_datum_new(&live.pool)) == i);
        live.rows[i].actual_value = (float)i;
        live.rows[i].flags = i & 7;
    }
    assert(device_group_capture(&live, image, sizeof(image)));
    assert(image[52] == 0xa5 && image[55] == 0xa5 && image[43] == 0xa5);
    assert(device_group_stage(&candidate, image, sizeof(image)));
    device_group_publish(&moved, &candidate);
    assert(device_group_resolve(&moved, 1023) == &moved.rows[1023]);
    assert(moved.rows[1023].actual_value == 1023 && moved.rows[1023].flags == 7);
    assert(chupa_datum_delete(&live.pool, device_group_handle(&live, 17)));
    assert(device_group_capture(&live, image, sizeof(image)));
    assert(!device_group_stage(&candidate, image, sizeof(image)-1));
    image[sizeof(image)-6] ^= 8;
    assert(!device_group_stage(&candidate, image, sizeof(image)));
    assert(moved.pool.live == 1024 && moved.rows[17].actual_value == 17);
    image[sizeof(image)-6] ^= 8;
    assert(device_group_stage(&candidate, image, sizeof(image)));
    device_group_publish(&moved, &candidate);
    memset(again, 0xa5, sizeof(again));
    assert(device_group_capture(&moved, again, sizeof(again)));
    assert(!memcmp(image, again, sizeof(image)));
    assert(!device_group_resolve(&moved, 17));
    assert(chupa_datum_new(&live.pool) == chupa_datum_new(&moved.pool));
    assert(moved.rows[17].actual_value == 0);
}

int main(void)
{
    legacy_fixture();
    legacy_checkpoint();
    native_slots();
    import_groups();
    return 0;
}
