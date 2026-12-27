#ifndef CHUPA_HALO_FLYING_CAMERA_ABI_H
#define CHUPA_HALO_FLYING_CAMERA_ABI_H

#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

/* Camera value layouts mirror games/halo/camera/flying_camera.h and
 * static_camera.h; struct chupa_halo_camera_command is the shared
 * camera_command layout from static_camera_abi.h. The env struct carries the
 * explicit rasterizer debug and Forge host state: freeze_flying_camera is
 * consumed (decremented) and forge_monitor_flying selects Forge monitor
 * translation. */

struct chupa_halo_flying_camera {
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_euler2 facing;
    float roll;
    float field_of_view;
};

struct chupa_halo_flying_camera_action {
    int16_t local_player_index;
    uint8_t active;
    uint8_t pad3[5];
    struct chupa_halo_camera_euler3 facing_delta;
    struct chupa_halo_camera_vector3 translation;
    float wheel_delta;
};

struct chupa_halo_flying_camera_env {
    int16_t freeze_flying_camera;
    uint8_t forge_monitor_flying;
};

void chupa_blood_halo_flying_camera_new(struct chupa_halo_flying_camera *camera,
                                        size_t camera_len);
void chupa_blood_halo_flying_camera_new_from_point_and_vector(
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    const struct chupa_halo_camera_point3 *position, size_t position_len,
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len);
void chupa_blood_halo_flying_camera_update(
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    const struct chupa_halo_flying_camera_action *controls, size_t controls_len,
    struct chupa_halo_camera_command *result, size_t result_len,
    struct chupa_halo_flying_camera_env *env, size_t env_len);

#endif
