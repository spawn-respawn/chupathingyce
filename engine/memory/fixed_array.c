#include "fixed_array.h"

#include <stdint.h>
#include <string.h>

static bool valid(const struct chupa_fixed_array *array)
{
	return array && array->storage && array->stride &&
		array->capacity <= SIZE_MAX / array->stride && array->count <= array->capacity;
}

bool chupa_fixed_array_resize(struct chupa_fixed_array *array, size_t count)
{
	if (!valid(array) || count > array->capacity)
		return false;

	unsigned char *storage = array->storage;
	size_t stride = array->stride;
	if (count > array->count)
		memset(storage + array->count * stride, 0, (count - array->count) * stride);
	else if (count < array->count)
		memset(storage + count * stride, array->vacant_byte, (array->count - count) * stride);
	array->count = count;
	return true;
}

bool chupa_fixed_array_erase(struct chupa_fixed_array *array, size_t index)
{
	if (!valid(array) || index >= array->count)
		return false;

	unsigned char *storage = array->storage;
	size_t stride = array->stride;
	if (index + 1 < array->count)
		memmove(storage + index * stride, storage + (index + 1) * stride,
			(array->count - index - 1) * stride);
	--array->count;
	memset(storage + array->count * stride, array->vacant_byte, stride);
	return true;
}
