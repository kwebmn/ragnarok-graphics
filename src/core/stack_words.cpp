#include "core/stack_words.hpp"

#include <algorithm>

namespace uagfx::stackwords {

Words readable(uint64_t stackTop, size_t most, AskFn ask) {
    Region r;
    if (!ask(stackTop, r)) return {};
    uint64_t from = stackTop;
    if (r.guard) {
        from = r.base + r.size;
        if (!ask(from, r)) return {};
    }
    const uint64_t end = r.base + r.size, blank = from - stackTop;
    if (!r.open || r.guard || end <= from || blank >= most) return {};
    return {size_t(blank), size_t(std::min<uint64_t>(most - blank, end - from))};
}

}  // namespace uagfx::stackwords
