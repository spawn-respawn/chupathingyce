"""Compare optimized engine APIs on native Apple silicon; run from the repo root."""
import argparse
import collections
import os
import re
import statistics
import subprocess
from pathlib import Path

OUT = Path('build/engine/bench').resolve()
SRC = Path('tools/tests/blood')
CC = ['clang', '-target', 'arm64-apple-macos15.0', '-O2', '-ffp-contract=off', '-Iengine']


def run(*args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs)


def instructions(exe):
    counts = collections.Counter()
    name = ''
    for line in run('otool', '-tv', exe).splitlines():
        if line.endswith(':'):
            name = line[:-1].removeprefix('_')
        elif re.match(r'^[0-9a-f]{16}\s', line):
            counts[name] += 1
    return counts


def build(backend):
    exe = OUT / backend
    flags = ['-DCHUPA_BLOOD_MATH', '-DCHUPA_BLOOD_ANIMATION'] if backend == 'blood' else []
    libs = ['build/engine/libchupa_blood.a'] if flags else []
    run(*CC, *flags, '-Wl,-dead_strip', SRC / 'benchmark.c', 'engine/math/convex_clip.c',
        'engine/animation/quaternion_blend.c', *libs, '-o', exe)
    stripped = exe.with_suffix('.stripped')
    run('strip', '-o', stripped, exe)
    print(backend, 'stripped bytes:', stripped.stat().st_size)
    counts = instructions(exe)
    for name in sorted(counts):
        if name.startswith('chupa_'):
            print(name, 'instructions:', counts[name])
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runs', type=int, default=5, choices=range(1, 32))
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(['ninja', 'build/engine/libchupa_blood.a'], check=True)
    interposer = OUT / 'allocations.dylib'
    run(*CC, '-dynamiclib', SRC / 'allocations.c', '-o', interposer)
    backends = ['c', 'blood']
    counts = {b: build(b) for b in backends}
    times = collections.defaultdict(list)
    allocations = {}
    for iteration in range(args.runs + 1):
        env = os.environ.copy()
        if not iteration:
            env['DYLD_INSERT_LIBRARIES'] = str(interposer)
        for backend in backends:
            for line in run(OUT / backend, env=env).splitlines():
                label, ns, calls = line.split()
                key = backend, label
                if iteration:
                    times[key].append(float(ns))
                else:
                    allocations[key] = int(calls)
        backends.reverse()
    print('operation                 C_ns Blood_ns ratio C_Mops/s Blood_Mops/s C_ins Blood_ins C_alloc Blood_alloc')
    for backend, label in allocations:
        if backend != 'c':
            continue
        c, blood = (statistics.median(times[b, label]) for b in ('c', 'blood'))
        print(f'{label:24} {c:6.2f} {blood:7.2f} {blood/c:5.2f} {1000/c:8.1f} {1000/blood:12.1f}',
              counts['c'][label], counts['blood'][label], allocations['c', label], allocations['blood', label])


if __name__ == '__main__':
    main()
