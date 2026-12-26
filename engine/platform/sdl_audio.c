/* SDL3 audio device bridge. The policy (voices, mixing, gain) lives in
 * engine/audio; this file only opens the device and submits PCM. */
#include "host_audio.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

struct chupa_audio_stream
{
	SDL_AudioStream *stream;
};

static SDL_AudioDeviceID audio_device;

int chupa_audio_device_open(void)
{
	if (audio_device)
		return 1;
	if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
		return 0;
	audio_device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
	return audio_device != 0;
}

void chupa_audio_device_close(void)
{
	if (audio_device)
		SDL_CloseAudioDevice(audio_device);
	audio_device = 0;
}

struct chupa_audio_stream *chupa_audio_stream_open(uint32_t rate, uint32_t channels)
{
	if (!audio_device || (channels != 1 && channels != 2) ||
		(rate != 22050 && rate != 44100))
		return NULL;
	SDL_AudioSpec spec = {.format = SDL_AUDIO_S16, .channels = (int)channels, .freq = (int)rate};
	SDL_AudioStream *raw = SDL_CreateAudioStream(&spec, NULL);
	if (!raw || !SDL_BindAudioStream(audio_device, raw))
	{
		if (raw)
			SDL_DestroyAudioStream(raw);
		return NULL;
	}
	struct chupa_audio_stream *result = calloc(1, sizeof(*result));
	if (!result)
	{
		SDL_DestroyAudioStream(raw);
		return NULL;
	}
	result->stream = raw;
	return result;
}

int chupa_audio_stream_play(struct chupa_audio_stream *stream, const int16_t *pcm, size_t samples)
{
	if (!stream || !stream->stream || !pcm || samples == 0)
		return 0;
	if (!SDL_ClearAudioStream(stream->stream) ||
		!SDL_PutAudioStreamData(stream->stream, pcm, (int)(samples * sizeof(int16_t))) ||
		!SDL_FlushAudioStream(stream->stream))
		return 0;
	return 1;
}

void chupa_audio_stream_close(struct chupa_audio_stream *stream)
{
	if (!stream)
		return;
	if (stream->stream)
		SDL_DestroyAudioStream(stream->stream);
	free(stream);
}
