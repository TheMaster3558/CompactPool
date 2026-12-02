#pragma once
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

#include "platform/memory.hpp"


namespace compact {

    template <typename T>
    class Slab {
    private:
        static constexpr uint32_t INVALID_OWNER = UINT32_MAX;

        std::byte* data = nullptr;
        std::size_t mappedBytes = 0;

        std::vector<uint32_t> freeSlots;
        std::vector<bool> occupied;
        std::vector<uint32_t> owners;
        uint32_t pinnedSlots = 0;

    public:
        explicit Slab(uint32_t capacity)
            : freeSlots(capacity), occupied(capacity, false), owners(capacity, INVALID_OWNER) {
            std::iota(freeSlots.begin(), freeSlots.end(), 0u);

            if (capacity > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
                throw std::overflow_error("Slab size overflow");
            }
            if (platform::getPageSize() % alignof(T) != 0) {
                throw std::invalid_argument("Invalid alignment");
            }

            mappedBytes = platform::roundUpToPageSize(capacity * sizeof(T));
            data = static_cast<std::byte*>(platform::allocateMemory(mappedBytes));
        }

        ~Slab() noexcept {
            for (std::size_t i = 0; i < occupied.size(); i++) {
                if (occupied[i]) {
                    std::destroy_at(ptr(i));
                }
            }

            if (data != nullptr) {
                platform::releaseMemory(data, mappedBytes);
            }
        }

        Slab(const Slab&) = delete;
        Slab& operator=(const Slab&) = delete;
        Slab(Slab&&) = delete;
        Slab& operator=(Slab&&) = delete;

        [[nodiscard]] T* ptr(const uint32_t slot) noexcept {
            return reinterpret_cast<T*>(data + slot * sizeof(T));
        }

        [[nodiscard]] const T* ptr(const uint32_t slot) const noexcept {
            return reinterpret_cast<const T*>(data + slot * sizeof(T));
        }

        [[nodiscard]] uint32_t allocateSlot(const uint32_t entryIndex) {
            if (freeSlots.empty()) {
                throw std::runtime_error("No slots remaining");
            }

            const uint32_t slot = freeSlots.back();
            occupied[slot] = true;
            owners[slot] = entryIndex;
            freeSlots.pop_back();
            return slot;
        }

        bool freeSlot(const uint32_t slot) {
            if (slot >= occupied.size()) {
                throw std::runtime_error("Invalid slot");
            }
            if (!occupied[slot]) {
                return false;
            }

            occupied[slot] = false;
            owners[slot] = INVALID_OWNER;
            freeSlots.push_back(slot);
            return true;
        }

        template <typename... Args>
        T* construct_at(const uint32_t slot, Args&&... args) {
            return std::construct_at(ptr(slot), std::forward<Args>(args)...);
        }

        void destroy_at(const uint32_t slot) {
            std::destroy_at(ptr(slot));
        }

        [[nodiscard]] uint32_t getOwner(const uint32_t slot) const noexcept {
            return owners[slot];
        }

        [[nodiscard]] bool isOccupied(const uint32_t slot) const noexcept {
            return occupied[slot];
        }

        [[nodiscard]] bool isFull() const noexcept {
            return freeSlots.empty();
        }

        [[nodiscard]] bool isEmpty() const noexcept {
            return freeSlots.size() == occupied.size();
        }

        [[nodiscard]] uint32_t getCapacity() const noexcept {
            return occupied.size();
        }

        [[nodiscard]] uint32_t liveCount() const noexcept {
            return occupied.size() - freeSlots.size();
        }

        [[nodiscard]] std::size_t getMappedBytes() const noexcept {
            return mappedBytes;
        }

        void incrementPinnedSlots() noexcept {
            pinnedSlots++;
        }

        void decrementPinnedSlots() noexcept {
            pinnedSlots--;
        }

        [[nodiscard]] bool isMovable() const noexcept {
            return liveCount() > pinnedSlots;
        }
    };

}
