#ifndef CHUPA_HALO_PHYSICS_VARIABLES_ABI_H
#define CHUPA_HALO_PHYSICS_VARIABLES_ABI_H

#include <stddef.h>
#include <stdint.h>

struct chupa_halo_physics_variable_speed_parameters {
    float positive_scale;
    float negative_scale;
    float acceleration;
    float deceleration;
};

void chupa_blood_halo_physics_variable_speed_update(
    float *speed, size_t speed_len,
    const struct chupa_halo_physics_variable_speed_parameters *parameters,
    size_t parameters_len, float delta);
uint8_t chupa_blood_halo_physics_variable_speed_update_seek(
    float *speed, size_t speed_len,
    const struct chupa_halo_physics_variable_speed_parameters *parameters,
    size_t parameters_len, float target, float delta);
void chupa_blood_halo_physics_variable_position_update(
    float *position, size_t position_len,
    const float *limits, size_t limits_len, uint8_t wrap, float delta);
uint8_t chupa_blood_halo_physics_variable_position_update_seek(
    float *position, size_t position_len,
    const float *limits, size_t limits_len, uint8_t wrap, float target,
    float delta);
void chupa_blood_halo_physics_variable_update(
    float *position, size_t position_len,
    float *range, size_t range_len,
    const float *velocity, size_t velocity_len,
    uint8_t update_velocity, float delta);
uint8_t chupa_blood_halo_physics_variable_update_seek(
    float *position, size_t position_len,
    float *range, size_t range_len,
    const float *velocity, size_t velocity_len,
    uint8_t update_velocity, float target, float delta);

#endif
