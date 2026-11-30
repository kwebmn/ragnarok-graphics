// 3.0.24-beta.111 (the owner 30.11: the 3D grass «огромные стебли, не выглядит как трава, толстые очень», way Б of
// uaro.kiev.ua/docs/grass-3d/): the cards' picture - two variants of many thin blades side by side and its mips
#include <cstdint>
#include <vector>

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
    CHECK(low == 0);                    // up among the tips
    CHECK(heads * 100 < covered * 3);  // under 3 % of the blades
}

TEST(grass_card_mips_average_coverage_and_shade_by_coverage) {
    const std::vector<grass_card::Level> levels = grass_card::make();
    const grass_card::Level &a = levels[0], &b = levels[1];
    for (int y = 0; y < b.height; y += 7)
        for (int x = 0; x < b.width; x += 5) {
            int sumA = 0, sumGA = 0;
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    const uint8_t* p = &a.rgba[(size_t(y * 2 + dy) * size_t(a.width) + size_t(x * 2 + dx)) * 4];
                    sumA += p[3];
                    sumGA += p[1] * p[3];
                }
            const uint8_t* q = &b.rgba[(size_t(y) * size_t(b.width) + size_t(x)) * 4];
            CHECK(std::abs(int(q[3]) - (sumA + 2) / 4) <= 1);
            if (sumA > 0) CHECK(std::abs(int(q[1]) - (sumGA + sumA / 2) / sumA) <= 1);
        }
}
