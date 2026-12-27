#ifndef CHUPA_HALO_STATIC_CAMERA_ABI_H
#define CHUPA_HALO_STATIC_CAMERA_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Shared camera value layouts (source/math/real_math.h, static_camera.h) and
 * the static camera C ABI. */
struct chupa_halo_camera_point3 {
    float x;
    float y;
    float z;
};

struct chupa_halo_camera_vector3 {
    float i;
    float j;
    float k;
};

struct chupa_halo_camera_euler2 {
    float yaw;
    float pitch;
};

struct chupa_halo_camera_euler3 {
    float yaw;
    float pitch;
    float roll;
};

struct chupa_halo_camera_quaternion {
    struct chupa_halo_camera_vector3 v;
    float w;
};

struct chupa_halo_camera_matrix4x3 {
    float scale;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 left;
    struct chupa_halo_camera_vector3 up;
    struct chupa_halo_camera_point3 position;
};

struct chupa_halo_camera_random {
    uint32_t seed;
};

struct chupa_halo_camera_command {
    int32_t flags;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 offset;
    float depth;
    float field_of_view;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    struct chupa_halo_camera_vector3 velocity;
    float timer;
};

struct chupa_halo_camera_extended_command {
    int32_t flags;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 offset;
    float depth;
    float field_of_view;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    struct chupa_halo_camera_vector3 velocity;
    float timer;
    uint8_t position_flags;
    uint8_t offset_flags;
    uint8_t distance_flags;
    uint8_t field_of_view_flags;
    uint8_t orientation_flags;
    uint8_t pad51[3];
    float position_timer;
    float offset_timer;
    float distance_timer;
    float field_of_view_timer;
    float orientation_timer;
};

struct chupa_halo_static_camera {
    struct chupa_halo_camera_point3 position;
    int32_t location;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    float field_of_view;
    int32_t timer;
    int32_t flags;
    uint8_t initialized;
};

void chupa_blood_halo_static_camera_new(
    struct chupa_halo_static_camera *camera, size_t camera_len,
    const struct chupa_halo_camera_point3 *position, size_t position_len,
    int32_t location,
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len,
    const struct chupa_halo_camera_vector3 *up, size_t up_len,
    float field_of_view, int32_t timer, int32_t flags);

void chupa_blood_halo_static_camera_update(
    struct chupa_halo_static_camera *camera, size_t camera_len,
    struct chupa_halo_camera_command *result, size_t result_len,
    uint64_t action);

#endif
