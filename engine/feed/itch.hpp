#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>

#include "engine/core/types.hpp"

namespace mercury::itch {

struct Add {
    Side side;
    std::uint32_t shares;
    std::array<char, 8> stock;
    std::uint32_t price_4;  // integer units of 0.0001 dollars
    std::optional<std::array<char, 4>> mpid;
};
struct Cancel { std::uint32_t shares; };
struct Delete {};
struct Execute {
    std::uint32_t shares;
    std::uint64_t match;
    bool printable;
    std::optional<std::uint32_t> execution_price_4;
};
struct Replace {
    OrderId next_id;
    std::uint32_t shares;
    std::uint32_t price_4;
};
struct Message {
    std::uint16_t locate;
    std::uint16_t tracking;
    Timestamp nanos;
    OrderId id;
    std::variant<Add, Cancel, Delete, Execute, Replace> body;
};

enum class Error { Unsupported, Length, Side, Printable, TimeOfDay };
using Result = std::variant<Message, Error>;

namespace detail {
template <unsigned Width>
constexpr auto read(std::span<const std::uint8_t> bytes, std::size_t offset) {
    static_assert(Width == 2 || Width == 4 || Width == 6 || Width == 8);
    std::uint64_t n = 0;
    for (unsigned i = 0; i < Width; ++i) n = (n << 8) | bytes[offset + i];
    if constexpr (Width == 2) return static_cast<std::uint16_t>(n);
    if constexpr (Width == 4) return static_cast<std::uint32_t>(n);
    if constexpr (Width == 6) return static_cast<Timestamp>(n);
    if constexpr (Width == 8) return n;
}
}  // namespace detail

// One unframed TotalView-ITCH 5.0 payload. No pointers into the input survive.
inline Result decode(std::span<const std::uint8_t> bytes) noexcept {
    using detail::read;
    if (bytes.empty()) return Error::Length;
    std::size_t length;
    switch (bytes[0]) {
        case 'F': length = 40; break;
        case 'C':
        case 'A': length = 36; break;
        case 'X': length = 23; break;
        case 'D': length = 19; break;
        case 'E': length = 31; break;
        case 'U': length = 35; break;
        default: return Error::Unsupported;
    }
    if (bytes.size() != length) return Error::Length;
    Message msg{read<2>(bytes, 1), read<2>(bytes, 3), read<6>(bytes, 5),
                read<8>(bytes, 11), Delete{}};
    // ITCH timestamps count nanoseconds since midnight.
    if (msg.nanos >= 86'400'000'000'000LL) return Error::TimeOfDay;
    switch (bytes[0]) {
        case 'F':
        case 'A': {
            if (bytes[19] != 'B' && bytes[19] != 'S') return Error::Side;
            Add add{bytes[19] == 'B' ? Side::Buy : Side::Sell, read<4>(bytes, 20),
                    {}, read<4>(bytes, 32), std::nullopt};
            for (std::size_t i = 0; i < add.stock.size(); ++i)
                add.stock[i] = static_cast<char>(bytes[24 + i]);
            if (bytes[0] == 'F') {
                auto& mpid = add.mpid.emplace();
                for (std::size_t i = 0; i < mpid.size(); ++i)
                    mpid[i] = static_cast<char>(bytes[36 + i]);
            }
            msg.body = add;
            break;
        }
        case 'X': msg.body = Cancel{read<4>(bytes, 19)}; break;
        case 'E':
            msg.body = Execute{read<4>(bytes, 19), read<8>(bytes, 23), true, std::nullopt};
            break;
        case 'C':
            if (bytes[31] != 'Y' && bytes[31] != 'N') return Error::Printable;
            msg.body = Execute{read<4>(bytes, 19), read<8>(bytes, 23),
                               bytes[31] == 'Y', read<4>(bytes, 32)};
            break;
        case 'U': msg.body = Replace{read<8>(bytes, 19), read<4>(bytes, 27),
                                     read<4>(bytes, 31)}; break;
        case 'D': break;
    }
    return msg;
}

// Consume one complete length-prefixed record. Leave partial input untouched.
inline std::optional<Result> decode_next(std::span<const std::uint8_t>& input) noexcept {
    if (input.size() < 2) return std::nullopt;
    const auto length = detail::read<2>(input, 0);
    if (input.size() - 2 < length) return std::nullopt;
    const auto payload = input.subspan(2, length);
    input = input.subspan(2 + length);
    return decode(payload);
}

// Visit complete records in place. Return the unconsumed suffix for the next read.
// Offsets are relative to this buffer, including the two-byte length prefix.
template <typename Visitor>
[[nodiscard]] std::span<const std::uint8_t> visit_records(
        std::span<const std::uint8_t> input, Visitor&& visit) {
    const auto size = input.size();
    while (!input.empty()) {
        const auto offset = size - input.size();
        const auto result = decode_next(input);
        if (!result) break;
        visit(offset, *result);
    }
    return input;
}

}  // namespace mercury::itch
