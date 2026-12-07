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
