// 3.0.24-beta.111 (the owner 30.11: the 3D grass «огромные стебли, не выглядит как трава, толстые очень», way Б of
// uaro.kiev.ua/docs/grass-3d/): the cards' picture - two variants of many thin blades side by side and its mips
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

#include "core/grass3d.hpp"
#include "core/grass_card.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

double meanOf(const grass_card::Level& l, int channel, int x0, int y0, int x1, int y1, bool coveredOnly) {
    double s = 0.0;
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const uint8_t* p = &l.rgba[(size_t(y) * size_t(l.width) + size_t(x)) * 4];
            if (coveredOnly && p[3] < 128) continue;
            s += p[channel];
            ++n;
        }
    return n ? s / n : 0.0;
}


// 3.0.27-beta.80 (F194): the heads of a level in the picture - each one's middle, how wide and how tall, its hearts
struct HeadSeen {
    int x0 = 1 << 20, x1 = -1, y0 = 1 << 20, y1 = -1;
    int wide() const { return x1 - x0 + 1; }
    int tall() const { return y1 - y0 + 1; }
};

std::vector<HeadSeen> headsOf(const grass_card::Level& l) {
    const int w = l.width, h = l.height;
    const auto red = [&](int x, int y) { return l.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4]; };
    std::vector<char> done(size_t(w) * size_t(h), 0);
    std::vector<HeadSeen> out;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (red(x, y) < 128 || done[size_t(y) * size_t(w) + size_t(x)]) continue;
            HeadSeen seen;
            std::vector<std::pair<int, int>> todo{{x, y}};
            done[size_t(y) * size_t(w) + size_t(x)] = 1;
            while (!todo.empty()) {
                const auto [px, py] = todo.back();
                todo.pop_back();
                seen.x0 = std::min(seen.x0, px), seen.x1 = std::max(seen.x1, px);
                seen.y0 = std::min(seen.y0, py), seen.y1 = std::max(seen.y1, py);
                const int next[4][2] = {{px - 1, py}, {px + 1, py}, {px, py - 1}, {px, py + 1}};
                for (const auto& n : next) {
                    if (n[0] < 0 || n[1] < 0 || n[0] >= w || n[1] >= h || red(n[0], n[1]) < 128) continue;
                    char& d = done[size_t(n[1]) * size_t(w) + size_t(n[0])];
                    if (d) continue;
                    d = 1;
                    todo.push_back({n[0], n[1]});
                }
            }
            out.push_back(seen);
        }
    return out;
}

}  // namespace

TEST(grass_card_two_variants_and_their_mips) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    CHECK(!levels.empty());
    if (levels.empty()) return;
    CHECK(levels[0].width == grass_card::kWidth && levels[0].height == grass_card::kHeight);
    CHECK(grass_card::kWidth == 2 * grass_card::kHeight);  // two square variants side by side
    CHECK(levels.size() == 10u);                           // 512x256 down to 1x1
    for (size_t k = 1; k < levels.size(); ++k) {
        CHECK(levels[k].width == (levels[k - 1].width > 1 ? levels[k - 1].width / 2 : 1));
        CHECK(levels[k].height == (levels[k - 1].height > 1 ? levels[k - 1].height / 2 : 1));
        CHECK(levels[k].rgba.size() == size_t(levels[k].width) * size_t(levels[k].height) * 4u);
    }
    CHECK(levels.back().width == 1 && levels.back().height == 1);
    // the same picture each time (made at start on every machine)
    CHECK(grass_card::make()[0].rgba == levels[0].rgba);
}

TEST(grass_card_blades_from_the_bottom_dark_to_light_tips) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const grass_card::Level& l = levels[0];
    const int w = l.width, h = l.height;
    // the roots crowd the bottom, the tips thin out to the top
    CHECK(meanOf(l, 3, 0, h - h / 10, w, h, false) > 100.0);
    CHECK(meanOf(l, 3, 0, 0, w, h / 10, false) < 40.0);
    // darker at the roots than at the tips
    CHECK(meanOf(l, 1, 0, h - h / 4, w, h, true) + 40.0 < meanOf(l, 1, 0, h / 10, w, h / 2, true));
    // none by the edges and the two variants' seam: their mips do not run into each other
    for (int y = 0; y < h; ++y)
        for (int x : {0, 5, w / 2 - 6, w / 2 - 1, w / 2, w / 2 + 5, w - 6, w - 1})
            CHECK(l.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4 + 3] == 0);
}

TEST(grass_card_flower_heads_only_at_tips_and_few) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const grass_card::Level& l = levels[0];
    int heads = 0, low = 0, covered = 0;
    for (int y = 0; y < l.height; ++y)
        for (int x = 0; x < l.width; ++x) {
            const uint8_t* p = &l.rgba[(size_t(y) * size_t(l.width) + size_t(x)) * 4];
            if (p[3] >= 128) ++covered;
            if (p[0] < 128) continue;
            ++heads;
            if (y > l.height / 2) ++low;
        }
    CHECK(heads > 0);
    CHECK(low == 0);                   // up among the tips
    CHECK(heads * 100 < covered * 6);  // few: under 6 % of the blades
}

// 3.0.27-beta.80 (F194: since the cards a head was 3 pixels of the picture's 256 - 0.04 of a unit, a centimetre by the
// character - and no flower was seen from the usual camera): two heads a variant of a flower's own size, clear of the
// edges and of each other, at different heights
TEST(grass_card_heads_of_a_flowers_size) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const grass_card::Level& l = levels[0];
    const std::vector<HeadSeen> heads = headsOf(l);
    CHECK_EQ(int(heads.size()), 2 * grass_card::kHeads);
    // a card between its least and its widest: 256 pixels to so many units (the character is 7 of them tall)
    const float units = (grass3d::kCardWide + 0.5f * grass3d::kCardWideRange) / float(grass_card::kHeight);
    int left = 0;
    for (const HeadSeen& h : heads) {
        const float wide = float(h.wide()) * units;
        CHECK(wide > 0.13f && wide < 0.26f);
        CHECK(h.tall() < h.wide());  // seen a little from above
        const int side = h.x0 % grass_card::kHeight, end = h.x1 % grass_card::kHeight;
        CHECK(side >= 12 && end <= grass_card::kHeight - 13 && side < end);  // the seam's and the edges' margin
        CHECK(h.y0 >= 1);                                                    // whole
        left += h.x1 < grass_card::kHeight;
    }
    CHECK_EQ(left, grass_card::kHeads);
    if (int(heads.size()) != 2 * grass_card::kHeads) return;
    for (size_t a = 0; a < heads.size(); ++a)
        for (size_t b = a + 1; b < heads.size(); ++b)
            if ((heads[a].x0 < grass_card::kHeight) == (heads[b].x0 < grass_card::kHeight))
                CHECK(std::abs(heads[a].y0 - heads[b].y0) >= 12);  // no row of dots over the field
}

// A layer of their own: a card that bears no flowers shows its blades alone - no pale round leaves in their places
TEST(grass_card_the_blades_know_nothing_of_the_heads) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const grass_card::Level& l = levels[0];
    int heads = 0, bare = 0;
    for (size_t i = 0; i < l.rgba.size(); i += 4) {
        if (l.rgba[i] < 200) continue;
        ++heads;
        if (l.rgba[i + 3] < 32) ++bare;
    }
    CHECK(heads > 0 && bare * 2 > heads);  // most of a head lies where no blade is
}

// The heart in a head's middle: a part of the head, and a small one
TEST(grass_card_hearts_in_the_heads_middles) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const grass_card::Level& l = levels[0];
    int64_t petals = 0, hearts = 0;
    for (size_t i = 0; i < l.rgba.size(); i += 4) {
        CHECK(l.rgba[i + 2] <= l.rgba[i]);
        petals += l.rgba[i], hearts += l.rgba[i + 2];
    }
    CHECK(hearts * 20 > petals && hearts * 3 < petals);
    for (const HeadSeen& h : headsOf(l)) {
        const size_t middle = size_t((h.y0 + h.y1) / 2) * size_t(l.width) + size_t((h.x0 + h.x1) / 2);
        CHECK(l.rgba[middle * 4 + 2] > 200);
    }
}

// From the usual 3D camera a card is some 30-60 pixels wide, further off half that: the picture's smaller copies. A
// head is still a flower there, and further on it melts into the grass - it never goes at a threshold
TEST(grass_card_heads_are_seen_in_the_smaller_copies) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const auto most = [&](size_t level) {
        const grass_card::Level& l = levels[level];
        std::vector<int> out;
        for (const HeadSeen& h : headsOf(levels[0])) {
            int best = 0;
            for (int y = h.y0 >> level; y <= h.y1 >> level; ++y)
                for (int x = h.x0 >> level; x <= h.x1 >> level; ++x)
                    best = std::max(best, int(l.rgba[(size_t(y) * size_t(l.width) + size_t(x)) * 4]));
            out.push_back(best);
        }
        return out;
    };
    CHECK(!most(0).empty());
    for (const int r : most(2)) CHECK(r > 230);  // a card 64 pixels wide
    for (const int r : most(3)) CHECK(r > 180);  // 32
    for (const int r : most(4)) CHECK(r > 70);   // 16
}

TEST(grass_card_mips_average_coverage_and_shade_by_coverage) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const grass_card::Level &a = levels[0], &b = levels[1];
    for (int y = 0; y < b.height; ++y)
        for (int x = 0; x < b.width; ++x) {
            int sumA = 0, sumGA = 0, sumR = 0, sumB = 0;  // 3.0.27-beta.80: the heads and their hearts by themselves
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    const uint8_t* p = &a.rgba[(size_t(y * 2 + dy) * size_t(a.width) + size_t(x * 2 + dx)) * 4];
                    sumR += p[0];
                    sumB += p[2];
                    sumA += p[3];
                    sumGA += p[1] * p[3];
                }
            const uint8_t* q = &b.rgba[(size_t(y) * size_t(b.width) + size_t(x)) * 4];
            CHECK(std::abs(int(q[3]) - (sumA + 2) / 4) <= 1);
            CHECK(std::abs(int(q[0]) - (sumR + 2) / 4) <= 1 && std::abs(int(q[2]) - (sumB + 2) / 4) <= 1);
            if (sumA > 0) CHECK(std::abs(int(q[1]) - (sumGA + sumA / 2) / sumA) <= 1);
        }
}
