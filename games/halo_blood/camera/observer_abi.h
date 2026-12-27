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

struct chupa_halo_observer_camera_state {
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    float field_of_view;
    struct chupa_halo_observer_result result;
    struct chupa_halo_camera_extended_command last_command;
};

void chupa_blood_halo_observer_initialize(void);
void chupa_blood_halo_observer_dispose_from_old_map(void);
void chupa_blood_halo_observer_initialize_for_new_map(
    struct chupa_halo_observer_camera_state *cameras, size_t cameras_len);
void chupa_blood_halo_observer_obsolete_position(
    struct chupa_halo_observer_camera_state *cameras, size_t cameras_len,
    int16_t local_player_index);
bool chupa_blood_halo_observer_get_camera(
    const struct chupa_halo_observer_camera_state *cameras, size_t cameras_len,
    int16_t local_player_index,
    struct chupa_halo_observer_result *result, size_t result_len);
void chupa_blood_halo_observer_get_tick_velocity(
    const struct chupa_halo_observer_tick_velocity *average, size_t average_len,
    const struct chupa_halo_observer_camera_state *cameras, size_t cameras_len,
    int16_t local_player_index,
    struct chupa_halo_camera_vector3 *velocity, size_t velocity_len);
bool chupa_blood_halo_observer_get_focus(
    const struct chupa_halo_observer_kinematics *kinematics, size_t kinematics_len,
    const struct chupa_halo_camera_extended_command *last, size_t last_len,
    struct chupa_halo_camera_point3 *focus, size_t focus_len);
uint8_t chupa_blood_halo_observer_set_camera(
    struct chupa_halo_camera_extended_command *pending, size_t pending_len,
    uint8_t first_command);
uint8_t chupa_blood_halo_observer_update(
    struct chupa_halo_observer_kinematics *kinematics, size_t kinematics_len,
    struct chupa_halo_camera_extended_command *pending, size_t pending_len,
    struct chupa_halo_camera_extended_command *last, size_t last_len,
    uint8_t updated_for_frame,
    struct chupa_halo_observer_tick_velocity *average, size_t average_len,
    float time_delta_sec, int32_t game_tick,
    const struct chupa_halo_observer_postcheck_input *postcheck,
    size_t postcheck_len,
    struct chupa_halo_observer_result *result, size_t result_len);

enum chupa_halo_observer_penetration_stage {
    CHUPA_HALO_OBSERVER_PENETRATION_STAGE_DONE = 0,
    CHUPA_HALO_OBSERVER_PENETRATION_STAGE_FIRST = 1,
    CHUPA_HALO_OBSERVER_PENETRATION_STAGE_PROBE = 2,
    CHUPA_HALO_OBSERVER_PENETRATION_STAGE_BISECTION = 3,
};

struct chupa_halo_observer_state {
    struct chupa_halo_camera_extended_command last_command;
    uint8_t updated_for_frame;
    uint8_t first_command;
    uint8_t pad_state[2];
    struct chupa_halo_observer_result result;
    struct chupa_halo_observer_kinematics kinematics;
    int32_t header_signature;
    int32_t trailer_signature;
};

struct chupa_halo_observer_frame {
    uint8_t updated_for_frame;
    uint8_t gliding;
    uint8_t frozen;
    uint8_t pad;
};

struct chupa_halo_observer_postcheck_prepared {
    struct chupa_halo_camera_point3 focus_position;
    float focus_distance;
    float field_of_view;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    uint8_t obstruction_check;
    uint8_t pad[3];
};

struct chupa_halo_observer_penetration_state {
    struct chupa_halo_camera_point3 focus_position;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    struct chupa_halo_camera_point3 desired_position;
    struct chupa_halo_camera_vector3 perturbation0;
    struct chupa_halo_camera_vector3 perturbation1;
    struct chupa_halo_camera_vector3 best_offset;
    struct chupa_halo_camera_point3 query_origin;
    struct chupa_halo_camera_point3 query_destination;
    float distance;
    float safe_distance;
    float first_t;
    float best_t;
    float best_sign;
    float lower;
    float upper;
    float last_miss_t;
    float last_hit_t;
    uint8_t has_offset;
    uint8_t ignore_media;
    uint8_t stage;
    uint8_t probe_index;
    uint8_t iteration;
    uint8_t pad[3];
};

bool chupa_blood_halo_observer_command_valid(
    const struct chupa_halo_camera_extended_command *command, size_t command_len);
void chupa_blood_halo_observer_state_clear(
    struct chupa_halo_observer_state *states, size_t states_len,
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len,
    const struct chupa_halo_camera_vector3 *up, size_t up_len,
    const struct chupa_halo_camera_point3 *origin, size_t origin_len,
    const struct chupa_halo_camera_vector3 *zero, size_t zero_len);
bool chupa_blood_halo_observer_state_set_camera(
    struct chupa_halo_observer_state *states, size_t states_len,
    struct chupa_halo_camera_extended_command *pending, size_t pending_len);
void chupa_blood_halo_observer_state_begin_frame(
    struct chupa_halo_observer_state *states, size_t states_len,
    struct chupa_halo_camera_extended_command *pending, size_t pending_len,
    float time_delta_sec,
    struct chupa_halo_observer_frame *frame, size_t frame_len);
void chupa_blood_halo_observer_state_postcheck_prepare(
    const struct chupa_halo_observer_state *states, size_t states_len,
    struct chupa_halo_observer_postcheck_prepared *prepared, size_t prepared_len);
void chupa_blood_halo_observer_postcheck_position(
    const struct chupa_halo_observer_postcheck_prepared *prepared, size_t prepared_len,
    float distance,
    struct chupa_halo_camera_point3 *position, size_t position_len);
void chupa_blood_halo_observer_state_postcheck_finish(
    struct chupa_halo_observer_state *states, size_t states_len,
    const struct chupa_halo_observer_postcheck_prepared *prepared, size_t prepared_len,
    float distance,
    const struct chupa_halo_observer_location *location, size_t location_len,
    float water_depth);
void chupa_blood_halo_observer_state_get_tick_velocity(
    const struct chupa_halo_observer_tick_velocity *average, size_t average_len,
    const struct chupa_halo_observer_state *states, size_t states_len,
    struct chupa_halo_camera_vector3 *velocity, size_t velocity_len);
uint32_t chupa_blood_halo_observer_collision_flags(
    uint8_t ignore_media, uint8_t stubbs_active);
void chupa_blood_halo_observer_penetration_begin(
    const struct chupa_halo_camera_point3 *focus, size_t focus_len,
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len,
    const struct chupa_halo_camera_vector3 *up, size_t up_len,
    float distance, float safe_distance, uint8_t ignore_media,
    struct chupa_halo_observer_penetration_state *state, size_t state_len);
void chupa_blood_halo_observer_penetration_accept(
    struct chupa_halo_observer_penetration_state *state, size_t state_len,
    uint8_t hit, float collision_t);

#endif
