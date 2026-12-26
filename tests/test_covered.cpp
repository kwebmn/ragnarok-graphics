#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "core/covered.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

struct At {
    float x, y;
};

double under(uint32_t primitive, const std::vector<At>& at, const std::vector<uint16_t>& indices = {},
               uint32_t fvf = d3d7::FVF_TL1, int before = 0) {
    FrameRecord r;
    const size_t stride = FrameRecord::stride(fvf);
    const uint32_t state = r.addState(DrawSetup{});
    const auto add = [&](const std::vector<At>& corners, const std::vector<uint16_t>& order) {
        std::vector<uint8_t> bytes(corners.size() * stride);
        for (size_t k = 0; k < corners.size(); ++k) std::memcpy(bytes.data() + k * stride, &corners[k], sizeof(At));
        DrawCmd d;
        d.state = state;
        d.primitive = primitive;
        d.fvf = fvf;
        r.draw(d, bytes.data(), uint32_t(corners.size()), order.empty() ? nullptr : order.data(),
               uint32_t(order.size()));
    };
    const std::vector<At> other = {{0, 0}, {900, 0}, {0, 900}, {1, 1}};  // others in the record, before it and after
    for (int k = 0; k < before; ++k) add(other, {3, 3, 3, 3});
    add(at, indices);
    add(other, {3, 3, 3, 3});
    return covered::pixels(r, r.draws()[size_t(before)], 100, 50);
}

bool is(double value, double wanted) { return std::fabs(value - wanted) < 1e-3; }

}  // namespace

// 3.0.27-beta.73 (F175)
TEST(covered_triangles_by_their_kind) {
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{10, 10}, {20, 10}, {10, 30}}), 100));
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{10, 30}, {20, 10}, {10, 10}}), 100));  // the other way round
    // two of them, one over the other: each its own
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{10, 10}, {20, 10}, {10, 30}, {10, 10}, {20, 10}, {10, 30}}), 200));
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{10, 10}, {20, 10}, {10, 30}, {0, 0}, {50, 50}}), 100));  // one not whole
    CHECK(is(under(d3d7::PT_TRIANGLESTRIP, {{0, 0}, {10, 0}, {0, 20}, {10, 20}}), 200));
    CHECK(is(under(d3d7::PT_TRIANGLESTRIP, {{0, 0}, {10, 0}, {0, 20}, {10, 20}, {0, 40}}), 300));
    CHECK(is(under(2, {{0, 0}, {10, 0}, {10, 20}}), 0));  // lines
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{0, 0}, {10, 0}}), 0));
}

TEST(covered_by_its_indices_and_its_place_in_the_record) {
    const std::vector<At> quad = {{0, 0}, {10, 0}, {0, 20}, {10, 20}, {90, 40}};
    for (uint32_t fvf : {uint32_t(d3d7::FVF_TL1), uint32_t(d3d7::FVF_TL2)}) {
        CHECK(is(under(d3d7::PT_TRIANGLELIST, quad, {0, 1, 2, 2, 1, 3}, fvf), 200));
        CHECK(is(under(d3d7::PT_TRIANGLELIST, quad, {0, 1, 2, 2, 1, 3}, fvf, 3), 200));
        CHECK(is(under(d3d7::PT_TRIANGLESTRIP, quad, {0, 1, 2, 3}, fvf, 1), 200));
    }
    CHECK(is(under(d3d7::PT_TRIANGLELIST, quad, {0, 1, 7}), 0));  // no such corner of its own
}

TEST(covered_only_the_pictures_own) {
    CHECK(is(under(d3d7::PT_TRIANGLESTRIP, {{-10, -10}, {200, -10}, {-10, 90}, {200, 90}}), 5000));
    CHECK(is(under(d3d7::PT_TRIANGLESTRIP, {{95, 45}, {105, 45}, {95, 55}, {105, 55}}), 25));
    CHECK(is(under(d3d7::PT_TRIANGLESTRIP, {{-5, -5}, {5, -5}, {-5, 5}, {5, 5}}), 25));
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{200, 0}, {300, 0}, {200, 40}}), 0));  // past it
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{-10, 0}, {10, 0}, {10, 20}}), 150));  // a corner cut off
    const float bad = std::nanf("");
    CHECK(is(under(d3d7::PT_TRIANGLELIST, {{0, 0}, {bad, 0}, {0, 20}}), 0));
}
