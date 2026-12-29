# Halo asset pipeline

- `cache/cache_files*.c` loads maps, dispatches I/O, and drives the existing
  decompression jobs.
- `cache/predicted_resources.c`, `xbox_texture_cache.c`, and
  `xbox_sound_cache.c` own Halo's resource prediction and runtime residency.
- `bitmaps/` owns Halo bitmap groups, conversion, and image import/export.

These legacy modules are built with Halo's guest ABI. The forwarding headers in
`source/cache/` and `source/bitmaps/` preserve existing include paths.
Bundled libtiff and S3TC sources stay in their original directories. Halo's
tag definitions and compatibility adapters are in `../tags/` and
`../compatibility/`, respectively. Host I/O, GPU uploads, and audio playback
still live in the ports.

The host C11 `media/` catalogs consume native KTX2 and WAV metadata directly.
The converted shell also populates the same records from v5 tags. Only the
transitional readers declare the v5 constructors; the native headers do not
import tag or shell definitions. With `--with-blood`, the v5 bitmap catalog
and BC/texel texture decoding are provided by Blood modules in `media/v5` and
`engine/render`; the C files remain the fallback and differential references.
`v5/sample_catalog.blood` decodes v5 sound definitions and permutation records
(pitch ranges, codecs, bank offsets and terminal links) with `sample_catalog.c`
as the fallback adapter; `v5/texture.blood` also packs authored v5 bitmaps into RGBA8 KTX2 and preserves
linear 2D DXT1 records as BC1 KTX2 for the sidecar path, with
`v5/blood_texture.c` as the narrow ownership bridge. `v5/bsp_catalog.blood`,
`v5/model_catalog.blood` and `v5/object_catalog.blood` own the corresponding v5
catalog validation and decoding; their C adapters retain the fallback paths.
`v5/bsp_geometry.blood` extracts renderable BSP primitives, material/lightmap
references and engine-space vertex/index streams into the packed `CGEO` blob.
`v5/glb.blood` and `v5/blood_glb.c` assemble the Blood-native GLB, embedding
RGBA8 KTX2 base maps and lightmaps while resolving environment/model shader
map scales; the authored BC1 KTX2 sidecar remains available separately.
`v5/world_geometry.blood` bakes static scenario model placements and the
active static sky model into the combined world geometry,
`v5/collision_hulls.blood` exports `coll` CBSP hulls,
`v5/world_environment.blood` emits BSP planes/zones/volumes/suns/lights,
particle/weather streams and sky rotation clips, and
`v5/world_spawns.blood` emits filtered scenario starting locations;
`v5/world_encounter.blood` writes the compact encounter `objects.json`;
`v5/world_live.blood` and `v5/live_glb.blood` add dynamic/skinned netgame
placements, inverse-bind joint palettes, `CHUPA_bindings_1` and `CHUPA_rigs_1`;
`v5/glb_shader.blood` and `v5/glb_surface.blood` emit advanced shader materials, detail/Chicago program streams, derived baked/glow textures, bump/reflection/motion/blend effects and fog; `v5/object_catalog_full.blood` writes the full offline Xbox object-schema
catalog and node-local hull digests; and `v5/manifest.blood` writes SHA-256
world catalogs binding geometry, collision, spawns, objects and the validated
`hulls.bin` catalog for the existing world loaders.

For new format-independent loaders, use [`engine/assets/`](../../../engine/assets/README.md).
It provides checked sources and a synchronous cache, not a replacement for
the Xbox streaming scheduler.
