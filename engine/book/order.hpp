#pragma once

#include "engine/core/types.hpp"

namespace mercury {

/// A resting (or just-arrived) order owned by a per-level FIFO.
/// Callers treat this struct as read-only.
struct Order {
    OrderId id{kInvalidOrderId};
    ParticipantId participant{0};
    Side side{Side::Buy};
    OrderType type{OrderType::Limit};
    TimeInForce tif{TimeInForce::GTC};
    Price price{kNoPrice};              ///< limit price; kNoPrice for Market
    Quantity quantity{0};               ///< original quantity
    Quantity remaining{0};              ///< shares still unfilled
    Timestamp arrival{0};               ///< simulator time the order was accepted
    bool in_book{false};                ///< false once filled/cancelled/never rested
};

}  // namespace mercury
