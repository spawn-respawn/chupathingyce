"""Audit effect/widget checkpoint rows using Clang and the real Chupa target flags."""
import argparse
import re
import shlex
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT / 'docs/checkpoint-fields.md'
WIDGETS = 'gameplay/objects/widgets/'
PROVIDERS = {
    'effects/particles': ('particle_datum',),
    'effects/contrails': ('contrail_datum', 'contrail_point_datum'),
    'effects/particle_systems': ('particle_system_datum', 'ps_particle_datum'),
    'effects/decals': ('decal_datum',),
    WIDGETS + 'flags': ('flag_datum_prefix',),
    WIDGETS + 'antenna': ('antenna_datum',),
    WIDGETS + 'glow': ('glow_datum', 'glow_particle'),
}
# Only known fixed-size, pointer-free value types. Never infer the width of a
# member from its successor: that would capture compiler padding.
WIDTH = {'char': 1, 'byte': 1, 'boolean': 1, 'short': 2, 'word': 2,
         'int32_t': 4, 'uint32_t': 4, 'real': 4, 'pixel32': 4,
         'struct location': 8, 'union real_vector3d': 12, 'union real_point3d': 12,
         'union real_rgb_color': 12, 'union real_argb_color': 16}


def layout(provider):
    obj = f'build/macos/obj/chupa/games/halo/{provider}.o'
    command = subprocess.check_output(['ninja', '-t', 'commands', '-s', obj], cwd=ROOT, text=True)
    flags = shlex.split(command)
    # Strip output and dependency options; audit must not change Ninja objects.
    args = []
    it = iter(flags)
    for arg in it:
        if arg in ('-o', '-MF', '-MT', '-MQ'):
            next(it)
        elif arg not in ('-c', '-MMD', '-MD', '-MP'):
            args.append(arg)
    args += ['-fsyntax-only', '-Xclang', '-fdump-record-layouts-complete']
    return subprocess.check_output(args, cwd=ROOT, text=True)


def fields(dump, name):
    blocks = re.findall(rf'^\s*0 \| struct {re.escape(name)}\n(.*?)\[sizeof=(\d+),', dump, re.M | re.S)
    if len(blocks) != 1:
        raise ValueError(f'{name}: expected exactly one complete layout')
    body, size = blocks[0]
    members, omitted, custom = [], [], []
    end = 0
    for line in body.splitlines():
        if '|' not in line:
            continue
        offset, description = line.split('|', 1)
        if description.startswith('     ') or not description.strip():
            continue
        field = re.fullmatch(r'   (.+?)(?:\s+|(?<=\*))([a-zA-Z_]\w*)', description)
        if not field or not offset.strip().isdigit():
            raise ValueError(f'{name}: unsupported field {line}')
        kind, member = field.groups()
        start = int(offset)
        if not end:
            if start or (kind, member) not in {('short', 'identifier'), ('struct datum_header', 'header')}:
                raise ValueError(f'{name}: expected generation at offset zero')
            end = 2
            continue
        if start < end:
            raise ValueError(f'{name}: overlapping field {member}')
        base, _, count = kind.partition('[')
        if base not in WIDTH or (count and not re.fullmatch(r'\d+\]', count)):
            custom.append(f'{member}: {kind}')
            end = start + 1
            continue
        width = WIDTH[base] * (int(count[:-1]) if count else 1)
        end = start + width
        if re.fullmatch(r'pad[\da-fA-F]*|unused(?:_\w+)?', member):
            omitted.append(member)
        else:
            members.append((member, width))
    if not members or end > int(size):
        raise ValueError(f'{name}: unexpected row layout')
    return int(size), members, omitted, custom


def projection(name, row):
    _, members, _, custom = row
    if custom:
        raise ValueError(f'{name}: custom encoding required for {", ".join(custom)}')
    lines = [f'#define {name.upper()}_FIELDS(F, T)']
    lines.extend(f'\tF(T, {member})' for member, _ in members)
    return ' \\\n'.join(lines)


def audit():
    lines = ['# Checkpoint field audit', '',
             'After `ninja build/chupa`, run `python3 tools/checkpoint_fields.py --check` on macOS. Use `--write` to refresh or `--emit NAME` for a candidate field table. No generated source is used by the build.', '',
             'Clang layout of the converted providers, including private rows. Candidates exclude the two-byte generation, explicit padding and unused fields. Counts do not include custom fields. These scalar candidates are not the final wire widths. The registered codecs also project reviewed nested fields and link handles; see [the migration ledger](native-state-migration.md#retiring-the-save-image).', '',
             '| Row | Native bytes | Candidate bytes | Omitted | Requires custom review |',
             '| --- | ---: | ---: | --- | --- |']
    details = []
    for provider, names in PROVIDERS.items():
        dump = layout(provider)
        for name in names:
            size, members, omitted, custom = fields(dump, name)
            total = sum(width for _, width in members)
            lines.append(f'| `{name}` | {size} | {total} | {", ".join(omitted) or "—"} | {", ".join(custom) or "—"} |')
            details.append(f'- `{name}`: ' + ', '.join(f'{key} ({width})' for key, width in members))
    return '\n'.join([*lines, '', '## Candidate members in declaration order (bytes)', '', *details, ''])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--emit', choices=[name for names in PROVIDERS.values() for name in names])
    mode.add_argument('--write', action='store_true')
    mode.add_argument('--check', action='store_true')
    args = parser.parse_args()
    if args.emit:
        provider = next(p for p, names in PROVIDERS.items() if args.emit in names)
        try:
            print(projection(args.emit, fields(layout(provider), args.emit)))
        except ValueError as error:
            sys.exit(str(error))
        return
    result = audit()
    if args.write:
        REPORT.write_text(result)
    elif args.check:
        if result != REPORT.read_text():
            sys.exit('Checkpoint layouts changed; review --write output')
    else:
        print(result, end='')


if __name__ == '__main__':
    main()
