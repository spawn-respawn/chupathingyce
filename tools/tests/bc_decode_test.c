#include "../../source/render/bc_decode.h"

#include <assert.h>
#include <string.h>

static void test_bc1_slices_and_edges(void)
{
	/* 5 x 3 x 2: two blocks per slice, with a one-column right edge. */
	const uint8_t input[32] = {
		0x00, 0xf8, 0, 0, 0, 0, 0, 0,             /* red */
		0, 0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,  /* transparent */
		0xe0, 0x07, 0, 0, 0, 0, 0, 0,             /* green */
		0x1f, 0, 0, 0, 0, 0, 0, 0,                /* blue */
	};
	uint8_t output[122];
	size_t slice, row, column;
	memset(output, 0x5a, sizeof(output));
	assert(!chupa_bc_decode(CHUPA_BC1, 5, 3, 2, input, 31, output + 1, 120));
	assert(!chupa_bc_decode(CHUPA_BC1, 5, 3, 2, input, 32, output + 1, 119));
	assert(!chupa_bc_decode(CHUPA_BC1, UINT32_MAX, UINT32_MAX, 2, input, 32, output + 1, 120));
	assert(!chupa_bc_decode(CHUPA_BC1, 0, 3, 2, input, 32, output + 1, 120));
	assert(!chupa_bc_decode((enum chupa_bc_format)0, 5, 3, 2, input, 32, output + 1, 120));
	for (column = 0; column < sizeof(output); column++)
		assert(output[column] == 0x5a);

	assert(chupa_bc_decode(CHUPA_BC1, 5, 3, 2, input, 32, output + 1, 120));
	for (slice = 0; slice < 2; slice++)
		for (row = 0; row < 3; row++)
			for (column = 0; column < 5; column++)
			{
				uint32_t texel;
				memcpy(&texel, output + 1 + 4 * ((slice * 3 + row) * 5 + column), sizeof(texel));
				assert(texel == (slice == 0 ? (column == 4 ? 0 : 0xffff0000u) :
					(column == 4 ? 0xff0000ffu : 0xff00ff00u)));
			}
	assert(output[0] == 0x5a && output[121] == 0x5a);
}

static void test_alpha_formats(void)
{
	/* BC2: explicit 4-bit alpha, alternating 1 and 10, with red endpoints. */
	const uint8_t bc2[16] = {0xa1, 0xa1, 0xa1, 0xa1, 0xa1, 0xa1, 0xa1, 0xa1, 0, 0xf8};
	/* BC3: a0 <= a1; indices 6 and 7 select alpha 0 and 255. */
	const uint8_t bc3[16] = {32, 64, 0x3e, 0, 0, 0, 0, 0, 0xe0, 0x07};
	const uint8_t bc7_mode5_black[16] = {0x20};
	const uint8_t bc7_reserved[16] = {0};
	uint32_t output[16];
	assert(chupa_bc_decode(CHUPA_BC2, 4, 4, 1, bc2, sizeof(bc2), output, sizeof(output)));
	assert(output[0] == 0x11ff0000u && output[15] == 0xaaff0000u);
	assert(chupa_bc_decode(CHUPA_BC3, 4, 4, 1, bc3, sizeof(bc3), output, sizeof(output)));
	assert(output[0] == 0x0000ff00u && output[1] == 0xff00ff00u);
	assert(chupa_bc_decode(CHUPA_BC7, 4, 4, 1, bc7_mode5_black, sizeof(bc7_mode5_black), output, sizeof(output)));
	assert(output[15] == 0);
	memset(output, 0xff, sizeof(output));
	assert(chupa_bc_decode(CHUPA_BC7, 4, 4, 1, bc7_reserved, sizeof(bc7_reserved), output, sizeof(output)));
	assert(output[0] == 0 && output[15] == 0);
}

int main(void)
{
	test_bc1_slices_and_edges();
	test_alpha_formats();
	return 0;
}
