#ifndef CHUPA_MEMORY_FIXED_ARRAY_H
#define CHUPA_MEMORY_FIXED_ARRAY_H

#include <stdbool.h>
#include <stddef.h>

/* Packed elements in caller-owned storage, at least capacity * stride bytes.
 * The allocation must outlive this view. No allocation or element callbacks.
 * Zero-initialize a new view's count; resize clears new elements to zero and
 * fills retired elements with vacant_byte. Other vacant bytes are untouched. */
struct chupa_fixed_array
{
	void *storage;
	size_t capacity;
	size_t stride;
	size_t count;
	unsigned char vacant_byte;
};

/* Both operations leave storage and count unchanged on failure. Erase keeps
 * the original ordering; any pointers into shifted elements are invalidated. */
bool chupa_fixed_array_resize(struct chupa_fixed_array *array, size_t count);
bool chupa_fixed_array_erase(struct chupa_fixed_array *array, size_t index);

#endif
