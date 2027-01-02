#pragma once

#include "engine/book/order_queue.hpp"

#include <list>
#include <stdexcept>
#include <variant>

namespace mercury::detail {

// Both storage modes share the same matching loop. A level stays in its
// map node for life: pooled slots use the queue's address as their owner.
class LevelFifo {
    using List = std::list<Order>;
    std::variant<List, OrderQueue> storage_;

public:
    using Position = std::variant<List::iterator, OrderPool::Handle>;

    explicit LevelFifo(OrderPool* pool) {
        if (pool) storage_.emplace<OrderQueue>(*pool);
    }

    static Order* resolve(const Position& pos, OrderPool* pool) noexcept {
        if (auto it = std::get_if<List::iterator>(&pos)) return &**it;
        return pool->get(std::get<OrderPool::Handle>(pos));
    }

    Position append(const Order& order) {
        if (auto* queue = std::get_if<OrderQueue>(&storage_)) {
            auto handle = queue->push(order);
            if (!handle) throw std::logic_error("no slot for preflighted order");
            return *handle;
        }
        auto& list = std::get<List>(storage_);
        return list.insert(list.end(), order);
    }

    void erase(const Position& pos) {
        if (auto* queue = std::get_if<OrderQueue>(&storage_)) {
            if (!queue->erase(std::get<OrderPool::Handle>(pos)))
                throw std::logic_error("stale FIFO handle");
        } else {
            std::get<List>(storage_).erase(std::get<List::iterator>(pos));
        }
    }

    Position first() {
        if (auto* queue = std::get_if<OrderQueue>(&storage_)) return queue->front().value();
        return std::get<List>(storage_).begin();
    }

    [[nodiscard]] std::size_t size() const {
        if (const auto* queue = std::get_if<OrderQueue>(&storage_)) return queue->size();
        return std::get<List>(storage_).size();
    }

    [[nodiscard]] bool empty() const { return size() == 0; }

    template <class Visitor>
    void for_each(Visitor&& visit) const {
        visit_until([&](const Order& order) {
            visit(order);
            return false;
        });
    }

    template <class Visitor>
    void visit_until(Visitor&& done) const {
        if (const auto* queue = std::get_if<OrderQueue>(&storage_)) {
            queue->visit_until(done);
        } else {
            for (const auto& order : std::get<List>(storage_)) {
                if (done(order)) break;
            }
        }
    }
};

}  // namespace mercury::detail
