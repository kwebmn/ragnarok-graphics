#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

#include "core/heap_rooms.hpp"
#include "test.hpp"

using namespace uagfx;
using heaprooms::kBlock;
using heaprooms::kBlocks;
using heaprooms::Room;
using heaprooms::Rooms;

// 3.0.27-beta.73 (F176)
TEST(heap_rooms_none_without_a_heap) {
    Rooms r;
    CHECK(!r.take(1));
    r.give(Room{});  // a texture with memory of its own let go
    CHECK_EQ(r.heaps(), 0);
    CHECK_EQ(r.open(), 0);
    CHECK_EQ(r.heaps(), 1);
    const Room a = r.take(1);
    CHECK(bool(a));
    CHECK(a.heap == 0 && a.first == 0 && a.count == 1 && !a.used);
    CHECK_EQ(a.at(), uint64_t(0));
    CHECK_EQ(r.blocks(), 1);
}

TEST(heap_rooms_whole_blocks_one_after_another) {
    Rooms r;
    r.open();
    CHECK_EQ(r.take(kBlock).count, 1);
    const Room b = r.take(kBlock + 1);
    CHECK(b.first == 1 && b.count == 2);
    CHECK_EQ(b.at(), kBlock);
    const Room c = r.take(3 * kBlock);
    CHECK(c.first == 3 && c.count == 3);
    CHECK_EQ(r.blocks(), 6);
    CHECK(!r.take(0));  // no such texture
    CHECK(!r.take(uint64_t(kBlocks) * kBlock + 1));  // more than a heap
    CHECK(!r.take(~uint64_t(0)));                    // the system's word for no such texture
    CHECK_EQ(r.blocks(), 6);
}

TEST(heap_rooms_a_place_let_go_is_the_next_ones) {
    Rooms r;
    r.open();
    const Room a = r.take(4 * kBlock), b = r.take(4 * kBlock), c = r.take(4 * kBlock);
    CHECK(!a.used && !b.used && !c.used);
    r.give(b);
    CHECK_EQ(r.blocks(), 8);
    const Room d = r.take(5 * kBlock);  // does not fit there: past the last
    CHECK(d.first == 12 && !d.used);
    const Room e = r.take(3 * kBlock);
    CHECK(e.first == 4 && e.used);  // what lay there is another's
    const Room f = r.take(2 * kBlock);
    CHECK(f.first == 17 && !f.used);
    const Room g = r.take(kBlock);
    CHECK(g.first == 7 && g.used);
    // half of it new, half of it another's: another's
    r.give(f);
    const Room h = r.take(3 * kBlock);
    CHECK(h.first == 17 && h.used);
}

TEST(heap_rooms_a_run_goes_over_the_words) {
    Rooms r;
    r.open();
    const Room a = r.take(60 * kBlock), b = r.take(10 * kBlock), c = r.take(186 * kBlock);
    CHECK(a.first == 0 && b.first == 60 && c.first == 70);
    CHECK_EQ(r.blocks(), kBlocks);
    CHECK(!r.take(1));  // full to the last block
    r.give(b);
    CHECK(!r.take(11 * kBlock));
    const Room d = r.take(10 * kBlock);
    CHECK(d.first == 60 && d.count == 10 && d.used);
    r.give(c);
    const Room e = r.take(186 * kBlock);
    CHECK(e.first == 70 && e.count == 186);
    r.give(a);
    r.give(d);
    CHECK_EQ(r.take(70 * kBlock).first, 0);  // two let go side by side: one place
}

TEST(heap_rooms_the_first_heap_with_room) {
    Rooms r;
    r.open();
    const Room a = r.take(200 * kBlock);
    CHECK(!r.take(100 * kBlock));
    CHECK_EQ(r.open(), 1);
    const Room b = r.take(100 * kBlock);
    CHECK_EQ(b.heap, 1);
    CHECK_EQ(r.take(20 * kBlock).heap, 0);  // still room in the first
    r.give(a);
    CHECK_EQ(r.take(100 * kBlock).heap, 0);
    CHECK_EQ(r.take(100 * kBlock).heap, 0);
    CHECK_EQ(r.take(100 * kBlock).heap, 1);
}

TEST(heap_rooms_an_empty_heap_goes_back) {
    Rooms r;
    for (int k = 0; k < 4; ++k) r.open();
    std::vector<Room> all;
    for (int k = 0; k < 4; ++k) all.push_back(r.take(uint64_t(kBlocks) * kBlock));
    for (int k = 0; k < 4; ++k) CHECK_EQ(all[size_t(k)].heap, k);
    CHECK(r.close(0).empty());
    r.give(all[1]);
    r.give(all[3]);
    CHECK(r.close(2).empty());  // two to spare
    CHECK(r.close(1) == std::vector<int>({3}));  // the later one goes
    CHECK_EQ(r.heaps(), 3);
    CHECK(!r.take(0));
    CHECK_EQ(r.take(kBlock).heap, 1);
    CHECK(!r.take(uint64_t(kBlocks) * kBlock));  // nothing is taken from a closed one
    CHECK_EQ(r.open(), 3);  // its number again
    const Room again = r.take(uint64_t(kBlocks) * kBlock);
    CHECK(again.heap == 3 && !again.used);  // new memory: the system's zeros
    r.give(again);
    r.give(all[0]);
    CHECK(r.close(0) == std::vector<int>({0, 3}));
    CHECK(r.close(0).empty());  // once
    CHECK_EQ(r.heaps(), 2);
}

// 3.0.27-beta.74: a map left empties its heaps, and the next one's pictures come in the seconds after it
TEST(heap_rooms_an_empty_heap_waits_a_while) {
    Rooms r;
    for (int k = 0; k < 3; ++k) r.open();
    const uint64_t whole = uint64_t(kBlocks) * kBlock;
    const Room a = r.take(whole), b = r.take(whole), c = r.take(whole);
    CHECK(a.heap == 0 && b.heap == 1 && c.heap == 2);
    for (int k = 0; k < 5; ++k) CHECK(r.close(0, 3).empty());  // full ones do not wait for anything
    r.give(a);
    r.give(b);
    CHECK(r.close(0, 3).empty());
    CHECK(r.close(0, 3).empty());
    const Room d = r.take(kBlock);
    CHECK_EQ(d.heap, 0);
    r.give(d);  // taken from in between: its while begins anew
    CHECK(r.close(0, 3) == std::vector<int>({1}));
    CHECK(r.close(0, 3).empty());
    CHECK(r.close(0, 3) == std::vector<int>({0}));
    CHECK_EQ(r.heaps(), 1);
    // one opened under an old number has not waited yet
    CHECK_EQ(r.open(), 0);
    CHECK(r.close(0, 3).empty());
    CHECK(r.close(0, 3).empty());
    CHECK(r.close(0, 3) == std::vector<int>({0}));
    // and one to spare stays however long
    CHECK_EQ(r.open(), 0);
    for (int k = 0; k < 9; ++k) CHECK(r.close(1, 3).empty());
    CHECK_EQ(r.heaps(), 2);
}

// Two thousand comings and goings as the game's: no block is ever two textures', none is lost
TEST(heap_rooms_no_block_is_two_textures) {
    Rooms r;
    std::mt19937 rng(7);
    struct Held {
        Room room;
    };
    std::vector<Held> held;
    std::vector<std::vector<int>> owner;  // by heap and block: which texture, -1 none
    std::vector<std::vector<char>> ever;
    int serial = 0;
    size_t mostHeaps = 0;
    for (int step = 0; step < 6000; ++step) {
        const bool more = held.size() < 40 || (held.size() < 400 && rng() % 2);
        if (more) {
            const uint64_t bytes = (uint64_t(1) << (12 + rng() % 11)) + rng() % 5000;
            Room x = r.take(bytes);
            if (!x) {
                const int h = r.open();
                CHECK(h >= 0);
                if (h < 0) return;
                if (size_t(h) >= owner.size()) owner.resize(size_t(h) + 1), ever.resize(size_t(h) + 1);
                owner[size_t(h)].assign(kBlocks, -1);
                ever[size_t(h)].assign(kBlocks, 0);
                x = r.take(bytes);
            }
            CHECK(bool(x));
            if (!x) return;
            CHECK(x.first >= 0 && x.first + x.count <= kBlocks);
            CHECK(uint64_t(x.count) * kBlock >= bytes && uint64_t(x.count - 1) * kBlock < bytes);
            bool wasUsed = false;
            for (int b = x.first; b < x.first + x.count; ++b) {
                CHECK_EQ(owner[size_t(x.heap)][size_t(b)], -1);
                owner[size_t(x.heap)][size_t(b)] = serial;
                wasUsed = wasUsed || ever[size_t(x.heap)][size_t(b)];
                ever[size_t(x.heap)][size_t(b)] = 1;
            }
            CHECK_EQ(x.used, wasUsed);
            ++serial;
            held.push_back({x});
        } else {
            const size_t k = rng() % held.size();
            const Room x = held[k].room;
            for (int b = x.first; b < x.first + x.count; ++b) owner[size_t(x.heap)][size_t(b)] = -1;
            r.give(x);
            held[k] = held.back();
            held.pop_back();
        }
        if (step % 50 == 49)
            for (int h : r.close(1))
                for (int b = 0; b < kBlocks; ++b) CHECK_EQ(owner[size_t(h)][size_t(b)], -1);
        int blocks = 0;
        for (const Held& h : held) blocks += h.room.count;
        CHECK_EQ(r.blocks(), blocks);
        mostHeaps = std::max(mostHeaps, size_t(r.heaps()));
    }
    for (const Held& h : held) r.give(h.room);
    CHECK_EQ(r.blocks(), 0);
    CHECK(mostHeaps > 3);
    r.close(0);
    CHECK_EQ(r.heaps(), 0);
}

// 3.0.27-beta.74: an AI picture of 1024x1024 with its levels is 86 blocks - two of them in 256, a third of the heap
// standing empty; a heap of six is six, nothing over
TEST(heap_rooms_a_heap_of_so_many_pictures) {
    constexpr uint64_t kPicture = 86 * kBlock;
    CHECK_EQ(heaprooms::blocksOf(kPicture, 6), 516);
    CHECK_EQ(heaprooms::blocksOf(kPicture - 1, 6), 516);  // whole blocks each
    CHECK_EQ(heaprooms::blocksOf(kPicture + 1, 6), 522);
    CHECK_EQ(heaprooms::blocksOf(0, 6), kBlocks);  // the card gives no size: as the others
    CHECK_EQ(heaprooms::blocksOf(~uint64_t(0), 6), kBlocks);
    CHECK_EQ(heaprooms::blocksOf(heaprooms::kAlone, 6), kBlocks);  // it has memory of its own
    Rooms r(516);
    CHECK_EQ(r.size(), 516);
    CHECK_EQ(Rooms().size(), kBlocks);
    CHECK_EQ(r.open(), 0);
    CHECK(!r.take(516 * kBlock + 1));
    std::vector<Room> all;
    for (int k = 0; k < 6; ++k) {
        all.push_back(r.take(kPicture));
        CHECK(all.back().heap == 0 && all.back().first == k * 86 && !all.back().used);
    }
    CHECK_EQ(r.blocks(), 516);
    CHECK(!r.take(1));  // full to its last block
    r.give(all[5]);
    const Room last = r.take(kPicture);
    CHECK(last.heap == 0 && last.first == 430 && last.used);
    for (int k = 0; k < 5; ++k) r.give(all[size_t(k)]);
    r.give(last);
    const Room whole = r.take(516 * kBlock);
    CHECK(whole.heap == 0 && whole.first == 0 && whole.count == 516 && whole.used);
    r.give(whole);
    CHECK(r.close(0) == std::vector<int>({0}));
    CHECK_EQ(r.open(), 0);
    const Room anew = r.take(516 * kBlock);
    CHECK(anew.heap == 0 && anew.count == 516 && !anew.used);  // new memory, and whole at once
}
