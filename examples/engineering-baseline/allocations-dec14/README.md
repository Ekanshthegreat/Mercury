# Allocation baseline

Run `./build/benchmarks/bench_allocations` after a Release build. The probe
checks fill/cancel outcomes and book invariants. Source and binary identity are
in `manifest.json`; this is a dirty-tree measurement before committing the new
probe. Counts include ordinary new/new[] within the operation, including the
trade-result vector. They exclude setup, formatting, direct malloc and aligned
new, and do not measure elapsed time or peak memory.
