#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <variant>

#include "engine/core/types.hpp"

namespace mercury::itch {

struct Add {
    Side side;
    std::uint32_t shares;
    std::array<char, 8> stock;
    std::uint32_t price_4;  // integer units of 0.0001 dollars
};
struct Cancel { std::uint32_t shares; };
struct Delete {};
struct Execute {
    std::uint32_t shares;
    std::uint64_t match;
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

enum class Error { Unsupported, Length, Side };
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
    switch (bytes[0]) {
        case 'A': {
            if (bytes[19] != 'B' && bytes[19] != 'S') return Error::Side;
            Add add{bytes[19] == 'B' ? Side::Buy : Side::Sell, read<4>(bytes, 20),
                    {}, read<4>(bytes, 32)};
            for (std::size_t i = 0; i < add.stock.size(); ++i)
                add.stock[i] = static_cast<char>(bytes[24 + i]);
            msg.body = add;
            break;
        }
        case 'X': msg.body = Cancel{read<4>(bytes, 19)}; break;
        case 'E': msg.body = Execute{read<4>(bytes, 19), read<8>(bytes, 23)}; break;
        case 'U': msg.body = Replace{read<8>(bytes, 19), read<4>(bytes, 27),
                                     read<4>(bytes, 31)}; break;
        case 'D': break;
    }
    return msg;
}
}  // namespace mercury::itch
