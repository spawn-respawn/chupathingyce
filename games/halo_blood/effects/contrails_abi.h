#ifndef CHUPA_HALO_CONTRAILS_ABI_H
#define CHUPA_HALO_CONTRAILS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../camera/static_camera_abi.h"

struct chupa_halo_contrail_location {
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
};

struct chupa_halo_contrail_definition {
    uint16_t flags;
    uint16_t scale_flags;
    float point_generation_rate;
    float point_velocity_lower_bound;
    float point_velocity_upper_bound;
    float point_velocity_cone_angle;
    float point_inherited_velocity_fraction;
    int16_t render_type;
    float texture_repeats_u;
    float texture_repeats_v;
    float texture_animation_u;
    float texture_animation_v;
    float frames_per_second;
    int32_t bitmap_index;
    int16_t first_sequence_index;
    int16_t sequence_count;
    int32_t shader_map_index;
};

struct chupa_halo_contrail_argb_color {
    float alpha;
    float red;
    float green;
    float blue;
};

struct chupa_halo_contrail_point_state {
    float duration_lower_bound;
    float duration_upper_bound;
    float transition_duration_lower_bound;
    float transition_duration_upper_bound;
    int32_t physics_index;
    float width;
    struct chupa_halo_contrail_argb_color color_lower_bound;
    struct chupa_halo_contrail_argb_color color_upper_bound;
    uint32_t scale_flags;
};

struct chupa_halo_contrail_datum {
    int16_t identifier;
    uint16_t flags;
    int32_t definition_index;
    int32_t object_index;
    int16_t attachment_index;
    int16_t density_function_index;
    float density;
    int16_t sequence_index;
    int16_t frame_index;
    float texture_offset_u;
    float texture_offset_v;
    float time_until_point;
    float frame_time;
    float expired_dt;
    int16_t contrail_point_counts[4];
    int32_t first_contrail_point_indices[4];
};

struct chupa_halo_contrail_point_datum {
    int16_t identifier;
    uint8_t flags;
    int8_t state_index;
    float time;
    float delta;
    float density;
    float width;
    struct chupa_halo_contrail_location location;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 velocity;
    int32_t next_contrail_point_index;
};

struct chupa_halo_contrail_update_actions {
    uint8_t changed;
    uint8_t active;
    uint8_t emitted;
    uint8_t pad0;
    int16_t new_point_count;
    int16_t pad1;
};

struct chupa_halo_contrail_prune_plan {
    int32_t tail_count;
    uint8_t delete_head;
    uint8_t pad[3];
};

struct chupa_halo_contrail_delete_plan {
    int32_t heads[4];
};

enum chupa_halo_contrail_init_result {
    CHUPA_HALO_CONTRAIL_INIT_SUCCESS = 0,
    CHUPA_HALO_CONTRAIL_INIT_ERROR = 1,
    CHUPA_HALO_CONTRAIL_INIT_ERROR_DROP_POINT = 2,
};

enum chupa_halo_contrail_lifecycle_action {
    CHUPA_HALO_CONTRAIL_LIFECYCLE_MAKE_CONTRAIL_VALID = 1u << 0,
    CHUPA_HALO_CONTRAIL_LIFECYCLE_MAKE_POINT_VALID = 1u << 1,
    CHUPA_HALO_CONTRAIL_LIFECYCLE_RESET_EMISSION_CLOCK = 1u << 2,
    CHUPA_HALO_CONTRAIL_LIFECYCLE_INVALIDATE_POINT = 1u << 3,
    CHUPA_HALO_CONTRAIL_LIFECYCLE_INVALIDATE_CONTRAIL = 1u << 4,
    CHUPA_HALO_CONTRAIL_LIFECYCLE_CLEAR_CONTRAIL = 1u << 5,
    CHUPA_HALO_CONTRAIL_LIFECYCLE_CLEAR_POINT = 1u << 6,
};

float chupa_blood_halo_contrail_scale_value(
    float value, float scale, uint32_t flags, int16_t flag_bit);

float chupa_blood_halo_contrail_scale_random_value(
    uint32_t *rng_state, size_t rng_state_len,
    float value, float lower, float upper,
    uint32_t flags, int16_t flag_bit);

int32_t chupa_blood_halo_contrails_initialize(
    bool contrail_allocated, bool point_allocated);

uint32_t chupa_blood_halo_contrails_initialize_for_new_map(void);

uint32_t chupa_blood_halo_contrails_dispose_from_old_map(void);

uint32_t chupa_blood_halo_contrails_dispose(
    bool contrail_present, bool point_present);

void chupa_blood_halo_contrails_disconnect_from_structure_bsp(void);

bool chupa_blood_halo_contrails_reconnect_to_structure_bsp(
    const struct chupa_halo_contrail_location *location,
    size_t location_len);

float chupa_blood_halo_contrails_update_clock(
    int32_t now, bool double_speed,
    int32_t *last_point_game_time, size_t last_point_game_time_len);

bool chupa_blood_halo_contrail_new(
    struct chupa_halo_contrail_datum *out, size_t out_len,
    uint32_t *rng_state, size_t rng_state_len,
    const struct chupa_halo_contrail_definition *definition,
    size_t definition_len,
    int32_t definition_index, int32_t object_index,
    int16_t attachment_index, int16_t density_function_index,
    bool active, float density,
    int32_t bitmap_sequence_count,
    int16_t selected_sequence_frame_count);

void chupa_blood_halo_contrail_delete_plan(
    const struct chupa_halo_contrail_datum *contrail, size_t contrail_len,
    struct chupa_halo_contrail_delete_plan *out, size_t out_len);

void chupa_blood_halo_contrail_update_activities(
    struct chupa_halo_contrail_datum *contrail, size_t contrail_len,
    const struct chupa_halo_contrail_definition *definition,
    size_t definition_len,
    bool has_object, bool active_input, float density, float emit_dt,
    struct chupa_halo_contrail_update_actions *out, size_t out_len);

int32_t chupa_blood_halo_contrail_update_animation(
    struct chupa_halo_contrail_datum *contrail, size_t contrail_len,
    const struct chupa_halo_contrail_definition *definition,
    size_t definition_len,
    const int16_t *sequence_frame_counts, size_t sequence_frame_counts_len,
    float frame_dt,
    uint32_t *rng_state, size_t rng_state_len);

bool chupa_blood_halo_contrail_point_advance_step(
    struct chupa_halo_contrail_point_datum *point, size_t point_len,
    uint32_t *rng_state, size_t rng_state_len,
    const struct chupa_halo_contrail_point_state *states, size_t states_len,
    float dt);

void chupa_blood_halo_contrail_make_point(
    struct chupa_halo_contrail_point_datum *out, size_t out_len,
    float density,
    const struct chupa_halo_camera_point3 *marker_position,
    size_t marker_position_len,
    const struct chupa_halo_camera_vector3 *direction,
    size_t direction_len,
    const struct chupa_halo_camera_vector3 *object_velocity,
    size_t object_velocity_len,
    float point_velocity, float inherited_velocity_fraction,
    const struct chupa_halo_contrail_point_datum *previous,
    size_t previous_len,
    int16_t point_index, int16_t new_point_count);

void chupa_blood_halo_contrail_point_prune_plan(
    const uint8_t *point_flags, size_t point_flags_len,
    const int32_t *next_indices, size_t next_indices_len,
    struct chupa_halo_contrail_prune_plan *out, size_t out_len);

bool chupa_blood_halo_contrail_update_should_delete(
    const struct chupa_halo_contrail_datum *contrail, size_t contrail_len);

bool chupa_blood_halo_contrail_point_is_provisional(uint8_t flags);

bool chupa_blood_halo_contrail_provisional_point(
    const struct chupa_halo_contrail_point_datum *head, size_t head_len,
    const struct chupa_halo_camera_point3 *marker_position,
    size_t marker_position_len,
    int32_t head_index,
    struct chupa_halo_contrail_point_datum *out, size_t out_len);

int16_t chupa_blood_halo_contrail_owner_collision(
    struct chupa_halo_contrail_datum *contrail, size_t contrail_len,
    const struct chupa_halo_contrail_definition *definition,
    size_t definition_len,
    uint8_t object_dying, float dt);

#endif
