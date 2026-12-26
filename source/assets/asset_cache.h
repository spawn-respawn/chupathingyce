#ifndef CHUPA_ASSETS_ASSET_CACHE_H
#define CHUPA_ASSETS_ASSET_CACHE_H

#include "asset_source.h"

/* The catalog indexes immutable byte ranges in one source. A decoder writes
 * exactly decoded_bytes on success. With no decoder the asset is raw. */
typedef int (*chupa_asset_decode)(const void *encoded, size_t encoded_bytes, void *decoded, size_t decoded_bytes);
struct chupa_asset_entry
{
	uint64_t offset;
	size_t encoded_bytes, decoded_bytes;
	chupa_asset_decode decode;
};

enum { CHUPA_ASSET_CACHE_MAX_SLOTS = 32 };
enum chupa_asset_status
{
	CHUPA_ASSET_OK,
	CHUPA_ASSET_INVALID,
	CHUPA_ASSET_CAPACITY,
	CHUPA_ASSET_IO,
	CHUPA_ASSET_DECODE,
};

struct chupa_asset_view
{
	const void *data;
	size_t bytes;
};

/* Caller-owned, private state. Single-threaded; never call back into the
 * cache from a source/decoder. Catalog, source and buffers must outlive it.
 * Scratch and storage must not overlap the source or each other. */
struct chupa_asset_cache
{
	struct chupa_asset_source source;
	const struct chupa_asset_entry *catalog;
	size_t count;
	unsigned char *storage;
	void *scratch;
	size_t slot_bytes, scratch_bytes, slots;
	struct chupa_asset_slot
	{
		size_t id;
		uint32_t references;
		int loaded;
	} slot[CHUPA_ASSET_CACHE_MAX_SLOTS];
};

/* Divides storage evenly across slots. Zero scratch is allowed for raw
 * assets only. Decoders must treat their buffers as byte storage. */
enum chupa_asset_status chupa_asset_cache_init(struct chupa_asset_cache *cache,
	struct chupa_asset_source source, const struct chupa_asset_entry *catalog, size_t count,
	void *storage, size_t storage_bytes, size_t slots, void *scratch, size_t scratch_bytes);

/* Each successful acquire pins one reference. Release once per acquire,
 * using the same catalog id. Do not use the view after releasing it.
 * Unpinned entries stay cached until space is needed. A failed miss can
 * evict an unpinned entry, but never changes a pinned view or the output. */
enum chupa_asset_status chupa_asset_acquire(struct chupa_asset_cache *cache, size_t id, struct chupa_asset_view *view);
int chupa_asset_release(struct chupa_asset_cache *cache, size_t id);

#endif
