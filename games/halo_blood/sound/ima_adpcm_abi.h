#ifndef CHUPA_HALO_IMA_ADPCM_ABI_H
#define CHUPA_HALO_IMA_ADPCM_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C views of the Bungie IMA ADPCM structures in
 * games/halo/sound/ima_adpcm.h and the Blood layouts in
 * games/halo_blood/sound/ima_adpcm.blood. */
struct chupa_halo_ima_adpcm_header {
    int32_t sample_count;
    int16_t initial_sample;
    int16_t unused;
};

struct chupa_halo_ima_adpcm_state {
    int32_t sample_count;
    int32_t sample_index;
    int16_t sample;
    int16_t step_size_index;
};

/* compress_ima_adpcm_audio_data. output_present false is the NULL-output
 * query; output_data_len is the encoded-byte capacity clamped to zero. */
int32_t chupa_blood_halo_ima_adpcm_compress(
    const int16_t *input_samples, size_t input_samples_len,
    int32_t input_sample_count,
    bool output_present,
    uint8_t *output_data, size_t output_data_len);

/* decompress_ima_adpcm_audio_data. input_data is the header followed by the
 * packed nibbles and input_data_len is the C input_data_size clamped to zero.
 * output_present false is the NULL-output query. output_samples_len is the
 * sample capacity clamped to zero. state_len is 0 for NULL, otherwise 1. */
int32_t chupa_blood_halo_ima_adpcm_decompress(
    const uint8_t *input_data, size_t input_data_len,
    bool output_present,
    int16_t *output_samples, size_t output_samples_len,
    struct chupa_halo_ima_adpcm_state *state, size_t state_len);

/* byte_swap_bungie_ima_adpcm_header. header_len is 0 for NULL, otherwise 1. */
void chupa_blood_halo_ima_adpcm_byte_swap_header(
    struct chupa_halo_ima_adpcm_header *header, size_t header_len);

#endif
