"""Check which engine and game sources bypass the generated Halo ABI tree."""
from io import StringIO
from pathlib import Path
from types import SimpleNamespace

import pytest

from tools.lp64_build import DIRECT_GAME_FILES, Lp64Build, Lp64Host, rewritten_inputs
from tools.lp64_rewrite import read, rewrite
from tools.ninja_syntax import Writer
from tools.source_layout import ENGINE_ROOT, engine_sources


def test_native_engine_in_lp64_graph():
    stream = StringIO()
    build = Lp64Build(Writer(stream, width=512), SimpleNamespace(build_dir=Path('build')), 'fixture', 'clang')
    host = Lp64Host('fixture', ['--target=aarch64-linux-gnu'], [], [])
    units = build.units(host, [])
    native = {u.source: u for u in units if u.source.is_relative_to(ENGINE_ROOT)}
    assert set(native) == set(engine_sources())
    assert not any(path.is_relative_to(ENGINE_ROOT) for path in rewritten_inputs())
    for unit in native.values():
        assert unit.native
        assert '--target=aarch64-linux-gnu' in unit.cflags
        assert '-ffp-contract=off' in unit.cflags
        assert '-Iengine' in unit.cflags
        assert not any(flag in unit.cflags for flag in ('-include', '-fshort-wchar', 'HALO_64BIT', 'lp64/'))

    # Check the emitted edges too: no waiting on the mirror or forced headers,
    # but keep the target sysroot dependency and the original object names.
    build.objects(host, [], Path('obj'), implicit_inputs=[Path('sysroot.stamp')])
    graph = stream.getvalue()
    for source in native:
        edge = f'build obj/{source.with_suffix(".o")}: fixture_cc {source} | sysroot.stamp\n'
        assert edge in graph
    assert f'{build.lp64_dir}/engine/' not in graph
    assert '--tags engine' not in graph and '--inlines engine' not in graph
    legacy = next(u for u in units if u.source == build.lp64_dir / 'source/memory/memory_pool.c')
    assert '-Iengine' in legacy.cflags and '-idirafter engine' not in legacy.cflags
    assert '-DHALO_64BIT' in legacy.cflags


def test_direct_datum_in_lp64_graph(tmp_path):
    stream = StringIO()
    sln = SimpleNamespace(build_dir=tmp_path)
    header = Path('source/memory/data.h')
    source = header.with_suffix('.c')
    mirror = tmp_path / 'fixture/legacy-lp64'
    stale = mirror / header
    stale.parent.mkdir(parents=True)
    stale.write_text(f'#line 1 "{header.as_posix()}"\n#error stale header\n')
    build = Lp64Build(Writer(stream, width=512), sln, 'fixture', 'clang')
    assert not stale.exists()
    assert {source, header} <= DIRECT_GAME_FILES
    assert DIRECT_GAME_FILES.isdisjoint(rewritten_inputs())
    for path in DIRECT_GAME_FILES:
        original = read(path)
        assert rewrite(original) == original, path
        assert build.lp64(path) == path

    host = Lp64Host('fixture', ['--target=x86_64-linux-gnu'], [], [])
    datum = next(u for u in build.units(host, []) if u.source == source)
    assert not datum.native and '-DHALO_64BIT' in datum.cflags
    for directory in ('source', 'source/memory'):
        flags = datum.cflags.split()
        assert flags.index(f'-I{mirror}/{directory}') < flags.index(f'-I{directory}')
        assert f'-idirafter {directory} ' not in datum.cflags
    build.objects(host, [], Path('obj'))
    graph = stream.getvalue()
    assert 'build obj/source/memory/data.o: fixture_cc source/memory/data.c |' in graph
    assert str(mirror / source) not in graph and str(stale) not in graph

    stale.write_text('not a generated file')
    with pytest.raises(ValueError, match='shadows direct game source'):
        Lp64Build(Writer(StringIO()), sln, 'fixture', 'clang')
    assert stale.read_text() == 'not a generated file'
