// Count ordinary C++ new/new[] calls in engine operations, outside any timing.
// This executable does not intercept malloc or over-aligned allocations.
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
#include "engine/book/order_book.hpp"

namespace {
thread_local bool counting = false;
thread_local std::size_t calls = 0;
thread_local std::size_t requested_bytes = 0;
struct CountScope {
    CountScope() { calls = 0; requested_bytes = 0; counting = true; }
    ~CountScope() { counting = false; }
};
}
void* operator new(std::size_t bytes) {
    if (void* memory = std::malloc(bytes == 0 ? 1 : bytes)) {
        if (counting) { ++calls; requested_bytes += bytes; }
        return memory;
    }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete[](void* memory) noexcept { ::operator delete(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

using namespace mercury;
namespace {
template<class Operation>
void measure(const char* name, Operation operation, Quantity expected) {
    Quantity result;
    {
        CountScope scope;
        result = operation();
    }
    if (result != expected) throw std::runtime_error("Unexpected operation result");
    std::cout << name << ',' << calls << ',' << requested_bytes << '\n';
}
}
int main() {
    try {
        std::cout << "operation,new_calls,requested_bytes\n";
        OrderBook book;
        book.submit_limit(Side::Buy, 90, 10, 0, 1);
        book.submit_limit(Side::Sell, 110, 10, 0, 2);
        measure("rest_existing_level", [&] { return book.submit_limit(Side::Buy, 90, 1, 0, 3).resting; }, 1);
        OrderBook pooled(3);
        pooled.submit_limit(Side::Buy, 90, 10, 0, 1);
        pooled.submit_limit(Side::Sell, 110, 10, 0, 2);
        measure("pooled_rest_existing_level", [&] {
            return pooled.submit_limit(Side::Buy, 90, 1, 0, 3).resting;
        }, 1);
        pooled.check_invariants();
        book.cancel(3);
        book.check_invariants();
        measure("rest_new_level", [&] { return book.submit_limit(Side::Buy, 91, 1, 0, 4).resting; }, 1);
        book.cancel(4);
        book.check_invariants();
        measure("partial_market_fill", [&] { return book.submit_market(Side::Buy, 4).filled; }, 4);
        book.check_invariants();
        measure("cancel", [&] { return book.cancel(1) ? 1 : 0; }, 1);
        book.check_invariants();
        measure("reduce", [&] { return book.reduce(2, 3) ? 1 : 0; }, 1);
        book.check_invariants();
        OrderBook sweep;
        for (OrderId i = 1; i <= 10; ++i)
            sweep.submit_limit(Side::Sell, 110 + static_cast<Price>(i), 1, 0, i);
        measure("ten_level_sweep", [&] { return sweep.submit_market(Side::Buy, 10).filled; }, 10);
        sweep.check_invariants();
        if (!sweep.empty()) throw std::runtime_error("Sweep left resting liquidity");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
