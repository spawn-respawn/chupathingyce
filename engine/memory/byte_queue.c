#ifdef CHUPA_BLOOD_MEMORY
#include "byte_queue.h"
#include <assert.h>
#include <stdint.h>

struct chupa_blood_queue_write { bool ok; uint64_t write_offset; };
struct chupa_blood_queue_read { bool ok; uint64_t read_offset; };
extern uint64_t chupa_blood_memory_byte_queue_size(
    uint64_t storage_bytes, uint64_t read_offset, uint64_t write_offset);
extern uint64_t chupa_blood_memory_byte_queue_free(
    uint64_t storage_bytes, uint64_t read_offset, uint64_t write_offset);
extern struct chupa_blood_queue_write chupa_blood_memory_byte_queue_write(
    unsigned char *storage, size_t storage_bytes, uint64_t read_offset, uint64_t write_offset,
    const unsigned char *source, size_t source_bytes);
extern struct chupa_blood_queue_read chupa_blood_memory_byte_queue_read(
    const unsigned char *storage, size_t storage_bytes, uint64_t read_offset, uint64_t write_offset,
    unsigned char *destination, size_t destination_bytes, bool advance);

size_t chupa_byte_queue_size(const struct chupa_byte_queue *queue)
{
    assert(queue && queue->storage);
    assert(queue->read_offset < queue->storage_bytes);
    assert(queue->write_offset < queue->storage_bytes);
    return (size_t)chupa_blood_memory_byte_queue_size(queue->storage_bytes,
        queue->read_offset, queue->write_offset);
}

size_t chupa_byte_queue_free(const struct chupa_byte_queue *queue)
{
    return (size_t)chupa_blood_memory_byte_queue_free(queue->storage_bytes,
        queue->read_offset, queue->write_offset);
}

bool chupa_byte_queue_write(struct chupa_byte_queue *queue, const void *source, size_t bytes)
{
    if (bytes == 0) return true;
    if (!source || !queue || !queue->storage) return false;
    struct chupa_blood_queue_write result = chupa_blood_memory_byte_queue_write(
        queue->storage, queue->storage_bytes, queue->read_offset, queue->write_offset,
        (const unsigned char *)source, bytes);
    if (!result.ok) return false;
    queue->write_offset = (size_t)result.write_offset;
    return true;
}

bool chupa_byte_queue_read(struct chupa_byte_queue *queue, void *destination, size_t bytes, bool advance)
{
    if (bytes == 0) return true;
    if (!destination || !queue || !queue->storage) return false;
    struct chupa_blood_queue_read result = chupa_blood_memory_byte_queue_read(
        queue->storage, queue->storage_bytes, queue->read_offset, queue->write_offset,
        (unsigned char *)destination, bytes, advance);
    if (!result.ok) return false;
    queue->read_offset = (size_t)result.read_offset;
    return true;
}

#else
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
#endif
