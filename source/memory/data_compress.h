/*
DATA_COMPRESS.H
*/

#ifndef __DATA_COMPRESS_H
#define __DATA_COMPRESS_H
#pragma once

/* ---------- headers */

#include "cseries.h"

/* ---------- structures */

struct compressed_data_header
{
	uint32_t decompressed_size;
};

/* ---------- prototypes/DATA_COMPRESS.C */

boolean data_compress(
	void const *source,
	uint32_t source_size,
	void *compressed_data,
	uint32_t *compressed_size,
	uint32_t compressed_capacity);

uint32_t data_decompressed_size(void const *compressed_data, uint32_t compressed_size);

boolean data_decompress(
	void const *compressed_data,
	uint32_t compressed_size,
	void *destination,
	uint32_t *destination_size,
	uint32_t destination_capacity);

#endif // __DATA_COMPRESS_H
