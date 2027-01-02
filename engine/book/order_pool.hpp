#pragma once

#include "engine/book/order.hpp"

#include <optional>
#include <vector>

#include <limits>

namespace mercury {

// Single-writer storage. Handles belong to one pool. Only use a returned
// pointer until its handle is released, even if the address stays the same.
class OrderQueue;

class OrderPool {
public:
    struct Handle {
        std::size_t index;
        std::uint64_t generation;
        const OrderPool* owner{nullptr};
    };

    explicit OrderPool(std::size_t capacity) : slots_(capacity), free_head_(capacity) {
        for (std::size_t i = capacity; i > 0; --i) {
            slots_[i - 1].next = free_head_;
            free_head_ = i - 1;
        }
    }

    OrderPool(const OrderPool&) = delete;
    OrderPool& operator=(const OrderPool&) = delete;

    [[nodiscard]] bool full() const noexcept { return free_head_ == slots_.size(); }

    [[nodiscard]] std::optional<Handle> insert(const Order& order) noexcept {
        if (full()) return std::nullopt;
        const auto index = free_head_;
        auto& slot = slots_[index];
        free_head_ = slot.next;
        slot.order = order;
        return Handle{index, slot.generation, this};
    }

    [[nodiscard]] Order* get(Handle handle) noexcept {
        if (handle.owner != this || handle.index >= slots_.size()) return nullptr;
        auto& slot = slots_[handle.index];
        if (!slot.order || slot.generation != handle.generation) return nullptr;
        return &*slot.order;
    }

    [[nodiscard]] bool release(Handle handle) noexcept {
        if (!get(handle) || slots_[handle.index].queue) return false;
        auto& slot = slots_[handle.index];
        slot.order.reset();
        // Retire exhausted slots rather than making an old handle valid again.
        if (slot.generation != std::numeric_limits<std::uint64_t>::max()) {
            ++slot.generation;
            slot.next = free_head_;
            free_head_ = handle.index;
        }
        return true;
    }

private:
    friend class OrderQueue;
    struct Slot {
        std::optional<Order> order;
        std::uint64_t generation{0};
        // The free list and a live queue never use the same slot at once.
        std::size_t next{0};
        std::size_t previous{0};
        const OrderQueue* queue{nullptr};
    };
    std::vector<Slot> slots_;
    std::size_t free_head_;
};

}  // namespace mercury
