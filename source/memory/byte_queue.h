#ifndef CHUPA_MEMORY_BYTE_QUEUE_H
#define CHUPA_MEMORY_BYTE_QUEUE_H

#include <stdbool.h>
#include <stddef.h>

/* Single-threaded FIFO backed by caller-owned storage. One byte distinguishes
 * full from empty. Initialize with valid storage and zero offsets; the storage
 * must remain alive and must not overlap any read/write buffer. */
struct chupa_byte_queue
{
	unsigned char *storage;
	size_t storage_bytes;
	size_t read_offset, write_offset;
};

size_t chupa_byte_queue_size(const struct chupa_byte_queue *queue);
size_t chupa_byte_queue_free(const struct chupa_byte_queue *queue);
/* Transfers are all-or-nothing. A read with advance=false peeks. */
bool chupa_byte_queue_write(struct chupa_byte_queue *queue, const void *source, size_t bytes);
bool chupa_byte_queue_read(struct chupa_byte_queue *queue, void *destination, size_t bytes, bool advance);

#endif
