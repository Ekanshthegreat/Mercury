# Build and run Mercury

You need a C++20 compiler, CMake 3.21 or newer, and Python 3.10 or newer. The core build uses the standard library and system socket APIs on Linux or macOS.

## Build and test

```sh
git clone https://github.com/Ekanshthegreat/Mercury.git
cd Mercury
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMERCURY_WERROR=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

## Open a durable gateway

```sh
./build/mercury_gateway --port 9090 --journal gateway.wal
```

In another terminal, submit a resting order, inspect the top of book, and cancel the order:

```sh
python3 scripts/gateway_client.py --port 9090 "LIMIT BUY 99 10 GTC" "TOP" "CANCEL 1"
```

The journal records accepted commands before they mutate the book. Recovery rebuilds state and clears orders left behind by disconnected clients. Read the [gateway guide](GATEWAY.md) before depending on acknowledgement or recovery semantics.

## Run a repeatable experiment

```sh
./build/mercury_experiment stress --workers 4 --out results/demo
python3 scripts/report.py results/demo
```

Open `results/demo/report.html`. The interactive timeline shows fills for one exported seed. The aggregate charts summarize the evaluation runs. Keep these two scales separate when interpreting results.

## Measure the path you changed

```sh
./build/benchmarks/bench_submit_latency
python3 scripts/bench_gateway.py --build build --clients 4 --pairs 1000 --out results/gateway
```

The first command measures an in-process workload. The second includes Python, TCP and OS scheduling. See [Performance](PERFORMANCE.md) for raw samples and limitations.
