#ifndef HALO_DEVICE_GROUP_DEFINITION_H
#define HALO_DEVICE_GROUP_DEFINITION_H

/* Shared with the scenario validation schema. Input is a validated, loaded
 * tag block, not raw file bytes. No tag storage survives the projection. */
struct scenario_device_group
{
	char name[32];
	float initial_value;
	unsigned int flags;
	int unused[3];
};

enum { DEVICE_GROUP_CAPACITY = 1024 };

struct device_group_definition
{
	float initial_value;
	unsigned short change_once;
};

struct device_group_catalog
{
	struct device_group_definition groups[DEVICE_GROUP_CAPACITY];
	short count;
};

static inline void device_group_import(
	struct device_group_catalog *catalog,
	const struct scenario_device_group *source,
	int count)
{
	int i;
	catalog->count = count < 0 ? 0 : count > DEVICE_GROUP_CAPACITY ? DEVICE_GROUP_CAPACITY : count;
	for (i = 0; i < catalog->count; i++)
	{
		catalog->groups[i].initial_value = source[i].initial_value;
		catalog->groups[i].change_once = source[i].flags & 1u;
	}
}

#endif
