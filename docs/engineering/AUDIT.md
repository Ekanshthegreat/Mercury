# Systems audit

December 7, 2026. Baseline: `6c9161f`; remote advertises only `main`, matching the
local branch before this work. Review covers the engine, gateway, journal,
simulator, experiments, CLI, benchmarks, tests and publishing configuration.
This is a source/local-test audit, not an exchange certification.

## Current system

| Component | Implemented | Limits |
| --- | --- | --- |
| Matching | C++20 integer prices/quantities; price/time priority; limit, market, GTC/IOC/FOK; partial fills; cancel; reduction preserving priority | One instrument per book; no replace/increase/reprice API; single-threaded; node allocations |
| Book data | Sorted `std::map` price levels, `std::list` FIFO, ID-to-list-iterator hash index | Header calls the FIFO intrusive, but it is a standard owning list. Scattered allocations and trade-vector growth remain |
| Correctness | Unit cases; randomized comparison with a vector reference; consumption ordering and replay checks | Missing extreme-quantity arithmetic coverage; no standalone fuzz target or allocation-failure campaign |
| TCP gateway | POSIX nonblocking sockets, `poll`, bounded framed text protocol, 32 clients, ownership, last-request retry cache, bounded fill-report history | Loopback only; one shared instrument; no authentication, persistent client identity, TLS or venue protocol compliance |
| Persistence | Length-guarded/checksummed command WAL, per-record fsync, writer lock, incomplete-tail recovery and deterministic replay | 64 MiB cap; no snapshots/rotation; replay startup cancels orphan sessions; filesystem/hardware durability still matters |
| Market experiments | Synthetic queue-reactive event generation, saved tapes, five execution policies, fees, residual quantities, seeded holdout evaluation | No historical feed ingestion, profitable strategy or production venue data established |
| CPU concurrency | Independent `std::jthread` trials, relaxed atomic run index, disjoint output slots and joins | Not concurrent mutation of one book; no lock-free transport queue or instrument sharding |
| Website | Built from saved book/experiment outputs; handbook and interactive recorded-fill replay | Not a browser connected to a live engine. Preserve the visual identity; connect real outputs before adding UI features |
| GPU | Reserved CMake flag explicitly fails | No CUDA implementation or GPU result; no NVIDIA hardware available |

Retain the current core and reference model. Replacing it wholesale would throw
away useful correctness evidence. Matching, transport, journaling and policy
experiments already have useful boundaries.

## Gaps and next checks

1. **P0 — signed quantity overflow.** The core accepts `INT64_MAX` shares; adding
   one at the same resting price overflows the level total. A standalone UBSan
   reproduction fails at `order_book.cpp:235` on the baseline. Side/depth sums
   have the same representability issue. The gateway's tighter limits avoid
   this case, but direct engine callers do not inherit those limits.
2. **P1 — exception safety.** List/map/index/trade-vector allocation failures can
   interrupt multi-container mutations. No strong exception guarantee is
   established. Define capacity and failure behavior before pools or zero-allocation claims.
3. **P1 — performance evidence.** Existing in-process timing includes RNG and
   clock overhead, has no explicit warmup and saves aggregates, not raw samples.
   Add a mixed matching workload, raw tails and allocation counting before a
   layout change. Closed-loop TCP results do not establish independently paced
   load behavior or correct coordinated omission.
4. **P1 — recovery contract.** Preserve command-before-apply ordering. Extend
   interruption tests to injected write/fsync errors and documented filesystem
   assumptions; then consider snapshots/rotation. Checksums detect accidental
   corruption, not malicious alteration.
5. **P2 — exchange features.** Replace/reprice priority rules, symbol routing,
   incremental market-data reconstruction, gap/snapshot recovery and persistent
   session sequencing are absent. Specify them separately; do not call the
   current text gateway ITCH, OUCH or FIX.
6. **P2 — risk/accounting.** Gateway limits bound input quantity/price/count;
   full position, exposure, order-rate and inventory controls are not present.
   Experiment implementation-shortfall/fee accounting is a different subsystem.
7. **P2 — concurrency.** Keep one writer until measured work requires sharding.
   A bounded SPSC queue needs a producer/consumer contract, overload policy and
   acquire/release tests. No queue is justified solely by a resume target.

No throughput target, allocation-free hot path, live trading, deployed exchange
or GPU acceleration is an existing achievement.

## Baseline and reproduction

Apple M5, 16 GiB RAM, macOS 26.5 arm64; AppleClang 21.0.0.21000101; C++20;
Release `-O3 -DNDEBUG`, warnings as errors. Seven CTest executables passed in
1.67 s; CLI integration: 35 passed; TCP/journal checks: 19 passed.

This machine's CMake injected an old Homebrew LLVM-12 library search path.
The initial link failed with `bad_function_call` symbols. Selecting the current
SDK library directory **for this local build** resolved the mismatch; no
machine-specific path was added to project CMake:

```sh
cmake -S . -B /tmp/mercury-audit-release -DCMAKE_BUILD_TYPE=Release \
  -DMERCURY_WERROR=ON \
  -DCMAKE_EXE_LINKER_FLAGS=-L/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX26.5.sdk/usr/lib
cmake --build /tmp/mercury-audit-release --parallel 4
ctest --test-dir /tmp/mercury-audit-release --output-on-failure
python3 scripts/check_cli.py /tmp/mercury-audit-release
python3 scripts/check_gateway.py /tmp/mercury-audit-release
python3 scripts/bench_book.py --build /tmp/mercury-audit-release --out /tmp/book-baseline
```

Use the normal README build on other machines. TCP tests require local sockets.
The [three archived book runs](../../examples/engineering-baseline/book-before/)
retain compiler/build flags, binary hash, source revision and dirty-tree status.
The collector/docs were uncommitted while the unchanged core was measured.
Timing quantizes near 41–42 ns on this clock. Do not interpret tiny differences
or these noncrossing submit/cancel samples as general matching throughput.
CPU utilization, allocation counts and end-to-end percentiles remain unmeasured
by this baseline. Existing gateway artifacts remain in the performance guide.

## Public engineering references and decisions

- [Nasdaq OUCH](https://www.nasdaqtrader.com/Trader.aspx?id=OUCH): order entry,
  execution status and price/time matching are separate contracts. Keep Mercury's
  protocol explicitly custom; implement versioned semantics before compatibility claims.
- [TotalView ITCH overview](https://www.nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/Totalview-ITCH-cloud.pdf):
  market-data order lifecycle messages are distinct from order entry. A future
  feed reconstructor needs sequence/gap/snapshot behavior, not just a chart.
- [FIX technical standards](https://fixtrading.org/standards/technical-standards/):
  session sequence continuity and resynchronization differ from a per-connection
  retry cache. Mercury does not retain reconnecting client identity.
- [LMAX Disruptor](https://lmax-exchange.github.io/disruptor/user-guide/index.html):
  single-writer ownership and preallocation motivate experiments; they do not
  justify copying a concurrent ring into a currently single-writer event loop.
- [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#es103-dont-overflow):
  signed overflow must be prevented, not treated as wrapping arithmetic. Establish
  representability invariants before cache/pool work.

Next increment: enforce a representable total on each book side, reject excess
resting quantity before matching, test capacity release and moves, then measure
normal-load overhead with the same benchmark. This changes no trading accounts,
public deployments or venue connections.
