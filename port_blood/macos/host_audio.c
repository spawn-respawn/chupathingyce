#include <stdbool.h>
#include <stdint.h>
#pragma GCC visibility push(hidden)
#include "../../../engine/platform/sdl_audio.c"
#include <limits.h>

/* The Blood host handle wraps an opaque stream, not an SDL_AudioStream *.
 * Unlike the legacy whole-clip call, appending never clears pending audio. */
int32_t chupa_audio_queued_bytes(uint64_t handle)
{
    struct chupa_audio_stream *stream = (struct chupa_audio_stream *)(uintptr_t)handle;
    return stream ? SDL_GetAudioStreamQueued(stream->stream) : -1;
}

bool chupa_audio_append(uint64_t handle, const int16_t *pcm, size_t samples)
{
    struct chupa_audio_stream *stream = (struct chupa_audio_stream *)(uintptr_t)handle;
    if (!stream || !pcm || !samples || samples > INT_MAX / sizeof(*pcm)) {
        return false;
    }
    return SDL_PutAudioStreamData(stream->stream, pcm, (int)(samples * sizeof(*pcm)));
}

/* Signal end of input so SDL can resample the last partial audio block. */
bool chupa_audio_flush(uint64_t handle)
{
    struct chupa_audio_stream *stream = (struct chupa_audio_stream *)(uintptr_t)handle;
    return stream && SDL_FlushAudioStream(stream->stream);
}
