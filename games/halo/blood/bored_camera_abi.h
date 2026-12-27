#ifndef CHUPA_HALO_BORED_CAMERA_ABI_H
#define CHUPA_HALO_BORED_CAMERA_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

/* Result is the shared struct camera_command layout
 * (struct chupa_halo_camera_command); random state is
 * struct chupa_halo_camera_random. */

struct chupa_halo_bored_camera {
    uint32_t last_update_milliseconds;
    int32_t timer_milliseconds;
    int32_t boredom_count;
};

struct chupa_halo_bored_camera_action {
    int16_t local_player_index;
};

struct chupa_halo_bored_camera_input {
    uint32_t now_milliseconds;
    int32_t aiming_unit_index;
    struct chupa_halo_camera_point3 camera_info_position;
    struct chupa_halo_camera_euler2 facing_angles;
};

void chupa_blood_halo_bored_camera_new(struct chupa_halo_bored_camera *camera,
                                       size_t camera_len, uint32_t now_milliseconds);

void chupa_blood_halo_bored_camera_update(
    struct chupa_halo_bored_camera *camera, size_t camera_len,
    const struct chupa_halo_bored_camera_action *action, size_t action_len,
    const struct chupa_halo_bored_camera_input *input, size_t input_len,
    struct chupa_halo_camera_random *rng, size_t rng_len,
    struct chupa_halo_camera_command *result, size_t result_len);

bool chupa_blood_halo_bored_camera_update_checked(
    struct chupa_halo_bored_camera *camera, size_t camera_len,
    const struct chupa_halo_bored_camera_action *action, size_t action_len,
    const struct chupa_halo_bored_camera_input *input, size_t input_len,
    struct chupa_halo_camera_random *rng, size_t rng_len,
    struct chupa_halo_camera_command *result, size_t result_len);

uint8_t chupa_blood_halo_is_bored(void);
uint8_t chupa_blood_halo_is_still_bored(void);

#endif
