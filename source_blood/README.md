# Halo in Blood

`source_blood/` is the home of the standalone Halo implementation.
Build it with `blood build source_blood -o build/chupa-native`.
See [independent Blood runtime](RUNTIME.md) for ownership, assets and tests.

- `shell/` owns startup and shutdown. `main/main.blood` drives the shared
  menu and game loop; `main/world.blood` loads and disposes the active world.
  Platform files live in `port_blood/macos/`.
- `game/`, `scenario/`, `input/`, and `render/` own scenario simulation,
  campaign state, map loading, input mapping, and presentation. Menu page
  state and HUD layout live in `interface/`.
- `objects/storage/` (`chupa.halo.objects`) ports the object-type
  table and live object map/header/block storage and scenario-name policy.
  It has no gameplay-object constructors until their full reference path is
  migrated; preview render instances are not objects.
- `sound/` (`chupa.halo.classes`) owns the sound policies, sound bank/scene
  playback and map tag reader as well as their FFI declarations.
- `cache/`, `tag_files/`, `camera/focus/`, and `port/linux/game/v5/` provide
  the cache, tag, focus and bank subpackages consumed by the root package.
- The root package (`chupa.halo`) builds the executable and contains the
  mirrored policies, historical ABI exports and differential fixtures.
  `source/` remains the original C reference.

## Historical migration status

### Sound manager and general audio runtime

`sound/sound_manager.blood` owns the full sound-manager state machine over
native pool slots and explicit host boundaries: tag cache load/pin/lock/evict
and streaming windows, SoundBank definition/range/permutation mapping,
impulse/looping/dialogue/detail snapshot queues, channel selection and
preemption, cache-miss policy, callbacks, looping track scheduling, render
channel submission records, and idle/time/dialog-gain passes.
`sound/sound_dsound_xbox.blood` owns the DirectSound device/channel/stream
lifecycle, packet queue/fill, callbacks, pause/resume and deferred settings.
`sound/game_sound.blood` and `sound/sound_runtime.blood` add sound tag lookup,
marker attachments, listener cameras, collision-ray obstruction/occlusion,
multi-listener split-screen playback, dynamic music, detail emitters,
reverb/HRTF state and streaming/paging. `sound/sound_map.blood` exposes tag
table/name/fragment inspection for the cache and runtimes.

Run `python3 tools/test_blood_sound_manager.py` on macOS arm64 to compare
channel state and ordered host calls against the untouched C routines, and
`blood test source_blood/sound --engine vm` for the inline runtime, policy,
tag-cache, playback, dsound and game-sound tests. The macOS differential
fixtures dead-strip unused exports because the archive also contains the Xbox
DirectSound host imports.

`source/sound/sound_manager.c` remains the independent reference. The Blood
runtime is available to the native playback path and differential tests;
legacy C callers can continue using the adapter while remaining host device
and object callbacks are migrated.

### Scenario instantiation, multi-BSP streaming, HS, cutscenes and saves

`scenario/scenario_runtime.blood` parses the Xbox scenario root (placements
and palettes, player starts, trigger volumes, sky references and structure
BSP references) and emits explicit instantiation commands for object spawns,
player starts, trigger volumes, skies and BSP loads. Its multi-BSP stream
manager tracks queued/loaded/active generations, activates the focus BSP,
unloads the previous active BSP when no longer required, and evicts by LRU
under the active-set and byte budgets while protecting required BSPs.

`hs/hs_execution.blood` adds a bytecode HS execution VM over expression
trees: typed globals, casts, arithmetic/comparison/logical forms, `if`/`cond`/
`set`, script calls with return frames, `sleep`/`sleep_until`/`wake`, dormant
threads, tick scheduling, `inspect`/`debug_string` host commands and thread
lifecycle. Host object/world/console effects remain command records.

`cutscene/cutscene_runtime.blood` drives cinematic playback over scenario
definitions: keyframe camera interpolation and cuts, one-shot timeline events
(dialogue, titles, recorded animations, music/sounds), queued chapter-title
timing, letterbox fade, skip-button hold accumulation with checkpoint/save
gating and start/stop/abort command emission.

`saved games/save_runtime.blood` provides the persistent runtime over the
saved-game policies: mapfile entry lifecycle and generation tracking, virtual
storage plus host file command records, profile create/save/load/delete/
enumerate with backup and signatures, last-used profile storage, playlist
variant/options save/load, and whole-image game-state checkpoints with header
expectation and CRC verification. `saved games/campaign_checkpoint.blood`
captures and restores owned world/campaign state for death respawns, and
`saved games/campaign_save.blood` persists completion flags through the player
profile file and durable host file service. Persisted checkpoints keep the
legacy resume image and store a sidecar with the complete object map,
campaign/HS script graph, effects, devices, vehicles and projectile state. The main loop restores checkpoints
on death and automatically transitions through all ten campaign missions.

Run `blood test source_blood/scenario source_blood/hs source_blood/cutscene
"source_blood/saved games" --engine vm` for these inline runtime tests.

Migrated:

- `state_clock.blood` — 32-byte CLK1 simulation clock checkpoint validation,
  encode/decode and commit policy (from `source/game/state/simulation_clock.c`).
- `bot_reaction.blood` — target acquisition/visibility reaction timers with
  identity-scoped memory (`source/features/bots/bot_reaction.c`).
- `bot_combat.blood` — combat utility scoring, melee range/lunge multipliers,
  grenade gating, action exclusions and observed action cooldown/retry gates
  (`features/bots/bot_combat.c`).
- `bot_ballistics.blood` — bounded constant-gravity arc planning, interpolation
  and chord sag margin (`source/features/bots/bot_ballistics.c`).
- `bot_movement.blood` — squared reach predicate, normalized planar direction,
  escape-candidate ordering and map row validation helper
  (`source/features/bots/bot_movement.c`, `source/game/state/map_arrays.c`).
- `map_arrays.blood` — generation-table row validation and widget child
  ownership/type validation from `map_arrays.c`.
- `bot_decision.blood` — behaviour leaf/goal output mapping, native root
  evaluator split, temporary CE goal supplier (`bot_decision.c`,
  `bot_goal_policy_ce.c`).
- `script_frames.blood` — script thread row frame save/stage pointer rebasing
  and validation (`state/script_frames.c`).
- `bot_ambitions.blood` — typed ambition lookup, publication/pruning,
  slot ownership, ranked-guard ordering and release semantics
  (`features/bots/bot_ambitions.c`).
- `bot_profile.blood` — difficulty profile table, weapon attribute policy
  and delay conversion (`features/bots/bot_profile.c`).
- `gameplay/objects/storage/live_objects.blood` — object header rows over engine datum + block pool
  storage, allocation/resize/delete/compact/rebind and HOB1 shape/offset
  accounting, forest/widget and actor/swarm link validation
  (`state/live_objects.c`, `state/object_checkpoint.inl`).
- `objects/object_catalog.blood` — typed reader for the verified
  full offline object catalog (`tools/halo_objects.py` /
  `object_catalog_full.blood`): object type, definition flags, forced shader
  permutation and named model/animation/collision/effect/physics references.
  `app` loads and validates it with `--object-catalog PATH`; invalid input
  fails world load before devices open.
- `gameplay/objects/storage/placement.blood` — initial object placement data
  from definition, owner player/team inheritance and zeroed/reset fields
  (`gameplay/objects/objects.c:object_placement_data_new`).
- `gameplay/objects/storage/object_types.blood` and `object_map.blood` — the
  converted object-type size/mask table, object storage map initialization,
  header allocation/deletion, model block references and scenario names
  (`gameplay/objects/objects.c`, `object_types.c`, `object_header.h`).
- `bsp2d.blood` — Halo BSP2D point traversal over caller-owned node slices
  (`physics/bsp2d.c`).
- `simulation_pools.blood` — pool codec schema policies, legacy pool image
  capture/stage, CST1 DPM1 pool save/stage, region shape/descriptor policy,
  globals region setup/staging and widget chain/ownership validation
  (`state/simulation_pools.c`).
- `bot_route_solver.blood` — per-client route scheduler token, poll, request,
  resource/clear callback and stale client/unit policy
  (`features/bots/bot_route_solver_ce.c`).
- `tag_schema.blood` — portable schema field/definition/group/layout model and
  table validation (`tags/schema/tag_schema.h` foundation).
- `tag_groups.blood` — tag field type, block/data bounds, empty-data,
  reference-group, block-clamping and `tag_loaded`/verify/block/data entry
  points (`tags/tag_groups.c`, `tags/tag_groups.h`).
- `tag_runtime.blood` — remaining tag runtime policy: schema group/layout/
  header lookup, tag header/table validation, instance/tag/name/reference
  access and bounds, block element addressing, data pointer resolution and
  data file spans (`tags/tag_groups.c`, `tags/tag_groups.h`).
- `files.blood` — file reference/path policy, volume and datastore policy,
  `file_read_into_memory` and formatted-write stream policy (`tags/files.c`,
  `tags/files.h`).
- `files_windows.blood` — Windows find/rename path policy and stream
  open/close/position/EOF/read/write entry points (`tags/files_windows.c`).
- `tag_files.blood` — tag-name stripping (`tags/tag_files.c`, `tags/tag_files.h`).
- `tag_schema_xbox_tables.blood` — generator output from the C Xbox schema
  runtime: 1,160 fields / 352 definitions / 80 groups / 314 tag reference lists
  with explicit offsets, sizes, maxima, group refs and check IDs.
- `tag_schema_pc_tables.blood` — generated Halo PC / Custom Edition layout:
  1,186 fields / 359 definitions / 84 groups / 316 tag reference lists.
- `mcc_tag_schema.blood` — MCC-only `tagc` collection and `devc` device
  default schema definitions.
- `mcc_validate.blood` — portable MCC tag-validation policy: limits/depth,
  claim/alias ownership, field walking/corrections, stack traversal, tagc/devc
  handling and BSP validation (`compatibility/mcc_tag_validate.c`).
- `tag_validate.blood` — shared Xbox/PC tag-validation engine over generated
  schema tables: header/root/BSP checks, claim/ownership extents and overlap
  passes, field walking/corrections/clamping, loader-boundary copy-out and
  check-verdict dispatch (`tags/validation/tag_validate.c`).
- `triangle_strips.blood` — renderer triangle-strip iterator state and
  alternate-winding triangle extraction over caller-owned index buffers
  (`render/triangle_strips.c`).
- `tag` batch — closed out remaining tag modules: `tag_name_strip_path` in
  `tag_files.blood`, validation report sink, generated-schema-backed PC/OpenSauce/
  object/model/collision/render/effects/scenario group selectors, layout
  metadata, Stubbs/Shadowrun/OpenSauce field maxima and empty Xbox file unit.
- `targa_file.blood` — uncompressed 32-bit TGA header/row export into
  caller-owned output storage (`assets/bitmaps/targa_file.c`).
- `physics` batch — ported the full `source/physics/` module set:
  physics variable/mass-point geometry, collision BSP definitions and surface
  helpers, collision feature primitive tests, collision model node/permutation
  policy, collision result/flag policy, breakable surface vitality/damage,
  collision usage counters and debug spray state, point physics integration,
  plus the empty definition modules. Host object/scenario/render callbacks stay
  explicit adapter boundaries (`physics/*.c`).
- `physics_variables.blood` — speed acceleration/deceleration, seek-direction
  and wrapped/clamped position update policy (`physics/physics_variables.c`).
- `sound_import` batch — RIFF/WAVE and AIFF/AIFC sound parsers and 8-bit
  PCM expansion over caller-owned byte slices (`sound/sound_import/sound_import.c`,
  `sound_wave.c`, `sound_aiff.c`), with C differential coverage.
- `camera` batch — ported camera value types/math (`static_camera.blood`),
  static/flying/orbiting/bored/first-person/dead/following/scripted/editor
  cameras, director variable/perspective policy and observer command/
  displacement/rotational/tick-velocity math. Host object/player/tag/input
  queries are explicit inputs or returned adapter requests; all 12 camera C
  files are scaffolded in the manifest, with `camera_track_definitions` empty
  by source construction (`camera/*.c`).

Still C (remaining Halo game layer, approximate sizes):

| Area | C files | Lines |
| --- | ---: | ---: |
| `source/game/state` remaining (pools, map arrays, script frames) | ~3 | ~450 (.c) plus `.inl` layouts |
| `source` (object runtime, units, items, devices) | 50 | ~64k |
| `source` (AI, scripts, cutscenes, saves) | 70 | ~120k |
| `source/game` (network, modes, saved films) | 44 | ~81k |
| `source/interface` (widgets, HUD, menus) | 61 | ~104k |
| `source/physics`, `render`, `sound`, `models`, `maps`, `structures`, `camera`, `effects`, `main`, `tags`, `features`, `assets` | 200+ | ~150k |
| `port/linux/game` (CE/PC, MCC, OpenSauce, SPV3, Shadowrun) | 172 | ~212k |
| `source/` decompilation units not yet relocated | 577 | ~107k |

The following notes describe earlier migration batches. Use their C references
for differential tests, not for production routing.

- Ported structure, map, model, and render policy modules (`structures`, `native_bsp_mesh`, `cluster_partitions`, `leaf_map`, `structure_visibility`, `structure_render`, `structure_lens_flares`, `structure_detail_objects`, `structure_runtime_decals`, `structure_bsp_definitions`, `bsp3d`, `scenario`, `wind`, `map_share_wire`, `map_share_client`, `map_share_host`, `multiplayer_scenario_description`, `models`, `model_animations`, `model_animation_definitions`, `render`, `render_media`, `render_debug`, `render_objects`, `render_cameras`, `render_particles`, `render_sprite`, `render_contrails`, `render_sky`) with adapter boundaries for tag/scenario/renderer host state and inline tests.
- Multi-agent policy batch: deepened structures/maps/models/render core modules (`leaf_map`, `structure_visibility`, `structure_render`, `models`, `model_animations`, `render_debug`, `render`, `scenario`, `map_share_client`, `map_share_host`); ported 48 campaign AI modules; completed small media/bitmap/sound/tag modules (`modern_media`, `bitmaps_quantitize`, `sound_import`, `sound_wave`, `sound_aiff`, `targa_file`, `tag_files_windows`, `ima_adpcm`, `sound_preferences`, `sound_environment_definitions`, `sound_scenery`, `sound_definitions`, `sound_classes`); ported remaining bot modules (`bots`, `bot_scenario`, `bot_navigation`, `bot_grenade`, `bot_lobby`); and ported 24 gameplay core policy modules (`units`, `objects`, `players`, `bipeds`, `weapons`, `damage`, `vehicles`, etc.). Host/renderer/network mutations remain explicit adapter boundaries.
- Parallel policy batch: completed effects (`effects`, `contrails`, `decals`, `particles`, `particle_systems`, `weather_particle_systems`, `player_effects`, `material_effects`), remaining sound (`sound_manager`, `game_sound`, `sound_dsound_xbox`), remaining gameplay (`objects/**`, `devices/**`, `units/**`, `items/**`, allegiance/globals/rumble/door portals/widgets), and campaign saved-games profiles (`game_state`, `game_state_xbox`, `player_profile`, `playlist_profile`, `saved_game_files`) in Blood with inline tests and documented host/tag/filesystem/renderer boundaries.
- Parallel policy batch: completed campaign cutscene/coop (`cinematics`, recorded animation definitions/init/playback/v1/threads, `coop_enemies`, `coop_progress`, `coop_scripts`, `coop_spectate`), assets/cache (`cache_files`, Windows decompression/file backends, physical memory map, predicted resources, Xbox sound/texture caches), assets/bitmaps (`bitmaps`, `bitmap_group`, `bitmap_extract`, `bitmap_drawing`, `bitmap_utilities`, `tiff_file`), assets/media catalogs/GLB/objects/texture/sample, `simulation_clock`, native host contract modules, and gap-closed `tag_files`/`tag_files_windows`/`bot_decision`/`bot_route_solver` coverage with inline tests and explicit host/filesystem/GPU/platform boundaries.
- Parallel policy batch: completed campaign HS (`hs`, `hs_compile`, `hs_runtime`, `hs_globals_external`, `hs_library_external`, `hs_scenario_definitions`, `object_lists`), features/forge (`forge`, `forge_ai_tags`, `forge_files`, `forge_menu`), main (`main`, `console`, `debug_keys`, `halt_facts`, `restricted_beta`, preview controls/encounter/main/sound/world), and features/mods (`mods`, `mod_sounds`, `lua_chimera_api`, `lua_opensauce`, `lua_scripting`, `lua_twiddlings`, `lua_twiddlings_objects`) with inline tests and explicit host/tag/filesystem/audio/UI boundaries.
- Wiring pilot architecture: original C files remain untouched under `source/`; Blood modules mirror them under `source_blood/<same-relative-path>/`, with `*_abi.h` headers and C shims under `source_blood/adapters/` where legacy C callers need exact C symbols. Differential tests compile the untouched C reference and the Blood adapter side by side. Completed pilot coverage: `effects/material_effects.c` + `effects/contrails.c`; `sound/ima_adpcm.c`, `sound/sound_preferences.c`, `sound/sound_scenery.c`, `sound/sound_definitions.c`, `sound/sound_classes.c`; camera `static_camera.c`, `flying_camera.c`, `orbiting_camera.c`, `bored_camera.c`, `dead_camera.c`.
