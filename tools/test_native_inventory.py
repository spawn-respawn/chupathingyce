from pathlib import Path

from tools.native_inventory import report, scan


def test_inventory_lexing():
    source = ('/* XPTR\n xbox_address */ "XBOX_POINTER" // xbox_pointer\\\n'
              'HALO_64BIT\nXPTR(int) x; xbox_\\\npointer(x); POINTER_BITS(x);\n'
              'game_state_malloc_extra(); game_state_malloc(4);')
    assert list(scan(source)) == [
        (4, 'Guest fields', 'XPTR'), (4, 'Translation', 'xbox_pointer'),
        (5, 'Pointer bits', 'POINTER_BITS'), (6, 'Plain state', 'game_state_malloc'),
    ]


def test_inventory_groups_and_order():
    hits = [(Path('games/halo/effects/a.c'), 1, 'Legacy pools', 'game_state_data_new'),
            (Path('port/linux/src/b.c'), 2, 'Window', 'XBOX_ADDRESS_SPACE_BASE')]
    assert report(hits) == report(reversed(hits))
    assert '| games/halo/effects |' in report(hits)
    assert '| **Total** | 0 | 0 | 0 | 1 | 0 | 1 | 0 | 0 |' in report(hits)
