# Native macOS Metal renderer (experimental, opt-in)

This is an actual gameplay backend, adapted from VISR revision
`2d1930a32c2f4534ad8252b31eed320bdaad8fac`. It renders Halo's D3D8 calls through
native Metal, with MSL shader translation and an SDL Metal view. It does not
use OpenGL translation, an iOS guest runtime, or visionOS lifecycle code.

## Build and play

```sh
python3 configure.py --macos-metal
ninja macos
build/macos/halo
```

The application bundle at `build/macos/ChupathingyCE.app` also uses Metal after
that build. Game data discovery is unchanged. If necessary:

```sh
HALO_DATA_ROOT="$HOME/Library/Application Support/ChupathingyCE" build/macos/halo
```

For bots, add `--bots` to configure. For the manual offline Blood Gulch launcher
(`tools/play_platform_macos.sh`), also add `--infection`: that flag compiles the
local launcher, not just Infection rules. The script keeps those rules off,
clears scripted input, and disables the unsupported custom collision board on
Metal (rather than leaving an invisible obstacle). Its OpenGL behavior is unchanged.

```sh
python3 configure.py --macos-metal --bots --infection
ninja macos
tools/play_platform_macos.sh
```

Confirm the backend in the startup log:
`Native macOS Metal window initialized` and `Metal on ...`.

The flag selects the renderer **at build time**. This opt-in executable is
Metal-only; there is no runtime GL fallback. Rebuild the usual OpenGL version
with `python3 configure.py --no-macos-metal && ninja macos`. The flag defaults
off. Linux, Linux64, Windows, and Android retain their original renderer and
sources regardless of this flag.

## Layout and upstream contract

`manifest.json` is the build's source list, tracking **ChupathingyCE's**
`port/linux/src` (the `upstream` remote), not the older VISR import:

- `xbox_compat/`: Xbox D3D8 device/resources, state translation, texture cache.
- `renderer/`: GPU interface, native Metal backend, host boundary and reporting.
- `shaders/`: NV2A vertex/pixel decoding and MSL generation.
- `platform/`: macOS-specific platform, settings, HUD/text and overlay code.
- `tests/`: renderer, build-contract and diagnostic tests.

The backend remains one translation unit: splitting its tightly coupled state
into multiple units is deferred, rather than exposing a large shared-global API.
Shared Halo/XDK D3D8 headers are unchanged.

```sh
python3 tools/metal_manifest.py check
# Preview fetched upstream without merging it:
python3 tools/metal_manifest.py check --against upstream/main
```

Every upstream C source is explicitly shared, replaced or dropped. Every Mac
source/header in the four source folders must be listed. Structural errors stop
configuration. New content drift fails `check` and is reported at configuration;
acknowledged drift remains visible but does not fail. `base` is a Git blob ID,
not a commit. Initial historical pins are content-history estimates, **not a
claim that every intervening change was reviewed or ported**. `seen` records
known outstanding drift separately; accepting it does not reconcile the fork.

After reviewing and porting a change, run `accept FILE`. For an explicitly
deferred change use `accept --seen FILE`; an `identical` copy is instead refreshed
by `accept FILE`. Review the reported diffs before either action. Live high-resolution
HUD/title-art invalidation is implemented via `hud_hires_settings` and covered
by the sanitizer integration test; its former symbol exception is removed.

`ninja macos` also compiles upstream replaced/dropped units and uses `nm` to
verify their exported symbols, including macro-generated D3D8 entry points,
against the Metal build. Missing symbols fail unless `not_provided` documents
an exception. This verifies names, not signatures or rendering equivalence.
The shared OpenGL loader (`gl_functions.c`) remains an explicit build input;
it does not select an OpenGL renderer at runtime.

`renderer/metal_report.h` centralizes audited unsupported-state/format/resource
fallbacks and shader/pipeline/command-buffer failures. Reports name the operation,
value, source site and fallback; repeats are counted and summarized at exit.
`debug.metal_strict=true` (or `HALO_METAL_STRICT=1`) aborts on the first report.
Command-buffer failures are asynchronous: their context is the current reporting
frame, with the submitted command serial in the value field. This is an initial
audit, not exhaustive coverage of every Xbox semantic or Metal allocation path.

## Current scope and limitations

See [the compatibility backlog](../../../docs/metal-compatibility-gaps.md) for
confirmed failures, deferred features, source drift and remaining validation.

- Menu rendering, map geometry, textures, weapons, HUD, and ordinary gameplay
  run through Metal. macOS is mono; headset stereo is deliberately disabled.
- `display.per_pixel_lighting` supports the game's recognized model-lighting
  programs, using ChupathingyCE's ambient, distant, point/cone and translucency
  equation per pixel. Diffuse alpha is preserved; unrecognized programs retain
  vertex lighting. The existing default remains false.
- Online Games, Link Profile, and other custom overlay screens render through
  native Metal. The server list remains visible when online play is disabled or
  its server is unreachable. Shapes, text, button glyphs and map-preview cutouts
  are composited into the back buffer before presentation and screenshots.
  With reduced render resolution, overlays scale with the back buffer too.
- All `display.anti_aliasing` choices are implemented: `off`, `fxaa`, `smaa`
  (HIGH preset), `ssaa2x`, `msaa2x`, `msaa4x` and `msaa8x`. Post passes run
  before the HUD, preserve destination alpha/depth, and clamp to each view.
  MSAA resolves color/depth/stencil for subsequent sampling and readback;
  its sample count is capped to device support, as in OpenGL. On this M2 Pro,
  requesting 8× selects 4×, explicitly logged. SSAA preserves the existing
  original-resolution behavior and is bounded by the GPU's texture limit.
- Custom GL-based Forge selectors/platform meshes remain unsupported; use
  OpenGL for those. The screenshot hotkey, scoreboard mouse selection and
  controller-icon enhancement were explicitly deferred, not imported from
  OpenCE. Debug BMP frame capture remains available.
- High-resolution HUD/text art is supported. Map changes asynchronously preload
  HUD PNGs; textures not ready at first use retain the synchronous fallback.
  Live enable/disable changes now invalidate cached HUD/title-art replacement
  decisions. The CPU integration test covers both directions on stage, recent
  and bucket cache paths, plus font-enable checks and unaffected upload reuse.
  On-screen Settings-menu confirmation remains a manual validation task.
- VisionOS pacing, synthetic foveation, texture replacement experiments, and
  stereo shader warming are not requirements for ordinary macOS gameplay.
- Only Apple silicon has been runtime-tested here; Intel Mac testing remains
  necessary. This is not a claim that all maps or rendering states are tested.

## Display sync and frame limit

- `display.vsync` sets the window's `CAMetalLayer.displaySyncEnabled`
  (`metal_host.m`, `metal_vsync.h`): on, drawables are shown at the display's
  vertical blank; off, at once (tearing is possible). It is applied at start-up
  and again when Settings is saved (`platform_display_apply`), with no restart.
  The Metal window has no GL context, so no GL swap interval is ever set.
- With vsync off, `display.max_fps` limits the frame rate after each
  `gpu_present` (`platform_video_frame_limit`, arithmetic in
  `renderer/frame_limit.h`), with the OpenGL renderer's rules: `0` is twice
  the display's refresh rate (60 Hz if unknown), a negative value is no
  limit. It is re-read whenever the configuration changes.
- `display.frame_pacing` (the visionOS refresh-hold scheduler) is not used on
  macOS: it needs a CADisplayLink refresh period this port does not have and
  would hold drawables even with vsync off. A log line says so if it is set.
- Limits: `metal-smoke` and unit tests do not measure on-screen frame times;
  vsync on/off, `max_fps` values, fullscreen/resize and ProMotion displays
  need checking in play (the Metal log's 600-frame "frames shown for" report
  helps). The OpenGL build's own vsync and limit are unchanged.

## Pipeline caching and HUD preload

`debug.metal_pipeline_archive` and `debug.shader_list_warm` default to true
following repeated clean background launches. Map shader lists are warmed at
map changes and learned into `<data-root>/metal-shader-lists`. Shader-list keys
include AA sample counts and per-pixel lighting variants.

Pipeline archives live under
`~/Library/Caches/io.github.chupathingyce/metal-pipelines/`. Previously loaded
segments are lookup-only; new pipelines enter this run's segment, saved after
warming and at exit. Each write builds a fresh archive snapshot from all of
this run's pipeline descriptors. Metal can crash when serializing an archive
that was previously serialized and then extended, even if it was originally
created empty (for example, menu → campaign → menu). Loaded archives are never
modified or serialized either. Writes replace the segment atomically; the
segment set resets after 16 segments to bound accumulation.

Measured Blood Gulch runs reduced pipelines compiled during play from 70–97
without caching/warming to 7 after learned lists and archive reuse. A baseline
recorded 70 pipelines in 24 ms; warmed map pipelines took about 2 ms. These are
compile counters/times, not a claim that all gameplay stalls disappear.
HUD preload decoded 69 pictures ahead of use, with no first-draw decodes after
map load in that run. Tests cover preload ownership and synchronization under
ASan/UBSan and ThreadSanitizer.

## Safety boundary

The frontend keeps Xbox addresses as 32-bit addresses and converts them with
`xbox_pointer`/`XBOX_ADDRESS`; native shader pointers are represented by a
bounded handle registry. Vertex uploads use checked 64-bit span arithmetic,
16 MiB upload limits, and a 65,536-vertex draw limit. Texture spans are checked
before CPU reads/protection. The texture cache conservatively accounts BGRA
storage against `graphics.texture_cache_mb`, protects current-frame textures
from eviction, and caps entries. Render targets and embedded art are outside
that cache budget. These checks reduce risk; they are not a complete security
audit of imported code.

## Validation performed

- Debug and release CI builds passed on Apple M2 Pro, producing arm64/x86_64
  universal bundles. The default OpenGL reference was rebuilt from this branch;
  Intel compilation is not Intel runtime validation.
- Captured and inspected the main menu and Blood Gulch gameplay screenshots.
- Ran a Blood Gulch Slayer match with three bots moving and fighting.
- Repeated gameplay with `MTL_DEBUG_LAYER=1`: Metal API Validation enabled,
  `MTLDebugDevice` active, no Metal validation errors observed.
- Reproduced the stagnant Online Games menu with scripted SDL key events, then
  verified the fixed screen and Link Profile navigation with online play off.
- Ran the bundled executable through the manual offline one-player Slayer
  launcher with Metal API validation enabled.
- Upload and overlay-layout boundary tests run under AddressSanitizer and
  UndefinedBehaviorSanitizer; launcher tests preserve OpenGL behavior.

```sh
python3 -m unittest discover -s port/macos/metal/tests -p 'test_*.py'
python3 tools/metal_manifest.py check
python3 tools/ci_build.py macos-metal debug
python3 tools/ci_build.py macos-metal release
ninja macos-metal-smoke
build/macos/metal-smoke
```

The smoke-test target exists only with `--macos-metal`. It compiles synthetic
BSP geometry with [Halo's native mesh compiler](../../../games/halo/structures/native_bsp_mesh.h)
and verifies the handwritten MSL lightmap, fog, and reflection materials by
reading back pixels. It checks depth equality and fog blending, and verifies
that the reflection mask writes only alpha and the cubemap reflection reads
that alpha when adding RGB. It also verifies that shadow receivers darken
only matching depth and reject stencil bit 0 when set. The probe does not
link the Xbox graphics adapter or require game files.

### Opt-in native BSP geometry in gameplay

Run the Metal build with `HALO_METAL_NATIVE_BSP=1`. It compiles eligible
compressed BSP materials into immutable Metal vertex and index buffers and
releases them on unload or BSP switch. The indexed surface path is shared by
lightmaps, diffuse texturing, alpha-tested surfaces, specular, reflection
masks, mirrors, cubemap reflections, fog and fog-screen passes, dynamic
lights, shadow receivers, and sorted transparent geometry (including water).
Contiguous selections reuse the index buffer; sparse selections stream
selected indices in Halo's existing order. Draw order, material state, and
translated shaders are unchanged. Unsupported layouts, externally stored
vertex data, and MCC still fall back. Generated geometry that is not a BSP
surface (e.g. a full-screen fog quad) is outside this path. The map format
and tag layouts are unchanged.

To compare both paths on the same executable at Blood Gulch tick 180:

```sh
HALO_ALLOW_LAUNCH=1 python3 tools/metal_regression.py --native-bsp \
  --metal-app build/macos/ChupathingyCE.app/Contents/MacOS/chupathingy
```

The fixture runs a private local game with online services disabled. It
requires native lightmap and diffuse triangles at the capture tick. Add
`--case gameplay-specular` to run on Damnation and also require native specular,
reflection mask, reflection, fog, dynamic light, shadow, and transparent
triangles. Use `--case gameplay-mirror --case gameplay-fog-screen` for
synthetic effect fixtures on Damnation and Blood Gulch. The mirror fixture
supplies a plane and uses reflective BSP materials with the real secondary
render target. The runner enables `HALO_METAL_NATIVE_MIRROR=1` only for the
native capture and requires native mirror material draws with zero fallback.
The planar compositor projects the reflected-camera image onto the BSP,
tests against the primary depth, and adds RGB using destination alpha.
It does not change the reflected-camera render itself. The fog-screen
fixture supplies fixed density and texture phases and checks native geometry
coverage. Neither fixture edits map tags.

### Stock Blood Gulch opaque material preview

Run the same comparison with `--case gameplay-native-opaque`. The runner
enables `HALO_METAL_NATIVE_OPAQUE=1` only for the native capture and requires
all 2,084 opaque triangles visible at the stock tick-180 camera to use the
combined handwritten-MSL material, with zero legacy lightmap or diffuse
submissions. It also requires 2,084 native fog triangles and 495 triangles
in each of the reflection mask and cubemap reflection passes, plus 588
native shadow-receiver triangles and 92 native transparent triangles. All
must have zero legacy material fallback.
Image thresholds are unchanged.
The preview selects materials by tag properties and bitmap formats, not by name. It reads the authored
base, primary and secondary detail, micro-detail, bump, and lightmap through
the map cache, with stock mip limits and trilinear sampling. Missing maps
use the 2D default texture slots in the game globals. The terrain blends
detail maps by base alpha. The shader normalizes the incident vector directly
instead of sampling the legacy normalization cube.
The native atmospheric/planar fog pass reads the authored density textures,
shares the opaque clip transform for depth equality, and blends only RGB.
The native reflection mask modulates destination alpha using the lightmap;
the cubemap pass uses that alpha to add the authored environment reflection
without changing it. Both test against the same native opaque depth. Legacy
setup runs when a chunk needs fallback, such as when matching native depth is
unavailable or MSAA is active. Other cameras, maps, and material variants are
not covered by this fixture. The native shadow receiver samples the existing
shadow map and corner-fade texture; shadow casting and blur are unchanged.
The native transparency pass handles one-map generic shaders that pass
texture RGB and alpha through, with all eight framebuffer blend modes,
as well as the stock four-map additive shield. These draws keep their
positions in the sort order. Other combiner recipes, Chicago and
multilayer materials, and the separate fog-screen effect still use legacy
material setup. Ordinary gameplay never enables the previews.

### Baked and point-light specular material previews

Add `--case gameplay-native-specular` to the native BSP comparison to
compare the handwritten baked specular pass against the translated path on
Damnation. The candidate sets `HALO_METAL_NATIVE_SPECULAR=1` and requires
native **material** draws, not merely native geometry, with no legacy
specular material fallback. The native pass reads the authored bump and
lightmap textures, honors brightness and the shiny/overbright flags, and
uses depth equality and destination-alpha RGB blending without writing alpha.

For fixed-tick development captures, `HALO_METAL_NATIVE_POINT_SPECULAR=1`
also routes eligible point-light specular draws through native Metal. It
borrows the active attenuation volume, including compatible Light effects
volumes, and reports its material triangle count separately.

Add `--case gameplay-native-dynamic` to compare the dynamic-light preview
on Damnation. It requires a native dynamic diffuse **material** draw at the
capture tick. `HALO_METAL_NATIVE_DYNAMIC=1` uses handwritten shaders for
eligible diffuse and gel-projected spotlight specular draws and reports
separate native and fallback counts. Diffuse samples the active attenuation
volume and rotated gel and accumulates before the legacy albedo pass. This
preview disables the combined opaque preview to preserve that order. Spot
specular uses the cube gel and the authored distance fade; unsupported
textures, samplers, and fog modes fall back. The offscreen Metal smoke test
checks both draws independently of map content.

The combined opaque preview also handles blended-base-specular, UV
animation, multiply and double-biased-add detail and micro-detail, single-
sample cutouts, and animated primary, secondary, and plasma emission masks.
Cutouts use the baked pass's bump alpha threshold before writing depth.

### Beaver Creek water material preview

Add `--case gameplay-water` to the native BSP comparison. The fixed
Beaver Creek (`beavercreek.map`) camera faces the river at tick 180.
The runner enables `HALO_METAL_NATIVE_WATER=1` only for the candidate and
requires all nine river triangles to use native water materials with zero
fallback. The native draw uses the existing ripple target and cubemap, and
preserves the order of the opacity mask, background modulation, and
reflection. Ripple generation and the separate far-plane fog draw for
water beyond the world edge are unchanged. The fixture does not validate
other water variants or cameras.

### Toward a self-contained world renderer

Finish the remaining BSP passes before replacing the pass orchestration.
Both diffuse lighting paths add to the lighting buffer **before** albedo is
applied; a fully native schedule must preserve that order, rather than add
unmodulated light to the combined opaque output. Keep gel projection and
Light effects attenuation in the parity coverage when moving dynamic lights.

The world renderer should own pass order, pipelines, BSP-lifetime buffers
and material textures, and frame-lifetime lighting data. Halo should supply
the view, visible surfaces, and selected lights. As each native pass takes
ownership, move its target and texture selection off the compatibility
device; the dynamic light volumes and gels are still borrowed today.

### Automated image regression

```sh
# Explicitly permit hidden/background launches; builds both renderers and
# restores the Metal build afterward. Installed config/saves are untouched.
HALO_ALLOW_LAUNCH=1 python3 tools/metal_regression.py --output /tmp/metal-regression-new
# Or run the same nine-case matrix through unittest:
HALO_ALLOW_LAUNCH=1 python3 -m unittest discover -s port/macos/metal/tests -p 'test_metal_regression.py'
```

The output directory must be new or empty. `--data-root` selects installed game
maps; optional `--gl-app` and `--metal-app` executable paths reuse prebuilt
bundles. Without prerequisites the CLI exits 77 and the runtime unittest skips.
Ordinary unit-test invocations do not launch the game without explicit permission.

The matrix covers the menu, idle Blood Gulch with high-resolution HUD, every AA
mode, and per-pixel lighting. Eighteen 14-second launches take about 4½ minutes,
plus builds/comparison time. `--case` restricts a CLI run. Captures,
logs, exact RGB difference BMPs and JSON metrics are retained.

The no-op-by-default `HALO_RENDER_REGRESSION=1` test hook fixes the hosted game's
seed, steps the simulation at 30 Hz, and takes one capture at menu tick 30
or Blood Gulch tick 180. Capture overrides disable
input/interpolation and use 1× anisotropy: the two APIs' 16× filters produce
substantial high-frequency texture differences. Normal defaults are unchanged.
The fixture is an idle scene, not a general input recorder. The runner rejects
camera mismatches and rendering failures; it does not rescale, align or mask
images. Alpha is excluded because the game uses it as scratch state.

The full runtime unittest passed all nine cases with Metal API Validation
and unchanged tolerances: mean RGB error at most 3/255 and at most 3% of pixels
with any RGB-channel error above 16/255. The final run measured menu mean
0.004/255; gameplay/feature means 0.49–1.57/255 and bad-pixel fractions
0.69–2.60%. Native captures were 1280×960, SSAA 2560×1920. Windowless production
post-pass tests additionally check edge filtering, flat colors, exact alpha,
resize and split-view bounds. MSAA resolve tests cover retained samples;
lighting tests compare all 67 real programs and mutated microcode against the
OpenGL recognizer under sanitizers, and the production GPU equation against
CPU reference values.

### Remaining manual checks

- Judge AA quality, shimmering, thin geometry, translucent edges and model
  lighting in motion, on additional maps and split-screen layouts.
- Exercise fullscreen/resizing, live vsync/frame-limit changes, ProMotion and
  longer play sessions. Hidden captures do not measure presentation smoothness.
- Test Intel Mac runtime behavior and sample-count limits on other GPUs.
- Forge/platform meshes and the deferred screenshot/UI enhancements are still
  gaps, not features validated by this matrix.

Sources in `../visr/` preserve the earlier unresolved merge checkpoint and are
**not build inputs**. Active frontend sources are in `xbox_compat/` and
`shaders/`; the backend and SDL/native boundary are `renderer/gpu_metal.m`
and `renderer/metal_host.m`.
