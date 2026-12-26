# Blood-native executable

The native Blood application entry point is `games/halo/native`, package
`chupa_native`, entry `chupa.native.main`. It builds directly from the Blood
workspace without `configure.py` or Ninja:

```sh
blood build games/halo/native -o build/chupa-native
./build/chupa-native build/bg-demo/standalone
```

With no arguments it starts the real Blood Gulch game in a Metal window with
SDL input and audio. Mouse movement looks, left mouse fires, `WASD`/arrows move,
Space jumps, Shift walks, E picks up/interacts, F9 holds the route guide, and
Escape/window close exits. The package also accepts automation options used by
the native test: `--hidden`, `--frames N`, and `--capture FILE.bmp`. The legacy
`--smoke` mode remains only as a headless parity check.

`audio.blood` decodes the converted Xbox IMA ADPCM `frontend/*.xad` cues with
the Blood `ima_adpcm.blood` decoder and streams PCM through the SDL audio
bridge. `host.blood` declares the thin native host service boundary.
`main.blood` owns loading, validation, simulation, camera/poses, gameplay input,
sound cues and the fixed-step render loop. `encounter.blood` reuses the engine simulation encounter parser and validates the scene binding stream.

## Native call path

- `engine/platform/world_files.blood` reads `catalog.json` and the referenced
  `.glb`, `.cbsp`, `.spawn` and `.json` resources through Blood `std.sys.Fs`,
  owns them as `std.bytes.Bytes`, and checks asset sizes and SHA-256 digests.
- The Blood GLB parser (`engine/platform/glb.blood`) builds the arena-backed
  scene; `engine/simulation/loop.blood` runs spawn, collision/walker ticks,
  encounter pickup/shooting and held-weapon poses; `engine/render/submission3.blood`
  owns submission validation/population, camera/frustum culling, lighting,
  zone/volume selection and frame packet iteration; `engine/audio/ima_adpcm.blood`
  decodes sound cues. The Metal host's submission adapter is a hidden C allocation
  wrapper that marshals into one exported Blood bridge symbol,
  `chupa_host_render_policy`; no C submission-policy implementation remains in the
  native build.
- `games/halo/native/platform_host.m` is only an OS/device bridge: SDL window
  and relative mouse, input polling, SDL audio device/streams and timing. It
  calls the existing Metal backend (`engine/platform/metal_renderer.m`) through
  package-local translation units (`host_sdl.c`, `host_renderer.m`,
  `host_submission.c`). These wrappers compile with hidden visibility.
- `engine/platform/glb_ktx2.blood` validates and decodes embedded RGBA8 KTX2
  payloads (linear/SRGB, mip chains, cube faces packed into the 3x2 atlas) and
  copies levels into the scene arena when no external decode callback is given.
  The native app passes no callback, so KTX2 decoding is Blood-native. The
  `image/png`/`image/jpeg` `stb_image` boundary remains in `glb_host.c`; its
  legacy KTX2 callback symbols are retained only for the C-hosted callback API.
- The local `third_party/SDL3` headers and `libSDL3.tbd` link stub let the
  Blood package compile and link without external include/library paths in its
  manifest. The runtime library is the installed SDL3 dylib (Homebrew on macOS).

## Export and link audit

`nm -gU build/chupa-native` reports:

```text
__mh_execute_header
_main
_chupa_host_render_policy
```

`chupa_host_render_policy` is the single unavoidable host bridge from the Metal
submission adapter into the Blood render policy. The ObjC renderer class
interface is hidden as well, and no `chupa_blood_*` compatibility wrapper is
exported. `otool -L build/chupa-native` links the
system frameworks (Foundation, Metal, QuartzCore, CoreFoundation,
libobjc/libSystem) plus the SDL3 dylib. There is no linked engine C archive or
configure-generated object in the native executable.

## FFI boundaries and compatibility

- World loading, GLB parsing, simulation, encounter logic, render submission
  validation, GLB arena ownership and audio ADPCM decoding are Blood.
- The native process uses Blood `std.sys.*` host services for files,
  arguments and output, and the `NativeHost`/`GlbHost` FFI services for
  windowing, input, Metal draw/capture, timing and SDL audio.
- Compatibility C archives built through `configure.py --with-blood` keep the
  original `@export` wrappers and C fallbacks; the native executable does not
  call those wrappers. `--smoke` in the native app still runs the legacy
  headless validation path for parity.
- `engine/platform/sdl_host.c` gained `chupa_host_open_3d_ex` and
  `chupa_host_relative_mouse` so presentation can be shared with the native
  service without duplicating SDL window policy.

## Verification

```sh
blood check
blood build games/halo/native -o build/chupa-native
./build/chupa-native --hidden --frames 2 --capture /tmp/native.bmp build/bg-demo/standalone
blood test --release
.venv/bin/python -m pytest -q tools/test_blood_native.py \
  tools/test_blood_inline.py tools/test_blood_remaining.py \
  tools/test_blood_glb.py tools/test_blood_world.py \
  tools/test_blood_ai_navigation.py
```

`tools/test_blood_native.py` builds the executable directly from Blood with no
Ninja/configure step, audits its exports, runs the real hidden graphical loop
with and without readback capture, and checks the captured BMP dimensions.
`tools/test_blood_bsp_glb.py` checks synthetic and cube KTX2 GLBs through both
the C callback and the internal Blood decoder and compares their output bytes.
`tools/tests/submission3_test.c` also exercises multi-record zone lookup, and
both native/preview capture tests require scene color diversity rather than
accepting a flat clear frame.
The compatibility preview `build/chupa-preview --smoke` remains available for
Metal/gameplay parity checks.
