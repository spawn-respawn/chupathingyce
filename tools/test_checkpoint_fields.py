import pytest

from tools.checkpoint_fields import fields, projection

ROW = '''
         0 | struct sample
         0 |   struct datum_header header
         0 |     short identifier
         2 |   byte pad3
         4 |   int32_t[2] indices
        12 |   real value
           | [sizeof=16, align=4]
'''


def test_projection_skips_generation_and_padding():
    row = fields(ROW, 'sample')
    assert row == (16, [('indices', 8), ('value', 4)], ['pad3'], [])
    assert projection('sample', row).split(' \\\n') == [
        '#define SAMPLE_FIELDS(F, T)', '\tF(T, indices)', '\tF(T, value)',
    ]


@pytest.mark.parametrize('decl', ['struct sample *next', 'void *pad3', 'union opaque state'])
def test_unknown_members_block_emission(decl):
    row = fields(ROW.replace('real value', decl), 'sample')
    with pytest.raises(ValueError, match='custom encoding'):
        projection('sample', row)


@pytest.mark.parametrize('bad', ['0 |   real value', '12:0-1 |   int32_t flags', '14 |   real value'])
def test_invalid_layout_fails_closed(bad):
    with pytest.raises(ValueError):
        fields(ROW.replace('12 |   real value', bad), 'sample')
