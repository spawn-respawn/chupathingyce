#ifndef CHUPA_SERIALIZATION_CRC32_H
#define CHUPA_SERIALIZATION_CRC32_H

#include <stddef.h>
#include <stdint.h>

/* Reflected IEEE CRC-32. The streaming state is raw: XOR it with UINT32_MAX
 * after the final update to get the conventional checksum. */
uint32_t chupa_crc32_begin(void);

/* The buffer must hold at least length bytes; NULL is valid at length zero. */
uint32_t chupa_crc32_update(uint32_t crc, const void *buffer, size_t length);

#endif
