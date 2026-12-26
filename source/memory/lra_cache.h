/*
LRA_CACHE.H

header included in hcex build.
*/

#ifndef __LRA_CACHE_H
#define __LRA_CACHE_H
#include <stdint.h>
#pragma once

/* ---------- constants */

enum
{
	LRA_CACHE_SIGNATURE = 'lrac',
	LRA_BLOCK_SIGNATURE = 'Ablh',

	MAXIMUM_LRA_CACHE_NAME_LENGTH = 31,
};

enum
{
	_lra_block_locked_bit,
	_lra_block_deleted_bit,
};

/* ---------- macros */

/* ---------- types */

typedef void (*lra_update_proc)(
#ifdef HALO_64BIT
	void **address,
	void *new_address);
#else
	int32_t *address,
	int32_t new_address);
#endif

typedef void (*lra_delete_proc)(
#ifdef HALO_64BIT
	void **address);
#else
	int32_t *address);
#endif

/* ---------- structures */

struct lra_block
{
#ifdef HALO_64BIT
	void **address;
#else
	int32_t *address;
#endif
	uint32_t signature;
	int32_t size;
	struct lra_block *next;
};

struct lra_cache
{
	char name[MAXIMUM_LRA_CACHE_NAME_LENGTH+1];
	int32_t size;
	void *base_address;
	boolean malloced;
	struct lra_block *last_block;
	lra_update_proc update_proc;
	lra_delete_proc delete_proc;
	uint32_t signature;
};

/* ---------- prototypes/LRA_CACHE.C */

int32_t lra_full(
	struct lra_cache *cache);
struct lra_cache *lra_new(
	char const *name,
	int32_t size,
	lra_update_proc update_proc,
	lra_delete_proc delete_proc,
	void *base_address);
void lra_dispose(
	struct lra_cache *cache);
void lra_flush(
	struct lra_cache *cache);
void lra_free(
	struct lra_cache *cache,
	void *pointer);
void lra_lock(
	struct lra_cache *cache,
	void *pointer);
void lra_unlock(
	struct lra_cache *cache,
	void *pointer);
void *lra_allocate(
	struct lra_cache *cache,
	int32_t size,
#ifdef HALO_64BIT
	void **address);
#else
	int32_t *address);
#endif

/* ---------- globals */

/* ---------- public code */

#endif // __LRA_CACHE_H
