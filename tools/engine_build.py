"""Build the reusable engine with the host C ABI, without Halo's headers."""

import os
import shlex
from pathlib import Path

from .source_layout import ENGINE_ROOT, engine_sources


def engine_configure_inputs():
    # Use the real directory path, distinct from Ninja's "engine" target.
    return [Path(__file__), ENGINE_ROOT.resolve(),
            *sorted(path for path in ENGINE_ROOT.rglob("*") if path.is_dir())]


def generate_engine_build(n, build_dir, launcher=None, room_sdl_prefix=None):
    output = build_dir / "engine"
    archive = output / "libchupa_engine.a"
    n.comment("Standalone engine (host ABI, no Halo dependencies)")
    n.variable("engine_cc", os.environ.get("CC", "clang"))
    n.variable("engine_ar", os.environ.get("AR", "ar"))
    launcher = f"{launcher} " if launcher else ""
    n.rule(
        name="engine_cc",
        command=f"{launcher}$engine_cc -std=c11 -O2 -ffp-contract=off -Wall -Wextra -Werror -I{ENGINE_ROOT} "
                "-MMD -MF $out.d -c $in -o $out",
        description="ENGINE CC $out",
        depfile="$out.d",
        deps="gcc",
    )
    n.rule(
        name="engine_ar",
        # Start a fresh archive so removed sources don't leave object members behind.
        command='''$python -c "from pathlib import Path; Path(r'$out').unlink(missing_ok=True)" && '''
                "$engine_ar rcs $out $in",
        description="ENGINE AR $out",
    )
    objects = []
    for source in engine_sources():
        obj = output / "obj" / source.relative_to(ENGINE_ROOT).with_suffix(".o")
        n.build(outputs=obj, rule="engine_cc", inputs=source)
        objects.append(obj)
    n.build(outputs=archive, rule="engine_ar", inputs=objects)
    n.build(outputs="engine", rule="phony", inputs=archive)
    if room_sdl_prefix:
        generate_room_build(n, build_dir, archive, launcher, room_sdl_prefix)
    n.newline()


def generate_room_build(n, build_dir, archive, launcher, prefix):
    """Opt-in native SDL adapter; the engine archive itself stays SDL-free."""
    include = prefix / "include"
    lib = prefix / "lib"
    output = build_dir / "room_demo"
    executable = output / "chupa-room"
    n.variable("room_sdl_include", shlex.quote(str(include)))
    n.variable("room_sdl_lib", shlex.quote(str(lib)))
    n.rule(
        name="room_cc",
        command=f"{launcher}$engine_cc -std=c11 -O2 -Wall -Wextra -Werror -Iengine -I$room_sdl_include "
                "-MMD -MF $out.d -c $in -o $out",
        depfile="$out.d",
        deps="gcc",
        description="ROOM CC $out",
    )
    n.rule(
        name="room_link",
        command="$engine_cc -o $out $in -L$room_sdl_lib -Wl,-rpath,$room_sdl_lib -lSDL3",
        description="ROOM LINK $out",
    )
    objects = []
    for name in ("engine/platform/sdl_host.c", "games/room_demo/main.c", "games/room_demo/room_asset.c"):
        source = Path(name)
        obj = output / source.with_suffix(".o")
        n.build(outputs=obj, rule="room_cc", inputs=source)
        objects.append(obj)
    n.build(outputs=executable, rule="room_link", inputs=[*objects, archive])
    n.build(outputs="room-demo", rule="phony", inputs=executable)
