#ifdef CHUPA_BLOOD_AUDIO
#include "ima_adpcm.h"
#include <assert.h>

struct chupa_blood_ima_expand_result {
    int32_t predictor, index, value;
};
struct chupa_blood_ima_quantize_result {
    uint32_t code;
    int32_t predictor, index;
};
extern struct chupa_blood_ima_expand_result chupa_blood_audio_ima_expand(
    uint32_t code, int32_t predictor, int32_t index);
extern struct chupa_blood_ima_quantize_result chupa_blood_audio_ima_quantize(
    int16_t sample, int32_t predictor, int32_t index);
extern bool chupa_blood_audio_xbox_adpcm_decode_block(
    const uint8_t *source, size_t source_bytes, uint32_t channels,
    int16_t *pcm, size_t pcm_samples);

int chupa_ima_expand(unsigned code, int *predictor, int *index)
{
    struct chupa_blood_ima_expand_result result =
        chupa_blood_audio_ima_expand(code, *predictor, *index);
    *predictor = result.predictor;
    *index = result.index;
    return result.value;
}

unsigned chupa_ima_quantize(int16_t sample, int *predictor, int *index)
{
    struct chupa_blood_ima_quantize_result result =
        chupa_blood_audio_ima_quantize(sample, *predictor, *index);
    *predictor = result.predictor;
    *index = result.index;
    return result.code;
}

bool chupa_xbox_adpcm_decode_block(const uint8_t *source, size_t source_bytes,
    unsigned channels, int16_t *pcm, size_t pcm_samples)
{
    if (!source || !pcm) return false;
    return chupa_blood_audio_xbox_adpcm_decode_block(source, source_bytes,
        channels, pcm, pcm_samples);
}

#else
#include "ima_adpcm.h"

#include <assert.h>

static const int ima_steps[CHUPA_IMA_STEP_MAX + 1] =
{
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
	50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
	253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
	1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
	3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
	11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
	32767,
};

static const int ima_changes[16] =
{
	-1, -1, -1, -1, 2, 4, 6, 8,
	-1, -1, -1, -1, 2, 4, 6, 8,
};

int chupa_ima_expand(unsigned code, int *predictor, int *index)
{
	int step, difference;

	assert(*index >= 0 && *index <= CHUPA_IMA_STEP_MAX);
	assert(*predictor >= INT16_MIN && *predictor <= INT16_MAX);
	step = ima_steps[*index];
	difference = step >> 3;
	code &= 15;
	if (code & 1) difference += step >> 2;
	if (code & 2) difference += step >> 1;
	if (code & 4) difference += step;
	if (code & 8) difference = -difference;
	*predictor += difference;
	if (*predictor > INT16_MAX) *predictor = INT16_MAX;
	if (*predictor < INT16_MIN) *predictor = INT16_MIN;
	*index += ima_changes[code];
	if (*index < 0) *index = 0;
	if (*index > CHUPA_IMA_STEP_MAX) *index = CHUPA_IMA_STEP_MAX;
	return *predictor;
}

unsigned chupa_ima_quantize(int16_t sample, int *predictor, int *index)
{
	int error, divisor;
	unsigned code, bit;

	assert(*index >= 0 && *index <= CHUPA_IMA_STEP_MAX);
	assert(*predictor >= INT16_MIN && *predictor <= INT16_MAX);
	error = sample - *predictor;
	divisor = ima_steps[*index];
	code = error < 0 ? 8 : 0;
	if (error < 0) error = -error;
	for (bit = 4; bit; bit >>= 1, divisor >>= 1)
	{
		if (error >= divisor)
		{
			code |= bit;
			error -= divisor;
		}
	}
	chupa_ima_expand(code, predictor, index);
	return code;
}

bool chupa_xbox_adpcm_decode_block(const uint8_t *source, size_t source_bytes,
	unsigned channels, int16_t *pcm, size_t pcm_samples)
{
	unsigned channel;
	if (!source || !pcm || channels < 1 || channels > 2)
		return false;
	if (source_bytes < channels * CHUPA_XBOX_ADPCM_BYTES_PER_CHANNEL ||
		pcm_samples < channels * CHUPA_XBOX_ADPCM_FRAMES_PER_BLOCK)
		return false;

	for (channel = 0; channel < channels; channel++)
	{
		const uint8_t *header = source + channel * 4;
		int predictor = header[0] | (header[1] << 8);
		int index = header[2];
		unsigned nibble;

		if (predictor > INT16_MAX)
			predictor -= 65536;
		if (index > CHUPA_IMA_STEP_MAX)
			index = CHUPA_IMA_STEP_MAX;
		pcm[channel] = (int16_t)predictor;
		for (nibble = 0; nibble < CHUPA_XBOX_ADPCM_FRAMES_PER_BLOCK - 1; nibble++)
		{
			unsigned offset = 4 * channels + (nibble / 8 * channels + channel) * 4 + nibble % 8 / 2;
			unsigned code = (unsigned)source[offset] >> (nibble % 2 * 4);

			pcm[(nibble + 1) * channels + channel] = (int16_t)chupa_ima_expand(code, &predictor, &index);
		}
	}
	return true;
}
#endif
