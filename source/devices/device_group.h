#ifndef HALO_DEVICE_GROUP_H
#define HALO_DEVICE_GROUP_H

struct device_group_datum
{
	short identifier;
	unsigned short flags;
	float actual_value;
};

/* Borrowed until deletion, restore or map teardown. */
struct device_group_datum *device_group_lookup(short slot);

#endif
