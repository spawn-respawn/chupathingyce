# Independent Halo runtime

`source_blood` (`chupa.halo`) is the application. Build it with Blood,
not the legacy build graph. `source` C gameplay remains an independent
reference. Compare inputs, state transitions and outputs in tests; never route
production calls between implementations. No new migration shims, exported
function inventories or replicated C layouts. Preserve wire, asset and platform
formats at their boundaries only.

## Packages

- `shell/shell_xbox.blood` owns the executable entry and launch options.
  `shell/shell.blood` owns platform initialization and disposal. The same
  `main/main.blood` loop drives menu and gameplay. On map changes only the
  scene-bound renderer is replaced; the SDL window and audio device stay open.
- `port_blood/macos/` links the platform backends, not C gameplay. Menu page
  state, input edges and HUD layout live in `interface/` (`ui_widget*.blood`,
  `interface.blood`, `hud_draw.blood`); the shell is not yet a complete
  implementation of the original C initialization path.
- The root package (`chupa.halo`) owns `shell/`, `main/`, `game/`, `input/`,
  `scenario/`, `render/`, `interface/`, `objects/` (top-level), and the
  remaining game modules. `main/world.blood` owns world loading, teardown,
  scenario restart and raw-map asset assembly. Both entry paths use
  `open_world`, `advance` and `close_world`. Failed loads free the GLB arena
  before returning. Presentation devices close before the app releases the
  world.
- The root package consumes `chupa.engine` and `chupa.app`, plus the
  `chupa.halo.objects` (`objects/storage/`), `chupa.halo.classes` (`sound/`),
  `chupa.halo.focus` (`camera/focus/`), `chupa.halo.cache` (`cache/`),
  `chupa.halo.tags` (`tag_files/`) and `chupa_halo_banks`
  (`port/linux/game/v5/`) subpackages. `sound/` also owns the app sound bank,
  scene and Xbox map reader. The legacy ABI wrappers for tag policies live
  separately in `adapters/tags.blood`.

## Dependency and ownership contracts

- **Application:** one fixed-step clock, one input map, one active world. Load
  and validate a candidate before publishing it. Simulation advances only on
  ticks. Presentation may run zero or many times between ticks. The smoke path
  must consume the same gameplay events as interactive play.
- **World:** map-scoped immutable geometry, collision, spawn points, definitions
  and samples. Runtime IDs index validated resources, never tag addresses.
  `main/world.blood` initializes the original object arena sizes, header
  datum pool and block pool, and discards them on load failure or shutdown.
  A render instance is not a game object. The original object-header block
  allocation and scenario name ownership are ported in
  `objects/storage/object_map.blood`, including shrink/grow relocation.
  `objects/object_catalog.blood` reads the verified full offline
  object catalog emitted from tag data; it does not invent game fields.
  `--object-catalog PATH` loads and validates it during `open_world`, and an
  invalid catalog rejects the world before any devices open. It has no effect
  on the preview encounter, which has no gameplay objects.
  Initial placement data construction is also in that package. Scenario
  placements now resolve retail Xbox object definition tags
  (`objects/object_definition_xbox.blood`), create real object datums and
  node blocks (`objects/storage/object_create.blood`), and keep scenario
  names on the map. `objects/object_definition_table.blood` indexes model,
  collision, physics, weapon and unit metadata for every map definition.
  Campaign actors are descriptors until their encounter activates; activation
  creates their unit objects, and vehicle/campaign movement, facing and
  vitality update those object datums. `objects/storage/object_query.blood`
  iterates live objects and answers sphere queries from object state, and
  presentation snapshots renderable object transforms from the object map.
  Full model-backed scene submission, type-specific object initialization,
  activation rules and deletion passes remain to port.
  Stop presentation, retire voices and release device handles before dropping
  the bank and world. Reload must not leave callbacks or handles pointing at
  the old map.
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
  gameplay bus in the reference to replace that order. `game/events.blood`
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
| `engine/app`, `main/world.blood`, `game/simulation.blood`, `input/controls.blood`, `render/presentation.blood` | Blood clock, shared world and tick path, controls, camera and teardown | `main/main.blood` models historical app transitions, not a second entry point. |
| `engine/platform`, `main/raw_map.blood`, `scenario/scenario_xbox.blood`, `scenario/scenario_runtime.blood`, `tag_files/` | Catalog validation, bounded world reads, GLB/KTX2, converted CBSP, raw-map assembly, full scenario root parsing/instantiation commands, multi-BSP streaming residency/LRU, scenario starts and placements; tag readers and layout validation | External resource/tag data resolution and host object spawning remain adapter boundaries. |
| `engine/physics`, `simulation`, `entities` | BSP queries, walker, spawn, pickup, rifle fire, target shield/health and poses; scene handles and datum storage primitives | Single encounter, no general live entity registry. Move Halo-specific encounter rules out of reusable simulation as the world grows. |
| `game/simulation.blood`, `game/campaign.blood`, `game/vehicles_weapons.blood`, `game/progression.blood` | Scenario rifle flight, BSP sweeps and retirement; fall damage and shield recovery; campaign actors and vehicle/weapon state | Need live damageable objects, unit hits, seats, driving and vehicle collision. The preview encounter is a converted test fixture, not gameplay-object spawning. |
| `objects/storage`, `objects/object_definition_xbox.blood` | Converted object type sizes/masks, header allocation blocks, tag-backed scenario object creation and placement, node-block allocation, object datum fields, tracked scenario names | Need tag-backed model registration, type-specific initialization, activation rules, object type update hooks and destruction passes. |
| `engine/audio`, `sound/sound_bank.blood`, `sound/sound_scene.blood`, `sound/sound_runtime.blood`, `sound/sound_map.blood` | Xbox ADPCM block decoding, resampling, bounded priority mixer, persistent overlapping map cues, tag cache/streaming paging, general impulse/dialogue/looping/detail/music playback, emitters/attachments, multi-listener split-screen, occlusion/obstruction rays, reverb/HRTF state | Optional Xbox Blood Gulch bank (see below); native mixer/hardware output remains the platform boundary. |
| `sound/sound_classes.blood`, `sound/sound_manager.blood`, `sound/sound_dsound_xbox.blood`, `sound/game_sound.blood`, `cache/` | Class tables, permutation rules, fades, obstruction math, live tag cache/pools, prioritizing, callbacks, looping/detail scheduling, render/idle passes, DirectSound channel/stream lifecycle and game-sound queues | Host device/object/scenario callbacks remain adapter boundaries; reuse bank IDs and native voice ownership. |
| `hs/hs_execution.blood`, `cutscene/cutscene_runtime.blood`, `cutscene/cinematics.blood`, `cutscene/recorded_animations.blood` | Bytecode HS VM with pooled threads/globals/sleep/wake/script calls; cutscene camera keyframes/events/titles/letterbox/skip hold and recorded playback | Scenario object/AI/console effects, full audio/rendering and host camera application remain command boundaries. |
| `saved games/save_runtime.blood`, `saved games/player_profile.blood`, `saved games/playlist_profile.blood`, `saved games/game_state*.blood` | Mapfile entry lifecycle, profile/playlist block codecs, deterministic runtime storage with host file commands, backups, last-used tracking and whole-image game-state CRC checkpoints | Platform filesystem/XCreateSaveGame calls and XDK profile signatures remain explicit host boundaries. |
| `engine/render`, `render/`, `port_blood/macos/render_bridge.blood` | Blood pose/submission validation and Metal presentation | Expand from encounter bindings to world snapshots. `native/host_*` models host policy, not a second platform implementation. |
| `adapters/`, `*_abi.h` | Reference and differential fixtures only | Do not link the entire compatibility package to access one helper. Extract reusable Blood logic into dependency-clean modules first. |

## Blood Gulch scenario startup

```sh
blood build source_blood -o build/chupa-native
build/chupa-native
```

From the repository root, plain launch opens the original Chupathingy main
menu. The campaign path reads the retail Xbox map directly in Blood; no
per-map catalog, GLB or CBSP build step is involved. `--campaign-map PATH`
selects a local `a10.map`; the default is
`build/all-maps-bc1-test/source/a10.map`. The main and settings lists load their bounds from
`port/assets/menus` XML at startup. The remaining campaign and multiplayer
selectors still use `tools/halo_campaign_ui.py` output in `build/campaign/ui`.
The multiplayer pictures are built from `ui.map`'s original `mp_map_grafix`, `mp_map_list` and
`map_data` records. Choose **CAMPAIGN** with Enter/left click, pick a level and press Enter/A to
start it. **MULTIPLAYER** opens the original 13-map selector; choose any local
standard map and press Enter/A to start an offline local Slayer session.
`--local-map PATH` starts a raw map directly in local mode. Arrow keys and
mouse pick menu rows/cards; Escape goes back or pauses in play. WASD moves,
Space jumps, E picks up and left mouse fires. The temporary death timer restarts
the selected start; it does not restore an original campaign checkpoint. Local maps and
campaign maps are read from `build/all-maps-bc1-test/source` by default.

`--play` directly runs the Blood Gulch practice path; `--campaign-map PATH`
runs the raw campaign map directly when combined with `--play` or `--smoke`.
The original menu uses `build/bg-demo/standalone/frontend` for its backdrop
and sounds, and `build/campaign/ui` for cooked original menu pictures.
`interface/` owns input edges, page transitions and HUD layout through the
original UI widget and HUD modules; the host composites the retained canvas in
Metal before readback.

This is a playable campaign start, not a complete campaign or Slayer match.
The raw map path uses Blood's existing v5 tag validator, then builds pixel,
structure, direct scene and CBSP data in memory. It consumes the Xbox map
directly, including its scenario starts and audio. The legacy preview and
`--scenario-map` package path remain separate regression routes.
The raw campaign loader checks the scenario identity, campaign type and
structure BSP references, then uses the authored solo start. For maps with
multiple BSPs the first section whose collision geometry has ground under the
start is selected. Selection is deterministic; only the first solo record is
exposed. A missing or invalid start fails loading. All ten campaign levels
load and validate script/encounter tables, cutscene flags and BSP streaming;
`--smoke` also verifies checkpoint capture/restore and profile save/load.
Completing a mission updates the player profile and automatically opens the
next level in sequence. Live play services script BSP switches by streaming
the new raw-map section into collision and render geometry, and applies
cutscene/scripted camera points until scripting hands the view back to the
player.

Original Profiles and Settings screens are assembled from the shipped
ui.map header, row, panel and gradient bitmaps. The Settings row for Controls
Setup opens the controls screen; Profile and Settings row navigation is local.
Full profile editing/saving and the complete original widget runtime are
still pending.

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
- `sound/sound_bank.blood` owns the unpacked map bytes. Playback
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

## Native multiplayer runtime

`main/main.blood` and `networking/multiplayer_session.blood` connect the live
frame loop to the UDP netplay client/server runtime. `--host` listens for a
match; `--connect ADDRESS[:PORT]` (also `--join`) joins one. Host and client
ticks run through `network_game_server_start_frame` and
`network_game_client_start_frame`, which call `net_server_tick` /
`net_client_tick`, `game_engine_runtime_update`, network messages and the
game rules. Local actions replicate player position/orientation, hits go
through an authoritative host damage path, kills score through the game
engine, and roster removal/shutdown reaches the other process. `--net-auto`
moves and fires deterministically for headless loopback checks; a separate
process test verifies movement, damage, score and disconnect in
`tools/test_blood_native.py`.

## Acceptance gates

```sh
blood build source_blood -o build/chupa-native
build/chupa-native build/bg-demo/standalone --smoke
build/chupa-native --smoke --sound-map build/bg-demo/input/bloodgulch.map
build/chupa-native --smoke --scenario-map build/bg-demo/input/bloodgulch.map
blood test source_blood/main/preview --engine vm
blood test source_blood/game --engine vm
blood test source_blood/input --engine vm
blood test source_blood/scenario --engine vm
blood test source_blood/objects/storage --engine vm
blood test source_blood/sound --engine vm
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
