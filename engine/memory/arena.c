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
