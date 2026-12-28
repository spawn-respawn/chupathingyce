# Chupa engine

Chupa is a standalone game engine in development, with Blood as the primary implementation language for reusable engine functionality and native asset conversion. Halo is a compatibility consumer and practical content target; Halo rules and legacy tag schemas belong in game-specific importers, not reusable runtime modules. Existing C implementations remain temporary fallbacks, platform bridges or differential references where compiler/platform support requires them. The staged migration and source audit are in [BLOOD_ROADMAP.md](BLOOD_ROADMAP.md).

## Launch model

Applications are **Blood-first**: the executable entry point is a Blood
`main` in a game package, and `engine/app` (`chupa.app`) owns the host startup
contract (`AppHost`), fixed-step frame timing (`AppClock`), and the optional
`GameModule` C ABI connector (`engine/app/connector.h`). Platform backends stay
C/Objective-C bridges (`engine/platform/app_host.m`). C game modules call back
into the Blood engine through the generated `chupa_engine.h` header
(`tools/engine_header.py`).

## Using the engine

Blood consumers depend on the single `chupa.engine` package in
[`chupa/`](chupa/README.md). It re-exposes every engine namespace
(`chupa.math`, `chupa.assets`, `chupa.entities`, `chupa.audio`, `chupa.input`,
`chupa.script`, `chupa.physics`, `chupa.simulation`, `chupa.render`, ...).
`games/halo_blood/app` is the reference consumer.

The standalone build is strict: `tools/engine_build.py` accepts inputs only
from `engine/` (enforced by `tools/test_engine_package.py`), and Halo policy
lives in separate consumer archives. Two contracts are frozen:

- [platform/HOST_SERVICES.md](platform/HOST_SERVICES.md) — the 17 synchronous
  `extern service` boundaries and every package FFI symbol
  (`tools/engine_boundaries.py --check`).
- [platform/BACKENDS.md](platform/BACKENDS.md) — the decision to keep concrete
  window/input/renderer/audio bridges behind thin C/Objective-C headers
  (`tools/engine_backends.py --check`).

[FALLBACK.md](FALLBACK.md) records the fallback-only C policy and the current
inventory (`tools/engine_fallback.py --check`). The C ABI archive is now built
from the package itself: `engine/chupa/abi.blood` holds generated root wrappers
(`tools/engine_abi.py --check`) for all 185 C exports, so the package source and
the C ABI have one source of truth.

For a Blood-only host, [platform/HOST_KIT.md](platform/HOST_KIT.md) lists the
reusable C sources that satisfy the default `chupa_host_*` thunks, GLB image
bridge and file-backed catalog. Blood target selection defaults per host and
can be overridden with `BLOOD_TARGET` (Linux `x86_64-unknown-linux-gnu` /
`aarch64-unknown-linux-gnu`, macOS `*-apple-macos15.0`); CI cross-builds the
Linux archive and runs `blood test --release`.

## Reusable game-layer modules

Beyond the migrated subsystems, the engine package includes bounded,
allocator-free Blood modules for game-layer work:

- `entities/scene.blood` — generation-checked scene graph with parent-first
  world transforms, reparenting/removal rules and visibility chains.
- `audio/mixer.blood` — voice pool with priority/age stealing, buses, stereo
  gains, linear resampling and saturating mix into caller buffers.
- `input/mapping.blood` — additive key/button/axis action mapping with dead
  zones, clamping and action edge detection.
- `assets/pipeline.blood` — content-addressed asset graph validation,
  deterministic topological planning, digest verification, budgeted load
  batches, and `asset_fetch`/`asset_fetch_plan` verified reads through the
  synchronous `AssetRead` host source.
- `script/vm.blood` + `script/dispatch.blood` + `script/bindings.blood` —
  sandboxed stack VM with instruction budgets, resume after budget exhaustion,
  typed events, latching faults, a bounded event router that drains VM events
  into game actions, and linear bindings between script variables and a
  caller-owned game state array.
- `render/scene_pose.blood` — scene node to `SubDrawPose` bridge (TRS matrix
  conversion, visibility, optional skin pose pointer), bulk pose collection,
  and rigid attachment to an animated joint (`scene_animation_attachment`).

`games/halo_blood/runtime` uses the game-layer modules directly: input actions,
single-stream mixer playback/resampling with simultaneous cues mixed into one
buffer, scene-graph camera hierarchy and asset graph validation. Gameplay
input uses the original action mapping; the preview has no synthetic scripted
fire dispatch. The engine's script VM and dispatch router remain tested by the
engine packages. Large state structs expose
reset/restart helpers for reuse without reallocation.

Standalone engine modules do not include Halo headers or depend on game
assets, platform ports, or Xbox ABI defines. `render/bc_decode.h` decodes BC1, BC2, BC3 and BC7 mip levels
for both OpenGL and Metal. `render/texel_decode.h` converts uncompressed
linear and Morton-ordered mips to ARGB using checked source and destination
spans. Their Blood implementations live in `render/bc_decode.blood` and
`render/texel_decode.blood`; `render/ktx2.blood` owns the reusable RGBA8 KTX2
layout writer, and the C headers remain fallback and differential contracts. Texture headers, guest memory, and GPU uploads stay in the port adapters. `math/convex_clip.h` clips a convex polygon against
a plane without knowing Halo's BSP tree, tag blocks, or point types.
`audio/ima_adpcm.h` provides IMA sample coding and Xbox block decoding for
the mixer, hit sounds, and MCC audio conversion. Audio devices, resource
lookup, and MCC's alternate block semantics stay with the callers.

- `memory/`: a caller-owned scratch arena, byte queue, bounded hash-table
  probing, and fixed-capacity packed arrays with ordered removal. `arena.blood`,
  `byte_queue.blood`, `fixed_array.blood` and `block_pool.blood` own the
  portable implementations; Halo retains its array layout and growth policy,
  movable pools, and hash-table storage.
- `core/fixed_step.h`, `physics/bsp_query.h`, `physics/ground.h` and
  `physics/walker.h`: fixed-step catch-up, checked CBSP tables and swept
  capsule/ray/ground queries, and bounded slope-aware walker movement. Their
  Blood implementations live in `core/fixed_step.blood` and `physics/*.blood`;
  `simulation/loop.blood` composes spawn selection, player input, practice
  encounter state and pose snapshots for the standalone preview loop. C
  adapters retain fallback implementations without `--with-blood`.
- `memory/block_pool.h`: caller-owned movable storage indexed by full datum
  handles. Borrowed bytes can move on resize or explicit compaction. Free
  bytes include holes; contiguous tail space is capacity minus end. The Blood
  implementation is in `memory/block_pool.blood`.
- `state/registry.h`: bounded region registration, staged restore at a tick
  barrier and CST1 framing. Failed decoding never publishes candidates.
  Games own storage, reference validation and non-failing publication.
  `serialization/schema.h` projects named 1/2/4-byte scalars into packed
  little-endian rows; it does not infer layouts or follow pointers.
- `serialization/`: streaming IEEE CRC-32 and unaligned 2/4/8-byte swaps;
  `serialization/crc32.blood` and `schema.blood` own the portable CRC and
  scalar projection paths; Halo retains its raw-CRC interface and byte-swap
  schema interpreter.
- `math/transform3.h`: 3D basis/vector operations, uniform-scale transforms,
  inverses, and composition. Halo retains its legacy matrix layouts.
- `math/integer_bits.h`: integer logarithms and rounded integer square roots.
- `core/sort.h`: allocation-free in-place sorting with caller-owned comparison
  context. Halo retains its typed sort entry points and existing tie order.
- `math/random_lcg.h`: deterministic 32-bit simulation RNG. Halo owns global
  seed policy, sampling ranges, and random direction generation.
- `math/sphere_query.h`: fast segment and ray tests against spheres. Halo
  retains its point/vector types and no-hit sentinel.
- `render/static_scene.h` and `render/renderer3.h`: shared triangle ranges,
  base-color and emissive materials, alpha masks and blending, mipmaps, optional
  RGB lightmaps on UV1, instance transforms and local-box frustum tests.
  Optional CHUPA_surface materials add camera-locked skies, distance fog, UV
  motion, texture combiners and bump-mapped cube-atlas reflections. Optional
  GLB records drive atmosphere zones, sky rotation, point and directional
  lights, shadow mapping and particle billboards (see docs/halo-glb.md).
  `platform/glb.blood` now owns GLB/glTF parsing, accessor decoding, streams,
  images (with a host KTX2 callback and thin PNG/JPEG bridge), materials and
  extensions, node/instance transforms, skins and animation clips;
  `platform/glb.c` and `glb_motion.c` are host/fallback adapters. The
  backends live in `platform/metal_renderer.m` and `platform/vulkan_renderer.c`.
  No platform adapter is linked into the standalone archive apart from the
  optional Blood host adapters.
- `render/submission3.h`: portable scene validation and draw selection
  (`render/submission3.blood`); upload
  vertices, optional 32-bit indices, skin influences and textures once per backend.
  Primitive ranges address indices when present, vertices otherwise. Start each
  frame with the camera, aspect, time and optional poses; drain shadow, color
  and particle packets in order. This keeps culling, sky/opaque/blended ordering,
  transforms, zone transitions and lighting independent of GPU commands.
  Metal sources live in `platform/shaders/scene.metal` and `world.metal`.
  Ninja embeds them at build time; the viewer compiles them at startup without
  depending on the working directory or the offline Metal compiler.
- `render/frustum.h` and `render/view_geometry.h`: cropped perspective lenses,
  world-space frustum construction, viewport projection, and sphere culling.
  `render/frustum.blood` owns lens/matrix/frustum arithmetic; the caller owns
  camera pose, clip-space depth encoding, and near-plane policy.
- `physics/bsp2d_query.h`: bounded point traversal with caller-supplied nodes;
  Halo retains tag layouts, packed child indices, and diagnostics.
- `physics/convex_edge2.h`: closest-feature and line/half-plane queries;
  `physics/convex_edge2.blood` and `room_collision.blood` own the portable
  queries; Halo retains BSP edge traversal and maps hits back to its surface IDs.
- `core/frame_pacing.h`: counter conversion, refresh-rate cadence, and bounded
  tick-aligned blank selection (`core/frame_pacing.blood`). Halo owns clocks,
  vsync, and capture policy.
- `audio/resample.h`: linear interpolation and Kaiser-windowed sinc weights;
  `audio/ima_adpcm.blood` owns IMA expansion/quantization and Xbox ADPCM block
  decoding; the mixer retains its filter presets, phase tables, and sample
  history.
- `entities/handle.h` and `entities/datum.h`: fixed slots in caller-owned
  memory. Each row starts with a 16-bit generation; allocation zeroes a row,
  deletion leaves a hole, and scanning follows slot order. Explicit allocation
  preserves the supplied identity and consumes one generation. Unlike the
  presentation pool, deleting a row never moves another. The Blood
  implementation is in `entities/datum.blood`.
- `serialization/datum_checkpoint.h`: DPM1 stores allocator state, handles
  and codec-defined logical payloads with a CRC. Restore decodes into scratch
  before changing the live rows. This is a pool format, not a replacement
  for the game's whole-world checkpoint or a serializer for raw pointers.
- `entities/snapshot.h`: a presentation snapshot contains a generation-aware
  handle, a definition key and a world matrix, not simulation or GPU pointers.
  `entities/snapshot.blood` implements pool lookup, insertion, removal and
  binding through thin C adapters.
  `chupa_entity_pool_init` takes dense snapshot storage and a caller-owned
  16-bit index per addressable slot. Insert, remove, clear and full-handle
  lookup take constant time. Removal moves the last row; never retain row
  numbers across mutations. The caller supplies generations. Discard a frame
  if any insert fails, before publishing it with `chupa_entity_bind`.
  `chupa_entity_bind` matches the pool against up to 256 caller-owned
  presentation slots. Surviving identities keep their slots even if enumeration
  order changes. Unsubmitted entities disappear. A rejected batch leaves the
  previous bindings unchanged. The caller owns level resets and any parallel
  pose data; this module does not own or advance the simulation.
- `animation/pose.h` (`animation/pose.blood`): validate a parent-first rig and immutable per-joint
  tracks with `chupa_clip_valid` before playback. Sample two looping or clamped
  players into a caller-owned pose. Translation and scale use linear interpolation;
  rotation curves use shortest-arc spherical interpolation. Full-pose keys and
  crossfades use normalized shortest-hemisphere blending. Joint model transforms
  drive attachments, while model times inverse bind drives the skin palette.
  Both native renderers accept up to 60 joints and four influences per
  vertex. Skinned draws bypass static bounds culling to avoid clipping motion.
  `chupa_glb_load_motion` owns no parser state after import: free the scene
  after upload and keep the motion data for `chupa_glb_sample`. Release it with
  `chupa_glb_motion_free`. The original `chupa_glb_load` is static-only.
- `animation/quaternion_blend.h`: shortest-hemisphere blending; Halo retains
  animation tags, clip selection, and pose evaluation.
- `network/voice_jitter.h`: bounded packet reordering and playout decisions
  (`network/voice_jitter.blood`); capture, transport, and the codec stay with
  the caller.
- [`assets/`](assets/README.md): bounded file and memory reads, a synchronous
  catalog and cache, decoder callbacks, endian-aware binary readers, and
  Blood typed resource handles/validated records with catalog lookup.
- `input/stick_axis.h`: device-independent dead-zone processing; SDL and Xbox
  device handling and bindings remain separate.

## Blood subsystems and conversion

`chupa.serialization` reads bounded little- and big-endian records and patches offsets in place. `chupa.assets` resolves record ranges without constructing pointers. The offline `chupa.halo_import` tool uses both directly for Xbox v5 map validation and bank conversion; no Halo schema is linked into the reusable engine. See [build and differential test commands](BLOOD.md#native-serialization-and-xbox-v5-import).

### Existing math and game adapters

`engine/math/package.blood` is the `chupa.math` workspace package. The first
migrated operations are the exact-width LCG recurrence, `u32` logarithm and
nearest-integer square-root helpers, `transform3`/`mat3` operations, the
column-major `matrix4` product, and sphere-ray queries. Their C headers retain
portable implementations; opt-in engine C units route through centralized
`math/blood_abi.h` declarations. The current C-vs-Blood test compares those
functions in one process (1 million integer inputs, 10 million RNG steps,
2,048 deterministic randomized matrix/transform cases, 1,024 randomized
`matrix4` products, and sphere tangency, zero-direction, interior and endpoint
cases). The out-of-line clipper and quaternion blend also have optional
Blood paths, with ABI declarations local to their C adapters. The tests add
24,000 clipping comparisons and 12,000 quaternion comparisons.

Blood v0.0.19 native static libraries are currently supported only for native
macOS arm64 at a macOS 15 deployment target. Ordinary builds need no Blood
installation and retain macOS 13 compatibility. On the supported host:

```sh
python3 configure.py --engine-only --with-blood
ninja engine
python3 -m pytest -q tools/test_engine_blood.py
blood test chupa.math --release
blood test chupa.input --release
blood test chupa.animation --release
python3 tools/benchmark_engine_blood.py --runs 5
```

The engine and macOS game links use one release `libchupa_blood.a` with
a shared runtime and modular source namespaces. The standalone engine archive
includes this object. The separate input/math targets remain available for
diagnostics, not for linking alongside the combined archive. Build selection
remains opt-in for host compatibility. See [historical measurements](BLOOD.md)
for compiler limitations and reproduction instructions.

Build the host static library with:

```sh
python3 configure.py --engine-only
ninja engine
```

Use a Clang/GCC-style toolchain (`CC` defaults to `clang`, `AR` to `ar`).
Consumers compile with `-Iengine` and link `build/engine/libchupa_engine.a`
(and `-lm` where the host requires it for navigation). Halo builds the
same sources for each target rather than linking this host archive. The
shared LP64 build compiles them directly as C11, without the Halo
prefix or MSVC semantics headers. Use explicit widths for shared
storage and wrapping clocks, including the voice jitter buffer.
On native macOS arm64, add `--with-blood` to enable experimental Blood input,
math and animation (macOS 15 minimum). The standalone archive includes the Blood implementation.
Run `python3 configure.py` without `--engine-only` to restore the Halo targets.

The byte queue uses caller-owned storage; the fixed-step clock bounds
catch-up after a stall. SDL is not a dependency of the engine archive.

## Reusable AI and navigation primitives

These bounded, caller-owned C modules were imported from `engine/main` and
adapted for Halo's native build. They have no ECS or simulation/timeline header
dependencies. Halo's existing campaign actor AI under `games/halo/campaign/ai/` is unchanged.

- `behavior.*`: iterative priority/sequence/leaf trees, validation, cancellation,
  reevaluation and bounded traces (128 nodes, 16 levels).
- `intent.*`: one actor's decision-to-execution batch, with game-owned identity,
  tick and revision types; up to 32 requests with 64-byte copied payloads.
  Execution validates epoch/tick/revision and consumes the batch once. Copying a
  batch is not a safe retry mechanism. There is no global duplicate suppression.
- `behavior_intent.*`: intent emission from behavior leaves and caller-owned RNG.
- `navigation.*`: incremental directed-graph route search, at most 256 nodes and
  2,048 links. Positive link costs, capability gates and revision-scoped routes.
- `surface_navigation.*`: validated BSP-style convex polygon resources, height-aware
  projection, budgeted A* and revision-scoped portal routes, string pulling
  (collision-checked with the search's callback). Separate from the small
  graph, with no Halo dependencies.
- `surface_navigation_jobs.*`: a fixed-memory queue of surface searches from up
  to 32 clients over four shared A* workspaces; per tick at most four begins,
  64 expansions and one checked string-pull, whatever the client count.
  Requests are token-scoped; results stay in their workspace until taken.
- `traversal.*`: route following, smart-link callbacks and reservation cleanup;
  stale graph revisions require replanning.
- `fire_control.*`: automatic fire, tap cadence and bounded charged-shot holds,
  mandatory release ticks, and immediate release on lost firing intent.
- `aim.*`: a difficulty-owned, nonzero aim-error cone scaled by range, tracking
  time and movement.
- `claims.*`: fixed-capacity, independently scoped object claims with expiry,
  renewal and owner release. Halo uses one scope per team (scope 0 for FFA);
  claims coordinate teammates, not opponents, and do not reserve objects from
  humans.

No heap allocation, ECS, timeline, navmesh generation, replicated bot protocol,
objective policy or weapon selection policy is provided by these modules.
Graph arrays must remain alive and immutable during a search; changing links
requires a new graph revision. Snapshot/serialization is the caller's concern;
raw structs and pointers are not a wire format.

## Consumers

These modules define reusable algorithms and data contracts only. A game-side
feature owns perception, world queries, player lifecycle, policy and conversion
to engine actions. The library does not register itself as an extension or
select a game mode.

## Tests

From the repository root:

```sh
python3 tools/test_engine_ai_aim_claims.py --sanitize
python3 tools/test_engine_ai_utility.py --sanitize
python3 tools/test_engine_ai_navigation.py --sanitize
python3 tools/test_surface_navigation.py --sanitize
python3 tools/test_engine_ai_behavior.py --sanitize
python3 tools/test_engine_ai_traversal.py --sanitize
cc -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Iengine tools/test_engine_ai_fire_control.c engine/ai/fire_control.c \
  -o /tmp/test-bot-fire
/tmp/test-bot-fire
ninja macos
```

The behavior runner covers the available behavior/definition tests. Timeline,
ECS, standalone intent and behavior-intent runners from the original engine
are not present here; their former documentation references are not claims of
coverage in this repository.
