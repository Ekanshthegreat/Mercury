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

MERCURY_MAIN()
