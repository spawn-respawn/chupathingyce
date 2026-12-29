# Independent Halo runtime

`games/halo_blood/app` (`chupa_native`) is the application. Build it with Blood,
not the legacy build graph. `games/halo` C gameplay remains an independent
reference. Compare inputs, state transitions and outputs in tests; never route
production calls between implementations. No new migration shims, exported
function inventories or replicated C layouts. Preserve wire, asset and platform
formats at their boundaries only.

## Packages

- `app/` owns argument parsing, host initialization, fixed-step scheduling,
  window and device lifetimes, and shutdown. Its local C/Objective-C files
  connect to the platform backends, not C gameplay.
- `runtime/` (`chupa.halo.runtime`) is a separate game library. Its
  `assets/`, `gameplay/`, `render/` and `sound/` directories are part of that
  package. Both entry paths use `open_world`, `advance` and `close_world`.
  Failed loads free the GLB arena before returning. Presentation devices
  close before the app releases the world.
- Both packages consume `chupa.engine` and `chupa.app`. The runtime also
  consumes `chupa.halo.objects` (`gameplay/objects/storage/`), `chupa.halo.classes`
  (`sound/classes/`), `chupa.halo.focus` (`camera/focus/`), `chupa.halo.cache`
  (`assets/cache/`) and `chupa.halo.tags` (`tags/`). The legacy ABI wrappers
  for tag policies live separately in `adapters/tags.blood`. Neither standalone
  package depends on `chupa.halo` or its adapters.

## Dependency and ownership contracts

- **Application:** one fixed-step clock, one input map, one active world. Load
  and validate a candidate before publishing it. Simulation advances only on
  ticks. Presentation may run zero or many times between ticks. The smoke path
  must consume the same gameplay events as interactive play.
- **World:** map-scoped immutable geometry, collision, spawn points, definitions
  and samples. Runtime IDs index validated resources, never tag addresses.
  `runtime/world.blood` initializes the original object arena sizes, header
  datum pool and block pool, and discards them on load failure or shutdown.
  A render instance is not a game object. The original object-header block
  allocation and scenario name ownership are ported in
  `gameplay/objects/storage/object_map.blood`, including shrink/grow relocation.
  `runtime/assets/object_definitions.blood` reads the verified full offline
  object catalog emitted from tag data; it does not invent game fields.
  `--object-catalog PATH` loads and validates it during `open_world`, and an
  invalid catalog rejects the world before any devices open. It has no effect
  on the preview encounter, which has no gameplay objects.
  Initial placement data construction is also in that package; definition
  references and owner relationships are supplied by the caller. Full
  tag-backed object creation, scenario placement, activation, update and
  deletion belong to the Halo gameplay migration; no placeholder object state
  is published until they exist. Stop presentation, retire voices and
  release device handles before dropping the bank and world. Reload must not
  leave callbacks or handles pointing at the old map.
- **Simulation:** `SimState` is authoritative for the converted preview
  encounter. Expand the single encounter into Blood-owned generational entity
  storage using `engine/entities`; a scene node is not a gameplay entity.
  The preview's input handling keeps presses from tickless frame intervals for
  the next tick, then clears them after that tick. It does not add a second
  button mapping or script dispatch. Resolve input, movement/vehicle physics,
  weapons, projectile contacts, damage and destruction in stable tick order.
  Publish read-only poses and events after committing state. Neither sound nor
  renderer writes back into simulation.
- **Sound:** `SimEffects` → `dispatch_tick` → `SoundScene` + `SoundBank` →
  `sound_mix` → bounded stereo S16 blocks at 44100 Hz. The original preview
  dispatches pickup, shot, empty and hit as independent synchronous calls in
  that order, with pickup/hit messages before their sound. There is no shared
  gameplay bus in the reference to replace that order. `runtime/events.blood`
  owns this dispatch; both smoke and interactive play call the same tick path.
  Reachability of simultaneous pickup and shot is preserved rather than forced
  into mutually exclusive cases. A voice borrows a bank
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
| `engine/app`, `halo_blood/app`, `halo_blood/runtime` | Blood clock, shared world and tick path, controls, camera and teardown | `halo_blood/main/main.blood` models historical app transitions, not a second entry point. |
| `engine/platform`, `assets`, `halo_blood/tags` | Catalog validation, bounded world reads, GLB/KTX2, converted CBSP and spawns; tag readers and layout validation | Converted Blood Gulch is not raw `.map` support. Need scenario instantiation, references and external resource resolution, including sound data. |
| `engine/physics`, `simulation`, `entities` | BSP queries, walker, spawn, pickup, rifle fire, target shield/health and poses; scene handles and datum storage primitives | Single encounter, no general live entity registry. Move Halo-specific encounter rules out of reusable simulation as the world grows. |
| `halo_blood/gameplay`, `runtime/simulation.blood` | Scenario rifle flight, BSP sweeps and retirement; fall damage and shield recovery | Need live damageable objects, unit hits, seats, driving and vehicle collision. The preview encounter is a converted test fixture, not gameplay-object spawning. |
| `gameplay/objects/storage` | Converted object type sizes/masks, header allocation blocks, object block references and tracked scenario names | Need tag-backed model registration, full object initialization, placement, object type update hooks and destruction passes to create real gameplay objects. |
| `engine/audio`, `runtime/sound`, `runtime/assets/sound_map.blood` | Xbox ADPCM block decoding, resampling, bounded priority mixer, persistent overlapping map cues and completion | Optional Xbox Blood Gulch bank (see below); not a general streaming cache or all-map sound system. |
| `halo_blood/sound`, `assets/cache` | Class tables, permutation rules, fades, obstruction math, prioritization and playback state machines; cache reference rules | `SoundVoiceLive` depends on legacy services. Reuse the rules with bank IDs and native voice ownership, not a parallel DirectSound device, Xbox cache layout or `game_sound.c` adapter. |
| `engine/render`, `app/render_bridge.blood` | Blood pose/submission validation and Metal presentation | Expand from encounter bindings to world snapshots. `halo_blood/native/host_*` models host policy, not a second platform implementation. |
| `halo_blood/adapters`, `*_abi.h` | Reference and differential fixtures only | Do not link the entire compatibility package to access one helper. Extract reusable Blood logic into dependency-clean modules first. |

## Blood Gulch scenario startup

```sh
blood build games/halo_blood/app -o build/chupa-native
build/chupa-native
```

From the repository root, plain launch opens the main menu. The app preloads
`build/bg-demo/input/bloodgulch.map` and the converted surface package at
`build/bg-demo/standalone` before opening the window. Both must be available.
Choose **Play local → Blood Gulch → Start game**. Navigate with the mouse or
arrow keys and Enter. On Starting point, Left/Right cycle the eligible starts.
Controls and Quit are available from the main menu. Escape pauses or resumes
in play; End game returns to the main menu. WASD moves, Space jumps, E picks
up a nearby rifle and left mouse fires. Enter after death restarts the local
session at the selected start, resetting pickups, ammunition and vitals.

`--play` bypasses the menu. `--scenario-map PATH` selects a local Xbox map;
add `--menu` to show selection screens. Bounded `--frames N` runs go directly
into play unless `--menu` is specified. Passing only a converted package,
`--sound-map`, or `--smoke` without `--scenario-map` still runs the preview.
`app/frontend.blood` owns input edges, page transitions and HUD layout; the
host draws and caches the canvas, compositing it in Metal before readback.
The menu uses the package's existing frontend images and navigation cues.

This is a walkable scenario, not a complete Slayer match. `--scenario-map`
uses one validated retail Xbox cache for starts and audio. It cannot be
combined with `--sound-map`. The converted catalog still supplies the GLB
and CBSP for Blood Gulch; neither `objects.json` nor `.spawn` is read.
The loader checks the scenario identity, multiplayer type and sole BSP
reference, then chooses the first BSP 0 or unassigned start eligible for
solo Slayer by default. Selection is deterministic, not multiplayer spawn scoring.
The local map has 71 records, 16 eligible, with #36 selected. No eligible
start is a load failure. The guide and preview target are inactive.

The scenario resolves two assault rifle placements from single-option item
collections. Each has independent pickup state. The converted surface has
one rifle draw span, so only the nearest available rifle is shown. Surfaces
without those model bindings remain walk-only. Pickup checks distance and BSP
occlusion. The rifle uses map magazine, trigger and projectile data. Shots
sweep the converted BSP, report surface contacts and retire on contact or at
range. There are no live enemies or damageable scenario objects yet. Player
health, shield, recharge and landing damage come from map tags. The HUD shows
vitals, pickup proximity, ammunition and the reticle. Other items, vehicles
and match rules remain unwired. Use `--scenario-map PATH --smoke` to check
settling at all eligible starts, movement, camera and visibility.

## Blood Gulch sound path

Run `build/chupa-native --sound-map build/bg-demo/input/bloodgulch.map`.
Add `--smoke` for a headless run. The map is user-provided; geometry,
collision and encounter data still come from the converted world package.

- The retail Xbox v5 reader accepts compressed or unpacked maps up to 320 MiB.
  It verifies the cache header before decompression, then runs the Blood tag
  validator and schema callbacks in a private address window at the Xbox tag
  base. Only accepted tag bytes (including corrections) reach the audio reader.
  This does not validate the separate BSP as a full gameplay world or create
  scenario objects. The reader indexes sound tags, pitch ranges, roots and linked fragments. Shared
  tails are valid, cycles are not. The local Blood Gulch fixture has 899
  indexed permutations. A malformed map or missing required encounter cue
  fails loading instead of falling back to converted clips.
- `runtime/sound/sound_bank.blood` owns the unpacked map bytes. Playback
  decodes bounded Xbox ADPCM windows in chain order, not the whole map to
  PCM. Without a sound map the bank holds four converted stereo clips.
  Shutdown fades for 100 ms, drains with a one-second deadline, then releases
  the stream, device and map resources. The application does not hot-swap maps.
- The engine mixer consumes the original rate. Per-definition limits shared
  across cue aliases, minimum ages,
  emitter ownership, announcer replacement/ducking and sequential permutation
  selection live in Blood. The ambient track fades in over three seconds and
  switches at sample boundaries. The local weapon stays centered, footsteps
  vary with travel, and shield impacts track the target with stereo pan,
  distance gain and a collision ray. Losing focus freezes interactive play.
- This is not full legacy parity. The encounter has one target and one
  announcer line. Arbitrary dialogue, non-ADPCM map formats, general loop start/stop/detail
  tags, full environmental reverb, multiple listeners and disk paging are
  not covered.
  Device consumption is not an acoustic or perceptual comparison.

## Acceptance gates

```sh
blood build games/halo_blood/app -o build/chupa-native
build/chupa-native build/bg-demo/standalone --smoke
build/chupa-native --smoke --sound-map build/bg-demo/input/bloodgulch.map
build/chupa-native --smoke --scenario-map build/bg-demo/input/bloodgulch.map
blood test games/halo_blood/runtime --engine vm
blood test games/halo_blood/gameplay/objects/storage --engine vm
blood test games/halo_blood/sound/classes --engine vm
.venv/bin/python -m pytest -q tools/test_blood_native.py
```

The last two smoke runs need a local Xbox map. Run without `--smoke` for
interactive play. `--object-catalog build/bg-demo/objects/objects.json`
loads the full offline object definitions for future gameplay objects. Headless
smoke checks the camera and draw poses before pickup and after firing, plus
mixed PCM. It does not exercise Metal submission or device playback.

1. Blood Gulch spawn, walk, pickup, fire, damage, visible poses and overlapping
   non-silent PCM with all voices retired. Exercise actual SDL playback separately.
2. Before calling sound complete: resolve real map permutations, enforce class
   and emitter limits, exercise cache misses, speech replacement, moving listener,
   occlusion, pitch, seamless loops, fades, pause/resume, device drain and map
   reload. Compare event traces and audio against the independent reference.
3. Demonstrate two simultaneous projectiles, collision and damage, vehicle entry,
   driving and exit with synchronized visuals and moving audio. Repeat after
   reload. No subsystem is complete solely because its helpers or fixtures pass.
