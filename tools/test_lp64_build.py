"""LP64 builds use the checked-in sources for both game and engine units."""
from io import StringIO
from pathlib import Path
from types import SimpleNamespace

from tools.lp64_build import Lp64Build, Lp64Host
from tools.ninja_syntax import Writer
from tools.source_layout import ENGINE_ROOT, engine_sources


def test_native_engine_in_lp64_graph():
    stream = StringIO()
    build = Lp64Build(Writer(stream, width=512), SimpleNamespace(build_dir=Path('build')), 'fixture', 'clang')
    host = Lp64Host('fixture', ['--target=aarch64-linux-gnu'], [], [])
    units = build.units(host, [])
    native = {u.source: u for u in units if u.source.is_relative_to(ENGINE_ROOT)}
    assert set(native) == set(engine_sources())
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
    assert 'lp64.stamp' not in graph and 'legacy-lp64' not in graph
    assert 'lp64_rewrite' not in graph
    assert all(u.source.is_file() for u in units)
    assert 'build obj/source/memory/data.o: fixture_cc source/memory/data.c |' in graph
    assert '--tags engine' not in graph and '--inlines engine' not in graph
    legacy = next(u for u in units if u.source == Path('source/memory/memory_pool.c'))
    assert '-Iengine' in legacy.cflags and '-idirafter engine' not in legacy.cflags
    assert '-DHALO_64BIT' in legacy.cflags
