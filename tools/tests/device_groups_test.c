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

int main(void)
{
    native_slots();
    import_groups();
    return 0;
}
