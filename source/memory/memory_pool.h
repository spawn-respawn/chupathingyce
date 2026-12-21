/*
MEMORY_POOL.H

header included in hcex build.
*/

#ifndef __MEMORY_POOL_H
#define __MEMORY_POOL_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct memory_pool_block
{
	uint32_t header_signature;
	int32_t size;
	void **reference;
	struct memory_pool_block *next_block;
	struct memory_pool_block *previous_block;
	uint32_t trailer_signature;
};

struct memory_pool
{
	uint32_t signature;
	char name[32];
	void *base_address;
	int32_t size;
	int32_t free_size;
	struct memory_pool_block *first_block;
	struct memory_pool_block *last_block;
};

/* ---------- prototypes/MEMORY_POOL.C */

struct memory_pool *memory_pool_new(
	char const *name,
	int32_t size);
void memory_pool_delete(
	struct memory_pool *pool);
int32_t memory_pool_allocation_size(
	int32_t size);
void memory_pool_initialize(
	struct memory_pool *pool,
	char const *name,
	int32_t size);
boolean memory_pool_block_allocate(
	struct memory_pool *pool,
	void **reference,
	int32_t size);
boolean memory_pool_block_reallocate(
	struct memory_pool *pool,
	void **reference,
	int32_t new_size);
void memory_pool_block_free(
	struct memory_pool *pool,
	void **reference);
void memory_pool_compact(
	struct memory_pool *pool);
int32_t memory_pool_get_free_size(
	struct memory_pool *pool);
int32_t memory_pool_get_used_size(
	struct memory_pool *pool);
int32_t memory_pool_get_contiguous_free_size(
	struct memory_pool *pool);

/* ---------- globals */

/* ---------- public code */

#endif // __MEMORY_POOL_H
