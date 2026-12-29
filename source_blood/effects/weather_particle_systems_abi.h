#ifndef CHUPA_HALO_WEATHER_PARTICLE_SYSTEMS_ABI_H
#define CHUPA_HALO_WEATHER_PARTICLE_SYSTEMS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../camera/static_camera_abi.h"

/* Shared Weather particle value layouts (effects/weather_particle_systems.c
 * and .h, plus particle color/random types). */
struct chupa_halo_weather_argb_color {
    float alpha;
    float red;
    float green;
    float blue;
};

struct chupa_halo_weather_location {
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
};

struct chupa_halo_weather_particle_type_definition {
    uint32_t flags;
    float distance_fadein_start;
    float distance_fadein_end;
    float distance_fadeout_start;
    float distance_fadeout_end;
    float height_fadein_start;
    float height_fadein_end;
    float height_fadeout_start;
    float height_fadeout_end;
    float particle_count_lower_bound;
    float particle_count_upper_bound;
    float acceleration_lower_bound;
    float acceleration_upper_bound;
    float acceleration_turning_rate;
    float acceleration_change_rate;
    float radius_lower_bound;
    float radius_upper_bound;
    float animation_rate_lower_bound;
    float animation_rate_upper_bound;
    float rotation_rate_lower_bound;
    float rotation_rate_upper_bound;
    struct chupa_halo_weather_argb_color color_lower_bound;
    struct chupa_halo_weather_argb_color color_upper_bound;
    float runtime_one_over_sprite_width;
    int32_t bitmap_index;
    int16_t render_mode;
    int16_t render_direction_source;
};

struct chupa_halo_weather_particle_type {
    float density;
    float box_width;
    int16_t particle_count;
    uint16_t pad0a;
    int32_t first_particle_index;
};

struct chupa_halo_weather_particle_system {
    int32_t definition_index;
    float time;
    float time_delta_sec;
    float scale;
    struct chupa_halo_weather_location location;
    int16_t weather_palette_index;
    uint8_t under_water;
    uint8_t pad1b;
    struct chupa_halo_weather_particle_type types[8];
};

struct chupa_halo_weather_particle_systems_state {
    int16_t active_system_count;
    uint16_t pad02;
    struct chupa_halo_weather_particle_system systems[4];
};

struct chupa_halo_weather_particle {
    int16_t identifier;
    uint16_t pad02;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 velocity;
    struct chupa_halo_camera_vector3 acceleration;
    int16_t sequence_index;
    uint16_t pad2a;
    float sprite_index;
    float rotation;
    struct chupa_halo_weather_argb_color color;
    float radius;
    float rotation_rate;
    float animation_rate;
    int32_t next_particle_index;
};

struct chupa_halo_weather_plane {
    struct chupa_halo_camera_vector3 n;
    float d;
};

struct chupa_halo_weather_box_bounds {
    float x0;
    float x1;
    float y0;
    float y1;
    float z0;
    float z1;
};

struct chupa_halo_weather_boxes {
    int32_t box_count;
    struct chupa_halo_weather_box_bounds bounds;
    struct chupa_halo_camera_point3 box_positions[26];
    float clip_plane_transforms[26][5];
};

struct chupa_halo_weather_visible_polyhedra {
    int32_t count;
    uint8_t overflow;
    uint8_t pad[3];
    int32_t overflow_count;
    int32_t indices[8];
};

struct chupa_halo_weather_render_particle {
    bool draw;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 direction;
    int16_t sequence_index;
    int16_t sprite_index;
    float rotation;
    float scale;
    float fade;
    struct chupa_halo_weather_argb_color color;
};

struct chupa_halo_weather_acceleration_plan {
    uint8_t branch;
    uint8_t pad0;
    uint16_t pad1;
    struct chupa_halo_camera_vector3 normalized_acceleration;
    float magnitude;
    float time_delta_sec;
};

enum chupa_halo_weather_init_result {
    CHUPA_HALO_WEATHER_INIT_SUCCESS = 0,
    CHUPA_HALO_WEATHER_INIT_ERROR = 1,
};

enum chupa_halo_weather_lifecycle_action {
    CHUPA_HALO_WEATHER_LIFECYCLE_MAKE_DATA_VALID = 1u << 0,
    CHUPA_HALO_WEATHER_LIFECYCLE_INVALIDATE_DATA = 1u << 1,
    CHUPA_HALO_WEATHER_LIFECYCLE_DISPOSE_DATA = 1u << 2,
};

enum chupa_halo_weather_render_action {
    CHUPA_HALO_WEATHER_RENDER_ACTION_DELETE = 1u << 0,
    CHUPA_HALO_WEATHER_RENDER_ACTION_NEW = 1u << 1,
    CHUPA_HALO_WEATHER_RENDER_ACTION_RENDER = 1u << 2,
};

enum chupa_halo_weather_acceleration_branch {
    CHUPA_HALO_WEATHER_ACCELERATION_BRANCH_NONE = 0,
    CHUPA_HALO_WEATHER_ACCELERATION_BRANCH_INTEGRATE = 1,
    CHUPA_HALO_WEATHER_ACCELERATION_BRANCH_TURN = 2,
};

int32_t chupa_blood_halo_weather_particle_systems_initialize_result(
    bool pool_allocated);

uint32_t chupa_blood_halo_weather_particle_systems_initialize_for_new_map(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len);

uint32_t chupa_blood_halo_weather_particle_systems_dispose_from_old_map_actions(
    bool data_valid);

uint32_t chupa_blood_halo_weather_particle_systems_dispose_actions(
    bool data_present);

int16_t chupa_blood_halo_weather_particle_system_type_count(
    int32_t declared_count);

int16_t chupa_blood_halo_weather_particle_system_type_count_checked(
    int32_t declared_count, uint8_t *reported, size_t reported_len);

void chupa_blood_halo_weather_particle_system_new_begin(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index, int32_t definition_index, float scale);

void chupa_blood_halo_weather_particle_system_new_type(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index, int16_t type_index,
    const struct chupa_halo_weather_particle_type_definition *definition,
    size_t definition_len, uint32_t *rng, size_t rng_len);

int32_t chupa_blood_halo_weather_particle_system_delete_head_step(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index, int16_t type_index,
    int32_t next_particle_index);

void chupa_blood_halo_weather_particle_system_delete_finish(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index);

bool chupa_blood_halo_weather_particle_systems_render_enabled(
    bool render_particle_systems_enabled, bool weather,
    int16_t local_player_index);

void chupa_blood_halo_weather_particle_system_render_begin(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index, int32_t cluster_index, int32_t leaf_index);

void chupa_blood_halo_weather_particle_system_render_set_underwater(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index, bool underwater);

uint32_t chupa_blood_halo_weather_particle_systems_render_transition_actions(
    const struct chupa_halo_weather_particle_systems_state *state,
    size_t state_len, int16_t local_player_index,
    int32_t target_definition_index);

void chupa_blood_halo_weather_particle_system_update_time(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index, float time_delta_sec);

int32_t chupa_blood_halo_weather_particle_system_update_ticks(
    int16_t local_player_index, float time_delta_sec,
    float *leftover, size_t leftover_len);

float chupa_blood_halo_weather_particle_system_height_scale(
    float system_scale, float camera_height,
    const struct chupa_halo_weather_particle_type_definition *definition,
    size_t definition_len);

int32_t chupa_blood_halo_weather_particle_system_target_particle_count(
    float density, float box_width, float scale, int32_t active_system_count);

void chupa_blood_halo_weather_particle_system_spawn_begin(
    const struct chupa_halo_weather_particle_systems_state *state,
    size_t state_len, int16_t local_player_index, int16_t type_index,
    uint32_t *rng, size_t rng_len,
    struct chupa_halo_weather_particle *out, size_t out_len);

void chupa_blood_halo_weather_particle_system_spawn_mid(
    const struct chupa_halo_weather_particle_type_definition *definition,
    size_t definition_len,
    struct chupa_halo_weather_particle *particle, size_t particle_len,
    const struct chupa_halo_camera_vector3 *random_direction,
    size_t random_direction_len, int32_t sequence_count,
    uint32_t *rng, size_t rng_len);

void chupa_blood_halo_weather_particle_system_spawn_finish(
    const struct chupa_halo_weather_particle_type_definition *definition,
    size_t definition_len,
    struct chupa_halo_weather_particle *particle, size_t particle_len,
    int32_t sprite_count, uint32_t *rng, size_t rng_len);

void chupa_blood_halo_weather_particle_system_spawn_link(
    struct chupa_halo_weather_particle_systems_state *state, size_t state_len,
    int16_t local_player_index, int16_t type_index, int32_t particle_index,
    struct chupa_halo_weather_particle *particle, size_t particle_len);

void chupa_blood_halo_weather_particle_system_animate_particle(
    int32_t particle_index,
    struct chupa_halo_weather_particle *particle, size_t particle_len,
    float time_delta_sec, int32_t sequence_sprite_count);

void chupa_blood_halo_weather_particle_update_acceleration_plan(
    const struct chupa_halo_weather_particle_type_definition *definition,
    size_t definition_len,
    const struct chupa_halo_weather_particle *particle, size_t particle_len,
    float time_delta_sec, int32_t update_ticks,
    uint32_t *rng, size_t rng_len,
    struct chupa_halo_weather_acceleration_plan *out, size_t out_len);

void chupa_blood_halo_weather_particle_update_acceleration_apply(
    const struct chupa_halo_weather_particle_type_definition *definition,
    size_t definition_len,
    struct chupa_halo_weather_particle *particle, size_t particle_len,
    const struct chupa_halo_weather_acceleration_plan *plan, size_t plan_len,
    const struct chupa_halo_camera_vector3 *random_direction,
    size_t random_direction_len);

uint32_t chupa_blood_halo_weather_particle_point_physics_flags(
    bool under_water);

void chupa_blood_halo_weather_particle_finish_physics_base(
    struct chupa_halo_weather_particle *particle, size_t particle_len,
    const struct chupa_halo_camera_vector3 *jitter_direction,
    size_t jitter_direction_len, float box_width);

void chupa_blood_halo_weather_particle_finish_physics_frames(
    struct chupa_halo_weather_particle *particle, size_t particle_len,
    const struct chupa_halo_camera_vector3 *jitter_direction,
    size_t jitter_direction_len, float box_width, float time_delta_sec);

void chupa_blood_halo_weather_particle_system_build_clipping_planes(
    const struct chupa_halo_camera_point3 *camera_position,
    size_t camera_position_len,
    const struct chupa_halo_camera_vector3 *camera_forward,
    size_t camera_forward_len,
    const struct chupa_halo_weather_plane *frustum_planes,
    size_t frustum_planes_len, float far_clip_distance,
    struct chupa_halo_weather_plane *out, size_t out_len);

void chupa_blood_halo_weather_particle_system_transform_clip_planes_to_box(
    const struct chupa_halo_weather_plane *planes, size_t planes_len,
    const struct chupa_halo_camera_point3 *box_position,
    size_t box_position_len, float *out, size_t out_len);

void chupa_blood_halo_weather_polyhedra_find(
    const struct chupa_halo_camera_point3 *camera_position,
    size_t camera_position_len, float maximum_distance,
    const struct chupa_halo_camera_point3 *centers, size_t centers_len,
    const float *radii, size_t radii_len,
    struct chupa_halo_weather_visible_polyhedra *out, size_t out_len);

void chupa_blood_halo_weather_particle_system_boxes_begin(
    float box_width,
    const struct chupa_halo_camera_point3 *camera_position,
    size_t camera_position_len,
    const struct chupa_halo_weather_plane *clip_planes,
    size_t clip_planes_len,
    struct chupa_halo_weather_boxes *out, size_t out_len);

void chupa_blood_halo_weather_particle_system_boxes_candidate(
    int32_t index, float box_width,
    const struct chupa_halo_weather_box_bounds *bounds, size_t bounds_len,
    struct chupa_halo_weather_box_bounds *out, size_t out_len);

void chupa_blood_halo_weather_particle_system_box_append(
    struct chupa_halo_weather_boxes *boxes, size_t boxes_len,
    float box_width,
    const struct chupa_halo_weather_plane *clip_planes,
    size_t clip_planes_len,
    const struct chupa_halo_weather_box_bounds *candidate,
    size_t candidate_len);

int32_t chupa_blood_halo_weather_particle_system_particle_visible_in_boxes(
    const struct chupa_halo_camera_point3 *position, size_t position_len,
    const struct chupa_halo_weather_plane *clip_planes,
    size_t clip_planes_len,
    const struct chupa_halo_weather_boxes *boxes, size_t boxes_len);

bool chupa_blood_halo_weather_particle_position_inside_polyhedron(
    const struct chupa_halo_camera_point3 *position, size_t position_len,
    const struct chupa_halo_weather_plane *planes, size_t planes_len);

void chupa_blood_halo_weather_particle_system_draw_params(
    const struct chupa_halo_weather_particle *particle, size_t particle_len,
    const struct chupa_halo_weather_particle_type_definition *definition,
    size_t definition_len, float box_width,
    const struct chupa_halo_camera_point3 *box_position,
    size_t box_position_len,
    const struct chupa_halo_camera_point3 *camera_position,
    size_t camera_position_len,
    const struct chupa_halo_camera_vector3 *camera_forward,
    size_t camera_forward_len,
    const struct chupa_halo_camera_vector3 *world_up, size_t world_up_len,
    struct chupa_halo_weather_render_particle *out, size_t out_len);

bool chupa_blood_halo_weather_polyhedra_visible(
    const struct chupa_halo_camera_point3 *camera_position,
    size_t camera_position_len, float maximum_distance,
    const struct chupa_halo_camera_point3 *center, size_t center_len,
    float radius);

void chupa_blood_halo_weather_visible_polyhedra_append(
    const struct chupa_halo_weather_visible_polyhedra *result,
    size_t result_len, int32_t index,
    struct chupa_halo_weather_visible_polyhedra *out, size_t out_len);

float chupa_blood_halo_weather_plane_distance_to_point(
    const struct chupa_halo_weather_plane *plane, size_t plane_len,
    const struct chupa_halo_camera_point3 *point, size_t point_len);

bool chupa_blood_halo_weather_particle_system_render_type_enabled(
    int16_t particle_count, bool port_stood_in);

#endif
