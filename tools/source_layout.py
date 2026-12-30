"""Source ownership shared by the Halo ports and the standalone engine build."""

from pathlib import Path

ENGINE_ROOT = Path("engine")
HALO_ROOT = Path("source")
LEGACY_ROOT = Path("source")
HALO_COMPAT_ROOT = HALO_ROOT / "compatibility"
HALO_ARK_ROOT = HALO_COMPAT_ROOT / "ark"
HALO_SCHEMA_ROOT = HALO_ROOT / "tags/schema"
HALO_VALIDATION_ROOT = HALO_ROOT / "tags/validation"
# Selected explicitly by the Metal game and standalone Metal probe builds.
HALO_NATIVE_BSP_MESH = HALO_ROOT / "structures/native_bsp_mesh.c"
NATIVE_HALO_ROOTS = (
    HALO_COMPAT_ROOT, HALO_SCHEMA_ROOT, HALO_VALIDATION_ROOT, HALO_ROOT / "campaign/coop",
    HALO_ROOT / "compatibility/stubbs", HALO_ROOT / "features/forge",
    HALO_ROOT / "features/mods", HALO_ROOT / "maps/sharing",
    HALO_ROOT / "multiplayer/native", HALO_ROOT / "ui/native",
)
SDL_HOST_ROOT = ENGINE_ROOT / "platform"
# Host C11 units are selected explicitly by their consumers, never by a
# recursive guest build or the MSVC semantics scanner.
HALO_HOST_ROOTS = tuple(HALO_ROOT / name for name in ("state", "assets/media", "main/preview", "native"))


def halo_source_roots(legacy_root=LEGACY_ROOT):
    # In the restored single-tree layout LEGACY_ROOT and HALO_ROOT are both
    # ``source``; keep one copy so generated object paths are unique.
    return tuple(dict.fromkeys((Path(legacy_root), ENGINE_ROOT, HALO_ROOT)))


def engine_sources():
    return sorted(path for path in ENGINE_ROOT.rglob("*.c") if not path.is_relative_to(SDL_HOST_ROOT))


def halo_port_game_sources(port_game_root):
    """Native Halo adapters, preserving the original port filename order."""
    roots = (Path(port_game_root), *NATIVE_HALO_ROOTS)
    return sorted((path for root in roots for path in root.glob("*.c")), key=lambda path: path.name)


# Shared Halo source directories relocated from the original Xbox tree.
HALO_LEGACY_DIRS = {
    "gameplay/devices": "devices", "gameplay/items": "items", "gameplay/units": "units",
    "gameplay/objects": "objects", "gameplay": "game",
    "effects": "effects", "sound": "sound",
    "camera": "camera", "models": "models",
    "main": "main", "physics": "physics", "render": "render", "structures": "structures",
    "ui": "interface", "multiplayer/networking": "networking",
    "multiplayer/bungie_net": "bungie_net", "multiplayer/saved films": "saved films",
    "multiplayer": "game", "maps/scenario": "scenario", "campaign/hs": "hs",
    "campaign/cutscene": "cutscene", "campaign/saved games": "saved games",
    "assets/cache": "cache", "assets/bitmaps": "bitmaps",
}


def _halo_link_order(path):
    # Preserve the legacy unit order for the matching 32-bit builds. These
    # paths are sort keys only, not aliases on disk.
    if path.parent in (ENGINE_ROOT / "ai", ENGINE_ROOT / "navigation"):
        return (LEGACY_ROOT / "engine_ai" / path.name).as_posix()
    if path.is_relative_to(HALO_ROOT / "features"):
        return (LEGACY_ROOT / path.relative_to(HALO_ROOT)).as_posix()
    if path.is_relative_to(HALO_ROOT / "campaign/ai"):
        return (LEGACY_ROOT / path.relative_to(HALO_ROOT / "campaign")).as_posix()
    if path.is_relative_to(HALO_ROOT / "tags"):
        return (LEGACY_ROOT / "tag_files" / path.name).as_posix()
    if path == HALO_ROOT / "maps/bsp3d.c":
        return (LEGACY_ROOT / "physics/bsp3d.c").as_posix()
    for current, legacy in HALO_LEGACY_DIRS.items():
        root = HALO_ROOT / current
        if path.is_relative_to(root):
            return (LEGACY_ROOT / legacy / path.relative_to(root)).as_posix()
    return path.as_posix()


def halo_sources(legacy_root=LEGACY_ROOT, *, checkout=Path("."), excluded=()):
    """Checkout-relative compilation units, in Halo's link order."""
    excluded = {HALO_NATIVE_BSP_MESH.as_posix(), *excluded}
    paths = (
        path.relative_to(checkout)
        for root in halo_source_roots(legacy_root)
        for path in (checkout / root).rglob("*.c")
        if not any(path.relative_to(checkout).is_relative_to(native_root)
                   for native_root in (*NATIVE_HALO_ROOTS, *HALO_HOST_ROOTS, SDL_HOST_ROOT))
    )
    return sorted((path for path in paths if path.as_posix() not in excluded), key=_halo_link_order)


def halo_semantics_inputs(checkout=Path("."), *, roots=halo_source_roots()):
    return sorted(path.relative_to(checkout) for root in roots
                  for path in (checkout / root).rglob("*")
                  if path.suffix in (".c", ".h", ".inl") and path.is_file()
                  and not any(path.relative_to(checkout).is_relative_to(skip)
                              for skip in (HALO_ARK_ROOT, *HALO_HOST_ROOTS)))


def halo_semantics_scan(*flags, roots=halo_source_roots()):
    scan = " ".join(f"{flag} {root}" for flag in flags for root in roots)
    return scan + "".join(f" --exclude-root {root}" for root in (HALO_ARK_ROOT, *HALO_HOST_ROOTS))
