# CPU and GPU execution milestones

The current C++20 book is single-writer, with a bounded nonblocking gateway,
command journaling and a separate parallel simulation runner. Baseline: b0ef0c0.
Release and sanitizer CI passed before this increment. CUDA is not implemented.

## Work areas

1. **Measure allocation and clock cost.** Count allocation calls for insertion,
   partial fills, multi-level sweeps, cancellation and reduction. Keep counting
   separate from timing. Add batched timing to complement the quantized raw
   per-command samples. Record input, compiler, hardware, source and binary.
2. **Complete failure contracts.** Inject trade-result allocation and journal
   write/fsync failures. Specify what is committed, rejected or uncertain. Retain
   a reference implementation and the existing sanitizer/property checks.
3. **Change one storage boundary.** Introduce bounded preallocated order storage
   and stable handles, then intrusive FIFO links. Define capacity exhaustion,
   ID reuse and reclamation. Cover fills, cancel, reduce, move and partial errors.
   Do not change price levels, networking and storage layout in one patch.
4. **Measure the result.** Compare identical workloads before/after with repeated
   runs, allocation counts and sufficiently long timing batches. Profile on Linux
   with perf before explaining cache/cycle effects. A claimed allocation-free
   path must include trade-result handling, not just the resting-order pool.
5. **Harden order entry.** Persistent session sequencing/deduplication, bounded
   output buffers and explicit overload behavior. Test reconnect/replay and
   journal snapshots/rotation. Feed publication needs an explicit sequence and
   gap contract before advertising market-data reconstruction.
6. **Build a bounded batch simulation reference.** Pre-generate event tapes and
   seeds on the CPU; define fixed-array capacities, overflow behavior and integer
   price/quantity/fee accounting. Compare all fills and residuals against the
   existing book. Use a parallel CPU baseline, not a deliberately weak loop.
7. **Implement CUDA batches.** Keep the sequential dependency within each
   simulation, parallelize independent simulations, choose SoA layout and test
   divergence/capacity boundaries. Start with a simple correct kernel; optimize
   launch shape, transfers and memory access only after profiling.
8. **Validate on NVIDIA hardware.** Run compute-sanitizer, compare integer results
   exactly and defined floating outputs within documented tolerances. Sweep batch
   sizes and report launch, transfer, kernel and total wall time against the
   parallel CPU baseline. Archive raw results and software/GPU identity.
9. **Release evidence.** One reproducible CPU optimization study and one separate
   GPU study, clean build commands, design notes and tested limits.

## Where to start in parallel

**GPU replay.** Start at `compare_policies` in
[experiment.cpp](../../engine/experiments/experiment.cpp). Pick two seeds and
run every policy on each seed's tape. Save the event order, fills, fees and
residual quantity per trial. Replay the trials in a different order and
check that the outputs still agree by seed and policy. Events within a trial
must stay ordered because a fill changes the next decision.

This small CPU fixture can be built independently of changes to order storage.
Use it to validate a packed batch before writing a CUDA kernel. Report any
capacity overflow explicitly. Include packing, transfers and synchronization
in elapsed time. Publish raw results even when the CPU wins.

**Hardware risk checks.** Follow the [FPGA guide](../../hardware/fpga/README.md).
A single request is enough to test admission. No simulator tape, GPU or live
gateway is required.

**CPU measurement.** The allocation probe counts ordinary C++ new/new[]
calls during the operation, including result construction and destruction.
Setup, reporting, direct malloc, over-aligned new and retained memory are
outside this probe. Measure elapsed time separately.
