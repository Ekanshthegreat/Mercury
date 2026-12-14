"""Collect repeatable mixed-book samples and verify the reported percentiles."""
import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import platform
import subprocess

OPERATIONS = ('rest_buy', 'rest_sell', 'cross_buy', 'cancel_sell', 'market_sell', 'cancel_buy')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(raw, summary, cycles):
    values = {name: [] for name in OPERATIONS}
    with raw.open() as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != ['sample', 'operation', 'latency_ns']:
            raise ValueError('Unexpected raw sample columns')
        for index, row in enumerate(reader):
            name = OPERATIONS[index % 6]
            value = float(row['latency_ns'])
            if int(row['sample']) != index or row['operation'] != name or not math.isfinite(value) or value < 0:
                raise ValueError('Invalid raw sample sequence or duration')
            values[name].append(value)
    rows = list(csv.DictReader(io.StringIO(summary)))
    if len(rows) != 6 or [row['operation'] for row in rows] != list(OPERATIONS):
        raise ValueError('Unexpected summary operations')
    for row in rows:
        samples = sorted(values[row['operation']])
        if len(samples) != cycles or int(row['count']) != cycles:
            raise ValueError('Incomplete operation samples')
        expected = [samples[math.ceil(p * cycles) - 1] for p in (.5, .95, .99)] + [samples[-1]]
        reported = [float(row[key]) for key in ('p50_ns', 'p95_ns', 'p99_ns', 'max_ns')]
        if not all(math.isclose(a, b, rel_tol=1e-5, abs_tol=.001) for a, b in zip(expected, reported)):
            raise ValueError('Summary disagrees with raw samples')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--cycles', type=int, default=20000)
    parser.add_argument('--warmup', type=int, default=1000)
    parser.add_argument('--repeats', type=int, default=3)
    args = parser.parse_args()
    if not (1 <= args.cycles <= 1000000 and 1 <= args.warmup <= 1000000 and 1 <= args.repeats <= 20):
        parser.error('cycles/warmup must be 1–1000000; repeats must be 1–20')
    if args.out.exists():
        parser.error('output directory already exists; choose a new directory')
    root = Path(__file__).resolve().parents[1]
    binary = args.build.resolve() / 'benchmarks/bench_mixed'
    cache = (args.build / 'CMakeCache.txt').read_text()
    keys = ('CMAKE_BUILD_TYPE', 'CMAKE_CXX_COMPILER', 'CMAKE_CXX_FLAGS',
            'MERCURY_ENABLE_SANITIZERS', 'MERCURY_WERROR')
    build = {line.split(':', 1)[0]: line.split('=', 1)[1] for line in cache.splitlines()
             if '=' in line and ':' in line and line.split(':', 1)[0].startswith(keys)}
    manifest = {
        'revision': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip(),
        'working_tree_dirty': bool(subprocess.check_output(['git', 'status', '--porcelain'], cwd=root, text=True)),
        'platform': platform.platform(), 'machine': platform.machine(), 'build': build,
        'compiler': subprocess.check_output([build['CMAKE_CXX_COMPILER'], '--version'], text=True).splitlines()[0],
        'binary_sha256': sha(binary),
        'source_sha256': {name: sha(root / name) for name in (
            'benchmarks/bench_mixed.cpp', 'engine/book/order_book.cpp', 'engine/book/order_book.hpp',
            'engine/core/types.hpp', 'scripts/bench_mixed.py')},
        'cycles': args.cycles, 'warmup_cycles': args.warmup, 'repeats': args.repeats,
        'workload': '1000 deep resting orders; cycles of two resting limits, partial crossing buy, cancel sell remainder, market sell, cancel buy remainder; stable baseline depth',
        'limits': 'Serial in-process timings include clock and result destruction; no network, WAL, allocation counts, paced arrival load or capacity claim. Fixed prices repeat over ten offsets; no broad market realism claim.',
        'runs': [],
    }
    args.out.mkdir(parents=True)
    for index in range(args.repeats):
        raw = args.out / f'run-{index + 1}-samples.csv'
        summary = subprocess.check_output([str(binary), str(raw), str(args.cycles), str(args.warmup)], text=True)
        verify(raw, summary, args.cycles)
        report = args.out / f'run-{index + 1}-summary.csv'
        report.write_text(summary)
        manifest['runs'].append({'samples': raw.name, 'samples_sha256': sha(raw),
                                 'summary': report.name, 'summary_sha256': sha(report)})
    (args.out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(args.out)


if __name__ == '__main__':
    main()
