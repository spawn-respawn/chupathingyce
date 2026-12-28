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

Remaining boundaries at that checkpoint were the sample catalog, visual BSP geometry/material/lightmap extraction and Blood-native GLB/world-manifest writers, object-collision hull packaging, generic KTX2 parsing/cube-atlas admission, and Python exporters; the sample catalog and generic KTX2/WAV metadata parser have since moved to Blood (cube-atlas admission and the wrapper constructors in `modern_media.c` remain C). `blood_texture.c` and the new coarse exports are Blood-only; fallback hosts continue to use the Python/C conversion tools. Real-map parity was checked from local `ui.map` and `bloodgulch.map` copies with selected records; full-map image-by-image parity and complete world geometry/collision parity are not yet gates.

`bsp_geometry.blood` extracts renderable scenario BSP primitives into a packed `CGEO` geometry blob: engine-space positions/normals, UVs, lightmap UVs and incident-light coefficients, reversed-winding triangle indices, shader tag slots and lightmap bitmap tag/image references. It validates section pointers, shader classes, surface indices, vertex/light streams and mesh shape before returning a size; C allocates and owns the blob. Synthetic fixtures and local `bloodgulch` agree with the Python traversal (`79` primitives, `5790` vertices, `16509` indices / `5503` triangles).

`glb.blood` and `blood_glb.c` now produce and call a Blood-native self-contained GLB for that BSP geometry. It resolves v5 environment and model-shader base MAP references and map scales, emits RGBA8 KTX2 base maps and lightmaps (deduplicated by bitmap tag/image), keeps lightmap UV1 and incident-light attributes, and writes GLB JSON/binary chunks directly into caller-owned storage. The existing C `chupa_glb_memory_images` plus `halo_texture_ktx2` accepts the synthetic and real local Blood Gulch outputs; local `bloodgulch` exports 79 primitives / 5790 vertices / 16509 indices and 25 images in an 8.3 MB GLB. Scenery/model placements, non-environment shader detail programs, sky and world manifest generation remain open.

World placement extraction is now in `world_geometry.blood`: static scenario scenery/machine/control/light-fixture placements resolve their object model tags, decode compressed model vertices/triangles, apply placement transforms in world space and append primitives to the combined `CGEO` blob. Model shader base maps/scales are reused by the GLB writer. Local Blood Gulch now produces a 15.4 MB static world GLB with 159 primitives / 12817 vertices / 35475 indices (79 BSP plus baked model parts); animated rigs and skybox tracking remain separate. `collision_hulls.blood` encodes v5 `coll` node/BSP tables as portable CBSP blobs; local Blood Gulch matches the Python reference exactly at 91 entries / 90 distinct hulls. `manifest.blood` and `engine/serialization/sha256.blood` write content-addressed `catalog.json` manifests; `world_package_pipeline.c` composes GLB, scenario collision, hull blob and manifest, and both `world_loader.py` and the native `chupa-world` loader resolve the package (geometry, collision and material bindings). Shader material output now also carries environment/model alpha-test flags and transparent-shader blend modes. Advanced detail-map compositing, bump/normal/reflection program effects, sky animation and full object/spawn JSON remain to be ported from Python.

World environment and spawns are now native too: `world_environment.blood` emits partition planes, zones/volumes and sky suns byte-identical to Python on local Blood Gulch, `world_spawns.blood` emits the section-filtered 28-byte starting-location records matching Python exactly, `manifest.blood` binds `world.spawn`, and `world_geometry.blood`/`glb.blood` append the static active sky model with `CHUPA_surface` sky material metadata and named world streams. The C GLB loader and native `chupa-world` accept the expanded local package (`164` primitives, `13113` vertices, `36024` indices, `54` images, `1988` spawn bytes, world GLB streams validated).

Placed light markers and streams, the compact encounter `objects.json`, encounter model bindings and `hulls.bin` catalog binding are now Blood-native too. Local Blood Gulch matches Python's light stream byte-for-byte (`4` lights / `128` bytes); the encounter emits 35 equipment placements, 60 rounds, rate 15, projectile speed/range/damage and target health/shield, appends `8 + 4 + 8` model primitives with `CHUPA_bindings_1`, and `chupa-native` loads the package (`spawn 22, 60 rounds`). `manifest.blood` binds `objects.json` (kind `json`) and `hulls.bin` (kind `hulls`), with checksum and `HULL`/CBSP validation in both Python and C world loaders (`91` local hull records). The expanded local world GLB is `184` primitives / `17901` vertices / `50256` indices / `60` images.

`world_environment.blood` now emits particle/weather streams from weather systems and `effe`/`pctl` attachment markers, and decodes sky animation-graph rotation clips (uncompressed frame data and compressed quaternion48 keyframes), with synthetic rotation/quaternion tests and local c10/a10 differential validation of world streams.

Dynamic/skinned netgame placements and the full offline object-schema catalog are now Blood-native. `world_live.blood` and `live_glb.blood` export sky, netgame equipment/power-ups and skinned vehicles with inverse-bind palettes, `CHUPA_bindings_1` and `CHUPA_rigs_1`; local Blood Gulch yields 460 instances / 113441 vertices / 239016 indices and a 34-joint skin accepted by the C motion loader. `object_catalog_full.blood` (driven by `object_schema.inc`) emits the offline eight-class object catalog with named fields, enums/flags, dependency links and `CBSP` hull digests; local Blood Gulch matches Python's 75 objects and 90 hulls exactly.

Advanced shader/surface effects are now Blood-native in `glb_shader.blood`/`glb_surface.blood` (all eight shader classes, detail and Chicago/sotr `CHUPA_programs_1` rows, derived baked/glow KTX2 images, bump/normal, reflection/cube/curve/highlight, motion, blend extensions and zone fog, with `CHUPA_display_space`). Local Blood Gulch exposes 95 images and a 206112-byte program stream through the existing loader. Next checkpoint: standalone Blood game loop. Keep the authored BC1 sidecar path beside RGBA8 fallback output.

## Standalone Blood game loop checkpoint

The fixed-step clock, CBSP collision/raycast/ground queries, capsule walker,
spawn selection, input-to-player tick, guide steering, practice encounter
(projectile/pickup/target damage), and held-weapon pose snapshot now have Blood
implementations. `engine/core/fixed_step.blood` advances the bounded accumulator;
`engine/physics/bsp_query.blood`, `ground.blood` and `walker.blood` validate CBSP
tables and preserve the C sweep/ray/traversal order, including malformed-table
rejection and bounded traversal budgets; `engine/simulation/loop.blood` owns the
world tick and pose snapshot. C entry points and the preview adapters call the
Blood modules under `CHUPA_BLOOD_CORE`, `CHUPA_BLOOD_PHYSICS` and
`CHUPA_BLOOD_SIMULATION`, while their original C bodies remain fallback
implementations on unsupported hosts.

`tools/test_blood_physics.py` differentially compares the C references and Blood
across randomized sweeps, rays, ground probes, walker sequences, malformed CBSP
tables and fixed-step inputs (plus the existing motion/encounter fixtures).
`tools/test_blood_game_loop.py` compares spawn selection, player/encounter ticks,
guide steering and pose snapshots against C references, and runs the native
preview smoke path over the generated Blood Gulch package through Metal,
verifying scenario spawn #22, movement/collision, pickup, firing, target damage
and a captured Metal frame. The world catalog/GLB reader, JSON encounter parser,
renderer submission policy, controls/SDL input bridge and platform/GPU/audio
adapters remain C or Python boundaries for later checkpoints.

## Pose, submission, world/package and GLB checkpoint

Animation playback, scene submission, world/package loading and GLB loading are now Blood-native with thin C adapters and fallbacks:

- `engine/animation/pose.blood` implements rig/clip validation, curve/full-key sampling, slerp, crossfades, skin matrices and socket attachment (`CHUPA_BLOOD_ANIMATION`).
- `engine/render/submission3.blood` implements scene/skin/stream validation, bounds and zone state, sky rotation, lighting/shadow matrices, culling and frame packet iteration (`CHUPA_BLOOD_RENDER`).
- `engine/serialization/json.blood` adds the strict JSON cursor/member/array/number reader; `sha256.blood` adds incremental hashing; `engine/platform/world_catalog.blood` implements catalog resolution, duplicate/order/size/digest/type and resource metadata validation over synchronous host file/visit services (`CHUPA_BLOOD_WORLD_CATALOG`).
- `engine/platform/glb.blood` implements the GLB/glTF parser, accessor decoding, streams, images (host KTX2 callback and stb PNG/JPEG decode-into bridge), materials/extensions, mesh/primitive/vertex/index output, node transforms/instances, skins/weights and animation clips (`CHUPA_BLOOD_GLB_LOADER`). Parser scratch/scene/motion storage now uses Blood `SlabArena` boxes; only the external image decoders remain host bridge calls.

`tools/test_blood_glb.py` exercises all scene/material/image and animated-motion fixtures through the Blood loader; `tools/test_blood_remaining.py` includes pose and submission3 fixtures; the world/catalog loaders accept the local Blood Gulch package and native world probes. `blood test --release` passes 71 tests.

Callback-driven policies now delegate to Blood: `assets/asset_cache.blood`, `assets/asset_source.blood`, `core/sort.blood`, `entities/datum_checkpoint.blood` and `state/registry.blood` own their state machines, with C host callbacks declared as `extern service` boundaries. The bounded AI units `ai/{aim,claims,fire_control,utility,intent,behavior,traversal}.blood` and `navigation/navigation.blood` are now Blood ports through `CHUPA_BLOOD_AI` and `CHUPA_BLOOD_NAVIGATION`; `tools/test_blood_ai_navigation.py` runs the C fixtures through their adapters. Inline header policies (`memory/hash_probe.h`, `audio/resample.h`, `physics/bsp2d_query.h`, `render/view_geometry.h`) are routed to Blood as well. The generic bitmap/sample catalog lookup and range read policy (`media_catalog.c`) is Blood-backed over a thin asset-read host callback; remaining portable C logic is concentrated in Halo wrapper/cube-atlas construction (`modern_media.c`, v5/C shell allocation adapters), preview/frontend orchestration (encounter loading, world orchestration, controls/preferences, sound cues and menu state), and native ownership conversion for GLB numeric buffers. Platform bridges (SDL host/input events, Metal/Vulkan, GPU/audio backends) intentionally stay C/ObjC.

## Native Blood executable checkpoint

`games/halo_blood/app` is now a workspace member with a native Blood entry point
(`blood build games/halo_blood/app -o build/chupa-native`). Its headless Blood
Gulch smoke loads and verifies catalog assets in Blood, parses the GLB and
encounter, validates scene submission, runs the spawn/collision/simulation
smoke path and frees its scene, without `configure.py` or Ninja. Compatibility
`@export` functions were separated from native Blood functions for simulation,
render submission, GLB and physics validity. The executable exports only
`_main` and the five temporary GLB host bridge symbols; no `chupa_blood_*`
wrappers are exported. See [BLOOD_NATIVE.md](BLOOD_NATIVE.md) for the FFI
boundary audit and remaining blockers (numeric GLB allocations, external image
decode, and the retained C SDL/Metal/audio presentation bridge in the
compatibility preview).

## Gameplay checkpoint: offline Blood Gulch

Use solo Slayer on loopback with only converted `ui` and `bloodgulch` banks, no `maps/` directory. The existing C shell reached player tick 90 this way. Repeat with the Blood-enabled shell, then `chupa-native` with game-defined behavior. Verify the active loader, spawn, movement, collision, weapons, audio and respawn; compare simulation traces and captures against the C shell. Loading CHB1 alone does not establish Blood-native gameplay.

## Reusable core port checkpoint

The caller-owned storage, entities and small policy units now have Blood implementations with C adapters and fallback bodies: `engine/memory/{arena,byte_queue,fixed_array,block_pool}.blood`, `engine/entities/{datum,snapshot}.blood`, `engine/core/frame_pacing.blood`, `engine/serialization/{crc32,schema}.blood`, `engine/physics/{convex_edge2,room_collision}.blood`, `engine/audio/ima_adpcm.blood`, `engine/network/voice_jitter.blood`, `engine/render/frustum.blood`, `engine/assets/media.blood` and `games/halo/assets/media/v5/sample_catalog.blood`. Their C files remain thin adapters under the corresponding `CHUPA_BLOOD_*` macros; the new engine packages are members of the combined workspace archive. The existing C unit fixtures pass through the Blood adapters (`tools/test_blood_remaining.py`), and the v5 sample catalog is now decoded in Blood (the C scan is fallback). Generic KTX2/WAV metadata parsing is Blood-backed through a synchronous `AssetRead` host service; cube-atlas admission and the bitmap/sample wrapper constructors in `modern_media.c` are still C.

Remaining files are now explicit:

- `engine/platform/world_catalog.c`, `glb.c` and `glb_motion.c`: file/cgltf/GLS reader and package discovery; these still prepare C structures for the standalone/preview hosts.
- `engine/render/submission3.c`: scene validation, frame iteration, zone transitions, lighting selection and draw packets.
- `engine/animation/pose.c`: rig/clip validation and pose sampling (the standalone simulation pose snapshot is already Blood).
- `engine/core/sort.c`, `engine/serialization/datum_checkpoint.c`, `engine/state/registry.c` and `engine/assets/asset_cache.c`: callback-driven policies; keep C bridges until host-service equivalents are validated.
- `engine/ai/*`, `engine/navigation/*`, `engine/physics/bsp2d_query.h`, `engine/memory/hash_probe.h` and `engine/audio/resample.h`: bounded graph/AI/navigation and header-inline helpers.
- `games/halo/assets/media/modern_media.c` cube-atlas admission, `games/halo/assets/media/media_catalog.c` catalog lookup/read adapters, and encounter JSON parsing still remain C.
- Controls/SDL input, sound playback and the Metal/Vulkan/SDL platform backends remain platform bridges by design.

## Native graphical game and Blood KTX2 checkpoint

The standalone Blood application now runs the real Blood Gulch game loop with
Metal presentation, SDL input/audio, Blood simulation, pose overrides and ADPCM
sound cues (`blood build games/halo_blood/app -o build/chupa-native`). Host
services are thin platform/FFI bridges and have hidden visibility, so the
executable exports only `_main`, `__mh_execute_header` and the Metal submission
callback `_chupa_host_render_policy`. Embedded KTX2 images are
decoded by `engine/platform/glb_ktx2.blood` when the native loader has no
external callback; the compatibility callback branch remains for C hosts.
`tools/test_blood_native.py` exercises hidden and captured graphical runs, and
`tools/test_blood_bsp_glb.py` compares the Blood decoder with
`halo_texture_ktx2` for 2D and cubemap KTX2 fixtures. The native Metal
submission adapter now calls the Blood submission policy through one hidden-host
bridge (`chupa_host_render_policy`); the C submission policy branch is no longer
compiled into the native executable, and multi-record zone lookup was fixed to
scale by the 32-byte zone stride.

## Game engine policy checkpoint

`games/halo/multiplayer/game_engine.blood` now owns the reusable, stateless game-engine policy predicates and rules: team/motion-sensor enablement, pause and scoring state checks, dynamic/integrated lighting denies, infinite grenades, single-screen postgame state, time-limit ticks remaining, and starting-grenade clamping. `games/halo/multiplayer/game_engine.c` retains its fallback bodies and delegates through `CHUPA_BLOOD_GAME_ENGINE`; `tools/test_blood_game_engine.py` checks the exported Blood policy contract.

## Next dependency boundaries

- The CBSP query/walker, standalone loop, world catalog and GLB reader are now Blood-backed through their C adapters; the encounter document fields still prepare package data. Keep the remaining host digest and compression bridges until equivalents are validated. Compare original map conversion locally before retiring the C path; testing already-converted banks does not establish map parity.
- `games/halo/assets/media/v5/bitmap_catalog.c` is now a C adapter to `bitmap_catalog.blood` when `CHUPA_BLOOD_BITMAPS` is enabled; its C scan remains the fallback. BSP, model/rig/clip and object catalogs likewise use Blood under their per-catalog macros; the sample catalog now delegates to `sample_catalog.blood` under `CHUPA_BLOOD_SAMPLES`. Keep legacy pointers in import code. `games/halo/tags/schema` and `games/halo/maps/scenario` are format/rule sources, not runtime APIs.
- `tools/halo_levels.py:Section.pointer/records` can reuse translated extents; `primitive`, `shader`, `material` and `starting_locations` need distinct geometry, material and spawn records. Keep Halo packed vectors, shader selection and encounter rules out of the generic GLB writer. Preserve collision and visual fixtures.
- `tools/world_catalog.py:build/publish` owns resource registration and publication. Match its identity and manifest rules before replacing `tools/native_world/native_main.c:inspect` with a Blood loader. Do not make the standalone runtime parse Xbox tags.
- Keep `source/` compatibility headers and `port/` platform bindings out of engine namespaces. In particular the importer reuses `port/linux/game/content_sha256.c` through the existing host object, not a new engine dependency.

Documented commands and current performance/size findings remain in [BLOOD.md](BLOOD.md); no microbenchmark improvement is a gate for this roadmap.

## Strict engine package and game-layer checkpoint

The reusable engine is now consumable as the single `chupa.engine` Blood package
(`engine/chupa`), which depends on every engine subpackage and exposes engine
identity, a capability mask and the C ABI marker. `games/halo_blood/app` uses
it alongside `chupa.app` and `chupa.halo.runtime`. The standalone build is strict:
`tools/engine_build.py` accepts only `engine/` inputs for the engine archive;
Halo game policy (`games/halo/multiplayer`) moved to its own
`libchupa_halo_blood.a` consumer archive, and the converted shell archive stays
separate.

The host and backend contracts are frozen and checked:
`engine/platform/HOST_SERVICES.md` + `host_services.json`
(`tools/engine_boundaries.py`), `engine/platform/BACKENDS.md` +
`backends.json` (`tools/engine_backends.py`), and
`engine/FALLBACK.md` (`tools/engine_fallback.py`) for the fallback-only C
policy (47 routed adapters, 3 C-only bridges, 7431 fallback-only C lines). The
audio device bridge moved to the engine platform contract
(`engine/platform/host_audio.h` / `sdl_audio.c`).

New bounded, allocator-free game-layer Blood modules were added to the engine
package: `entities/scene.blood` (scene graph), `audio/mixer.blood` (voice pool,
bus/gain staging, resampling, saturation), `input/mapping.blood` (action mapping
with dead zones and edges), `assets/pipeline.blood` (content-addressed asset
graph, topological plan, budgeted loader) and `script/vm.blood` (bounded stack
VM with resumable budget and typed events). Each has inline package tests.


## Package build path, host kit and native wiring checkpoint

`engine/chupa/abi.blood` is generated by `tools/engine_abi.py` from every
subpackage `@export` wrapper and carries the 185 C ABI symbols as root-package
Blood wrappers. `tools/engine_build.py` now builds `libchupa_blood.a` with the
`chupa.engine` package (no combined source staging for the engine archive) and
checks the export set; the shell archive keeps its separate staging. Blood
target selection is host-defaulted and overridable with `BLOOD_TARGET`;
`x86_64-unknown-linux-gnu` cross-build exports all 191 symbols and a Linux CI
job installs Blood 0.0.22, builds the archive and runs `blood test --release`.

The reusable host kit (`engine/platform/host_kit.c`, `host_glb.c`, `host_kit.h`,
`HOST_KIT.md`) supplies the 24 callback thunks, 4 GLB image callbacks and
file-backed catalog sources; `glb.c` and `games/halo_blood/app/glb_host.c` reuse
`host_glb.c`. CI runs the boundary, backend, fallback and ABI checks.

`games/halo_blood/runtime` now consumes the game-layer modules: input mapping, single
mixer stream with clip resampling, scene-graph camera hierarchy, asset-graph
planning for world blobs. The engine also provides a script VM and dispatch
router in its own packages; the ported preview controls do not attach it to
gameplay input. `render/scene_pose.blood`, `script/dispatch.blood` and
reset/restart helpers cover scene-to-submission, scripted event dispatch and
large-state reuse in their tests.


## Final gap closure

`engine/assets/pipeline.blood` now performs verified record reads through the
existing `AssetRead` service (`asset_fetch`, `asset_fetch_plan`).
`engine/script/bindings.blood` binds script variables to a caller-owned game
state array with linear transforms. `engine/render/scene_pose.blood` adds bulk
`scene_collect_poses` and `scene_animation_attachment` composing scene world,
joint model and offset matrices. `games/halo_blood/runtime` mixes simultaneous audio
cues through one `chupa.audio` mixer into a single stereo device buffer
(`sound_mix`). New inline tests cover each path.


## Blood-first application launch checkpoint

`engine/app` (`chupa.app`) is the application bootstrap package. It declares
the `AppHost` platform service (`chupa_app_*`, implemented by
`engine/platform/app_host.h`/`.m` and added to the backend contracts), the
fixed-step `AppClock` runtime, and the `GameModule` C ABI connector
(`engine/app/connector.h`: `chupa_game_create`/`_tick`/`_shutdown`).
`games/halo_blood/app` now launches through `chupa.app.AppHost` and `AppClock`
instead of game-local host declarations. The engine C ABI connector header is
generated from the Blood package (`tools/engine_header.py`, built as
`build/engine/chupa_engine.h` with `ninja engine`), so Blood remains the launch
and implementation source while C connects through generated ABI.
