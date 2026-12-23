# Blood migration roadmap

This is a dependency-ordered implementation plan, not a promise that every format or platform is already supported. The existing C engine and Python/C conversion tools remain compatibility references and platform fallbacks while Blood compiler and runtime coverage is established. Keep `engine/BLOOD.md` benchmark tables as historical measurements; optimization is deferred.

## Source audit and boundaries

| Area | Reusable responsibility | Game-specific responsibility / current location | Migration dependency |
|---|---|---|---|
| `engine/core`, `memory` | deterministic utilities, bounded allocation, handles, queues, pools | Halo layouts/growth policies remain under `games/halo` | Blood values, checked arithmetic, storage ownership |
| `engine/serialization`, `assets` | bounded byte readers/writers, endian conversion, hashes, source/cache, validation | Xbox v5 banks, tag layouts, compression and references in `tools/halo_import/import.c` and `games/halo/assets/media/v5` | serialization first; then file effect/bridge and C/Python differential fixtures |
| `tools/halo_levels.py`, `world_catalog.py`, `world_loader.py`, `halo_world.py`, `halo_glb.py` | native asset records, catalog, manifests, generic geometry/material decoding | Halo tag interpretation, BSP semantics, game object policy | reader, typed records, geometry/material primitives |
| `engine/physics`, `render`, `animation` | collision queries, scene packets, pose and backend-neutral resources | tag/BSP extraction and GPU/OS calls in Halo/platform adapters | validated assets/world representation |
| `engine/audio`, `input`, `network`, `platform` | policy and bounded resource lifecycle | SDL, Metal/Vulkan/bgfx, FFmpeg and OS bindings remain thin bridges | capabilities/effects and subsystem interfaces |
| `games/halo/`, `source/`, `port/` | consumers to adapt, not reusable dependencies | gameplay, Xbox addresses/ABI, tag schemas, network rules and legacy executable | preserve C fallback and compatibility tests throughout |

`tools/halo_import/import.c` is a concrete first conversion workload: it validates Xbox v5 bank framing, decompresses the body, resolves tag blocks and resource ranges, emits `pixels`/`samples`/`structures`/`tags` banks and a hashed index. This logic is Halo-specific; bounded decoding, endian-safe scalar access, checked ranges, hashing and output writing are reusable. Python utilities in `tools/halo_levels.py`, `tools/world_catalog.py` and related `tools/halo_*` modules likewise mix generic GLB/catalog operations with Halo extraction policy and should be split at data-format boundaries, not mechanically ported wholesale.

## Checkpoints

1. **Core, memory, serialization (now):** Blood bounded reader/writer over caller-owned bytes; explicit endian and widths; checked range arithmetic; CRC/hash differential tests. Keep C APIs as adapters/fallbacks. Establish a Blood test and build path.
2. **Asset infrastructure and importer:** native source/catalog/manifest and validation APIs; port v5 bank header/body/resource validation and output framing, retaining decompression behind a narrow native bridge if unsupported. Differentially compare bank bytes, index hashes and rejection cases with `chupa-import`.
3. **Native world/assets:** typed handles, geometry/collision/material/texture/lightmap/model/audio records and checked loading; connect converter outputs to the standalone loader without legacy tag structs.
4. **Entities/state/checkpoints:** generation-aware handles, state transitions and versioned save/checkpoint codecs; compare Halo save semantics and deterministic replay.
5. **Physics/collision:** validated collision BSP assets and fixed-step simulation; preserve existing BSP query behavior and collision regression tests.
6. **Animation:** validated rigs/clips and sampling, then adapter integration and differential pose tests.
7. **Rendering:** scene submission and resource policy in Blood, thin Metal/Vulkan/bgfx bridges; retain visual regression gates.
8. **Audio/network:** Blood-owned resource and simulation policy with codec/device/transport bridges; preserve packet and sound compatibility.
9. **AI/navigation and integration:** reusable primitives, then standalone simulation and game-defined behavior. Keep original Halo executable operational.
10. **Optimization:** only after native workloads and profiling exist; preserve all historical baselines and measurement scripts.

Each checkpoint should build on supported hosts, have malformed/truncated/overflow/reference tests, and leave ordinary C fallback builds functional. Unsupported Blood targets must be reported as blockers, not inferred to work.

## First workload: Xbox v5 resource banks

With `--with-blood`, `chupa-import` uses `tools/halo_import/header.blood` to validate the header, output name, type and tag extent before body allocation. `resources.blood` walks the directory and bitmap, sound and scenario blocks, streams resource slices to a synchronous `BankSink` and rewrites offsets in the disposable tag buffer. The host owns stdio, zlib, SHA-256, tag magic and the final tag write. A failed walk can leave partial files but never publishes an index; discard the output directory before retrying. This is not a general tag graph validator. The fixed-depth walks charge even empty aliases against a per-bank record budget (`tag bytes / 32`); excessive aliasing can be rejected even if the C reference would keep traversing.

`chupa.serialization` provides explicit-endian reads, checked array extents and in-place u32 patches. `chupa.assets.record_offset` translates a logical origin into a checked source offset. Neither module knows about Halo. The importer links its own workspace entry once, not the engine archive plus a second runtime. `tools/test_blood_import.py` compares synthetic raw and compressed maps, all bank bytes and index hashes, malformed inputs and seeded mutations. Real-map parity remains unverified.

## Converted bank checkpoint

`chupa.halo_banks` now encodes and validates the 220-byte CHB1 record, including name identity, tag size, aggregate allocation limit and all four digests. The importer renames the temporary index only after successful writes and closes. This publishes the index, not the directory as a whole. `chupa.halo_shell` drives bank order, offsets and digest comparison via the `BankFiles` service; the C host stages exact reads before transferring ownership to the shell. Catalog construction still runs in C. The original shell and generic engine do not link the Halo-specific Blood archive.

## Native catalogs and texture conversion checkpoint

`engine/render` now provides `chupa.render` Blood implementations of the portable BC1/BC2/BC3/BC7 block decoder, linear and Morton texel conversion (including P8 palettes, packed YUV, volume/slice strides and hardware-equivalent channel expansion), and a reusable RGBA8 KTX2 header/index writer. `engine/assets` adds typed resource handles, validated records, spans and binary-search catalog lookup through `chupa.assets`. The C headers remain the fallback contract; with `CHUPA_BLOOD_RENDER` the engine's `chupa_bc_decode` and `chupa_texel_decode` bridges call one coarse Blood export each rather than crossing per record or block.

Halo's v5 bitmap field interpretation and validation moved to `games/halo/assets/media/v5/bitmap_catalog.blood`. The `bitmap_catalog.c` adapter now delegates to a coarse Blood call under `CHUPA_BLOOD_BITMAPS`; otherwise its original C scan remains the fallback. `texture.blood` repacks authored v5 bitmap records (compressed and uncompressed formats, linear/swizzled layouts, mip chains, cubemaps, P8 palette and alpha/color channels) into RGBA8 KTX2 matching the Python exporter byte for byte. `blood_texture.c` is the thin allocation/ownership bridge. The existing shell loads real imported `ui` and `bloodgulch` banks through the Blood catalog and texture decode path into the platform renderer; GPU uploads remain in the existing renderer adapters. Python `halo_visuals` and the C catalog/decoder stay as references and unsupported-platform fallbacks.

The v5 BSP, model/rig/clip and object catalogs now validate and decode in Blood (`bsp_catalog.blood`, `model_catalog.blood`, `object_catalog.blood`), with the C files retained behind `CHUPA_BLOOD_BSP`, `CHUPA_BLOOD_MODELS` and `CHUPA_BLOOD_OBJECTS` as allocation/fallback adapters. The Blood texture module also preserves authored 2D DXT1 blocks in BC1 KTX2 (`chupa_blood_halo_bitmap_ktx2_bc1`), matching the Python `--bc1` path rather than forcing RGBA8 expansion.

Remaining boundaries are the sample catalog (still C), visual BSP geometry/material/lightmap extraction and Blood-native GLB/world-manifest writers, object-collision hull packaging, generic KTX2 parsing/cube-atlas admission (still C), and Python exporters. `blood_texture.c` and the new coarse exports are Blood-only; fallback hosts continue to use the Python/C conversion tools. Real-map parity was checked from local `ui.map` and `bloodgulch.map` copies with selected records; full-map image-by-image parity and complete world geometry/collision parity are not yet gates.

Next checkpoint order: renderable BSP geometry (vertices, indices, surfaces, materials, lightmaps), model/object collision hulls, validated world manifests and loaders, then Blood-native GLB conversion. Keep the authored BC1 sidecar path beside RGBA8 fallback output.

## Gameplay checkpoint: offline Blood Gulch

Use solo Slayer on loopback with only converted `ui` and `bloodgulch` banks, no `maps/` directory. The existing C shell reached player tick 90 this way. Repeat with the Blood-enabled shell, then `chupa-native` with game-defined behavior. Verify the active loader, spawn, movement, collision, weapons, audio and respawn; compare simulation traces and captures against the C shell. Loading CHB1 alone does not establish Blood-native gameplay.

## Next dependency boundaries

- Keep the host digest and compression bridges until equivalents are validated. Compare original map conversion locally before retiring the C path; testing already-converted banks does not establish map parity.
- `games/halo/assets/media/v5/bitmap_catalog.c` is now a C adapter to `bitmap_catalog.blood` when `CHUPA_BLOOD_BITMAPS` is enabled; its C scan remains the fallback. BSP, model/rig/clip and object catalogs likewise use Blood under their per-catalog macros; the sample catalog still interprets v5 records in C. Keep legacy pointers in import code. `games/halo/tags/schema` and `games/halo/maps/scenario` are format/rule sources, not runtime APIs.
- `tools/halo_levels.py:Section.pointer/records` can reuse translated extents; `primitive`, `shader`, `material` and `starting_locations` need distinct geometry, material and spawn records. Keep Halo packed vectors, shader selection and encounter rules out of the generic GLB writer. Preserve collision and visual fixtures.
- `tools/world_catalog.py:build/publish` owns resource registration and publication. Match its identity and manifest rules before replacing `tools/native_world/native_main.c:inspect` with a Blood loader. Do not make the standalone runtime parse Xbox tags.
- Keep `source/` compatibility headers and `port/` platform bindings out of engine namespaces. In particular the importer reuses `port/linux/game/content_sha256.c` through the existing host object, not a new engine dependency.

Documented commands and current performance/size findings remain in [BLOOD.md](BLOOD.md); no microbenchmark improvement is a gate for this roadmap.
