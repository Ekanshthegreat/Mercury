#pragma once

#include <span>
#include <stdexcept>

#include "engine/execution/execution.hpp"

namespace mercury {
// One flat buffer for all tapes in a replay batch. The midpoint fields in
// SimEvent are diagnostics and never enter policy decisions.
struct ReplayEvent {
    Timestamp t;
    OrderId order_id;
    Price price;
    Quantity quantity;
    Quantity filled;
    EventType type;
};
static_assert(sizeof(ReplayEvent) == 48);

class ReplayBatch {
  public:
    explicit ReplayBatch(std::span<const MarketTape> tapes, std::size_t event_budget) {
        std::size_t count = 0;
        for (const auto& tape : tapes) {
            if (tape.events.size() > event_budget - count)
                throw std::length_error("Replay batch exceeds event budget");
            count += tape.events.size();
        }
        events_.reserve(count);
        offsets_.reserve(tapes.size() + 1);
        offsets_.push_back(0);
        for (const auto& tape : tapes) {
            for (const auto& e : tape.events)
                events_.push_back({e.t, e.order_id, e.price, e.quantity, e.filled, e.type});
            offsets_.push_back(events_.size());
        }
    }

    std::span<const ReplayEvent> events() const { return events_; }
    std::span<const std::size_t> offsets() const { return offsets_; }

    std::span<const ReplayEvent> tape_events(std::size_t i) const {
        if (offsets_.empty() || i >= offsets_.size() - 1) throw std::out_of_range("Replay tape index");
        return events().subspan(offsets_[i], offsets_[i + 1] - offsets_[i]);
    }

  private:
    std::vector<ReplayEvent> events_;
    std::vector<std::size_t> offsets_;
};
}  // namespace mercury
