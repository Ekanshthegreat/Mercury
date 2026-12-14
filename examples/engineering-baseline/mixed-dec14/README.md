# Mixed-book baseline, December 14

Three Release runs, each with 1,000 warmup cycles followed by 2,000 measured
cycles (12,000 command samples). Apple M5 / arm64 / AppleClang 21; exact platform,
build flags and source/binary hashes are in `manifest.json`. The working tree
was dirty because this benchmark and collector had not yet been committed.

```sh
python3 scripts/bench_mixed.py --build build --cycles 2000 --warmup 1000 --repeats 3 --out results/mixed
```

The six-command cycle checks resting limits, partial crossing fills, cancellation
and market fills while keeping 1,000 deeper orders unchanged. Inputs repeat over
ten price offsets. This is synthetic and serial, without a gateway or WAL.

Per-operation p99 values span 84–125 ns in these runs. Most samples fall on
roughly 41–42 ns clock steps, so small differences are not persuasive performance
evidence. The purpose is to preserve a mixed-workload starting point and raw
measurements. There is no before/after speedup or capacity claim.

The collector verifies sample ordering, counts and summary percentiles. The C++
runner checks expected fill/cancel results and final depth/invariants.
