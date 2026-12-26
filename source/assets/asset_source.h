#ifndef CHUPA_ASSETS_ASSET_SOURCE_H
#define CHUPA_ASSETS_ASSET_SOURCE_H

#include <stddef.h>
#include <stdio.h>

#include "../../port/linux/game/content_bytes.h"

/* An immutable byte range. read_at must fill the whole request or return 0;
 * a failed read may leave a partial output. The adapter context and its
 * backing bytes must outlive all reads. Do not overlap input and output. */
typedef int (*chupa_asset_read_at)(void *context, uint64_t offset, void *out, size_t bytes);
struct chupa_asset_source
{
	chupa_asset_read_at read_at;
	void *context;
	uint64_t bytes;
};

int chupa_asset_read(const struct chupa_asset_source *source, uint64_t offset, void *out, size_t bytes);
struct chupa_asset_source chupa_asset_memory(const void *data, size_t bytes);

/* Open a binary file up to 2 GiB - 1. The caller owns the FILE and must close
 * it after the last read. Reads seek the file; do not share it concurrently.
 * On failure neither output is modified. */
int chupa_asset_file_open(const char *path, FILE **file, struct chupa_asset_source *source);

/* Bind a seekable FILE opened by an adapter. Ownership stays with the
 * caller. File position is unspecified after binding (including failure). */
int chupa_asset_file_source(FILE *file, struct chupa_asset_source *source);

#endif
