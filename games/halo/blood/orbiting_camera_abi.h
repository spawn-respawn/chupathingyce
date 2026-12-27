#ifndef CHUPA_HALO_ORBITING_CAMERA_ABI_H
#define CHUPA_HALO_ORBITING_CAMERA_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

struct chupa_halo_orbiting_camera {
    struct chupa_halo_camera_euler2 facing;
    float distance;
};

struct chupa_halo_orbiting_camera_action {
    int16_t local_player_index;
    uint8_t inhibit_input;
    uint8_t pad3[5];
    float yaw_delta;
    float pitch_delta;
    uint8_t pad10[16];
    float zoom_delta;
};

struct chupa_halo_orbiting_camera_unit_camera_info {
    int32_t unit_index;
    uint8_t pad4[8];
    struct chupa_halo_camera_point3 position;
};

void chupa_blood_halo_orbiting_camera_new(
    struct chupa_halo_orbiting_camera *camera, size_t camera_len,
    float distance,
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len);

bool chupa_blood_halo_orbiting_camera_update(
    struct chupa_halo_orbiting_camera *camera, size_t camera_len,
    const struct chupa_halo_orbiting_camera_action *action, size_t action_len,
    const struct chupa_halo_orbiting_camera_unit_camera_info *unit_camera_info,
    size_t unit_camera_info_len,
    const struct chupa_halo_camera_vector3 *velocity, size_t velocity_len,
    struct chupa_halo_camera_command *result, size_t result_len);

#endif
