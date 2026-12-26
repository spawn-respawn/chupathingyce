# Engine C fallback policy

Blood is the primary implementation language for reusable engine logic. The C
files under `engine/` have one of two roles:

1. **Platform bridge** — the engine cannot own an OS/GPU/audio SDK. The C or
   Objective-C unit implements one of the headers in
   [`platform/BACKENDS.md`](platform/BACKENDS.md) (`sdl_host.c`, `sdl_audio.c`,
   `metal_renderer.m`, `vulkan_renderer.c`) or hosts an external decoder
   (`glb.c`, `glb_motion.c`, `world_catalog.c`).
2. **Fallback-only adapter** — a Blood implementation owns the policy and the C
   file routes to its `chupa_blood_*` export through a `CHUPA_BLOOD_*` macro.
   With `--with-blood` the preprocessor keeps only the adapter (and its host
   callback shims); the C body after `#else` is the unsupported-host fallback.

The standalone engine build defines one route macro per subsystem through
`tools/engine_build.py`. `tools/engine_fallback.py --check` enforces that every
routed C unit is guarded by its macro, that every paired C unit has a route,
and that every declared route is used. `blood_manifest.json` separately pins
the reference file blob ids so a C fallback change is reviewed against the
Blood implementation.

## Current inventory

- 52 C units under `engine/`: 47 routed adapters and 5 C-only bridge units
  (`sdl_host.c`, `sdl_audio.c`, `vulkan_renderer.c`, `host_kit.c`,
  `host_glb.c`; excluding Objective-C `metal_renderer.m`, which is a platform
  bridge).
- 11,055 C lines total, of which 7,431 are fallback-only (`#else` bodies not
  compiled when the route macro is defined).
- No game code is compiled into the engine archive. Halo game policy lives in
  `games/halo/` and is built as a separate consumer archive.
- The standalone C archive (`libchupa_engine.a`) still builds without Blood on
  unsupported hosts. On supported hosts `--with-blood` replaces the Blood
  modules with the `chupa.engine` package implementation through the route
  macros.

Run:

```sh
python3 tools/engine_fallback.py --check
python3 tools/engine_fallback.py --report
```
