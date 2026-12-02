#pragma once

#include <cstdint>

namespace compact {

    struct Handle {
        uint32_t index;
        uint32_t generation;
    };

    struct Entry {
        uint32_t slab = 0;
        uint32_t slot = 0;
        uint32_t generation = 0;
        bool alive = false;
        uint32_t pinCount = 0;
    };

}