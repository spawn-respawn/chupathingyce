#ifndef CHUPA_HALO_FIRST_PERSON_CAMERA_ABI_H
#define CHUPA_HALO_FIRST_PERSON_CAMERA_ABI_H

#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

enum {
    CHUPA_HALO_FIRST_PERSON_CAMERA_AXES_VALID = 1u << 0,
    CHUPA_HALO_FIRST_PERSON_CAMERA_COMMAND_VALID = 1u << 1,
};

struct chupa_halo_first_person_camera {
    float field_of_view;
};

struct chupa_halo_first_person_camera_action {
    int16_t local_player_index;
};

struct chupa_halo_first_person_unit_data {
    struct chupa_halo_camera_point3 camera_position;
    struct chupa_halo_camera_vector3 velocity;
    struct chupa_halo_camera_vector3 aiming_vector;
    uint8_t has_parent;
    uint8_t seat_first_person_camera;
    uint8_t marker_found;
    uint8_t pad7[1];
    struct chupa_halo_camera_point3 marker_position;
    struct chupa_halo_camera_vector3 marker_forward;
    struct chupa_halo_camera_vector3 marker_up;
    struct chupa_halo_camera_point3 vehicle_position;
    struct chupa_halo_camera_vector3 vehicle_forward;
    struct chupa_halo_camera_vector3 vehicle_up;
};

struct chupa_halo_first_person_camera_update_input {
    int32_t unit_index;
    struct chupa_halo_camera_vector3 facing_direction;
    float field_of_view;
};

struct chupa_halo_first_person_camera_result {
    struct chupa_halo_camera_command command;
    uint8_t reserved_4c[3];
    uint8_t field_4f;
    uint8_t reserved_50[16];
    float transition_time;
};

void chupa_blood_halo_first_person_camera_new(
    struct chupa_halo_first_person_camera *camera, size_t camera_len);
void chupa_blood_halo_first_person_camera_deterministic(
    int32_t unit_index,
    const struct chupa_halo_first_person_unit_data *data, size_t data_len,
    struct chupa_halo_camera_point3 *position, size_t position_len,
    struct chupa_halo_camera_vector3 *forward, size_t forward_len);
void chupa_blood_halo_first_person_camera_fake(
    int32_t unit_index,
    const struct chupa_halo_first_person_unit_data *data, size_t data_len,
    struct chupa_halo_camera_command *result, size_t result_len);
uint32_t chupa_blood_halo_first_person_camera_fake_checked(
    int32_t unit_index,
    const struct chupa_halo_first_person_unit_data *data, size_t data_len,
    struct chupa_halo_camera_command *result, size_t result_len);
void chupa_blood_halo_first_person_camera_update(
    struct chupa_halo_first_person_camera *camera, size_t camera_len,
    const struct chupa_halo_first_person_camera_update_input *input,
    size_t input_len,
    const struct chupa_halo_first_person_unit_data *data, size_t data_len,
    struct chupa_halo_first_person_camera_result *result, size_t result_len);
uint32_t chupa_blood_halo_first_person_camera_update_checked(
    struct chupa_halo_first_person_camera *camera, size_t camera_len,
    const struct chupa_halo_first_person_camera_update_input *input,
    size_t input_len,
    const struct chupa_halo_first_person_unit_data *data, size_t data_len,
    struct chupa_halo_first_person_camera_result *result, size_t result_len);

#endif
