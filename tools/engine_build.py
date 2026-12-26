"""Build the reusable engine with the host C ABI, without Halo's headers."""

import os
import shlex
import sys
from pathlib import Path

from .blood_build import blood_target, merge_static_archives, package_archive
from .source_layout import ENGINE_ROOT, engine_sources

# One route macro per engine C unit that has a Blood implementation. With
# --with-blood the macro compiles the C unit as a thin adapter and leaves its
# C body out; ordinary builds keep that body as the unsupported-host fallback.
BLOOD_ROUTES = (
    ("CHUPA_BLOOD_AI", "engine/ai"),
    ("CHUPA_BLOOD_ANIMATION", "engine/animation"),
    ("CHUPA_BLOOD_ASSETS", "engine/assets"),
    ("CHUPA_BLOOD_AUDIO", "engine/audio"),
    ("CHUPA_BLOOD_CORE", "engine/core"),
    ("CHUPA_BLOOD_ENTITIES", "engine/entities"),
    ("CHUPA_BLOOD_INPUT", "engine/input"),
    ("CHUPA_BLOOD_MATH", "engine/math"),
    ("CHUPA_BLOOD_MEMORY", "engine/memory"),
    ("CHUPA_BLOOD_NAVIGATION", "engine/navigation"),
    ("CHUPA_BLOOD_NETWORK", "engine/network"),
    ("CHUPA_BLOOD_PHYSICS", "engine/physics"),
    ("CHUPA_BLOOD_RENDER", "engine/render"),
    ("CHUPA_BLOOD_SERIALIZATION", "engine/serialization"),
    ("CHUPA_BLOOD_SIMULATION", "engine/simulation"),
    ("CHUPA_BLOOD_STATE", "engine/state"),
)

BLOOD_LOADER_ROUTES = ("CHUPA_BLOOD_GLB_LOADER", "CHUPA_BLOOD_WORLD_CATALOG")


def engine_blood_sources():
    """Every Blood source owned by the strict engine tree, and nothing else."""
    sources = sorted(path for path in ENGINE_ROOT.rglob("*.blood") if path.is_file())
    strict_engine_inputs(sources)
    return sources


def strict_engine_inputs(paths):
    """Fail when a standalone-engine input resolves outside engine/."""
    root = ENGINE_ROOT.resolve()
    offending = [str(path) for path in paths if not Path(path).resolve().is_relative_to(root)]
    if offending:
        raise ValueError("engine archive input outside engine/: " + ", ".join(offending))
    return list(paths)


def blood_route_flags(include_loaders=False):
    routes = [macro for macro, _ in BLOOD_ROUTES]
    if include_loaders:
        routes.extend(BLOOD_LOADER_ROUTES)
    return " ".join(f"-D{macro}=1" for macro in routes)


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

    banks = Path("games/halo/assets/media/v5")
    blood_archives = []
    blood_headers = []
    if with_blood:
        blood_input = package_archive(n, name="chupa.input", package=Path("engine/input"),
                                      output=output / "libchupa_blood_input.a",
                                      target=blood_target(), rt_prefix="chupa_input")
        package_archive(n, name="chupa.math", package=Path("engine/math"),
                        output=output / "libchupa_blood_math.a",
                        target=blood_target(), rt_prefix="chupa_math", after=blood_input)
        # Keep the standalone targets available for compiler/ABI comparisons.
        # Strict engine: every input comes from engine/, never a game folder.
        # The canonical Blood archive is built from the chupa.engine package;
        # its generated root wrappers (engine/chupa/abi.blood) keep the C ABI.
        combined = output / "libchupa_blood.a"
        sources = engine_blood_sources()
        engine_deps = tuple(sorted(
            path for path in ENGINE_ROOT.iterdir()
            if path.is_dir() and (path / "package.blood").is_file() and path.name != "chupa"))
        package_archive(n, name="chupa.engine", package=ENGINE_ROOT / "chupa", output=combined,
                        target=blood_target(), rt_prefix="chupa_engine",
                        dependencies=engine_deps)
        blood_archives = [combined]
        header = output / "chupa_engine.h"
        n.rule(name="blood_engine_header", command="$python tools/engine_header.py --output $out",
               description="BLOOD header $out", pool="console")
        n.build(outputs=header, rule="blood_engine_header",
                inputs=[*sources, Path("tools/engine_header.py")],
                implicit=[Path("tools/blood_build.py"), Path("workspace.blood")])
        blood_headers = [header]
        # Halo game policy is a separate consumer archive, never engine inputs.
        multiplayer = Path("games/halo/multiplayer")
        if (multiplayer / "package.blood").is_file():
            package_archive(n, name="chupa.game_engine", package=multiplayer,
                            output=output / "libchupa_halo_blood.a",
                            target=blood_target(), rt_prefix="chupa_halo")
        # Only the converted shell needs CHB1. Replace, never supplement, its
        # engine archive so each executable still contains one Blood runtime.
        if (banks / "package.blood").is_file():
            n.rule(name="blood_shell", command="$python tools/blood_build.py combined $out $in",
                   description="BLOOD shell $out", pool="console")
            shell_sources = sorted(p for folder in (banks, Path("games/halo_chupa"))
                                   for p in folder.glob("*.blood") if p.is_file())
            # The shell stages one combined package, so the engine facade's
            # generated ABI wrappers must not duplicate the subpackage exports.
            engine_shell_sources = [path for path in sources if path.parent.name != "chupa"]
            n.build(outputs=output / "libchupa_shell_blood.a", rule="blood_shell",
                    inputs=[*engine_shell_sources, *shell_sources],
                    implicit=[Path("tools/blood_build.py")])

    objects = []
    for source in engine_sources():
        obj = output / "obj" / source.relative_to(ENGINE_ROOT).with_suffix(".o")
        variables = ({"host_flags": blood_route_flags()} if with_blood else None)
        n.build(outputs=obj, rule="engine_cc", inputs=source, variables=variables)
        objects.append(obj)

    if with_blood:
        # Platform adapters provide the synchronous host services referenced by
        # the platform Blood package for every archive consumer.
        wc_obj = output / "obj" / "platform" / "world_catalog.o"
        n.build(outputs=wc_obj, rule="engine_cc", inputs="engine/platform/world_catalog.c",
                variables={"host_flags": "-DCHUPA_BLOOD_WORLD_CATALOG=1 -D_DARWIN_C_SOURCE"})
        objects.append(wc_obj)
        for name in ("glb.c", "glb_motion.c"):
            obj = output / "obj" / "platform" / name.replace(".c", ".o")
            n.build(outputs=obj, rule="engine_cc", inputs=f"engine/platform/{name}",
                    variables={"host_flags": "-DCHUPA_BLOOD_GLB_LOADER=1 -Iport/third_party/stb"})
            objects.append(obj)

    if with_blood:
        # Merge package archives into the public one-archive engine contract.
        merge_static_archives(n, name="engine", output=archive, inputs=[*objects, *blood_archives])
    else:
        n.build(outputs=archive, rule="engine_ar", inputs=objects)

    n.build(outputs="engine", rule="phony", inputs=[archive, *blood_headers])
    if sys.platform in ("darwin", "linux"):
        generate_world_build(n, build_dir, archive, blood_archives)
        if Path("tools/halo_import/import.c").is_file():
            inputs = ["tools/halo_import/import.c", build_dir / "native_world/content_sha256.o"]
            n.rule(name="chupa_import_cc", command="$engine_cc -std=gnu11 -O2 -Wall -Wextra -Werror "
                   "$import_flags -MMD -MF $out.d $in -lz -o $out", depfile="$out.d", deps="gcc")
            if with_blood:
                # The importer is a separate process. Never link its Halo code into the engine.
                n.build(outputs=build_dir / "chupa-import-reference", rule="chupa_import_cc", inputs=inputs)
                importer = package_archive(n, name="chupa.halo_import", package=Path("tools/halo_import"),
                                           output=build_dir / "libchupa_import.a", target=blood_target(),
                                           rt_prefix="chupa_import",
                                           dependencies=(ENGINE_ROOT / "serialization", ENGINE_ROOT / "assets", ENGINE_ROOT / "render", banks))
                inputs = [*inputs, importer]
            n.build(outputs=build_dir / "chupa-import", rule="chupa_import_cc", inputs=inputs,
                    variables={"import_flags": "-DCHUPA_BLOOD_IMPORT -mmacosx-version-min=15.0" if with_blood else ""})
            n.build(outputs="chupa-import", rule="phony", inputs=build_dir / "chupa-import")
    if Path("games/halo/main/preview/main.c").is_file():
        if sys.platform == "darwin":
            for prefix in (Path("/opt/homebrew/opt/sdl3"), Path("/usr/local/opt/sdl3"), Path("/usr/local")):
                if (prefix / "include/SDL3/SDL.h").is_file():
                    generate_preview_build(n, build_dir, archive, launcher, prefix, with_blood=with_blood)
                    break
        elif sys.platform == "linux" and os.environ.get("CHUPA_PREVIEW_SDL_PREFIX"):
            generate_preview_build(n, build_dir, archive, launcher,
                                   Path(os.environ["CHUPA_PREVIEW_SDL_PREFIX"]), vulkan=True, with_blood=with_blood)
    n.newline()


def generate_world_build(n, build_dir, archive, blood_archives=()):
    """Host-only catalog probe, independent of SDL and the game executable."""
    output = build_dir / "native_world"
    flags = "-D_DARWIN_C_SOURCE" if sys.platform == "darwin" else "-D_POSIX_C_SOURCE=200809L"
    objects = []
    for source in ("tools/native_world/main.c", "engine/platform/world_catalog.c",
                   "port/linux/game/content_sha256.c"):
        obj = output / Path(source).with_suffix(".o").name
        extra = " -DCHUPA_BLOOD_WORLD_CATALOG=1" if blood_archives and source.endswith("world_catalog.c") else ""
        n.build(outputs=obj, rule="engine_cc", inputs=source,
                variables={"host_flags": flags + " -DCHUPA_NATIVE_ONLY" + extra})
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
        loader = " -DCHUPA_BLOOD_GLB_LOADER=1" if blood_archives and source.endswith(("/glb.c", "/glb_motion.c")) else ""
        flags = includes + loader + (" " + blood_route_flags() if blood_archives else "")
        n.build(outputs=obj, rule="engine_cc", inputs=source, variables={"host_flags": flags})
        native.append(obj)
    native.extend(build_dir / "engine/obj" / name for name in (
        "assets/asset_source.o", "assets/media.o", "physics/bsp_query.o",
        "animation/pose.o", "animation/quaternion_blend.o"))
    n.build(outputs=build_dir / "chupa-native", rule="world_link", inputs=[*native, *blood_archives])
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


def generate_preview_build(n, build_dir, archive, launcher, prefix, vulkan=False, with_blood=False):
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
        if with_blood:
            flags += " " + blood_route_flags()
            if source.name in ("glb.c", "glb_motion.c"):
                flags += " -DCHUPA_BLOOD_GLB_LOADER=1"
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
