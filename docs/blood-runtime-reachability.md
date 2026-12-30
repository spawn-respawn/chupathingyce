# Blood CE native runtime reachability

Snapshot: `engine-work` at `4e53d010c` **plus local changes**, including untracked device, effects, FX media and Linux package files. Scope: `chupa.halo.main` on macOS, not other executables, external ABI callers or deferred ports. Paths below are under `source_blood/` unless noted.

## Executed on a fresh build

`blood build chupa.halo.main -o build/reachability-native` succeeded. Used `build/all-maps-bc1-test/source/<id>.map` for each raw-map probe. Logs are local under `build/reach-*.log`.

| Probe | Result |
|---|---|
| `--campaign-map <path> --smoke` | Passed a10, a30, a50, b30, b40, d20. Failed c10, c20, c40, d40 (exit 1). |
| `--local-map <bloodgulch path> --smoke` | Passed |
| `--menu --hidden --frames 6` | Reached main menu, exit 0 |
| `--play --campaign --hidden --frames 60` | a10, exit 0 |
| `--play --local-map <bloodgulch path> --hidden --frames 60` | Blood Gulch, exit 0 |

`--play` matters: without it the default launcher can open the menu even with an explicit map (`shell/shell_xbox.blood:129–153`). Headless smoke skips the shell and audio device; its final audio log is not playback evidence. `main/smoke.blood:49–160` exercises short simulation, spawn, camera and reset paths, not mission completion. Hidden runs check startup and loop survival, not pixel accuracy, audible output or human input.

### P0: four campaign maps stop before play

343 Guilty Spark, The Library, Two Betrayals and The Maw all report `native: raw scene rebuild failed` in `main/world.blood:342–347`. `main/raw_map.blood:411` returns empty if the first `live_scene_build_env` returns zero or exceeds 1 GiB, or if the second pass returns a different size. The log doesn't distinguish these. Record both sizes and the builder's rejection reason before changing limits. Retest all ten, then run the failing four through direct play. This is a shared failure boundary, not proof of one root cause.

## Reachable gameplay paths

`main → start` opens a raw or packaged world. `start` branches to smoke or `shell_initialize → main_loop` (`shell/shell_xbox.blood:23–59`). The live loop handles menu requests, opens selected maps, replaces the renderer, collects controls, runs fixed ticks, pumps audio, draws HUD and submits effects (`main/main.blood:3880–4189`).

- `main_loop → advance` (`game/simulation.blood:518`) branches for death, vehicle, ordinary scenario and preview encounter. Movement/collision, vitality, firing, projectiles and `vehicle_weapons_tick` have live call sites, not necessarily on every branch.
- `advance → campaign_tick_world → campaign_tick_internal` (`game/campaign.blood:1051,1520`) reaches device updates, conditional HS execution, AI and effects. This establishes calls, not complete script semantics or visible device/FX behavior. `hs/hs_campaign.blood:981` has a default host result; around line 1648 a fallback script root can be installed. Count actual fallbacks per mission before treating loaded script counts as coverage.
- `advance → progress_tick` is live, but its result is discarded on all three paths (`game/simulation.blood:528,542,576`).

## Disconnected or partial paths

| Priority | Finding | Evidence and next verification |
|---|---|---|
| P0 | Mission completion does not drive the next map | `game/progression.blood:69–120` marks success when a hostile existed, none remain alive and kills > 0. `progress_next_level` has only test callers. The live map swap at `main/main.blood:4045` consumes UI selections. Verify scripted success, automatic transition, retained unlocks and final mission exit without a menu selection. |
| P0 | Death resets rather than restores | `main/main.blood:4136` calls `restart_scenario` after 45 campaign or 150 local frames. `main/world.blood:425` resets gear, placements, campaign, vehicles and progress. `save_runtime_new` has only test callers. Verify checkpoint restore separately from explicit restart and from quit/relaunch persistence. |
| P0 | Dedicated BSP streaming and cinematic updates are not on the live path | `scenario_runtime_bsp_update` and `cutscene_runtime_update` have only test callers (`scenario/scenario_runtime.blood`, `cutscene/cutscene_runtime.blood`). Loading initial geometry or parsing cutscene flags does not prove transitions. Verify a cross-BSP movement with collision and a scripted camera handoff back to the player. |
| P1 | Network tick chain stops before the frame loop | `net_client_tick` and `net_server_tick` are called by their respective `network_game_*_start_frame` functions (no callers) and `netplay_memory_pump` (tests only). `game_engine_runtime_update` has only those ticks and tests as callers. Local Blood Gulch startup is not a multiplayer match. Verify separate host/client processes, replicated movement, damage, scoring and disconnect before claiming netplay or co-op. |

## Native boundary and limits

`port_blood/macos/package.blood:50–55` includes GLB, platform, SDL, audio, renderer and submission C/Objective-C units. `otool -L build/reachability-native` confirms SDL3, Metal, compression and Apple frameworks. These are native dependencies, not evidence of legacy gameplay execution. `source_blood/package.blood:438–440` also lists bridge sources; listing alone does not establish live calls. No full static-link provenance audit was performed.

Caller evidence is from `blood show --callers chupa.halo.<symbol>` plus source inspection. Recheck the named symbols after integration. This is a targeted direct-call audit, not exhaustive dynamic tracing. IR export rejected a package-relative include in `port_blood/macos/glb_host.c`; normal executable compilation succeeded. No complete missions, remote sessions or other platforms were tested.
