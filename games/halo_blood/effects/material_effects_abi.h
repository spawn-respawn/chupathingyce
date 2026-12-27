#ifndef CHUPA_HALO_MATERIAL_EFFECTS_ABI_H
#define CHUPA_HALO_MATERIAL_EFFECTS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../camera/static_camera_abi.h"


struct chupa_halo_material_effect_material {
    int32_t effect_index;
    int32_t sound_index;
};

struct chupa_halo_material_effect_request {
    uint8_t valid;
    uint8_t has_effect;
    uint8_t has_sound;
    uint8_t pad0;
    int32_t effect_index;
    int32_t sound_index;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 forward;
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
    float scale;
};

struct chupa_halo_material_effect_collision_query {
    uint32_t collision_flags;
    struct chupa_halo_camera_point3 point;
    struct chupa_halo_camera_vector3 vector;
};

bool chupa_blood_halo_material_effect_visible(
    const struct chupa_halo_camera_point3 *position, size_t position_len,
    int32_t local_player_count,
    const struct chupa_halo_camera_point3 *cameras, size_t cameras_len,
    const uint8_t *present, size_t present_len);

void chupa_blood_halo_material_effect_new_request(
    int32_t effect_index, int32_t effect_count,
    int32_t material_index, int32_t material_count,
    int32_t material_effect_index, int32_t material_sound_index,
    const struct chupa_halo_camera_point3 *position, size_t position_len,
    const struct chupa_halo_camera_vector3 *normal, size_t normal_len,
    int32_t leaf_index, int16_t cluster_index, uint16_t bonus,
    float scale,
    struct chupa_halo_material_effect_request *out, size_t out_len);

void chupa_blood_halo_material_effect_point_query(
    const struct chupa_halo_camera_point3 *position, size_t position_len,
    const struct chupa_halo_camera_vector3 *down, size_t down_len,
    struct chupa_halo_material_effect_collision_query *out,
    size_t out_len);

int32_t chupa_blood_halo_material_effect_resolve_material_type(
    uint16_t material_type_low, uint16_t material_type_pad,
    bool underwater);


#endif
