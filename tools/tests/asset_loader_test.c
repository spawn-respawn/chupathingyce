#include "../../source/assets/asset_cache.h"

#include <assert.h>
#include <string.h>

static unsigned decode_calls;

static int decode_word(const void *encoded, size_t encoded_bytes, void *decoded, size_t decoded_bytes)
{
	uint16_t value;
	++decode_calls;
	if (encoded_bytes != 2 || decoded_bytes != sizeof(value))
		return 0;
	value = content_u16be(encoded);
	memcpy(decoded, &value, sizeof(value));
	return 1;
}

static void test_catalog_lifetime(void)
{
	const unsigned char input[] = {0x12, 0x34, 'a', 'b', 'c'};
	const struct chupa_asset_entry entries[] = {
		{0, 2, 2, decode_word}, {2, 3, 3, NULL},
		{1, 1, 2, decode_word}, {UINT64_MAX, 2, 2, NULL}, {0, 4, 4, NULL},
	};
	unsigned char storage[3], scratch[2];
	struct chupa_asset_cache cache;
	struct chupa_asset_view a, b;
	uint16_t value;

	assert(chupa_asset_cache_init(&cache, chupa_asset_memory(input, sizeof(input)), entries, 5,
		storage, sizeof(storage), 1, scratch, sizeof(scratch)) == CHUPA_ASSET_OK);
	assert(chupa_asset_acquire(&cache, 0, &a) == CHUPA_ASSET_OK);
	memcpy(&value, a.data, sizeof(value));
	assert(value == 0x1234 && decode_calls == 1);
	assert(chupa_asset_acquire(&cache, 0, &b) == CHUPA_ASSET_OK && a.data == b.data && decode_calls == 1);
	assert(chupa_asset_release(&cache, 0));
	assert(chupa_asset_acquire(&cache, 1, &b) == CHUPA_ASSET_CAPACITY && b.data == a.data && b.bytes == 2);
	assert(chupa_asset_release(&cache, 0));
	assert(!chupa_asset_release(&cache, 0));
	assert(chupa_asset_acquire(&cache, 3, &b) == CHUPA_ASSET_INVALID);
	assert(chupa_asset_acquire(&cache, 4, &b) == CHUPA_ASSET_CAPACITY);
	assert(chupa_asset_acquire(&cache, 0, &a) == CHUPA_ASSET_OK && decode_calls == 1);
	assert(chupa_asset_release(&cache, 0));
	assert(chupa_asset_acquire(&cache, 2, &b) == CHUPA_ASSET_DECODE && decode_calls == 2);
	assert(chupa_asset_acquire(&cache, 1, &b) == CHUPA_ASSET_OK);
	assert(b.bytes == 3 && !memcmp(b.data, "abc", 3));
	assert(chupa_asset_release(&cache, 1));
	assert(chupa_asset_acquire(&cache, 0, &a) == CHUPA_ASSET_OK && decode_calls == 3);
	assert(chupa_asset_release(&cache, 0));
}

static void test_file_source(void)
{
	const char *path = "asset-loader-fixture.bin";
	struct chupa_asset_source source;
	struct chupa_asset_entry entry = {1, 2, 2, NULL};
	struct chupa_asset_cache cache;
	struct chupa_asset_view view;
	char output[2] = {'?', '?'};
	FILE *file = fopen(path, "wb");
	assert(file && fwrite("abcd", 1, 4, file) == 4);
	assert(fclose(file) == 0);
	file = fopen(path, "rb");
	assert(file && chupa_asset_file_source(file, &source) && source.bytes == 4);
	assert(chupa_asset_read(&source, 4, NULL, 0));
	assert(!chupa_asset_read(&source, 3, output, 2) && output[0] == '?');
	assert(chupa_asset_cache_init(&cache, source, &entry, 1, output, sizeof(output), 1, NULL, 0) == CHUPA_ASSET_OK);
	assert(chupa_asset_acquire(&cache, 0, &view) == CHUPA_ASSET_OK);
	assert(view.bytes == 2 && !memcmp(view.data, "bc", 2));
	assert(chupa_asset_release(&cache, 0));
	assert(fclose(file) == 0);
	assert(chupa_asset_file_open(path, &file, &source) && source.bytes == 4);
	assert(fclose(file) == 0 && remove(path) == 0);
}

int main(void)
{
	test_catalog_lifetime();
	test_file_source();
	return 0;
}
