# Chupa room demo

On macOS this standalone SDL3 application renders a textured room using native
Metal. The room walls and collision footprints share the same asset. The camera
can move vertically within the room; all walls extend from floor to ceiling.
The title shows average frame time, FPS and submitted triangles once per second.

From the checkout root, with SDL3 installed via Homebrew:

```sh
python3 configure.py --engine-only
ninja engine room_demo
build/room_demo/chupa-room
```

- WASD or arrows: move and strafe
- J/L: turn; I/K: look up/down
- Q/E: descend/ascend
- Escape: quit

For another SDL3 installation, add `--room-sdl-prefix /path/to/prefix` to
configure. Linux still uses the original top-down SDL renderer; pass the SDL3
prefix explicitly there. The `room-demo` target remains an alias. The standalone
engine archive requires neither SDL nor Metal.

## Static GLB viewer (macOS)

Export a **glTF Binary (.glb)** from Blender with animations, compression
and skinning disabled. Use opaque materials with a base color and optionally
an embedded PNG or JPEG mapped to UV0. Launch with:

```sh
build/room_demo/chupa-room --glb /path/to/scene.glb
```

The viewer frames the default scene (or first scene), converts Y-up to Z-up,
and lets you fly through it with the same controls, without room collision.
Nodes referencing the same mesh share GPU geometry and issue separate draws
with their world transforms. The title reports visible draws and triangles.
Indexed triangles expand once per primitive at import. The renderer is
two-sided and unlit; it uses linear filtering and repeat addressing. It does
not implement full PBR, vertex colors, alpha, custom samplers or texture transforms.

Use trusted, self-contained assets. Limits include 64 MiB per GLB, 8 million
expanded vertices, 32 million decoded pixels, 256 embedded images, 65,536
primitive instances, and 64 parent links. Sparse accessors, morph targets,
external resources and required extensions are not supported.

For a generated test scene and a GPU check that turns away to test culling:

```sh
python3 tools/test_glb_scene.py build/instances.glb
build/room_demo/chupa-room --glb-smoke build/instances.glb
CHUPA_TEST_METAL=1 python3 -m pytest -q tools/test_glb_scene.py
```

## Checks

```sh
SDL_VIDEODRIVER=dummy build/room_demo/chupa-room --smoke
MTL_DEBUG_LAYER=1 build/room_demo/chupa-room --metal-smoke
```

The first test renders 32 top-down frames and checks wall contact without a
display. The second needs a macOS desktop and GPU. It opens a window, reads
back pixels facing opposite directions, checks texture contrast and occlusion,
and drives the camera into the first wall. Interactive rendering does not wait for GPU readback.
Both tests use the checked-in layout in `games/room_demo/assets/room.txt`.

To test in a temporary checkout without Halo:

```sh
CHUPA_TEST_SDL_PREFIX="$(brew --prefix sdl3)" CHUPA_TEST_METAL=1 \
  python3 -m pytest -q tools/test_engine_build.py
```
