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

## Skeletal animation (macOS)

```sh
build/room_demo/chupa-room --animation
MTL_DEBUG_LAYER=1 build/room_demo/chupa-room --animation-smoke
```

Three signal towers share a vertex buffer and skin weights. Each independently
blends two looping clips, and a rigid orange lamp follows its animated elbow
socket. Use the same fly camera as the GLB viewer. The smoke test samples the
elbow and lamp at rest and after a quarter cycle, checking the GPU output and
the six submitted draws.

## GLB viewer (macOS)

Export **glTF Binary (.glb)** from Blender. For a character, enable skinning,
animations and sampled keyframes. Disable compression and limit the mesh to
four weights per vertex. Use opaque materials with a base color and optionally
an embedded PNG or JPEG mapped to UV0. Static scenes still work unchanged.

The viewer loops clip 0 automatically. Pass a zero-based index to choose another
animation, for example `--glb character.glb --clip 1`. A skin without clips
uses its rest pose. The camera frames the initial pose, not the full motion.

To create a small animated test file with Blender installed on macOS:

```sh
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
  --python-exit-code 1 --python tools/tests/export_animated_glb.py -- build/animated.glb
build/room_demo/chupa-room --glb build/animated.glb
build/room_demo/chupa-room --glb-smoke build/animated.glb --clip 0
```

Animated files currently require one skin. The 60-node palette includes the
joints, their ancestors and other animation targets. Use TRS nodes and LINEAR
or STEP translation, quaternion rotation and scale channels. The importer
supports up to 256 clips, 65,535 keys per channel and one million keys total.
Matrix-authored rig nodes, cubic splines, morphs, animation without a skin and
multiple skins are not supported. The animated smoke mode prints center pixel
colors at the start and midpoint; static smoke mode tests culling.

For a static scene:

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
