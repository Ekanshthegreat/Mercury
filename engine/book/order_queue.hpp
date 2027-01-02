#pragma once

#include "engine/book/order_pool.hpp"

namespace mercury {

// One FIFO per price level. The shared pool must outlive all its queues.
// Slot indices stay stable, so a cancellation never scans the level.
class OrderQueue {
public:
    using Handle = OrderPool::Handle;

    explicit OrderQueue(OrderPool& pool) noexcept : pool_(pool) {}
    OrderQueue(const OrderQueue&) = delete;
    OrderQueue& operator=(const OrderQueue&) = delete;

    ~OrderQueue() {
        while (auto handle = front()) (void)erase(*handle);
    }

    [[nodiscard]] std::optional<Handle> push(const Order& order) noexcept {
        auto handle = pool_.insert(order);
        if (!handle) return std::nullopt;

        auto& slot = pool_.slots_[handle->index];
        slot.queue = this;
        slot.previous = tail_;
        slot.next = end;
        if (tail_ == end) head_ = handle->index;
        else pool_.slots_[tail_].next = handle->index;
        tail_ = handle->index;
        ++size_;
        return handle;
    }

    [[nodiscard]] std::optional<Handle> front() const noexcept {
        if (head_ == end) return std::nullopt;
        return Handle{head_, pool_.slots_[head_].generation, &pool_};
    }

    [[nodiscard]] std::size_t size() const noexcept { return size_; }

    // Read-only traversal for book invariants. Callers must not mutate the queue.
    template <class Visitor>
    void for_each(Visitor&& visit) const {
        visit_until([&](const Order& order) {
            visit(order);
            return false;
        });
    }

    template <class Visitor>
    void visit_until(Visitor&& done) const {
        for (auto i = head_; i != end; i = pool_.slots_[i].next) {
            const auto& slot = pool_.slots_[i];
            if (done(*slot.order)) break;
        }
    }

    [[nodiscard]] bool erase(Handle handle) noexcept {
        if (!pool_.get(handle)) return false;
        auto& slot = pool_.slots_[handle.index];
        if (slot.queue != this) return false;

        if (slot.previous == end) head_ = slot.next;
        else pool_.slots_[slot.previous].next = slot.next;
        if (slot.next == end) tail_ = slot.previous;
        else pool_.slots_[slot.next].previous = slot.previous;

        slot.queue = nullptr;
        --size_;
        return pool_.release(handle);
    }

private:
    static constexpr auto end = std::numeric_limits<std::size_t>::max();
    OrderPool& pool_;
    std::size_t size_{0};
    std::size_t head_{end};
    std::size_t tail_{end};
};

}  // namespace mercury
