#ifndef CHUPA_HALO_SOUND_IMPORT_ABI_H
#define CHUPA_HALO_SOUND_IMPORT_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct chupa_halo_sound_file_info {
    int32_t samples_per_second;
    int16_t channel_count;
    int16_t block_alignment;
    int16_t significant_bits_per_sample;
};

bool chupa_blood_halo_sound_file_is_wave(
    const uint8_t *data, size_t data_len);
bool chupa_blood_halo_sound_file_wave_info_get(
    const uint8_t *data, size_t data_len,
    struct chupa_halo_sound_file_info *info, size_t info_len);
bool chupa_blood_halo_sound_file_wave_raw_data_get(
    const uint8_t *data, size_t data_len,
    int32_t *size, size_t size_len,
    uint8_t *out, size_t out_len);
void chupa_blood_halo_sound_file_wave_format(
    const struct chupa_halo_sound_file_info *info, size_t info_len,
    int32_t *size, size_t size_len, uint8_t *data, size_t data_len);

bool chupa_blood_halo_sound_file_is_aiff(
    const uint8_t *data, size_t data_len);
bool chupa_blood_halo_sound_file_aiff_info_get(
    const uint8_t *data, size_t data_len,
    struct chupa_halo_sound_file_info *info, size_t info_len);
bool chupa_blood_halo_sound_file_aiff_raw_data_get(
    const uint8_t *data, size_t data_len,
    int32_t *size, size_t size_len,
    uint8_t *out, size_t out_len);
void chupa_blood_halo_sound_file_aiff_format(
    const struct chupa_halo_sound_file_info *info, size_t info_len,
    int32_t *size, size_t size_len, uint8_t *data, size_t data_len);

bool chupa_blood_halo_sound_file_info_get(
    const uint8_t *data, size_t data_len,
    struct chupa_halo_sound_file_info *info, size_t info_len);

bool chupa_blood_halo_sound_raw_sample_data_get(
    const uint8_t *data, size_t data_len,
    const struct chupa_halo_sound_file_info *info, size_t info_len,
    int32_t *size, size_t size_len,
    uint8_t *out, size_t out_len);

#endif
