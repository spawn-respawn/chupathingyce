/* Link-complete host boundary for the legacy Xbox DirectSound and sound
 * manager FFI exports. The native Blood runtime plays through chupa.app's
 * host audio stream (SDL/CoreAudio); these legacy entry points remain for
 * ABI compatibility and report a silent, idle device. */
#include "../sound/sound_dsound_xbox_abi.h"
#include "../sound/sound_manager_abi.h"

#include <string.h>

static uint64_t next_legacy_handle = 0x1000;

void chupa_host_halo_sound_queue(uint64_t platform, int16_t index, uint64_t permutation)
{
    (void)platform; (void)index; (void)permutation;
}

void chupa_host_halo_sound_stop(uint64_t platform, int16_t index)
{
    (void)platform; (void)index;
}

int16_t chupa_host_halo_sound_state(uint64_t platform, int16_t index)
{
    (void)platform; (void)index;
    return 0;
}

bool chupa_host_halo_sound_request(uint64_t permutation, bool load, bool reference)
{
    (void)permutation; (void)load; (void)reference;
    return true;
}

void chupa_host_halo_sound_finished(uint64_t permutation)
{
    (void)permutation;
}

void chupa_host_halo_sound_dsound_direct_sound_create(
    struct chupa_halo_sound_dsound_handle_result *out, size_t out_len)
{
    if (out && out_len >= sizeof(*out)) {
        memset(out, 0, sizeof(*out));
        out->handle = next_legacy_handle++;
        out->result = 0;
    }
}

void chupa_host_halo_sound_dsound_direct_sound_get_caps(
    uint64_t device, struct chupa_halo_sound_dsound_caps_result *out,
    size_t out_len)
{
    (void)device;
    if (out && out_len >= sizeof(*out)) {
        memset(out, 0, sizeof(*out));
        out->result = 0;
    }
}

int32_t chupa_host_halo_sound_dsound_direct_sound_set_distance_factor(uint64_t device, float factor)
{ (void)device; (void)factor; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_set_rolloff_factor(uint64_t device, float factor)
{ (void)device; (void)factor; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_download_effects_image(uint64_t device)
{ (void)device; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_set_mixbin_headroom(uint64_t device, uint32_t mask, uint32_t headroom)
{ (void)device; (void)mask; (void)headroom; return 0; }
void chupa_host_halo_sound_dsound_direct_sound_use_full_hrtf(void) {}
int32_t chupa_host_halo_sound_dsound_direct_sound_set_position(uint64_t device, float x, float y, float z, uint32_t apply)
{ (void)device; (void)x; (void)y; (void)z; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_set_orientation(
    uint64_t device, float fx, float fy, float fz, float ux, float uy,
    float uz, uint32_t apply)
{ (void)device; (void)fx; (void)fy; (void)fz; (void)ux; (void)uy; (void)uz; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_set_velocity(uint64_t device, float x, float y, float z, uint32_t apply)
{ (void)device; (void)x; (void)y; (void)z; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_set_i3dl2_listener(
    uint64_t device, const struct chupa_halo_sound_dsound_i3dl2_listener *listener,
    size_t listener_len, uint32_t apply)
{ (void)device; (void)listener; (void)listener_len; (void)apply; return 0; }
void chupa_host_halo_sound_dsound_direct_sound_do_work(void) {}
int32_t chupa_host_halo_sound_dsound_direct_sound_commit_deferred_settings(uint64_t device)
{ (void)device; return 0; }
uint32_t chupa_host_halo_sound_dsound_direct_sound_get_speaker_config(uint64_t device)
{ (void)device; return 0; }

void chupa_host_halo_sound_dsound_direct_sound_create_sound_buffer(
    uint64_t device, const struct chupa_halo_sound_dsound_buffer_desc *desc,
    size_t desc_len, struct chupa_halo_sound_dsound_handle_result *out,
    size_t out_len)
{
    (void)device; (void)desc; (void)desc_len;
    if (out && out_len >= sizeof(*out)) {
        memset(out, 0, sizeof(*out));
        out->handle = next_legacy_handle++;
        out->result = 0;
    }
}

int32_t chupa_host_halo_sound_dsound_direct_sound_buffer_set_data(
    uint64_t buffer, struct chupa_halo_sound_dsound_globals *state,
    size_t state_len)
{ (void)buffer; (void)state; (void)state_len; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_buffer_play(uint64_t buffer, uint32_t flags)
{ (void)buffer; (void)flags; return 0; }
uint32_t chupa_host_halo_sound_dsound_direct_sound_buffer_release(uint64_t buffer)
{ (void)buffer; return 0; }
uint32_t chupa_host_halo_sound_dsound_direct_sound_release(uint64_t device)
{ (void)device; return 0; }

void chupa_host_halo_sound_dsound_direct_sound_create_sound_stream(
    uint64_t device, const struct chupa_halo_sound_dsound_stream_desc *desc,
    size_t desc_len, struct chupa_halo_sound_dsound_handle_result *out,
    size_t out_len)
{
    (void)device; (void)desc; (void)desc_len;
    if (out && out_len >= sizeof(*out)) {
        memset(out, 0, sizeof(*out));
        out->handle = next_legacy_handle++;
        out->result = 0;
    }
}

int32_t chupa_host_halo_sound_dsound_direct_sound_stream_process(
    uint64_t stream, uint64_t buffer, uint32_t size, uint64_t context)
{ (void)stream; (void)buffer; (void)size; (void)context; return 0; }
void chupa_host_halo_sound_dsound_direct_sound_stream_get_status(
    uint64_t stream, struct chupa_halo_sound_dsound_stream_status *out,
    size_t out_len)
{
    (void)stream;
    if (out && out_len >= sizeof(*out)) {
        memset(out, 0, sizeof(*out));
        out->result = 0;
    }
}
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_flush(uint64_t stream)
{ (void)stream; return 0; }
uint32_t chupa_host_halo_sound_dsound_direct_sound_stream_release(uint64_t stream)
{ (void)stream; return 0; }
void chupa_host_halo_sound_dsound_direct_sound_stop_stream(uint64_t stream)
{ (void)stream; }
uint32_t chupa_host_halo_sound_dsound_direct_sound_stream_get_voice_status(uint64_t stream)
{ (void)stream; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_mode(uint64_t stream, uint32_t mode, uint32_t apply)
{ (void)stream; (void)mode; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_position(uint64_t stream, float x, float y, float z, uint32_t apply)
{ (void)stream; (void)x; (void)y; (void)z; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_cone_orientation(uint64_t stream, float i, float j, float k, uint32_t apply)
{ (void)stream; (void)i; (void)j; (void)k; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_velocity(uint64_t stream, float i, float j, float k, uint32_t apply)
{ (void)stream; (void)i; (void)j; (void)k; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_volume(uint64_t stream, int32_t volume)
{ (void)stream; (void)volume; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_frequency(uint64_t stream, uint32_t frequency)
{ (void)stream; (void)frequency; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_max_distance(uint64_t stream, float distance, uint32_t apply)
{ (void)stream; (void)distance; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_min_distance(uint64_t stream, float distance, uint32_t apply)
{ (void)stream; (void)distance; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_cone_angles(uint64_t stream, uint32_t inside, uint32_t outside, uint32_t apply)
{ (void)stream; (void)inside; (void)outside; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_cone_outside_volume(uint64_t stream, int32_t volume, uint32_t apply)
{ (void)stream; (void)volume; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_i3dl2_source(
    uint64_t stream, const struct chupa_halo_sound_dsound_i3dl2_source *source,
    size_t source_len, uint32_t apply)
{ (void)stream; (void)source; (void)source_len; (void)apply; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_mix_bins(uint64_t stream, uint32_t mixbins)
{ (void)stream; (void)mixbins; return 0; }
int32_t chupa_host_halo_sound_dsound_direct_sound_stream_set_mix_bin_volumes(
    uint64_t stream, uint32_t mixbins, const int32_t *volumes, size_t volumes_len)
{ (void)stream; (void)mixbins; (void)volumes; (void)volumes_len; return 0; }
void chupa_host_halo_sound_dsound_read_permutation(
    uint64_t permutation, struct chupa_halo_sound_dsound_permutation_info *out,
    size_t out_len)
{
    (void)permutation;
    if (out && out_len >= sizeof(*out)) memset(out, 0, sizeof(*out));
}
uint64_t chupa_host_halo_sound_dsound_sound_cache_base(void) { return 0; }
uint32_t chupa_host_halo_sound_dsound_sound_cache_size(void) { return 0; }
void chupa_host_halo_sound_dsound_sound_cache_lock(uint64_t permutation) { (void)permutation; }
void chupa_host_halo_sound_dsound_sound_cache_unlock(uint64_t permutation) { (void)permutation; }
void chupa_host_halo_sound_dsound_audio_probe_environment_changed(
    const struct chupa_halo_sound_dsound_audio_probe_environment *environment,
    size_t environment_len)
{ (void)environment; (void)environment_len; }
void chupa_host_halo_sound_dsound_audio_probe_sound_started(
    int16_t channel, int16_t type_flags, uint64_t permutation, int32_t bytes,
    float gain, float obstruction, float occlusion, bool spatialized)
{ (void)channel; (void)type_flags; (void)permutation; (void)bytes; (void)gain;
  (void)obstruction; (void)occlusion; (void)spatialized; }
void chupa_host_halo_sound_dsound_dsound_error(
    int32_t result, const uint8_t *message, size_t message_len)
{ (void)result; (void)message; (void)message_len; }
void chupa_host_halo_sound_dsound_interrupt_error(
    bool result_present, int32_t result, const uint8_t *message,
    size_t message_len)
{ (void)result_present; (void)result; (void)message; (void)message_len; }
void chupa_host_halo_sound_dsound_flush_interrupt_errors(void) {}
void chupa_host_halo_sound_dsound_log_plain_error(
    const uint8_t *message, size_t message_len)
{ (void)message; (void)message_len; }
void chupa_host_halo_sound_dsound_warn_no_channels(int16_t channel_type)
{ (void)channel_type; }
void chupa_host_halo_sound_dsound_render_debug_channels(
    const struct chupa_halo_sound_dsound_globals *state, size_t state_len)
{ (void)state; (void)state_len; }
bool chupa_host_halo_sound_dsound_debug_channels_enabled(void) { return false; }
