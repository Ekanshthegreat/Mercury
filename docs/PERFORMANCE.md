# Measuring the gateway

Build Release first. Run a new output directory for each measurement:

```sh
python3 scripts/bench_gateway.py --build build --clients 1 --pairs 1000 --out results/tcp-1
python3 scripts/bench_gateway.py --build build --clients 4 --pairs 1000 --out results/tcp-4
```

Each client warms up with 100 submit/cancel pairs, then waits at a barrier.
Measured clients submit non-crossing one-share limits and cancel them, with one
request in flight per client. Both ends enable TCP_NODELAY. This is a small,
stable-size book workload; it does not exercise a deep matching sweep.

The files are:

- `samples.csv`: client, pair, operation and round-trip nanoseconds.
- `summary.csv`: sample count, mean and nearest-rank p50/p95/p99 per operation.
- `manifest.json`: machine, Python, revision, dirty-tree flag, build type, binary
  hash for a launched server, client count, warmup and measured throughput.

An externally supplied `--port` attaches to an existing loopback gateway. That
server's binary/version is not verified by the benchmark. No orders other than
the benchmark's own should be submitted to that instance during measurement.

Round-trip time includes Python framing/parsing, loopback TCP, scheduling, the
server event loop and book mutation. Throughput includes the submit/cancel loop
and client processing. Neither number is pure matching-engine latency. This is
closed-loop load; it does not model an independent arrival process or correct
for coordinated omission. Repeat runs and inspect tails before comparing builds.
There are no timing thresholds in CI.

## Linux profiling

Build with symbols and frame pointers:

```sh
cmake -S . -B build-profile -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS=-fno-omit-frame-pointer
cmake --build build-profile --parallel 4
perf record -F 199 -g -o perf.data -- ./build-profile/mercury_gateway --port 9090
```

In another terminal:

```sh
python3 scripts/bench_gateway.py --build build-profile --port 9090 --clients 4 --pairs 10000 --out results/profile-load
```

Stop the server with Ctrl-C, then inspect `perf report --stdio -i perf.data`.
Start with framing/parsing, allocation, `poll`/socket calls and the order-book
lookup/matching functions. A flame graph can be generated from `perf script`
with the standard FlameGraph tools. Access to perf events depends on the Linux
host's configuration. These commands have not been run on the development Mac;
no Linux profile is claimed by the committed local measurements.

For an in-process baseline, run `./build/benchmarks/bench_submit_latency`.
Its submit/cancel timings include clock sampling and its original workload;
compare like workloads rather than subtracting independent benchmark numbers.

## Saved local run

[One-client samples](../examples/gateway-benchmark/one-client/) and
[four-client samples](../examples/gateway-benchmark/four-clients/) were collected
on the development Mac (arm64, Release), from the revision in each manifest.
Each client measured 1,000 pairs after 100 warmup pairs.

| Clients | Requests/s | Submit p50 / p99, µs | Cancel p50 / p99, µs |
| ---: | ---: | ---: | ---: |
| 1 | 38,803 | 21.46 / 43.54 | 20.92 / 40.00 |
| 4 | 59,721 | 61.21 / 150.96 | 61.17 / 147.04 |

These are individual short runs, not a capacity limit or before/after speedup.
Higher concurrency increases throughput and latency here. The raw samples and
manifest are retained so the summary can be recomputed.

## Durable command path

```sh
python3 scripts/bench_gateway.py --build build --durable --clients 1 --pairs 100 --out results/tcp-durable
```

This includes a per-command journal fsync and saves `gateway.wal` alongside the
samples. The manifest records `durable_journal`. Use smaller runs within the
64 MiB journal limit; oversized configured workloads are rejected up front.
The original saved measurements used the volatile path, so they are not latency
claims for journaled execution. Compare runs with the same durability mode.

## Bootstrap calculations

`bootstrap_cvar95` allocates its population, sample and estimate buffers once.
Each draw overwrites and sorts the sample in place, then calculates the tail
mean. It avoids a sample-vector copy and the unrelated mean/standard-error work
inside each draw. Sorting still costs O(n log n) per draw. The experiment tests
compare the intervals with a separate full-sort reference, including fractional
tail boundaries, repeated values and negative costs.

## Mixed matching baseline

```sh
python3 scripts/bench_mixed.py --build build --out results/mixed
```

Each cycle adds a bid and ask, partially fills the ask with a crossing limit,
cancels its remainder, partially fills the bid with a market order, then cancels
the bid remainder. A baseline of 1,000 deeper orders remains unchanged. Ten
price offsets repeat. Fill quantities and final book invariants are checked.
This is a controlled matching workload, not a historical market replay.

The command tape and sample vector are allocated before timing; warmup runs
precede measurement. Per-command timings include clock overhead and result
destruction, but exclude CSV serialization and verification. The collector saves
raw samples, nearest-rank p50/p95/p99/max summaries, source and binary hashes,
compiler/build details and repeat runs. It recomputes summaries from the samples.

[Initial runs](../examples/engineering-baseline/mixed-dec14/README.md) use
2,000 measured cycles per process and three processes. These short timings are
strongly quantized by the local clock. They establish a reproducible workload,
not an optimization result, service throughput or a latency guarantee.
Allocation counts, larger matching sweeps and independently paced network load
remain separate measurements.

## Allocation probe

Run `./build/benchmarks/bench_allocations`. Setup, invariant checks and CSV
formatting are outside counting. The measured operation includes constructing
and destroying its return value. Output counts ordinary C++ new/new[] calls and
requested bytes, not direct malloc, over-aligned new, live memory or timing.
Counts depend on the standard library and build.

The first AppleClang/libc++ Release run observed 3 calls for resting insertion,
1 for a partial market fill and 5 for a ten-level sweep. Cancel/reduce made no
counted calls in these cases. See the saved baseline under
`examples/engineering-baseline/allocations-dec14/`. Trade-result vectors must
be included in a future claim of allocation-free matching.

## ITCH read boundaries

Run `./build/benchmarks/bench_itch` in a Release build. Each row times one
in-memory pass over 32,768 synthetic add/cancel/delete sequences. Only the
chunk size changes. Each width gets a warm-up and eight measured passes
with rotating start order. Compare median elapsed nanoseconds per width.

The timed loop decodes messages and accumulates order IDs, share totals and
delete counts. A mismatch or incomplete frame fails the run. Input generation,
network I/O, matching and CSV output are outside the measurement.

## Resting order storage

`OrderBook book;` uses a list at each level. `OrderBook book(1024);`
preallocates 1,024 shared slots across both sides. When full, a non-crossing
GTC is rejected. A crossing order can fill or reuse a slot freed by matching.
Moving a book transfers its pool. Price levels, the ID index and trade reports
still use the heap.

Run `build/benchmarks/bench_fifo` in Release. Each CSV row measures 100,000
cancel-and-append pairs on a single 1,024-order bid level. The benchmark
alternates which backend runs first, then checks every remaining order by
sweeping the level outside the timer. Divide elapsed_ns by pairs and compare
medians across the 12 batches per backend. This measures steady-state churn,
not single-order tail latency. Use `bench_allocations` separately to inspect
ordinary new calls, including any index resizing in its three-order fixture.
