#ifndef CHUPA_HALO_SOUND_DSOUND_XBOX_ABI_H
#define CHUPA_HALO_SOUND_DSOUND_XBOX_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C ABI for games/halo/sound/sound_dsound_xbox.c's Xbox DirectSound policy.
 * Blood owns the device, listener, virtual/actual channel, packet, pause and
 * callback state in games/halo_blood/sound/sound_dsound_xbox.blood. The C shim
 * owns the exact C symbols and implements the chupa_host_halo_sound_dsound_*
 * platform calls below with DirectSound, the sound cache and audio probes. */

enum {
    CHUPA_HALO_SOUND_DSOUND_NUMBER_OF_SAMPLE_RATES = 2,
    CHUPA_HALO_SOUND_DSOUND_MAXIMUM_SOUND_CHANNELS = 256,
    CHUPA_HALO_SOUND_DSOUND_NUMBER_OF_CHANNEL_TYPES = 8,
    CHUPA_HALO_SOUND_DSOUND_MAXIMUM_SOUND_PACKETS = 4,
    CHUPA_HALO_SOUND_DSOUND_MAXIMUM_SOUND_PACKET_SIZE = 8192,
    CHUPA_HALO_SOUND_DSOUND_MAXIMUM_COMPRESSED_SOUND_PACKET_SIZE = 2304,
    CHUPA_HALO_SOUND_DSOUND_COMPRESSED_BLOCK_SIZE = 36,
    CHUPA_HALO_SOUND_DSOUND_COMPRESSED_SAMPLES_PER_BLOCK = 64,
    CHUPA_HALO_SOUND_DSOUND_MAXIMUM_MIXBINS = 8,
    CHUPA_HALO_SOUND_DSOUND_GLOBALS_BYTES = 34016,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_BYTES = 128,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_STATE_IDLE = 0,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_STATE_PLAYING = 1,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_STATE_QUEUED = 2,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_FLAG_3D = 1,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_FLAG_STEREO = 2,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_FLAG_44K = 4,
    CHUPA_HALO_SOUND_DSOUND_CHANNEL_FLAG_COMPRESSED = 8,
    CHUPA_HALO_SOUND_DSOUND_WAVE_FORMAT_PCM = 1,
    CHUPA_HALO_SOUND_DSOUND_WAVE_FORMAT_XBOX_ADPCM = 0x69,
    CHUPA_HALO_SOUND_DSOUND_DS3DMODE_NORMAL = 0,
    CHUPA_HALO_SOUND_DSOUND_DS3DMODE_DISABLE = 2,
    CHUPA_HALO_SOUND_DSOUND_DS3D_IMMEDIATE = 0,
    CHUPA_HALO_SOUND_DSOUND_DS3D_DEFERRED = 1,
    CHUPA_HALO_SOUND_DSOUND_DSSTREAMCAPS_CTRL3D = 0x10,
    CHUPA_HALO_SOUND_DSOUND_DSBPLAY_LOOPING = 1,
    CHUPA_HALO_SOUND_DSOUND_XMEDIAPACKET_STATUS_SUCCESS = 0x00000000,
    CHUPA_HALO_SOUND_DSOUND_XMEDIAPACKET_STATUS_PENDING = 0x8000000a,
    CHUPA_HALO_SOUND_DSOUND_XMEDIAPACKET_STATUS_FLUSHED = 0x80004004,
    CHUPA_HALO_SOUND_DSOUND_XMEDIAPACKET_STATUS_FAILURE = 0x80004005,
};

struct chupa_halo_sound_dsound_point3 {
    float x;
    float y;
    float z;
};

struct chupa_halo_sound_dsound_vector3 {
    float i;
    float j;
    float k;
};

struct chupa_halo_sound_dsound_location {
    struct chupa_halo_sound_dsound_point3 position;
    struct chupa_halo_sound_dsound_vector3 forward;
    struct chupa_halo_sound_dsound_vector3 translational_velocity;
};

struct chupa_halo_sound_dsound_virtual_channel {
    int16_t channel_index;
    int16_t type_index;
};

/* Matches games/halo/sound/sound_dsound_xbox.c struct sound_channel. */
struct chupa_halo_sound_dsound_channel {
    int16_t state;
    int16_t virtual_channel_index;
    uint8_t spatialized;
    uint8_t attenuate_direct_path;
    uint8_t stopping;
    uint8_t reserved007;
    int16_t packet_count;
    uint8_t reserved00a[2];
    struct chupa_halo_sound_dsound_point3 position;
    struct chupa_halo_sound_dsound_vector3 forward;
    struct chupa_halo_sound_dsound_vector3 translational_velocity;
    uint8_t reserved030[8];
    int16_t type_flags;
    uint8_t reserved03a[2];
    float gain;
    float pitch;
    float occlusion;
    float obstruction;
    float minimum_distance;
    float maximum_distance;
    float cone_outside_gain;
    float cone_inside_angle;
    float cone_outside_angle;
    float reverb_attenuation;
    int32_t sample_offset;
    uint64_t playing_permutation;
    uint64_t queued_permutation;
    uint64_t stream;
};

struct chupa_halo_sound_dsound_dscaps {
    uint32_t dw_free_2d_buffers;
    uint32_t dw_free_3d_buffers;
    uint32_t dw_free_buffer_sges;
    uint32_t dw_memory_allocated;
};

/* Matches struct sound_environment_definition in
 * games/halo/sound/sound_environment_definitions.h. */
struct chupa_halo_sound_dsound_environment {
    int32_t unknown;
    int16_t priority;
    int16_t unused0;
    float room_intensity;
    float room_intensity_hf;
    float room_rolloff;
    float decay_time;
    float decay_hf_ratio;
    float reflections_intensity;
    float reflections_delay;
    float reverb_intensity;
    float reverb_delay;
    float diffusion;
    float density;
    float hf_reference;
    uint8_t unused1[16];
};

/* Matches struct sound_preferences with HALO_CUSTOM_EDITION and without
 * HALO_HALO2 (eight channel types). */
struct chupa_halo_sound_dsound_preferences {
    int16_t platform;
    int16_t actual_channel_counts[8];
    int16_t virtual_channel_counts[8];
    int16_t unused;
};

/* Matches games/halo/sound/sound_dsound_xbox.c struct dsound_globals. */
struct chupa_halo_sound_dsound_globals {
    bool initialized;
    int16_t virtual_channel_count;
    struct chupa_halo_sound_dsound_virtual_channel virtual_channels[256];
    int16_t actual_channel_count;
    uint8_t reserved406[2];
    struct chupa_halo_sound_dsound_channel channels[256];
    int16_t type_first_channel_index[8];
    struct chupa_halo_sound_dsound_point3 listener_position;
    struct chupa_halo_sound_dsound_vector3 listener_forward;
    struct chupa_halo_sound_dsound_vector3 listener_up;
    struct chupa_halo_sound_dsound_vector3 listener_velocity;
    uint8_t reserved7840[4];
    struct chupa_halo_sound_dsound_environment listener_environment;
    struct chupa_halo_sound_dsound_dscaps caps;
    uint64_t direct_sound;
    uint64_t inanity_buffer;
    int16_t inanity_samples[16];
    bool paused;
    uint8_t reserved78c5[3];
    float pause_gain;
};

struct chupa_halo_sound_dsound_channel_state {
    int16_t state;
    int16_t virtual_channel_index;
    bool spatialized;
    bool attenuate_direct_path;
    bool stopping;
    int32_t packet_count;
    int16_t type_flags;
    float gain;
    float pitch;
    float occlusion;
    float obstruction;
    float minimum_distance;
    float maximum_distance;
    float cone_outside_gain;
    float cone_inside_angle;
    float cone_outside_angle;
    float reverb_attenuation;
    int32_t sample_offset;
    struct chupa_halo_sound_dsound_point3 position;
    struct chupa_halo_sound_dsound_vector3 forward;
    struct chupa_halo_sound_dsound_vector3 translational_velocity;
    bool has_playing_permutation;
    bool has_queued_permutation;
    bool stream_voice_stopped;
};

struct chupa_halo_sound_dsound_listener_state {
    struct chupa_halo_sound_dsound_point3 position;
    struct chupa_halo_sound_dsound_vector3 forward;
    struct chupa_halo_sound_dsound_vector3 up;
    struct chupa_halo_sound_dsound_vector3 velocity;
    struct chupa_halo_sound_dsound_environment environment;
};

struct chupa_halo_sound_dsound_listener_update_flags {
    bool position;
    bool orientation;
    bool velocity;
    bool environment;
};

struct chupa_halo_sound_dsound_channel_location_update_flags {
    bool mode;
    bool position;
    bool orientation;
    bool velocity;
    bool i3dl2;
};

struct chupa_halo_sound_dsound_channel_properties {
    float minimum_distance;
    float maximum_distance;
    float pitch;
    float gain;
    float cone_inside_angle;
    float cone_outside_angle;
    float cone_outside_gain;
    float reverb_attenuation;
};

struct chupa_halo_sound_dsound_channel_property_update_flags {
    bool gain;
    bool pitch;
    bool maximum_distance;
    bool minimum_distance;
    bool cone_angles;
    bool cone_outside_gain;
    bool reverb_attenuation;
};

struct chupa_halo_sound_dsound_wave_format {
    uint16_t format_tag;
    uint16_t bits_per_sample;
    uint16_t channels;
    uint16_t block_align;
    uint32_t samples_per_sec;
    uint32_t avg_bytes_per_sec;
    uint16_t cb_size;
    uint16_t samples_per_block;
};

struct chupa_halo_sound_dsound_mixbin_config {
    uint32_t mixbins;
    int32_t volumes[8];
    uint32_t volume_count;
};

struct chupa_halo_sound_dsound_i3dl2_source {
    int32_t direct_level;
    int32_t direct_hf_level;
    float room_rolloff_factor;
    int32_t room_level;
    int32_t room_hf_level;
    int32_t obstruction_hf_level;
    float obstruction_lf_ratio;
    int32_t occlusion_hf_level;
    float occlusion_lf_ratio;
};

struct chupa_halo_sound_dsound_i3dl2_listener {
    int32_t room_level;
    int32_t room_hf_level;
    float room_rolloff_factor;
    float decay_time;
    float decay_hf_ratio;
    int32_t reflections_level;
    float reflections_delay;
    int32_t reverb_level;
    float reverb_delay;
    float diffusion;
    float density;
    float hf_reference;
};

struct chupa_halo_sound_dsound_packet_plan {
    int32_t packet_size;
    int32_t new_sample_offset;
    bool promote_queued;
    bool new_has_playing;
    bool new_has_queued;
    int16_t new_state;
};

struct chupa_halo_sound_dsound_queue_transition {
    int16_t new_state;
    bool start_sound;
    bool queue_sound;
    bool reset_channel;
    bool refill;
};

struct chupa_halo_sound_dsound_callback_result {
    struct chupa_halo_sound_dsound_channel_state channel;
    bool unlock_packet;
    bool refill;
    bool packet_count_went_negative;
};

struct chupa_halo_sound_dsound_channel_stop_result {
    struct chupa_halo_sound_dsound_channel_state channel;
    bool stop_stream;
};

struct chupa_halo_sound_dsound_channel_bad_result {
    bool was_bad;
    bool queued_bad;
    struct chupa_halo_sound_dsound_channel_state channel;
};

struct chupa_halo_sound_dsound_listener_properties {
    struct chupa_halo_sound_dsound_point3 position;
    struct chupa_halo_sound_dsound_vector3 forward;
    struct chupa_halo_sound_dsound_vector3 up;
    struct chupa_halo_sound_dsound_vector3 velocity;
    struct chupa_halo_sound_dsound_environment environment;
};

struct chupa_halo_sound_dsound_init_input {
    struct chupa_halo_sound_dsound_preferences preferences;
    struct chupa_halo_sound_dsound_vector3 initial_forward;
    struct chupa_halo_sound_dsound_vector3 initial_up;
    struct chupa_halo_sound_dsound_environment environment;
};

struct chupa_halo_sound_dsound_handle_result {
    uint64_t handle;
    int32_t result;
    int32_t pad;
};

struct chupa_halo_sound_dsound_caps_result {
    struct chupa_halo_sound_dsound_dscaps caps;
    int32_t result;
    int32_t pad;
};

struct chupa_halo_sound_dsound_stream_status {
    int32_t result;
    uint32_t status;
};

struct chupa_halo_sound_dsound_permutation_info {
    uint64_t resolved_address;
    uint8_t name[32];
    uint32_t cache_base_address;
    int32_t samples_size;
};

struct chupa_halo_sound_dsound_audio_probe_environment {
    int32_t room;
    int32_t room_hf;
    float room_rolloff_factor;
    float decay_time;
    float decay_hf_ratio;
    int32_t reflections;
    float reflections_delay;
    int32_t reverb;
    float reverb_delay;
    float diffusion;
    float density;
    float hf_reference;
};

struct chupa_halo_sound_dsound_buffer_desc {
    uint32_t flags;
    uint32_t buffer_bytes;
    struct chupa_halo_sound_dsound_wave_format format;
    uint32_t mixbin_mask;
};

struct chupa_halo_sound_dsound_stream_desc {
    uint32_t flags;
    uint32_t max_attached_packets;
    struct chupa_halo_sound_dsound_wave_format format;
    uint32_t pad;
    uint64_t context;
};

/* Blood C ABI exports. */
uint64_t chupa_blood_halo_sound_dsound_get(
    const struct chupa_halo_sound_dsound_globals *state, size_t state_len);
bool chupa_blood_halo_sound_dsound_initialize(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    const struct chupa_halo_sound_dsound_init_input *input, size_t input_len);
void chupa_blood_halo_sound_dsound_dispose(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len);
void chupa_blood_halo_sound_dsound_set_listener_properties(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    const struct chupa_halo_sound_dsound_listener_properties *properties,
    size_t properties_len);
void chupa_blood_halo_sound_dsound_begin_scene(void);
void chupa_blood_halo_sound_dsound_end_scene(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len);
void chupa_blood_halo_sound_dsound_queue_sound(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    int16_t virtual_channel_index, uint64_t permutation);
void chupa_blood_halo_sound_dsound_channel_update(int16_t channel_index);
void chupa_blood_halo_sound_dsound_stop_channel(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    int16_t virtual_channel_index);
int16_t chupa_blood_halo_sound_dsound_get_channel_state(
    const struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    int16_t virtual_channel_index);
void chupa_blood_halo_sound_dsound_set_paused(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    bool paused);
void chupa_blood_halo_sound_dsound_flush(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len);
void chupa_blood_halo_sound_dsound_set_channel_location(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    int16_t virtual_channel_index, bool spatialized,
    const struct chupa_halo_sound_dsound_location *location,
    size_t location_len, float occlusion, float obstruction,
    bool attenuate_direct_path);
void chupa_blood_halo_sound_dsound_set_channel_properties(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    int16_t virtual_channel_index,
    const struct chupa_halo_sound_dsound_channel_properties *properties,
    size_t properties_len, bool gain_only);
void chupa_blood_halo_sound_dsound_channel_callback(
    struct chupa_halo_sound_dsound_globals *state, size_t state_len,
    int16_t channel_index, uint64_t packet_context, uint32_t status);

uint32_t chupa_blood_halo_sound_dsound_samples_per_second(int16_t sample_rate);
int32_t chupa_blood_halo_sound_dsound_frequency_from_pitch(
    int32_t samples_per_second, float pitch);
int32_t chupa_blood_halo_sound_dsound_angle_from_angle(float angle);
int32_t chupa_blood_halo_sound_dsound_occlusion_from_occlusion(float occlusion);
int32_t chupa_blood_halo_sound_dsound_obstruction_from_obstruction(
    float obstruction);
int32_t chupa_blood_halo_sound_dsound_volume_from_gain(
    float gain, int32_t maximum_volume);
struct chupa_halo_sound_dsound_wave_format
chupa_blood_halo_sound_dsound_channel_wave_format(int16_t type_flags);
struct chupa_halo_sound_dsound_mixbin_config
chupa_blood_halo_sound_dsound_mixbin_policy(bool stereo, bool ac3_enabled);
struct chupa_halo_sound_dsound_i3dl2_source
chupa_blood_halo_sound_dsound_i3dl2_source_properties(
    bool spatialized, bool attenuate_direct_path, float obstruction,
    float occlusion, float reverb_attenuation, float direct_path_gain);
struct chupa_halo_sound_dsound_i3dl2_listener
chupa_blood_halo_sound_dsound_environment_to_i3dl2(
    const struct chupa_halo_sound_dsound_environment *environment,
    size_t environment_len);
float chupa_blood_halo_sound_dsound_pause_gain_step(
    bool paused, float pause_gain);
int32_t chupa_blood_halo_sound_dsound_pause_resume_sample_offset(
    int32_t sample_offset, int16_t type_flags);
struct chupa_halo_sound_dsound_queue_transition
chupa_blood_halo_sound_dsound_channel_queue_sound_transition(
    int16_t current_state);
int16_t chupa_blood_halo_sound_dsound_callback_status_action(uint32_t status);
bool chupa_blood_halo_sound_dsound_cache_range_valid(
    bool has_cache, int64_t cache_base_offset, uint32_t sound_cache_size,
    int32_t sample_size, int32_t sample_offset);
bool chupa_blood_halo_sound_dsound_channel_fill_should_queue(
    int32_t packet_count, bool has_playing, uint32_t stream_status_bits);
bool chupa_blood_halo_sound_dsound_permutation_in_tags(
    bool has_cache, uint32_t cache_size, int64_t permutation_offset,
    uint32_t permutation_size);
struct chupa_halo_sound_dsound_packet_plan
chupa_blood_halo_sound_dsound_channel_packet_plan(
    int32_t remaining_size, int32_t sample_offset, int16_t type_flags,
    bool has_queued, int16_t state);

/* Host audio platform calls implemented by the C shim. Slice parameters are
 * followed by their element count as generated by the Blood FFI. */
void chupa_host_halo_sound_dsound_direct_sound_create(
    struct chupa_halo_sound_dsound_handle_result *out, size_t out_len);
void chupa_host_halo_sound_dsound_direct_sound_get_caps(
    uint64_t device, struct chupa_halo_sound_dsound_caps_result *out,
    size_t out_len);
int32_t chupa_host_halo_sound_dsound_direct_sound_set_distance_factor(
    uint64_t device, float factor);
int32_t chupa_host_halo_sound_dsound_direct_sound_set_rolloff_factor(
    uint64_t device, float factor);
int32_t chupa_host_halo_sound_dsound_direct_sound_download_effects_image(
    uint64_t device);
int32_t chupa_host_halo_sound_dsound_direct_sound_set_mixbin_headroom(
    uint64_t device, uint32_t mask, uint32_t headroom);
void chupa_host_halo_sound_dsound_direct_sound_use_full_hrtf(void);
int32_t chupa_host_halo_sound_dsound_direct_sound_set_position(
    uint64_t device, float x, float y, float z, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_set_orientation(
    uint64_t device, float fx, float fy, float fz, float ux, float uy,
    float uz, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_set_velocity(
    uint64_t device, float x, float y, float z, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_set_i3dl2_listener(
    uint64_t device, const struct chupa_halo_sound_dsound_i3dl2_listener *listener,
    size_t listener_len, uint32_t apply);
void chupa_host_halo_sound_dsound_direct_sound_do_work(void);
int32_t chupa_host_halo_sound_dsound_direct_sound_commit_deferred_settings(
    uint64_t device);
uint32_t chupa_host_halo_sound_dsound_direct_sound_get_speaker_config(
    uint64_t device);
void chupa_host_halo_sound_dsound_direct_sound_create_sound_buffer(
    uint64_t device, const struct chupa_halo_sound_dsound_buffer_desc *desc,
    size_t desc_len, struct chupa_halo_sound_dsound_handle_result *out,
    size_t out_len);
int32_t chupa_host_halo_sound_dsound_direct_sound_buffer_set_data(
    uint64_t buffer, struct chupa_halo_sound_dsound_globals *state,
    size_t state_len);
int32_t chupa_host_halo_sound_dsound_direct_sound_buffer_play(
    uint64_t buffer, uint32_t flags);
uint32_t chupa_host_halo_sound_dsound_direct_sound_buffer_release(
    uint64_t buffer);
uint32_t chupa_host_halo_sound_dsound_direct_sound_release(uint64_t device);
void chupa_host_halo_sound_dsound_direct_sound_create_sound_stream(
    uint64_t device, const struct chupa_halo_sound_dsound_stream_desc *desc,
    size_t desc_len, struct chupa_halo_sound_dsound_handle_result *out,
    size_t out_len);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_process(
    uint64_t stream, uint64_t buffer, uint32_t size, uint64_t context);
void chupa_host_halo_sound_dsound_direct_sound_stream_get_status(
    uint64_t stream, struct chupa_halo_sound_dsound_stream_status *out,
    size_t out_len);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_flush(
    uint64_t stream);
uint32_t chupa_host_halo_sound_dsound_direct_sound_stream_release(
    uint64_t stream);
void chupa_host_halo_sound_dsound_direct_sound_stop_stream(uint64_t stream);
uint32_t chupa_host_halo_sound_dsound_direct_sound_stream_get_voice_status(
    uint64_t stream);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_mode(
    uint64_t stream, uint32_t mode, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_position(
    uint64_t stream, float x, float y, float z, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_cone_orientation(
    uint64_t stream, float i, float j, float k, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_velocity(
    uint64_t stream, float i, float j, float k, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_volume(
    uint64_t stream, int32_t volume);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_frequency(
    uint64_t stream, uint32_t frequency);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_max_distance(
    uint64_t stream, float distance, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_min_distance(
    uint64_t stream, float distance, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_cone_angles(
    uint64_t stream, uint32_t inside, uint32_t outside, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_cone_outside_volume(
    uint64_t stream, int32_t volume, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_i3dl2_source(
    uint64_t stream, const struct chupa_halo_sound_dsound_i3dl2_source *source,
    size_t source_len, uint32_t apply);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_mix_bins(
    uint64_t stream, uint32_t mixbins);
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_mix_bin_volumes(
    uint64_t stream, uint32_t mixbins, const int32_t *volumes,
    size_t volumes_len);
void chupa_host_halo_sound_dsound_read_permutation(
    uint64_t permutation, struct chupa_halo_sound_dsound_permutation_info *out,
    size_t out_len);
uint64_t chupa_host_halo_sound_dsound_sound_cache_base(void);
uint32_t chupa_host_halo_sound_dsound_sound_cache_size(void);
void chupa_host_halo_sound_dsound_sound_cache_lock(uint64_t permutation);
void chupa_host_halo_sound_dsound_sound_cache_unlock(uint64_t permutation);
void chupa_host_halo_sound_dsound_audio_probe_environment_changed(
    const struct chupa_halo_sound_dsound_audio_probe_environment *environment,
    size_t environment_len);
void chupa_host_halo_sound_dsound_audio_probe_sound_started(
    int16_t channel, int16_t type_flags, uint64_t permutation, int32_t bytes,
    float gain, float obstruction, float occlusion, bool spatialized);
void chupa_host_halo_sound_dsound_dsound_error(
    int32_t result, const uint8_t *message, size_t message_len);
void chupa_host_halo_sound_dsound_interrupt_error(
    bool result_present, int32_t result, const uint8_t *message,
    size_t message_len);
void chupa_host_halo_sound_dsound_flush_interrupt_errors(void);
void chupa_host_halo_sound_dsound_log_plain_error(
    const uint8_t *message, size_t message_len);
void chupa_host_halo_sound_dsound_warn_no_channels(int16_t channel_type);
void chupa_host_halo_sound_dsound_render_debug_channels(
    const struct chupa_halo_sound_dsound_globals *state, size_t state_len);
bool chupa_host_halo_sound_dsound_debug_channels_enabled(void);

#endif
