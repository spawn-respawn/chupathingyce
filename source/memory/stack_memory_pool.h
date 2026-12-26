/*
STACK_MEMORY_POOL.H

header included in hcex build.
*/

#ifndef __STACK_MEMORY_POOL_H
#define __STACK_MEMORY_POOL_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct stack_memory_pool;

/* ---------- prototypes/STACK_MEMORY_POOL.C */

void stack_memory_pool_reset(
	struct stack_memory_pool *pool);
void *pool_new_pointer(
	struct stack_memory_pool *pool,
	int32_t allocation_size,
	char const *file,
	uint32_t line);
void dispose_pointer(
	struct stack_memory_pool *pool,
	void *pointer);
void *pool_resize_pointer(
	struct stack_memory_pool *pool,
	void *pointer,
	int32_t allocation_size,
	char const *file,
	uint32_t line);
/* port: the most the pool has held at once, its bytes and its blocks */
void stack_memory_pool_usage(
	struct stack_memory_pool *pool,
	int32_t *maximum_bytes_used,
	uint32_t *maximum_blocks_used);

/* ---------- globals */

/* ---------- public code */

#endif // __STACK_MEMORY_POOL_H
