#ifndef CHUPA_MEMORY_ARENA_H
#define CHUPA_MEMORY_ARENA_H

#include <stdbool.h>
#include <stddef.h>

/* Initialize with caller-owned writable storage, its size, and used = 0.
 * One owner at a time. Rewinding invalidates allocations after the mark. */
struct chupa_arena
{
	unsigned char *storage;
	size_t capacity;
	size_t used;
};

/* Size and alignment must be nonzero; alignment must be a power of two.
 * Failure returns NULL without consuming space. Allocations are not cleared. */
void *chupa_arena_allocate(struct chupa_arena *arena, size_t size, size_t alignment);

/* Save a mark from arena->used. Only rewind to marks in the current lifetime,
 * not marks from before an earlier rewind that invalidated them. */
bool chupa_arena_rewind(struct chupa_arena *arena, size_t mark);

#endif
