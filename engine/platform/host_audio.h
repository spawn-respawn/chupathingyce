#ifndef CHUPA_PLATFORM_HOST_AUDIO_H
#define CHUPA_PLATFORM_HOST_AUDIO_H

#include <stddef.h>
#include <stdint.h>

/* Backend-neutral audio device boundary. The host owns the device and stream
 * lifetimes; callers close every stream before closing the device. Rates are
 * the 22050/44100 stereo or mono streams the mixer can feed. A play call
 * presents one complete PCM buffer (int16 samples, interleaved when stereo). */
int chupa_audio_device_open(void);
void chupa_audio_device_close(void);
struct chupa_audio_stream *chupa_audio_stream_open(uint32_t rate, uint32_t channels);
int chupa_audio_stream_play(struct chupa_audio_stream *stream, const int16_t *pcm, size_t samples);
void chupa_audio_stream_close(struct chupa_audio_stream *stream);

#endif
