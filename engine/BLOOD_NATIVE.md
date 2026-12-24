# Blood-native executable checkpoint

The first native Blood application entry point is `games/halo/native`, package
`chupa_native`, entry `chupa.native.main`. It builds directly from the Blood
workspace without `configure.py` or Ninja:

```sh
blood build games/halo/native -o build/chupa-native
./build/chupa-native --smoke build/bg-demo/standalone
```

The executable is a real Blood `main`; it loads the converted Blood Gulch
catalog, validates its asset sizes and SHA-256 digests, parses the GLB and
encounter JSON, validates the scene submission, runs the scenario spawn and
collision/simulation smoke path, and frees its GLB scene. It prints the same
smoke results as the compatibility preview path. `tools/test_blood_native.py`
builds it from the workspace and checks the smoke output and export surface.

## Native call path

- `world.blood` reads `catalog.json` and the referenced `.glb`, `.cbsp`,
  `.spawn` and `.json` resources through Blood `std.sys.Fs`, owns them as
  `std.bytes.Bytes`, and checks each asset against the catalog size and SHA-256
  using Blood `chupa.serialization`.
- `encounter.blood` parses the encounter document with Blood JSON helpers and
  validates the scene binding stream.
- `main.blood` calls native Blood functions directly:
  `chupa.platform.glb_memory_images`, `chupa.platform.free_scene`,
  `chupa.simulation.sim_spawn`, `chupa.simulation.sim_tick`,
  `chupa.physics` collision/sweep code and
  `chupa.render.submission_validate`.
- The compatibility `@export` wrappers were split from plain Blood functions
  for simulation, render submission iteration, GLB loading/freeing and physics
  validity. The C export names remain unchanged for the archives and C hosts.

## Export audit

`nm -gU build/chupa-native` currently reports only:

```text
__mh_execute_header
_main
_chupa_host_glb_stb_measure
_chupa_host_glb_stb_decode_into
_chupa_host_glb_ktx2_decode
_chupa_host_glb_ktx2_release
```

There are no exported `chupa_blood_*` compatibility wrappers in the native
executable. `otool -L` shows only `libSystem.B.dylib`; there is no linked
engine C library or configure-generated object in the native executable.
`cargo`/Ninja-style external builds are not required for this package.

## FFI boundaries removed

The native path no longer uses the C `preview` world loader, its
`WorldVisit` callback chain, the C encounter adapter, the C renderer scene
preparation or C-to-Blood simulation round trips. World ownership, catalog
validation, encounter parsing, physics/simulation ticks and scene submission
validation run in Blood in the same process/runtime. The old `@export`
functions are compatibility wrappers only and are not on the native call path.

## Remaining bridges and precise reasons

1. **GLB internal layout (`GlbScene`/`GlbMotion`).** Parser scratch, scene and motion
   arrays now allocate from Blood `std.arena.SlabArena` boxes via `std.hot`; the
   previous `GlbHost` `alloc`/`realloc`/`free` host service is gone. The scene and
   motion output records remain `@repr(C)` numeric-address mirrors for the C ABI
   adapters and renderer bridge, with arena handles stored in allocation headers.
   The remaining ownership step is to replace those numeric record fields with
   ordinary Blood owner types on the native path while keeping `@repr(C)` only in
   the compatibility adapter layer.
2. **External image decoding (`chupa_host_glb_stb_measure`,
   `chupa_host_glb_stb_decode_into`, KTX2).** PNG/JPEG
   decoding uses the third-party `stb_image` implementation; KTX2 is a host
   decoder boundary (`halo_texture_ktx2`), currently stubbed to reject in the
   native world app because the local Blood Gulch GLB embeds PNG images only.
   These are external-library boundaries, not C engine policy.
3. **OS services (`std.sys.Fs`, `std.sys.Env`, `std.sys.Stdio`).** These are
   Blood std host services for files, arguments and output, not C engine
   callbacks.
4. **Metal/windowing/audio.** The compatibility `build/chupa-preview` still
   owns SDL/Metal/audio presentation and is retained for the Metal gameplay
   smoke test and differential checks. Its scene iteration already goes through
   Blood `submission3.blood`; moving the display/present bridge behind Blood
   extern services is the next native executable step. The headless native
   executable intentionally has no GPU/window/audio dependency yet.
5. **Compatibility C archives.** `configure.py --with-blood` builds retain all
   `@export` wrappers and C host fallbacks so existing C/hybrid consumers and
   differential tests continue to build. They are not used by the native
   executable.

## Verification

```sh
blood check
blood build games/halo/native -o build/chupa-native
blood test --release
.venv/bin/python -m pytest -q tools/test_blood_native.py \
  tools/test_blood_inline.py tools/test_blood_remaining.py \
  tools/test_blood_glb.py tools/test_blood_world.py \
  tools/test_blood_ai_navigation.py
```

`blood test --release` passes the workspace tests; the latest targeted pytest
selection passed 41 tests and 82 subtests. The native test builds the executable
without `configure.py`/Ninja and audits its exported symbols. The existing
standalone Metal preview smoke test remains on `build/chupa-preview`.
