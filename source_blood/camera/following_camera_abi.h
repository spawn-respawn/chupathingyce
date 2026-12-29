#ifndef CHUPA_HALO_FOLLOWING_CAMERA_ABI_H
#define CHUPA_HALO_FOLLOWING_CAMERA_ABI_H

#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

struct chupa_halo_following_camera {
    uint8_t initialized;
    uint8_t confined;
    uint8_t crouched;
    uint8_t zoomed;
    int16_t zoom_level;
    int16_t pad6;
    int32_t unit_index;
    int16_t seat_index;
    int16_t padE;
    struct chupa_halo_camera_euler2 facing_offset;
    float distance_scale;
};

struct chupa_halo_following_camera_control {
    int16_t local_player_index;
    uint8_t active;
    uint8_t pad3[5];
    struct chupa_halo_camera_euler2 facing_delta;
};

/* Matches camera/following_camera.c's private camera_track_control_point so a
 * C control-point block can be passed directly as a Blood slice. */
struct chupa_halo_following_camera_track_point {
    struct chupa_halo_camera_vector3 position;
    struct chupa_halo_camera_quaternion orientation;
    int32_t unused[8];
};

struct chupa_halo_following_camera_unit_input {
    int32_t unit_index;
    int16_t seat_index;
    uint8_t pad[2];
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 aiming_vector;
    struct chupa_halo_camera_vector3 velocity;
    struct chupa_halo_camera_euler2 facing_angles;
    uint8_t crouched;
    uint8_t has_camera;
    uint8_t pad2[2];
    float distance_scale;
};

void chupa_blood_halo_following_camera_new(
    struct chupa_halo_following_camera *camera, size_t camera_len);
void chupa_blood_halo_following_camera_deterministic(
    const struct chupa_halo_following_camera_unit_input *input, size_t input_len,
    const struct chupa_halo_following_camera_track_point *track_points,
    size_t track_points_len,
    struct chupa_halo_camera_point3 *position, size_t position_len,
    struct chupa_halo_camera_vector3 *forward, size_t forward_len);
void chupa_blood_halo_following_camera_update(
    struct chupa_halo_following_camera *camera, size_t camera_len,
    const struct chupa_halo_following_camera_control *controls, size_t controls_len,
    const struct chupa_halo_following_camera_unit_input *input, size_t input_len,
    const struct chupa_halo_following_camera_track_point *track_points,
    size_t track_points_len,
    struct chupa_halo_camera_extended_command *result, size_t result_len);

#endif
