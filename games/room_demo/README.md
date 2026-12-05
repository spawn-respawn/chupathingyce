# Chupa room demo

A small non-Halo executable that opens an SDL3 window, runs a fixed-rate
simulation, draws a top-down room, and sweeps a player square against walls.
Use WASD or the arrow keys to move; Escape exits.

On macOS or Linux, install SDL3 and pass the prefix containing
`include/SDL3/SDL.h` (for example, `$(brew --prefix sdl3)` or `/usr`):

```sh
python3 configure.py --engine-only --room-sdl-prefix "$(brew --prefix sdl3)"
ninja room-demo
build/room_demo/chupa-room
```

For a headless check:

```sh
SDL_VIDEODRIVER=dummy build/room_demo/chupa-room --smoke
```

That opens a hidden window, draws 32 frames and checks that scripted movement
ends at the wall. The regular build of `libchupa_engine.a` does not require
SDL. Run from the checkout root so the demo can load
`games/room_demo/assets/room.txt` through the engine catalog and cache.
The demo deliberately uses rectangles and authored room data; it is not
a first-person renderer or a replacement for Halo's BSP physics.
