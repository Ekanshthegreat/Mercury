#include <array>
#include <limits>
#include <tuple>
#include "engine/risk/pretrade.hpp"
#include "tests/test_harness.hpp"
using namespace mercury::risk;
namespace {
using Frame = std::array<std::byte, frame_bytes>;
void field(Frame& frame, std::size_t offset, std::uint64_t value) {
    for (std::size_t i = 0; i < 8; ++i) {
        frame[offset + 7 - i] = static_cast<std::byte>(value & 255);
        value >>= 8;
    }
}
// Independent literal fixture: id 7, price 100, quantity 50.
Frame golden() {
    return {std::byte{1}, std::byte{1}, std::byte{0}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{7},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{100},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{50}};
}
constexpr Limits limits{50, 200, 100, 5000};
}
MERCURY_TEST(frame_boundaries_and_rejection_order) {
    auto frame = golden();
    MERCURY_CHECK(evaluate(frame, limits) == Decision::Accept);
    frame[2] = std::byte{1};
    MERCURY_CHECK(evaluate(frame, limits) == Decision::Accept);
    MERCURY_CHECK(evaluate(std::span(frame).first(27), limits) == Decision::Length);
    for (auto [offset, value, decision] : {
        std::tuple{0u, 2u, Decision::Version}, {1u, 0u, Decision::Opcode},
        {2u, 2u, Decision::Side}, {3u, 1u, Decision::Reserved}}) {
        auto bad = frame;
        bad[offset] = static_cast<std::byte>(value);
        MERCURY_CHECK(evaluate(bad, limits) == decision);
    }
    for (auto [offset, value, decision] : {
        std::tuple{4u, 0u, Decision::OrderId}, {12u, 49u, Decision::Price},
        {12u, 201u, Decision::Price}, {20u, 0u, Decision::Quantity},
        {20u, 101u, Decision::Quantity}, {20u, 51u, Decision::Notional}}) {
        auto bad = frame;
        field(bad, offset, value);
        MERCURY_CHECK(evaluate(bad, limits) == decision);
    }
    frame[0] = std::byte{2};
    field(frame, 4, 0);
    MERCURY_CHECK(evaluate(frame, limits) == Decision::Version);
}
MERCURY_TEST(notional_does_not_wrap_and_limits_are_checked) {
    auto frame = golden();
    const auto maximum = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    field(frame, 12, maximum);
    field(frame, 20, maximum);
    Limits huge{1, maximum, maximum, std::numeric_limits<std::uint64_t>::max()};
    MERCURY_CHECK(evaluate(frame, huge) == Decision::Notional);
    field(frame, 20, 2);
    MERCURY_CHECK(evaluate(frame, huge) == Decision::Accept);
    field(frame, 20, 3);
    MERCURY_CHECK(evaluate(frame, huge) == Decision::Notional);
    for (Limits bad : {Limits{0, 200, 100, 5000}, Limits{201, 200, 100, 5000},
         Limits{50, 200, 0, 5000}, Limits{50, 200, 100, 0}, Limits{1, maximum + 1, 100, 5000}})
        MERCURY_CHECK(evaluate(golden(), bad) == Decision::InvalidLimits);
}
MERCURY_TEST(small_domain_matches_direct_integer_arithmetic) {
    auto frame = golden();
    const Limits bounded{1, 100, 100, 1234};
    for (std::uint64_t price = 1; price <= 100; ++price) {
        for (std::uint64_t qty = 1; qty <= 100; ++qty) {
            field(frame, 12, price);
            field(frame, 20, qty);
            const auto expected = price * qty <= bounded.max_tick_notional ? Decision::Accept : Decision::Notional;
            MERCURY_CHECK(evaluate(frame, bounded) == expected);
        }
    }
}
MERCURY_MAIN()

MERCURY_TEST(limit_vectors_match_wire_layout) {
    MERCURY_CHECK(encode_limit(false, 7, 100, 50) == golden());
    constexpr auto sell = encode_limit(true, 0x0102030405060708ULL, 256, 257);
    static_assert(sell[2] == std::byte{1});
    for (unsigned i = 0; i < 8; ++i)
        MERCURY_CHECK(sell[4 + i] == static_cast<std::byte>(i + 1));
    MERCURY_CHECK(evaluate(sell, Limits{256, 256, 257, 65792}) == Decision::Accept);
    MERCURY_CHECK(evaluate(sell, Limits{256, 256, 257, 65791}) == Decision::Notional);
}
