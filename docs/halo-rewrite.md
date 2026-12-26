# Halo

This is the one Halo implementation. Native targets select host C11 sources
explicitly; legacy builds must not auto-discover them.

- `state/` owns Halo simulation storage, checkpoint schemas and save-image
  projections. The synthetic object-store pilot lives only in `tools/tests/pilot/`.
- `assets/media/` owns level-local resource keys and catalog policy. Standard
  format readers belong in `source/assets/` and `source/platform/`.
- `main/preview/` owns the Blood Gulch preview shared by the viewer and
  frontend, not a second production simulation. `tools/native_world/` probes
  the same resources without SDL or the compatibility shell.
- `tools/halo_import/` owns the offline Xbox map importer. The remaining
  `port/linux/game/chupa/` files are temporary CHB1 shell and v5 readers. Retire
  those readers as their callers switch inputs; don't add gameplay there
  or make the native targets depend on them.

Game code and formats that do not make sense without Halo belong here:

- `gameplay/`: session and player simulation, objects, items, units, and tag-backed devices.
- `effects/`: Halo effect and particle simulation and their tag formats.
- `sound/`: sound tags, scheduling, and Xbox DirectSound adapter. The legacy
  Bungie ADPCM format uses the shared engine codec but owns its own framing.
- `camera/`: view selection, observers, camera tracks, and scripted cameras.
- `main/`: Halo startup, session and map transitions, and frame-pacing policy.
- `physics/`: Halo object and tag-backed collision, breakable surfaces, and physics policy.
- `render/` and `structures/`: scene submission, view adapters, and Halo BSP visibility and rendering.
- `models/`: model and animation tags, pose evaluation, and model rendering.
- `multiplayer/`: match modes and statistics, Halo's network protocol, and saved films.
  `native/` adds replication, host and team policy, gametype loading, and match reporting;
  transport, report delivery, and server backends remain outside it.
- `ui/`: widgets, HUD, menus, first-person presentation, and native lobby and profile screens.
- `campaign/`: actor AI, scenario scripts, cutscenes, saved games, and native co-op extensions.
- `maps/`: Halo's scenario definitions, tag-backed BSP traversal, and native map sharing.
  Download and filesystem backends stay under `port/`.
- `tags/`: tag runtime, validation schemas, and the native map tag validator.
- `assets/`: map cache loading and streaming, decompression scheduling,
  predicted resources, texture and sound caches, and Halo bitmap handling.
- `compatibility/`: native CE/PC, MCC, OpenSauce, SPV3, and Stubbs support and map-family adapters.
  [`ark/`](compatibility/ark/README.md) preserves the optional Halo 2 mode.
- `features/`: optional Halo features, including bots, Forge, and Lua mods.
  Forge's editor and layout format live here; host file storage remains under `port/`.

The [Halo builds](../../docs/building.md) still compile the mixed legacy runtime
in `source/` and host-facing glue in `port/`. Compatibility headers at the old
paths keep existing includes working; make changes in the files here. The
standalone [engine](../../source/engine_ai/README.md) does not include Halo headers or
depend on Xbox ABI definitions. The native co-op, Forge, multiplayer, UI,
tag validation, and format adapter sources here are not pulled into the console game's shared
source set.
