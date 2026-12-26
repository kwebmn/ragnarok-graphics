#include "core/heap_row.hpp"
#include "test.hpp"

#include <vector>

using namespace uagfx;

namespace {

constexpr uint64_t kKb = 1024, kMb = 1024 * 1024;

struct Block {
    size_t heap;
    uint64_t from, to;
};

// `sizes` laid as the renderer lays a world's textures: a heap made where the last one has no room
std::vector<Block> laid(const std::vector<uint64_t>& sizes, std::vector<uint64_t>& heaps, uint64_t align = 64 * kKb) {
    heaprow::Row row;
    std::vector<Block> out;
    for (size_t i = 0; i < sizes.size(); ++i) {
        if (!row.fits(sizes[i], align)) {
            uint64_t toCome = 0;
            for (size_t k = i; k < sizes.size(); ++k) toCome += sizes[k];
            heaps.push_back(heaprow::heapFor(sizes[i], toCome));
            row.begin(heaps.back());
        }
        const uint64_t at = row.put(sizes[i], align);
        out.push_back({heaps.empty() ? 0 : heaps.size() - 1, at, at + sizes[i]});
    }
    return out;
}

}  // namespace

// a world's textures one after another: none over another, all in their heaps, each at its place's round number
TEST(heap_row_lays_a_worlds_textures_apart) {
    std::vector<uint64_t> sizes;
    for (int i = 0; i < 770; ++i) sizes.push_back((uint64_t(i * 7919 % 13) + 1) * 64 * kKb);
    std::vector<uint64_t> heaps;
    const std::vector<Block> b = laid(sizes, heaps);
    uint64_t all = 0, made = 0;
    size_t over = 0, past = 0, crooked = 0;
    for (size_t i = 0; i < b.size(); ++i) {
        all += sizes[i];
        crooked += b[i].from % (64 * kKb) != 0;
        past += b[i].heap >= heaps.size() || b[i].to > heaps[b[i].heap];
        over += i && b[i].heap == b[i - 1].heap && b[i].from < b[i - 1].to;
        over += i && b[i].heap < b[i - 1].heap;
    }
    for (uint64_t h : heaps) made += h;
    CHECK_EQ(over, size_t(0));
    CHECK_EQ(past, size_t(0));
    CHECK_EQ(crooked, size_t(0));
    CHECK_EQ(heaps.size(), size_t((all + heaprow::kMost - 1) / heaprow::kMost));  // the system asked so few times
    CHECK(made >= all && made - all < 4 * kMb);                                   // next to nothing left empty
}

// a heap is as large as what still comes, never larger than kMost - but for one texture larger than that itself
TEST(heap_row_a_heap_as_large_as_needed) {
    CHECK_EQ(heaprow::heapFor(1 * kMb, 5 * kMb), 5 * kMb);
    CHECK_EQ(heaprow::heapFor(1 * kMb, 500 * kMb), heaprow::kMost);
    CHECK_EQ(heaprow::heapFor(3 * kMb, 0), 3 * kMb);  // what comes told too low
    CHECK_EQ(heaprow::heapFor(50 * kMb, 500 * kMb), 50 * kMb);
    CHECK_EQ(heaprow::heapFor(100 * kKb, 130 * kKb), 192 * kKb);  // heaps are of whole blocks of 64 KB
}

// the places by the texture's own round number, the heap's end kept
TEST(heap_row_round_numbers_and_the_end) {
    heaprow::Row row;
    CHECK(!row.fits(1, 1));  // no heap yet
    row.begin(256 * kKb);
    CHECK_EQ(row.put(4 * kKb, 4 * kKb), uint64_t(0));
    CHECK_EQ(row.put(4 * kKb, 4 * kKb), 4 * kKb);
    CHECK_EQ(row.put(64 * kKb, 64 * kKb), 64 * kKb);
    CHECK(row.fits(128 * kKb, 64 * kKb));
    CHECK(!row.fits(128 * kKb + 1, 64 * kKb));
    CHECK_EQ(row.put(1, 64 * kKb), 128 * kKb);
    CHECK(row.fits(64 * kKb, 64 * kKb));
    CHECK(!row.fits(127 * kKb, 64 * kKb));  // its room by where it would begin, not by what is left
    row.clear();                            // the heaps let go
    CHECK(!row.fits(1, 1));
}
