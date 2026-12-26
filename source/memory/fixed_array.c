#ifdef CHUPA_BLOOD_MEMORY
#include "fixed_array.h"
#include <stdint.h>
#include <string.h>

struct chupa_blood_fixed_result { bool ok; uint64_t count; };
extern struct chupa_blood_fixed_result chupa_blood_memory_fixed_array_resize(
    unsigned char *storage, size_t storage_bytes, uint64_t capacity, uint64_t stride,
    uint64_t count, uint8_t vacant_byte, uint64_t new_count);
extern struct chupa_blood_fixed_result chupa_blood_memory_fixed_array_erase(
    unsigned char *storage, size_t storage_bytes, uint64_t capacity, uint64_t stride,
    uint64_t count, uint8_t vacant_byte, uint64_t index);

static bool storage_bytes(const struct chupa_fixed_array *array, size_t *bytes)
{
    if (!array || !array->storage || !array->stride ||
        array->capacity > SIZE_MAX / array->stride) return false;
    *bytes = (size_t)(array->capacity * array->stride);
    return true;
}

bool chupa_fixed_array_resize(struct chupa_fixed_array *array, size_t count)
{
    size_t bytes;
    if (!storage_bytes(array, &bytes) || array->count > array->capacity ||
        count > array->capacity) return false;
    struct chupa_blood_fixed_result result = chupa_blood_memory_fixed_array_resize(
        array->storage, bytes, array->capacity, array->stride, array->count,
        array->vacant_byte, count);
    if (!result.ok) return false;
    array->count = (size_t)result.count;
    return true;
}

bool chupa_fixed_array_erase(struct chupa_fixed_array *array, size_t index)
{
    size_t bytes;
    if (!storage_bytes(array, &bytes) || array->count > array->capacity ||
        index >= array->count) return false;
    struct chupa_blood_fixed_result result = chupa_blood_memory_fixed_array_erase(
        array->storage, bytes, array->capacity, array->stride, array->count,
        array->vacant_byte, index);
    if (!result.ok) return false;
    array->count = (size_t)result.count;
    return true;
}

#else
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
#endif
