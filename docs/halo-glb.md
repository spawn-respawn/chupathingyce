# Side-by-side Halo 1 model export

Use trusted local game files. Both tools require a new output directory **outside** the input tree. Neither installs assets into Halo or changes the original loader. Keep generated content local.

## Compiled Xbox v5 maps

Install the dependencies below, then run:

```sh
.venv/bin/python tools/halo_maps.py \
  "$HOME/Library/Application Support/ChupathingyCE/maps" build/halo-assets/new --editable
.venv/bin/python tools/halo_preview.py build/halo-assets/new
.venv/bin/python tools/halo_preview.py build/halo-assets/new --opaque
```

Each map is copied to `source/` and verified with SHA-256 before parsing the copy. `manifest.json` lists checksums and counts. Each `*.map.json` lists every tag in index order with its original path and four-character class. `file` links to a SHA-256-addressed GLB, PNG or JSON object. `fallbacks` identifies placeholder materials, `error` describes an attempted export that failed, and entries without any of these fields are inventory only. Same names in different maps do not imply identical content.

`--editable` also makes ordinary independent copies under `editable/{glb,png,json,animations,shaders}/` with sanitized names. Differing versions get a hash suffix after the first. Use the per-map index for exact provenance. Choose a persistent location outside `build/` for long-term edits; build cleanups may remove ignored files.

### Visual library

- `bitm`: level-zero PNGs for each 2D frame, volume slice and cube face (Xbox storage order). The map index `images[].files` is authoritative; `file` is just the first PNG. Packed color, luminance/alpha, P8 bump and DXT1/3/5 are supported. This is not a lossless archive of mip chains or sprite placement metadata.
- `soso`, `senv`, `schi`, `sotr`, `sgla`, `smet`, `spla`, `swat`: JSON with named parameters, flags, stages and links relative to the library root. Model materials carry these records under `extras.halo`. The base GLBs use opaque previews, not a port of the Xbox shader pipeline. Keep `objects/` with the library for access to secondary maps.
- `antr`: 30 Hz animation-only GLBs with named nodes and local transforms. Root motion deltas (meters and yaw), clip type and loop frame are extras. Overlay and replacement clips need their original composition rules for game playback. Missing source node names get placeholders, not guessed bindings.
- `previews/`: Blender-oriented GLBs with detail bakes, specular and emission masks, transparency and selected bump maps. Use `animated/` (`--opaque`) for simplified materials. The Metal viewer also supports the richer previews' masks, transparency, additive blending, emission and environment effects. To refresh a prior export without changing it, pass `--output /new/path` to `tools/halo_preview.py`. Animation is attached only when the map path, ordered joint names and hierarchy match. Each output has its own `index.json` and must not exist before running the command. Both commands read `objects/`, not edited copies.

The tool also exports ordered Unicode and legacy string lists. It does not convert sound, gameplay or UI definitions. A successful run does not imply complete coverage. Inspect `error` and `fallbacks` in the per-map files. The loose HEK tool below has narrower scope.

### Portable world catalog

After level export, run `python3 tools/world_catalog.py <levels-directory>` to create `catalog.json` beside `index.json`. This reads only the exported index and local GLB, CBSP and optional spawn files. Remove the old catalog explicitly before rebuilding. Version 1 groups sections by source name, preserves section order (including empty sections), and identifies resources by normalized world name, section path and role rather than file offset or content hash. Collision blocks within a section use their ordinal. Renaming a world or section changes identity; changing bytes changes the SHA-256 revision. Shader names are metadata, not standalone shader dependencies. This catalog covers exported section files, not all source tags.

Run `python3 tools/world_loader.py <levels-directory> world/demo.map` with a world ID from the catalog. The `.map` suffix is part of the ID, not a filename to open. Only `catalog.json` and the selected world's referenced files are required. The Python loader checks resource bindings, sizes, hashes, GLB headers and collision tables. It returns GLB bytes and collision table views; it does not parse the scene, render or bind engine physics.

### Live Chupa shell (macOS)

Use the normal macOS game build, not `--engine-only`. For the OpenGL configuration tested here:

```sh
python3 configure.py --no-macos-metal
ninja chupa-import chupa
MAPS="$HOME/Library/Application Support/ChupathingyCE/maps"
mkdir -p build/chupa-content
build/chupa-import build/chupa-content "$MAPS/ui.map" "$MAPS/bloodgulch.map"
build/chupa
```

Only run the import once per level, into a fresh level directory. The native C importer decompresses local Xbox v5 sources, extracts the bitmap, sound, structure and tag banks, and rewrites resource offsets. The shell verifies each bank against its SHA-256 index before loading. The 220-byte `index` has a fixed little-endian layout, independent of host C struct packing: `CHB1`, 32-byte name, 32-byte build, 32-bit type and checksum, four 32-bit lengths, then four SHA-256 digests (pixels, samples, structures, tags). The tags themselves retain the original game's Xbox layout and require its ABI adapter. This is not the portable GLB catalog.

After bank verification, `games/halo/assets/media/v5/bitmap_catalog.c` decodes the v5 bitmap groups
into level-local, pointer-free records. `chupa_bitmap_info(tag_slot, image, &info)`
returns dimensions, v5 format and flags, mip count and a byte range relative to
`pixels`. `chupa_bitmap_read(tag_slot, image, buffer, capacity)` copies a complete
nonempty image, including its mip levels, without decoding it. Keys are valid only
for the open level. Legacy byte reads may access part of one image but may not
cross into its neighbor. This requires no new files or reimport.

`chupa_sample_info(tag_slot, pitch_range, permutation, &info)` returns a
pointer-free record with rate in Hz, channel count, v5 compression code, byte
length, offset relative to `samples` and the next permutation in this pitch
range (`-1` ends the chain). `chupa_sample_read(tag_slot, pitch_range,
permutation, buffer, capacity)` copies one nonempty encoded chunk. It fails if
the buffer is too small and never follows links or decodes audio. Legacy byte
reads cannot cross a permutation boundary. Keys expire when the level closes.

`chupa_object_info(tag_slot, &info)` returns the shared object type, flags,
bounding sphere, origin offset and level-local model, animation graph,
collision and physics keys. Absent keys are `UINT32_MAX`. The catalog checks
both the full datum identifier and the resource class before reducing a
reference to a slot. `chupa_equipment_info` adds the power-up type, duration
in seconds and optional pickup sound. `chupa_device_info` exposes flags,
transition and delay times, and automatic activation radius. The converted
shell uses these lookups for pickup checks, inventory, sound, multiplayer
rules and automatic door radius. The equipment bridge checks the full input
datum and passes the validated full sound datum to the original audio system.
Other gameplay paths still use legacy definitions.

`chupa_rig_info` and `chupa_joint_info` expose model and animation graph
skeletons by tag slot. Joint order is unchanged, root parents are -1, and
only model joints carry rest transforms (world units, xyzw quaternion).
A graph can omit its skeleton; use `chupa_clip_info` for the clip's joint
count, frame layout, channel masks and stream lengths. `chupa_clip_read`
copies one nonempty frame-info, defaults or frame stream into caller storage.
These streams still use v5 encoding. The catalog checks their bounds but
does not decode animation curves or replace the simulation's pose evaluator.

`chupa_bsp_count()` enumerates scenario sections. `chupa_bsp_info(section, &info)`
returns the structure tag slot, collision table counts and CBSP v1 byte size
(zero if there is no collision block). `chupa_bsp_read(section, out, capacity)`
produces a complete pointer-free CBSP in caller storage, using the same source
axes and units as `tools/halo_collision.py`. Pass the result to `bsp_open`;
keep the buffer alive while querying the view. No sidecar or reimport is needed.
This does not switch the original simulation to Chupa's collision solver.

The shell defaults to `chupa-content` beside the executable. Supply another directory as the first argument or set `CHUPA_CONTENT`. No map sources, JPEG capture, Python exporter or preview frontend are used during play. The port renders the UI scene, runs its camera script, plays the music, builds the widgets and handles input, settings and profile saves. The `hdmu.map` file in the save area is Halo's profile index, not a level. The optional startup movie requires a movie-enabled build and the player's own Bink file. Without it the original port goes to the title.

```sh
# Isolated UI run; no modification of your normal settings
HALO_SAVE_ROOT="$(mktemp -d)" build/chupa --smoke
# Open the original Controls Setup directly for inspection
HALO_MENU_OPEN=chupathingy/settings/controls_setup_screen HALO_SAVE_ROOT="$(mktemp -d)" build/chupa --smoke
# Reimport into a temp directory, check hashes and corruption handling, render and play locally
CHUPA_TEST_MAPS="$MAPS" python3 -m unittest tools.test_chupa_shell
# Alternatively, test temporary copies of the UI and Blood Gulch banks without the importer or maps
CHUPA_TEST_BANKS=build/chupa-content python3 -m unittest tools.test_chupa_shell
```

Only imported levels are playable. The original multiplayer screens and lobby replace the preview's Local Game shortcut. For a one-player test, enable `game.start_with_one_player` or set `HALO_SOLO_GAME=1`.

### Portable Blood Gulch demo

Use your Xbox v5 visual library to prepare a fresh converted directory once:

```sh
.venv/bin/python tools/halo_levels.py build/halo-assets/new build/bg-demo/standalone --names bloodgulch --encounter
python3 tools/world_catalog.py build/bg-demo/standalone
```

The encounter uses `catalog.json`, `bloodgulch-00.glb`, `bloodgulch-00-00.cbsp`, `bloodgulch-00.spawn` and `objects.json`. Use a fresh output directory for `--encounter`, which includes collision and embeds the pickup, first-person model and target in the GLB. A `--collision` export alone still runs the older walk-only demo. Do not put source maps in the demo directory. Use `CHUPA_BLOODGULCH` to select another converted directory.

```sh
python3 tools/bloodgulch_demo.py --viewer /path/to/world-viewer  # optional external --world host
SANITIZE=1 python3 tools/test_bsp_motion.py # compile and test just the physics, no Ninja
ninja native_world                         # headless probe alone (macOS/Linux)
build/native_world/chupa-world build/bg-demo/standalone world/bloodgulch.map 96 -150 3
CHUPA_BLOODGULCH=build/bg-demo/standalone .venv/bin/python -m unittest tools.test_native_world
```

The separate `ninja chupa-preview` target retains the earlier pre-rendered prototype for comparison. Its `frontend/` files and `chupa-viewer.toml` are not used by the live shell. The following controls and encounter limitations describe the portable viewer only.

Gameplay shares the port's binding parser, action mask and mouse motion. Defaults: WASD moves, mouse looks, Space jumps, E interacts and left click fires. Pause (Escape) returns to the menu or exits direct `--world` mode. **Hold F9 from spawn** for optional steering to the pickup and then toward the practice target. All 24 bindings are editable, but only actions used by the encounter have gameplay effects. Campaign and network play aren't available; Profiles links to the local controls.

`--world-smoke` uses the same controls to walk from scenario start 22 to multiplayer equipment placement 4, collect the item and check that one shot consumes a round and lowers target vitality. The ground-level start avoids the roof above the pickup. The practice opponent is placed by the demo, not by the multiplayer scenario. Only this encounter's entities are active. The target is a rigid bind-pose model with a collision cylinder. Shots resolve synchronously against it and the BSP; there is no original spread, animation, AI or network simulation. The viewer supports one section with one collision BSP.

`--encounter` writes a compact `objects.json` containing the selected gameplay fields, stable links and multiplayer equipment placements. This is a different schema from the full offline object export below; do not replace one with the other.

`engine/platform/world_catalog.c` verifies sizes and SHA-256 through Chupa asset sources. Limits: 4 MiB catalog, 128 sections, 64 collision blocks per section, 512 MiB per resource (64 MiB for GLB import). The separate headless `native_world` probe compares a downward BSP ray with a linear search for upward-facing ground (exit 3 on ground miss). `engine/physics/bsp_query.c` prunes 3D splits with a swept envelope, visits candidate leaf polygons and checks faces, edges and vertices. `engine/physics/walker.c` handles gravity, sliding, slope limits and jumps.

### Object definitions and collision models

```sh
.venv/bin/python tools/halo_objects.py build/halo-assets/new/source/bloodgulch.map build/bg-demo/objects
CHUPA_SOURCE_MAP=build/halo-assets/new/source/bloodgulch.map .venv/bin/python -m unittest tools.test_halo_objects
```

This separate offline export writes `objects.json` plus deduplicated node-local CBSP files. It preserves named Xbox schema fields for bipeds, weapons, vehicles, scenery, machines, controls, light fixtures and collision models. References use type/path IDs. Dependencies outside those classes are links, not bundled assets. Unknown padding and runtime addresses are not a lossless tag archive. The Blood-native implementation (`v5/object_catalog_full.blood`, adapters in `v5/blood_objects.c`) emits the same catalog from a generated `OSCH` schema (`object_schema.inc`); local Blood Gulch parses equal to Python across 75 objects and 90 node-local hull digests.

### Level geometry and lighting

```sh
.venv/bin/python tools/halo_levels.py build/halo-assets/new build/halo-assets/levels
```

Add `--collision` to write one `.cbsp` per collision BSP, independently of render triangle count, and `.spawn` files for sections with player starts. Each 28-byte little-endian `<4f6h` record holds source XYZ, facing in radians, team, BSP and four mode selectors; the index also contains named fields. Each section's `index.json` entry gains a `collision` list with filenames, SHA-256 digests and ordered shader type/path pairs (or null).

`tools/halo_collision.py` reads these files without a map. CBSP v1 starts with `CBSP`, a little-endian uint32 version and nine uint32 counts. Packed tables follow in `TABLES` order: 3D nodes, planes, leaves, 2D references, 2D nodes, surfaces, edges, vertices and signed 16-bit physics material types. Coordinates retain source axes and world units, **not GLB meters**. The reader checks lengths, finite coordinates and index ranges, not graph cycles or polygon closure. Breakable surface indices are retained, not the separate destruction records. The native viewer uses the geometry for static terrain queries.

Use the complete visual library, including its verified `source/` copies. The output must be new and outside the library. Each nonempty structure BSP becomes a separate indexed GLB in meters, with position, normal, tiled diffuse UVs, optional lightmap UVs, and embedded textures. `index.json` maps each section back to its source and records empty sections without a file. The exporter reads visual placement records and shares bind-pose meshes across scenery, machine, control and light-fixture instances. It tests placement origins against the section partition. These are visual objects, not interactive devices: there is no script execution, collision or gameplay simulation.

Detail layers are baked at base resolution for standard viewers. Chupa samples the unbaked base, two detail maps and micro-detail independently from a four-slot surface program. `CHUPA_display_space` opts the exported level into blending encoded colors instead of doing sRGB conversion. `_CHUPA_INCIDENT` is a per-vertex tangent-space direction and weight for modulating the lightmap with the normal map. Glow uses static on-colors. `CHUPA_lightmap` tells Metal to multiply by RGB from the occlusion texture on UV1. Other glTF viewers can treat that texture as ordinary red-channel occlusion instead. `CHUPA_additive` selects additive blending instead of ordinary alpha blending. Other optional blend modes are `CHUPA_multiply`, `CHUPA_maximum` and `CHUPA_alpha_add`. Translucent surfaces render after opaque geometry in submission order, not sorted by camera distance.

### Environment effects

`CHUPA_surface` is an optional material extension interpreted by the Metal viewer. Standard viewers may ignore it. Each field is a numeric array; image references are zero-based GLB image indices.

- `sky`: `[id]` selects a camera-relative mesh by one-based cluster sky ID. Sky meshes do not affect framing or world draw statistics. Root quaternion keys rotate the sky; this is not full skeletal sky animation.
- `fog`: `[r,g,b,startMeters,endMeters,maxDensity]` blends by distance, using the cluster’s outdoor or indoor sky settings. Camera transitions interpolate fog; sky and weather IDs switch immediately. `CHUPA_volumes_1` provides one plane, RGB, maximum density, opaque distance and depth per zone. The renderer approximates how much of each view ray lies inside the fog; it does not replicate animated fog screen layers. Additive layers fade toward black.
- `motion`: `[uPerSecond,vPerSecond,radiansPerSecond]` animates UVs for slide curves. `layer1` and `layer2` are `[image,uScale,vScale,uPerSecond,vPerSecond,add,multiplyAlpha]`. These support a subset of Chicago texture combiners, not arbitrary shader programs.
- `reflection`: `[atlasImage,normalR,normalG,normalB,grazingR,grazingG,grazingB,baseAlphaMask]` samples a 3×2 cube atlas using the reflected view vector. The viewer perturbs normals from the normal texture with `bump: [uScale,vScale]`, using position/UV derivatives. The reflection mask comes from diffuse alpha or model specular data. Reflections do not capture moving objects.

- `program`: a one-based index into a fixed table of four texture slots and eight parallel RGB/alpha stages per record. Programs replace the fallback layers. Textures support scale, offset, rotation, sampler flags and animated UVs. Noise curves, external inputs and some combiner operations are approximations; this is not verified Xbox parity.

### World data and limits

Optional named GLB buffer views store little-endian float32 records: `CHUPA_planes_1`, `CHUPA_zones_1`, `CHUPA_lights_1`, `CHUPA_particles_1`, `CHUPA_rotation_1`, `CHUPA_programs_1` and `CHUPA_suns_1`. Widths and limits live in `engine/render/static_scene.h`. Positions use the renderer's Z-up axes in meters. Standard tools can edit the meshes, but re-export may discard custom views and extensions. Preserve the source export.

Metal adds up to 16 nearby point lights and a single directional light to baked lighting. The first matching sky light supplies direction and color; a fallback light is used otherwise. Directional lighting skips surfaces with baked lighting to avoid counting the sun twice. A 2048² depth pass shadows the directional contribution from opaque and masked rigid casters, not skinned geometry or point lights. Weather and attached effects use procedural billboards, not the complete event and particle state machines. Marker placement uses bind transforms where available, falling back to object origins.

Run `CHUPA_TEST_METAL=1 pytest -q tools/test_glb_scene.py` with `CHUPA_GLB_VIEWER` set to an external `--glb-smoke` executable to check synthetic pixels including point lighting, shadow occlusion, a combiner stage and zone fog. These checks do not compare against game captures.

## macOS OpenGL visual comparisons

Use the normal macOS port built with `python3 configure.py --no-macos-metal` and `ninja macos` (a separate checkout keeps other build settings intact). The reference must log an OpenGL 4.x context. Setting `HALO_RENDERER=gl` alone cannot switch a native Metal build. Apple's OpenGL version string may itself contain the word Metal.

```sh
export CHUPA_GLB_VIEWER=/path/to/external-glb-smoke-viewer
.venv/bin/python tools/visual_parity.py build/halo-assets/gl-new --binary build/macos/chupathingy
.venv/bin/python tools/visual_parity.py build/halo-assets/check-new \
  --reference build/halo-assets/gl-new --levels build/halo-assets/world-09/levels \
  --budgets tools/visual_budgets.json
```

Use fresh output paths. Capture verifies the selected maps and UI map in `--maps` (default `build/halo-assets/v3/source`) against their SHA-256 entries in the sibling `manifest.json`, copies the UI and selected map into an isolated data root, freezes simulation at tick 300 and uses the ten fixed, HUD-free views in `tools/renderer_gate_views.txt`. To restrict both commands, add e.g. `--names chillout`. The GLB viewer renders at animation time zero, not the original game's effect phase. The overview and full-size PNGs show **OpenGL | Chupa | absolute RGB difference**. `metrics.json` records per-view mean absolute error (MAE) over all RGB bytes, including missing objects. `--max-mae` is an optional per-view regression budget, not proof of parity.

The per-camera limits are initial regression baselines, not a claim of pixel parity.
Each limit is the 1080p MAE plus 0.5, rounded up to a tenth. For the ten local
`world-09` views the Metal baseline averaged 8.941 (worst 14.725); Linux Mesa
lavapipe averaged 8.323 (worst 13.548). Use `tools/visual_budgets_vulkan.json`
for Vulkan. Nine Vulkan views scored below their Metal limits; Chill Out rear
measured 7.203 vs the Metal limit of 7.2. Preserve the original reference
captures and the same level exports for repeatable checks. Missing budgets fail.

```sh
CHUPA_REFERENCE=build/halo-assets/gl-new .venv/bin/python -m unittest tools.test_visual_parity
```

## Opt-in Blood Gulch live view (macOS)

Use your matching map library and game data. The separate live export includes
a `CHUPA_bindings_1` stream of (definition index, first instance, count) float
triples. Eight independently posed slots per vehicle type share geometry.
New exports bind existing scenery and device placements in place and reserve
eight rigid instances per supported power-up definition. No second scenery
mesh is drawn. Device articulation and attached light motion are not simulated
by the live view. Earlier vehicle-only GLBs keep their static scenery.
New `--live` exports retain joint weights and inverse bind matrices. The
`CHUPA_rigs_1` triples (definition index, first joint, count) partition a single
palette of up to 60 joints. The simulation supplies interpolated absolute joints;
the GLB hierarchy only establishes palette order. Each occupied slot has its own
skin matrices shared by the color and solid shadow passes. The converted shell
checks each binding's object, model and exported joint count at load time.
`v5/world_live.blood` and `v5/live_glb.blood` also produce this layout natively
in Blood for netgame equipment, power-ups and skinned vehicles; local Blood Gulch
emits 460 instances with 114 binding triples, 3 rigs over 34 joints and is
accepted by `engine/platform/glb_motion.c`.
Missing or mismatched definitions trigger OpenGL fallback. Older rigid exports
and mismatched runtime pose counts use rigid transforms.

The game submits a full frame of `chupa_entity_snapshot` records plus optional
joint matrices. The game skips invisible objects and nonvehicle definitions
without a binding. For supported categories the renderer
matches instances by definition and full slot/generation handle, not enumeration
order. A duplicate or unbound entity rejects the frame rather than drawing a
partial scene. Export into a fresh directory to enable articulation. Do not use
this GLB as a static reference.

```sh
.venv/bin/python tools/halo_levels.py build/halo-assets/v3 build/p1-live-levels --names bloodgulch --live
python3 configure.py --no-macos-metal --chupa-live
ninja macos chupa
# Converted shell: use matching CHB1 banks and a --live export, not a preview session GLB.
CHUPA_TEST_BANKS=build/chupa-content CHUPA_TEST_LIVE_LEVELS=build/p1-live-levels \
  python3 -m unittest -v tools.test_chupa_shell
# Original map-backed executable:
CHUPA_TEST_LIVE=1 .venv/bin/python -m unittest tools.test_visual_parity.VisualTests.test_live
CHUPA_LIVE_LEVELS="$PWD/build/p1-live-levels" HALO_RENDERER=gl build/macos/chupathingy
```

For an interactive converted-only run, use `CHUPA_LIVE_LEVELS="$PWD/build/p1-live-levels" HALO_RENDERER=gl build/chupa`.
The converted shell test copies only the banks and live GLB into temporary storage.
It checks nonzero draws and vehicle bindings across ticks and compares the Metal
view position against a same-tick simulation camera sample. For skinned exports
it also checks posed vehicle counts and skinned color draws. If the export
binds scenery or power-ups, the test requires live submissions across ticks.

Start a local Blood Gulch match using the usual game setup. The native game
retains input, physics, networking and audio. A Metal view in the same window
uses the final single-player camera, 30 Hz simulation time and live vehicle
transforms. Successful Metal frames skip both OpenGL rendering and presentation.
OpenGL remains available for menus, pause, console, cinematics, unsupported
maps, in-game screenshots, movie recording and renderer regression runs.
A live load or draw failure falls back to OpenGL in the same frame and disables
live rendering for the rest of the process. Without `CHUPA_LIVE_LEVELS`
the game stays on its usual path. This is not a complete renderer replacement:
no live bipeds, HUD, general item rendering, first-person models, camera
roll or split screen. The converted shell tests also trace OpenGL presentation
to detect duplicate frames and check fallback with a missing live scene.

## KTX2 gameplay checkpoint

Use fresh output directories and the live build above:

```sh
.venv/bin/python tools/halo_maps.py "$MAPS" build/bg-lib --names bloodgulch --ktx2
.venv/bin/python tools/halo_levels.py build/bg-lib build/bg-live --names bloodgulch --live --collision --ktx2
CHUPA_TEXTURE_TRACE=1 CHUPA_LIVE_LEVELS="$PWD/build/bg-live" HALO_RENDERER=gl build/chupa
```

The native GLB profile embeds RGBA8 KTX2 (not Basis Universal). 105 textures,
571 levels, seven Xbox cubes transformed into reflection atlases. Five fixed
static views (omit --live) averaged 6.078 RGB MAE vs 7.844 PNG on the same
OpenGL captures. All five passed. CHB1 still supplies simulation, menu,
audio and fallback resources. Volume and direct BC upload remain open.

## Earlier static measurements

On the Apple M2 Pro at 1920×1080, comparing the earlier `world-04` exports and `world-08` with the updated viewer against the same captures gave:

| Map | Views | Earlier MAE | Updated MAE |
|---|---:|---:|---:|
| Blood Gulch | 5 | 32.36 | 7.92 |
| Chill Out | 2 | 15.33 | 9.44 |
| Damnation | 3 | 16.98 | 16.38 |
| All | 10 | 24.34 | 10.76 |

Chill Out's rear-facing view regressed from 4.51 to 6.54. Damnation's light cones and reflective walls remain visibly different. Vehicles and pickups are absent, and clouds and other animated materials are not phase-matched. These are static multiplayer camera checks, not campaign or animation coverage.

## Loose HEK tags

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/requirements-halo-glb.txt
.venv/bin/python tools/halo_glb.py /path/to/tags build/modern-v1
.venv/bin/python -m unittest tools.test_halo_glb
```

The output directory must not exist. Pick a new version name to rebuild. For example, `props/crate.model` becomes `props/crate.model.glb`; retaining the source suffix prevents collisions with `.gbxmodel`. Open the GLB independently in Blender. `manifest.json` maps each source path to either `glb` (relative to the output root) or `error`. Missing dependencies and unsupported shaders fail that model, not the whole batch. A partial or empty export exits nonzero. No runtime lookup or automatic substitution is installed.

## Scope

- First permutation per region, highest available geometry, indexed triangles, normals, UV0, named joints, bind pose and skin weights. Converts world units to meters and Z-up to Y-up. No animation clips, markers, collision, alternate permutations or lower LODs. The current engine viewer has a separate 60-joint limit.
- Opaque `.shader_model` diffuse maps only. Single linear 2D `.bitmap` images in DXT1/3/5 or A8R8G8B8/X8R8G8B8 become embedded RGB PNGs. Alpha, detail, multipurpose masks, color changes and reflections are not reconstructed. This is format conversion, not remastering.
- Test fixtures are generated, not shipped game content. Before bulk adoption compare real exports against the original for orientation, UVs, joint rotations and region choices. Keep tags as the source of truth until those checks and missing features are covered.
