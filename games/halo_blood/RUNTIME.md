# Independent Halo runtime

`games/halo/native` (`chupa_native`) is the application. Build it with Blood,
not the legacy build graph. `games/halo` C gameplay remains an independent
reference. Compare inputs, state transitions and outputs in tests; never route
production calls between implementations. No new migration shims, exported
function inventories or replicated C layouts. Preserve wire, asset and platform
formats at their boundaries only.

## Dependency and ownership contracts

- **Application:** one fixed-step clock, one input map, one active world. Load
  and validate a candidate before publishing it. Simulation advances only on
  ticks. Presentation may run zero or many times between ticks. The smoke path
  must consume the same gameplay events as interactive play.
- **World:** map-scoped immutable geometry, collision, spawn points, definitions
  and samples. Runtime IDs index validated resources, never tag addresses.
  The application owns their lifetime. Stop presentation, retire voices and
  release device handles before dropping the bank and world. Reload must not
  leave callbacks or handles pointing at the old map.
- **Simulation:** `SimState` is authoritative today. Expand the single encounter
  into Blood-owned generational entity storage using `engine/entities`; a
  scene node is not a gameplay entity. Resolve input, movement/vehicle physics,
  weapons, projectile contacts, damage and destruction in stable tick order.
  Publish read-only poses and events after committing state. Neither sound nor
  renderer writes back into simulation.
- **Sound:** `SimEffects` → `sound_events` → `SoundScene` + `SoundBank` →
  `sound_mix` → bounded stereo S16 blocks at 44100 Hz. A voice borrows a bank
  entry until completion, stop or replacement. No tag lookup, decoding or
  allocation per sample. For world audio replace encounter booleans with an
  ordered bounded event list (tick, emitter generation, cue, start/update/stop,
  position, velocity, gain, pitch). Never coalesce repeated shots. Resolve
  emitter transforms from the committed snapshot; stop attached loops on stale
  generations. Device queue depth is backpressure, not simulation time.
- **Platform:** SDL input/window/time and audio transport, Metal execution,
  external image decoding. `host_audio.c` unwraps the opaque SDL stream for
  queued-byte queries and appends; whole-clip play clears the stream and is
  unsuitable for streaming. The Metal submission callback is a remaining host
  dependency, not a model for new gameplay code.

## Runtime audit by execution path

| Area | Usable today | Missing or redundant |
|---|---|---|
| `engine/app`, `games/halo/native` | Blood clock, controls, interactive loop, camera, encounter loading and teardown | Smoke and interactive loading duplicate setup. `halo_blood/main/main.blood` models app transitions, not a second entry point. |
| `engine/platform`, `assets`, `halo_blood/tags` | Catalog validation, bounded world reads, GLB/KTX2, converted CBSP and spawns; tag readers and layout validation | Converted Blood Gulch is not raw `.map` support. Need scenario instantiation, references and external resource resolution, including sound data. |
| `engine/physics`, `simulation`, `entities` | BSP queries, walker, spawn, pickup, rifle fire, target shield/health and poses; scene handles and datum storage primitives | Single encounter, no general live entity registry. Move Halo-specific encounter rules out of reusable simulation as the world grows. |
| `halo_blood/gameplay` | Projectile aim/deceleration, vehicle motion/flags and related rules are reusable policy | Need live projectile creation, sweep, hit and retirement; seats, driving, vehicle collision and damage in the same world. |
| `engine/audio`, `native/audio.blood` | Xbox ADPCM block decoding, resampling, bounded priority mixer, persistent overlapping map cues and completion | Optional Xbox Blood Gulch bank (see below); not a general streaming cache or all-map sound system. |
| `halo_blood/sound`, `assets/cache` | Class tables, permutation rules, fades, obstruction math, prioritization and playback state machines; cache reference rules | `SoundVoiceLive` depends on legacy services. Reuse the rules with bank IDs and native voice ownership, not a parallel DirectSound device, Xbox cache layout or `game_sound.c` adapter. |
| `engine/render`, `native/render_bridge.blood` | Blood pose/submission validation and Metal presentation | Expand from encounter bindings to world snapshots. `halo_blood/native/host_*` models host policy, not a second platform implementation. |
| `halo_blood/adapters`, `*_abi.h` | Reference and differential fixtures only | Do not link the entire compatibility package to access one helper. Extract reusable Blood logic into dependency-clean modules first. |

## Blood Gulch sound path

Run `build/chupa-native --sound-map build/bg-demo/input/bloodgulch.map`.
Add `--smoke` for a headless run. The map is user-provided; geometry,
collision and encounter data still come from the converted world package.

- The Xbox v5 reader accepts compressed or unpacked Blood Gulch up to 64 MiB.
  It resolves seven named cues: rifle pickup, fire, dry fire, shield hit,
  grass running, Slayer announcer and the scenario ambient loop. The tested
  map has 18 roots. Linked fragments are decoded in chain order, not disk
  order. A cyclic chain or missing required cue rejects the entire bank.
- This is a resident cache (64 roots, 16 MiB stereo PCM ceiling), not a
  demand-paged Xbox cache. Decode happens before simulation. No pointer into
  map bytes survives loading. Voice replacement changes a slot's sample ID;
  shutdown fades for 100 ms, drains with a one-second deadline, then releases
  the stream, device and map resources. The application does not hot-swap maps.
- The engine mixer consumes the original rate. Per-cue limits, minimum ages,
  emitter ownership, announcer replacement/ducking and sequential permutation
  selection live in Blood. The ambient track fades in over three seconds and
  switches at sample boundaries. The local weapon stays centered, footsteps
  vary with travel, and shield impacts track the target with stereo pan,
  distance gain and a collision ray. Losing focus freezes interactive play.
- This is not full legacy parity. The encounter has one target and one
  announcer line. Arbitrary dialogue, multiple pitch ranges, material selection,
  non-ADPCM formats, arbitrary loop start/stop/detail tags, environmental
  reverb, multiple listeners and general streaming are not covered.
  Device consumption is not an acoustic or perceptual comparison.

## Acceptance gates

Run `blood build games/halo/native -o build/chupa-native`, then
`build/chupa-native build/bg-demo/standalone --smoke` and an interactive run
without `--smoke`. Headless mixing proves PCM output, not device playback.

1. Blood Gulch spawn, walk, pickup, fire, damage, visible poses and overlapping
   non-silent PCM with all voices retired. Exercise actual SDL playback separately.
2. Before calling sound complete: resolve real map permutations, enforce class
   and emitter limits, exercise cache misses, speech replacement, moving listener,
   occlusion, pitch, seamless loops, fades, pause/resume, device drain and map
   reload. Compare event traces and audio against the independent reference.
3. Demonstrate two simultaneous projectiles, collision and damage, vehicle entry,
   driving and exit with synchronized visuals and moving audio. Repeat after
   reload. No subsystem is complete solely because its helpers or fixtures pass.
