#include <string_view>
#include <vector>
#include "engine/feed/itch.hpp"
#include "engine/feed/itch_stream.hpp"
#include "test_harness.hpp"

namespace it = mercury::itch;
using Bytes = std::vector<std::uint8_t>;

static Bytes frame(std::uint8_t type, Bytes fields) {
    Bytes bytes{type, 1, 2, 3, 4, 1, 2, 3, 4, 5, 6, 128, 0, 0, 0, 0, 0, 0, 7};
    bytes.insert(bytes.end(), fields.begin(), fields.end());
    return bytes;
}

MERCURY_TEST(add_keeps_the_full_reference_timestamp_and_price) {
    auto bytes = frame('A', {'S', 0,0,1,0, 'A','B','C',' ',' ',' ',' ',' ', 0,1,134,160});
    const auto msg = std::get<it::Message>(it::decode(bytes));
    bytes[24] = 'Z';
    MERCURY_CHECK_EQ(msg.locate, 258);
    MERCURY_CHECK_EQ(msg.tracking, 772);
    MERCURY_CHECK_EQ(msg.nanos, 0x010203040506LL);
    MERCURY_CHECK_EQ(msg.id, 0x8000000000000007ULL);
    const auto& add = std::get<it::Add>(msg.body);
    MERCURY_CHECK_EQ(add.side, mercury::Side::Sell);
    MERCURY_CHECK(!add.mpid);
    MERCURY_CHECK_EQ(add.shares, 256u);
    MERCURY_CHECK_EQ(add.price_4, 100000u);
    MERCURY_CHECK_EQ(std::string_view(add.stock.data(), 8), "ABC     ");
    bytes[19] = '?';
    MERCURY_CHECK_EQ(std::get<it::Error>(it::decode(bytes)), it::Error::Side);
}

MERCURY_TEST(order_updates_have_distinct_layouts) {
    auto body = [](const Bytes& bytes) { return std::get<it::Message>(it::decode(bytes)).body; };
    MERCURY_CHECK(std::holds_alternative<it::Delete>(body(frame('D', {}))));
    MERCURY_CHECK_EQ(std::get<it::Cancel>(body(frame('X', {0,0,0,10}))).shares, 10u);
    const auto fill = std::get<it::Execute>(body(frame('E', {0,0,0,7, 1,0,0,0,0,0,0,9})));
    MERCURY_CHECK(fill.printable && !fill.execution_price_4);
    MERCURY_CHECK_EQ(fill.shares, 7u);
    MERCURY_CHECK_EQ(fill.match, 0x0100000000000009ULL);
    const auto change = std::get<it::Replace>(body(frame('U', {0,0,0,0,0,0,0,8, 0,0,0,2, 0,0,1,1})));
    MERCURY_CHECK_EQ(change.next_id, 8u);
    MERCURY_CHECK_EQ(change.shares, 2u);
    MERCURY_CHECK_EQ(change.price_4, 257u);
}

MERCURY_TEST(reject_every_short_prefix_and_trailing_bytes) {
    for (auto [type, size] : {std::pair{'A',36u}, {'X',23u}, {'D',19u}, {'E',31u}, {'U',35u}, {'C',36u}, {'F',40u}}) {
        Bytes bytes(size + 1);
        bytes[0] = static_cast<std::uint8_t>(type);
        for (std::size_t n = 0; n <= bytes.size(); ++n) {
            if (n == size) continue;
            const auto result = it::decode(std::span(bytes).first(n));
            MERCURY_CHECK_EQ(std::get<it::Error>(result), it::Error::Length);
        }
    }
    MERCURY_CHECK_EQ(std::get<it::Error>(it::decode(frame('S', {}))), it::Error::Unsupported);
}
MERCURY_TEST(attributed_orders_and_nonprintable_executions) {
    auto bytes = frame('F', {'B', 0,0,0,1, 'A','B','C',' ',' ',' ',' ',' ',
                             0,0,0,42, 'M','P','I','D'});
    const auto add = std::get<it::Add>(std::get<it::Message>(it::decode(bytes)).body);
    MERCURY_CHECK_EQ(add.side, mercury::Side::Buy);
    MERCURY_CHECK(add.mpid.has_value());
    MERCURY_CHECK_EQ(std::string_view(add.mpid->data(), 4), "MPID");

    bytes = frame('C', {0,0,0,1, 0,0,0,0,0,0,0,9, 'N', 0,0,1,2});
    auto fill = [&] { return std::get<it::Execute>(std::get<it::Message>(it::decode(bytes)).body); };
    MERCURY_CHECK(!fill().printable);
    MERCURY_CHECK_EQ(fill().execution_price_4.value(), 258u);
    bytes[31] = 'Y';
    MERCURY_CHECK(fill().printable);
    bytes[31] = '?';
    MERCURY_CHECK_EQ(std::get<it::Error>(it::decode(bytes)), it::Error::Printable);
}
MERCURY_TEST(timestamp_must_fit_in_one_trading_day) {
    auto bytes = frame('D', {});
    const auto decode_at = [&](std::uint64_t nanos) {
        for (std::size_t i = 10; i >= 5; --i) {
            bytes[i] = static_cast<std::uint8_t>(nanos);
            nanos >>= 8;
        }
        return it::decode(bytes);
    };
    constexpr auto day = 86'400'000'000'000ULL;
    MERCURY_CHECK(std::holds_alternative<it::Message>(decode_at(0)));
    MERCURY_CHECK(std::holds_alternative<it::Message>(decode_at(day - 1)));
    MERCURY_CHECK_EQ(std::get<it::Error>(decode_at(day)), it::Error::TimeOfDay);
}
MERCURY_TEST(partial_records_do_not_advance_the_cursor) {
    const auto payload = frame('D', {});
    Bytes bytes{0, 19};
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        auto input = std::span<const std::uint8_t>(bytes).first(n);
        MERCURY_CHECK(!it::decode_next(input));
        MERCURY_CHECK_EQ(input.size(), n);
    }
}

MERCURY_TEST(skip_complete_bad_records_and_resume_at_the_next_prefix) {
    Bytes bytes{0, 0, 1, 0};
    bytes.resize(260, 'S');  // 256-byte unsupported payload
    const auto payload = frame('D', {});
    bytes.insert(bytes.end(), {0, 19});
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    std::span<const std::uint8_t> input = bytes;
    MERCURY_CHECK_EQ(std::get<it::Error>(it::decode_next(input).value()), it::Error::Length);
    MERCURY_CHECK_EQ(std::get<it::Error>(it::decode_next(input).value()), it::Error::Unsupported);
    const auto record = it::decode_next(input).value();
    MERCURY_CHECK(std::holds_alternative<it::Delete>(std::get<it::Message>(record).body));
    MERCURY_CHECK(input.empty());
}
MERCURY_TEST(batch_replay_preserves_offsets_across_every_read_boundary) {
    const auto payload = frame('D', {});
    Bytes tape{0, 19};
    tape.insert(tape.end(), payload.begin(), payload.end());
    tape.insert(tape.end(), {0, 1, 'S', 0, 19});
    tape.insert(tape.end(), payload.begin(), payload.end());
    for (std::size_t split = 0; split <= tape.size(); ++split) {
        std::vector<std::size_t> offsets;
        const auto read = [&](std::size_t base, std::size_t end) {
            return it::visit_records(std::span(tape).subspan(base, end - base),
                [&](std::size_t offset, const it::Result& record) {
                    offsets.push_back(base + offset);
                    if (base + offset == 21) {
                        MERCURY_CHECK_EQ(std::get<it::Error>(record), it::Error::Unsupported);
                    } else {
                        MERCURY_CHECK(std::holds_alternative<it::Message>(record));
                    }
                });
        };
        const auto suffix = read(0, split);
        MERCURY_CHECK(read(split - suffix.size(), tape.size()).empty());
        MERCURY_CHECK((offsets == std::vector<std::size_t>{0, 21, 24}));
    }
}

MERCURY_TEST(stream_owns_fragments_when_the_read_buffer_is_reused) {
    const auto payload = frame('D', {});
    Bytes tape{0, 0, 0, 19};
    tape.insert(tape.end(), payload.begin(), payload.end());
    tape.insert(tape.end(), {0, 1, 'S', 0, 19, 'D'});
    for (std::size_t width = 1; width <= tape.size(); ++width) {
        it::RecordStream stream;
        std::vector<std::uint64_t> offsets;
        const auto visit = [&](std::uint64_t offset, const it::Result& result) {
            offsets.push_back(offset);
            if (offset == 0) MERCURY_CHECK_EQ(std::get<it::Error>(result), it::Error::Length);
            if (offset == 2) MERCURY_CHECK(std::holds_alternative<it::Message>(result));
            if (offset == 23) MERCURY_CHECK_EQ(std::get<it::Error>(result), it::Error::Unsupported);
        };
        for (std::size_t pos = 0; pos < tape.size(); pos += width) {
            auto chunk = std::span(tape).subspan(pos, std::min(width, tape.size() - pos));
            Bytes scratch(chunk.begin(), chunk.end());
            stream.push(scratch, visit);
            std::fill(scratch.begin(), scratch.end(), 0);
            stream.push({}, visit);
            MERCURY_CHECK_EQ(stream.next_offset() + stream.pending_bytes(), pos + chunk.size());
        }
        MERCURY_CHECK((offsets == std::vector<std::uint64_t>{0, 2, 23}));
        MERCURY_CHECK_EQ(stream.pending_bytes(), 3U);
    }
}

MERCURY_TEST(stream_resumes_after_a_maximum_length_payload) {
    it::RecordStream stream;
    Bytes first(65536, 'S');
    first[0] = first[1] = 255;
    std::vector<std::uint64_t> offsets;
    const auto visit = [&](std::uint64_t offset, const it::Result& result) {
        offsets.push_back(offset);
        if (offset == 0) MERCURY_CHECK_EQ(std::get<it::Error>(result), it::Error::Unsupported);
        else MERCURY_CHECK(std::holds_alternative<it::Message>(result));
    };
    stream.push(first, visit);
    MERCURY_CHECK(offsets.empty());
    Bytes rest{'S', 0, 19};
    const auto payload = frame('D', {});
    rest.insert(rest.end(), payload.begin(), payload.end());
    stream.push(rest, visit);
    MERCURY_CHECK((offsets == std::vector<std::uint64_t>{0, 65537}));
    MERCURY_CHECK_EQ(stream.pending_bytes(), 0U);
}
MERCURY_MAIN()
