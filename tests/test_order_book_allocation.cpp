#include "engine/book/order_queue.hpp"
#include <cstdlib>
#include <new>

#include "engine/book/order_book.hpp"
#include "engine/book/order_pool.hpp"
#include "tests/test_harness.hpp"

namespace {
thread_local int allocations_left = -1;
struct FailAllocation {
    explicit FailAllocation(int after) { allocations_left = after; }
    ~FailAllocation() { allocations_left = -1; }
};
}

// Fault injection belongs to this test executable, never the engine library.
void* operator new(std::size_t bytes) {
    if (allocations_left == 0) throw std::bad_alloc();
    if (allocations_left > 0) --allocations_left;
    if (void* memory = std::malloc(bytes == 0 ? 1 : bytes)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete[](void* memory) noexcept { ::operator delete(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

using namespace mercury;

MERCURY_TEST(queued_orders_reuse_slots_without_heap_allocations) {
    OrderPool pool(3);
    FailAllocation guard(0);
    OrderQueue level(pool);
    const auto first = level.push(Order{.id = 1}).value();
    const auto middle = level.push(Order{.id = 2}).value();
    const auto last = level.push(Order{.id = 3}).value();
    MERCURY_CHECK(level.erase(middle));
    MERCURY_CHECK(level.push(Order{.id = 4}).has_value());
    MERCURY_CHECK(level.erase(first));
    MERCURY_CHECK_EQ(level.front().value().index, last.index);
}

MERCURY_TEST(pool_recycles_slots_with_heap_allocations_disabled) {
    OrderPool pool(2);
    FailAllocation guard(0);
    const auto first = pool.insert(Order{.id = 1}).value();
    const auto second = pool.insert(Order{.id = 2}).value();
    MERCURY_CHECK(pool.release(first));
    const auto replacement = pool.insert(Order{.id = 3}).value();
    MERCURY_CHECK(!pool.release(first));
    MERCURY_CHECK(pool.release(second));
    MERCURY_CHECK(pool.release(replacement));
}

MERCURY_TEST(failed_resting_insert_leaves_no_partial_order) {
    for (const Side side : {Side::Buy, Side::Sell}) {
        // Empty book, new price in a populated book, and an existing FIFO.
        for (int scenario = 0; scenario < 3; ++scenario) {
            int failures = 0;
            bool succeeded = false;
            for (int allocation = 0; allocation < 12; ++allocation) {
                OrderBook book;
                if (scenario != 0) book.submit_limit(side, 90, 7, 0, 1);
                const Quantity before = book.total_quantity(side);
                const auto count = book.resting_order_count();
                const auto best = book.best_price(side);
                bool failed = false;
                try {
                    FailAllocation guard(allocation);
                    (void)book.submit_limit(side, scenario == 2 ? 90 : 91, 3, 0, 2);
                } catch (const std::bad_alloc&) {
                    failed = true;
                }
                book.check_invariants();
                if (!failed) {
                    MERCURY_CHECK_EQ(book.total_quantity(side), before + 3);
                    succeeded = true;
                    break;
                }
                ++failures;
                MERCURY_CHECK_EQ(book.total_quantity(side), before);
                MERCURY_CHECK_EQ(book.resting_order_count(), count);
                MERCURY_CHECK(book.best_price(side) == best);
                MERCURY_CHECK(book.find(2) == nullptr);
                if (scenario != 0) MERCURY_CHECK_EQ(book.find(1)->remaining, 7);
                // Rollback must also leave the book usable, not only inspectable.
                MERCURY_CHECK_EQ(book.submit_limit(side, 92, 1, 0, 3).resting, 1);
                book.check_invariants();
            }
            MERCURY_CHECK(failures >= 2);
            MERCURY_CHECK(succeeded);
        }
    }
}

MERCURY_TEST(index_allocation_failure_returns_the_pooled_slot) {
    OrderBook book(2);
    book.submit_limit(Side::Buy, 100, 1, 0, 1);
    bool failed = false;
    try {
        FailAllocation guard(0);
        book.submit_limit(Side::Buy, 100, 2, 0, 2);
    } catch (const std::bad_alloc&) {
        failed = true;
    }
    MERCURY_CHECK(failed);
    book.check_invariants();
    MERCURY_CHECK_EQ(book.submit_limit(Side::Buy, 100, 3, 0, 3).resting, 3);
    book.check_invariants();
}

MERCURY_TEST(failed_first_trade_report_does_not_consume_the_passive_order) {
    for (bool pooled : {false, true}) {
        OrderBook book = pooled ? OrderBook(1) : OrderBook();
        book.submit_limit(Side::Sell, 100, 3, 0, 1);
        bool failed = false;
        try {
            FailAllocation guard(0);
            book.submit_market(Side::Buy, 3);
        } catch (const std::bad_alloc&) {
            failed = true;
        }
        MERCURY_CHECK(failed);
        book.check_invariants();
        MERCURY_CHECK_EQ(book.find(1)->remaining, 3);
        MERCURY_CHECK_EQ(book.submit_market(Side::Buy, 3).filled, 3);
        MERCURY_CHECK(book.empty());
    }
}
MERCURY_TEST(fill_or_kill_allocates_all_reports_before_the_first_trade) {
    for (bool pooled : {false, true}) {
        for (Side side : {Side::Buy, Side::Sell}) {
            OrderBook book = pooled ? OrderBook(3) : OrderBook();
            const Price best = side == Side::Buy ? 99 : 101;
            book.submit_limit(opposite(side), best, 1, 0, 1);
            book.submit_limit(opposite(side), 100, 2, 0, 2);
            book.submit_limit(opposite(side), 100, 4, 0, 3);
            bool failed = false;
            try {
                FailAllocation guard(0);
                book.submit_limit(side, 100, 5, 0, 4, 0, TimeInForce::FOK);
            } catch (const std::bad_alloc&) {
                failed = true;
            }
            MERCURY_CHECK(failed);
            MERCURY_CHECK_EQ(book.total_quantity(opposite(side)), 7);
            book.check_invariants();
            {
                FailAllocation guard(1);
                const auto result = book.submit_limit(side, 100, 5, 0, 5, 0, TimeInForce::FOK);
                MERCURY_CHECK_EQ(result.trades.size(), 3U);
                MERCURY_CHECK_EQ(result.filled, 5);
            }
            MERCURY_CHECK_EQ(book.find(3)->remaining, 2);
            book.check_invariants();
        }
    }
}
MERCURY_MAIN()
