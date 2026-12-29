#ifndef CHUPA_HALO_PARTICLE_SYSTEMS_ABI_H
#define CHUPA_HALO_PARTICLE_SYSTEMS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../camera/static_camera_abi.h"

enum chupa_halo_particle_systems_lifecycle_actions {
    PARTICLE_SYSTEMS_LIFECYCLE_MAKE_SYSTEMS_VALID = 1u << 0,
    PARTICLE_SYSTEMS_LIFECYCLE_MAKE_PARTICLES_VALID = 1u << 1,
    PARTICLE_SYSTEMS_LIFECYCLE_INVALIDATE_SYSTEMS = 1u << 2,
    PARTICLE_SYSTEMS_LIFECYCLE_INVALIDATE_PARTICLES = 1u << 3,
    PARTICLE_SYSTEMS_LIFECYCLE_CLEAR_SYSTEMS = 1u << 4,
    PARTICLE_SYSTEMS_LIFECYCLE_CLEAR_PARTICLES = 1u << 5,
};

struct chupa_halo_particle_system_argb_color {
    float alpha;
    float red;
    float green;
    float blue;
};

struct chupa_halo_particle_system_rgb_color {
    float red;
    float green;
    float blue;
};

struct chupa_halo_particle_system_tag_block {
    int32_t count;
    uint32_t address;
    uint32_t definition;
};

struct chupa_halo_particle_system_tag_reference {
    uint32_t group_tag;
    uint32_t name;
    int32_t name_length;
    int32_t index;
};

struct chupa_halo_particle_system_randomized_variables {
    float scale;
    float animation_rate;
    float rotation_rate;
    struct chupa_halo_particle_system_argb_color color;
};

struct chupa_halo_particle_system_particle_state_multipliers {
    float radius;
};

struct chupa_halo_particle_system_type_state_variables {
    struct chupa_halo_particle_system_randomized_variables
        particle_state_randomized_multipliers;
    struct chupa_halo_particle_system_particle_state_multipliers
        particle_state_multipliers;
    float minimum_particle_count;
    float particle_creation_rate;
};

struct chupa_halo_particle_system_type_state {
    char name[32];
    float duration_lower_bound;
    float duration_upper_bound;
    float transition_time_lower_bound;
    float transition_time_upper_bound;
    uint32_t flags;
    struct chupa_halo_particle_system_type_state_variables variables;
    int32_t unused5c[21];
    int16_t particle_creation_physics;
    int16_t particle_update_physics;
    struct chupa_halo_particle_system_tag_block physics_constants;
};

struct chupa_halo_particle_system_shader_effect {
    uint8_t reserved[0xB4];
};

struct chupa_halo_particle_system_type_particle_state {
    char name[32];
    float duration_lower_bound;
    float duration_upper_bound;
    float transition_time_lower_bound;
    float transition_time_upper_bound;
    struct chupa_halo_particle_system_tag_reference bitmaps;
    int16_t sequence_index;
    uint16_t pad42;
    int32_t unused44;
    float scale_lower_bound;
    float scale_upper_bound;
    float animation_rate_lower_bound;
    float animation_rate_upper_bound;
    float rotation_rate_lower_bound;
    float rotation_rate_upper_bound;
    struct chupa_halo_particle_system_argb_color color_lower_bound;
    struct chupa_halo_particle_system_argb_color color_upper_bound;
    struct chupa_halo_particle_system_particle_state_multipliers variables;
    struct chupa_halo_particle_system_tag_reference point_physics;
    uint8_t reserved94[0x24];
    struct chupa_halo_particle_system_shader_effect shader;
    uint8_t reserved16c[0xC];
};

struct chupa_halo_particle_system_type {
    char name[32];
    uint32_t flags;
    int16_t initial_particle_count;
    uint16_t pad26;
    int16_t complex_sprite_render_mode;
    int16_t sprite_render_mode;
    struct chupa_halo_particle_system_particle_state_multipliers variables;
    uint8_t reserved30[0x24];
    int16_t initial_particle_creation_physics;
    uint16_t pad56;
    uint32_t physics_flags;
    struct chupa_halo_particle_system_tag_block physics_constants;
    struct chupa_halo_particle_system_tag_block type_states;
    struct chupa_halo_particle_system_tag_block particle_states;
};

struct chupa_halo_particle_system_type_runtime {
    int16_t state_index;
    int16_t transition_state_index;
    float time_left_in_state;
    float state_length;
    struct chupa_halo_particle_system_type_state_variables variables;
    float fractional_particle_count;
    uint8_t states_moving_forward;
    uint8_t reserved39;
    int16_t particle_count;
    int32_t first_particle_index;
};

struct chupa_halo_particle_system_particle {
    uint8_t states_moving_forward;
    uint8_t valid;
    int32_t next_particle_index;
    int16_t state_index;
    int16_t transition_state_index;
    float time_left_in_state;
    float state_length;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 velocity;
    struct chupa_halo_camera_vector3 axis;
    float rotation;
    float sprite_index;
    struct chupa_halo_particle_system_randomized_variables
        randomized_variables;
    struct chupa_halo_particle_system_randomized_variables
        transition_randomized_variables;
};

struct chupa_halo_particle_system_target_count {
    int16_t target_particle_count;
    int16_t pad0;
    float fractional_particle_count;
};

struct chupa_halo_particle_system_spawn_begin {
    int16_t marker_index;
    int16_t creation_function_index;
};

struct chupa_halo_particle_system_shader_policy {
    uint8_t present;
    uint8_t pad0;
    int16_t framebuffer_blend_function;
    uint32_t primary_map_flags;
};

struct chupa_halo_particle_system_render_weights {
    uint8_t valid;
    uint8_t pad0[3];
    float state_weight;
    float transition_weight;
    float scale;
    struct chupa_halo_particle_system_argb_color color;
    int32_t sequence_index;
    uint8_t rotational;
    uint8_t pad1[3];
};

uint32_t chupa_blood_halo_particle_systems_initialize_for_new_map(void);

uint32_t chupa_blood_halo_particle_systems_dispose_from_old_map(
    bool systems_present, bool systems_valid);

uint32_t chupa_blood_halo_particle_systems_dispose(
    bool systems_present, bool particles_present);

void chupa_blood_halo_particle_systems_disconnect_from_structure_bsp(void);

bool chupa_blood_halo_particle_systems_render_enabled(bool enabled);

int32_t chupa_blood_halo_particle_system_effective_type_count(
    int32_t declared_count);

bool chupa_blood_halo_particle_system_validation_definition_types_valid(
    int32_t declared_count);

bool chupa_blood_halo_particle_system_state_indices_valid(
    int16_t current, int16_t next, int32_t count);

bool chupa_blood_halo_particle_system_reconnect_should_delete_location(
    int16_t cluster_index);

uint32_t chupa_blood_halo_particle_system_orphan_flags(uint32_t flags);

int16_t chupa_blood_halo_particle_system_attach_function_index(
    int16_t primary_scale_reference);

bool chupa_blood_halo_particle_system_attach_change_color_valid(
    int16_t reference);

bool chupa_blood_halo_particle_system_attach_change_color_error(
    int16_t reference);

void chupa_blood_halo_particle_system_attach_color(
    int16_t reference,
    const struct chupa_halo_particle_system_argb_color *outgoing,
    size_t outgoing_len,
    const struct chupa_halo_particle_system_argb_color *white,
    size_t white_len,
    struct chupa_halo_particle_system_argb_color *out, size_t out_len);

uint32_t chupa_blood_halo_particle_system_attach_initial_flags(bool active);

uint32_t chupa_blood_halo_particle_system_apply_active_flag(
    uint32_t flags, bool active);

uint32_t chupa_blood_halo_particle_system_clear_initializing_flag(
    uint32_t flags);

void chupa_blood_halo_particle_system_scale_velocity_ticks(
    const struct chupa_halo_camera_vector3 *velocity, size_t velocity_len,
    struct chupa_halo_camera_vector3 *out, size_t out_len);

int16_t chupa_blood_halo_particle_system_update_physics_index(int16_t raw);

bool chupa_blood_halo_particle_system_type_disabled(uint32_t type_definition_flags);

int16_t chupa_blood_halo_particle_system_type_creation_physics_index(
    int16_t raw);

int16_t chupa_blood_halo_particle_system_type_particle_update_physics_index(
    int16_t raw);

bool chupa_blood_halo_particle_system_should_update_point_physics(
    int32_t object_index, int32_t physics_index);

bool chupa_blood_halo_particle_system_type_initialize(
    struct chupa_halo_particle_system_type_runtime *type_runtime,
    size_t type_runtime_len,
    const struct chupa_halo_particle_system_type_state *type_states,
    size_t type_states_len, int32_t declared_count,
    uint32_t *rng_state, size_t rng_state_len);

void chupa_blood_halo_particle_system_new_particles_target_count(
    bool initializing, uint32_t type_definition_flags,
    int16_t initial_particle_count, float particle_creation_rate,
    int16_t particle_count, float fractional_particle_count,
    float system_scale, float delta_time,
    struct chupa_halo_particle_system_target_count *out, size_t out_len);

float chupa_blood_halo_particle_system_new_particles_minimum_count_time_scale(
    int16_t particle_count, float minimum_particle_count,
    float time_left_in_state, float delta_time, bool frames_between_ticks);

void chupa_blood_halo_particle_system_particle_spawn_begin(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    uint32_t *rng_state, size_t rng_state_len,
    int16_t marker_count, int16_t creation_function_index,
    struct chupa_halo_particle_system_spawn_begin *out, size_t out_len);

void chupa_blood_halo_particle_system_new_particle_default(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    const struct chupa_halo_camera_point3 *marker_position,
    size_t marker_position_len,
    const struct chupa_halo_camera_vector3 *system_velocity,
    size_t system_velocity_len);

void chupa_blood_halo_particle_system_new_particle_explosion(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    const struct chupa_halo_camera_point3 *marker_position,
    size_t marker_position_len,
    const struct chupa_halo_camera_vector3 *system_velocity,
    size_t system_velocity_len, bool system_grounded,
    float xy_spread, float z_spread, float intensity,
    const struct chupa_halo_camera_vector3 *random_direction,
    size_t random_direction_len);

void chupa_blood_halo_particle_system_new_particle_jet(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    const struct chupa_halo_camera_point3 *marker_position,
    size_t marker_position_len,
    const struct chupa_halo_camera_vector3 *marker_forward,
    size_t marker_forward_len,
    const struct chupa_halo_camera_vector3 *system_velocity,
    size_t system_velocity_len, float velocity, float spread_fraction,
    bool rotates_up,
    const struct chupa_halo_camera_vector3 *random_direction,
    size_t random_direction_len);

bool chupa_blood_halo_particle_system_type_update_state(
    struct chupa_halo_particle_system_type_runtime *type_runtime,
    size_t type_runtime_len,
    const struct chupa_halo_particle_system_type *type_definition,
    size_t type_definition_len,
    const struct chupa_halo_particle_system_type_state *type_states,
    size_t type_states_len, int32_t system_object_index,
    const struct chupa_halo_particle_system_argb_color *system_color,
    size_t system_color_len, float system_scale, float delta_time,
    uint32_t *rng_state, size_t rng_state_len);

bool chupa_blood_halo_particle_system_particle_update_state(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    uint32_t type_definition_flags,
    const struct chupa_halo_particle_system_type_particle_state
        *particle_states,
    size_t particle_states_len, float delta_time,
    uint32_t *rng_state, size_t rng_state_len);

void chupa_blood_halo_particle_system_particle_update_motion(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    const struct chupa_halo_particle_system_type_runtime *type_runtime,
    size_t type_runtime_len, bool has_transition, float delta_time);

float chupa_blood_halo_particle_system_state_fraction(
    float time_left_in_state, float state_length);

float chupa_blood_halo_particle_system_particle_radius(
    float type_definition_radius, float multiplier_radius,
    float state_radius, float transition_state_radius,
    float time_left_in_state, float state_length, bool has_transition);

void chupa_blood_halo_particle_system_particle_apply_collision_death(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    uint32_t type_definition_flags, uint32_t collision_flags);

bool chupa_blood_halo_particle_system_should_delete(
    int32_t live_type_count, int32_t object_index);

void chupa_blood_halo_particle_system_render_weights(
    int16_t complex_sprite_render_mode,
    const struct chupa_halo_particle_system_type_runtime *type_runtime,
    size_t type_runtime_len,
    const struct chupa_halo_particle_system_particle *particle,
    size_t particle_len,
    int16_t state_sequence_index, int16_t transition_sequence_index,
    const struct chupa_halo_particle_system_shader_policy *state_shader,
    size_t state_shader_len,
    const struct chupa_halo_particle_system_shader_policy *transition_shader,
    size_t transition_shader_len, bool has_transition,
    int32_t bitmap_sequence_count, int32_t state_sequence_sprite_count,
    int32_t rotational_sequence_sprite_count,
    struct chupa_halo_particle_system_render_weights *out, size_t out_len);

int16_t chupa_blood_halo_particle_system_resolve_sprite_index(
    struct chupa_halo_particle_system_particle *particle, size_t particle_len,
    int32_t sprite_count, uint32_t *rng_state, size_t rng_state_len);

bool chupa_blood_halo_particle_system_shader_lit_by_lighting(
    const struct chupa_halo_particle_system_shader_policy *state_shader,
    size_t state_shader_len);

void chupa_blood_halo_particle_system_render_lit_color(
    const struct chupa_halo_particle_system_argb_color *color,
    size_t color_len,
    const struct chupa_halo_particle_system_rgb_color *lighting,
    size_t lighting_len, bool multiply_by_lighting,
    struct chupa_halo_particle_system_argb_color *out, size_t out_len);

bool chupa_blood_halo_particle_system_render_weight_builds(float weight);

bool chupa_blood_halo_particle_system_render_thinning_skip(
    int32_t thinning, bool kept);

#endif
