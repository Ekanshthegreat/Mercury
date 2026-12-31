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
        if (!pending_.empty()) {
            // Finish the prefix before deciding how many payload bytes to copy.
            auto fill = [&](std::size_t target) {
                const auto bytes = chunk.first(std::min(target - pending_.size(), chunk.size()));
                if (!bytes.empty()) pending_.insert(pending_.end(), bytes.begin(), bytes.end());
                chunk = chunk.subspan(bytes.size());
                return pending_.size() == target;
            };
            if (pending_.size() < 2 && !fill(2)) return;
            if (!fill(2 + detail::read<2>(pending_, 0))) return;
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
