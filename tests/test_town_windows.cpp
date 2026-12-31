#include "core/town_windows.hpp"

#include <algorithm>

#include "test.hpp"

using namespace uagfx;

// 3.0.29-beta.36-.39: the towns' windows marked on the game's textures
TEST(town_windows_table_reads_whole) {
    CHECK_EQ(townwin::count(), 4276);
    int with = 0, panes = 0;
    for (int i = 0; i < townwin::count(); ++i) {
        with += townwin::burning(i) > 0;
        panes += townwin::burning(i);
    }
    CHECK_EQ(with, 747);
    CHECK(panes > 900 && panes < 1700);  // about two of three
    CHECK_EQ(townwin::find(1, 256, 256), townwin::kUnknown);
    CHECK_EQ(townwin::burning(townwin::kUnknown), 0);
    CHECK(townwin::sized(256, 256) && !townwin::sized(17, 256));
}

TEST(town_windows_picture_has_glass_light_and_every_level) {
    int pictures = 0, near = 0;
    for (int i = 0; i < townwin::count(); ++i) {
        townwin::Picture p;
        CHECK_EQ(townwin::picture(i, p), townwin::burning(i) > 0);
        if (p.levels.empty()) continue;
        size_t glass = 0, beside = 0, dark = 0;
        for (const uint32_t c : p.levels[0]) {
            CHECK((c >> 16 & 0xFF) == 0 || (c >> 16 & 0xFF) == 0xFF);
            glass += (c >> 16 & 0xFF) != 0;
            beside += !(c >> 16 & 0xFF) && (c >> 8 & 0xFF) > 8;
            dark += (c & 0xFFFF00) == 0;
        }
        CHECK(glass > 20 && glass < p.levels[0].size() / 3);
        CHECK(beside > glass / 2);
        ++pictures;
        near += dark == 0;  // small ones: the light reaches every texel
        CHECK_EQ(p.levels.back().size(), size_t(1));
        for (size_t l = 0; l < p.levels.size(); ++l)
            CHECK_EQ(p.levels[l].size(), size_t(std::max(p.width >> l, 1)) * size_t(std::max(p.height >> l, 1)));
    }
    CHECK(near < pictures / 20);  // a wall's far parts as they are
}

TEST(town_windows_lit_by_the_night) {
    CHECK(townwin::lit(0, 60, false, 0.0f) == 0.0f && townwin::lit(24, 60, false, 1.0f) == 0.0f);
    CHECK(townwin::lit(100, 100, false, 0.0f) == 1.0f);
    CHECK(townwin::lit(60, 60, false, 0.0f) == 1.0f);  // the usual night: whole
    CHECK(townwin::lit(40, 40, false, 0.0f) == 1.0f && townwin::lit(0, 0, false, 0.0f) == 0.0f);
    CHECK(townwin::lit(200, 60, false, 0.0f) == 1.0f);  // the deep one
    CHECK(townwin::lit(30, 60, true, 0.5f) > 0.4f);  // winter's dusk
}

TEST(town_windows_of_an_upload_unknown) {
    UploadCmd u;
    u.rect = Rect{0, 0, 256, 256};
    const std::vector<uint32_t> px(256 * 256, 0xFF808080u);
    CHECK_EQ(townwin::ofUpload(u, px.data(), 256, 256), townwin::kUnknown);
    CHECK_EQ(townwin::ofUpload(u, nullptr, 256, 256), townwin::kUnknown);
}
