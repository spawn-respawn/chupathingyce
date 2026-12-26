#include "sound.h"
#include "controls.h"
#include <SDL3/SDL.h>
#include "../../../port/linux/game/content_bytes.h"
#include "../../audio/ima_adpcm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const files[CUE_COUNT] = {
    "cursor", "accept", "back", "error", "intro", "music", "pickup", "shot", "hit", "empty"
};
struct clip {
    int16_t *samples;
    int bytes;
    SDL_AudioStream *stream;
};
static struct clip clips[CUE_COUNT];
static SDL_AudioDeviceID device;

static bool decode(const unsigned char *data, size_t size, struct clip *clip)
{
    if (size < 12 || size > 16*1024*1024 || memcmp(data,"XAD1",4)) return false;
    unsigned rate = content_u32le(data+4), channels = content_u32le(data+8);
    if ((channels != 1 && channels != 2) || (rate != 22050 && rate != 44100)) return false;
    unsigned stride = channels*CHUPA_XBOX_ADPCM_BYTES_PER_CHANNEL;
    unsigned samples = channels*CHUPA_XBOX_ADPCM_FRAMES_PER_BLOCK;
    size_t count = (size-12)/stride;
    if (!count || (size-12)%stride) return false;
    clip->bytes = (int)(count*samples*sizeof(int16_t));
    clip->samples = malloc((size_t)clip->bytes);
    if (!clip->samples) return false;
    for (size_t i=0; i<count; i++) {
        if (!chupa_xbox_adpcm_decode_block(data+12+i*stride,stride,channels,clip->samples+i*samples,samples))
            return false;
    }
    SDL_AudioSpec spec = {.format=SDL_AUDIO_S16,.channels=(int)channels,.freq=(int)rate};
    clip->stream = SDL_CreateAudioStream(&spec,NULL);
    return clip->stream && SDL_BindAudioStream(device,clip->stream);
}

void sound_close(void)
{
    for (int i=0; i<CUE_COUNT; i++) {
        if (clips[i].stream) SDL_DestroyAudioStream(clips[i].stream);
        free(clips[i].samples);
        clips[i] = (struct clip){0};
    }
    if (device) SDL_CloseAudioDevice(device);
    device = 0;
}

void sound_play(enum cue cue)
{
    struct clip *clip = &clips[cue];
    if (!clip->stream) return;
    if (!SDL_ClearAudioStream(clip->stream) || !SDL_PutAudioStreamData(clip->stream,clip->samples,clip->bytes) ||
        !SDL_FlushAudioStream(clip->stream)) fprintf(stderr,"audio playback: %s\n",SDL_GetError());
}

void sound_update(void)
{
    if (!device) return;
    for (int i=0; i<CUE_COUNT; i++) {
        float volume = i == TITLE_INTRO || i == TITLE_MUSIC ? prefs.music : prefs.effects;
        if (clips[i].stream) SDL_SetAudioStreamGain(clips[i].stream,prefs.volume*volume);
    }
    struct clip *intro = &clips[TITLE_INTRO], *loop = &clips[TITLE_MUSIC];
    if (intro->stream && SDL_GetAudioStreamQueued(intro->stream) < 44100 &&
        !SDL_PutAudioStreamData(intro->stream,loop->samples,loop->bytes))
        fprintf(stderr,"audio loop: %s\n",SDL_GetError());
}

/* Require non-silent PCM and consumption by the SDL device, not just a successful open. */
bool sound_check_music(void)
{
    struct clip *intro = &clips[TITLE_INTRO];
    if (!intro->stream) return false;
    int peak = 0;
    for (int i=0; i<intro->bytes/2; i++) {
        int level = abs((int)intro->samples[i]);
        if (level > peak) peak = level;
    }
    int before = SDL_GetAudioStreamQueued(intro->stream);
    for (int i=0; i<100; i++) {
        SDL_Delay(10);
        int after = SDL_GetAudioStreamQueued(intro->stream);
        if (peak > 0 && after >= 0 && after < before) {
            printf("Title music: %s, PCM peak %d, %d frames consumed\n",
                   SDL_GetCurrentAudioDriver(),peak,(before-after)/4);
            return true;
        }
    }
    return false;
}

bool sound_open(const char *directory, bool menu)
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !(device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,NULL))) {
        fprintf(stderr,"Audio unavailable: %s\n",SDL_GetError());
        return false;
    }
    for (int i=menu ? MENU_CURSOR : GAME_PICKUP; i<(menu ? GAME_PICKUP : CUE_COUNT); i++) {
        char path[4096];
        int n = snprintf(path,sizeof(path),"%s/frontend/%s.xad",directory,files[i]);
        size_t size = 0;
        void *data = n > 0 && (size_t)n < sizeof(path) ? SDL_LoadFile(path,&size) : NULL;
        bool ok = data && decode(data,size,&clips[i]);
        SDL_free(data);
        if (!ok) {
            fprintf(stderr,"Missing or invalid converted audio: %s\n",path);
            sound_close();
            return false;
        }
    }
    if (menu) {
        /* Respect the configured music level from the first decoded frame. */
        SDL_SetAudioStreamGain(clips[TITLE_INTRO].stream,prefs.volume*prefs.music);
        sound_play(TITLE_INTRO);
        if (SDL_GetAudioStreamQueued(clips[TITLE_INTRO].stream) <= 0) {
            sound_close();
            return false;
        }
    }
    sound_update();
    return true;
}
