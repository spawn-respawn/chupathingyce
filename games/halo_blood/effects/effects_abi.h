#ifndef CHUPA_HALO_EFFECTS_ABI_H
#define CHUPA_HALO_EFFECTS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../camera/static_camera_abi.h"

/* C layout mirrors for the Blood effect policy structures. */

struct chupa_halo_effect_location {
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
};

struct chupa_halo_effect_rgb_color {
    float red;
    float green;
    float blue;
};

struct chupa_halo_effect_argb_color {
    float alpha;
    float red;
    float green;
    float blue;
};

struct chupa_halo_effect_datum {
    int16_t identifier;
    uint16_t flags;
    int32_t definition_index;
    int16_t scale_a_function_index;
    int16_t scale_b_function_index;
    int16_t change_color_index;
    int16_t unused0e;
    struct chupa_halo_effect_location location;
    struct chupa_halo_effect_rgb_color color;
    struct chupa_halo_camera_vector3 velocity;
    int32_t object_index;
    int32_t owner_object_index;
    float scale_a;
    float scale_b;
    int16_t local_player_index;
    int16_t event_index;
    float event_time;
    float event_duration;
    float last_event_fraction;
    int32_t location_datum_indices[32];
    uint8_t particle_counts[32];
};

struct chupa_halo_effect_definition {
    int32_t flags;
    int16_t loop_start_index;
    int16_t loop_stop_index;
    float runtime_danger_radius;
    int32_t location_count;
    int32_t event_count;
};

struct chupa_halo_effect_event_definition {
    int32_t flags;
    float skip_fraction;
    float delay_lower_bound;
    float delay_upper_bound;
    float duration_lower_bound;
    float duration_upper_bound;
    int32_t parts_count;
    int32_t particles_count;
};

struct chupa_halo_effect_part_definition {
    int16_t environment;
    int16_t disposition;
    int16_t location_index;
    uint16_t flags;
    uint32_t runtime_base_class_tag;
    int32_t reference_index;
    float velocity_lower_bound;
    float velocity_upper_bound;
    float velocity_cone_angle;
    float angular_velocity_lower_bound;
    float angular_velocity_upper_bound;
    float radius_modifier_lower_bound;
    float radius_modifier_upper_bound;
    uint32_t scale_a_flags;
    uint32_t scale_b_flags;
};

struct chupa_halo_effect_particles_definition {
    int16_t environment;
    int16_t disposition;
    int16_t camera_mode;
    int16_t location_index;
    struct chupa_halo_camera_euler2 direction;
    struct chupa_halo_camera_vector3 offset;
    struct chupa_halo_camera_vector3 runtime_direction;
    int32_t particle_index;
    uint32_t flags;
    int16_t distribution_function;
    int16_t count_lower_bound;
    int16_t count_upper_bound;
    float distribution_radius_lower_bound;
    float distribution_radius_upper_bound;
    float velocity_lower_bound;
    float velocity_upper_bound;
    float velocity_cone_angle;
    float angular_velocity_lower_bound;
    float angular_velocity_upper_bound;
    float radius_lower_bound;
    float radius_upper_bound;
    struct chupa_halo_effect_argb_color tint_lower_bound;
    struct chupa_halo_effect_argb_color tint_upper_bound;
    uint32_t scale_a_flags;
    uint32_t scale_b_flags;
};

/* C pool record and tag-block layouts private to games/halo/effects/effects.c.
 * The adapter and the differential harness share these definitions so both
 * operate on the reference's fixed data-array records. */
struct effect_datum_header {
    int16_t identifier;
    uint16_t flags;
};

struct effect_vector_field {
    void *user_data;
    void (*translational_function)(struct chupa_halo_camera_vector3 *velocity,
        const struct chupa_halo_camera_point3 *position, void *user_data);
    void (*angular_function)(struct chupa_halo_camera_vector3 *velocity,
        const struct chupa_halo_camera_point3 *position, void *user_data);
};

struct effect_datum {
    struct effect_datum_header header;
    int32_t definition_index;
    int16_t scale_a_function_index;
    int16_t scale_b_function_index;
    int16_t change_color_index;
    int16_t unused0e;
    struct chupa_halo_effect_location location;
    struct chupa_halo_effect_rgb_color color;
    struct chupa_halo_camera_vector3 velocity;
    struct effect_vector_field impulse_field;
    int32_t object_index;
    int32_t owner_object_index;
    float scale_a;
    float scale_b;
    int16_t local_player_index;
    int16_t event_index;
    float event_time;
    float event_duration;
    float last_event_fraction;
    int32_t location_datum_indices[32];
    uint8_t particle_counts[32];
};

struct effect_location_datum {
    int16_t identifier;
    int16_t node_designator;
    int32_t next_instance_location_index;
    struct chupa_halo_camera_matrix4x3 matrix;
};

struct effect_marker_list {
    int16_t node_index;
    const struct chupa_halo_camera_matrix4x3 *node_matrix;
    int16_t count;
    const char **names;
    const struct chupa_halo_camera_point3 *points;
    const struct chupa_halo_camera_vector3 *forwards;
};

/* C tag-block layouts private to effects.c, replicated for conversion. */
struct chupa_halo_effect_location_definition {
    char marker_name[32];
};

struct chupa_halo_effect_tag_reference {
    uint32_t group_tag;
    uint32_t name;
    int32_t name_length;
    int32_t index;
};

struct chupa_halo_effect_particles_tag_definition {
    int16_t environment;
    int16_t disposition;
    int16_t camera_mode;
    int16_t unused006;
    int16_t location_index;
    int16_t unused00a;
    struct chupa_halo_camera_euler2 direction;
    struct chupa_halo_camera_vector3 offset;
    struct chupa_halo_camera_vector3 runtime_direction;
    int32_t unused02c[10];
    struct chupa_halo_effect_tag_reference particle;
    uint32_t flags;
    int16_t distribution_function;
    int16_t unused06a;
    int16_t count_lower_bound;
    int16_t count_upper_bound;
    float distribution_radius_lower_bound;
    float distribution_radius_upper_bound;
    int32_t unused078[3];
    float velocity_lower_bound;
    float velocity_upper_bound;
    float velocity_cone_angle;
    float angular_velocity_lower_bound;
    float angular_velocity_upper_bound;
    int32_t unused098[2];
    float radius_lower_bound;
    float radius_upper_bound;
    int32_t unused0a8[2];
    struct chupa_halo_effect_argb_color tint_lower_bound;
    struct chupa_halo_effect_argb_color tint_upper_bound;
    int32_t unused0d0[4];
    uint32_t scale_a_flags;
    uint32_t scale_b_flags;
};

struct chupa_halo_effect_velocity_draw {
    struct chupa_halo_camera_vector3 direction;
    struct chupa_halo_camera_vector3 velocity;
    float magnitude;
    float angle;
    uint8_t needs_axis;
    uint8_t pad[3];
};

struct chupa_halo_effect_angular_draw {
    float magnitude;
    uint8_t needs_axis;
    uint8_t pad[3];
};

struct chupa_halo_effect_clock_step {
    uint8_t event_completed;
    uint8_t pad[3];
    float dt;
};

struct chupa_halo_effect_delete_plan {
    int32_t location_count;
    int32_t location_indices[32];
};

struct chupa_halo_effect_allocate_plan {
    uint8_t allowed;
    uint8_t must_evict_non_deterministic;
    uint8_t pad0[2];
    int32_t rejection;
    uint16_t initial_flags;
    uint16_t pad1;
};

struct chupa_halo_effect_change_color_policy {
    int16_t change_color_index;
    uint8_t bad_index;
    uint8_t use_white_color;
};

struct chupa_halo_effect_location_build_plan {
    int32_t location_count;
    int32_t exceeded;
};

struct chupa_halo_effect_update_object_policy {
    int32_t action;
    uint16_t flags;
    uint16_t pad0;
};

struct chupa_halo_effect_information {
    int16_t effect_count;
    int16_t location_count;
    int16_t active_effect_count;
};

struct chupa_halo_effect_stop_result {
    uint8_t delete_effect;
    uint8_t event_set;
    int16_t event_index;
    uint8_t stopped;
    uint8_t stopping;
};

enum chupa_halo_effects_initialize_result {
    CHUPA_HALO_EFFECTS_INITIALIZE_SUCCESS = 0,
    CHUPA_HALO_EFFECTS_INITIALIZE_ERROR = 1,
};

enum chupa_halo_effects_lifecycle_action {
    CHUPA_HALO_EFFECTS_LIFECYCLE_MAKE_EFFECT_VALID = 1u << 0,
    CHUPA_HALO_EFFECTS_LIFECYCLE_MAKE_LOCATION_VALID = 1u << 1,
    CHUPA_HALO_EFFECTS_LIFECYCLE_INVALIDATE_EFFECT = 1u << 2,
    CHUPA_HALO_EFFECTS_LIFECYCLE_INVALIDATE_LOCATION = 1u << 3,
    CHUPA_HALO_EFFECTS_LIFECYCLE_CLEAR_EFFECT = 1u << 4,
    CHUPA_HALO_EFFECTS_LIFECYCLE_CLEAR_LOCATION = 1u << 5,
};

enum chupa_halo_effects_allocate_rejection {
    CHUPA_HALO_EFFECTS_ALLOCATE_REJECTION_NONE = 0,
    CHUPA_HALO_EFFECTS_ALLOCATE_REJECTION_EDITOR = 1,
    CHUPA_HALO_EFFECTS_ALLOCATE_REJECTION_DEFINITION_NONE = 2,
    CHUPA_HALO_EFFECTS_ALLOCATE_REJECTION_MUST_BE_DETERMINISTIC = 3,
    CHUPA_HALO_EFFECTS_ALLOCATE_REJECTION_NO_EVENTS = 4,
};

enum chupa_halo_effects_update_object_action {
    CHUPA_HALO_EFFECTS_UPDATE_OBJECT_NONE = 0,
    CHUPA_HALO_EFFECTS_UPDATE_OBJECT_DELETE = 1,
    CHUPA_HALO_EFFECTS_UPDATE_OBJECT_DELETE_INACTIVE = 2,
    CHUPA_HALO_EFFECTS_UPDATE_OBJECT_STOP = 3,
    CHUPA_HALO_EFFECTS_UPDATE_OBJECT_DELETE_STOPPED = 4,
    CHUPA_HALO_EFFECTS_UPDATE_OBJECT_RESTART = 5,
};

bool chupa_blood_halo_effect_flag_set(uint16_t flags, int16_t bit);
uint16_t chupa_blood_halo_effect_flag_update(uint16_t flags, int16_t bit,
                                             bool value);
float chupa_blood_halo_effect_scale(
    const struct chupa_halo_effect_datum *effect, size_t effect_len,
    float value, uint32_t scale_a_flags, uint32_t scale_b_flags,
    int16_t bit_index);
float chupa_blood_halo_effect_real_seed_random(
    uint32_t *seed, size_t seed_len);
float chupa_blood_halo_effect_real_seed_random_range(
    uint32_t *seed, size_t seed_len, float lower, float upper);
float chupa_blood_halo_effect_real_random_range(
    uint32_t *seed, size_t seed_len,
    const struct chupa_halo_effect_datum *effect, size_t effect_len,
    float lower_bound, float upper_bound,
    uint32_t scale_a_flags, uint32_t scale_b_flags,
    int16_t first_bit_index);
void chupa_blood_halo_effect_random_translational_velocity_prepare(
    uint32_t *seed, size_t seed_len,
    const struct chupa_halo_effect_datum *effect, size_t effect_len,
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len,
    float lower_bound, float upper_bound, float cone_angle,
    uint32_t scale_a_flags, uint32_t scale_b_flags,
    struct chupa_halo_effect_velocity_draw *out, size_t out_len);
void chupa_blood_halo_effect_random_translational_velocity_finish(
    const struct chupa_halo_effect_velocity_draw *draw, size_t draw_len,
    const struct chupa_halo_camera_vector3 *axis, size_t axis_len,
    struct chupa_halo_effect_velocity_draw *out, size_t out_len);
void chupa_blood_halo_effect_random_angular_velocity_prepare(
    uint32_t *seed, size_t seed_len,
    const struct chupa_halo_effect_datum *effect, size_t effect_len,
    float lower_bound, float upper_bound,
    uint32_t scale_a_flags, uint32_t scale_b_flags,
    struct chupa_halo_effect_angular_draw *out, size_t out_len);
void chupa_blood_halo_effect_random_angular_velocity_finish(
    const struct chupa_halo_effect_angular_draw *draw, size_t draw_len,
    const struct chupa_halo_camera_vector3 *axis, size_t axis_len,
    struct chupa_halo_camera_vector3 *out, size_t out_len);
bool chupa_blood_halo_effect_allowed_by_environment(
    int16_t environment, bool underwater);
bool chupa_blood_halo_effect_part_allowed_by_disposition(
    bool nonviolent, int16_t disposition);
int32_t chupa_blood_halo_effect_particle_count_delta(
    uint8_t particle_total, int16_t distribution_function,
    float last_event_fraction, float event_fraction);
float chupa_blood_halo_effect_event_fraction(
    float event_time, float event_duration);
bool chupa_blood_halo_effect_environment_underwater_required(
    int16_t environment);
int16_t chupa_blood_halo_effect_location_node_designator(
    int16_t marker_node_index, bool first_person);
bool chupa_blood_halo_effect_location_is_first_person(int16_t designator);
int16_t chupa_blood_halo_effect_location_node_index(int16_t designator);
int16_t chupa_blood_halo_effect_marker_node_index(int16_t node_index);
bool chupa_blood_halo_effect_corpse_is_settled(
    bool dead, int32_t time_of_death, int32_t game_time);
uint16_t chupa_blood_halo_effect_apply_corpse_nonviolent(
    uint16_t flags, bool corpse_nonviolent, bool is_corpse);
void chupa_blood_halo_effect_change_color_policy(
    int32_t change_color_index, int32_t color_count,
    struct chupa_halo_effect_change_color_policy *out, size_t out_len);
int16_t chupa_blood_halo_effect_force_local_player(
    int16_t host_local_player_index, int16_t force_local_player_index);
bool chupa_blood_halo_effect_apply_visibility(
    struct chupa_halo_effect_datum *effect, size_t effect_len,
    bool visible);
void chupa_blood_halo_effect_allocate_plan(
    int32_t definition_index, int32_t definition_flags, int32_t event_count,
    bool can_be_deterministic, bool in_editor, bool port_harmless,
    struct chupa_halo_effect_allocate_plan *out, size_t out_len);
int32_t chupa_blood_halo_effects_initialize(
    bool effect_allocated, bool location_allocated);
uint32_t chupa_blood_halo_effects_initialize_for_new_map(void);
uint32_t chupa_blood_halo_effects_dispose_from_old_map(void);
uint32_t chupa_blood_halo_effects_dispose(
    bool effect_present, bool location_present);
void chupa_blood_halo_effects_delete_plan(
    int32_t definition_location_count,
    const int32_t *location_datum_indices,
    size_t location_datum_indices_len,
    struct chupa_halo_effect_delete_plan *out, size_t out_len);
void chupa_blood_halo_effects_location_build_plan(
    int32_t definition_location_count,
    struct chupa_halo_effect_location_build_plan *out, size_t out_len);
void chupa_blood_halo_effects_information(
    const uint16_t *effect_flags, size_t effect_flags_len,
    int16_t effect_count, int16_t location_count,
    struct chupa_halo_effect_information *out, size_t out_len);
bool chupa_blood_halo_effect_set_event(
    struct chupa_halo_effect_datum *effect, size_t effect_len,
    const struct chupa_halo_effect_event_definition *events, size_t events_len,
    int16_t event_index, uint32_t *seed, size_t seed_len);
int32_t chupa_blood_halo_effect_select_next_event(
    const struct chupa_halo_effect_datum *effect, size_t effect_len,
    const struct chupa_halo_effect_definition *definition, size_t definition_len,
    const struct chupa_halo_effect_event_definition *events, size_t events_len,
    uint32_t *seed, size_t seed_len);
void chupa_blood_halo_effect_stop(
    struct chupa_halo_effect_datum *effect, size_t effect_len,
    const struct chupa_halo_effect_definition *definition, size_t definition_len,
    const struct chupa_halo_effect_event_definition *events, size_t events_len,
    bool and_delete, uint32_t *seed, size_t seed_len,
    struct chupa_halo_effect_stop_result *out, size_t out_len);
int32_t chupa_blood_halo_effect_event_begin(
    struct chupa_halo_effect_datum *effect, size_t effect_len,
    const struct chupa_halo_effect_event_definition *event, size_t event_len,
    const struct chupa_halo_effect_particles_definition *particles,
    size_t particles_len, int32_t local_player_count,
    uint32_t *event_seed, size_t event_seed_len,
    uint32_t *local_seed, size_t local_seed_len);
void chupa_blood_halo_effect_update_advance_time(
    struct chupa_halo_effect_datum *effect, size_t effect_len, float dt,
    struct chupa_halo_effect_clock_step *out, size_t out_len);
void chupa_blood_halo_effect_update_object_policy(
    const struct chupa_halo_effect_datum *effect, size_t effect_len,
    const struct chupa_halo_effect_definition *definition, size_t definition_len,
    bool object_present, bool scale_a_valid,
    struct chupa_halo_effect_update_object_policy *out, size_t out_len);
bool chupa_blood_halo_effect_first_person_start_applies(
    int32_t effect_object_index, int32_t object_index);
bool chupa_blood_halo_effect_first_person_stop_matches(
    int16_t effect_local_player_index, int16_t local_player_index);
bool chupa_blood_halo_effect_reconnect_applies(int32_t object_index);
bool chupa_blood_halo_effect_dangerous_near_unit(
    const struct chupa_halo_effect_definition *definition, size_t definition_len,
    const struct chupa_halo_camera_point3 *unit_center, size_t unit_center_len,
    float unit_radius,
    const struct chupa_halo_camera_point3 *point, size_t point_len);
bool chupa_blood_halo_effect_dangerous_active(
    uint16_t flags, float runtime_danger_radius);
bool chupa_blood_halo_effect_location_camera_accepts(
    int16_t local_player_index, int32_t local_player_count,
    int16_t node_designator, int16_t camera_mode);
void chupa_blood_halo_effect_impulse_color(
    bool has_color,
    const struct chupa_halo_effect_rgb_color *color, size_t color_len,
    struct chupa_halo_effect_rgb_color *out, size_t out_len);

#endif
