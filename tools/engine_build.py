"""Build the reusable engine with the host C ABI, without Halo's headers."""

import os
import shlex
import sys
from pathlib import Path

from .source_layout import ENGINE_ROOT, engine_sources


def engine_configure_inputs():
    # Use the real directory path, distinct from Ninja's "engine" target.
    return [Path(__file__), ENGINE_ROOT.resolve(),
            *sorted(path for path in ENGINE_ROOT.rglob("*") if path.is_dir())]


def generate_engine_build(n, build_dir, launcher=None, room_sdl_prefix=None, vulkan=False):
    output = build_dir / "engine"
    archive = output / "libchupa_engine.a"
    n.comment("Standalone engine (host ABI, no Halo dependencies)")
    n.variable("engine_cc", os.environ.get("CC", "clang"))
    n.variable("engine_ar", os.environ.get("AR", "ar"))
    launcher = f"{launcher} " if launcher else ""
    n.rule(
        name="engine_cc",
        command=f"{launcher}$engine_cc -std=c11 -O2 -ffp-contract=off -Wall -Wextra -Werror -I{ENGINE_ROOT} $host_flags "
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
    if sys.platform in ('darwin', 'linux'):
        generate_world_build(n, build_dir, archive)
        if Path("tools/halo_import/import.c").is_file():
            n.rule(name="chupa_import_cc", command="$engine_cc -std=gnu11 -O2 -Wall -Wextra -Werror "
                   "-MMD -MF $out.d $in -lz -o $out", depfile="$out.d", deps="gcc")
            n.build(outputs=build_dir/"chupa-import", rule="chupa_import_cc",
                    inputs=["tools/halo_import/import.c", build_dir/"native_world/content_sha256.o"])
            n.build(outputs="chupa-import", rule="phony", inputs=build_dir/"chupa-import")
    if not room_sdl_prefix and sys.platform == "darwin" and Path("games/room_demo/main.c").is_file():
        for prefix in (Path("/opt/homebrew/opt/sdl3"), Path("/usr/local/opt/sdl3"), Path("/usr/local")):
            if (prefix / "include/SDL3/SDL.h").is_file():
                room_sdl_prefix = prefix
                break
    if room_sdl_prefix:
        generate_room_build(n, build_dir, archive, launcher, room_sdl_prefix, vulkan)
    n.newline()


def generate_world_build(n, build_dir, archive):
    """Host-only catalog probe, independent of SDL and the game executable."""
    output = build_dir / 'native_world'
    flags = '-D_DARWIN_C_SOURCE' if sys.platform == 'darwin' else '-D_POSIX_C_SOURCE=200809L'
    objects = []
    for source in ('tools/native_world/main.c', 'engine/platform/world_catalog.c',
                   'port/linux/game/content_sha256.c'):
        obj = output / Path(source).with_suffix('.o').name
        n.build(outputs=obj, rule='engine_cc', inputs=source, variables={'host_flags': flags + ' -DCHUPA_NATIVE_ONLY'})
        objects.append(obj)
    executable = output / 'chupa-world'
    n.rule(name='world_link', command='$engine_cc -o $out $in -lm', description='WORLD LINK $out')
    n.build(outputs=executable, rule='world_link', inputs=[*objects, archive])
    n.build(outputs='native_world', rule='phony', inputs=executable)

    # Strict host entry point: no LP64 game units, shell, tags, SDL or renderer.
    # Share only the portable catalog and SHA objects with the query probe.
    native = [output / 'world_catalog.o', output / 'content_sha256.o']
    for source in ('tools/native_world/native_main.c', 'games/halo/assets/media/media_catalog.c',
                   'games/halo/assets/media/modern_media.c', 'games/halo/main/preview/encounter.c',
                   'engine/platform/glb.c', 'engine/platform/glb_motion.c'):
        obj = output / Path(source).with_suffix('.o').name
        includes = '-Iport/third_party/stb' if source.endswith('/glb.c') else ''
        n.build(outputs=obj, rule='engine_cc', inputs=source, variables={'host_flags': includes})
        native.append(obj)
    native.extend(build_dir / 'engine/obj' / name for name in (
        'assets/asset_source.o', 'assets/media.o', 'physics/bsp_query.o',
        'animation/pose.o', 'animation/quaternion_blend.o'))
    n.build(outputs=build_dir / 'chupa-native', rule='world_link', inputs=native)
    n.build(outputs='chupa-native', rule='phony', inputs=build_dir / 'chupa-native')


def embed_metal(n, output, rule):
    shaders = Path("engine/platform/shaders")
    header = output / "scene_msl.h"
    n.rule(name=rule, command="$python $in $out", description="EMBED $out")
    n.build(outputs=header, rule=rule,
            inputs=[shaders / "embed.py", shaders / "scene.metal", shaders / "world.metal"])
    return header


def compile_vulkan(n, output):
    n.rule(name="room_spirv", command="glslangValidator -V $defines --vn $symbol $in -o $out",
           description="SPIR-V $out")
    headers = []
    for shader in ("scene.vert", "skin.vert", "scene.frag", "shadow.frag", "particle.vert", "particle.frag"):
        symbol = shader.replace(".", "_")
        header = output / (symbol + ".h")
        skin = shader == "skin.vert"
        source = Path("engine/platform/shaders") / ("scene.vert" if skin else shader)
        n.build(outputs=header, rule="room_spirv", inputs=source,
                variables={"symbol": symbol, "defines": "-DSKIN=1" if skin else ""})
        headers.append(header)
    return headers


def generate_room_build(n, build_dir, archive, launcher, prefix, vulkan=False):
    """Opt-in native SDL adapter; the engine archive itself stays SDL-free."""
    include = prefix / "include"
    lib = prefix / "lib"
    output = build_dir / "room_demo"
    executable = output / "chupa-room"
    metal = sys.platform == "darwin"
    frameworks = " -framework Foundation -framework Metal -framework QuartzCore" if metal else ""
    n.variable("room_sdl_include", shlex.quote(str(include)))
    n.variable("room_sdl_lib", shlex.quote(str(lib)))
    n.rule(
        name="room_cc",
        command=f"{launcher}$engine_cc -std=c11 -O2 -Wall -Wextra -Werror -Iengine -I$room_sdl_include $room_flags "
                "-MMD -MF $out.d -c $in -o $out",
        depfile="$out.d",
        deps="gcc",
        description="ROOM CC $out",
    )
    n.rule(
        name="room_link",
        command="$engine_cc -o $out $in -L$room_sdl_lib -Wl,-rpath,$room_sdl_lib -lSDL3 -lm" + frameworks,
        description="ROOM LINK $out",
    )
    objects = []
    sources = ["engine/platform/sdl_host.c", "games/room_demo/main.c", "games/room_demo/room_asset.c"]
    renderer = "engine/platform/metal_renderer.m" if metal else "engine/platform/vulkan_renderer.c"
    headers = [embed_metal(n, output, "room_msl")] if metal else compile_vulkan(n, output) if vulkan else []
    if metal or vulkan:
        sources.extend([renderer, "engine/platform/glb.c", "engine/platform/glb_motion.c",
                        "games/room_demo/room3.c", "games/room_demo/animation.c"])
    halo = (metal or vulkan) and Path("games/halo/main/preview/main.c").is_file()
    if halo:
        bindings = output / 'halo_bindings.c'
        n.rule(name='halo_bindings', command='$python $in $out', description='HALO CONTROLS $out')
        n.build(outputs=bindings, rule='halo_bindings', inputs=['tools/halo_bindings.py',
                'port/linux/src/xinput_sdl.c', 'port/linux/src/port_config.c', 'games/halo/ui/native/menu_functions.c'])
        n.build(outputs=output / 'halo_bindings.o', rule='room_cc', inputs=bindings,
                variables={'room_flags': '-Iport/linux/src'})
        objects.append(output / 'halo_bindings.o')
        objects.extend(build_dir / 'native_world' / name for name in ('world_catalog.o', 'content_sha256.o',
                                                                        'media_catalog.o', 'modern_media.o'))
        sources.extend(["games/halo/main/preview/world.c", "games/halo/main/preview/encounter.c",
                        "games/halo/main/preview/controls.c", "games/halo/main/preview/sound.c", "port/third_party/tomlc17/tomlc17.c"])
    for name in sources:
        source = Path(name)
        obj = output / source.with_suffix(".o")
        flags = "-DCHUPA_METAL" if metal else "-DCHUPA_VULKAN" if vulkan else ""
        if halo and source.name in ("main.c", "room3.c"):
            flags += " -DCHUPA_HALO_HOST"
        if source.name == "tomlc17.c":
            flags += " -std=gnu11"
        if source.name == "glb.c":
            flags += " -Iport/third_party/stb"
        if name == renderer:
            flags += f" -I{output}" + (" -fobjc-arc" if metal else "")
        n.build(outputs=obj, rule="room_cc", inputs=source,
                implicit=headers if name == renderer else None, variables={"room_flags": flags})
        objects.append(obj)
    n.build(outputs=executable, rule="room_link", inputs=[*objects, archive])
    n.build(outputs="room-demo", rule="phony", inputs=executable)
    n.build(outputs="room_demo", rule="phony", inputs=executable)
    if halo:
        from .version import commit, version
        watermark = shlex.quote(f'-DCHUPA_BUILD="{version()} ({commit()[:7]})"')
        frontend = output / "games/halo/main/preview/main.o"
        n.build(outputs=frontend, rule="room_cc", inputs="games/halo/main/preview/main.c",
                variables={"room_flags": f"-Iport/third_party/stb {watermark}"})
        app = build_dir / "chupa-preview"
        shared = [obj for obj in objects if not obj.is_relative_to(output / "games/room_demo")]
        n.build(outputs=app, rule="room_link", inputs=[frontend, *shared, archive])
        n.build(outputs="chupa-preview", rule="phony", inputs=app)
        capture = build_dir / 'bg-demo' / 'spawn.bmp'
        n.rule(name='capture_bloodgulch', description='CHECK AND RENDER converted Blood Gulch',
               command='$python tools/bloodgulch_demo.py --viewer $viewer --capture $out')
        # The converted directory can change via CHUPA_BLOODGULCH between invocations.
        n.build(outputs='bloodgulch_force', rule='phony')
        n.build(outputs=capture, rule='capture_bloodgulch', inputs=[executable, 'bloodgulch_force'],
                variables={'viewer': str(executable)})
        n.build(outputs='bloodgulch_demo', rule='phony', inputs=capture)
