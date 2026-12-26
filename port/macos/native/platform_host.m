/* Thin platform host for the Blood-owned native game. Owns only SDL window,
 * input device polling, SDL audio streams and the ObjC Metal backend calls. */
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC visibility push(hidden)
#include "../../../source/platform/sdl_host.h"
#include "../../../source/render/renderer3.h"

_Static_assert(sizeof(struct chupa_draw_pose) == 80, "draw pose ABI");

typedef struct NativeInput {
    int32_t x, y, rise;
    int32_t mouse_dx, mouse_dy;
    uint8_t jump, interact, fire, guide, walk, quit;
} NativeInput;

typedef struct NativeAudioStream {
    SDL_AudioStream *stream;
} NativeAudioStream;

static SDL_AudioDeviceID native_device;

static void copy_path(const unsigned char *bytes, size_t len, char *out, size_t cap)
{
    if (!out || !cap) return;
    size_t take = len < cap - 1 ? len : cap - 1;
    if (bytes && take) memcpy(out, bytes, take);
    out[take] = 0;
}

uint64_t chupa_native_open_window(const unsigned char *title, size_t title_len,
    uint32_t width, uint32_t height, bool hidden)
{
    char name[256];
    copy_path(title, title_len, name, sizeof(name));
    struct chupa_host *host = chupa_host_open_3d_ex(name,
        (int)width, (int)height, hidden);
    if (!host) return 0;
    chupa_host_relative_mouse(host, true);
    return (uint64_t)(uintptr_t)host;
}

void chupa_native_close_window(uint64_t host)
{
    if (host) chupa_host_close((struct chupa_host *)(uintptr_t)host);
}

uint64_t chupa_native_renderer_open(uint64_t host, const void *scene, size_t scene_len,
                                    bool readback)
{
    if (!host || !scene || scene_len == 0) return 0;
    return (uint64_t)(uintptr_t)chupa_renderer3_scene(
        (struct chupa_host *)(uintptr_t)host,
        (const struct chupa_scene3 *)scene, readback);
}

bool chupa_native_renderer_draw(uint64_t renderer, float eye_x, float eye_y, float eye_z,
    float yaw, float pitch, float fov, float near_z, float far_z,
    const void *poses, size_t pose_count)
{
    if (!renderer) return false;
    struct chupa_camera3 camera = {{eye_x, eye_y, eye_z}, yaw, pitch, fov, near_z, far_z};
    return chupa_renderer3_draw_poses((struct chupa_renderer3 *)(uintptr_t)renderer,
        camera, (const struct chupa_draw_pose *)poses, pose_count, NULL);
}

bool chupa_native_renderer_capture(uint64_t renderer, float eye_x, float eye_y, float eye_z,
    float yaw, float pitch, float fov, float near_z, float far_z,
    const void *poses, size_t pose_count,
    const unsigned char *path, size_t path_len)
{
    if (!renderer || !path || !path_len) return false;
    char file[4096];
    copy_path(path, path_len, file, sizeof(file));
    struct chupa_camera3 camera = {{eye_x, eye_y, eye_z}, yaw, pitch, fov, near_z, far_z};
    return chupa_renderer3_capture_poses((struct chupa_renderer3 *)(uintptr_t)renderer,
        camera, (const struct chupa_draw_pose *)poses, pose_count, file);
}

void chupa_native_renderer_close(uint64_t renderer)
{
    if (renderer)
        chupa_renderer3_close((struct chupa_renderer3 *)(uintptr_t)renderer);
}

uint64_t chupa_native_now_ns(void)
{
    return SDL_GetTicksNS();
}

void chupa_native_yield_ms(uint32_t milliseconds)
{
    SDL_Delay(milliseconds);
}

void chupa_native_poll_input(NativeInput *out, size_t out_len)
{
    if (!out || out_len == 0) return;
    NativeInput result = {0};
    SDL_Event event;
    for (unsigned i = 0; i < 256 && SDL_PollEvent(&event); i++) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            result.quit = 1;
    }
    int count = 0;
    const bool *keys = SDL_GetKeyboardState(&count);
    float dx = 0, dy = 0;
    SDL_MouseButtonFlags buttons = SDL_GetRelativeMouseState(&dx, &dy);
    result.mouse_dx = (int32_t)dx;
    result.mouse_dy = (int32_t)dy;
    if (keys) {
        result.x = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) -
                   (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]);
        result.y = (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]) -
                   (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]);
        result.rise = (keys[SDL_SCANCODE_E] ? 1 : 0) - (keys[SDL_SCANCODE_Q] ? 1 : 0);
        result.jump = keys[SDL_SCANCODE_SPACE];
        result.interact = keys[SDL_SCANCODE_E];
        result.fire = (buttons & SDL_BUTTON_MASK(SDL_BUTTON_LEFT)) != 0;
        result.guide = keys[SDL_SCANCODE_F9];
        result.walk = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
        result.quit |= keys[SDL_SCANCODE_ESCAPE];
    }
    out[0] = result;
}

bool chupa_native_audio_open(void)
{
    if (native_device) return true;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    native_device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    return native_device != 0;
}

uint64_t chupa_native_audio_stream(uint32_t rate, uint32_t channels)
{
    if (!native_device || (channels != 1 && channels != 2) ||
        (rate != 22050 && rate != 44100)) return 0;
    SDL_AudioSpec spec = {.format = SDL_AUDIO_S16, .channels = (int)channels, .freq = (int)rate};
    SDL_AudioStream *stream = SDL_CreateAudioStream(&spec, NULL);
    if (!stream || !SDL_BindAudioStream(native_device, stream)) {
        if (stream) SDL_DestroyAudioStream(stream);
        return 0;
    }
    NativeAudioStream *result = calloc(1, sizeof(*result));
    if (!result) {
        SDL_DestroyAudioStream(stream);
        return 0;
    }
    result->stream = stream;
    return (uint64_t)(uintptr_t)result;
}

bool chupa_native_audio_play(uint64_t handle, const int16_t *pcm, size_t pcm_len)
{
    NativeAudioStream *stream = (NativeAudioStream *)(uintptr_t)handle;
    if (!stream || !stream->stream || !pcm || pcm_len == 0) return false;
    if (!SDL_ClearAudioStream(stream->stream) ||
        !SDL_PutAudioStreamData(stream->stream, pcm, (int)(pcm_len * sizeof(int16_t))) ||
        !SDL_FlushAudioStream(stream->stream)) return false;
    return true;
}

void chupa_native_audio_close(uint64_t handle)
{
    NativeAudioStream *stream = (NativeAudioStream *)(uintptr_t)handle;
    if (!stream) return;
    if (stream->stream) SDL_DestroyAudioStream(stream->stream);
    free(stream);
}

void chupa_native_audio_device_close(void)
{
    if (native_device) SDL_CloseAudioDevice(native_device);
    native_device = 0;
}
