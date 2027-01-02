// Mercury — price-time-priority limit order book (implementation).

#include "engine/book/order_book.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace mercury {
namespace {

/// True when `price` on the aggressor's side is marketable against `best`.
/// A buy crosses at any ask <= its limit; a sell crosses at any bid >= limit.
[[nodiscard]] bool crosses(Side aggressor_side, Price limit, Price best) {
    return aggressor_side == Side::Buy ? limit >= best : limit <= best;
}

[[noreturn]] void fail(const std::string& what) {
    throw std::logic_error("OrderBook invariant violated: " + what);
}

}  // namespace

void OrderBook::swap(OrderBook& other) noexcept {
    pool_.swap(other.pool_);
    bids_.swap(other.bids_);
    asks_.swap(other.asks_);
    order_index_.swap(other.order_index_);
    std::swap(next_auto_id_, other.next_auto_id_);
    std::swap(bid_quantity_, other.bid_quantity_);
    std::swap(ask_quantity_, other.ask_quantity_);
}

OrderBook& OrderBook::operator=(OrderBook&& other) noexcept {
    if (this != &other) {
        OrderBook replacement(std::move(other));
        swap(replacement);
    }
    return *this;
}

// ---------------------------------------------------------------------------
// Submission
// ---------------------------------------------------------------------------

SubmitResult OrderBook::submit_limit(Side side, Price price, Quantity quantity,
                                     ParticipantId participant, OrderId id,
                                     Timestamp time, TimeInForce tif)
{
    SubmitResult result;
    result.id = id;
    if (id == kInvalidOrderId) {
        while (next_auto_id_ != 0 && order_index_.count(next_auto_id_) != 0) ++next_auto_id_;
        if (next_auto_id_ == 0) return result;
        result.id = next_auto_id_++;
    }

    // Validation. Reject before touching any state so a bad order is a no-op.
    if (quantity <= 0 || price > std::numeric_limits<Price>::max()/4 ||
        price < std::numeric_limits<Price>::min()/4) {
        result.status = OrderStatus::Rejected;
        return result;
    }
    if (id != kInvalidOrderId && order_index_.count(id) != 0) {
        // Duplicate live id: reject rather than overwrite an existing order.
        result.status = OrderStatus::Rejected;
        return result;
    }

    // Bound the whole side, not only one order or price level. All depth
    // queries then remain representable. Only the resting remainder consumes
    // capacity; preflight unusual large GTCs before executing any matches.
    if (tif == TimeInForce::GTC) {
        // A crossing GTC either fills completely or consumes at least one
        // resting order, freeing a slot for its remainder.
        if (pool_ && pool_->full()) {
            const auto best = best_price_unlocked(opposite(side));
            if (!best || !crosses(side, price, *best)) return result;
        }
        const Quantity capacity = std::numeric_limits<Quantity>::max() - total_quantity(side);
        if (quantity > capacity) {
            const Quantity available = depth_at_least(opposite(side), price);
            const Quantity remainder = quantity - std::min(quantity, available);
            if (remainder > capacity) return result;
        }
    }

    Order order;
    order.id = result.id;
    order.participant = participant;
    order.side = side;
    order.type = OrderType::Limit;
    order.tif = tif;
    order.price = price;
    order.quantity = quantity;
    order.remaining = quantity;
    order.arrival = time;

    // Fill-or-kill: the order must be entirely fillable against currently
    // visible liquidity, otherwise it is cancelled in full without matching.
    if (order.tif == TimeInForce::FOK) {
        // Reserve every report before changing the book. A later vector
        // growth failure would otherwise leave a partially executed FOK.
        auto prepare = [&](const auto& levels) {
            Quantity needed = quantity;
            std::size_t reports = 0;
            for (const auto& [level_price, level] : levels) {
                if (!crosses(side, price, level_price)) break;
                if (needed >= level.total_quantity) {
                    reports += level.orders.size();
                    needed -= level.total_quantity;
                } else {
                    level.orders.visit_until([&](const Order& resting) {
                        ++reports;
                        needed -= std::min(needed, resting.remaining);
                        return needed == 0;
                    });
                }
                if (needed == 0) {
                    result.trades.reserve(reports);
                    return true;
                }
            }
            return false;
        };
        if (!(side == Side::Buy ? prepare(asks_) : prepare(bids_))) {
            result.status = OrderStatus::Cancelled;
            return result;
        }
    }

    // An empty opposite side means nothing can cross; rest immediately.
    if (const auto best = best_price_unlocked(opposite(side)); best.has_value()) {
        if (crosses(side, price, *best)) {
            match_against(order, &result.trades);
            for (const Trade& t : result.trades) {
                result.filled += t.quantity;
                result.last_trade_price = t.price;
            }
        }
    }

        // Residual handling depends on the time-in-force. GTC rests the
        // remainder; IOC (and any non-GTC, non-FOK order) cancels it. A FOK
        // order reaching here was fully fillable, so it will have filled.
        if (order.remaining > 0)
        {
            if (order.tif == TimeInForce::GTC)
            {
                result.resting = order.remaining;
                result.status = result.filled > 0 ? OrderStatus::PartiallyFilled
                                                  : OrderStatus::New;
                rest(order);
            }
            else
            {
                result.status = result.filled > 0 ? OrderStatus::PartiallyFilled
                                                  : OrderStatus::Cancelled;
            }
        }
        else
        {
            result.status = OrderStatus::Filled;
        }
        return result;
    }

SubmitResult OrderBook::submit_market(Side side, Quantity quantity,
                                      ParticipantId participant, OrderId id,
                                      Timestamp time) {
    SubmitResult result;
    result.id = id;
    if (id == kInvalidOrderId) {
        while (next_auto_id_ != 0 && order_index_.count(next_auto_id_) != 0) ++next_auto_id_;
        if (next_auto_id_ == 0) return result;
        result.id = next_auto_id_++;
    }

    if (quantity <= 0) {
        result.status = OrderStatus::Rejected;
        return result;
    }
    if (id != kInvalidOrderId && order_index_.count(id) != 0) {
        result.status = OrderStatus::Rejected;
        return result;
    }

    Order order;
    order.id = result.id;
    order.participant = participant;
    order.side = side;
    order.type = OrderType::Market;
    order.tif = TimeInForce::IOC;
    order.price = kNoPrice;
    order.quantity = quantity;
    order.remaining = quantity;
    order.arrival = time;

    match_against(order, &result.trades);
    for (const Trade& t : result.trades) {
        result.filled += t.quantity;
        result.last_trade_price = t.price;
    }

    if (result.filled == quantity) {
        result.status = OrderStatus::Filled;
    } else if (result.filled == 0) {
        result.status = OrderStatus::Cancelled;  // nothing to hit: unfilled
    } else {
        result.status = OrderStatus::PartiallyFilled;  // remainder cancelled
    }
    result.resting = 0;  // market orders never rest
    return result;
}

// ---------------------------------------------------------------------------
// Matching
// ---------------------------------------------------------------------------

void OrderBook::match_against(Order& aggressor, std::vector<Trade>* trades) {
    const Side opp = opposite(aggressor.side);

    auto step = [&](auto& book) {
        while (aggressor.remaining > 0 && !book.empty()) {
            auto level_it = book.begin();
            const Price level_price = level_it->first;

            // Stop as soon as the aggressor no longer crosses this level. A
            // market order (kNoPrice sentinel) always crosses while liquidity
            // remains on the opposite side.
            if (aggressor.type == OrderType::Limit &&
                !crosses(aggressor.side, aggressor.price, level_price)) {
                break;
            }

            LevelState& level = level_it->second;
            while (aggressor.remaining > 0 && !level.orders.empty()) {
                const auto first = level.orders.first();
                Order& passive = *detail::LevelFifo::resolve(first, pool_.get());
                const Quantity traded = std::min(aggressor.remaining, passive.remaining);

                // Growing the report vector may throw. Commit this fill only
                // after it has a report; earlier fills are already committed.
                if (trades != nullptr) {
                    trades->push_back(Trade{aggressor.id,
                                            passive.id,
                                            aggressor.side,
                                            level_price,
                                            traded,
                                            aggressor.arrival});
                }

                aggressor.remaining -= traded;
                passive.remaining -= traded;
                level.total_quantity -= traded;
                (opp == Side::Buy ? bid_quantity_ : ask_quantity_) -= traded;

                if (passive.remaining == 0) {
                    passive.in_book = false;
                    order_index_.erase(passive.id);
                    level.orders.erase(first);
                }
            }

            if (level.orders.empty()) {
                book.erase(level_it);
            }
        }
    };

    if (opp == Side::Sell) {
        step(asks_);
    } else {
        step(bids_);
    }
}

// ---------------------------------------------------------------------------
// Resting-order lifecycle
// ---------------------------------------------------------------------------

void OrderBook::rest(Order order) {
    order.in_book = true;
    order.remaining = order.remaining > 0 ? order.remaining : order.quantity;

    auto insert = [&](auto& side) {
        auto [level_it, created] = side.try_emplace(order.price, pool_.get());
        LevelState& level = level_it->second;
        try {
            const auto position = level.orders.append(order);
            try {
                order_index_.emplace(order.id,
                    OrderLocator{order.side, order.price, position});
            } catch (...) {
                level.orders.erase(position);
                throw;
            }
        } catch (...) {
            if (created) side.erase(level_it);
            throw;
        }
        // Commit aggregates only after every allocating container operation.
        level.total_quantity += order.remaining;
        (order.side == Side::Buy ? bid_quantity_ : ask_quantity_) += order.remaining;
    };
    if (order.side == Side::Buy) insert(bids_);
    else insert(asks_);
}

void OrderBook::remove_resting(OrderId id) {
    auto index_it = order_index_.find(id);
    if (index_it == order_index_.end()) {
        return;
    }
    const OrderLocator loc = index_it->second;
    const auto* order = detail::LevelFifo::resolve(loc.position, pool_.get());
    (loc.side == Side::Buy ? bid_quantity_ : ask_quantity_) -= order->remaining;

    if (loc.side == Side::Buy) {
        auto level_it = bids_.find(loc.price);
        level_it->second.total_quantity -= order->remaining;
        level_it->second.orders.erase(loc.position);
        if (level_it->second.orders.empty()) {
            bids_.erase(level_it);
        }
    } else {
        auto level_it = asks_.find(loc.price);
        level_it->second.total_quantity -= order->remaining;
        level_it->second.orders.erase(loc.position);
        if (level_it->second.orders.empty()) {
            asks_.erase(level_it);
        }
    }
    order_index_.erase(index_it);
}

bool OrderBook::cancel(OrderId id) {
    auto index_it = order_index_.find(id);
    if (index_it == order_index_.end()) {
        return false;
    }
    remove_resting(id);
    return true;
}

bool OrderBook::reduce(OrderId id, Quantity new_quantity) {
    auto index_it = order_index_.find(id);
    if (index_it == order_index_.end()) {
        return false;
    }
    const OrderLocator loc = index_it->second;
    auto* order = detail::LevelFifo::resolve(loc.position, pool_.get());
    if (new_quantity <= 0 || new_quantity >= order->remaining) {
        return false;  // a full cancel is `cancel`; a no-op is not a reduce
    }
    const Quantity delta = order->remaining - new_quantity;
    (loc.side == Side::Buy ? bid_quantity_ : ask_quantity_) -= delta;
    order->remaining = new_quantity;

    if (loc.side == Side::Buy) {
        bids_.find(loc.price)->second.total_quantity -= delta;
    } else {
        asks_.find(loc.price)->second.total_quantity -= delta;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

const Order* OrderBook::find(OrderId id) const {
    auto it = order_index_.find(id);
    return it == order_index_.end() ? nullptr : detail::LevelFifo::resolve(it->second.position, pool_.get());
}

std::optional<Price> OrderBook::best_price_unlocked(Side side) const {
    if (side == Side::Buy) {
        return bids_.empty() ? std::nullopt
                             : std::optional<Price>(bids_.begin()->first);
    }
    return asks_.empty() ? std::nullopt
                         : std::optional<Price>(asks_.begin()->first);
}

std::optional<Price> OrderBook::best_price(Side side) const {
    return best_price_unlocked(side);
}

Quantity OrderBook::quantity_at(Side side, Price price) const {
    if (side == Side::Buy) {
        auto it = bids_.find(price);
        return it == bids_.end() ? 0 : it->second.total_quantity;
    }
    auto it = asks_.find(price);
    return it == asks_.end() ? 0 : it->second.total_quantity;
}

TopOfBook OrderBook::top_of_book() const {
    TopOfBook tob;
    if (!bids_.empty()) {
        const auto& [price, level] = *bids_.begin();
        tob.bid = Level{price, level.total_quantity, level.orders.size()};
    }
    if (!asks_.empty()) {
        const auto& [price, level] = *asks_.begin();
        tob.ask = Level{price, level.total_quantity, level.orders.size()};
    }
    return tob;
}

std::optional<double> OrderBook::mid_price() const {
    const auto bid = best_price_unlocked(Side::Buy);
    const auto ask = best_price_unlocked(Side::Sell);
    if (!bid.has_value() || !ask.has_value()) {
        return std::nullopt;
    }
    return 0.5 * (static_cast<double>(*bid) + static_cast<double>(*ask));
}

std::optional<Price> OrderBook::spread() const {
    const auto bid = best_price_unlocked(Side::Buy);
    const auto ask = best_price_unlocked(Side::Sell);
    if (!bid.has_value() || !ask.has_value()) {
        return std::nullopt;
    }
    return *ask - *bid;
}

std::size_t OrderBook::level_count(Side side) const {
    return side == Side::Buy ? bids_.size() : asks_.size();
}

Quantity OrderBook::total_quantity(Side side) const {
    return side == Side::Buy ? bid_quantity_ : ask_quantity_;
}

Quantity OrderBook::depth_at_least(Side side, Price price) const {
    Quantity total = 0;
    if (side == Side::Buy) {
        // Bids at or above `price` are aggressive enough to cross a sell at
        // `price`; std::greater ordering means we scan from the top down.
        for (const auto& [level_price, level] : bids_) {
            if (level_price < price) {
                break;
            }
            total += level.total_quantity;
        }
    } else {
        for (const auto& [level_price, level] : asks_) {
            if (level_price > price) {
                break;
            }
            total += level.total_quantity;
        }
    }
    return total;
}

std::vector<Level> OrderBook::levels(Side side, std::size_t max_levels) const {
    std::vector<Level> out;
    out.reserve(std::min<std::size_t>(max_levels, level_count(side)));
    if (side == Side::Buy) {
        for (const auto& [price, level] : bids_) {
            if (out.size() == max_levels) {
                break;
            }
            out.push_back(Level{price, level.total_quantity, level.orders.size()});
        }
    } else {
        for (const auto& [price, level] : asks_) {
            if (out.size() == max_levels) {
                break;
            }
            out.push_back(Level{price, level.total_quantity, level.orders.size()});
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Invariant checks
// ---------------------------------------------------------------------------

void OrderBook::check_invariants() const {
    std::size_t counted = 0;

    auto check_side = [&](auto& book, Side side, const char* name) {
        Quantity side_total = 0;
        for (const auto& [price, level] : book) {
            if (level.orders.empty()) {
                fail(std::string(name) + ": empty level left in book");
            }
            Quantity summed = 0;
            level.orders.for_each([&](const Order& order) {
                if (!order.in_book) fail(std::string(name) + ": non-resting order in FIFO");
                if (order.remaining <= 0) fail(std::string(name) + ": non-positive remaining");
                if (order.side != side) fail(std::string(name) + ": wrong-side order in level");
                if (order.price != price) fail(std::string(name) + ": order at wrong price");
                if (order.remaining > std::numeric_limits<Quantity>::max() - summed) {
                    fail(std::string(name) + ": level quantity overflow");
                }
                summed += order.remaining;

                auto idx = order_index_.find(order.id);
                if (idx == order_index_.end()) fail(std::string(name) + ": order missing from index");
                if (idx->second.side != side || idx->second.price != price) {
                    fail(std::string(name) + ": index disagrees with level");
                }
                if (detail::LevelFifo::resolve(idx->second.position, pool_.get()) != &order) fail(std::string(name) + ": index points elsewhere");
                ++counted;
            });
            if (summed > std::numeric_limits<Quantity>::max() - side_total) {
                fail(std::string(name) + ": side quantity overflow");
            }
            side_total += summed;
            if (summed != level.total_quantity) {
                fail(std::string(name) + ": level aggregate != sum of orders");
            }
        }
        if (side_total != total_quantity(side)) {
            fail(std::string(name) + ": cached side quantity disagrees with orders");
        }
    };

    check_side(bids_, Side::Buy, "bids");
    check_side(asks_, Side::Sell, "asks");

    if (counted != order_index_.size()) {
        fail("index has stale entries not present in any level");
    }

    const auto bid = best_price_unlocked(Side::Buy);
    const auto ask = best_price_unlocked(Side::Sell);
    if (bid.has_value() && ask.has_value() && *bid >= *ask) {
        fail("crossed book: best_bid >= best_ask");
    }
}

}  // namespace mercury
