#pragma once

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "compactor.hpp"
#include "handle.hpp"
#include "slab.hpp"
#include "pinned.hpp"


namespace compact {

    template <typename T>
    class Pool {
    private:
        static constexpr uint32_t INVALID_SLAB = UINT32_MAX;
        uint32_t slotsPerSlab = 256;

        std::vector<Entry> entries;
        std::vector<uint32_t> freeEntries;
        std::vector<std::unique_ptr<Slab<T>>> slabs;

        [[nodiscard]] uint32_t findOrCreateSlab() {
            uint32_t emptySlab = INVALID_SLAB;

            for (std::size_t slab = 0; slab < slabs.size(); slab++) {
                if (!slabs[slab]) {
                    // reclaim a freed slab instead of pushing to the end of slabs
                    if (emptySlab == INVALID_SLAB) {
                        emptySlab = slab;
                    }
                    continue;
                }

                if (!slabs[slab]->isFull()) {
                    return slab;
                }
            }

            if (slabs.size() >= std::numeric_limits<uint32_t>::max()) {
                throw std::length_error("Too many slabs");
            }

            auto slab = std::make_unique<Slab<T>>(slotsPerSlab);

            if (emptySlab != INVALID_SLAB) {
                slabs[emptySlab] = std::move(slab);
                return emptySlab;
            }

            slabs.push_back(std::move(slab));
            return slabs.size() - 1;
        }

        [[nodiscard]] bool moveObject(const uint32_t sourceSlab, const uint32_t sourceSlot,
                                      const uint32_t destinationSlab) {
            Slab<T>& source = *slabs[sourceSlab];
            Slab<T>& destination = *slabs[destinationSlab];

            const uint32_t entryIndex = source.getOwner(sourceSlot);
            Entry& ownerEntry = entries[entryIndex];

            if (ownerEntry.pinCount > 0) {
                return false;
            }

            const uint32_t destinationSlot = destination.allocateSlot(entryIndex);
            destination.construct_at(destinationSlot, std::move(*source.ptr(sourceSlot)));

            ownerEntry.slab = destinationSlab;
            ownerEntry.slot = destinationSlot;

            source.destroy_at(sourceSlot);
            source.freeSlot(sourceSlot);

            return true;
        }

        [[nodiscard]] std::pair<uint32_t, uint32_t> findSlabPair() const noexcept {
            std::pair<uint32_t, uint32_t> pair{INVALID_SLAB, INVALID_SLAB};

            uint32_t minCount = UINT32_MAX;
            uint32_t maxCount = 0;

            for (uint32_t i = 0; i < slabs.size(); ++i) {
                if (!slabs[i]) {
                    continue;
                }

                Slab<T>& slab = *slabs[i];
                const uint32_t count = slab.liveCount();

                if (count == 0 || slab.isFull()) {
                    continue;
                }

                if (count > maxCount) {
                    maxCount = count;
                    pair.second = i;
                }

                if (count < minCount && slab.isMovable()) {
                    minCount = count;
                    pair.first = i;
                }
            }

            if (minCount >= maxCount) {
                return {INVALID_SLAB, INVALID_SLAB};
            }

            return pair;
        }

        void releaseEmptySlabs(CompactResult& result) noexcept {
            for (std::size_t slab = 0; slab < slabs.size(); slab++) {
                if (!slabs[slab] || !slabs[slab]->isEmpty()) {
                    continue;
                }

                result.bytesReleased += slabs[slab]->getCapacity() * sizeof(T);
                slabs[slab].reset();
                result.slabsReleased++;
            }
        }

    public:
        Pool() = default;

        explicit Pool(uint32_t slabCapacity) : slotsPerSlab(slabCapacity) {
            if (slabCapacity <= 0) {
                throw std::invalid_argument("Slab capacity must be positive");
            }
        }

        [[nodiscard]] uint32_t slabCapacity() const noexcept {
            return slotsPerSlab;
        }

        template <typename... Args>
        [[nodiscard]] Handle create(Args&&... args) {
            uint32_t slab = findOrCreateSlab();

            if (freeEntries.empty()) {
                if (entries.size() >= std::numeric_limits<uint32_t>::max()) {
                    throw std::length_error("Too many pool entries");
                }
                freeEntries.push_back(entries.size());
                entries.emplace_back();
            }

            uint32_t index = freeEntries.back();
            freeEntries.pop_back();

            uint32_t slot = slabs[slab]->allocateSlot(index);
            try {
                slabs[slab]->construct_at(slot, std::forward<Args>(args)...);
            } catch (...) {
                slabs[slab]->freeSlot(slot);
                freeEntries.push_back(index);
                throw;
            }

            Entry& entry = entries[index];
            entry.slab = slab;
            entry.slot = slot;
            entry.alive = true;

            return {index, entry.generation};
        }

        [[nodiscard]] bool valid(const Handle h) const noexcept {
            return h.index < entries.size() && entries[h.index].generation == h.generation &&
                entries[h.index].alive;
        }

        [[nodiscard]] bool erase(Handle h) {
            if (!valid(h)) {
                return false;
            }

            Entry& entry = entries[h.index];
            if (entry.pinCount > 0) {
                return false;
            }

            slabs[entry.slab]->destroy_at(entry.slot);
            slabs[entry.slab]->freeSlot(entry.slot);

            entry.alive = false;
            entry.generation++;
            freeEntries.push_back(h.index);
            return true;
        }

        [[nodiscard]] Pinned<T> pin(Handle h) {
            if (!valid(h)) {
                throw std::invalid_argument("Invalid handle");
            }

            Entry& entry = entries[h.index];
            std::size_t slab = entry.slab;
            std::size_t slot = entry.slot;
            if (entry.pinCount++ == 0) {
                slabs[slab]->incrementPinnedSlots();
            }
            return Pinned<T>(this, h, slabs[slab]->ptr(slot));
        }

        void unpin(Handle h) {
            if (!valid(h)) {
                throw std::invalid_argument("Invalid handle");
            }

            Entry& entry = entries[h.index];

            if (--entry.pinCount == 0) {
                slabs[entry.slab]->decrementPinnedSlots();
            }
        }

        [[nodiscard]] CompactResult compact(CompactOptions options = {}) {
            static_assert(std::is_nothrow_move_constructible_v<T>,
                "Compaction requires noexcept move construction");

            static_assert(std::is_nothrow_destructible_v<T>,
                "Compaction requires noexcept destruction");

            CompactResult result{};

            while (result.objectsMoved < options.maxMoves) {
                auto [sourceIndex, destinationIndex] = findSlabPair();

                if (sourceIndex == INVALID_SLAB) {
                    break;
                }

                Slab<T>& source = *slabs[sourceIndex];
                Slab<T>& destination = *slabs[destinationIndex];

                for (uint32_t slot = 0;
                     slot < source.getCapacity() &&
                     result.objectsMoved < options.maxMoves &&
                     !destination.isFull() &&
                     !source.isEmpty();
                     ++slot) {

                    if (!source.isOccupied(slot)) {
                        continue;
                    }

                    if (moveObject(sourceIndex, slot, destinationIndex)) {
                        ++result.objectsMoved;
                    }
                }
            }

            releaseEmptySlabs(result);
            return result;
        }
    };

}
