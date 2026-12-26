#ifdef CHUPA_BLOOD_MEMORY
#include "arena.h"
#include <stdint.h>

struct chupa_blood_arena_result { bool ok; uint64_t offset, used; };
extern struct chupa_blood_arena_result chupa_blood_memory_arena_allocate(
    uint64_t base_address, uint64_t used, uint64_t capacity,
    uint64_t size, uint64_t alignment);
extern bool chupa_blood_memory_arena_rewind(uint64_t used, uint64_t capacity, uint64_t mark);

void *chupa_arena_allocate(struct chupa_arena *arena, size_t size, size_t alignment)
{
    if (!arena || !arena->storage) return NULL;
    struct chupa_blood_arena_result result = chupa_blood_memory_arena_allocate(
        (uint64_t)(uintptr_t)arena->storage, arena->used, arena->capacity, size, alignment);
    if (!result.ok) return NULL;
    arena->used = (size_t)result.used;
    return arena->storage + result.offset;
}

bool chupa_arena_rewind(struct chupa_arena *arena, size_t mark)
{
    if (!arena || !chupa_blood_memory_arena_rewind(arena->used, arena->capacity, mark))
        return false;
    arena->used = mark;
    return true;
}

#else
#include "arena.h"

#include <stdint.h>

void *chupa_arena_allocate(struct chupa_arena *arena, size_t size, size_t alignment)
{
	if (!arena || !arena->storage || arena->used > arena->capacity ||
		!size || !alignment || (alignment & (alignment - 1)) || alignment > UINTPTR_MAX)
		return NULL;

	size_t available = arena->capacity - arena->used;
	if (size > available)
		return NULL;

	unsigned char *next = arena->storage + arena->used;
	const uintptr_t mask = (uintptr_t)alignment - 1;
	size_t padding = (size_t)((0 - (uintptr_t)next) & mask);
	if (padding > available - size)
		return NULL;

	arena->used += padding + size;
	return next + padding;
}

bool chupa_arena_rewind(struct chupa_arena *arena, size_t mark)
{
	if (!arena || arena->used > arena->capacity || mark > arena->used)
		return false;
	arena->used = mark;
	return true;
}
#endif
