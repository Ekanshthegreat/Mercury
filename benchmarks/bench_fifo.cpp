// Compare storage backends with the same warmed price level and ID index.
#include "engine/book/order_book.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace mercury;

namespace {
constexpr OrderId depth = 1024;
constexpr OrderId iterations = 100000;

// Keep one price level alive. Cancel the oldest order and append its replacement.
std::int64_t cycle(bool pooled) {
    OrderBook book = pooled ? OrderBook(depth) : OrderBook();
    for (OrderId id = 1; id <= depth; ++id)
        book.submit_limit(Side::Buy, 100, 1, 0, id);
    const auto start = std::chrono::steady_clock::now();
    for (OrderId id = 1; id <= iterations; ++id) {
        if (!book.cancel(id) ||
            book.submit_limit(Side::Buy, 100, 1, 0, id + depth).resting != 1)
            throw std::runtime_error("failed to replace order");
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    book.check_invariants();
    const auto sweep = book.submit_market(Side::Sell, static_cast<Quantity>(depth));
    if (sweep.trades.size() != depth) throw std::runtime_error("unexpected depth");
    for (std::size_t i = 0; i < sweep.trades.size(); ++i)
        if (sweep.trades[i].passive != iterations + i + 1)
            throw std::runtime_error("FIFO order changed");
    return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
}
}  // namespace

int main() {
    cycle(false);
    cycle(true);
    std::cout << "trial,storage,pairs,elapsed_ns\n";
    for (int trial = 0; trial < 12; ++trial) {
        const bool first = trial % 2 == 0;
        for (bool pooled : {first, !first}) {
            const auto ns = cycle(pooled);
            std::cout << trial << ',' << (pooled ? "pool" : "list") << ','
                      << iterations << ',' << ns << '\n';
        }
    }
}
