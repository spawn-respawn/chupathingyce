#ifndef CHUPA_HALO_SOUND_DEFINITIONS_ABI_H
#define CHUPA_HALO_SOUND_DEFINITIONS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Pitch-range policy fields from struct sound_pitch_range in
 * games/halo/sound/sound_definitions.h, with the permutation block's count
 * widened to the tag block's int32 count. */
struct chupa_halo_sound_pitch_range_policy {
    float bend_lower;
    float bend_upper;
    int32_t permutation_count;
    int16_t actual_permutation_count;
    int16_t previous_permutation_index;
    int16_t forced_permutation_index;
    int16_t pad0;
    uint32_t played_permutation_mask;
};

/* Per-permutation fields read from struct sound_permutation. */
struct chupa_halo_sound_permutation_policy {
    float skip_fraction;
    int16_t next_permutation_index;
    int16_t pad0;
};

/* sound_definition_next_permutation output: the selected index, corrected
 * range fields, advanced local seed and flags telling the adapter which
 * original-value error messages to report. */
struct chupa_halo_sound_next_permutation_result {
    int16_t permutation_index;
    int16_t actual_permutation_count;
    int16_t forced_permutation_index;
    int16_t previous_permutation_index;
    uint32_t played_permutation_mask;
    uint32_t seed;
    uint8_t error_actual_count;
    uint8_t error_forced_index;
    uint8_t error_linked_next;
    uint8_t pad0;
};

float chupa_blood_halo_sound_definitions_maximum_distance(
    float definition_max, float class_max);

float chupa_blood_halo_sound_definitions_minimum_distance(
    float definition_min, float class_min);

int16_t chupa_blood_halo_sound_definitions_find_pitch_range_by_pitch(
    const struct chupa_halo_sound_pitch_range_policy *ranges,
    size_t ranges_len, float pitch, int16_t old_range_index);

bool chupa_blood_halo_sound_definitions_permutation_mouth_aperture_valid(
    int32_t tick_index, int32_t size);

float chupa_blood_halo_sound_definitions_permutation_real_mouth_aperture(
    const uint8_t *mouth_data, size_t mouth_data_len, int32_t tick_index);

uint32_t chupa_blood_halo_sound_definitions_permutation_resulting_mask(
    int16_t permutation_count, int16_t previous_index, uint32_t mask);

void chupa_blood_halo_sound_definitions_next_permutation(
    uint32_t definition_flags,
    int16_t pitch_range_index, int32_t pitch_range_count,
    const struct chupa_halo_sound_pitch_range_policy *range, size_t range_len,
    const struct chupa_halo_sound_permutation_policy *permutations,
    size_t permutations_len,
    int16_t permutation_index,
    uint32_t seed,
    struct chupa_halo_sound_next_permutation_result *out, size_t out_len);

#endif
