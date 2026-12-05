# Halo asset pipeline

- `cache/cache_files*.c` loads maps, dispatches I/O, and drives the existing
  decompression jobs.
- `cache/predicted_resources.c`, `xbox_texture_cache.c`, and
  `xbox_sound_cache.c` own Halo's resource prediction and runtime residency.
- `bitmaps/` owns Halo bitmap groups, conversion, and image import/export.

This code is built with Halo's guest ABI. The forwarding headers in
`source/cache/` and `source/bitmaps/` preserve existing include paths.
Bundled libtiff and S3TC sources stay in their original directories. Halo's
tag definitions and compatibility adapters are in `../tags/` and
`../compatibility/`, respectively. Host I/O, GPU uploads, and audio playback
still live in the ports.

For new format-independent loaders, use [`engine/assets/`](../../../engine/assets/README.md).
It provides checked sources and a synchronous cache, not a replacement for
the Xbox streaming scheduler.
