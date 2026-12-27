#ifndef CHUPA_HALO_SOUND_MANAGER_ABI_H
#define CHUPA_HALO_SOUND_MANAGER_ABI_H

#include "sound_classes_abi.h"
#include "sound_definitions_abi.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    CHUPA_HALO_SOUND_MANAGER_MAXIMUM_SOUND_CHANNELS = 256,
    CHUPA_HALO_SOUND_MANAGER_MAXIMUM_SOUND_CALLBACK_DATA = 0x30,
    CHUPA_HALO_SOUND_MANAGER_MAXIMUM_NUMBER_OF_LOCAL_PLAYERS = 4,
};

/* Mirrors struct sound_source in games/halo/sound/sound_manager.c. */
struct chupa_halo_sound_manager_point3 {
    float x;
    float y;
    float z;
};

struct chupa_halo_sound_manager_vector3 {
    float i;
    float j;
    float k;
};

struct chupa_halo_sound_manager_game_location {
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
};

struct chupa_halo_sound_manager_location {
    struct chupa_halo_sound_manager_point3 position;
    struct chupa_halo_sound_manager_vector3 forward;
    struct chupa_halo_sound_manager_vector3 translational_velocity;
    struct chupa_halo_sound_manager_game_location game_location;
};

struct chupa_halo_sound_manager_source {
    int16_t spatialization_mode;
    int16_t pad_2;
    float scale;
    float gain;
    struct chupa_halo_sound_manager_location location;
    float obstruction;
    float occlusion;
};

/* Policy view of a listener; only valid/underwater and the position are read
 * by the manager update policy. */
struct chupa_halo_sound_manager_listener {
    uint8_t valid;
    uint8_t underwater;
    uint8_t pad_2[2];
    struct chupa_halo_sound_manager_point3 position;
    struct chupa_halo_sound_manager_vector3 forward;
    struct chupa_halo_sound_manager_vector3 up;
    struct chupa_halo_sound_manager_vector3 velocity;
};

/* Mirrors SndManagerGlobalsState in sound_manager.blood. */
struct chupa_halo_sound_manager_state {
    uint8_t initialized;
    uint8_t enabled;
    uint8_t paused;
    uint8_t idling;
    int32_t game_time_when_no_scripted_dialog_will_be_playing;
    int32_t render_time;
    float ticks_elapsed;
    uint8_t flip_flop;
    uint8_t pad_15[3];
    float nondialog_gain;
    int16_t channel_count;
    int16_t pad_176;
};

struct chupa_halo_sound_manager_definition {
    uint32_t flags;
    int16_t sound_class;
    int16_t sample_rate;
    int16_t encoding;
    int16_t compression;
    float random_pitch_lower;
    float random_pitch_upper;
    float inner_cone_angle;
    float outer_cone_angle;
    float outer_cone_gain;
    float gain_modifier;
    float maximum_bend_per_second;
    float zero_skip_fraction_modifier;
    float zero_gain_modifier;
    float zero_pitch_modifier;
    float one_skip_fraction_modifier;
    float one_gain_modifier;
    float one_pitch_modifier;
    int32_t promotion_sound_index;
    int16_t promotion_count;
    int32_t longest_permutation_length;
    int32_t promotion_counter;
    int32_t promotion_time;
    int32_t scripting_time;
    int32_t scripting_sound_index;
    float skip_fraction;
    float minimum_distance;
    float maximum_distance;
};

struct chupa_halo_sound_manager_sound_class_policy {
    int16_t maximum_number_per_definition;
    int16_t maximum_number_per_object;
    int32_t preemption_time;
    uint8_t speech;
    uint8_t pad_9;
    int16_t priority;
    int16_t cache_miss_mode;
};

struct chupa_halo_sound_manager_playable_input {
    int32_t pitch_range_count;
    int32_t first_pitch_range_permutation_count;
    uint8_t sound_class_disabled;
    uint8_t pad[3];
};

struct chupa_halo_sound_manager_promotion_state {
    int16_t promotion_count;
    int16_t pad2;
    int32_t promotion_sound_index;
    int32_t longest_permutation_length;
    int32_t promotion_counter;
    int32_t promotion_time;
};

struct chupa_halo_sound_manager_fade_state {
    float interpolation_start;
    float interpolation_end;
    int32_t start_time;
    int32_t stop_time;
    int16_t mode;
    int16_t pad;
};

struct chupa_halo_sound_manager_channel_datum {
    int32_t sound_index;
    int16_t type_flags;
    int16_t pad_6;
    float estimated_tick_time;
    float pitch;
    uint64_t playing_permutation;
    uint64_t queued_permutation;
};

struct chupa_halo_sound_manager_sound_snapshot {
    int16_t sound_type;
    int16_t pad_2;
    uint32_t flags;
    int16_t listener_index;
    int16_t pad_12;
    int32_t definition_index;
    int32_t source_identifier;
    struct chupa_halo_sound_manager_source source;
    int32_t start_time;
    float pitch;
    int16_t playing_channel_index;
    int16_t pitch_range_index;
    int16_t permutation_index;
    int16_t loop_track_index;
    int16_t track_kind;
    int16_t pad_82;
    int16_t class_priority;
    int16_t pad_86;
};

struct chupa_halo_sound_manager_channel_summary {
    int16_t like_definition_count;
    int16_t like_definition_channels[16];
    int16_t maximum_instance_count;
    int16_t like_source_count;
    int16_t like_source_channels[16];
    int16_t maximum_source_instance_count;
};

struct chupa_halo_sound_manager_platform_channel_properties {
    float minimum_distance;
    float maximum_distance;
    float pitch;
    float gain;
    float cone_inside_angle;
    float cone_outside_angle;
    float cone_outside_gain;
    float reverb_attenuation;
};

struct chupa_halo_sound_manager_obstruction_context {
    int16_t source_cluster_index;
    int16_t camera_cluster_index;
    int32_t cluster_count;
    uint8_t encoded_sound_distance;
    uint8_t pvs_visible;
    uint8_t ray_obstructed;
    uint8_t pad;
};

struct chupa_halo_sound_manager_audible_result {
    int16_t listener_index;
    int16_t pad;
    float obstruction;
    float occlusion;
};

struct chupa_halo_sound_manager_audible_selection {
    int16_t listener_index;
    int16_t pad;
    float distance_squared;
    float obstruction;
    float occlusion;
    uint8_t needs_obstruction;
    uint8_t pad2[3];
};

struct chupa_halo_sound_manager_refresh_action {
    uint8_t stop_sound;
    uint8_t start_inaudible_fade_out;
    uint8_t start_audible_fade_in;
    uint8_t dialog_playing;
    uint8_t start_player_fade_out;
    uint8_t pad[3];
};

struct chupa_halo_sound_manager_forced_permutation {
    int16_t permutation_index;
    uint8_t forced;
    uint8_t pad;
};

struct chupa_halo_sound_manager_master_gain_input {
    int16_t sound_class;
    int16_t pad;
    float class_gain;
    float music_volume;
    float effects_volume;
    float mcc_campaign_gain_music;
    float mcc_campaign_gain_effects;
    float opensauce_music_gain;
    float opensauce_effects_gain;
    float nondialog_gain;
};

struct chupa_halo_sound_manager_impulse_properties_input {
    int16_t sound_class;
    int16_t pad;
    float zero_gain_modifier;
    float one_gain_modifier;
    float gain_modifier;
    float source_gain;
    float source_scale;
    float fade;
    float master_gain;
    float sound_pitch;
    float permutation_gain;
    float playback_rate;
    float minimum_distance;
    float maximum_distance;
    float inner_cone_angle;
    float outer_cone_angle;
    float outer_cone_gain;
    float reverb_attenuation;
};

struct chupa_halo_sound_manager_looping_properties_input {
    int16_t sound_class;
    int16_t pad;
    float master_gain;
    float track_gain;
    float gain_modifier;
    float zero_gain_modifier;
    float one_gain_modifier;
    float source_gain;
    float source_scale;
    float fade;
    float sound_pitch;
    float zero_pitch_modifier;
    float one_pitch_modifier;
    float channel_pitch;
    float natural_pitch;
    float maximum_bend_per_second;
    float permutation_gain;
    float playback_rate;
    float minimum_distance;
    float maximum_distance;
    float inner_cone_angle;
    float outer_cone_angle;
    float outer_cone_gain;
    float reverb_attenuation;
    uint8_t starting;
    uint8_t pad2[3];
};

struct chupa_halo_sound_manager_looping_properties_result {
    struct chupa_halo_sound_manager_platform_channel_properties properties;
    float pitch;
};

void chupa_blood_halo_sound_manager_state_empty(
    struct chupa_halo_sound_manager_state *out, size_t out_len);

void chupa_blood_halo_sound_manager_state_begin_initialize(
    struct chupa_halo_sound_manager_state *state, size_t state_len);

void chupa_blood_halo_sound_manager_state_set_initialized(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    bool initialized);

void chupa_blood_halo_sound_manager_state_set_enabled(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    bool enabled);

bool chupa_blood_halo_sound_manager_state_is_active(
    const struct chupa_halo_sound_manager_state *state, size_t state_len);

bool chupa_blood_halo_sound_manager_state_pause(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    bool paused);

void chupa_blood_halo_sound_manager_state_set_paused(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    bool paused);

void chupa_blood_halo_sound_manager_state_set_idling(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    bool idling);

void chupa_blood_halo_sound_manager_state_set_render_time(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    int32_t render_time);

void chupa_blood_halo_sound_manager_state_set_nondialog_gain(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    float gain);

void chupa_blood_halo_sound_manager_state_update_time(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    int32_t now);

void chupa_blood_halo_sound_manager_state_update_nondialog_gain(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    bool dialog_playing);

void chupa_blood_halo_sound_manager_state_clear_dialog_time(
    struct chupa_halo_sound_manager_state *state, size_t state_len);

int16_t chupa_blood_halo_sound_manager_state_dialog_update(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    int16_t sound_class, int32_t game_time,
    int32_t longest_permutation_length, int16_t spatialization_mode,
    bool loud_dialog_hack);

void chupa_blood_halo_sound_manager_state_flip_flop_toggle(
    struct chupa_halo_sound_manager_state *state, size_t state_len);

bool chupa_blood_halo_sound_manager_state_scripted_dialog_is_playing(
    const struct chupa_halo_sound_manager_state *state, size_t state_len,
    int32_t game_time);

int32_t chupa_blood_halo_sound_manager_channel_table_initialize(
    struct chupa_halo_sound_manager_state *state, size_t state_len,
    struct chupa_halo_sound_manager_channel_datum *channels,
    size_t channels_len, const int16_t *channel_type_flags,
    size_t channel_type_flags_len, const int16_t *virtual_channel_counts,
    size_t virtual_channel_counts_len);

bool chupa_blood_halo_sound_manager_valid_for_channel(
    int16_t compression, int16_t encoding, int16_t sample_rate,
    int16_t spatialization_mode, int16_t channel_type_flags,
    bool halo2_mode, bool mono_44k_enabled, bool stereo_3d_enabled);

float chupa_blood_halo_sound_manager_scale_value(
    float base, float lower_bound_modifier, float upper_bound_modifier,
    float scale);

float chupa_blood_halo_sound_manager_limit_pitch(
    float desired_pitch, float old_pitch, float maximum_bend);

int32_t chupa_blood_halo_sound_manager_travel_milliseconds(float distance);

bool chupa_blood_halo_sound_manager_travel_delayed(
    int32_t travel_milliseconds);

bool chupa_blood_halo_sound_manager_definition_is_playable(
    const struct chupa_halo_sound_manager_playable_input *input,
    size_t input_len);

int16_t chupa_blood_halo_sound_manager_definition_promote(
    const struct chupa_halo_sound_manager_promotion_state *state,
    size_t state_len, int32_t render_time,
    struct chupa_halo_sound_manager_promotion_state *out, size_t out_len);

void chupa_blood_halo_sound_manager_fade_window(
    float seconds, int32_t render_time, int32_t *out, size_t out_len);

float chupa_blood_halo_sound_manager_fade_calculate(
    const struct chupa_halo_sound_manager_fade_state *state,
    size_t state_len, int32_t render_time, float fade_exponent,
    struct chupa_halo_sound_manager_fade_state *out, size_t out_len);

void chupa_blood_halo_sound_manager_fade_start_in(
    const struct chupa_halo_sound_manager_fade_state *state,
    size_t state_len, int16_t mode, int32_t start_time, int32_t stop_time,
    int32_t render_time, float fade_exponent,
    struct chupa_halo_sound_manager_fade_state *out, size_t out_len);

void chupa_blood_halo_sound_manager_fade_start_out(
    const struct chupa_halo_sound_manager_fade_state *state,
    size_t state_len, int16_t mode, int32_t start_time, int32_t stop_time,
    int32_t render_time, float fade_exponent,
    struct chupa_halo_sound_manager_fade_state *out, size_t out_len);

bool chupa_blood_halo_sound_manager_sound_class_is_scripted_dialog(
    int16_t sound_class);

float chupa_blood_halo_sound_manager_master_gain(
    const struct chupa_halo_sound_manager_master_gain_input *input,
    size_t input_len);

float chupa_blood_halo_sound_manager_source_distance_squared(
    const struct chupa_halo_sound_manager_source *source, size_t source_len,
    const struct chupa_halo_sound_manager_point3 *listener_position,
    size_t listener_position_len);

float chupa_blood_halo_sound_manager_source_distance(
    const struct chupa_halo_sound_manager_source *source, size_t source_len,
    const struct chupa_halo_sound_manager_point3 *listener_position,
    size_t listener_position_len);

void chupa_blood_halo_sound_manager_source_audible_select(
    const struct chupa_halo_sound_manager_source *source, size_t source_len,
    float maximum_distance,
    const struct chupa_halo_sound_manager_listener *listeners,
    size_t listeners_len,
    struct chupa_halo_sound_manager_audible_selection *out,
    size_t out_len);

bool chupa_blood_halo_sound_manager_source_audible_occlusion_blocks(
    float occlusion);

bool chupa_blood_halo_sound_manager_sound_preempts(
    int16_t challenger_priority, int16_t champion_priority,
    float challenger_distance_squared, float champion_distance_squared);

int16_t chupa_blood_halo_sound_manager_find_best_channel(
    const struct chupa_halo_sound_manager_definition *definition,
    size_t definition_len, int16_t spatialization_mode,
    float sound_distance_squared, int16_t challenger_class_priority,
    bool halo2_mode, bool mono_44k_enabled, bool stereo_3d_enabled,
    const struct chupa_halo_sound_manager_channel_datum *channels,
    size_t channels_len,
    const struct chupa_halo_sound_manager_sound_snapshot *sounds,
    size_t sounds_len,
    const struct chupa_halo_sound_manager_point3 *listener_positions,
    size_t listener_positions_len);

int16_t chupa_blood_halo_sound_manager_find_like_channel(
    float sound_distance_squared, const int16_t *candidate_channel_indices,
    size_t candidate_channel_indices_len,
    const struct chupa_halo_sound_manager_channel_datum *channels,
    size_t channels_len,
    const struct chupa_halo_sound_manager_sound_snapshot *sounds,
    size_t sounds_len, int32_t render_time, int32_t preemption_time,
    const struct chupa_halo_sound_manager_point3 *listener_positions,
    size_t listener_positions_len, bool oldest_first);

void chupa_blood_halo_sound_manager_channel_summary_build(
    int32_t sound_index, int32_t definition_index, int32_t source_identifier,
    int16_t spatialization_mode,
    const struct chupa_halo_sound_manager_definition *definition,
    size_t definition_len,
    const struct chupa_halo_sound_manager_sound_class_policy *sound_class,
    size_t sound_class_len, bool halo2_mode, bool mono_44k_enabled,
    bool stereo_3d_enabled,
    const struct chupa_halo_sound_manager_channel_datum *channels,
    size_t channels_len,
    const struct chupa_halo_sound_manager_sound_snapshot *sounds,
    size_t sounds_len,
    struct chupa_halo_sound_manager_channel_summary *out, size_t out_len);

struct chupa_halo_sound_manager_voice_range {
    struct chupa_halo_sound_pitch_range_policy policy;
    uint32_t first_permutation;
};

struct chupa_halo_sound_manager_loop_tracks {
    int16_t component_sound_count;
    int32_t primary_sound_indices[4];
};

/* Trusted manager tables, not salted datum IDs. Free voices have definition_index
 * -1. Active voices reference valid definition/class and flattened range slots.
 * Submit surviving reservations before the next pass. */
void chupa_blood_halo_sound_manager_prioritize(uint64_t platform, int32_t render_time,
    struct chupa_halo_sound_manager_channel_datum *channels, size_t channel_count,
    struct chupa_halo_sound_manager_sound_snapshot *sounds, size_t sound_count,
    struct chupa_halo_sound_manager_definition *definitions, size_t definition_count,
    const struct chupa_halo_sound_class_definition *classes, size_t class_count,
    struct chupa_halo_sound_manager_loop_tracks *loops, size_t loop_count,
    struct chupa_halo_sound_manager_voice_range *ranges, size_t range_count,
    const uint64_t *permutations, size_t permutation_count,
    const struct chupa_halo_sound_manager_point3 *positions, size_t listener_count,
    bool halo2, bool mono44, bool stereo3d, bool oldest);

struct sound_permutation;

/* Borrowed from the selected audio backend for one call. Permutations are
 * opaque pointer handles; the manager owns one cache reference per full slot. */
struct chupa_halo_sound_playback_platform {
    void (*queue_sound_to_channel)(int16_t index, struct sound_permutation *permutation);
    void (*stop_channel)(int16_t index);
    int16_t (*get_channel_state)(int16_t index);
};

void chupa_host_halo_sound_queue(uint64_t platform, int16_t index, uint64_t permutation);
void chupa_host_halo_sound_stop(uint64_t platform, int16_t index);
int16_t chupa_host_halo_sound_state(uint64_t platform, int16_t index);
bool chupa_host_halo_sound_request(uint64_t permutation, bool load, bool reference);
void chupa_host_halo_sound_finished(uint64_t permutation);

/* Pass the initialized prefix of the live channel table. An invalid channel
 * returns false (poll: -1) without touching the cache or platform. */
bool chupa_blood_halo_sound_manager_playback_queue(
    uint64_t platform, struct chupa_halo_sound_manager_channel_datum *channels,
    size_t count, int16_t index, uint64_t permutation);
bool chupa_blood_halo_sound_manager_playback_stop(
    uint64_t platform, struct chupa_halo_sound_manager_channel_datum *channels,
    size_t count, int16_t index);
int16_t chupa_blood_halo_sound_manager_playback_poll(
    uint64_t platform, struct chupa_halo_sound_manager_channel_datum *channels,
    size_t count, int16_t index, float ticks_elapsed);

float chupa_blood_halo_sound_manager_channels_attenuation_gain(
    float relative_x, float relative_y, float relative_z,
    float minimum_distance, float maximum_distance, float fade);

void chupa_blood_halo_sound_manager_impulse_channel_properties_start(
    const struct chupa_halo_sound_manager_impulse_properties_input *input,
    size_t input_len,
    struct chupa_halo_sound_manager_platform_channel_properties *out,
    size_t out_len);

float chupa_blood_halo_sound_manager_impulse_channel_gain_only(
    const struct chupa_halo_sound_manager_impulse_properties_input *input,
    size_t input_len);

void chupa_blood_halo_sound_manager_looping_channel_properties(
    const struct chupa_halo_sound_manager_looping_properties_input *input,
    size_t input_len,
    struct chupa_halo_sound_manager_looping_properties_result *out,
    size_t out_len);

void chupa_blood_halo_sound_manager_refresh_sound_policy(
    int16_t sound_type, bool looping_sound_exists, uint32_t flags,
    bool has_track_proc, int32_t start_time, int32_t render_time,
    bool track_proc_result, bool sound_class_speech, uint8_t *out,
    size_t out_len);

void chupa_blood_halo_sound_manager_channel_cache_miss_discard_forced_index(
    int16_t cache_miss_mode, int16_t permutation_index,
    int16_t forced_permutation_index, bool has_playing_channel,
    int16_t track_kind,
    struct chupa_halo_sound_manager_forced_permutation *out,
    size_t out_len);

bool chupa_blood_halo_sound_manager_impulse_format_supported(
    int16_t compression, int16_t encoding, int16_t sample_rate,
    bool allow_pcm, bool mono_44k_enabled);

bool chupa_blood_halo_sound_manager_impulse_gate(
    float source_scale, float zero_gain_modifier);

bool chupa_blood_halo_sound_manager_impulse_random_allows(
    float source_scale, float skip_fraction, float zero_skip_modifier,
    float one_skip_modifier, float random);

bool chupa_blood_halo_sound_manager_detail_alternate_allowed(
    uint32_t flags, bool alternate);

int16_t chupa_blood_halo_sound_manager_detail_source_spatialization(
    int16_t loop_spatialization_mode);

int32_t chupa_blood_halo_sound_manager_detail_new_time(
    float base_random, float lower_bound_modifier,
    float upper_bound_modifier, float scale, int32_t render_time);

int32_t chupa_blood_halo_sound_manager_detail_next_period(
    float period_lower_bound, float period_upper_bound,
    float scale_lower_bound, float scale_upper_bound, float scale,
    float random_period, int32_t longest_permutation_length,
    int32_t render_time);

void chupa_blood_halo_sound_manager_looping_source_merge(
    bool new_looping_sound,
    const struct chupa_halo_sound_manager_source *source, size_t source_len,
    float existing_obstruction, float existing_occlusion,
    struct chupa_halo_sound_manager_source *out, size_t out_len);

bool chupa_blood_halo_sound_manager_looping_component_matches(
    int16_t sound_type, int32_t source_identifier, int16_t loop_track_index,
    int32_t sound_index, int32_t except_sound_index,
    int32_t looping_sound_index, int16_t track_index);

bool chupa_blood_halo_sound_manager_refresh_stop_for_channel(
    bool has_channel, int16_t channel_state, int16_t sound_type);

void chupa_blood_halo_sound_manager_refresh_sound_actions(
    int16_t sound_class, bool all_players_dead,
    bool playing_channel_is_none, bool listener_found, uint32_t flags,
    bool stop_sound,
    struct chupa_halo_sound_manager_refresh_action *out, size_t out_len);

#endif
