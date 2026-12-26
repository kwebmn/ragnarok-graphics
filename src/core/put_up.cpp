#include "core/put_up.hpp"

namespace uagfx::putup {

Go next(const Now& now, uint64_t bytes) {
    if (now.ms >= (now.seen ? kSeenMs : kLoadingMs)) return Go::Stop;
    // the first into a list whatever its size: a world comes up on the slowest computer too
    if (now.inList == 0 || now.room >= bytes + kKept) return Go::Put;
    return now.seen ? Go::Stop : Go::AnotherList;
}

}  // namespace uagfx::putup
