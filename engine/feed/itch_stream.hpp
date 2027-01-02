#pragma once

#include <algorithm>
#include <vector>
#include "engine/feed/itch.hpp"

namespace mercury::itch {

// Feed disjoint chunks in order. The visitor must not throw or reenter push().
class RecordStream {
    std::vector<std::uint8_t> pending_;
    std::uint64_t offset_ = 0;

public:
    [[nodiscard]] std::size_t pending_bytes() const noexcept { return pending_.size(); }
    [[nodiscard]] std::uint64_t next_offset() const noexcept { return offset_; }

    template <typename Visitor>
    void push(std::span<const std::uint8_t> chunk, Visitor&& visit) {
        if (chunk.empty()) return;
        if (!pending_.empty()) {
            if (pending_.size() == 1) {
                pending_.push_back(chunk.front());
                chunk = chunk.subspan(1);
            }
            const std::size_t frame_size = 2 + detail::read<2>(pending_, 0);
            const auto count = std::min(frame_size - pending_.size(), chunk.size());
            if (count != 0) {
                const auto bytes = chunk.first(count);
                pending_.insert(pending_.end(), bytes.begin(), bytes.end());
                chunk = chunk.subspan(count);
            }
            if (pending_.size() < frame_size) return;
            const auto result = decode(std::span(pending_).subspan(2));
            visit(offset_, result);
            offset_ += pending_.size();
            pending_.clear();
        }

        // Complete frames stay in the caller's buffer.
        const auto tail = visit_records(chunk, [&](std::size_t pos, const Result& result) {
            visit(offset_ + pos, result);
        });
        offset_ += chunk.size() - tail.size();
        if (!tail.empty()) pending_.assign(tail.begin(), tail.end());
    }
};

}  // namespace mercury::itch
