#ifndef CHUPA_SERIALIZATION_BYTE_SWAP_H
#define CHUPA_SERIALIZATION_BYTE_SWAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Reverse each 2-, 4-, or 8-byte element in place. No alignment required.
 * The caller supplies count * width writable bytes. Invalid width, overflow,
 * or NULL with nonzero count fails without writing. */
static inline bool chupa_byte_swap_elements(void *memory, size_t count, size_t width)
{
	if (width != 2 && width != 4 && width != 8)
		return false;
	if (count > SIZE_MAX / width || (count != 0 && memory == NULL))
		return false;

	unsigned char *bytes = memory;
	for (size_t element = 0; element < count; ++element, bytes += width)
	{
		for (size_t i = 0; i < width / 2; ++i)
		{
			unsigned char first = bytes[i];
			bytes[i] = bytes[width - 1 - i];
			bytes[width - 1 - i] = first;
		}
	}
	return true;
}

#endif
