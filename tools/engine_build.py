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


def generate_engine_build(n, build_dir, launcher=None, with_blood=False):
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

    blood_archive = output / "libchupa_blood_input.a"
    if with_blood:
        n.rule(
            name="blood_staticlib",
            command="blood build chupa.input --emit staticlib --release --target=arm64-apple-macos15.0 -o $out",
            description="BLOOD STATICLIB $out",
        )
        n.build(outputs=blood_archive, rule="blood_staticlib", inputs=[
            "engine/input/package.blood", "engine/input/stick_axis.blood", "workspace.blood",
        ])

    objects = []
    for source in engine_sources():
        obj = output / "obj" / source.relative_to(ENGINE_ROOT).with_suffix(".o")
        variables = {"host_flags": "-DCHUPA_BLOOD_INPUT=1"} if with_blood and source.name == "stick_axis.c" else None
        n.build(outputs=obj, rule="engine_cc", inputs=source, variables=variables)
        objects.append(obj)

    if with_blood:
        # libtool merges the Blood static archive into the public engine archive,
        # preserving the existing one-archive consumer contract.
        n.rule(
            name="engine_blood_ar",
            command="libtool -static -o $out $in",
            description="ENGINE+ BLOOD AR $out",
        )
        n.build(outputs=archive, rule="engine_blood_ar", inputs=[*objects, blood_archive])
    else:
        n.build(outputs=archive, rule="engine_ar", inputs=objects)

    n.build(outputs="engine", rule="phony", inputs=archive)
    if sys.platform in ("darwin", "linux"):
        generate_world_build(n, build_dir, archive)
        if Path("tools/halo_import/import.c").is_file():
            n.rule(name="chupa_import_cc", command="$engine_cc -std=gnu11 -O2 -Wall -Wextra -Werror "
                   "-MMD -MF $out.d $in -lz -o $out", depfile="$out.d", deps="gcc")
            n.build(outputs=build_dir / "chupa-import", rule="chupa_import_cc",
                    inputs=["tools/halo_import/import.c", build_dir / "native_world/content_sha256.o"])
            n.build(outputs="chupa-import", rule="phony", inputs=build_dir / "chupa-import")
    if Path("games/halo/main/preview/main.c").is_file():
        if sys.platform == "darwin":
            for prefix in (Path("/opt/homebrew/opt/sdl3"), Path("/usr/local/opt/sdl3"), Path("/usr/local")):
                if (prefix / "include/SDL3/SDL.h").is_file():
                    generate_preview_build(n, build_dir, archive, launcher, prefix)
                    break
        elif sys.platform == "linux" and os.environ.get("CHUPA_PREVIEW_SDL_PREFIX"):
            generate_preview_build(n, build_dir, archive, launcher,
                                   Path(os.environ["CHUPA_PREVIEW_SDL_PREFIX"]), vulkan=True)
    n.newline()


def generate_world_build(n, build_dir, archive):
    """Host-only catalog probe, independent of SDL and the game executable."""
    output = build_dir / "native_world"
    flags = "-D_DARWIN_C_SOURCE" if sys.platform == "darwin" else "-D_POSIX_C_SOURCE=200809L"
    objects = []
    for source in ("tools/native_world/main.c", "engine/platform/world_catalog.c",
                   "port/linux/game/content_sha256.c"):
        obj = output / Path(source).with_suffix(".o").name
        n.build(outputs=obj, rule="engine_cc", inputs=source,
                variables={"host_flags": flags + " -DCHUPA_NATIVE_ONLY"})
        objects.append(obj)
    executable = output / "chupa-world"
    n.rule(name="world_link", command="$engine_cc -o $out $in -lm", description="WORLD LINK $out")
    n.build(outputs=executable, rule="world_link", inputs=[*objects, archive])
    n.build(outputs="native_world", rule="phony", inputs=executable)

    # Strict host entry point: no LP64 game units, shell, tags, SDL or renderer.
    # Share only the portable catalog and SHA objects with the query probe.
    native = [output / "world_catalog.o", output / "content_sha256.o"]
    for source in ("tools/native_world/native_main.c", "games/halo/assets/media/media_catalog.c",
                   "games/halo/assets/media/modern_media.c", "games/halo/main/preview/encounter.c",
                   "engine/platform/glb.c", "engine/platform/glb_motion.c"):
        obj = output / Path(source).with_suffix(".o").name
        includes = "-Iport/third_party/stb" if source.endswith("/glb.c") else ""
        n.build(outputs=obj, rule="engine_cc", inputs=source, variables={"host_flags": includes})
        native.append(obj)
    native.extend(build_dir / "engine/obj" / name for name in (
        "assets/asset_source.o", "assets/media.o", "physics/bsp_query.o",
        "animation/pose.o", "animation/quaternion_blend.o"))
    n.build(outputs=build_dir / "chupa-native", rule="world_link", inputs=native)
    n.build(outputs="chupa-native", rule="phony", inputs=build_dir / "chupa-native")


def embed_metal(n, output, rule):
    shaders = Path("engine/platform/shaders")
    header = output / "scene_msl.h"
    n.rule(name=rule, command="$python $in $out", description="EMBED $out")
    n.build(outputs=header, rule=rule,
            inputs=[shaders / "embed.py", shaders / "scene.metal", shaders / "world.metal"])
    return header


def compile_vulkan(n, output):
    n.rule(name="preview_spirv", command="glslangValidator -V $defines --vn $symbol $in -o $out",
           description="SPIR-V $out")
    headers = []
    for shader in ("scene.vert", "skin.vert", "scene.frag", "shadow.frag", "particle.vert", "particle.frag"):
        symbol = shader.replace(".", "_")
        header = output / (symbol + ".h")
        skin = shader == "skin.vert"
        source = Path("engine/platform/shaders") / ("scene.vert" if skin else shader)
        n.build(outputs=header, rule="preview_spirv", inputs=source,
                variables={"symbol": symbol, "defines": "-DSKIN=1" if skin else ""})
        headers.append(header)
    return headers


def generate_preview_build(n, build_dir, archive, launcher, prefix, vulkan=False):
    """Opt-in native SDL adapter; the engine archive itself stays SDL-free."""
    include = prefix / "include"
    lib = prefix / "lib"
    output = build_dir / "preview"
    metal = sys.platform == "darwin"
    frameworks = " -framework Foundation -framework Metal -framework QuartzCore" if metal else ""
    n.variable("preview_sdl_include", shlex.quote(str(include)))
    n.variable("preview_sdl_lib", shlex.quote(str(lib)))
    n.rule(
        name="preview_cc",
        command=f"{launcher}$engine_cc -std=c11 -O2 -Wall -Wextra -Werror -Iengine -I$preview_sdl_include $preview_flags "
                "-MMD -MF $out.d -c $in -o $out",
        depfile="$out.d",
        deps="gcc",
        description="PREVIEW CC $out",
    )
    n.rule(
        name="preview_link",
        command="$engine_cc -o $out $in -L$preview_sdl_lib -Wl,-rpath,$preview_sdl_lib -lSDL3 -lm" + frameworks,
        description="PREVIEW LINK $out",
    )
    objects = []
    sources = ["engine/platform/sdl_host.c"]
    renderer = "engine/platform/metal_renderer.m" if metal else "engine/platform/vulkan_renderer.c"
    headers = [embed_metal(n, output, "preview_msl")] if metal else compile_vulkan(n, output) if vulkan else []
    if metal or vulkan:
        sources.extend([renderer, "engine/platform/glb.c", "engine/platform/glb_motion.c"])
    bindings = output / 'halo_bindings.c'
    n.rule(name='halo_bindings', command='$python $in $out', description='HALO CONTROLS $out')
    n.build(outputs=bindings, rule='halo_bindings', inputs=['tools/halo_bindings.py',
            'port/linux/src/xinput_sdl.c', 'port/linux/src/port_config.c', 'games/halo/ui/native/menu_functions.c'])
    n.build(outputs=output / 'halo_bindings.o', rule='preview_cc', inputs=bindings,
            variables={'preview_flags': '-Iport/linux/src'})
    objects.append(output / 'halo_bindings.o')
    objects.extend(build_dir / 'native_world' / name for name in ('world_catalog.o', 'content_sha256.o',
                                                                    'media_catalog.o', 'modern_media.o'))
    sources.extend(["games/halo/main/preview/world.c", "games/halo/main/preview/encounter.c",
                    "games/halo/main/preview/controls.c", "games/halo/main/preview/sound.c", "port/third_party/tomlc17/tomlc17.c"])
    for name in sources:
        source = Path(name)
        obj = output / source.with_suffix(".o")
        flags = "-DCHUPA_METAL" if metal else "-DCHUPA_VULKAN" if vulkan else ""
        if source.name == "tomlc17.c":
            flags += " -std=gnu11"
        if source.name == "glb.c":
            flags += " -Iport/third_party/stb"
        if name == renderer:
            flags += f" -I{output}" + (" -fobjc-arc" if metal else "")
        n.build(outputs=obj, rule="preview_cc", inputs=source,
                implicit=headers if name == renderer else None, variables={"preview_flags": flags})
        objects.append(obj)
    from .version import commit, version
    watermark = shlex.quote(f'-DCHUPA_BUILD="{version()} ({commit()[:7]})"')
    frontend = output / "games/halo/main/preview/main.o"
    n.build(outputs=frontend, rule="preview_cc", inputs="games/halo/main/preview/main.c",
            variables={"preview_flags": f"-Iport/third_party/stb {watermark}"})
    app = build_dir / "chupa-preview"
    n.build(outputs=app, rule="preview_link", inputs=[frontend, *objects, archive])
    n.build(outputs="chupa-preview", rule="phony", inputs=app)
