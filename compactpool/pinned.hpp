#pragma once

#include "handle.hpp"

namespace compact {
    template<typename T>
    class Pool;

    template<typename T>
    class Pinned {
    private:
        Pool<T>* pool;
        Handle handle;
        T* ptr;
    public:
        explicit Pinned(Pool<T>* pool, Handle handle, T* ptr) noexcept
            : pool(pool), handle(handle), ptr(ptr) {}

        ~Pinned() noexcept {
            if (pool) {
                pool->unpin(handle);
            }
        }

        Pinned(const Pinned&) = delete;
        Pinned& operator=(const Pinned&) = delete;

        Pinned(Pinned&& other) noexcept
            : pool(other.pool), handle(other.handle), ptr(other.ptr) {
                    other.pool = nullptr;
                    other.ptr = nullptr;
        }

        [[nodiscard]] T& operator*() const noexcept {
            return *ptr;
        }

        [[nodiscard]] T* operator->() const noexcept {
            return ptr;
        }
    };

}
