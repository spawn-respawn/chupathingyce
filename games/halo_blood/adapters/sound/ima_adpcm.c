/* Blood adapter for sound/ima_adpcm.c. The Bungie IMA ADPCM compress,
 * decompress and header byte-swap policy lives in
 * games/halo_blood/sound/ima_adpcm.blood; this file keeps only pointer/length
 * marshalling and the original C fallback remains in #else. */
#include "cseries.h"
#include "ima_adpcm.h"
#include "../../sound/ima_adpcm_abi.h"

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

