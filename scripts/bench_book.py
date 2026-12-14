"""Archive the existing in-process benchmark, with build identity and repeat runs."""
import argparse
import hashlib
import json
import platform
from pathlib import Path
import subprocess
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--repeats', type=int, default=3)
    args = parser.parse_args()
    if not 1 <= args.repeats <= 20:
        parser.error('repeats must be between 1 and 20')
    binary = args.build.resolve() / 'benchmarks/bench_submit_latency'
    if args.out.exists():
        parser.error('output directory already exists; choose a new directory')
    args.out.mkdir(parents=True)
    cache = (args.build / 'CMakeCache.txt').read_text()
    keys = ('CMAKE_BUILD_TYPE', 'CMAKE_CXX_COMPILER', 'CMAKE_CXX_FLAGS',
            'CMAKE_EXE_LINKER_FLAGS', 'MERCURY_ENABLE_SANITIZERS', 'MERCURY_WERROR')
    build = {line.split(':', 1)[0]: line.split('=', 1)[1] for line in cache.splitlines()
             if '=' in line and ':' in line and line.split(':', 1)[0].startswith(keys)}
    root = Path(__file__).resolve().parents[1]
    manifest = {
        'implementation_revision': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip(),
        'working_tree_dirty': bool(subprocess.check_output(['git', 'status', '--porcelain'], cwd=root, text=True)),
        'platform': platform.platform(), 'machine': platform.machine(),
        'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
        'build': build, 'repeats': args.repeats,
        'workload': 'Existing bench_submit_latency: 200000 noncrossing submit/cancel pairs at each initial depth 1000, 10000, 100000; fixed seed 20241011',
        'limits': 'In-process closed-loop microbenchmark; clock and quantity RNG included; no explicit warmup, network, matching sweeps or journal; aggregate output only, no raw latency samples',
        'runs': [],
    }
    for index in range(args.repeats):
        started = time.perf_counter()
        output = subprocess.check_output([str(binary)], text=True)
        elapsed = time.perf_counter() - started
        lines = output.strip().splitlines()
        if len(lines) != 18 or any(len(line.split(',')) != 5 for line in lines):
            raise RuntimeError('Unexpected book benchmark output')
        name = f'run-{index + 1}.csv'
        (args.out / name).write_text(output)
        manifest['runs'].append({'file': name, 'elapsed_seconds': elapsed})
    (args.out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(args.out)


if __name__ == '__main__':
    main()
