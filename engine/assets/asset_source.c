#include "asset_source.h"

#include <string.h>

int chupa_asset_read(const struct chupa_asset_source *source, uint64_t offset, void *out, size_t bytes)
{
	if (!source || !source->read_at || !chupa_asset_range_valid(source->bytes, offset, bytes))
		return 0;
	if (bytes == 0)
		return 1;
	return out && source->read_at(source->context, offset, out, bytes);
}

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
	/* The legacy build rewrites long, so capture ftell's full return value first. */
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
