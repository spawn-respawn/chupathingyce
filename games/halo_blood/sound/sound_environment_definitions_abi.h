#ifndef CHUPA_HALO_SOUND_ENVIRONMENT_DEFINITIONS_ABI_H
#define CHUPA_HALO_SOUND_ENVIRONMENT_DEFINITIONS_ABI_H

#include <stddef.h>
#include <stdint.h>

enum {
    CHUPA_HALO_SOUND_ENVIRONMENT_DEFINITIONS_SIZE = 0x48,
};

/* Matches struct sound_environment_definition in
 * games/halo/sound/sound_environment_definitions.h. */
struct chupa_halo_sound_environment_definition {
    int32_t unknown;
    int16_t priority;
    int16_t unused0;
    float room_intensity;
    float room_intensity_hf;
    float room_rolloff;
    float decay_time;
    float decay_hf_ratio;
    float reflections_intensity;
    float reflections_delay;
    float reverb_intensity;
    float reverb_delay;
    float diffusion;
    float density;
    float hf_reference;
    uint8_t unused1[16];
};

/* ABI-defined default for default_sound_environment in
 * games/halo/sound/sound_environment_definitions.c. */
#define CHUPA_HALO_SOUND_ENVIRONMENT_DEFINITIONS_DEFAULT_INITIALIZER \
    { \
        0, 0, 0, \
        0.0f, 0.0f, 0.0f, \
        1.0f, 0.5f, 0.0f, 0.02f, 0.0f, 0.04f, \
        1.0f, 1.0f, 5000.0f, \
        { 0 }, \
    }

void chupa_blood_halo_sound_environment_definitions_default(
    struct chupa_halo_sound_environment_definition *out, size_t out_len);

#endif
