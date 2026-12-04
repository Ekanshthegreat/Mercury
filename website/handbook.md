# Inside Mercury.

Mercury is a C++20 order book, TCP gateway and execution simulator. Start with a command, follow the exact fills, then inspect the evidence the system saves.

## Pick a starting point

| You want to… | Read |
| --- | --- |
| Build and submit your first order | [Quickstart](website/quickstart.md) |
| Understand the data structures | [Architecture](ARCHITECTURE.md) |
| Use the TCP protocol and durable journal | [Gateway](GATEWAY.md) |
| Measure the C++ and network paths | [Performance](PERFORMANCE.md) |
| Compare execution strategies | [Experiment design](EXPERIMENTS.md) |
| Replay saved market inputs | [Event tapes](TAPES.md) |
| Inspect the delay experiment | [Latency study](LATENCY.md) |

## One book at a time

Each order book has sorted price levels, FIFO queues within a price, and an order-ID index. The gateway applies commands on one event loop. Independent experiments run across CPU workers, each with its own book.

Prices use integer ticks. Fills remain individual records through accounting. CSV and TCP formatting live outside the matching core.

## Reproducible evidence

Each execution policy receives the same external market tape in its own isolated book. The current observation excludes future events. Raw fills, fees, remaining quantity and configuration are exported alongside the report.

Market data is synthetic. The current engine runs on CPUs; CUDA is a proposed direction, with no GPU speedup claimed. Benchmark comparisons need the same workload, machine and durability settings.

## Start reading here

Read `engine/book/order_book.cpp` for matching and `apps/gateway/main.cpp` for the event loop. The tests show hand-computed outcomes and reference-model checks. Continue to the quickstart to run both paths.
