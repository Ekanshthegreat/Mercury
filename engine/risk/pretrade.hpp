#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace mercury::risk {
// Normalized limit-order frame: version/opcode/side/reserved (one byte each),
// followed by big-endian u64 order ID, price ticks and quantity. No host padding.
inline constexpr std::size_t frame_bytes = 28;
struct Limits {
    std::uint64_t min_price;
    std::uint64_t max_price;
    std::uint64_t max_quantity;
    std::uint64_t max_tick_notional; // price ticks * quantity, not currency
};
enum class Decision : std::uint8_t {
    Accept = 0, InvalidLimits = 1, Length = 2, Version = 3, Opcode = 4,
    Side = 5, Reserved = 6, OrderId = 7, Price = 8, Quantity = 9, Notional = 10
};

// Produce portable test vectors for the hardware filter, independent of host layout.
inline constexpr std::array<std::byte, frame_bytes> encode_limit(
    bool sell, std::uint64_t id, std::uint64_t price, std::uint64_t quantity) noexcept {
    std::array<std::byte, frame_bytes> frame{std::byte{1}, std::byte{1}, static_cast<std::byte>(sell)};
    std::size_t offset = 4;
    for (const auto word : {id, price, quantity}) {
        for (int shift = 56; shift >= 0; shift -= 8)
            frame[offset++] = static_cast<std::byte>((word >> shift) & 0xff);
    }
    return frame;
}

inline std::uint64_t read_u64(std::span<const std::byte> frame, std::size_t offset) noexcept {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < 8; ++i)
        value = (value << 8) | std::to_integer<std::uint64_t>(frame[offset + i]);
    return value;
}

// Stateless software oracle for a future hardware filter. Rejection priority is
// part of the contract. This does not reserve exposure or mutate a book.
inline Decision evaluate(std::span<const std::byte> frame, const Limits& limits) noexcept {
    constexpr auto signed_max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (limits.min_price == 0 || limits.min_price > limits.max_price ||
        limits.max_price > signed_max || limits.max_quantity == 0 ||
        limits.max_quantity > signed_max || limits.max_tick_notional == 0)
        return Decision::InvalidLimits;
    if (frame.size() != frame_bytes) return Decision::Length;
    if (frame[0] != std::byte{1}) return Decision::Version;
    if (frame[1] != std::byte{1}) return Decision::Opcode;
    if (std::to_integer<unsigned>(frame[2]) > 1) return Decision::Side;
    if (frame[3] != std::byte{0}) return Decision::Reserved;
    if (read_u64(frame, 4) == 0) return Decision::OrderId;
    const auto price = read_u64(frame, 12);
    const auto quantity = read_u64(frame, 20);
    if (price < limits.min_price || price > limits.max_price) return Decision::Price;
    if (quantity == 0 || quantity > limits.max_quantity) return Decision::Quantity;
    // Division avoids overflowing even when both operands approach int64 max.
    if (price > limits.max_tick_notional / quantity) return Decision::Notional;
    return Decision::Accept;
}
} // namespace mercury::risk
