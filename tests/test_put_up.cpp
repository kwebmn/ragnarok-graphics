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
        now.first = !seen;
        if (!seen) now.most = putup::kFirstMs;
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

// in the map's first picture - most of it at once, a list after another
TEST(put_up_in_the_first_picture) {
    const Run r = run(200, kMb, 0.2, false, 32 * kMb);
    CHECK_EQ(r.pictures, 1);  // 40 ms of a tenth of a second
    CHECK(r.mostRoom <= 32 * kMb - putup::kKept);
    CHECK(r.lists >= 7 && r.lists <= 8);
    const Run slow = run(200, kMb, 1.0, false, 32 * kMb);
    CHECK(slow.mostMs >= putup::kFirstMs && slow.mostMs < putup::kFirstMs + 1.01);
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

// 3.0.27-beta.70 (F173): how much of its time a picture gives the pieces - the map's first one a tenth of a second
TEST(put_up_time_of_the_first_picture) {
    CHECK_EQ(putup::mostMs(1, 16.7, 4.0), putup::kFirstMs);
    CHECK_EQ(putup::mostMs(1, 0.0, 0.0), putup::kFirstMs);
    // none with the map's ground yet: a loading picture, or the camera where the game draws none - for as long as that
    CHECK_EQ(putup::mostMs(0, 0.0, 0.0), putup::kSeenMs);
    CHECK_EQ(putup::mostMs(0, 300.0, 5.0), putup::kMostSeenMs);
}

// with the map in the picture: of the time the picture before it left over the most, never less than a few ms, never
// so much that a picture is late for it
TEST(put_up_time_of_a_picture_by_what_is_over) {
    const double limited = putup::mostMs(2, 1000.0 / 60.0, 4.5);  // 60 a second by the limit, 4.5 ms of work
    CHECK(limited > 8.0 && limited < 9.0);
    CHECK(limited + 4.5 < 1000.0 / 60.0);
    CHECK_EQ(putup::mostMs(3, 40.0, 5.0), putup::kMostSeenMs);  // the game's own thread is the slow one
    CHECK_EQ(putup::mostMs(3, 22.0, 21.0), putup::kSeenMs);     // the renderer is
    CHECK_EQ(putup::mostMs(3, 7.0, 4.0), putup::kSeenMs);       // 144 a second
    const double some = putup::mostMs(50, 12.0, 4.0);
    CHECK(some > 5.5 && some < 5.7);
    // nothing known of the picture before it (the counters begun anew)
    CHECK_EQ(putup::mostMs(2, 0.0, 0.0), putup::kSeenMs);
    CHECK_EQ(putup::mostMs(2, 0.0, 900.0), putup::kSeenMs);
}

// a picture's pieces go up for as long as it was given
TEST(put_up_as_long_as_given) {
    putup::Now now;
    now.room = 1ull << 30;
    now.inList = 1;
    now.most = 8.0;
    now.ms = 7.9;
    CHECK(putup::next(now, kMb) == Go::Put);
    now.ms = 8.0;
    CHECK(putup::next(now, kMb) == Go::Stop);
    now.most = 0.0, now.ms = 0.0, now.inList = 0;  // all of it spent on others before
    CHECK(putup::next(now, kMb) == Go::Stop);
}

// the looks' thread behind: what goes up now is looked at by the renderer's own - not past a picture's first piece,
// not in the map's first picture either
TEST(put_up_waits_for_the_looks_thread) {
    for (const bool first : {false, true}) {
        putup::Now now;
        now.first = first;
        now.most = putup::kFirstMs;
        now.room = 32u << 20;
        now.behind = true;
        CHECK(putup::next(now, 1u << 20) == putup::Go::Put);  // one a picture at least
        now.inList = 1;
        CHECK(putup::next(now, 1u << 20) == putup::Go::Stop);
        now.behind = false;
        CHECK(putup::next(now, 1u << 20) == putup::Go::Put);
    }
}

// 3.0.27-beta.71 (F176; .70 on TestHD 26.12: not one of 16 loads had put anything up in its pauses - the world of the
// map before stood whole on the card, the next one read already and not taken till the map's first picture): what the
// renderer has to do between the game's messages while a map loads
TEST(put_up_pauses_of_a_load) {
    putup::Pause p;
    p.loading = p.wanted = p.coming = true;
    p.up = true;  // the world of the map before
    CHECK(putup::uses(p));  // read, or on its way from the reader: taken the moment it is there
    p.coming = false;
    CHECK(!putup::uses(p));  // none to come: a map of no file
    p.taken = true;
    CHECK(!putup::uses(p));  // this map's, whole on the card (or refused by it)
    p.up = false;
    CHECK(putup::uses(p));  // on its way up
    p.wanted = false;
    CHECK(!putup::uses(p));  // «Своя земля» off, no ring in this view
    p.wanted = true, p.loading = false;
    CHECK(!putup::uses(p));  // the map in the picture: each picture its share
    p.taken = false, p.coming = true;
    CHECK(!putup::uses(p));
}

// 3.0.28-beta.47: a big buffer of the card's not made in a picture that has put pieces up already
TEST(put_up_the_long_ones_apart) {
    putup::Now now;
    CHECK(!putup::apart(now));  // the first of its picture: here
    now.ms = 6.0, now.inList = 3;
    CHECK(putup::apart(now));
    now.ms = 0.1, now.inList = 1;  // a pause of the load's: the game's own already in the list
    CHECK(!putup::apart(now));
    now.ms = 6.0;
    now.first = true;  // the map's first picture: all of it, no one sees it come later
    CHECK(!putup::apart(now));
}

// 3.0.29-beta.43: the strips over the game's ground's seams wait for our own ground in the 3D view - they are worked
// out anew each picture the camera moves (Morroc after a teleport: 21 pictures of 31-136 ms in 2.3 s)
TEST(put_up_the_own_ground_comes_soon) {
    putup::Coming c;
    c.wide = c.wanted = true;
    CHECK(!putup::comesSoon(c));  // a map of no file, or «Своя земля» not made for it: the game's ground stays
    c.reading = true;
    CHECK(putup::comesSoon(c));
    c.reading = false, c.read = true;
    CHECK(putup::comesSoon(c));  // read, on its way up
    c.up = true;
    CHECK(!putup::comesSoon(c));
    c.up = false, c.refused = true;
    CHECK(!putup::comesSoon(c));  // the card has no room for it: the game's ground stays, its seams with it
    c.refused = false, c.wide = false;
    CHECK(!putup::comesSoon(c));  // from above: 5 ms, close to the eye - as ever
    c.wide = true, c.wanted = false;
    CHECK(!putup::comesSoon(c));  // «Своя земля» off
    c.wanted = true, c.reading = true, c.refused = true, c.read = false;
    CHECK(putup::comesSoon(c));  // the map before was refused, this one is being read
}
