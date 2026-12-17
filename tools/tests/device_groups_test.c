#include "../../games/halo/gameplay/devices/device_group_definition.h"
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

int main(void)
{
    import_groups();
    return 0;
}
