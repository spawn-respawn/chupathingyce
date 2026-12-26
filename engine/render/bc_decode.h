#ifndef CHUPA_RENDER_BC_DECODE_H
#define CHUPA_RENDER_BC_DECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum chupa_bc_format
{
	CHUPA_BC1 = 1,
	CHUPA_BC2 = 2,
	CHUPA_BC3 = 3,
	CHUPA_BC7 = 7,
};

/* Decode one tightly packed mip level, in slice/row order, to native-endian
 * 0xAARRGGBB words. Width/height need not be multiples of four. The buffers
 * must not overlap; destination need not be aligned. Extra bytes are ignored.
 * Invalid formats, dimensions or buffer lengths return false without writing.
 * Reserved BC7 blocks decode to transparent black. */
bool chupa_bc_decode(enum chupa_bc_format format, uint32_t width, uint32_t height, uint32_t depth,
	const void *source, size_t source_bytes, void *destination, size_t destination_bytes);

#endif
