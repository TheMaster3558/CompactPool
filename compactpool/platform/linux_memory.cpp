#ifdef __linux__
#include <stdexcept>

#include <sys/mman.h>
#include <unistd.h>

#include "memory.hpp"

void* compact::platform::allocateMemory(const std::size_t bytes) {
    if (bytes == 0) {
        throw std::invalid_argument("bytes must be > 0");
    }

    void* const memory = mmap(
        nullptr,
        bytes,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );

    if (memory == MAP_FAILED) {
        throw std::runtime_error("mmap failed");
    }

    return memory;
}

void compact::platform::releaseMemory(void* const memory, const std::size_t bytes) noexcept {
    if (munmap(memory, bytes) != 0) {
        std::terminate();
    }
}


std::size_t compact::platform::getPageSize() {
    static const std::size_t pageSize = [] {
        const long size = sysconf(_SC_PAGESIZE);

        if (size <= 0) {
            throw std::runtime_error(
                "Cannot determine page size"
            );
        }

        return static_cast<std::size_t>(size);
    }();

    return pageSize;
}


#endif
