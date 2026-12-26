# Engine backend contract

`engine/platform/backends.json` is canonical;
`python3 tools/engine_backends.py --check` verifies every listed header
exists, declares its symbols and that an implementation under `engine/`
defines them. Regenerate this file with `--update` after review.

## Decision

**thin-c-objc-platform-bridges** — Blood owns the reusable engine policy and data formats. Window creation, device input, GPU command submission, audio device output and image decode remain thin C/Objective-C bridges so unsupported hosts keep a working C fallback and each platform can supply its native implementation. The engine never links a specific windowing, GPU or audio SDK.

Consequences:

- Reusable subsystems (`engine/ai`, `engine/physics`, `engine/render`,
  `engine/audio`, `engine/assets`, `engine/simulation`, ...) stay pure
  Blood or standalone C11 and never include SDL, Metal, Vulkan or OS SDKs.
- The standalone archive (`build/engine/libchupa_engine.a`,
  `configure.py --engine-only`) contains `engine/` C sources except the
  `engine/platform/` bridges; a game target supplies the bridges it needs.
- Every backend operation has a C header contract under `engine/`. A
  Blood host calls it through a documented `extern service` in its own
  package (for example `NativeHost` in `games/halo/native/host.blood`);
  a C host links the C bridge directly.
- Backend-specific SDK types stay out of the headers: `sdl_host.h` and
  `host_audio.h` expose opaque handles and plain data; `renderer3.h`
  exposes scene buffers and poses; `glb.h` exposes imported scene data.

## Contract headers

| Contract | Header | Bridge sources | Symbols |
| --- | --- | --- | ---: |
| window-input-time | `engine/platform/sdl_host.h` | `engine/platform/sdl_host.c` | 13 |
| scene-renderer | `engine/render/renderer3.h` | `engine/platform/renderer_open.inc`, `engine/platform/metal_renderer.m`, `engine/platform/vulkan_renderer.c` | 10 |
| audio-device | `engine/platform/host_audio.h` | `engine/platform/sdl_audio.c` | 5 |
| scene-import | `engine/platform/glb.h` | `engine/platform/glb.c`, `engine/platform/glb_motion.c` | 9 |
| world-catalog-io | `engine/platform/world_catalog.h` | `engine/platform/world_catalog.c` | 1 |
| application-host | `engine/platform/app_host.h` | `engine/platform/app_host.m` | 14 |

### window-input-time

Header: `engine/platform/sdl_host.h`

- `chupa_host_open`
- `chupa_host_open_3d`
- `chupa_host_open_3d_ex`
- `chupa_host_relative_mouse`
- `chupa_host_title`
- `chupa_host_close`
- `chupa_host_error`
- `chupa_host_poll`
- `chupa_host_now_ns`
- `chupa_host_yield`
- `chupa_host_clear`
- `chupa_host_box`
- `chupa_host_present`

### scene-renderer

Header: `engine/render/renderer3.h`

- `chupa_renderer3_skinned`
- `chupa_renderer3_draw_poses`
- `chupa_renderer3_scene`
- `chupa_renderer3_stats`
- `chupa_renderer3_open`
- `chupa_renderer3_draw`
- `chupa_renderer3_draw_at`
- `chupa_renderer3_capture_poses`
- `chupa_renderer3_capture`
- `chupa_renderer3_close`

### audio-device

Header: `engine/platform/host_audio.h`

- `chupa_audio_device_open`
- `chupa_audio_device_close`
- `chupa_audio_stream_open`
- `chupa_audio_stream_play`
- `chupa_audio_stream_close`

### scene-import

Header: `engine/platform/glb.h`

- `chupa_glb_load`
- `chupa_glb_source`
- `chupa_glb_memory`
- `chupa_glb_memory_images`
- `chupa_glb_load_images`
- `chupa_glb_free`
- `chupa_glb_load_motion`
- `chupa_glb_motion_free`
- `chupa_glb_sample`

### world-catalog-io

Header: `engine/platform/world_catalog.h`

- `world_load`

### application-host

Header: `engine/platform/app_host.h`

- `chupa_app_open_window`
- `chupa_app_close_window`
- `chupa_app_renderer_open`
- `chupa_app_renderer_draw`
- `chupa_app_renderer_capture`
- `chupa_app_renderer_close`
- `chupa_app_now_ns`
- `chupa_app_yield_ms`
- `chupa_app_poll_input`
- `chupa_app_audio_open`
- `chupa_app_audio_stream`
- `chupa_app_audio_play`
- `chupa_app_audio_close`
- `chupa_app_audio_device_close`

## SDK inputs (host-only)

Only host targets add these dependencies; the engine archive never does:

- SDL3 video, input and audio (engine/platform/sdl_host.c, sdl_audio.c)
- Metal / Objective-C (engine/platform/metal_renderer.m, engine/platform/shaders)
- Vulkan / SPIR-V (engine/platform/vulkan_renderer.c, engine/platform/shaders)
- stb_image for PNG/JPEG fallback (host bridge only; KTX2 decodes in Blood)
