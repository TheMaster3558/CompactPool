#pragma once
#include <cstddef>

namespace compact::platform {

    [[nodiscard]] void* allocateMemory(std::size_t bytes);
    void releaseMemory(void* memory, std::size_t bytes) noexcept;
    [[nodiscard]] std::size_t getPageSize();

    [[nodiscard]] inline std::size_t roundUpToPageSize(const std::size_t bytes) {
        const std::size_t pageSize = getPageSize();
        const std::size_t remainder = bytes % pageSize;
        if (remainder == 0) {
            return bytes;
        }

        const std::size_t padding = pageSize - remainder;
        return bytes + padding;
    }

}
