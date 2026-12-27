#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif
#include "cseries.h"
#include "sound/sound_environment_definitions.h"
#include "../../../games/halo_blood/sound/sound_environment_definitions_abi.h"

#undef memset
#undef memcpy
#undef memcmp

/* Untouched reference C implementation compiled with renamed globals. */
extern struct sound_environment_definition const ref_default_sound_environment;
extern struct sound_environment_definition const default_sound_environment;

typedef char chupa_sound_environment_size_check[
    sizeof(struct chupa_halo_sound_environment_definition) ==
    sizeof(struct sound_environment_definition) ? 1 : -1];
typedef char chupa_sound_environment_align_check[
    _Alignof(struct chupa_halo_sound_environment_definition) ==
    _Alignof(struct sound_environment_definition) ? 1 : -1];
typedef char chupa_sound_environment_abi_size_check[
    CHUPA_HALO_SOUND_ENVIRONMENT_DEFINITIONS_SIZE ==
    sizeof(struct sound_environment_definition) ? 1 : -1];
typedef char chupa_sound_environment_unknown_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, unknown) ==
    offsetof(struct sound_environment_definition, unknown) ? 1 : -1];
typedef char chupa_sound_environment_priority_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, priority) ==
    offsetof(struct sound_environment_definition, priority) ? 1 : -1];
typedef char chupa_sound_environment_unused0_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, unused0) ==
    offsetof(struct sound_environment_definition, unused0) ? 1 : -1];
typedef char chupa_sound_environment_room_intensity_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, room_intensity) ==
    offsetof(struct sound_environment_definition, room_intensity) ? 1 : -1];
typedef char chupa_sound_environment_decay_time_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, decay_time) ==
    offsetof(struct sound_environment_definition, decay_time) ? 1 : -1];
typedef char chupa_sound_environment_decay_hf_ratio_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, decay_hf_ratio) ==
    offsetof(struct sound_environment_definition, decay_hf_ratio) ? 1 : -1];
typedef char chupa_sound_environment_reflections_delay_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, reflections_delay) ==
    offsetof(struct sound_environment_definition, reflections_delay) ? 1 : -1];
typedef char chupa_sound_environment_reverb_delay_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, reverb_delay) ==
    offsetof(struct sound_environment_definition, reverb_delay) ? 1 : -1];
typedef char chupa_sound_environment_diffusion_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, diffusion) ==
    offsetof(struct sound_environment_definition, diffusion) ? 1 : -1];
typedef char chupa_sound_environment_density_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, density) ==
    offsetof(struct sound_environment_definition, density) ? 1 : -1];
typedef char chupa_sound_environment_hf_reference_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, hf_reference) ==
    offsetof(struct sound_environment_definition, hf_reference) ? 1 : -1];
typedef char chupa_sound_environment_unused1_offset_check[
    offsetof(struct chupa_halo_sound_environment_definition, unused1) ==
    offsetof(struct sound_environment_definition, unused1) ? 1 : -1];

static void test_global_matches_reference(void)
{
    assert(memcmp(&default_sound_environment,
                  &ref_default_sound_environment,
                  sizeof default_sound_environment) == 0);
    assert(default_sound_environment.unknown ==
           ref_default_sound_environment.unknown);
    assert(default_sound_environment.priority ==
           ref_default_sound_environment.priority);
    assert(default_sound_environment.unused0 ==
           ref_default_sound_environment.unused0);
    assert(default_sound_environment.decay_time ==
           ref_default_sound_environment.decay_time);
    assert(default_sound_environment.hf_reference ==
           ref_default_sound_environment.hf_reference);
    assert(memcmp(default_sound_environment.unused1,
                  ref_default_sound_environment.unused1,
                  sizeof default_sound_environment.unused1) == 0);
}

static void test_blood_default_matches_reference(void)
{
    struct chupa_halo_sound_environment_definition blood;
    struct chupa_halo_sound_environment_definition untouched;
    struct chupa_halo_sound_environment_definition expected;
    int index;

    memset(&blood, 0xa5, sizeof blood);
    chupa_blood_halo_sound_environment_definitions_default(&blood, 1);
    memcpy(&expected, &ref_default_sound_environment, sizeof expected);
    assert(memcmp(&blood, &expected, sizeof blood) == 0);
    assert(blood.unknown == ref_default_sound_environment.unknown);
    assert(blood.priority == ref_default_sound_environment.priority);
    assert(blood.unused0 == ref_default_sound_environment.unused0);
    assert(blood.room_intensity == ref_default_sound_environment.room_intensity);
    assert(blood.room_intensity_hf ==
           ref_default_sound_environment.room_intensity_hf);
    assert(blood.room_rolloff == ref_default_sound_environment.room_rolloff);
    assert(blood.decay_time == ref_default_sound_environment.decay_time);
    assert(blood.decay_hf_ratio ==
           ref_default_sound_environment.decay_hf_ratio);
    assert(blood.reflections_intensity ==
           ref_default_sound_environment.reflections_intensity);
    assert(blood.reflections_delay ==
           ref_default_sound_environment.reflections_delay);
    assert(blood.reverb_intensity ==
           ref_default_sound_environment.reverb_intensity);
    assert(blood.reverb_delay == ref_default_sound_environment.reverb_delay);
    assert(blood.diffusion == ref_default_sound_environment.diffusion);
    assert(blood.density == ref_default_sound_environment.density);
    assert(blood.hf_reference == ref_default_sound_environment.hf_reference);
    for (index = 0; index < 16; index++)
    {
        assert(blood.unused1[index] ==
               ref_default_sound_environment.unused1[index]);
        assert(blood.unused1[index] == 0);
    }
    assert(blood.unknown == 0 && blood.priority == 0 && blood.unused0 == 0);
    assert(blood.room_intensity == 0.0f && blood.room_intensity_hf == 0.0f &&
           blood.room_rolloff == 0.0f);
    assert(blood.decay_time == 1.0f && blood.decay_hf_ratio == 0.5f);
    assert(blood.reflections_intensity == 0.0f &&
           blood.reflections_delay == 0.02f);
    assert(blood.reverb_intensity == 0.0f && blood.reverb_delay == 0.04f);
    assert(blood.diffusion == 1.0f && blood.density == 1.0f);
    assert(blood.hf_reference == 5000.0f);

    memset(&untouched, 0x5a, sizeof untouched);
    memcpy(&expected, &untouched, sizeof expected);
    chupa_blood_halo_sound_environment_definitions_default(&untouched, 0);
    assert(memcmp(&untouched, &expected, sizeof untouched) == 0);
    chupa_blood_halo_sound_environment_definitions_default(NULL, 0);
}

int main(void)
{
    test_global_matches_reference();
    test_blood_default_matches_reference();
    puts("sound_environment_definitions differential ok");
    return 0;
}
