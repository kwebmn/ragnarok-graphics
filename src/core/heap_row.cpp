#include "core/heap_row.hpp"

#include <algorithm>

namespace uagfx::heaprow {

uint64_t heapFor(uint64_t bytes, uint64_t toCome) {
    const uint64_t want = std::max(bytes, std::min(toCome, kMost));
    return (want + kBlock - 1) / kBlock * kBlock;
}

uint64_t Row::put(uint64_t bytes, uint64_t align) {
    const uint64_t at = from(align);
    used_ = at + bytes;
    return at;
}

}  // namespace uagfx::heaprow
