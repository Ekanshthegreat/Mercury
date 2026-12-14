# Quantity-safety baseline

December 7, 2026: Apple M5, 16 GiB RAM, macOS 26.5 arm64, AppleClang 21.0.0,
C++20 Release `-O3 -DNDEBUG`, warnings as errors. Build details and binary hashes
are in each directory's manifest. Before: unchanged `6c9161f` core. After: the
side-quantity capacity fix, measured from a dirty development tree before commit.

```sh
python3 scripts/bench_book.py --build /path/to/release-build --out /tmp/new-book-run
```

Three consecutive runs per version. Median of the **run means**, nanoseconds:

| Resting orders | Submit before / after | Cancel before / after |
| ---: | ---: | ---: |
| 1,000 | 37.10 / 34.96 | 25.66 / 24.76 |
| 10,000 | 41.15 / 36.19 | 27.94 / 25.56 |
| 100,000 | 38.87 / 37.07 | 26.75 / 25.96 |

No speedup is established: these are short, sequential, unpinned measurements
with overlapping ranges, frequency/noise effects and ~41–42 ns clock steps.
They show no evident regression on this narrow noncrossing workload. The safety
fix is justified by correctness, not these small timing differences.

The existing benchmark measures 200,000 submit/cancel pairs at each initial
book depth, using a fixed seed. There is no explicit warmup, no raw per-order
samples, and quantity RNG remains inside submit timing. This is not a matching
sweep, a TCP round trip or an fsync workload. It cannot establish p99.9 service
latency, allocation-free processing or one-million-order/s exchange capacity.
A diagnostic after-run collected while sanitizer work was active was moved out
of the comparison; only the quiet rerun is archived here. Independent arrivals,
raw samples and clock-overhead measurement remain follow-up work.
