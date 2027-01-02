// How much does splitting the same recording across reads cost?
#include <chrono>
#include <iostream>
#include <stdexcept>
#include "engine/feed/itch_stream.hpp"

namespace itch = mercury::itch;
using Bytes = std::vector<std::uint8_t>;

namespace {
constexpr std::uint32_t orders = 32'768;

Bytes recording() {
    Bytes tape;
    tape.reserve(orders * 84U);
    for (std::uint32_t id = 1; id <= orders; ++id) {
        // Length prefix, type, locate/tracking/time, then an eight-byte order ID.
        const auto header = [&](std::uint8_t type, std::uint8_t length) {
            tape.insert(tape.end(), {0, length, type});
            tape.insert(tape.end(), 14, 0);
            for (unsigned shift : {24U, 16U, 8U, 0U})
                tape.push_back(static_cast<std::uint8_t>(id >> shift));
        };
        header('A', 36);
        tape.insert(tape.end(), {'B', 0, 0, 0, 10, 'T','E','S','T',' ',' ',' ',' ', 0, 1, 0, 0});
        header('X', 23);
        tape.insert(tape.end(), {0, 0, 0, 4});
        header('D', 19);
    }
    return tape;
}

std::int64_t replay(std::span<const std::uint8_t> tape, std::size_t width) {
    itch::RecordStream stream;
    std::uint64_t count = 0;
    std::uint64_t checksum = 0;
    std::uint64_t added = 0;
    std::uint64_t cancelled = 0;
    std::uint64_t removed = 0;
    const auto start = std::chrono::steady_clock::now();
    while (!tape.empty()) {
        const auto chunk = tape.first(std::min(width, tape.size()));
        stream.push(chunk, [&](std::uint64_t, const itch::Result& record) {
            const auto& message = std::get<itch::Message>(record);
            checksum += message.id;
            if (const auto* add = std::get_if<itch::Add>(&message.body))
                added += add->shares;
            else if (const auto* cancel = std::get_if<itch::Cancel>(&message.body))
                cancelled += cancel->shares;
            else if (std::holds_alternative<itch::Delete>(message.body))
                ++removed;
            ++count;
        });
        tape = tape.subspan(chunk.size());
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    if (stream.pending_bytes() || count != 3ULL * orders ||
        added != 10ULL * orders || cancelled != 4ULL * orders || removed != orders ||
        checksum != 3ULL * orders * (orders + 1ULL) / 2)
        throw std::runtime_error("incomplete or corrupt replay");
    return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
}
}  // namespace

int main() {
    const auto tape = recording();
    std::array<std::size_t, 4> widths{64, 1500, 16384, tape.size()};
    for (const auto width : widths) replay(tape, width);
    std::cout << "chunk_bytes,records,elapsed_ns\n";
    for (int trial = 0; trial < 8; ++trial) {
        for (const auto width : widths) {
            const auto ns = replay(tape, width);
            std::cout << width << ',' << orders * 3U << ',' << ns << '\n';
        }
        std::rotate(widths.begin(), widths.begin() + 1, widths.end());
    }
}
