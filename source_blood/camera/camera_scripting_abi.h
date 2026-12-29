#ifndef CHUPA_HALO_CAMERA_SCRIPTING_ABI_H
#define CHUPA_HALO_CAMERA_SCRIPTING_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"
#include "first_person_camera_abi.h"
#include "dead_camera_abi.h"
#include "director_abi.h"

struct chupa_halo_scripted_camera_globals {
    uint8_t enabled;
    uint8_t first_update;
    int16_t mode;
    int16_t camera_point_index;
    uint8_t pad06[2];
    float timer;
    struct chupa_halo_camera_point3 point;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    float field_of_view;
    int32_t relative_object_index;
    int32_t animation_graph_index;
    int16_t animation_index;
};

struct chupa_halo_scripted_camera_ticks {
    float timer;
    int32_t counted_to;
};

struct chupa_halo_scripted_camera_control {
    int32_t unknown0;
    float seconds_elapsed;
};

struct chupa_halo_scripted_camera_update_input {
    float speed;
    uint8_t paused;
    uint8_t relative_object_valid;
    uint8_t relative_object_is_unit;
    uint8_t interpolation_enabled;
    struct chupa_halo_camera_point3 relative_object_position;
    uint8_t dead_unit_found;
    uint8_t pad_d[3];
    struct chupa_halo_camera_point3 dead_unit_bounding_sphere_center;
};

void chupa_blood_halo_scripted_camera_enable(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    uint8_t enabled, uint8_t game_time_initialized, int32_t game_time);
bool chupa_blood_halo_scripted_camera_set_animation_match(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int32_t graph_index, uint8_t graph_single_node, uint8_t animation_found,
    int16_t animation_index, int32_t animation_frame_count,
    uint8_t game_time_initialized, int32_t game_time);
bool chupa_blood_halo_scripted_camera_set_first_person(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    int32_t unit_index);
bool chupa_blood_halo_scripted_camera_set_dead(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    int32_t unit_index);
bool chupa_blood_halo_scripted_camera_object_is_first_person_camera(
    const struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    int32_t object_index);
void chupa_blood_halo_scripted_camera_set_point(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int16_t camera_point_index, uint16_t transition_time,
    int32_t relative_object_index,
    const struct chupa_halo_camera_point3 *point, size_t point_len,
    const struct chupa_halo_camera_euler3 *orientation, size_t orientation_len,
    float point_field_of_view, uint8_t opensauce_clamp,
    uint8_t game_time_initialized, int32_t game_time);
void chupa_blood_halo_scripted_camera_set_point_absolute(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int16_t camera_point_index, uint16_t transition_time,
    const struct chupa_halo_camera_point3 *point, size_t point_len,
    const struct chupa_halo_camera_euler3 *orientation, size_t orientation_len,
    float point_field_of_view, uint8_t opensauce_clamp,
    uint8_t game_time_initialized, int32_t game_time);
void chupa_blood_halo_scripted_camera_set_point_relative(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    const struct chupa_halo_camera_point3 *point, size_t point_len,
    const struct chupa_halo_camera_vector3 *forward, size_t forward_len,
    const struct chupa_halo_camera_vector3 *up, size_t up_len,
    float field_of_view, uint16_t transition_time,
    int32_t relative_object_index, uint8_t game_time_initialized,
    int32_t game_time);
int16_t chupa_blood_halo_scripted_camera_time(
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int32_t now_tick);
uint8_t chupa_blood_halo_scripted_camera_control_cut_code(
    uint8_t scripted, uint8_t was_scripted, uint8_t enabled, float timer);
uint8_t chupa_blood_halo_scripted_camera_set_from_script_cut(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int16_t camera_point_index, uint16_t transition_time,
    int32_t relative_object_index,
    const struct chupa_halo_camera_point3 *point, size_t point_len,
    const struct chupa_halo_camera_euler3 *orientation, size_t orientation_len,
    float point_field_of_view, uint8_t opensauce_clamp,
    uint8_t game_time_initialized, int32_t game_time);
uint8_t chupa_blood_halo_scripted_camera_set_absolute_from_script_cut(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int16_t camera_point_index, uint16_t transition_time,
    const struct chupa_halo_camera_point3 *point, size_t point_len,
    const struct chupa_halo_camera_euler3 *orientation, size_t orientation_len,
    float point_field_of_view, uint8_t opensauce_clamp,
    uint8_t game_time_initialized, int32_t game_time);
uint8_t chupa_blood_halo_scripted_camera_set_animation_from_script_cut(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int32_t graph_index, uint8_t graph_single_node, uint8_t animation_found,
    int16_t animation_index, int32_t animation_frame_count,
    uint8_t game_time_initialized, int32_t game_time);
uint8_t chupa_blood_halo_scripted_camera_set_first_person_from_script_cut(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    int32_t unit_index);
void chupa_blood_halo_scripted_camera_update(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    struct chupa_halo_dead_camera *camera, size_t camera_len,
    const struct chupa_halo_scripted_camera_control *controls, size_t controls_len,
    const struct chupa_halo_scripted_camera_update_input *input, size_t input_len,
    const struct chupa_halo_camera_matrix4x3 *animation_frames,
    size_t animation_frames_len,
    const struct chupa_halo_first_person_unit_data *first_person_data,
    size_t first_person_data_len,
    const struct chupa_halo_dead_camera_new_input *dead_new_input,
    size_t dead_new_input_len,
    const struct chupa_halo_dead_camera_update_input *dead_update_input,
    size_t dead_update_input_len,
    const struct chupa_halo_dead_camera_player *dead_players, size_t players_len,
    struct chupa_halo_camera_random *dead_rng, size_t dead_rng_len,
    struct chupa_halo_camera_extended_command *result, size_t result_len);

struct chupa_halo_scripted_camera_globals;
bool chupa_blood_halo_scripted_camera_name_equal(
    const uint8_t *candidate, size_t candidate_len,
    const uint8_t *target, size_t target_len);
int32_t chupa_blood_halo_scripted_camera_find_animation(
    int32_t animation_count, const uint8_t *names_flat, size_t names_flat_len,
    uint64_t name_stride, const uint8_t *target, size_t target_len);
bool chupa_blood_halo_scripted_camera_set_animation_by_name(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int32_t animation_graph_index, int32_t graph_node_count,
    const uint8_t *names_flat, size_t names_flat_len, uint64_t name_stride,
    const uint8_t *animation_name, size_t animation_name_len,
    const int32_t *frame_counts, size_t frame_counts_len,
    uint8_t game_time_initialized, int32_t game_time);

uint8_t chupa_blood_halo_scripted_camera_control_from_script(
    struct chupa_halo_director_state *director_state, size_t director_state_len,
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    uint8_t scripted, uint8_t following, int16_t perspective,
    uint8_t game_time_initialized, int32_t game_time);

struct chupa_halo_scripted_camera_animation_plan {
    int32_t frame_index;
    int32_t next_frame_index;
    uint8_t next_needed;
    uint8_t pad[3];
};

struct chupa_halo_scripted_camera_host_update {
    float speed;
    uint8_t paused;
    uint8_t point_object_valid;
    uint8_t interpolation_enabled;
    uint8_t pad_a;
    struct chupa_halo_camera_point3 point_object_position;
    int32_t animation_frame_count;
    uint8_t animation_next_valid;
    uint8_t pad_b[3];
    struct chupa_halo_camera_matrix4x3 animation_current;
    struct chupa_halo_camera_matrix4x3 animation_next;
    uint8_t first_person_valid;
    uint8_t pad_c[3];
    struct chupa_halo_camera_command first_person_command;
    uint8_t dead_unit_valid;
    uint8_t pad_d[3];
    struct chupa_halo_camera_extended_command dead_command;
};

void chupa_blood_halo_scripted_camera_animation_plan(
    float timer, int32_t frame_count,
    struct chupa_halo_scripted_camera_animation_plan *out, size_t out_len);

void chupa_blood_halo_scripted_camera_update_resolved(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    const struct chupa_halo_scripted_camera_control *controls, size_t controls_len,
    const struct chupa_halo_scripted_camera_host_update *input, size_t input_len,
    struct chupa_halo_camera_extended_command *result, size_t result_len);

uint8_t chupa_blood_halo_scripted_camera_set_animation_by_name_from_script_cut(
    struct chupa_halo_scripted_camera_globals *state, size_t state_len,
    struct chupa_halo_scripted_camera_ticks *ticks, size_t ticks_len,
    int32_t animation_graph_index, int32_t graph_node_count,
    const uint8_t *names_flat, size_t names_flat_len, uint64_t name_stride,
    const uint8_t *animation_name, size_t animation_name_len,
    const int32_t *frame_counts, size_t frame_counts_len,
    uint8_t game_time_initialized, int32_t game_time);

int16_t chupa_blood_halo_scripted_camera_next_camera_point(
    const struct chupa_halo_scripted_camera_globals *state, size_t state_len);

int32_t chupa_blood_halo_scripted_camera_object_relative_to(
    const struct chupa_halo_scripted_camera_globals *state, size_t state_len);

#endif
