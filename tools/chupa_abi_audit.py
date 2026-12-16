"""Count direct symbol consumers in a built, single-architecture macOS shell.

This is link-input evidence, not runtime coverage. Inlined address conversions,
indirect calls, archives and struct layout assumptions are not counted.
"""
import argparse
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SYMBOLS = ('tag_get', 'xbox_address_out_of_range', 'object_iterator_next',
           'equipment_read', 'chupa_equipment_for_datum',
           'chupa_object_info', 'chupa_equipment_info', 'chupa_device_info',
           'machine_read', 'chupa_machine_for_datum',
           'chupa_bitmap_info', 'chupa_sample_info', 'chupa_rig_info', 'chupa_clip_read', 'chupa_bsp_read')


def consumers():
    query = subprocess.check_output(['ninja', '-t', 'query', 'build/chupa'], cwd=ROOT, text=True)
    objects = sorted({line.strip() for line in query.splitlines() if line.strip().endswith('.o')})
    if not objects:
        raise SystemExit('Expected direct .o inputs. Build a single-architecture macOS shell first.')
    result = {symbol: set() for symbol in SYMBOLS}
    for start in range(0, len(objects), 100):
        batch = objects[start:start+100]
        output = subprocess.check_output(['nm', '-u', *batch], cwd=ROOT, text=True)
        current = batch[0] if len(batch) == 1 else None
        for line in output.splitlines():
            if line.endswith('.o:'):
                current = line[:-1]
            symbol = line.strip().removeprefix('_')
            if symbol in result:
                if current not in batch:
                    raise SystemExit('Unexpected nm output; expected macOS object headers.')
                result[symbol].add(current)
    return len(objects), result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--list', choices=SYMBOLS, help='show the object paths for one symbol')
    args = parser.parse_args()
    total, result = consumers()
    print(f'build/chupa: {total} direct object inputs; counts overlap')
    for symbol, paths in result.items():
        if args.list and args.list != symbol:
            continue
        print(f'{symbol}: {len(paths)}')
        if args.list:
            for path in sorted(paths):
                print(f'  {path}')


if __name__ == '__main__':
    main()
