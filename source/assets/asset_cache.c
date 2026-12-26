#ifdef CHUPA_BLOOD_ASSETS
#include "asset_cache.h"
#include <stdint.h>

extern uint32_t chupa_blood_assets_cache_init(uint64_t cache_addr, uint64_t read_at,
    uint64_t context, uint64_t source_bytes, uint64_t catalog_addr, uint64_t count,
    uint64_t storage_addr, uint64_t storage_bytes, uint64_t slots,
    uint64_t scratch_addr, uint64_t scratch_bytes);
extern uint32_t chupa_blood_assets_cache_acquire(uint64_t cache_addr, uint64_t id,
    uint64_t view_addr);
extern uint32_t chupa_blood_assets_cache_release(uint64_t cache_addr, uint64_t id);

enum chupa_asset_status chupa_asset_cache_init(struct chupa_asset_cache *cache,
    struct chupa_asset_source source, const struct chupa_asset_entry *catalog, size_t count,
    void *storage, size_t storage_bytes, size_t slots, void *scratch, size_t scratch_bytes)
{
    if (!cache) return CHUPA_ASSET_INVALID;
    return (enum chupa_asset_status)chupa_blood_assets_cache_init(
        (uint64_t)(uintptr_t)cache, (uint64_t)(uintptr_t)source.read_at,
        (uint64_t)(uintptr_t)source.context, source.bytes,
        (uint64_t)(uintptr_t)catalog, count, (uint64_t)(uintptr_t)storage, storage_bytes,
        slots, (uint64_t)(uintptr_t)scratch, scratch_bytes);
}

enum chupa_asset_status chupa_asset_acquire(struct chupa_asset_cache *cache, size_t id,
    struct chupa_asset_view *view)
{
    if (!cache || !view) return CHUPA_ASSET_INVALID;
    return (enum chupa_asset_status)chupa_blood_assets_cache_acquire(
        (uint64_t)(uintptr_t)cache, id, (uint64_t)(uintptr_t)view);
}

int chupa_asset_release(struct chupa_asset_cache *cache, size_t id)
{
    if (!cache) return 0;
    return (int)chupa_blood_assets_cache_release((uint64_t)(uintptr_t)cache, id);
}
#else
#include "asset_cache.h"

#include <assert.h>
#include <string.h>

enum chupa_asset_status chupa_asset_cache_init(struct chupa_asset_cache *cache,
	struct chupa_asset_source source, const struct chupa_asset_entry *catalog, size_t count,
	void *storage, size_t storage_bytes, size_t slots, void *scratch, size_t scratch_bytes)
{
	if (!cache || !source.read_at || !catalog || !count || !storage || !slots ||
		slots > CHUPA_ASSET_CACHE_MAX_SLOTS || slots > storage_bytes || (!scratch && scratch_bytes))
		return CHUPA_ASSET_INVALID;
	memset(cache, 0, sizeof(*cache));
	cache->source = source;
	cache->catalog = catalog;
	cache->count = count;
	cache->storage = storage;
	cache->slot_bytes = storage_bytes / slots;
	cache->slots = slots;
	cache->scratch = scratch;
	cache->scratch_bytes = scratch_bytes;
	return CHUPA_ASSET_OK;
}

static size_t find_slot(const struct chupa_asset_cache *cache, size_t id, size_t *victim)
{
	size_t index, empty = cache->slots, unpinned = cache->slots;
	for (index = 0; index < cache->slots; ++index)
	{
		const struct chupa_asset_slot *slot = &cache->slot[index];
		if (slot->loaded && slot->id == id)
			return index;
		if (!slot->loaded && empty == cache->slots)
			empty = index;
		if (slot->loaded && !slot->references && unpinned == cache->slots)
			unpinned = index;
	}
	*victim = empty != cache->slots ? empty : unpinned;
	return cache->slots;
}

static enum chupa_asset_status load_slot(struct chupa_asset_cache *cache, size_t index,
	const struct chupa_asset_entry *entry)
{
	void *output = cache->storage + index * cache->slot_bytes;
	void *input = entry->decode ? cache->scratch : output;

	if (!entry->encoded_bytes || !entry->decoded_bytes ||
		!chupa_asset_range_valid(cache->source.bytes, entry->offset, entry->encoded_bytes) ||
		(!entry->decode && entry->encoded_bytes != entry->decoded_bytes))
		return CHUPA_ASSET_INVALID;
	if (entry->decoded_bytes > cache->slot_bytes || (entry->decode && entry->encoded_bytes > cache->scratch_bytes))
		return CHUPA_ASSET_CAPACITY;
	assert(index < cache->slots);
	assert(!cache->slot[index].references);
	cache->slot[index].loaded = 0;
	if (!chupa_asset_read(&cache->source, entry->offset, input, entry->encoded_bytes))
		return CHUPA_ASSET_IO;
	if (entry->decode && !entry->decode(input, entry->encoded_bytes, output, entry->decoded_bytes))
		return CHUPA_ASSET_DECODE;
	return CHUPA_ASSET_OK;
}

enum chupa_asset_status chupa_asset_acquire(struct chupa_asset_cache *cache, size_t id, struct chupa_asset_view *view)
{
	size_t index, victim;
	const struct chupa_asset_entry *entry;
	struct chupa_asset_slot *slot;

	if (!cache || !view || id >= cache->count)
		return CHUPA_ASSET_INVALID;
	entry = &cache->catalog[id];
	index = find_slot(cache, id, &victim);
	if (index == cache->slots)
	{
		enum chupa_asset_status status;
		if (victim == cache->slots)
			return CHUPA_ASSET_CAPACITY;
		index = victim;
		status = load_slot(cache, index, entry);
		if (status != CHUPA_ASSET_OK)
			return status;
		cache->slot[index].id = id;
		cache->slot[index].loaded = 1;
	}
	slot = &cache->slot[index];
	if (slot->references == UINT32_MAX)
		return CHUPA_ASSET_CAPACITY;
	++slot->references;
	view->data = cache->storage + index * cache->slot_bytes;
	view->bytes = entry->decoded_bytes;
	return CHUPA_ASSET_OK;
}

int chupa_asset_release(struct chupa_asset_cache *cache, size_t id)
{
	size_t index, unused;
	if (!cache || id >= cache->count)
		return 0;
	index = find_slot(cache, id, &unused);
	if (index == cache->slots || !cache->slot[index].references)
		return 0;
	--cache->slot[index].references;
	return 1;
}
#endif
