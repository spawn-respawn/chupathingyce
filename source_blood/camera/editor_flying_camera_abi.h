#ifndef CHUPA_HALO_EDITOR_FLYING_CAMERA_ABI_H
#define CHUPA_HALO_EDITOR_FLYING_CAMERA_ABI_H

#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"
#include "flying_camera_abi.h"

struct chupa_halo_editor_camera_focus {
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_euler2 angles;
};

struct chupa_halo_editor_camera_persisted {
    struct chupa_halo_flying_camera camera_data;
    uint8_t saved;
    uint8_t pad[3];
};

struct chupa_halo_editor_camera_state {
    float speed;
    int32_t unit_focus;
    struct chupa_halo_camera_point3 focus_position;
    struct chupa_halo_camera_euler2 focus_angles;
    struct chupa_halo_camera_vector3 unit_offset;
    struct chupa_halo_editor_camera_persisted persisted[2];
    uint32_t speed_step;
    uint8_t is_scripted;
    uint8_t use_roll;
    uint8_t initialized;
    uint8_t camera_attached;
    int16_t camera_mode;
    int16_t local_player_index;
    uint8_t last_scripted;
    uint8_t reset_all;
    uint8_t pad[2];
};

struct chupa_halo_editor_camera_new_input {
    uint8_t has_starting_location;
    uint8_t pad[3];
    struct chupa_halo_camera_point3 starting_position;
    float starting_facing;
};

struct chupa_halo_editor_render_camera {
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
};

struct chupa_halo_editor_camera_update_input {
    struct chupa_halo_editor_render_camera render;
    int32_t camera_info_unit_index;
    struct chupa_halo_camera_point3 camera_info_position;
    struct chupa_halo_camera_vector3 unit_velocity;
    uint8_t unit_focus_valid;
    uint8_t pad[3];
    struct chupa_halo_camera_point3 unit_focus_position;
};

struct chupa_halo_editor_camera_script_request {
    uint8_t active;
    uint8_t pad[3];
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 forward;
    struct chupa_halo_camera_vector3 up;
    float field_of_view;
    uint16_t transition_time;
    int32_t relative_object_index;
};

void chupa_blood_halo_editor_camera_new(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    int16_t local_player_index,
    const struct chupa_halo_editor_camera_new_input *input, size_t input_len,
    const struct chupa_halo_editor_render_camera *render, size_t render_len,
    const struct chupa_halo_camera_point3 *unit_focus_position,
    size_t unit_focus_position_len);
void chupa_blood_halo_editor_camera_get_focus(
    const struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_editor_camera_focus *focus, size_t focus_len);
void chupa_blood_halo_editor_camera_set_focus(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    const struct chupa_halo_editor_camera_focus *focus, size_t focus_len);
void chupa_blood_halo_editor_camera_move_to_point(
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    const struct chupa_halo_camera_point3 *point, size_t point_len);
void chupa_blood_halo_editor_camera_set_position(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    const struct chupa_halo_camera_point3 *point, size_t point_len,
    const struct chupa_halo_camera_euler2 *angles, size_t angles_len);
void chupa_blood_halo_editor_camera_set_position_and_roll(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    const struct chupa_halo_camera_point3 *point, size_t point_len,
    const struct chupa_halo_camera_euler3 *angles, size_t angles_len);
void chupa_blood_halo_editor_camera_set_unit_focus(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    int32_t unit_index,
    const struct chupa_halo_camera_point3 *unit_position,
    size_t unit_position_len);
void chupa_blood_halo_editor_camera_bump_speed(
    struct chupa_halo_editor_camera_state *state, size_t state_len);
uint8_t chupa_blood_halo_editor_camera_use_roll(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    uint8_t new_use_roll);
int32_t chupa_blood_halo_editor_camera_get_speed(
    const struct chupa_halo_editor_camera_state *state, size_t state_len);
int32_t chupa_blood_halo_editor_camera_get_unit_focus(
    const struct chupa_halo_editor_camera_state *state, size_t state_len);
int16_t chupa_blood_halo_editor_camera_get_mode(
    const struct chupa_halo_editor_camera_state *state, size_t state_len);
uint8_t chupa_blood_halo_editor_camera_get_scripted(
    const struct chupa_halo_editor_camera_state *state, size_t state_len);
float chupa_blood_halo_editor_camera_get_field_of_view(
    const struct chupa_halo_editor_camera_state *state, size_t state_len);
void chupa_blood_halo_editor_camera_set_mode(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len, int16_t mode,
    const struct chupa_halo_editor_render_camera *render, size_t render_len,
    const struct chupa_halo_camera_point3 *unit_focus_position,
    size_t unit_focus_position_len);
uint8_t chupa_blood_halo_editor_camera_update(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len,
    const struct chupa_halo_flying_camera_action *controls, size_t controls_len,
    const struct chupa_halo_editor_camera_update_input *input, size_t input_len,
    struct chupa_halo_camera_command *result, size_t result_len,
    struct chupa_halo_flying_camera *attached_camera,
    size_t attached_camera_len);
void chupa_blood_halo_editor_camera_set_scripted(
    struct chupa_halo_editor_camera_state *state, size_t state_len,
    struct chupa_halo_flying_camera *camera, size_t camera_len, uint8_t scripted,
    const struct chupa_halo_editor_render_camera *render, size_t render_len,
    uint8_t unit_focus_valid,
    const struct chupa_halo_camera_point3 *unit_focus_position,
    size_t unit_focus_position_len,
    struct chupa_halo_editor_camera_script_request *request, size_t request_len);

#endif
