#include <cstdint>
#include <vector>

#include "core/first_use.hpp"
#include "test.hpp"

using namespace uagfx;
using firstuse::Made;
using firstuse::toClear;
using Ids = std::vector<uint32_t>;

namespace {

struct Scene {
    FrameRecord rec;
    std::vector<uint32_t> texels = std::vector<uint32_t>(64 * 64, 0xFF336699u);
    uint32_t state = rec.addState(DrawSetup{});

    void write(uint32_t id, uint32_t level, int left, int top, int right, int bottom) {
        rec.upload(id, level, Rect{left, top, right, bottom}, texels.data());
    }
    void draw(uint32_t first, uint32_t second = 0, uint32_t twin = 0, uint32_t sharp = 0) {
        DrawCmd d;
        d.state = state;
        d.texture[0] = first;
        d.texture[1] = second;
        d.twin = twin;
        d.sharpArt = sharp;
        d.fvf = d3d7::FVF_TL1;
        d.primitive = d3d7::PT_TRIANGLELIST;
        const std::vector<uint8_t> corners(FrameRecord::stride(d.fvf) * 3);
        rec.draw(d, corners.data(), 3, nullptr, 0);
    }
};

}  // namespace

// 3.0.27-beta.73 (F176)
TEST(first_use_written_whole_and_drawn) {
    Scene s;
    s.write(7, 0, 0, 0, 32, 16);
    s.draw(7);
    CHECK(toClear({{7, 32, 16, 1}}, s.rec).empty());
    CHECK(toClear({}, s.rec).empty());
}

TEST(first_use_drawn_before_it_is_written) {
    for (int slot = 0; slot < 4; ++slot) {
        Scene s;
        s.draw(slot == 0 ? 7 : 3, slot == 1 ? 7 : 0, slot == 2 ? 7 : 0, slot == 3 ? 7 : 0);
        s.write(7, 0, 0, 0, 32, 16);
        s.write(3, 0, 0, 0, 32, 16);
        CHECK(toClear({{7, 32, 16, 1}}, s.rec) == Ids({7}));
    }
    Scene other;  // another texture's draw is no use of it, its texels are not this one's
    other.write(3, 0, 0, 0, 32, 16);
    other.draw(3, 4, 5, 6);
    other.write(7, 0, 0, 0, 32, 16);
    CHECK(toClear({{7, 32, 16, 1}}, other.rec).empty());
}

TEST(first_use_a_part_is_not_the_whole) {
    Scene none;
    none.draw(3);
    CHECK(toClear({{7, 32, 16, 1}}, none.rec) == Ids({7}));  // nothing of it in this record
    const int parts[4][4] = {{1, 0, 32, 16}, {0, 1, 32, 16}, {0, 0, 31, 16}, {0, 0, 32, 15}};
    for (const int* p : parts) {
        Scene s;
        s.write(7, 0, p[0], p[1], p[2], p[3]);
        CHECK(toClear({{7, 32, 16, 1}}, s.rec) == Ids({7}));
        s.write(7, 0, 0, 0, 32, 16);  // whole after it, nothing drawn in between
        CHECK(toClear({{7, 32, 16, 1}}, s.rec).empty());
    }
}

TEST(first_use_every_level) {
    Scene s;
    const Made made{7, 8, 2, 4};  // 8x2, 4x1, 2x1, 1x1
    s.write(7, 0, 0, 0, 8, 2);
    s.write(7, 1, 0, 0, 4, 1);
    s.write(7, 2, 0, 0, 2, 1);
    CHECK(toClear({made}, s.rec) == Ids({7}));
    s.write(7, 9, 0, 0, 1, 1);  // no such level
    CHECK(toClear({made}, s.rec) == Ids({7}));
    s.write(7, 3, 0, 0, 1, 1);
    CHECK(toClear({made}, s.rec).empty());
    s.write(7, 3, 0, 0, 1, 1);
    CHECK(toClear({made}, s.rec).empty());
    Scene tall;  // 2x8, 1x4, 1x2, 1x1
    tall.write(7, 0, 0, 0, 2, 8);
    tall.write(7, 1, 0, 0, 1, 4);
    tall.write(7, 2, 0, 0, 1, 2);
    tall.write(7, 3, 0, 0, 1, 1);
    CHECK(toClear({{7, 2, 8, 4}}, tall.rec).empty());
    Scene half;  // drawn between its levels
    half.write(7, 0, 0, 0, 8, 2);
    half.write(7, 1, 0, 0, 4, 1);
    half.draw(7);
    half.write(7, 2, 0, 0, 2, 1);
    half.write(7, 3, 0, 0, 1, 1);
    CHECK(toClear({made}, half.rec) == Ids({7}));
}

TEST(first_use_many_in_their_order) {
    Scene s;
    s.write(5, 0, 0, 0, 16, 16);
    s.write(9, 0, 0, 0, 8, 8);  // of 16x16
    s.draw(8);
    s.write(8, 0, 0, 0, 16, 16);
    const std::vector<Made> made = {{9, 16, 16, 1}, {5, 16, 16, 1}, {8, 16, 16, 1}, {4, 16, 16, 1}};
    CHECK(toClear(made, s.rec) == Ids({9, 8, 4}));
}
