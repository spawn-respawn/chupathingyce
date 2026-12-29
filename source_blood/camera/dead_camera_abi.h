#ifndef CHUPA_HALO_DEAD_CAMERA_ABI_H
#define CHUPA_HALO_DEAD_CAMERA_ABI_H

#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

struct chupa_halo_dead_camera {
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_euler2 facing;
    float distance;
    float field_of_view;
    float timer;
    int32_t player_index;
    int32_t current_player_index;
    int32_t unit_index;
    float switch_timer;
};

struct chupa_halo_dead_camera_control {
    int32_t unknown0;
    float seconds_elapsed;
};

struct chupa_halo_dead_camera_player {
    int32_t index;
    int32_t team_index;
    int32_t unit_index;
    int32_t dead_unit_index;
};

struct chupa_halo_dead_camera_new_input {
    struct chupa_halo_camera_point3 observer_position;
    int32_t player_index;
    int32_t dead_unit_index;
    uint8_t game_engine_running;
    uint8_t pad1[3];
    float multiplayer_switch_timer;
};

struct chupa_halo_dead_camera_update_input {
    uint8_t unit_found;
    uint8_t spv3_mode_active;
    uint8_t game_time_paused;
    uint8_t game_engine_running;
    uint8_t pad4[4];
    struct chupa_halo_camera_point3 unit_bounding_sphere_center;
    float multiplayer_switch_timer;
};

void chupa_blood_halo_dead_camera_new(
    struct chupa_halo_dead_camera *camera, size_t camera_len,
    int16_t local_player_index, int32_t unit_index,
    const struct chupa_halo_dead_camera_new_input *input, size_t input_len,
    struct chupa_halo_camera_random *rng, size_t rng_len);

void chupa_blood_halo_dead_camera_update(
    struct chupa_halo_dead_camera *camera, size_t camera_len,
    const struct chupa_halo_dead_camera_control *controls, size_t controls_len,
    const struct chupa_halo_dead_camera_update_input *input, size_t input_len,
    const struct chupa_halo_dead_camera_player *players, size_t players_len,
    struct chupa_halo_camera_extended_command *result, size_t result_len);

#endif
