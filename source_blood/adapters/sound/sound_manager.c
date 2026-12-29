/* Host services for Blood playback, not a replacement for the legacy manager.
 * Only this boundary interprets platform and permutation handles as pointers. */
#include "cache/sound_cache.h"
#include "../../sound/sound_manager_abi.h"

typedef char verify_playback_handle_size[sizeof(uintptr_t) <= sizeof(uint64_t) ? 1 : -1];
typedef char verify_playback_channel_size[
    sizeof(struct chupa_halo_sound_manager_channel_datum) == 32 ? 1 : -1];

static const struct chupa_halo_sound_playback_platform *playback_platform(uint64_t handle)
{
    return (const struct chupa_halo_sound_playback_platform *)(uintptr_t)handle;
}

void chupa_host_halo_sound_queue(uint64_t platform, int16_t index, uint64_t permutation)
{
    playback_platform(platform)->queue_sound_to_channel(
        index, (struct sound_permutation *)(uintptr_t)permutation);
}

void chupa_host_halo_sound_stop(uint64_t platform, int16_t index)
{
    playback_platform(platform)->stop_channel(index);
}

int16_t chupa_host_halo_sound_state(uint64_t platform, int16_t index)
{
    return playback_platform(platform)->get_channel_state(index);
}

bool chupa_host_halo_sound_request(uint64_t permutation, bool load, bool reference)
{
    return _sound_cache_sound_request(
        (struct sound_permutation *)(uintptr_t)permutation, FALSE, load, reference) != 0;
}

void chupa_host_halo_sound_finished(uint64_t permutation)
{
    sound_cache_sound_finished((struct sound_permutation *)(uintptr_t)permutation);
}
