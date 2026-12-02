#pragma once
#include <cstddef>
#include <cstdint>

namespace compact {

    struct CompactOptions {
        uint32_t maxMoves = 100;
    };

    struct CompactResult {
        uint32_t objectsMoved = 0;
        uint32_t slabsReleased = 0;
        std::size_t bytesReleased = 0;
    };

}