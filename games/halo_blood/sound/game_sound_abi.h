#ifndef CHUPA_HALO_GAME_SOUND_ABI_H
#define CHUPA_HALO_GAME_SOUND_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C ABI for the game_sound.c port. Struct layouts match the game's
 * sound_source, sound_location, sound_attachment_data,
 * game_looping_sound_datum, game_sound_globals, obstruction cache entry,
 * real_matrix4x3 and struct location. */

struct chupa_halo_game_sound_point3 {
    float x;
    float y;
    float z;
};

struct chupa_halo_game_sound_vector3 {
    float i;
    float j;
    float k;
};

/* struct location from games/halo/gameplay/objects/objects.h. */
struct chupa_halo_game_sound_game_location {
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
};

struct chupa_halo_game_sound_location {
    struct chupa_halo_game_sound_point3 position;
    struct chupa_halo_game_sound_vector3 forward;
    struct chupa_halo_game_sound_vector3 translational_velocity;
    struct chupa_halo_game_sound_game_location game_location;
};

struct chupa_halo_game_sound_source {
    int16_t spatialization_mode;
    int16_t pad_2;
    float scale;
    float gain;
    struct chupa_halo_game_sound_location location;
    float obstruction;
    float occlusion;
};

struct chupa_halo_game_sound_attachment_data {
    int16_t function_index;
    int16_t node_index;
    struct chupa_halo_game_sound_point3 position;
    struct chupa_halo_game_sound_vector3 forward;
};

struct chupa_halo_game_sound_looping_datum {
    int16_t header;
    int16_t state;
    uint32_t flags;
    float scale;
    int32_t definition_index;
    int32_t object_index;
    int32_t last_audible_frame_index;
    int16_t function_index;
    int16_t node_index;
    struct chupa_halo_game_sound_point3 position;
    struct chupa_halo_game_sound_vector3 forward;
};

struct chupa_halo_game_sound_globals {
    int32_t update_index;
    int32_t music_looping_sound_index;
};

struct chupa_halo_game_sound_obstruction_cache_entry {
    uint8_t valid;
    int32_t game_time;
    int16_t local_player_index;
    struct chupa_halo_game_sound_point3 position;
    float obstruction;
    float occlusion;
};

/* real_matrix4x3 from source/math/real_math.h. */
struct chupa_halo_game_sound_matrix4x3 {
    float scale;
    struct chupa_halo_game_sound_vector3 forward;
    struct chupa_halo_game_sound_vector3 left;
    struct chupa_halo_game_sound_vector3 up;
    struct chupa_halo_game_sound_point3 position;
};

struct chupa_halo_game_sound_init_plan {
    int32_t looping_sound_capacity;
    int32_t looping_datum_size;
    int32_t globals_size;
};

struct chupa_halo_game_sound_music_update {
    uint8_t stop_current;
    uint8_t start_background;
    int32_t start_definition_index;
};

struct chupa_halo_game_sound_looping_refresh_input {
    uint8_t unattached;
    uint8_t alternate;
    uint8_t fixed_fadeout;
    int16_t state;
    uint8_t serviced_last_frame;
    uint8_t audible;
    float scale;
    uint8_t refresh_result;
    uint8_t runtime_scripting_matches;
};

struct chupa_halo_game_sound_looping_refresh_output {
    uint8_t refresh_performed;
    int16_t refresh_state;
    float fade_time;
    int16_t state;
    uint8_t delete_looping_sound;
    uint8_t clear_runtime_scripting_sound_index;
    uint8_t update_last_audible_frame_index;
};

struct chupa_halo_game_sound_obstruction_result {
    float obstruction;
    float occlusion;
};

enum {
    CHUPA_HALO_GAME_SOUND_OBSTRUCTION_CACHE_SLOTS = 128,
    CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_UNATTACHED = 1,
    CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_UNATTACHED_STOP = 2,
    CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_UNATTACHED_STOP_FIXED_FADEOUT = 4,
    CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_ALTERNATE = 8,
    CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_SCRIPTED = 16,
    CHUPA_HALO_GAME_SOUND_LOOPING_STATE_ACTIVE = 0,
    CHUPA_HALO_GAME_SOUND_LOOPING_STATE_DEACTIVATING = 1,
    CHUPA_HALO_GAME_SOUND_LOOPING_STATE_INACTIVE = 2,
    CHUPA_HALO_GAME_SOUND_SPATIALIZATION_NONE = 0,
    CHUPA_HALO_GAME_SOUND_SPATIALIZATION_ABSOLUTE = 1,
    CHUPA_HALO_GAME_SOUND_SPATIALIZATION_RELATIVE = 2,
    CHUPA_HALO_GAME_SOUND_REFRESH_START = 0,
    CHUPA_HALO_GAME_SOUND_REFRESH_LOOP = 1,
    CHUPA_HALO_GAME_SOUND_REFRESH_STOP = 2,
    CHUPA_HALO_GAME_SOUND_REFRESH_NONE = -1,
    CHUPA_HALO_GAME_SOUND_CLEAR_ACTION_CLEAR_DEFINITION = 1,
    CHUPA_HALO_GAME_SOUND_CLEAR_ACTION_VALIDATE_RUNTIME = 2,
    CHUPA_HALO_GAME_SOUND_CLEAR_ACTION_SCRIPTED_MISSING = 4,
    CHUPA_HALO_GAME_SOUND_DELETE_POLICY_RUNTIME_CONFLICT = 1,
    CHUPA_HALO_GAME_SOUND_DELETE_POLICY_VALIDATE_RUNTIME = 2,
    CHUPA_HALO_GAME_SOUND_RESTORE_ACTION_SET_RUNTIME = 1,
    CHUPA_HALO_GAME_SOUND_RESTORE_ACTION_DELETE_DATUM = 2,
    CHUPA_HALO_GAME_SOUND_UPDATE_BRANCH_UNATTACHED = 0,
    CHUPA_HALO_GAME_SOUND_UPDATE_BRANCH_TRY_OBJECT = 1,
    CHUPA_HALO_GAME_SOUND_UPDATE_BRANCH_OBJECT = 2,
    CHUPA_HALO_GAME_SOUND_LOOPING_NEW_SKIP = 0,
    CHUPA_HALO_GAME_SOUND_LOOPING_NEW_UNATTACHED = 1,
    CHUPA_HALO_GAME_SOUND_LOOPING_NEW_MARKER = 2,
};

void chupa_blood_halo_game_sound_initialize_plan(
    int32_t maximum_looping_sounds,
    struct chupa_halo_game_sound_init_plan *out, size_t out_len);

bool chupa_blood_halo_game_sound_dispose_policy(bool has_data);

bool chupa_blood_halo_game_sound_initialize_for_new_map_policy(
    bool has_data, struct chupa_halo_game_sound_globals *out,
    size_t out_len);

bool chupa_blood_halo_game_sound_dispose_from_old_map_policy(
    bool has_data, bool data_valid);

uint32_t chupa_blood_halo_game_sound_clear_action(
    int32_t looping_sound_index, int32_t runtime_scripting_sound_index,
    uint32_t sound_flags);

bool chupa_blood_halo_game_sound_restore_needs_definition(
    uint32_t sound_flags);

int32_t chupa_blood_halo_game_sound_restore_action(
    uint32_t looping_definition_flags);

int32_t chupa_blood_halo_game_sound_looping_new_query(
    int32_t definition_index, int32_t object_index);

bool chupa_blood_halo_game_sound_looping_sound_new(
    int32_t definition_index, int32_t object_index, bool marker_found,
    int16_t function_index, int16_t marker_node_index,
    const struct chupa_halo_game_sound_point3 *marker_position,
    size_t marker_position_len,
    const struct chupa_halo_game_sound_vector3 *marker_forward,
    size_t marker_forward_len,
    struct chupa_halo_game_sound_looping_datum *out, size_t out_len);

uint32_t chupa_blood_halo_game_sound_looping_sound_delete_policy(
    int32_t runtime_scripting_sound_index, int32_t looping_sound_index);

float chupa_blood_halo_game_sound_pin_scale(float scale);

uint32_t chupa_blood_halo_game_sound_scripted_looping_alternate_flags(
    uint32_t flags, bool alternate);

bool chupa_blood_halo_game_sound_scripted_looping_should_apply(
    int32_t runtime_scripting_sound_index);

bool chupa_blood_halo_game_sound_scripted_looping_start_requires_music_stop(
    uint32_t flags);

int32_t chupa_blood_halo_game_sound_scripted_looping_sound_stop_internal(
    int32_t runtime_scripting_sound_index, bool fixed_fadeout,
    struct chupa_halo_game_sound_looping_datum *looping_sound,
    size_t looping_sound_len);

bool chupa_blood_halo_game_sound_looping_definition_is_music(
    const int16_t *track_loop_sound_classes,
    size_t track_loop_sound_classes_len);

bool chupa_blood_halo_game_sound_scripted_sound_stop_should_stop(
    int32_t scripting_sound_index);

bool chupa_blood_halo_game_sound_scripted_sound_time_active(
    uint32_t scripting_time);

int32_t chupa_blood_halo_game_sound_scripted_sound_time_new(
    int32_t game_time, int32_t longest_permutation_length);

int32_t chupa_blood_halo_game_sound_scripted_sound_time_remaining(
    bool sound_definition_exists, int32_t scripting_time,
    int32_t game_time);

bool chupa_blood_halo_game_sound_impulse_scale_valid(float scale);

void chupa_blood_halo_game_sound_object_impulse_source(
    int32_t definition_index, int32_t object_index, int16_t node_index,
    const struct chupa_halo_game_sound_point3 *position,
    size_t position_len,
    const struct chupa_halo_game_sound_vector3 *forward,
    size_t forward_len, float scale,
    struct chupa_halo_game_sound_source *out, size_t out_len);

void chupa_blood_halo_game_sound_unattached_impulse_source(
    const struct chupa_halo_game_sound_location *location,
    size_t location_len, float scale,
    struct chupa_halo_game_sound_source *out, size_t out_len);

void chupa_blood_halo_game_sound_unspatialized_impulse_source(
    float scale, struct chupa_halo_game_sound_source *out,
    size_t out_len);

bool chupa_blood_halo_game_sound_track_cluster_valid(
    int16_t cluster_index);

int16_t chupa_blood_halo_game_sound_attachment_node_index(
    int16_t node_index);

void chupa_blood_halo_game_sound_track_apply(
    const struct chupa_halo_game_sound_attachment_data *attachment,
    size_t attachment_len,
    const struct chupa_halo_game_sound_game_location *location,
    size_t location_len,
    const struct chupa_halo_game_sound_matrix4x3 *node_matrix,
    size_t node_matrix_len,
    const struct chupa_halo_game_sound_vector3 *velocity,
    size_t velocity_len,
    struct chupa_halo_game_sound_source *source, size_t source_len);

void chupa_blood_halo_game_sound_looping_absolute_source(
    const struct chupa_halo_game_sound_game_location *location,
    size_t location_len,
    const struct chupa_halo_game_sound_matrix4x3 *node_matrix,
    size_t node_matrix_len,
    const struct chupa_halo_game_sound_point3 *position,
    size_t position_len,
    const struct chupa_halo_game_sound_vector3 *forward,
    size_t forward_len,
    const struct chupa_halo_game_sound_vector3 *velocity,
    size_t velocity_len, float scale,
    struct chupa_halo_game_sound_source *source, size_t source_len);

void chupa_blood_halo_game_sound_looping_unattached_source(
    float scale, struct chupa_halo_game_sound_source *source,
    size_t source_len);

void chupa_blood_halo_game_sound_unattached_looping_sound_mark_started(
    struct chupa_halo_game_sound_looping_datum *datum, size_t datum_len,
    float scale);

void chupa_blood_halo_game_sound_unattached_looping_sound_stop(
    struct chupa_halo_game_sound_looping_datum *datum, size_t datum_len);

void chupa_blood_halo_game_sound_scripted_looping_mark_scripted(
    struct chupa_halo_game_sound_looping_datum *datum, size_t datum_len);

bool chupa_blood_halo_game_sound_obstruction_clusters_valid(
    int16_t source_cluster_index, int16_t camera_cluster_index,
    int32_t cluster_count);

bool chupa_blood_halo_game_sound_combined_pas_test(
    const uint8_t *combined_pas, size_t combined_pas_len,
    int32_t cluster_index);

void chupa_blood_halo_game_sound_combined_pas_set(
    uint8_t *combined_pas, size_t combined_pas_len,
    int32_t cluster_index);

void chupa_blood_halo_game_sound_combined_pas_add_listener(
    uint8_t *combined_pas, size_t combined_pas_len,
    int16_t listener_cluster_index, int32_t cluster_count,
    const uint8_t *cluster_encoded_distances,
    size_t cluster_encoded_distances_len);

bool chupa_blood_halo_game_sound_location_potentially_audible(
    int16_t cluster_index, const uint8_t *combined_pas,
    size_t combined_pas_len);

bool chupa_blood_halo_game_sound_object_is_connected(
    uint32_t object_flags);

int32_t chupa_blood_halo_game_sound_update_entry_branch(
    int32_t object_index, uint32_t flags);

bool chupa_blood_halo_game_sound_looping_update_detached(
    int32_t runtime_scripting_sound_index, int32_t looping_sound_index);

void chupa_blood_halo_game_sound_update_music_policy(
    int32_t background_definition_index,
    int32_t music_looping_sound_index,
    int32_t current_music_definition_index,
    struct chupa_halo_game_sound_music_update *out, size_t out_len);

void chupa_blood_halo_game_sound_looping_refresh_policy(
    const struct chupa_halo_game_sound_looping_refresh_input *input,
    size_t input_len,
    struct chupa_halo_game_sound_looping_refresh_output *out,
    size_t out_len);

void chupa_blood_halo_game_sound_advance_update_index(
    struct chupa_halo_game_sound_globals *globals, size_t globals_len);

bool chupa_blood_halo_game_sound_foley_predict_track_has_sound(
    int32_t loop_sound_index);

bool chupa_blood_halo_game_sound_foley_predict_select_pitch_range(
    int32_t pitch_range_count);

bool chupa_blood_halo_game_sound_foley_predict_select_permutation(
    int32_t permutation_count);

void chupa_blood_halo_game_sound_scripted_head_attachment(
    bool marker_found, int16_t marker_node_index,
    const struct chupa_halo_game_sound_point3 *marker_position,
    size_t marker_position_len,
    const struct chupa_halo_game_sound_vector3 *marker_forward,
    size_t marker_forward_len,
    const struct chupa_halo_game_sound_point3 *origin, size_t origin_len,
    const struct chupa_halo_game_sound_vector3 *global_forward,
    size_t global_forward_len,
    struct chupa_halo_game_sound_attachment_data *out, size_t out_len);

int32_t chupa_blood_halo_game_sound_obstruction_cache_slot(
    int16_t local_player_index,
    const struct chupa_halo_game_sound_point3 *position,
    size_t position_len);

bool chupa_blood_halo_game_sound_obstruction_cache_lookup(
    const struct chupa_halo_game_sound_obstruction_cache_entry *cache,
    size_t cache_len, int16_t local_player_index,
    const struct chupa_halo_game_sound_point3 *position,
    size_t position_len, int32_t game_time,
    struct chupa_halo_game_sound_obstruction_cache_entry *out,
    size_t out_len);

void chupa_blood_halo_game_sound_obstruction_cache_store(
    struct chupa_halo_game_sound_obstruction_cache_entry *cache,
    size_t cache_len, int16_t local_player_index,
    const struct chupa_halo_game_sound_point3 *position,
    size_t position_len, int32_t game_time, float obstruction,
    float occlusion);

bool chupa_blood_halo_game_sound_obstruction_request_clusters(
    int16_t source_cluster_index, int16_t camera_cluster_index,
    int32_t cluster_count, uint8_t encoded_distance);

void chupa_blood_halo_game_sound_obstruction_policy(
    int16_t source_cluster_index, int16_t camera_cluster_index,
    int32_t cluster_count, uint8_t encoded_distance, bool pvs_visible,
    bool ray_obstructed, float distance,
    struct chupa_halo_game_sound_obstruction_result *out, size_t out_len);

void chupa_blood_halo_game_sound_vector_from_points3d(
    const struct chupa_halo_game_sound_point3 *a, size_t a_len,
    const struct chupa_halo_game_sound_point3 *b, size_t b_len,
    struct chupa_halo_game_sound_vector3 *out, size_t out_len);

uint32_t chupa_blood_halo_game_sound_obstruction_collision_flags(void);

uint32_t chupa_blood_halo_game_sound_unit_object_mask(void);

#endif
