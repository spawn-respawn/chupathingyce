#include "asset_source.h"

#include <string.h>

#ifdef CHUPA_BLOOD_ASSETS
#include <stdbool.h>
#include <stdint.h>
extern uint32_t chupa_blood_assets_read(uint64_t read_at, uint64_t context, uint64_t total,
    uint64_t offset, uint64_t destination, uint64_t bytes);

bool chupa_host_assets_read_at_raw(uint64_t callback, uint64_t context, uint64_t offset,
                                   uint64_t destination, uint64_t bytes)
{
    if (!callback) return false;
    int (*read_at)(void *, uint64_t, void *, size_t) =
        (int (*)(void *, uint64_t, void *, size_t))(uintptr_t)callback;
    return read_at((void *)(uintptr_t)context, offset, (void *)(uintptr_t)destination,
                   (size_t)bytes) != 0;
}

bool chupa_host_assets_decode_raw(uint64_t callback, uint64_t encoded, uint64_t encoded_bytes,
                                  uint64_t decoded, uint64_t decoded_bytes)
{
    if (!callback) return false;
    int (*decode)(const void *, size_t, void *, size_t) =
        (int (*)(const void *, size_t, void *, size_t))(uintptr_t)callback;
    return decode((const void *)(uintptr_t)encoded, (size_t)encoded_bytes,
                  (void *)(uintptr_t)decoded, (size_t)decoded_bytes) != 0;
}

int chupa_asset_read(const struct chupa_asset_source *source, uint64_t offset, void *out, size_t bytes)
{
    if (!source) return 0;
    return (int)chupa_blood_assets_read((uint64_t)(uintptr_t)source->read_at,
        (uint64_t)(uintptr_t)source->context, source->bytes, offset,
        (uint64_t)(uintptr_t)out, bytes);
}
#else
int chupa_asset_read(const struct chupa_asset_source *source, uint64_t offset, void *out, size_t bytes)
{
	if (!source || !source->read_at || !chupa_asset_range_valid(source->bytes, offset, bytes))
		return 0;
	if (bytes == 0)
		return 1;
	return out && source->read_at(source->context, offset, out, bytes);
}
#endif

static int read_memory(void *context, uint64_t offset, void *out, size_t bytes)
{
	if (!context)
		return 0;
	memcpy(out, (const unsigned char *)context + (size_t)offset, bytes);
	return 1;
}

struct chupa_asset_source chupa_asset_memory(const void *data, size_t bytes)
{
	struct chupa_asset_source source = {read_memory, (void *)data, bytes};
	return source;
}

static int read_file(void *context, uint64_t offset, void *out, size_t bytes)
{
	FILE *file = context;
	return fseek(file, (int32_t)offset, SEEK_SET) == 0 && fread(out, 1, bytes, file) == bytes;
}

int chupa_asset_file_open(const char *path, FILE **file, struct chupa_asset_source *source)
{
	FILE *opened;

	if (!path || !file || !source || !(opened = fopen(path, "rb")))
		return 0;
	if (!chupa_asset_file_source(opened, source))
	{
		fclose(opened);
		return 0;
	}
	*file = opened;
	return 1;
}

int chupa_asset_file_source(FILE *file, struct chupa_asset_source *source)
{
	/* Check the full host file offset before narrowing to the supported range. */
	int64_t bytes;

	if (!file || !source || fseek(file, 0, SEEK_END) != 0)
		return 0;
	bytes = ftell(file);
	if (bytes < 0 || bytes > INT32_MAX)
		return 0;
	source->read_at = read_file;
	source->context = file;
	source->bytes = (uint64_t)bytes;
	return 1;
}
