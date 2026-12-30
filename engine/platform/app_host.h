#ifndef CHUPA_PLATFORM_APP_HOST_H
#define CHUPA_PLATFORM_APP_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C/ObjC platform connector behind chupa.app's AppHost service. The Blood
 * application launcher calls these symbols; the backend owns the window,
 * input device, renderer, audio streams and clock. */
struct chupa_app_input {
    int32_t x, y, rise;
    int32_t mouse_dx, mouse_dy;
    uint8_t jump, interact, fire, guide, walk, quit;
};

uint64_t chupa_app_open_window(const unsigned char *title, size_t title_len,
                               uint32_t width, uint32_t height, bool hidden);
void chupa_app_close_window(uint64_t host);
uint64_t chupa_app_renderer_open(uint64_t host, const void *scene,
                                 size_t scene_len, bool readback);
uint64_t chupa_app_renderer_open_skinned(uint64_t host, const void *scene,
    size_t scene_len, const unsigned char *skin, size_t skin_len,
    uint16_t joint_count, bool readback);
bool chupa_app_renderer_draw(uint64_t renderer, float eye_x, float eye_y,
                             float eye_z, float yaw, float pitch, float fov,
                             float near_z, float far_z, const void *poses,
                             size_t pose_count);
bool chupa_app_renderer_capture(uint64_t renderer, float eye_x, float eye_y,
                                float eye_z, float yaw, float pitch, float fov,
                                float near_z, float far_z, const void *poses,
                                size_t pose_count, const unsigned char *path,
                                size_t path_len);
void chupa_app_renderer_close(uint64_t renderer);
uint64_t chupa_app_now_ns(void);
void chupa_app_yield_ms(uint32_t milliseconds);
void chupa_app_poll_input(struct chupa_app_input *out, size_t out_len);
bool chupa_app_audio_open(void);
uint64_t chupa_app_audio_stream(uint32_t rate, uint32_t channels);
bool chupa_app_audio_play(uint64_t handle, const int16_t *pcm, size_t samples);
void chupa_app_audio_close(uint64_t handle);
void chupa_app_audio_device_close(void);
bool chupa_app_file_write(const unsigned char *path, size_t path_len,
                          const unsigned char *data, size_t data_len);
int64_t chupa_app_file_read(const unsigned char *path, size_t path_len,
                            unsigned char *out, size_t out_len);

#endif
