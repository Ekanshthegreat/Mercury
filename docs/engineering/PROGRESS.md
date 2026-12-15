# Engineering progress

## December 7, 2026

Branch `book-quantity-safety`, starting at `6c9161f`. Today's scope: baseline/audit,
then one focused quantity-safety change. No main merge or public deployment.

- Current architecture: one-writer matching book and bounded TCP gateway; optional
  synchronous command WAL; separate parallel synthetic experiment runner.
- [Audit](AUDIT.md): implemented features, gaps, primary references and build issue.
- Baseline: 7 CTest suites, 35 CLI checks and 19 TCP/journal checks passed.
- UBSan reproduced signed overflow when resting `INT64_MAX` followed by one share
  at the same price. Gateway limits avoid this; standalone core lacks a bound.
- Added `scripts/bench_book.py` and three archived unchanged-core runs under
  `examples/engineering-baseline/book-before/`, including source/build/binary identity.
- [Learning guide](LEARNING.md): containers, complexity, arithmetic, ownership,
  concurrency and timing boundaries. No unrelated UI rewrite.
- Next: side-capacity admission and invariant tests; then mixed-load/raw-sample
  benchmark coverage and explicit allocation/exception-safety experiments.
- Deferred: multi-instrument routing, replace semantics, feed reconstruction,
  position risk, pools and queues. CUDA remains unimplemented/unexecuted.
- Blockers: no NVIDIA hardware; local SDK/library search mismatch resolved for
  this build. Neither blocks CPU correctness work.

### Quantity-safety result

- Added representable side totals and pre-match GTC remainder admission. Fills,
  cancels and reductions release capacity. IOC/FOK matching retains its semantics.
- Moves transfer containers, iterators, IDs and totals together; moved-from books
  are empty and reusable. Invariant checks independently sum orders and compare
  cached totals, with checked arithmetic in the checker itself.
- Five new unit cases cover both sides, same/different levels, capacity release,
  pre-match rejection, partial-fill remainders, IOC/FOK and move construction/
  assignment. Existing randomized reference tests still pass.
- Release: all 7 CTest suites pass (1.59 s). ASan/UBSan Debug: all 7 pass (8.70 s),
  with UBSan halt-on-error. Original standalone UBSan reproduction now exits cleanly.
- CLI: 35 checks pass. TCP/journal: 19 pass in Release and 19 in sanitizer Debug.
- [Before/after samples and limitations](../../examples/engineering-baseline/README.md):
  three quiet runs/version, no evident regression in the narrow workload. No
  speedup, general capacity or allocation claim is inferred.
- Changed: `engine/book/order_book.{hpp,cpp}`, `tests/test_order_book.cpp`,
  `docs/ARCHITECTURE.md`, this log, archived after measurements/comparison.
- Remaining P1: allocation-failure safety; raw mixed-load latency and allocation
  baseline; injected journal I/O errors. No thread queue, GPU or UI dependency added.

### Follow-up — failed resting insertion

- `rest()` now rolls back a newly inserted list node and empty price level if
  index allocation fails. Aggregates commit only after all container allocations.
- Added a separate fault-injection executable that fails each ordinary allocation
  in sequence, for empty books, new prices and existing FIFOs on both sides.
  It checks invariants, unchanged visible state, and successful use after failure.
- The regression failed before the fix with a cached-total invariant violation.
  Afterward all 8 CTest suites pass in Release (2.16 s) and ASan/UBSan (9.22 s).
- Changed: `order_book.cpp`, allocation test/CMake registration, this log and guide.
- Guarantee is scoped to resting insertion. A whole submission that already
  executed trades still lacks a strong allocation-failure guarantee. Matching
  trade-vector failures and journal I/O injection remain follow-up work.
- No performance claim or new benchmark result is attached to this change.

## December 14, 2026 — mixed matching measurements

- Added `bench_mixed`: prebuilt six-command cycles exercise resting limits,
  partial crossing fills, market fills and cancellations at stable baseline depth.
- Warmup precedes sampling; raw per-command timings and nearest-rank tails are
  exported outside the timed path. Checks reject unexpected fills or changed
  baseline depth. No matching engine behavior changed.
- Added a collector that independently verifies summaries against raw samples
  and archives source/binary hashes, compiler and build details. CI collects a
  small run; CTest exercises the workload itself.
- Three Release runs archived under `examples/engineering-baseline/mixed-dec14`.
  Each has 2,000 cycles / 12,000 command samples after 1,000 warmup cycles.
- p99 values 84–125 ns are close to the clock's 41–42 ns granularity. No speedup
  is inferred. Next: allocation counts and batching/clock overhead measurement
  before choosing a container or allocation optimization.
- Validation: all 9 CTest entries passed in Release (3.08 s) and ASan/UBSan
  Debug (16.44 s). Collector verification passed for all three archived Release
  runs and a separate sanitizer run. Prior remote PR CI was green on all four
  platform/build combinations; new CI remains to be checked after pushing.

### Allocation baseline follow-up

- Previous PR merged; this increment starts at b0ef0c0 on `allocation-baseline`.
  The ordered CPU/GPU acceptance gates are in [ROADMAP.md](ROADMAP.md).
- Added a standalone ordinary-new allocation probe. Counting excludes setup and
  formatting; it includes temporary trade results. No timed path was instrumented.
- Local Release: existing-level insertion 3 calls/160 requested bytes; new level
  3/192; partial market fill 1/48; cancel and reduce 0/0; ten-level sweep 5/1488.
  Saved source/binary/build identity and CSV under the engineering baseline. These
  are library/workload-specific counts, not total heap use or an optimization win.
- All 10 CTest entries passed in Release (1.89 s) and ASan/UBSan Debug (39.12 s).
  The probe verifies fill/cancel outcomes and final book invariants. Remote CI
  remains to be checked after pushing. No core matching code changed.
- Next: batched timing/clock overhead, then a measured storage change. CUDA
  remains behind correctness and actual NVIDIA validation gates.

### Software reference for the pre-trade hardware track

- Added a fixed 28-byte normalized limit-order contract and stateless C++ risk
  oracle. Numeric reject codes/order, signed-engine bounds and tick-notional
  overflow handling are explicit in [PRETRADE.md](../PRETRADE.md).
- Checks cover malformed frames, exact limits, near-int64-max products, reject
  ordering and 10,000 safely multiplied reference combinations.
- All 11 CTest entries pass in Release (2.14 s) and ASan/UBSan (14.87 s).
- The gateway/matcher are unchanged. This is the future RTL reference, not an
  implemented FPGA, RTL simulation or a hardware latency claim.
- Next: export common test vectors, then implement and simulate ready/valid RTL.
