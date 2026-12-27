#ifndef CHUPA_HALO_OBSERVER_ABI_H
#define CHUPA_HALO_OBSERVER_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

struct chupa_halo_observer_derivative {
    float n[11];
    struct chupa_halo_camera_vector3 rotation_offset;
};

struct chupa_halo_observer_tick_velocity {
    uint8_t valid;
    uint8_t pad[3];
    int32_t tick;
    struct chupa_halo_camera_vector3 moved;
    struct chupa_halo_camera_vector3 velocity;
};

void chupa_blood_halo_observer_up_from_forward(
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len,
    struct chupa_halo_camera_vector3 *up, size_t up_len);
void chupa_blood_halo_observer_update_command(
    struct chupa_halo_camera_extended_command *pending, size_t pending_len,
    struct chupa_halo_camera_extended_command *last, size_t last_len);
bool chupa_blood_halo_observer_command_has_finished(
    const struct chupa_halo_camera_extended_command *command, size_t command_len);
void chupa_blood_halo_observer_apply_rotational_displacement(
    const struct chupa_halo_camera_vector3 *rotational, size_t rotational_len,
    struct chupa_halo_camera_vector3 *forward, size_t forward_len,
    struct chupa_halo_camera_vector3 *up, size_t up_len,
    uint8_t frame_within_tick);
void chupa_blood_halo_observer_rotational_displacement(
    const struct chupa_halo_camera_vector3 *forward0, size_t forward0_len,
    const struct chupa_halo_camera_vector3 *up0, size_t up0_len,
    const struct chupa_halo_camera_vector3 *forward1, size_t forward1_len,
    const struct chupa_halo_camera_vector3 *up1, size_t up1_len,
    uint8_t frame_within_tick,
    struct chupa_halo_camera_vector3 *rotation, size_t rotation_len);
void chupa_blood_halo_observer_find_displacement(
    const float *position0, size_t position0_len,
    const float *position1, size_t position1_len,
    uint8_t frame_within_tick,
    struct chupa_halo_observer_derivative *displacement, size_t displacement_len);
void chupa_blood_halo_observer_tick_velocity_add(
    struct chupa_halo_observer_tick_velocity *average, size_t average_len,
    int32_t tick, float dtime, uint8_t gliding,
    const struct chupa_halo_camera_vector3 *velocity, size_t velocity_len);

struct chupa_halo_observer_kinematics {
    float parameters[14];
    float velocities[11];
    float accelerations[11];
    float displacements[11];
    float a[11];
    float b[11];
    float c[11];
    float d[11];
    float e[11];
    float f[11];
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    float dtime;
};

void chupa_blood_halo_observer_kinematics_pass(
    struct chupa_halo_observer_kinematics *kinematics, size_t kinematics_len,
    struct chupa_halo_camera_extended_command *last, size_t last_len,
    uint8_t pending_freeze);

struct chupa_halo_observer_location {
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
};

struct chupa_halo_observer_result {
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_observer_location location;
    struct chupa_halo_camera_vector3 velocity;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    float field_of_view;
};

struct chupa_halo_observer_postcheck_input {
    struct chupa_halo_camera_point3 focus_position;
    struct chupa_halo_camera_vector3 focus_offset;
    float focus_distance;
    float field_of_view;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    struct chupa_halo_camera_vector3 velocities;
    uint8_t ignore_obstructions;
    uint8_t pad[3];
    float distance_after_penetration;
    struct chupa_halo_observer_location location;
    float water_depth;
};

uint8_t chupa_blood_halo_observer_prepare_command(
    struct chupa_halo_camera_extended_command *pending, size_t pending_len,
    uint8_t first_command);
void chupa_blood_halo_observer_postcheck_core(
    const struct chupa_halo_observer_postcheck_input *input, size_t input_len,
    struct chupa_halo_observer_result *result, size_t result_len);

#endif
