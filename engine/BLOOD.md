# Blood v0.0.20 on native macOS arm64

**Blood is the primary implementation language for the Chupa engine and native asset toolchain.** The existing Blood packages remain opt-in while compiler and platform coverage is macOS arm64 only; ordinary C fallback builds must remain functional elsewhere. The compiler and release static-library commands below now use Blood v0.0.20. The measurements below are historical baselines from the earlier v0.0.19 math checkpoint, not a reason to abandon the rewrite or spend this phase optimizing microbenchmarks. Preserve them for a later optimization phase. Do not disable contracts or change floating-point evaluation to obtain a speedup.

The migration order, source audit and initial serialization/asset-reader checkpoint are tracked in [BLOOD_ROADMAP.md](BLOOD_ROADMAP.md). New reusable engine policy and asset conversion belong in Blood where the supported compiler permits; C/C++/Objective-C remain thin platform bridges or temporary compatibility/differential implementations with a concrete need.

## Reference manifest

`tools/blood_manifest.json` pins each `.blood` implementation against the C/header
files (and, where no C counterpart exists, the Python reference files) it was
planned or ported from. `status` records `extracted` (C reference is already in
`engine/`), `not-extracted` (C reference still lives outside `engine/`), or
`no-c-reference` (new Blood-only helper or Python-backed converter).

```sh
python3 tools/blood_manifest.py check
python3 tools/blood_manifest.py list --not-extracted
python3 tools/blood_manifest.py list --no-c-reference
python3 tools/blood_manifest.py review
python3 tools/blood_manifest.py accept <blood-or-reference>
```

`check` fails whenever a pinned reference changes. Review the diff, update the
Blood implementation and differential tests, then `accept` records the new blob
ids. Accepting a hash never runs tests and is not a parity proof; the C fallback
and test fixtures remain the behavioral reference.

## Native serialization and Xbox v5 import

From the repository root on the supported macOS arm64 host:

```sh
python3 configure.py --engine-only --with-blood
ninja engine chupa-import build/chupa-import-reference
blood test --release
BLOOD_TEST_CC=clang blood test --release --guard
python3 -m pytest -q -rs tools/test_blood_import.py
# Optional local conversion; each map creates a new subdirectory.
mkdir -p build/converted
build/chupa-import build/converted /path/to/ui.map
```

`chupa.halo_import` is a separate tool entry, not an engine dependency. Its exports handle header layout, bank emission and final index encoding. The synchronous sink borrows a disjoint payload slice only for the duration of each write. Synthetic tests use the C reference executable and do not require game content. In this local Blood v0.0.20 checkout, `blood test --release` from the workspace root (or any package directory) ran all 34 workspace tests; naming a single package at the workspace root made the compiler report unrelated `std`/`bind` incomplete-reach refusals, so use the workspace command. A non-release native test still failed to link `_inline-asm` in unwind support locally; the `--release` command above passed. The fallback build is `python3 configure.py --engine-only && ninja engine chupa-import`.

### Converted Halo shell

`games/halo/assets/media/v5/index.blood` is shared between the importer and the converted shell. The importer calls a plain Blood encoder because the compiler rejects calls from Blood to an `@export` root. `games/halo_chupa/load.blood` requests each exact file and digest through a synchronous `BankFiles` service. The shell links `libchupa_shell_blood.a` **instead of** the generic Blood archive, keeping one runtime and excluding all CHB1 code from the generic engine. C owns the temporary allocations, native files, SHA-256 and catalog adapters. A failed load releases every staged allocation.

```sh
# Build just the combined archive without game dependencies after --engine-only --with-blood:
ninja build/engine/libchupa_shell_blood.a
# Full converted shell, with local Halo build dependencies and converted ui/bloodgulch banks:
python3 configure.py --with-blood
ninja chupa
CHUPA_TEST_BANKS=/path/to/converted python3 -m pytest -q tools/test_chupa_shell.py \
  -k 'test_banks or test_invalid or test_corruption or test_every_bank'
```

## Native catalogs and texture conversion (v0.0.20)

With `--with-blood`:

```sh
python3 configure.py --engine-only --with-blood
ninja engine build/engine/libchupa_shell_blood.a chupa-import
blood test --release
python3 -m pytest -q -rs tools/test_engine_blood.py tools/test_blood_v5_media.py tools/test_blood_halo_catalogs.py tools/test_blood_import.py
python3 -m pytest -q -rs tools/test_blood_physics.py tools/test_blood_game_loop.py
```

`engine/render/blood_abi.h` is the only C-to-Blood texture boundary: `CHUPA_BLOOD_RENDER` routes the public `chupa_bc_decode` and `chupa_texel_decode` C APIs to one coarse Blood call per buffer, preserving the existing C fallback code in the same translation unit. `chupa.render` contains:

- BC1/BC2/BC3/BC7 block decoding, including palette interpolation, alpha modes, BC7 partition/anchor tables, reserved modes and slice/edge clipping.
- Linear/Morton texel decoding with checked bounds, pitch/truncation zero-fill, volume slices, P8 palettes, packed YUV pairs, and channel expansion. The Halo KTX2 path selects the Python-compatible full-range expansion for 4/5/6-bit channels; the C-compatible API keeps bit-replication expansion so existing renderer uploads are unchanged.
- A reusable RGBA8 KTX2 plan/header/DFD/index writer; Halo-specific `texture.blood` supplies authored v5 record semantics, mip-count capping for compressed tails, cubemap faces and P8 palette data.

`engine/assets/resource.blood` adds typed `Handle`/`Record`/`Lookup` validation and lookup helpers; `chupa.assets.span_valid` is reused by the Halo catalog. `games/halo/assets/media/v5/bitmap_catalog.blood` owns v5 group/image layout interpretation and validates offsets, alias budgets, class bytes and contiguous pixel extents. `bitmap_catalog.c` is a thin C adapter under `CHUPA_BLOOD_BITMAPS`; its original scan remains the fallback. `blood_texture.c` owns only the malloc/query/fill bridge for `chupa.halo_banks.ffi_bitmap_ktx2`.

The Blood-enabled `chupa` shell (built with `python3 configure.py --with-blood && ninja chupa`) uses the Blood bitmap catalog and Blood BC/texel decoders through the existing native renderer. Local checks on converted `ui` and `bloodgulch` banks passed the shell bank/digest/corruption tests and the live local game test (`6 passed, 12 subtests passed`). The standalone probe also passes a real Blood-produced KTX2 bitmap through the existing `halo_texture_ktx2` renderer callback. Authored linear 2D DXT1 records additionally keep their compressed block chain in a BC1 KTX2 (`chupa_blood_halo_bitmap_ktx2_bc1`), matching the Python `--bc1` sidecar byte for byte instead of expanding only to RGBA8. The BSP, model/rig/clip and object catalogs decode in Blood too (`chupa_blood_halo_bsp_catalog`, `_model_catalog`, `_object_catalog`); C adapters remain fallbacks and own only allocation/copies.

Current catalog results: `blood test --release` passes 40 tests; `tools/test_blood_halo_catalogs.py` compiles the existing C reference tests against the Blood adapters with `CHUPA_BLOOD_BSP`, `CHUPA_BLOOD_MODELS` and `CHUPA_BLOOD_OBJECTS` and passes 3 tests; ordinary C fallback model/object/BSP catalog tests and `tools/test_engine_build.py` pass without Blood. The full Blood-enabled shell and selected local `ui`/`bloodgulch` bank tests still pass (`6 passed, 12 subtests passed`).

`games/halo/assets/media/v5/bsp_geometry.blood` (`chupa_blood_halo_bsp_geometry`) now computes renderable scenario BSP geometry into a packed `CGEO` blob: per-section primitive ranges; per-primitive shader tag slot, lightmap bitmap tag/image and vertex/index ranges; engine-space transformed positions/normals, source UV, lightmap UV and incident-light coefficients; and reversed-winding triangle indices. Section pointers, shader classes, surface indices, lightmap references, finite values, stream sizes and mesh bounds are checked before publication. `tools/test_blood_bsp_geometry.py` checks a synthetic section byte-for-byte assumptions plus malformed references/values, and a local `bloodgulch` export matches the Python traversal (`79` primitives, `5790` vertices, `16509` indices / `5503` triangles). `games/halo/assets/media/v5/glb.blood` (`chupa_blood_halo_bsp_glb`) and `blood_glb.c` add the Blood-native GLB writer: environment/model base-map tag resolution and map scales, RGBA8 KTX2 base-map/lightmap images, material/lightmap extensions, GLB JSON and binary chunks, and caller-owned output. `tools/test_blood_bsp_glb.py` checks synthetic GLB structure, textures, vertex/index data, malformed inputs, the existing C `chupa_glb_memory_images` + `halo_texture_ktx2` loader, and local `bloodgulch` (79 primitives, 5790 vertices, 16509 indices, 25 images).

World completeness now includes Blood `world_spawns.blood`, `world_environment.blood`, skybox static geometry and GLB streams. Scenario player starts filtered by section match the Python exporter byte-for-byte on local Blood Gulch (`71` records / `1988` bytes), and `world_package_pipeline` binds `world.spawn` into the generated manifest; both `world_loader.py` and native `chupa-world` report/load it. `world_environment.blood` emits a `CENV` blob with BSP partition planes, zone atmosphere/fog, fog volumes and sky suns; local Blood Gulch streams match Python byte-for-byte (`12071` planes / 289704 bytes, `30` zones / 960 bytes, `1` sun / 28 bytes). `world_geometry.blood` appends the active static sky model (`5` extra primitives), and `glb.blood` writes the streams as named buffer views plus `CHUPA_surface` sky material metadata. The local world GLB grows to `164` primitives / `13113` vertices / `36024` indices / `54` images and the existing C loader accepts it (`textures=55` including white). Lights and encounters are now native as well. `world_environment.blood` resolves placed object attachment markers through v5 model rig joint hierarchies and model marker groups, evaluates `ligh` tags, and emits the named `CHUPA_lights_1` stream. Local Blood Gulch matches the Python light stream byte-for-byte (`4` lights / `128` bytes, SHA-256 `aba4e577…755568`). `world_encounter.blood` decodes scenario item collections, the selected assault-rifle pickup, weapon magazines/triggers, projectile/impact damage and the practice actor/collision fields, writing the compact encounter `objects.json` consumed by `encounter_load`. It also selects the pickup, target and first-person models; `world_geometry.blood` appends their `8 + 4 + 8` primitives and `world_bindings` emits `CHUPA_bindings_1` (`[1,164,8, 2,172,4, 3,176,8]` on local Blood Gulch). The local world GLB is now `184` primitives / `17901` vertices / `50256` indices / `60` images (`25.5 MB`), and the C loader accepts it (`instances=184 primitives=184 vertices=17901 indices=50256 textures=61`). `chupa-native` loads the generated package and reports `encounter: spawn 22, 60 rounds`.

`manifest.blood` now also binds `objects.json` (kind `json`) and `hulls.bin` (kind `hulls`) alongside geometry, collision, spawns and environment. Python `world_loader.py` and the C `world_catalog` loader validate checksums and the `HULL`/embedded `CBSP` structure; local `hulls.bin` loads all `91` hull records (`90` distinct payloads). Particle/weather and sky-rotation streams are now Blood-native too. `world_environment.blood` emits `CHUPA_particles_1` from scenario weather systems plus placed `effe`/`pctl` attachment markers, and emits `CHUPA_rotation_1` from active sky animation-graph clips, including uncompressed frame streams and compressed quaternion48 keyframe data. Local synthetic rotation tests cover looping base clips, sign continuity and quaternion48 decoding; local converted c10/a10 environment differential checks matched Python particle/weather fields (with particle bitmap references remapped to GLB image indices) and A10 zones/volumes/lights. Dynamic/skinned netgame placements now export through `world_live.blood` and `live_glb.blood`: sky models, scenario netgame/equipment/power-up placements and skinned vehicle instances append to geometry with inverse-bind joint palettes, `CHUPA_bindings_1` (114 triples) and `CHUPA_rigs_1` (`[611,0,18], [742,18,11], [838,29,5]`). On local Blood Gulch this produces a 460-instance / 460-primitive / 113441-vertex / 239016-index GLB with one 34-joint skin; the existing C motion loader accepts it (`joints=34`). The full offline object-schema catalog is also Blood-native in `object_catalog_full.blood` with generated `object_schema.inc`: an `OSCH` schema covers all eight exported object classes, named fields, enums, flags, dependencies, nested structs and node-local `CBSP` hull digests. The generated local Blood Gulch `objects.json` parses equal to Python's `halo_objects.export` across all 75 objects and 90 hulls, and `tools/tests/blood/objects_pipeline.c` writes matching `<sha256>.cbsp` files. Advanced shader/surface effects are now Blood-native too: `glb_shader.blood` and `glb_surface.blood` decode all eight v5 shader classes, emit `CHUPA_programs_1` (detail programs and Chicago/sotr stage programs), baked detail/glow derived KTX2 images, bump/normal, cube reflections/curves/highlights, motion, blend extensions and zone fog, plus `CHUPA_display_space`; scoped local Blood Gulch generation now emits 95 images and 206112-byte program stream accepted by the existing C loader.

The standalone game loop is now Blood-native as well. `engine/core/fixed_step.blood` advances the bounded catch-up accumulator, `engine/physics/bsp_query.blood`/`ground.blood`/`walker.blood` validate CBSP tables and implement swept capsule, ray, ground and walker behavior, and `engine/simulation/loop.blood` owns spawn selection, input processing, fixed-step movement/collision, practice encounter pickup/projectile/target updates, guide steering and the held-weapon pose snapshot. `fixed_step.c`, `bsp_query.c`, `ground.c`, `walker.c`, `games/halo/main/preview/world.c` and `encounter.c` are thin adapters under `CHUPA_BLOOD_CORE`, `CHUPA_BLOOD_PHYSICS` and `CHUPA_BLOOD_SIMULATION`; their original C paths remain fallback on unsupported hosts. `tools/test_blood_physics.py` passes randomized C-vs-Blood sweeps/rays/ground/walker/fixed-step checks and malformed CBSP rejection; `tools/test_blood_game_loop.py` passes spawn, player/encounter/guide/pose differential checks and runs `build/chupa-preview --smoke` over local Blood Gulch through Metal, capturing a Metal frame after spawn #22, pickup, fire and damage. `games/halo/main/preview/encounter.c` now delegates practice-encounter document field parsing to `engine/simulation/encounter.blood` (`chupa_blood_sim_load_encounter`) under `CHUPA_BLOOD_SIMULATION`; the C JSON cursor remains fallback without Blood, and the native wrapper reuses the same parser. Encounter scene binding/pose staging, controls/SDL input bridge and platform/GPU/audio backends remain C boundaries.

Reusable engine modules beyond the game loop are now Blood-backed through thin C adapters as well. `engine/memory/arena.blood`, `byte_queue.blood`, `fixed_array.blood` and `block_pool.blood` own caller-owned storage arithmetic, alignment, wrapping FIFO, packed array growth/erasure and movable block allocation/compaction; `memory/*.c` keep the fallback paths under `CHUPA_BLOOD_MEMORY`. `engine/entities/datum.blood` and `snapshot.blood` own generation-aware slot allocation, scanning, staged snapshot binding and full-handle lookup under `CHUPA_BLOOD_ENTITIES`. `engine/core/frame_pacing.blood` owns refresh cadence and tick-aligned blank selection under `CHUPA_BLOOD_CORE`; `engine/serialization/crc32.blood` and `schema.blood` own streaming IEEE CRC-32 and packed scalar projection under `CHUPA_BLOOD_SERIALIZATION`; `engine/physics/convex_edge2.blood` and `room_collision.blood` own closest-feature and axis-separated room sweeps under `CHUPA_BLOOD_PHYSICS`; `engine/audio/ima_adpcm.blood` owns IMA ADPCM expansion/quantization and Xbox block decoding under `CHUPA_BLOOD_AUDIO`; `engine/network/voice_jitter.blood` owns bounded packet reordering and playout under `CHUPA_BLOOD_NETWORK`; and `engine/render/frustum.blood` owns perspective lenses, oblique perspective matrices and frustum construction under `CHUPA_BLOOD_RENDER`. `engine/assets/media.blood` now owns generic KTX2/WAV metadata parsing through the synchronous `AssetRead` host bridge under `CHUPA_BLOOD_ASSETS`, while `games/halo/assets/media/v5/sample_catalog.blood` owns v5 sound permutation decoding and validation under `CHUPA_BLOOD_SAMPLES`. The C headers remain the public contracts and fallback implementations on unsupported hosts. `tools/test_blood_remaining.py` runs the existing C unit fixtures through the routed archive (including datum, snapshot, object store, world checkpoint, IMA ADPCM, voice jitter, schema/CRC, arena/queue/fixed arrays, room/convex queries, frustum, KTX2/WAV parser and v5 sample catalog). `blood test --release` now passes 71 workspace tests; `tools/test_blood_remaining.py` passes 5 tests and 11 subtests; `tools/test_blood_glb.py` passes 2 tests and 4 subtests.

The remaining large policy modules are now Blood-backed too. `engine/animation/pose.blood` implements rig/clip validation, full-pose and curve sampling, shortest-arc slerp, normalized crossfades, skin palettes and socket attachment; `pose.c` remains the fallback adapter under `CHUPA_BLOOD_ANIMATION` (the shared quaternion blend helper moved to a plain Blood helper for internal callers). `engine/render/submission3.blood` owns scene/skin validation, submission copies, stream verification, zone transitions, sky rotation, lighting/shadow matrices, frustum culling and color/shadow/particle packet iteration; `submission3.c` is the allocation/free and fallback adapter under `CHUPA_BLOOD_RENDER`. `engine/platform/world_catalog.blood` with `engine/serialization/json.blood` and streaming `sha256.blood` owns catalog resolution, JSON member/integer/array parsing, section/asset ordering and duplicates, digest and kind/metadata validation (GLB/CBSP/HULL/SPAWNS/OBJECTS), suffix/type checks, duplicate/lookup rules and visit ordering through the synchronous `CatalogFiles`/`WorldVisit` host bridges; `world_catalog.c` is the file-open/read/visit fallback adapter under `CHUPA_BLOOD_WORLD_CATALOG`. `engine/platform/glb.blood` owns the GLB 2.0 container reader, glTF JSON validation, accessor layout/reads, buffer views/streams, textures (white fallback, KTX2 host decode callback, PNG/JPEG stb host bridge), materials including `CHUPA_surface`/`CHUPA_lightmap`/blend extensions, primitive/vertex/index construction, node hierarchy/world transforms, instance submission, skins, weights and animation clips; `glb.c`/`glb_motion.c` are host malloc/stb/ktx and C fallback adapters under `CHUPA_BLOOD_GLB_LOADER`. `tools/test_blood_remaining.py` now covers pose, submission3, entity/object store and the earlier remaining fixtures; `tools/test_blood_glb.py` covers all scene/material/image/motion fixtures through the Blood loader.

The same pass added `world_geometry.blood`, `collision_hulls.blood`, `manifest.blood` and `engine/serialization/sha256.blood`. `world_geometry.blood` bakes static scenario scenery/device model placements into world space and appends decoded model primitives to the combined geometry; local Blood Gulch produces a loadable 159-primitive world GLB (79 BSP + model parts, 12817 vertices, 35475 indices). `collision_hulls.blood` emits portable CBSP blobs for v5 `coll` tags and matches the Python reference's 91 entries / 90 distinct hulls on local Blood Gulch. `manifest.blood` writes content-addressed `catalog.json` files using Blood SHA-256; `tools/test_blood_world.py` packages synthetic and local Blood Gulch worlds and validates them through the existing Python `world_loader` and C GLB loader, with native `chupa-world` also loading the local package. Materials now honor environment/model alpha-test flags and transparent-class blend modes. `tools/test_blood_world.py` also rejects malformed environment and spawn tables. Remaining advanced shader effects, sky motion, animated/skinned placements, object catalogs and the standalone game loop are still open.

Local test results on this checkout (macOS arm64, Blood v0.0.20):

- `blood test --release`: 71 tests passed.
- `tools/test_engine_blood.py`: 2 tests passed, including the randomized and directed C-vs-Blood BC/texel differential (800 randomized trials per decoder family plus all formats/layouts/edge and malformed cases).
- `tools/test_blood_v5_media.py`: 6 tests, 53 subtests passed; `tools/test_blood_bsp_glb.py`: 3 tests, 4 subtests passed, including C loader admission and local Blood Gulch GLB export. Synthetic validated and malformed cases matched the C catalog reference; 22 synthetic format/layout/cube/mip cases matched Python `halo_visuals` KTX2 bytes exactly when NumPy/Pillow/reclaimer are available; local `ui.map` and `bloodgulch.map` conversion + selected real records matched Python KTX2 bytes and passed `halo_texture_ktx2`.
- `tools/test_blood_import.py`: synthetic raw/compressed maps, bank bytes, index hashes, malformed headers and seeded mutations passed against the C reference importer (macOS arm64, Blood importer).
- Ordinary fallback: `python3 configure.py --engine-only && ninja engine` and the C `bc_decode_test`/`texel_decode_test` plus `tools/test_engine_build.py` passed without Blood.

Known remaining dependencies and compiler limits: cube-atlas admission and catalog wrapper constructors/lookups in `games/halo/assets/media/modern_media.c` and `media_catalog.c`, callback-based `engine/assets/asset_cache.c`, `asset_source.c`, `engine/core/sort.c`, `engine/serialization/datum_checkpoint.c` and `engine/state/registry.c`, AI/navigation (`engine/ai`, `engine/navigation`), inline headers (`memory/hash_probe.h`, `audio/resample.h`, `physics/bsp2d_query.h`, `render/view_geometry.h`) and controls/SDL/Metal/Vulkan/audio platform bridges remain C boundaries; Python remains the fallback for unsupported hosts and the Blood-only v5 bridges remain unavailable without `--with-blood`. Blood v0.0.20 static libraries still target native macOS arm64 with a macOS 15 minimum, release builds need `--lto=off` (the build scripts pass it for combined archives), and `blood test` target scoping has the reach-noise quirk noted above.

## Accounting for the original archive

Measured at the math checkpoint on Apple silicon (T6020). Compare `ar -tv`
including the sorted symbol index, not the sum of the two standalone archives:
merging replaces their indexes and renames the members.

| Change from 200,320 to 868,936 bytes | Bytes |
|---|---:|
| `blood0_prelink.o` (input) | 326,928 |
| `blood1_prelink.o` (math) | 341,384 |
| `pose.o`, `stick_axis.o`, `frustum.o`, `submission3.o` | -648 + 16 - 24 - 392 = -1,048 |
| sorted index (4,360 to 5,552) | 1,192 |
| archive headers, extended names and padding | 160 |
| **Total** | **668,616** |

Mach-O section bytes from `size -m`, with `nm -n` text intervals attributed
by symbol names (including any trailing alignment):

| Per member | Input | Math |
|---|---:|---:|
| `__text` | 142,656 | 150,976 |
| of which `blood$std.*` | 121,612 | 121,612 |
| other non-package text including runtime glue | 20,392 | 20,392 |
| package bodies | 284 | 2,744 |
| public export entry points | 368 | 6,228 |
| `__blood_blame` | 16,200 | 17,029 |
| other file-backed sections (constants, literals, strings, TLS) | 12,128 | 12,179 |
| rest of object (commands, relocation and symbol/string tables, padding) | 155,944 | 161,200 |

No DWARF sections in either release object. Zero-fill adds 5,749 virtual
bytes each, not file payload. Each library contains **one** `prelink.o`:
one reference pulls in allocator, slab, profiler, unwind and trap support as
well as unused functions. Distinct `chupa_input` and `chupa_math` prefixes
avoid collisions in public runtime glue; they don't share the local runtime.
The inline headers select one implementation per translation unit. Unrouted
callers can still inline C; there is no second full C math library in the
archive. The new clip adapter deliberately retains C for unaligned storage.

`tools/blood_build.py` stages a temporary package whose entry is `chupa`,
with the union of the three FFI lists and untouched namespace sources.
With entry `chupa.math` the compiler silently omitted input exports even
when listed. The build now checks the export set with `nm`. One prefix,
`chupa_engine`, suffices. Combined Blood library: **333,016 bytes**;
merged engine: **532,400**, down 336,536 from the checkpoint with two more
operations. The source packages remain independently testable.

## Stripped Halo executable bytes

Same arm64 macOS 15 target, normal game optimization flags, engine `-O2
-ffp-contract=off`, no LTO, same dependencies. Both columns use `strip`;
the second also passes `-Wl,-dead_strip` at link time. Dead stripping is an
experiment here, not a change to production link flags.

| Build | Normal | Dead strip |
|---|---:|---:|
| C | 37,088,664 | 34,804,952 |
| Original input + math | 37,438,552 | 34,821,832 |
| Separate packages after adding clip | 37,438,584 | 34,821,864 |
| Combined including clip + blend | 37,256,008 | 34,821,896 |

The original row relinks using the checkpoint's two extracted objects and
C clip/blend objects. Combined growth is 167,344 or 16,944 bytes respectively.
File alignment and signatures matter. In the combined dead-strip link map,
100 live Blood symbol entries total 13,093 bytes vs 1,887 discarded entries
summing to 161,519. Only 248 bytes of blame data remain. Live exports are
stick dead zone, mouse delta, clip, blend, mat3 apply and transform point.
Do not infer that Halo calls every migrated helper from the unstripped symbol
list. Plain `strip` removes names, not unreachable code.

Thin LTO produced a native prelink object without a platform load command;
full LTO produced a 552,840-byte math archive. Both failed normal Apple
linking with unresolved `_inline-asm` in unwind support. Use `--lto=off`;
there is no demonstrated cross-language inlining. `--emit ir` requires a
build entry, and `--rt-prefix` only works for libraries. In a scratch copy,
removing the RNG export attributes and calling the same helper from a `main`
probe produced `mul i32 ..., 1664525` then `add i32 ..., 1013904223` without
signed-overflow assumptions. This is helper IR, not export wrapper IR.

## Historical benchmark results

These are preserved measurement results, not current optimization targets. They describe the earlier math checkpoint only; later subsystem workloads have not yet been measured.

Median ns/op over five alternating process runs; lower is better. Each row
uses 2,048 passes over 256 deterministic inputs, seed 17. Single calls use
non-inlined wrappers; batches let Clang optimize the entire loop over public
APIs. These are throughput measurements, not serialized latency. The scene
case composes transforms, transforms a center and tests a ray. No fast math.

| Operation | C single | Blood single | C batch | Blood batch |
|---|---:|---:|---:|---:|
| Copy control | 0.94 | 0.94 | 0.19 | 0.20 |
| Non-inlined scalar LCG ABI | 1.55 | 2.78 | 0.94 | 2.47 |
| LCG advance | 0.94 | 2.78 | 0.31 | 2.16 |
| Next u16 + state | 0.94 | 7.24 | 0.43 | 6.68 |
| Floor log2 | 12.92 | 7.37 | 13.27 | 6.73 |
| Ceil log2 | 13.18 | 7.70 | 13.68 | 7.05 |
| Nearest isqrt | 10.62 | 37.73 | 10.70 | 37.47 |
| Determinant | 1.37 | 7.38 | 1.32 | 7.02 |
| Apply | 1.25 | 8.41 | 0.94 | 9.33 |
| Transpose | 1.02 | 10.20 | 0.88 | 9.21 |
| Mat3 inverse | 3.15 | 10.64 | 2.98 | 10.01 |
| Vector | 1.29 | 44.65 | 1.09 | 40.49 |
| Point | 1.45 | 8.58 | 1.24 | 8.16 |
| Inverse vector | 1.70 | 41.82 | 1.46 | 40.98 |
| Inverse point | 1.87 | 42.33 | 1.69 | 40.67 |
| Transform inverse | 2.17 | 41.57 | 1.83 | 43.79 |
| Compose | 5.85 | 46.78 | 5.74 | 44.98 |
| Matrix4 | 12.15 | 11.68 | 2.36 | 10.99 |
| Ray | 2.25 | 15.66 | 1.41 | 14.38 |
| Segment | 2.12 | 14.62 | 1.50 | 14.19 |
| Clip | 18.42 | 60.26 | 17.94 | 59.25 |
| Blend | 2.63 | 8.72 | 2.03 | 8.26 |
| Scene | 8.11 | 67.65 | 6.99 | 66.61 |

Scene throughput fell from 143.1 to 15.0 million ops/s. Stripped benchmark
executables: 68,344 vs 85,840 bytes. Separate warmed dyld interposition
observed zero malloc/calloc/realloc/mmap calls in the loops on either side;
this excludes startup and cannot detect reuse inside a private arena.
The runner prints throughput and static instruction counts by symbol, not
dynamic instructions: wrappers can tail-branch and counts exclude callees.

`otool -tvV` shows `madd` in the 13-instruction advance export, but also a
trap-guard reset. The matched scalar control suggests ~1.2 ns extra per
single export, not a universal ABI constant. Floor log uses `clz`. Matrix4
uses NEON `fmul.4s` and `fadd.4s` without contraction; `setjmp`, blame and
contract failure paths remain. Vector also calls export enter/leave. SIMD
inside a kernel does not restore C's cross-call loop optimization.

## Safety boundaries and reproduction

Clip borrows aligned disjoint Vec3 slices; exact aliasing first snapshots
only the input into bounded stack storage. Other overlap remains outside the
API. Capacity is checked before merging; 513/514 signal exhaustion/restore
outside the 0..512 count range. The C adapter owns validation and restoration.
Quaternion blend selects the shortest hemisphere but **does not normalize**,
matching the existing API. Normalization stays with callers. No bit differences
were observed in the exercised clip and quaternion comparisons; this is not
proof of full-game determinism or portability of Blood's aggregate ABI.

```sh
python3 configure.py --engine-only && ninja engine
wc -c build/engine/libchupa_engine.a
python3 configure.py --engine-only --with-blood && ninja -v engine
ar -tv build/engine/libchupa_engine.a
size -m build/engine/libchupa_blood.a
nm -n build/engine/libchupa_blood.a
for ns in input math animation; do blood test chupa.$ns --release; done
PYTHONPATH=tools python3 -m pytest -q -rs tools/test_engine*.py tools/test_saved_game*.py tools/test_glb_scene.py tools/test_visual_parity.py
python3 -m unittest -v tools.test_visual_parity  # with NumPy and Pillow
python3 tools/benchmark_engine_blood.py --runs 5
otool -tvV build/engine/bench/blood
```

For matched game builds, run from the repo root with local Halo dependencies.
Use a separate Ninja file so regeneration cannot revert the C deployment
floor. Preserve the response file for the second link.

```sh
set -e
d=$(mktemp -d)
for mode in c blood; do
  opt=''; if [ "$mode" = blood ]; then opt=--with-blood; fi
  python3 configure.py $opt
  perl -pe 's/arm64-apple-macos13\.0/arm64-apple-macos15.0/g' build.ninja > "$d/$mode.ninja"
  ninja -f "$d/$mode.ninja" -d keeprsp build/macos/chupathingy
  strip -o "$d/$mode.normal" build/macos/chupathingy
  ninja -f "$d/$mode.ninja" -t commands build/macos/chupathingy | tail -1 > "$d/$mode.link"
  sed "s|-o build/macos/chupathingy |-Wl,-dead_strip,-map,$d/$mode.map -o $d/$mode.dead |" "$d/$mode.link" | sh
  strip "$d/$mode.dead"
  wc -c "$d/$mode.normal" "$d/$mode.dead"
done
grep -a '^0x.*_chupa_blood_' "$d/blood.map"
```

Local checks covered engine fixtures, differential and C++ linkage tests,
AI and saved-game tests, and offline visual budgets/manifest checks. Live
simulation, reference captures and display-dependent rendering were not run.
