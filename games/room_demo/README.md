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

## Checks

```sh
SDL_VIDEODRIVER=dummy build/room_demo/chupa-room --smoke
MTL_DEBUG_LAYER=1 build/room_demo/chupa-room --metal-smoke
```

The first test renders 32 top-down frames and checks wall contact without a
display. The second needs a macOS desktop and GPU. It opens a window, reads
back pixels facing opposite directions, checks texture contrast and occlusion,
and drives the camera into the first wall. Only this test waits for GPU readback.
Both tests use the checked-in layout in `games/room_demo/assets/room.txt`.

To test in a temporary checkout without Halo:

```sh
CHUPA_TEST_SDL_PREFIX="$(brew --prefix sdl3)" CHUPA_TEST_METAL=1 \
  python3 -m pytest -q tools/test_engine_build.py
```
