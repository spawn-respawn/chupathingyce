#ifdef CHUPA_BLOOD_HALO_SOUND_IMA_ADPCM
/* Blood adapter for sound/ima_adpcm.c. The Bungie IMA ADPCM compress,
 * decompress and header byte-swap policy lives in
 * games/halo/blood/ima_adpcm.blood; this file keeps only pointer/length
 * marshalling and the original C fallback remains in #else. */
#include "cseries.h"
#include "ima_adpcm.h"
#include "blood/ima_adpcm_abi.h"

int32_t compress_ima_adpcm_audio_data(
	short *input_samples,
	int32_t input_sample_count,
	byte *output_data,
	int32_t output_data_size)
{
	size_t input_length_value = 0;
	size_t output_length_value = 0;

	if (input_samples != NULL && input_sample_count > 0)
		input_length_value = (size_t)input_sample_count;
	if (output_data != NULL && output_data_size > 0)
		output_length_value = (size_t)output_data_size;
	return chupa_blood_halo_ima_adpcm_compress(
		(const int16_t *)input_samples, input_length_value,
		input_sample_count,
		output_data != NULL,
		(uint8_t *)output_data, output_length_value);
}

int32_t decompress_ima_adpcm_audio_data(
	struct bungie_ima_adpcm_header const *input_header,
	int32_t input_data_size,
	short *output_samples,
	int32_t output_sample_count,
	struct bungie_ima_adpcm_state *state)
{
	size_t input_length_value = 0;
	size_t output_length_value = 0;
	size_t state_length_value = 0;

	if (input_header != NULL && input_data_size > 0)
		input_length_value = (size_t)input_data_size;
	if (output_samples != NULL && output_sample_count > 0)
		output_length_value = (size_t)output_sample_count;
	if (state != NULL)
		state_length_value = 1;
	return chupa_blood_halo_ima_adpcm_decompress(
		(const uint8_t *)input_header, input_length_value,
		output_samples != NULL,
		(int16_t *)output_samples, output_length_value,
		(struct chupa_halo_ima_adpcm_state *)state, state_length_value);
}

void byte_swap_bungie_ima_adpcm_header(
	struct bungie_ima_adpcm_header *header)
{
	chupa_blood_halo_ima_adpcm_byte_swap_header(
		(struct chupa_halo_ima_adpcm_header *)header,
		header != NULL ? (size_t)1 : (size_t)0);
}

#else
/*
IMA_ADPCM.C

symbols in this file:
001B8090 0160:
	_compress_ima_adpcm_audio_data (0000)
001B81F0 01a0:
	_decompress_ima_adpcm_audio_data (0000)
001B8390 0020:
	_byte_swap_bungie_ima_adpcm_header (0000)
002AAC6C 0018:
	??_C@_0BI@EDCLEDDM@bungie?5ima?5adpcm?5header?$AA@ (0000)
002AAC88 01a4:
	_step_size_adjustment_table (0000)
	_step_size_table (0040)
00316A7C 002c:
	_data_00316a7c (0000)
*/

/* ---------- headers */

#include "cseries.h"

#include "memory/byte_swapping.h"
#include "audio/ima_adpcm.h"
#include "ima_adpcm.h"


/* ---------- structures */

struct bungie_ima_adpcm_header_byte_swap_data
{
	byte_swap_code codes[6];
	struct byte_swap_definition definition;
};
#ifndef HALO_64BIT

typedef char verify_bungie_ima_adpcm_header_byte_swap_data_size[
	sizeof(struct bungie_ima_adpcm_header_byte_swap_data) == 0x2C ? 1 : -1];
#endif

/* ---------- prototypes */

/* ---------- globals */


static struct bungie_ima_adpcm_header_byte_swap_data bungie_ima_adpcm_header_bs =
{
	{
		_begin_bs_array, 1,
		_4byte, _2byte, _2byte,
		_end_bs_array,
	},
	{
		"bungie ima adpcm header",
		sizeof(struct bungie_ima_adpcm_header),
		bungie_ima_adpcm_header_bs.codes,
		BYTE_SWAP_DEFINITION_SIGNATURE,
		FALSE,
	},
};

/* ---------- public code */

int32_t compress_ima_adpcm_audio_data(
	short *input_samples,
	int32_t input_sample_count,
	byte *output_data,
	int32_t output_data_size)
{
	int32_t header_size = sizeof(struct bungie_ima_adpcm_header);
	struct bungie_ima_adpcm_header *header;
	int sample;
	int step_size_index = 0;
	int32_t written = 0;

	if (input_sample_count < 0)
		return 0;
	if (!output_data)
		return (input_sample_count >> 1) + (input_sample_count & 1) + header_size;
	if (output_data_size < header_size || (input_sample_count && !input_samples))
		return input_sample_count;

	header = (struct bungie_ima_adpcm_header *)output_data;
	sample = input_sample_count ? input_samples[0] : 0;
	header->initial_sample = (short)sample;
	output_data += header_size;
	output_data_size -= header_size;

	/* Bungie's format stores the high nibble first, including a code for
	   the initial sample; Xbox ADPCM blocks use a different layout. */
	while (written < input_sample_count && (written >> 1) < output_data_size)
	{
		unsigned code = chupa_ima_quantize(input_samples[written], &sample, &step_size_index);
		if (written & 1)
			output_data[written >> 1] |= (byte)code;
		else
			output_data[written >> 1] = (byte)(code << 4);
		written++;
	}
	header->sample_count = written;
	return input_sample_count - written;
}


int32_t decompress_ima_adpcm_audio_data(
	struct bungie_ima_adpcm_header const *input_header,
	int32_t input_data_size,
	short *output_samples,
	int32_t output_sample_count,
	struct bungie_ima_adpcm_state *state)
{
	const int32_t header_size = sizeof(*input_header);
	const byte *input;
	int32_t sample_count;
	int32_t sample_index = 0;
	int sample;
	int step_size_index = 0;

	if (!input_header || input_data_size < header_size)
		return 0;
	sample_count = input_header->sample_count;
	if (sample_count < 0)
		return 0;
	if (!output_samples)
		return sample_count <= LONG_MAX / (int32_t)sizeof(short) ? sample_count * (int32_t)sizeof(short) : 0;

	sample = input_header->initial_sample;
	if (state && state->sample_count)
	{
		sample_count = state->sample_count;
		sample_index = state->sample_index;
		sample = state->sample;
		step_size_index = state->step_size_index;
		if (sample_count != input_header->sample_count || sample_index < 0 || sample_index > sample_count ||
			step_size_index < 0 || step_size_index > CHUPA_IMA_STEP_MAX)
			return input_header->sample_count;
	}

	input = (const byte *)(input_header + 1);
	input_data_size -= header_size;
	while (sample_index < sample_count && output_sample_count > 0 && (sample_index >> 1) < input_data_size)
	{
		unsigned code = input[sample_index >> 1];
		if (!(sample_index & 1))
			code >>= 4;
		*output_samples++ = (short)chupa_ima_expand(code, &sample, &step_size_index);
		sample_index++;
		output_sample_count--;
	}

	if (state)
	{
		state->sample_count = sample_count;
		state->sample_index = sample_index;
		state->sample = (short)sample;
		state->step_size_index = (short)step_size_index;
	}
	return sample_count - sample_index;
}


void byte_swap_bungie_ima_adpcm_header(
	struct bungie_ima_adpcm_header *header)
{
	byte_swap_data(&bungie_ima_adpcm_header_bs.definition, header, 1);

	return;
}

/* ---------- private code */
#endif /* CHUPA_BLOOD_HALO_SOUND_IMA_ADPCM */
