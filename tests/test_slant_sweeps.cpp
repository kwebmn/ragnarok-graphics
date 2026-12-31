// core/slant_sweeps: a grid's places taken slant line by slant line come to the numbers of row by row
#include <cstring>
#include <random>
#include <vector>

#include "core/slant_sweeps.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

struct Field {
    int w = 0, h = 0;
    std::vector<float> v, kept;
    std::vector<uint32_t> near;
    size_t at(int x, int y) const { return size_t(y) * size_t(w) + size_t(x); }
};

Field fieldOf(int w, int h) {
    std::mt19937 r(uint32_t(w * 100 + h));
    std::uniform_real_distribution<float> height(-80.0f, 60.0f);
    Field f;
    f.w = w, f.h = h;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            f.v.push_back(height(r)), f.kept.push_back(r() % 3 ? 0.0f : height(r) * 0.01f);
            uint32_t near = 0;  // those beside it on the grid, one now and then left out
            if (x > 0 && r() % 8) near |= slant::kWest;
            if (x + 1 < w && r() % 8) near |= slant::kEast;
            if (y > 0 && r() % 8) near |= slant::kNorth;
            if (y + 1 < h && r() % 8) near |= slant::kSouth;
            f.near.push_back(r() % 4 ? near : 0u);  // a quarter of them stays
        }
    return f;
}

// the plain way: row by row, and back again
std::vector<float> plainOf(const Field& f, int toAndFro, float over) {
    std::vector<float> v = f.v;
    const auto take = [&](int x, int y) {
        const size_t at = f.at(x, y);
        const uint32_t near = f.near[at];
        if (!near) return;
        float sum = f.kept[at];
        int many = 0;
        if (near & slant::kWest) sum += v[at - 1], ++many;
        if (near & slant::kEast) sum += v[at + 1], ++many;
        if (near & slant::kNorth) sum += v[at - size_t(f.w)], ++many;
        if (near & slant::kSouth) sum += v[at + size_t(f.w)], ++many;
        if (over > 0.0f) v[at] += over * (sum / float(many) - v[at]);
        else v[at] = sum / float(many);
    };
    for (int k = 0; k < toAndFro; ++k) {
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x) take(x, y);
        for (int y = f.h - 1; y >= 0; --y)
            for (int x = f.w - 1; x >= 0; --x) take(x, y);
    }
    return v;
}

bool same(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

}  // namespace

TEST(slant_sweeps_come_to_the_numbers_of_row_by_row) {
    for (const auto& [w, h] : {std::pair<int, int>{37, 23}, {23, 37}, {1, 9}, {9, 1}, {1, 1}, {2, 2}, {64, 64}})
        for (const float over : {0.0f, 1.7f, 1.9f}) {
            const Field f = fieldOf(w, h);
            const std::vector<float> plain = plainOf(f, 7, over);
            slant::Sweeps sweeps(w, h);
            for (int y = h - 1; y >= 0; --y)  // told in any order
                for (int x = 0; x < w; ++x) sweeps.take(x, y, f.near[f.at(x, y)], f.kept[f.at(x, y)]);
            std::vector<float> v = f.v;
            if (over > 0.0f) sweeps.pastMeans(v, 7, over);
            else sweeps.toMeans(v, 7);
            CHECK(same(plain, v));
            CHECK(w * h < 10 || !same(v, f.v));
        }
}

TEST(slant_sweeps_of_no_places) {
    slant::Sweeps none(0, 0);
    std::vector<float> v;
    none.toMeans(v, 3);
    slant::Sweeps stays(3, 2);
    stays.take(1, 1, 0);
    v = {1, 2, 3, 4, 5, 6};
    stays.pastMeans(v, 3, 1.9f);
    CHECK(v == (std::vector<float>{1, 2, 3, 4, 5, 6}));
}
