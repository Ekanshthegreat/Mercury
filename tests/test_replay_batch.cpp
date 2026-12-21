#include <array>

#include "engine/experiments/experiment.hpp"
#include "engine/experiments/replay_batch.hpp"
#include "test_harness.hpp"

using namespace mercury;

MERCURY_TEST(empty_tapes_keep_their_slots_and_capacity_is_checked_before_packing) {
    std::array<MarketTape, 3> tapes{};
    tapes[1].events = {{7, EventType::LimitBid, 10}, {7, EventType::LimitBid, 11}};
    MERCURY_CHECK_THROWS(ReplayBatch(tapes, 1));
    const ReplayBatch batch(tapes, 2);
    MERCURY_CHECK(batch.tape_events(0).empty());
    MERCURY_CHECK_EQ(batch.tape_events(1)[0].order_id, 10u);
    MERCURY_CHECK_EQ(batch.tape_events(1)[1].order_id, 11u);
    MERCURY_CHECK(batch.tape_events(2).empty());
    MERCURY_CHECK_THROWS(batch.tape_events(3));
    tapes[2].events = tapes[1].events;
    MERCURY_CHECK_THROWS(ReplayBatch(tapes, 3));
}

MERCURY_TEST(packed_trials_match_parallel_execution_in_reverse_order) {
    ExecutionConfig config;
    config.horizon = 4'000'000'000LL;
    config.maker_fee = -0.125;
    config.taker_fee = 0.25;
    const auto params = reference_market();
    const auto trials = compare_policies(params, config, 41, 2, 2);
    const std::array tapes{generate_tape(params, 41, config.horizon),
                           generate_tape(params, 42, config.horizon)};
    const ReplayBatch batch(tapes, 100'000);
    MERCURY_CHECK_EQ(trials.size(), 10u);

    // Rehydrate just the replay fields. A future device runner can use the
    // same fill-by-fill comparison without copying the simulator diagnostics.
    for (auto it = trials.rbegin(); it != trials.rend(); ++it) {
        MarketTape input{params, config.horizon, it->seed, {}};
        for (const auto& e : batch.tape_events(it->seed - 41))
            input.events.push_back({e.t, e.type, e.order_id, e.price, e.quantity, e.filled});
        const auto actual = replay_execution(input, it->policy, config);
        const auto& expected = it->result;
        MERCURY_CHECK_EQ(actual.residual, expected.residual);
        MERCURY_CHECK_EQ(actual.fee_notional, expected.fee_notional);
        MERCURY_CHECK_EQ(actual.cost_ticks, expected.cost_ticks);
        MERCURY_CHECK_EQ(actual.fills.size(), expected.fills.size());
        for (std::size_t i = 0; i < actual.fills.size(); ++i) {
            const auto& a = actual.fills[i];
            const auto& b = expected.fills[i];
            MERCURY_CHECK_EQ(a.time, b.time);
            MERCURY_CHECK_EQ(a.quantity, b.quantity);
            MERCURY_CHECK_EQ(a.price, b.price);
            MERCURY_CHECK_EQ(a.passive, b.passive);
        }
    }
}
MERCURY_MAIN()
