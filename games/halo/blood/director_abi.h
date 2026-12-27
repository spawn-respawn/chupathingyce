#ifndef CHUPA_HALO_DIRECTOR_ABI_H
#define CHUPA_HALO_DIRECTOR_ABI_H

#include <stddef.h>
#include <stdint.h>

#include "static_camera_abi.h"

struct chupa_halo_director_variable_instance {
    float value;
    float velocity;
    float delta;
};

struct chupa_halo_director_state {
    int16_t camera_mode_index;
    uint8_t pad2[2];
    float camera_change_pause;
    int32_t camera_proc;
    int32_t bored_time;
    uint8_t bored;
    uint8_t inhibited_facing;
    uint8_t inhibited_input;
    uint8_t pad53;
    int16_t seat_state;
    int16_t perspective;
    struct chupa_halo_camera_extended_command command;
    uint8_t debug_controls;
    uint8_t pad_c1[3];
    float debug_input_scale;
    struct chupa_halo_director_variable_instance debug_variables[4];
    int16_t game_mode;
    uint8_t initialize_camera;
    uint8_t pad;
};

struct chupa_halo_director_perspective_input {
    int32_t unit_index;
    uint8_t has_parent_object;
    uint8_t parent_is_unit;
    uint8_t seat_third_person_camera;
    uint8_t seat_third_person_on_enter;
    uint8_t entering_seat;
    uint8_t exiting_seat;
    uint8_t mcc_weapon_following;
    uint8_t stubbs_mode_active;
    uint8_t stubbs_camera_following;
    uint8_t stubbs_perspective_set;
    uint8_t pad[1];
    int16_t stubbs_perspective;
    uint8_t pad2[2];
};

struct chupa_halo_director_perspective_result {
    uint8_t following;
    uint8_t pad;
    int16_t perspective;
};

struct chupa_halo_director_control {
    int16_t local_player_index;
    uint8_t active;
    uint8_t pad3;
    float seconds_elapsed;
    struct chupa_halo_camera_euler3 facing_delta;
    struct chupa_halo_camera_vector3 position_delta;
    float wheel_delta;
};

struct chupa_halo_director_debug_input {
    int16_t local_player_index;
    uint8_t pad[2];
    float throttle_i;
    float throttle_j;
    float facing_yaw;
    float facing_pitch;
    uint32_t control_flags;
    float wheel_delta;
};

void chupa_blood_halo_director_state_empty(struct chupa_halo_director_state *out,
                                           size_t out_len);
void chupa_blood_halo_director_inhibit_facing(
    struct chupa_halo_director_state *state, size_t state_len);
void chupa_blood_halo_director_inhibit_input(
    struct chupa_halo_director_state *state, size_t state_len);
uint8_t chupa_blood_halo_director_inhibited_facing(
    const struct chupa_halo_director_state *state, size_t state_len);
uint8_t chupa_blood_halo_director_inhibited_input(
    const struct chupa_halo_director_state *state, size_t state_len);
bool chupa_blood_halo_director_port_first_person(
    const struct chupa_halo_director_state *state, size_t state_len);
int16_t chupa_blood_halo_director_get_perspective(
    struct chupa_halo_director_state *state, size_t state_len);
void chupa_blood_halo_director_desired_perspective(
    const struct chupa_halo_director_perspective_input *input, size_t input_len,
    struct chupa_halo_director_perspective_result *out, size_t out_len);
void chupa_blood_halo_director_set_mode(
    struct chupa_halo_director_state *state, size_t state_len, int16_t mode);
void chupa_blood_halo_director_process_variables(
    struct chupa_halo_director_state *state, size_t state_len,
    uint32_t control_flags, float speed_delta, float dtime,
    uint8_t game_in_editor);
uint8_t chupa_blood_halo_director_debug_switch_key_ticks(
    uint8_t *ticks_state, size_t ticks_len, float *held_state, size_t held_len,
    uint32_t slot, float dtime, uint8_t down);

void chupa_blood_halo_director_set_camera(
    struct chupa_halo_director_state *state, size_t state_len,
    int32_t camera_proc, uint8_t interpolate);
uint8_t chupa_blood_halo_director_choose_game_perspective(
    struct chupa_halo_director_state *state, size_t state_len,
    uint8_t force, uint8_t following, int16_t perspective);
int16_t chupa_blood_halo_director_rotate_cameras(
    struct chupa_halo_director_state *state, size_t state_len,
    uint8_t script_record);
void chupa_blood_halo_director_apply_debug_input(
    struct chupa_halo_director_state *state, size_t state_len,
    const struct chupa_halo_director_debug_input *input, size_t input_len,
    float dtime, uint8_t game_in_editor,
    struct chupa_halo_director_control *control, size_t control_len);
void chupa_blood_halo_director_finalize_command(
    struct chupa_halo_director_state *state, size_t state_len,
    const struct chupa_halo_camera_extended_command *command, size_t command_len,
    float time_delta_sec,
    struct chupa_halo_camera_extended_command *out, size_t out_len);
void chupa_blood_halo_director_reset_for_new_map(
    struct chupa_halo_director_state *state, size_t state_len,
    uint8_t game_in_editor);

#endif
