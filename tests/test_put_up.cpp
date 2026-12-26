#include "core/put_up.hpp"
#include "test.hpp"

#include <algorithm>

using namespace uagfx;
using putup::Go;

namespace {
constexpr uint64_t kMb = 1ull << 20;

// The pictures a world of `pieces` of `bytes` each takes, a piece `ms` of the renderer's; `lists`: other lists begun,
// `mostMs`, `mostRoom`: the longest picture's time, the fullest list's upload
struct Run {
    int pictures = 0, lists = 0;
    double mostMs = 0.0;
    uint64_t mostRoom = 0;
};
Run run(int pieces, uint64_t bytes, double ms, bool seen, uint64_t buffer) {
    Run r;
    while (pieces > 0 && r.pictures < 100000) {
        ++r.pictures;
        putup::Now now;
        now.seen = seen;
        uint64_t used = 0;
        for (;;) {
            if (pieces <= 0) break;
            now.room = used < buffer ? buffer - used : 0;
            const Go go = putup::next(now, bytes);
            if (go == Go::Stop) break;
            if (go == Go::AnotherList) {
                ++r.lists;
                used = 0, now.inList = 0;
                continue;
            }
            --pieces;
            used += bytes, now.ms += ms;
            ++now.inList;
            r.mostRoom = std::max(r.mostRoom, used);
        }
        r.mostMs = std::max(r.mostMs, now.ms);
    }
    return r;
}
}  // namespace

// 3.0.27-beta.69: with the map in the picture a new world goes up by the renderer's time - a few ms of it, never the
// whole of a list's room, which the picture's own textures and vertices need
TEST(put_up_seen_by_the_time) {
    const Run quick = run(200, kMb, 0.25, true, 32 * kMb);  // 4 GB a second
    CHECK(quick.mostMs >= putup::kSeenMs && quick.mostMs < putup::kSeenMs + 0.26);
    CHECK_EQ(quick.pictures, 13);  // 16 MB a picture
    CHECK_EQ(quick.lists, 0);
    const Run slow = run(200, kMb, 1.0, true, 32 * kMb);
    CHECK_EQ(slow.pictures, 50);
    const Run full = run(200, kMb, 0.01, true, 32 * kMb);  // time to spare, no room
    CHECK_EQ(full.lists, 0);
    CHECK(full.mostRoom <= 32 * kMb - putup::kKept);
    CHECK(full.mostRoom > 32 * kMb - putup::kKept - kMb);
}

// under the loading picture - most of it at once, a list after another
TEST(put_up_under_the_loading_picture) {
    const Run r = run(200, kMb, 0.2, false, 32 * kMb);
    CHECK_EQ(r.pictures, 1);  // 40 ms of a tenth of a second
    CHECK(r.mostRoom <= 32 * kMb - putup::kKept);
    CHECK(r.lists >= 7 && r.lists <= 8);
    const Run slow = run(200, kMb, 1.0, false, 32 * kMb);
    CHECK(slow.mostMs >= putup::kLoadingMs && slow.mostMs < putup::kLoadingMs + 1.01);
    CHECK_EQ(slow.pictures, 2);
}

// a piece at least a picture, however long it takes and however little room there is
TEST(put_up_a_piece_at_least) {
    CHECK_EQ(run(10, kMb, 30.0, true, 32 * kMb).pictures, 10);
    CHECK_EQ(run(10, kMb, 110.0, false, 32 * kMb).pictures, 10);
    CHECK_EQ(run(10, 40 * kMb, 0.1, true, 32 * kMb).pictures, 10);  // (the buffer grows for it)
    const Run big = run(10, 40 * kMb, 0.1, false, 32 * kMb);       // each into a list of its own, none left empty
    CHECK_EQ(big.pictures, 1);
    CHECK_EQ(big.lists, 9);
    putup::Now none;
    none.room = 0;
    CHECK(putup::next(none, kMb) == Go::Put);
}
