#include "engine/book/order_queue.hpp"
#include "engine/book/order_pool.hpp"
#include "tests/test_harness.hpp"

using namespace mercury;

MERCURY_TEST(full_pool_preserves_live_orders) {
    OrderPool empty(0);
    MERCURY_CHECK(!empty.insert(Order{}));
    MERCURY_CHECK(!empty.release({0, 0}));

    OrderPool pool(2);
    const auto a = pool.insert(Order{.id = 11}).value();
    Order* first = pool.get(a);
    const auto b = pool.insert(Order{.id = 12}).value();
    MERCURY_CHECK(!pool.insert(Order{.id = 13}));
    MERCURY_CHECK(pool.get(a) == first);
    MERCURY_CHECK_EQ(first->id, OrderId{11});
    MERCURY_CHECK_EQ(pool.get(b)->id, OrderId{12});
}

MERCURY_TEST(stale_cancel_cannot_release_a_replacement) {
    OrderPool pool(1);
    const auto old = pool.insert(Order{.id = 42}).value();
    MERCURY_CHECK(pool.release(old));
    MERCURY_CHECK(!pool.release(old));
    for (OrderId id = 43; id < 10043; ++id) {
        const auto current = pool.insert(Order{.id = id}).value();
        MERCURY_CHECK_EQ(old.index, current.index);
        MERCURY_CHECK(!pool.get(old));
        MERCURY_CHECK(!pool.release(old));
        MERCURY_CHECK_EQ(pool.get(current)->id, id);
        MERCURY_CHECK(pool.release(current));
    }
}

MERCURY_TEST(identical_slots_in_different_books_do_not_share_ownership) {
    OrderPool bids(1);
    OrderPool asks(1);
    const auto bid = bids.insert(Order{.id = 7}).value();
    const auto ask = asks.insert(Order{.id = 8}).value();
    MERCURY_CHECK_EQ(bid.index, ask.index);
    MERCURY_CHECK_EQ(bid.generation, ask.generation);
    MERCURY_CHECK(!asks.get(bid));
    MERCURY_CHECK(!bids.release(ask));
    MERCURY_CHECK_EQ(bids.get(bid)->id, OrderId{7});
    MERCURY_CHECK_EQ(asks.get(ask)->id, OrderId{8});
}

MERCURY_TEST(recycled_middle_slot_returns_at_the_back) {
    OrderPool pool(3);
    OrderQueue level(pool);
    const auto a = level.push(Order{.id = 1}).value();
    const auto b = level.push(Order{.id = 2}).value();
    const auto c = level.push(Order{.id = 3}).value();
    MERCURY_CHECK(!level.push(Order{}));
    MERCURY_CHECK(level.erase(b));
    const auto d = level.push(Order{.id = 4}).value();
    MERCURY_CHECK_EQ(b.index, d.index);
    MERCURY_CHECK(!level.erase(b));
    for (auto handle : {a, c, d}) {
        MERCURY_CHECK_EQ(level.front().value().index, handle.index);
        MERCURY_CHECK(level.erase(handle));
    }
    MERCURY_CHECK(!level.front());
}

MERCURY_TEST(level_teardown_releases_only_its_own_orders) {
    OrderPool pool(2);
    OrderQueue other(pool);
    const auto live = other.push(Order{.id = 1}).value();
    {
        OrderQueue level(pool);
        const auto queued = level.push(Order{.id = 2}).value();
        MERCURY_CHECK(!pool.release(queued));
        MERCURY_CHECK(!other.erase(queued));
        MERCURY_CHECK(!level.erase(live));
    }
    auto tail = other.push(Order{.id = 3}).value();
    MERCURY_CHECK(other.erase(tail));
    MERCURY_CHECK(other.erase(live));
    MERCURY_CHECK(!other.front());
}


MERCURY_TEST(traversal_uses_time_priority_after_slot_reuse) {
    OrderPool pool(2);
    OrderQueue queue(pool);
    const auto first = queue.push(Order{.id = 1}).value();
    MERCURY_CHECK(queue.push(Order{.id = 2}).has_value());
    MERCURY_CHECK(pool.full());
    MERCURY_CHECK(queue.erase(first));
    MERCURY_CHECK(!pool.full());
    MERCURY_CHECK(queue.push(Order{.id = 3}).has_value());
    std::vector<OrderId> ids;
    queue.for_each([&](const Order& order) { ids.push_back(order.id); });
    MERCURY_CHECK((ids == std::vector<OrderId>{2, 3}));
    MERCURY_CHECK_EQ(queue.size(), ids.size());
}
MERCURY_MAIN()
