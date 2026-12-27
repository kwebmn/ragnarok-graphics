#include "core/ai/put_in.hpp"
#include "test.hpp"

#include <algorithm>

using namespace uagfx::ai;

namespace {
constexpr double kPicture = 1024.0 * 1024;  // of a 256x256 texture

// The renderer's pictures 260 such take, one 0.6 ms, with `most` ms and `room` a picture
int pictures(double most, uint64_t room) {
    int left = 260, n = 0;
    while (left > 0 && n < 1000) {
        ++n;
        putin::Now now;
        now.mostMs = most;
        now.kept = 6u << 20;
        while (left > 0) {
            now.room = room - std::min(room, uint64_t(now.texels * putin::kBytesATexel));
            if (!putin::more(now, kPicture)) break;
            --left;
            now.texels += kPicture;
            now.ms += 0.6;
        }
    }
    return n;
}
}  // namespace

TEST(put_in_by_time) {
    CHECK_EQ(pictures(0.0, 64u << 20), 65);  // a busy renderer: as before
    CHECK(pictures(10.0, 128u << 20) <= 17);
    CHECK_EQ(pictures(10.0, 0), 65);  // no room left in the list: the least, its buffer grows as before
}

TEST(put_in_pause) {
    putin::Now now;
    now.pause = true;
    now.mostMs = 2.0;
    now.room = 64u << 20;
    CHECK(putin::more(now, kPicture));
    now.ms = 2.1;
    CHECK(!putin::more(now, kPicture));  // even the first four millions
    now.ms = 0.0;
    now.room = 1u << 20;
    CHECK(!putin::more(now, kPicture));
}

TEST(put_in_watch) {
    putin::Watch w;
    w.ready(-1, 10);
    w.ready(-1, 20);
    CHECK(!w.due(5000));  // the map not seen
    w.picture(100);
    w.plain(101);
    w.plain(102);
    w.ready(101, 300);
    w.ready(-1, 310);
    CHECK(!w.due(3000));  // one still plain
    w.ready(102, 700);
    CHECK(!w.due(2500));
    CHECK(w.due(2701));
    CHECK_EQ(w.before(), 2u);
    CHECK_EQ(w.after(), 3u);
    CHECK_EQ(w.seenPlain(), 2u);
    CHECK_EQ(int(w.lastMs()), 600);
    CHECK_EQ(int(w.plainMs()), 398);
    CHECK_EQ(int(w.plainMost()), 598);
    w.told();
    CHECK(!w.due(9000));
    w.map();
    CHECK_EQ(w.before(), 0u);
}
