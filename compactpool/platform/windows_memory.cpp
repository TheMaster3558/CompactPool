#ifdef _WIN32

#include <stdexcept>
#include <windows.h>


#include "memory.hpp"

void* compact::platform::allocateMemory(const std::size_t bytes) {
    if (bytes == 0) {
        throw std::invalid_argument("bytes must be > 0");
    }

    void* const memory = VirtualAlloc(
        nullptr,
        bytes,
        MEM_RESERVE | MEM_COMMIT,
        PAGE_READWRITE
    );

    if (memory == nullptr) {
        throw std::runtime_error("VirtualAlloc failed");
    }

    return memory;
}


void compact::platform::releaseMemory(void* const memory, std::size_t) noexcept {
    if (!VirtualFree(memory, 0, MEM_RELEASE)) {
        std::terminate();
    }
}

std::size_t compact::platform::getPageSize() {
    static const std::size_t pageSize = [] {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);

        return static_cast<std::size_t>(info.dwPageSize);
    }();

    return pageSize;
}

#endif
