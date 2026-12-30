#pragma GCC visibility push(hidden)
/* Thin platform host for the Blood-owned native game. Owns only SDL window,
 * input device polling, SDL audio streams and the ObjC Metal backend calls. */
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_host.h"
#include "sdl_host.h"
#include "host_audio.h"
#include "../render/renderer3.h"

_Static_assert(sizeof(struct chupa_draw_pose) == 80, "draw pose ABI");

static void copy_path(const unsigned char *bytes, size_t len, char *out, size_t cap)
{
    if (!out || !cap) return;
    size_t take = len < cap - 1 ? len : cap - 1;
    if (bytes && take) memcpy(out, bytes, take);
    out[take] = 0;
}

uint64_t chupa_app_open_window(const unsigned char *title, size_t title_len,
    uint32_t width, uint32_t height, bool hidden)
{
    char name[256];
    copy_path(title, title_len, name, sizeof(name));
    const char *window_size = SDL_getenv("CHUPA_WINDOW_SIZE");
    if (window_size)
    {
        unsigned w = 0, h = 0;
        if (sscanf(window_size, "%ux%u", &w, &h) == 2 && w > 0 && h > 0)
        {
            width = w;
            height = h;
        }
    }
    struct chupa_host *host = chupa_host_open_3d_ex(name,
        (int)width, (int)height, hidden);
    if (!host) return 0;
    chupa_host_relative_mouse(host, true);
    return (uint64_t)(uintptr_t)host;
}

void chupa_app_close_window(uint64_t host)
{
    if (host) chupa_host_close((struct chupa_host *)(uintptr_t)host);
}

uint64_t chupa_app_renderer_open(uint64_t host, const void *scene, size_t scene_len,
                                    bool readback)
{
    if (!host || !scene || scene_len == 0) return 0;
    return (uint64_t)(uintptr_t)chupa_renderer3_scene(
        (struct chupa_host *)(uintptr_t)host,
        (const struct chupa_scene3 *)scene, readback);
}

uint64_t chupa_app_renderer_open_skinned(uint64_t host, const void *scene,
    size_t scene_len, const unsigned char *skin, size_t skin_len,
    uint16_t joint_count, bool readback)
{
    if (!host || !scene || scene_len == 0 || !skin || skin_len == 0 ||
        joint_count == 0 || joint_count > 60 ||
        skin_len % sizeof(struct chupa_influence) != 0) return 0;
    struct chupa_skin_stream stream = {
        (const struct chupa_influence *)skin,
        skin_len / sizeof(struct chupa_influence), joint_count };
    return (uint64_t)(uintptr_t)chupa_renderer3_skinned(
        (struct chupa_host *)(uintptr_t)host,
        (const struct chupa_scene3 *)scene, stream, readback);
}

bool chupa_app_renderer_draw(uint64_t renderer, float eye_x, float eye_y, float eye_z,
    float yaw, float pitch, float fov, float near_z, float far_z,
    const void *poses, size_t pose_count)
{
    if (!renderer) return false;
    struct chupa_camera3 camera = {{eye_x, eye_y, eye_z}, yaw, pitch, fov, near_z, far_z};
    return chupa_renderer3_draw_poses((struct chupa_renderer3 *)(uintptr_t)renderer,
        camera, (const struct chupa_draw_pose *)poses, pose_count, NULL);
}

bool chupa_app_renderer_capture(uint64_t renderer, float eye_x, float eye_y, float eye_z,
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

void chupa_app_renderer_close(uint64_t renderer)
{
    if (renderer)
        chupa_renderer3_close((struct chupa_renderer3 *)(uintptr_t)renderer);
}

uint64_t chupa_app_now_ns(void)
{
    return SDL_GetTicksNS();
}

void chupa_app_yield_ms(uint32_t milliseconds)
{
    SDL_Delay(milliseconds);
}

void chupa_app_poll_input(struct chupa_app_input *out, size_t out_len)
{
    if (!out || out_len == 0) return;
    struct chupa_app_input result = {0};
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
#ifndef CHUPA_APP_SEPARATE_ESCAPE
        result.quit |= keys[SDL_SCANCODE_ESCAPE];
#endif
    }
    out[0] = result;
}

bool chupa_app_audio_open(void)
{
    return chupa_audio_device_open() != 0;
}

uint64_t chupa_app_audio_stream(uint32_t rate, uint32_t channels)
{
    return (uint64_t)(uintptr_t)chupa_audio_stream_open(rate, channels);
}

bool chupa_app_audio_play(uint64_t handle, const int16_t *pcm, size_t pcm_len)
{
    return chupa_audio_stream_play((struct chupa_audio_stream *)(uintptr_t)handle,
                                   pcm, pcm_len) != 0;
}

void chupa_app_audio_close(uint64_t handle)
{
    chupa_audio_stream_close((struct chupa_audio_stream *)(uintptr_t)handle);
}

void chupa_app_audio_device_close(void)
{
    chupa_audio_device_close();
}

bool chupa_app_file_write(const unsigned char *path, size_t path_len,
    const unsigned char *data, size_t data_len)
{
    char file[4096];
    copy_path(path, path_len, file, sizeof(file));
    if (!file[0]) return false;
    FILE *stream = fopen(file, "wb");
    if (!stream) return false;
    bool ok = data_len == 0 || fwrite(data, 1, data_len, stream) == data_len;
    if (fclose(stream) != 0) ok = false;
    return ok;
}

int64_t chupa_app_file_read(const unsigned char *path, size_t path_len,
    unsigned char *out, size_t out_len)
{
    char file[4096];
    copy_path(path, path_len, file, sizeof(file));
    if (!file[0] || (!out && out_len)) return -1;
    FILE *stream = fopen(file, "rb");
    if (!stream) return -1;
    size_t count = out_len ? fread(out, 1, out_len, stream) : 0;
    int extra = fgetc(stream);
    fclose(stream);
    if (extra != EOF) return -2;
    return (int64_t)count;
}
