#!/usr/bin/env python3
"""Capture fixed menu/idle Blood Gulch scenes with fresh OpenGL and Metal builds.

Requires local game data, macOS, and explicit HALO_ALLOW_LAUNCH=1. Windows
remain hidden/background-only. All configs, saves, logs and captures live in
an isolated output directory; installed data is only symlinked. Exit 77 means
missing prerequisites (a unittest skip), 1 means rendering/capture failure.

The fixture fixes the network seed, disables input/interpolation, and uses
1x anisotropy to avoid API-specific anisotropic sampling differences. No
resizing, registration, masking, or tolerance relaxation is done. Gameplay
captures include the high-resolution HUD. Original images, exact RGB diffs,
logs and JSON metrics are retained. The menu pauses at simulation tick 30.
Both renderers step the game at 30 Hz and capture one exact simulation tick.
The wall-clock limit is a watchdog, not the capture trigger.
"""
import argparse
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

if __package__:
    from .metal_image_compare import compare, read_bmp, write_bmp
else:
    from metal_image_compare import compare, read_bmp, write_bmp

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_DATA = Path.home() / "Library/Application Support/ChupathingyCE"
MODES = ("off", "fxaa", "smaa", "ssaa2x", "msaa2x", "msaa4x", "msaa8x")


@dataclass(frozen=True)
class Case:
    name: str
    menu: bool = False
    aa: str = "off"
    lighting: bool = False
    map_name: str = "bloodgulch"
    extra_native_passes: tuple[str, ...] = ()
    bsp_fixture: str = ""
    opaque_triangles: int = 0
    water_triangles: int = 0
    specular_material: bool = False
    dynamic_material: bool = False
    world_lighting: bool = False


SPECULAR_CASE = Case("gameplay-specular", map_name="damnation",
                     extra_native_passes=("specular", "reflection-mask", "reflection", "fog",
                                          "specular-light", "diffuse-light", "shadow", "transparent"))


BSP_CASES = (
    SPECULAR_CASE,
    Case("gameplay-native-specular", map_name="damnation", specular_material=True,
         extra_native_passes=("specular",)),
    Case("gameplay-native-dynamic", map_name="damnation", dynamic_material=True,
         extra_native_passes=("diffuse-light",)),
    Case("gameplay-native-world-lighting", map_name="damnation", opaque_triangles=2044,
         dynamic_material=True, world_lighting=True, extra_native_passes=("diffuse-light",)),
    # Stock Blood Gulch at tick 180: 408 existing + 1051 blended + 625 using defaults.
    Case("gameplay-native-opaque", opaque_triangles=2084),
    Case("gameplay-mirror", map_name="damnation", extra_native_passes=("mirror",), bsp_fixture="mirror"),
    Case("gameplay-fog-screen", extra_native_passes=("fog-screen",), bsp_fixture="fog-screen"),
    Case("gameplay-water", map_name="beavercreek", water_triangles=9),
)


def cases():
    return [Case("menu", menu=True), *[Case("gameplay-" + mode, aa=mode) for mode in MODES],
            Case("gameplay-per-pixel", lighting=True)]


def prerequisites(data: Path):
    if platform.system() != "Darwin":
        return "macOS is required"
    if os.environ.get("HALO_ALLOW_LAUNCH") != "1":
        return "HALO_ALLOW_LAUNCH=1 is required for hidden/background launches"
    for name in ("bloodgulch.map", "ui.map"):
        if not (data / "maps" / name).is_file():
            return f"missing game data: {data / 'maps' / name}"
    return None


def command(argv, *, timeout=900):
    subprocess.run(argv, cwd=ROOT, check=True, timeout=timeout)


def build_pair(output: Path):
    """Always restore the configured Metal target, including after a failed GL build."""
    destination = output / "builds"
    destination.mkdir()
    apps = {}
    try:
        for renderer, flag in (("Metal", "--macos-metal"), ("OpenGL", "--no-macos-metal")):
            command([sys.executable, "configure.py", flag, "--lto=off", "--pgo=off"])
            command(["ninja", "macos"])
            app = destination / (renderer + ".app")
            shutil.copytree(ROOT / "build/macos/ChupathingyCE.app", app, symlinks=True)
            apps[renderer] = app / "Contents/MacOS/chupathingy"
    finally:
        command([sys.executable, "configure.py", "--macos-metal", "--lto=off", "--pgo=off"])
        command(["ninja", "macos"])
    return apps


def capture(case: Case, renderer: str, app: Path, data: Path, output: Path, seconds: int, *, native_bsp=False):
    folder = output / case.name / renderer
    shots = folder / "shots"
    shots.mkdir(parents=True)
    # Pass environment overrides after the shell runner's defaults. In
    # particular an empty network test must not become its default host mode.
    env = {**os.environ, "HALO_APP": str(app), "HALO_SOURCE_DATA": str(data)}
    overrides = {
        "HALO_METAL_NATIVE_BSP": "1" if native_bsp else "0",
        "HALO_METAL_BSP_FIXTURE": case.bsp_fixture,
        "HALO_METAL_NATIVE_FOG_SCREEN": "1" if native_bsp and case.bsp_fixture == "fog-screen" else "0",
        "HALO_METAL_NATIVE_MIRROR": "1" if native_bsp and case.bsp_fixture == "mirror" else "0",
        "HALO_METAL_NATIVE_WATER": "1" if native_bsp and case.water_triangles else "0",
        "HALO_METAL_NATIVE_DYNAMIC": "1" if native_bsp and case.dynamic_material else "0",
        "HALO_METAL_NATIVE_SPECULAR": "1" if native_bsp and case.specular_material else "0",
        "HALO_METAL_NATIVE_OPAQUE": "1" if native_bsp and case.opaque_triangles else "0",
        "HALO_RENDER_REGRESSION": "1", "HALO_DISPLAY_MODE": "windowed", "HALO_WINDOW_SIZE": "640x480",
        "HALO_RESOLUTION_SCALING": "native", "HALO_TEST_INPUT": "", "HALO_NETWORK_TEST": "" if case.menu else f"host:{case.map_name}",
        "HALO_NETWORK_TEST_START": "2", "HALO_ANTI_ALIASING": case.aa,
        "HALO_PER_PIXEL_LIGHTING": str(case.lighting).lower(), "HALO_FIELD_OF_VIEW": "70",
        "HALO_ANISOTROPIC_FILTERING": "1", "HALO_INTERPOLATION": "false", "HALO_DIRECT_CAMERA": "false",
        "HALO_HIGH_RES_HUD": "true", "HALO_MATCH_TIMER": "false", "HALO_VERSION_WATERMARK": "false",
        "HALO_SCREENSHOT_DIR": str(shots), "HALO_SCREENSHOT_EVERY": "0", "MTL_DEBUG_LAYER": "1",
    }
    argv = [str(ROOT / "tools/metal_scripted_run.sh"), str(folder), str(seconds)]
    argv.extend(f"{name}={value}" for name, value in overrides.items())
    subprocess.run(argv, cwd=ROOT, env=env, check=True, timeout=seconds + 110)
    log = (folder / "run.log").read_text(errors="replace")
    if re.search(r"failed assertion|validation error|command buffer.*failed|initialization failed|cannot compile|cannot create pipeline|pipeline failed|lighting failed", log, re.I):
        raise ValueError(f"{case.name}/{renderer}: rendering failure (see {folder / 'run.log'})")
    camera = None
    if case.menu:
        if "renderer regression menu paused at tick 30" not in log:
            raise ValueError(f"{renderer}: menu did not freeze at the fixture tick; rebuild this branch")
    else:
        if "renderer regression seed 12345678" not in log:
            raise ValueError(f"{renderer}: missing regression seed hook; rebuild this branch")
        ticks = [int(value) for value in re.findall(r"network test: tick (\d+) player", log)]
        if not ticks or max(ticks) < 150:
            raise ValueError(f"{case.name}/{renderer}: did not reach stable gameplay")
        positions = re.findall(r"network test: tick 180 player [^\n]*local 0 camera \(([^)]+)\)", log)
        if not positions:
            raise ValueError(f"{renderer}: missing idle camera position")
        camera = positions[-1]
    tick = 30 if case.menu else 180
    before_capture = log.split(f"renderer regression capture tick {tick}", 1)[0]
    if native_bsp and (case.opaque_triangles or case.dynamic_material or case.specular_material
                       or case.water_triangles or case.bsp_fixture):
        sealed = re.findall(r"^Metal BSP sealed resources: preload=(\d+) live=(\d+) misses=(\d+) at capture$",
                            before_capture, re.M)
        if len(sealed) != 1 or not int(sealed[0][0]) or sealed[0][0] != sealed[0][1] or sealed[0][2] != "0":
            raise ValueError(f"{case.name}/{renderer}: expected all native textures to be prepared at BSP load "
                             f"(see {folder / 'run.log'})")
    if native_bsp and case.bsp_fixture == "fog-screen":
        material = re.findall(
            r"^Metal BSP fog-screen material: native=(\d+)/(\d+) legacy=(\d+)/(\d+) at capture$",
            before_capture, re.M,
        )
        if len(material) != 1 or not int(material[0][0]) or material[0][1:] != ("2", "0", "0"):
            raise ValueError(f"{case.name}/{renderer}: expected native BSP fog masks and both fullscreen "
                             f"passes without fallback (see {folder / 'run.log'})")
    if native_bsp and case.bsp_fixture == "mirror":
        mirrors = re.findall(r"^Metal BSP mirror material: native=(\d+) legacy=(\d+) triangles at capture$",
                             before_capture, re.M)
        if len(mirrors) != 1 or not int(mirrors[0][0]) or mirrors[0][1] != "0":
            raise ValueError(f"{case.name}/{renderer}: expected native mirror material with zero legacy fallback "
                             f"(see {folder / 'run.log'})")
    if native_bsp and case.specular_material:
        coverage = re.findall(r"^Metal BSP specular material: native=(\d+) legacy=(\d+) triangles at capture$",
                              before_capture, re.M)
        if len(coverage) != 1 or not int(coverage[0][0]) or coverage[0][1] != "0":
            raise ValueError(f"{case.name}/{renderer}: expected native specular material with zero legacy fallback "
                             f"(see {folder / 'run.log'})")
    if native_bsp and case.dynamic_material:
        coverage = re.findall(
            r"^Metal BSP dynamic diffuse material: native=(\d+) legacy=(\d+) triangles at capture$",
            before_capture, re.M,
        )
        if len(coverage) != 1 or not int(coverage[0][0]) or (case.world_lighting and coverage[0][1] != "0"):
            raise ValueError(f"{case.name}/{renderer}: expected native dynamic diffuse material draws "
                             f"(see {folder / 'run.log'})")
        if case.world_lighting:
            shared = re.findall(
                r"^Metal BSP world lighting: (\d+) dynamic triangles overlap (\d+) paired material surfaces$",
                before_capture, re.M,
            )
            if len(shared) != 1 or shared[0][0] != coverage[0][0] or not int(shared[0][1]):
                raise ValueError(f"{case.name}/{renderer}: expected every native dynamic diffuse draw to hit "
                                 f"surfaces with native baked and albedo passes (see {folder / 'run.log'})")
    if native_bsp and case.water_triangles:
        water = re.findall(r"^Metal BSP water material: native=(\d+) legacy=(\d+) triangles at capture$",
                           before_capture, re.M)
        if water != [(str(case.water_triangles), "0")]:
            raise ValueError(f"{case.name}/{renderer}: expected {case.water_triangles} native water triangles "
                             f"and zero legacy water triangles "
                             f"(see {folder / 'run.log'})")
    schedules = re.findall(r"^Metal BSP opaque lighting schedules: (\d+) at capture$", before_capture, re.M)
    if native_bsp and case.opaque_triangles:
        if schedules != ["1"]:
            raise ValueError(f"{case.name}/{renderer}: expected exactly one native opaque lighting schedule "
                             f"(see {folder / 'run.log'})")
    elif any(int(count) for count in schedules):
        raise ValueError(f"{case.name}/{renderer}: unexpected native opaque lighting schedule "
                         f"(see {folder / 'run.log'})")
    if native_bsp and case.opaque_triangles:
        resources = re.findall(
            r"^Metal BSP resources: (\d+) load-prepared materials, (\d+) preload/(\d+) live textures, "
            r"(\d+) resident bytes, (\d+) budget bytes at capture$", before_capture, re.M,
        )
        if len(resources) != 1:
            raise ValueError(f"{case.name}/{renderer}: missing native resource stats (see {folder / 'run.log'})")
        materials, preloaded, live, resident, budget = map(int, resources[0])
        if not (materials > 0 and 0 < preloaded <= live and resident > 0 and 0 < budget <= 32 * 1024 * 1024):
            raise ValueError(f"{case.name}/{renderer}: expected bounded BSP preload and resident resources "
                             f"(see {folder / 'run.log'})")
        opaque_lists = re.findall(r"^Metal BSP opaque lists: baked=(\d+) albedo=(\d+) triangles at capture$",
                                  before_capture, re.M)
        if opaque_lists != [(str(case.opaque_triangles), str(case.opaque_triangles))]:
            raise ValueError(f"{case.name}/{renderer}: expected both passes to submit the complete native "
                             f"visible draw list (see {folder / 'run.log'})")
        fog_lists = re.findall(r"^Metal BSP fog list: (\d+) triangles at capture$", before_capture, re.M)
        if fog_lists != [str(case.opaque_triangles)]:
            raise ValueError(f"{case.name}/{renderer}: expected fog to submit the native visible draw list "
                             f"(see {folder / 'run.log'})")
        opaque = re.findall(r"Metal native opaque: (\d+) triangles at capture", before_capture)
        rows = re.findall(
            r"^Metal native opaque material: surface=(\d+) tag=(.+) lightmap=([^/]+)/(\d+) diffuse=([^/]+)/(\d+)$",
            before_capture, re.M,
        )
        if (not opaque or int(opaque[-1]) != case.opaque_triangles
                or len({row[0] for row in rows}) != len(rows) or len(rows) > materials
                or any(light_mode != "native" or diffuse_mode != "native" or not int(light) or light != diffuse
                       for _, _, light_mode, light, diffuse_mode, diffuse in rows)
                or sum(int(row[3]) for row in rows) != case.opaque_triangles):
            raise ValueError(f"{case.name}/{renderer}: expected all {case.opaque_triangles} triangles to use "
                             f"both native material passes without fallback (see {folder / 'run.log'})")
    if native_bsp and case.name == "gameplay-native-opaque":
        # Stock Blood Gulch reaches both reflection passes on the same 495 triangles.
        for pass_name, count in (("fog", case.opaque_triangles), ("reflection-mask", 495),
                                 ("reflection", 495), ("shadow", 588), ("transparent", 92)):
            coverage = re.findall(rf"^Metal BSP {pass_name} material: native=(\d+) legacy=(\d+) triangles at capture$",
                                  before_capture, re.M)
            if coverage != [(str(count), "0")]:
                raise ValueError(f"{case.name}/{renderer}: expected {count} native {pass_name} material triangles "
                                 f"and zero legacy {pass_name} triangles (see {folder / 'run.log'})")
    if native_bsp and not case.menu:
        for pass_name in ("lightmap", "diffuse", *case.extra_native_passes):
            if case.opaque_triangles and pass_name in ("lightmap", "diffuse"):
                legacy_counts = re.findall(
                    rf"^Metal native BSP: opaque {pass_name} pass \(chunks/triangles\): "
                    r"persistent=\d+/(\d+) streamed=\d+/(\d+) unbuffered=\d+/(\d+) draw-rejected=\d+/(\d+)$",
                    before_capture, re.M,
                )
                if not legacy_counts or any(int(count) for count in legacy_counts[-1]):
                    raise ValueError(f"{case.name}/{renderer}: unexpected legacy {pass_name} submissions "
                                     f"(see {folder / 'run.log'})")
                continue
            coverage = re.findall(
                rf"Metal native BSP: (?:opaque )?{pass_name} pass \(chunks/triangles\): "
                r"persistent=\d+/(\d+) streamed=\d+/(\d+)",
                before_capture,
            )
            if not coverage or not any(int(count) for count in coverage[-1]):
                raise ValueError(f"{case.name}/{renderer}: no native BSP {pass_name} triangles at capture "
                                 f"(see {folder / 'run.log'})")
            if pass_name == case.bsp_fixture:
                fallback = re.findall(
                    rf"Metal native BSP: (?:opaque )?{pass_name} pass \(chunks/triangles\): "
                    r"[^\n]+ unbuffered=\d+/(\d+) draw-rejected=\d+/(\d+)",
                    before_capture,
                )
                if not fallback or any(int(count) for count in fallback[-1]):
                    raise ValueError(f"{case.name}/{renderer}: incomplete native BSP {pass_name} coverage "
                                     f"(see {folder / 'run.log'})")
    captured = re.findall(r"renderer regression capture tick (\d+)", log)
    images = sorted(shots.glob("frame[0-9]*.bmp"))
    if captured != [str(tick)] or len(images) != 1:
        raise ValueError(f"{case.name}/{renderer}: expected one capture at tick {tick}; see {folder / 'run.log'}")
    return images[0], camera


def run_cases(selected, apps, data, output, seconds, *, mean_limit=3.0, fraction_limit=0.03,
              reference_name="OpenGL", candidate_name="Metal", native_bsp=False):
    reports = []
    for case in selected:
        gl, gl_camera = capture(case, reference_name, apps[reference_name], data, output, seconds)
        metal, metal_camera = capture(case, candidate_name, apps[candidate_name], data, output, seconds,
                                      native_bsp=native_bsp)
        if gl_camera != metal_camera:
            raise ValueError(f"{case.name}: mismatched camera positions: {gl_camera} vs {metal_camera}")
        report, difference = compare(read_bmp(gl), read_bmp(metal), mean_limit=mean_limit,
                                     fraction_limit=fraction_limit)
        report.update(case=case.name, reference=str(gl), actual=str(metal), camera=gl_camera,
                      reference_renderer=reference_name, candidate_renderer=candidate_name)
        write_bmp(output / case.name / "difference.bmp", difference)
        (output / case.name / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
        reports.append(report)
        (output / "results.json").write_text(json.dumps(reports, indent=2) + "\n")
        print(f"{case.name}: {'PASS' if report['passed'] else 'FAIL'} "
              f"mean={report['mean_rgb_error_255']:.3f}/255 bad={report['bad_pixel_fraction']:.2%}", flush=True)
    return all(report["passed"] for report in reports)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-root", type=Path, default=DEFAULT_DATA)
    parser.add_argument("--output", type=Path, help="new/empty directory; default a retained temporary directory")
    parser.add_argument("--gl-app", type=Path, help="prebuilt app executable; supply with --metal-app to skip builds")
    parser.add_argument("--metal-app", type=Path)
    parser.add_argument("--native-bsp", action="store_true",
                        help="compare the same prebuilt Metal app with the native BSP path off and on")
    parser.add_argument("--reference-name", choices=("OpenGL", "MetalReference"), default="OpenGL",
                        help="reference label; MetalReference (an older Metal build) requires prebuilt executables")
    parser.add_argument("--seconds", type=int, default=14)
    parser.add_argument("--case", action="append", choices=[case.name for case in (*cases(), *BSP_CASES)])
    parser.add_argument("--mean-limit", type=float, default=3.0)
    parser.add_argument("--fraction-limit", type=float, default=0.03)
    args = parser.parse_args(argv)
    reason = prerequisites(args.data_root)
    if reason:
        print(f"SKIP: {reason}")
        return 77
    if args.native_bsp:
        if not args.metal_app or args.gl_app or args.reference_name != "OpenGL":
            parser.error("--native-bsp requires --metal-app without --gl-app or --reference-name")
    else:
        if bool(args.gl_app) != bool(args.metal_app):
            parser.error("provide both --gl-app and --metal-app, or neither to build both")
        if args.reference_name != "OpenGL" and not args.gl_app:
            parser.error("custom renderer names require --gl-app and --metal-app prebuilt executables")
    if not 10 <= args.seconds <= 120:
        parser.error("--seconds must be 10..120")
    if not 0 <= args.mean_limit <= 255 or not 0 <= args.fraction_limit <= 1:
        parser.error("invalid comparison tolerance")
    output = args.output.resolve() if args.output else Path(tempfile.mkdtemp(prefix="metal-regression-"))
    if output.exists() and any(output.iterdir()):
        parser.error("--output must be empty (never overwrite previous captures)")
    output.mkdir(parents=True, exist_ok=True)
    print(f"Artifacts: {output}", flush=True)
    selected = [case for case in cases() if not args.case or case.name in args.case]
    for case in BSP_CASES:
        if not args.case or case.name not in args.case:
            continue
        if not args.native_bsp:
            parser.error(f"{case.name} requires --native-bsp")
        fixture_map = args.data_root / "maps" / f"{case.map_name}.map"
        if not fixture_map.is_file():
            print(f"SKIP: missing game data: {fixture_map}")
            return 77
        selected.append(case)
    reference_name, candidate_name = args.reference_name, "Metal"
    try:
        if args.native_bsp:
            selected = [case for case in selected if not case.menu and (args.case or case.aa == "off" and not case.lighting)]
            if not selected:
                parser.error("--native-bsp requires a gameplay case")
            reference_name, candidate_name = "MetalLegacyBSP", "MetalNativeBSP"
            app = args.metal_app.resolve()
            apps = {reference_name: app, candidate_name: app}
        else:
            apps = ({reference_name: args.gl_app.resolve(), candidate_name: args.metal_app.resolve()}
                    if args.gl_app else build_pair(output))
        for app in apps.values():
            if not app.is_file() or not os.access(app, os.X_OK):
                raise ValueError(f"missing executable: {app}")
        revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
        (output / "fixture.json").write_text(json.dumps({"revision": revision, "apps": {k: str(v) for k, v in apps.items()},
            "seconds": args.seconds, "aniso": 1, "interpolation": False, "seed": "12345678", "menu_pause_tick": 30,
            "native_bsp": args.native_bsp, "cases": [case.name for case in selected]}, indent=2) + "\n")
        return 0 if run_cases(selected, apps, args.data_root.resolve(), output, args.seconds,
                             mean_limit=args.mean_limit, fraction_limit=args.fraction_limit,
                             reference_name=reference_name, candidate_name=candidate_name,
                             native_bsp=args.native_bsp) else 1
    except (subprocess.SubprocessError, ValueError, OSError) as error:
        print(f"FAIL: {error}; artifacts: {output}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
