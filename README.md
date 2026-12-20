# Mercury

A C++20 limit order book with TCP order entry, journal recovery and repeatable execution experiments.

[Experiment report](https://ekanshthegreat.github.io/Mercury/lab/) · [Handbook](https://ekanshthegreat.github.io/Mercury/docs/) · [Benchmarks](docs/PERFORMANCE.md) · [CI](https://github.com/Ekanshthegreat/Mercury/actions/workflows/ci.yml)

[Use the C++ engine in another project](examples/consumer/)

## Who gets filled first?

![A buy for seven at 101 fills four from A and three from B at 100. Two remain on B and six on C at 101.](docs/images/price-time.svg)

The [book](engine/book/order_book.hpp) finds the best price in a sorted map.
At each price, a FIFO queue gives older orders priority. A hash index locates
orders directly for cancellation.

## Reproduce an experiment

Linux or macOS · CMake 3.21+ · C++20 · Python 3.10+

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/mercury_experiment stress --workers 4 --out results/demo
python3 scripts/report.py results/demo
```

Open `results/demo/report.html` to compare fills, fees and unfilled quantity.
Each strategy gets the same synthetic events in a separate book. CPU workers
run independent trials. The [TCP gateway](docs/GATEWAY.md) serializes changes to a shared book.

[Read the first commit](docs/READING.md) · [Architecture](docs/ARCHITECTURE.md) · [Experiment design](docs/EXPERIMENTS.md) · [FPGA project guide](hardware/fpga/README.md) · [MIT](LICENSE)
