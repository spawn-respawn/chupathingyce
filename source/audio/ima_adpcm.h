#ifndef CHUPA_AUDIO_IMA_ADPCM_H
#define CHUPA_AUDIO_IMA_ADPCM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
	CHUPA_IMA_STEP_MAX = 88,
	CHUPA_XBOX_ADPCM_BYTES_PER_CHANNEL = 36,
	CHUPA_XBOX_ADPCM_FRAMES_PER_BLOCK = 64,
};

/* Update caller-owned state (16-bit predictor, step index 0..88). Only
 * the low four bits of code are used. Quantizing also advances the state. */
int chupa_ima_expand(unsigned code, int *predictor, int *index);
unsigned chupa_ima_quantize(int16_t sample, int *predictor, int *index);

/* Decode exactly one mono or stereo Xbox ADPCM block. Output is interleaved
 * native-endian PCM16. The header predictor is frame zero and the last nibble
 * is padding. As in Xbox playback, clamp out-of-range indices and ignore
 * the reserved header byte. Input and output must not overlap. Extra input
 * bytes are ignored. Invalid arguments return false without writing. */
bool chupa_xbox_adpcm_decode_block(const uint8_t *source, size_t source_bytes,
	unsigned channels, int16_t *pcm, size_t pcm_samples);

#endif
