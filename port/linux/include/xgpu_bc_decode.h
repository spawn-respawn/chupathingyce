#ifndef XGPU_BC_DECODE_H
#define XGPU_BC_DECODE_H

#include "../../../engine/render/bc_decode.h"
#include <assert.h>

/* The renderer has already checked the texture dimensions and mapped the
 * level's storage. Its ABI uses 32-bit texel words even on LP64 hosts. */
static inline void xgpu_bc_decode_level(enum chupa_bc_format format, const unsigned char *source,
	uint32_t width, uint32_t height, uint32_t depth, void *destination)
{
	size_t block_bytes = format == CHUPA_BC1 ? 8 : 16;
	size_t source_bytes = ((width + 3) / 4) * (size_t)((height + 3) / 4) * depth * block_bytes;
	size_t destination_bytes = (size_t)width * height * depth * sizeof(uint32_t);
	bool decoded = chupa_bc_decode(format, width, height, depth, source, source_bytes,
		destination, destination_bytes);

	assert(decoded);
	(void)decoded;
}

#endif
