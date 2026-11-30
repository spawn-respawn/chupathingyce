/* The Metal renderer's platform-layer hooks (sdl_platform.c, metal_host.m):
   the window's layer, its display sync and the display.max_fps limit. */
#ifndef HALO_METAL_PLATFORM_H
#define HALO_METAL_PLATFORM_H

/* metal_host.m */
int macos_metal_attach(void *window);
void macos_metal_set_vsync(int vsync);
/* Native front-end hooks (metal_compat.c). */
int platform_renderer_metal(void);
int platform_fixed_timestep(void);
void platform_clock_frame(void);
void platform_quiescence_wait(void);

/* metal_frame_limit.c: called once a frame, after gpu_present. */
void platform_video_frame_limit(void);
#endif
