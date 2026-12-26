#include "../../source/audio/ima_adpcm.h"

#include <assert.h>
#include <string.h>

int main(void)
{
	uint8_t stereo[72] = {0x00, 0x80, 0, 255, 0xff, 0x7f, 255, 255};
	int16_t pcm[128], expected[128];
	unsigned frame;
	int predictor = 0, index = 0;

	memset(pcm, 0x5a, sizeof(pcm));
	memcpy(expected, pcm, sizeof(pcm));
	assert(!chupa_xbox_adpcm_decode_block(stereo, sizeof(stereo) - 1, 2, pcm, 128));
	assert(!chupa_xbox_adpcm_decode_block(stereo, sizeof(stereo), 2, pcm, 127));
	assert(!chupa_xbox_adpcm_decode_block(stereo, sizeof(stereo), 0, pcm, 128));
	assert(memcmp(pcm, expected, sizeof(pcm)) == 0);

	/* First left nibble adds one; the right channel begins saturated.
	 * Deliberately set both padding nibbles to nonzero values. */
	stereo[8] = 1;
	stereo[67] = 0x70;
	stereo[71] = 0xf0;
	assert(chupa_xbox_adpcm_decode_block(stereo, sizeof(stereo), 2, pcm, 128));
	assert(pcm[0] == INT16_MIN && pcm[1] == INT16_MAX);
	for (frame = 1; frame < 64; frame++)
	{
		assert(pcm[frame * 2] == INT16_MIN + 1);
		assert(pcm[frame * 2 + 1] == INT16_MAX);
	}

	assert(chupa_ima_quantize(8, &predictor, &index) == 5);
	assert(predictor == 8 && index == 4);
	assert(chupa_ima_expand(8, &predictor, &index) == 7 && index == 3);
	return 0;
}
