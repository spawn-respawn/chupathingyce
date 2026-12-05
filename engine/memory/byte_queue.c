#include "byte_queue.h"

#include <assert.h>
#include <string.h>

size_t chupa_byte_queue_size(const struct chupa_byte_queue *queue)
{
	assert(queue && queue->storage);
	assert(queue->read_offset < queue->storage_bytes);
	assert(queue->write_offset < queue->storage_bytes);
	if (queue->write_offset >= queue->read_offset)
		return queue->write_offset - queue->read_offset;
	return queue->storage_bytes - queue->read_offset + queue->write_offset;
}

size_t chupa_byte_queue_free(const struct chupa_byte_queue *queue)
{
	return queue->storage_bytes - 1 - chupa_byte_queue_size(queue);
}

bool chupa_byte_queue_write(struct chupa_byte_queue *queue, const void *source, size_t bytes)
{
	size_t tail, offset = queue->write_offset;
	if (bytes == 0) return true;
	if (!source || bytes > chupa_byte_queue_free(queue)) return false;
	tail = queue->storage_bytes - offset;
	if (bytes < tail)
	{
		memcpy(queue->storage + offset, source, bytes);
		queue->write_offset = offset + bytes;
	}
	else
	{
		memcpy(queue->storage + offset, source, tail);
		memcpy(queue->storage, (const unsigned char *)source + tail, bytes - tail);
		queue->write_offset = bytes - tail;
	}
	return true;
}

bool chupa_byte_queue_read(struct chupa_byte_queue *queue, void *destination, size_t bytes, bool advance)
{
	size_t tail, offset = queue->read_offset;
	if (bytes == 0) return true;
	if (!destination || bytes > chupa_byte_queue_size(queue)) return false;
	tail = queue->storage_bytes - offset;
	if (bytes < tail)
	{
		memcpy(destination, queue->storage + offset, bytes);
		if (advance) queue->read_offset = offset + bytes;
	}
	else
	{
		memcpy(destination, queue->storage + offset, tail);
		memcpy((unsigned char *)destination + tail, queue->storage, bytes - tail);
		if (advance) queue->read_offset = bytes - tail;
	}
	return true;
}
