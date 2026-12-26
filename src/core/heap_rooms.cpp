#include "core/heap_rooms.hpp"

#include <algorithm>

namespace uagfx::heaprooms {

Room Rooms::take(uint64_t bytes) {
    if (!bytes || bytes > uint64_t(kBlocks) * kBlock) return {};
    const int need = int((bytes + kBlock - 1) / kBlock);
    for (size_t h = 0; h < heaps_.size(); ++h) {
        Heap& heap = heaps_[h];
        if (!heap.open || heap.most < need) continue;
        int run = 0, longest = 0;
        for (int k = 0; k < kBlocks; ++k) {
            run = bit(heap.taken, k) ? 0 : run + 1;
            longest = std::max(longest, run);
            if (run < need) continue;
            Room r;
            r.heap = int(h);
            r.first = k + 1 - need;
            r.count = need;
            for (int b = r.first; b <= k; ++b) {
                r.used = r.used || bit(heap.ever, b);
                heap.taken[b / 64] |= uint64_t(1) << (b % 64);
                heap.ever[b / 64] |= uint64_t(1) << (b % 64);
            }
            heap.count += need;
            taken_ += need;
            return r;
        }
        heap.most = longest;  // looked through whole: so much and no more
    }
    return {};
}

int Rooms::open() {
    size_t h = 0;
    while (h < heaps_.size() && heaps_[h].open) ++h;
    if (h == heaps_.size()) heaps_.emplace_back();
    heaps_[h] = Heap{};
    heaps_[h].open = true;
    return int(h);
}

void Rooms::give(const Room& r) {
    if (!r) return;
    Heap& heap = heaps_[size_t(r.heap)];
    for (int b = r.first; b < r.first + r.count; ++b) heap.taken[b / 64] &= ~(uint64_t(1) << (b % 64));
    heap.count -= r.count;
    heap.most = kBlocks;  // not looked through since
    taken_ -= r.count;
}

std::vector<int> Rooms::close(int spare) {
    std::vector<int> gone;
    for (size_t h = 0; h < heaps_.size(); ++h) {
        Heap& heap = heaps_[h];
        if (!heap.open || heap.count) continue;
        if (spare-- > 0) continue;
        heap.open = false;
        gone.push_back(int(h));
    }
    return gone;
}

int Rooms::heaps() const {
    return int(std::count_if(heaps_.begin(), heaps_.end(), [](const Heap& h) { return h.open; }));
}

}  // namespace uagfx::heaprooms
