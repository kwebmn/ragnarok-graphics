#include <algorithm>
#include <cmath>
#include <vector>

#include "core/config.hpp"
#include "core/foliage.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(foliage_knows_leaves_from_walls_and_fences) {
    // 0.64: green with holes - leaves; a solid wall, a grey fence with holes, a green solid field - not.
    std::vector<uint32_t> leaves(32 * 32), wall(32 * 32, 0xFF806040u), fence(32 * 32), field(32 * 32, 0xFF308020u);
    for (int i = 0; i < 32 * 32; ++i) {
        const bool hole = (i * 7 % 10) < 4;
        leaves[size_t(i)] = hole ? 0x00000000u : 0xFF2E7A22u;
        fence[size_t(i)] = hole ? 0x00000000u : 0xFF707070u;
    }
    CHECK(foliage::leafy(leaves.data(), 32, 32));
    CHECK(!foliage::leafy(wall.data(), 32, 32));
    CHECK(!foliage::leafy(fence.data(), 32, 32));
    CHECK(!foliage::leafy(field.data(), 32, 32));
    CHECK(!foliage::leafy(leaves.data(), 4, 4));
}

TEST(foliage_a_sprite_cache_page_is_never_leaves) {
    // 2.6.19: "standing in the Pyramids, some leaves are falling" - a page of the game's sprite cache full of green
    // Poporings on transparent cells looked like leaves (their frames' mean colours about 187, 203, 144, a hair on
    // either side of the line) and they shed them. The characters' and monsters' frames are never a tree's.
    std::vector<uint32_t> page(32 * 32);
    for (int i = 0; i < 32 * 32; ++i) page[size_t(i)] = (i * 7 % 10) < 4 ? 0x00000000u : 0xFFBBCB90u;
    CHECK(foliage::leafy(page.data(), 32, 32));
    CHECK(foliage::leafyTexture(page.data(), 32, 32, false));
    CHECK(!foliage::leafyTexture(page.data(), 32, 32, true));
}

TEST(foliage_swings_far_enough_to_be_seen) {
    // 2.7.30 (the tester in Payon's forest: «Листя на вітрі не вижу»): a tree's top swung 1.2 game pixels at 100 % -
    // under a pixel or two of the picture; now 4
    CHECK(foliage::kSwing == 4.0f);
}


// 3.0.11-beta.300 (the players: «в пронтере лавочка вместе с травой движется»): Prontera's wrought bench, painted a
// blue green with its gaps keyed out (pron-bench1.bmp: 28, 78, 44), is no leaves; a yellow green one with the same
// holes (mo-leaves1.bmp: 41, 73, 18) and the bluest real leaves (mo-v-3.bmp: 27, 47, 29) still are
TEST(foliage_a_blue_green_bench_is_no_leaves) {
    const auto with = [](uint32_t colour) {
        std::vector<uint32_t> v(32 * 32);
        for (int i = 0; i < 32 * 32; ++i) v[size_t(i)] = (i * 7 % 10) < 4 ? 0x00000000u : colour;
        return v;
    };
    CHECK(!foliage::leafy(with(0xFF1C4E2Cu).data(), 32, 32));
    CHECK(foliage::leafy(with(0xFF294912u).data(), 32, 32));
    CHECK(foliage::leafy(with(0xFF1B2F1Du).data(), 32, 32));
}

// 3.0.20-beta.48 (the owner's «делай 1-9», 6; the audit's question 4): the swing is a number of the game's pixels,
// sized for the top view - every tree some 350 from its narrow lens. From the eyes' level a tree at 30 and a tree at
// 800 swung as many pixels: the far crowns tossed about. In the 3D view a tree swings as far in the world as in the
// top view, wherever it stands
TEST(foliage_a_tree_swings_as_far_in_the_world_wherever_it_stands) {
    const float swing = foliage::kSwing;
    // the top view's own
    CHECK(std::fabs(foliage::swingAt(swing, foliage::kUsualDepth, foliage::kUsualFov) - swing) < 1e-3f);
    const float wide = foliage::swingAt(swing, 350.0f, 60.0f);  // a wide lens shows the same swing in fewer pixels
    CHECK(std::fabs(wide - swing * 0.228f) < 0.02f);
    CHECK(std::fabs(foliage::swingAt(swing, 175.0f, 60.0f) - 2.0f * wide) < 1e-3f);  // half as far: twice the pixels
    CHECK(std::fabs(foliage::swingAt(swing, 1400.0f, 60.0f) - 0.25f * wide) < 1e-3f);
    CHECK(foliage::swingAt(swing, 800.0f, 60.0f) < foliage::swingAt(swing, 30.0f, 60.0f) * 0.1f);
    // a crown at the eye: no more than kMostSwing times the top view's pixels; a depth of nothing likewise
    CHECK(std::fabs(foliage::swingAt(swing, 5.0f, 60.0f) - swing * foliage::kMostSwing) < 1e-3f);
    CHECK(std::fabs(foliage::swingAt(swing, 0.0f, 60.0f) - swing * foliage::kMostSwing) < 1e-3f);
    CHECK(foliage::swingAt(0.0f, 100.0f, 60.0f) == 0.0f);
}

TEST(config_view3d_dense_crowns_off_by_default_and_live) {
    CHECK(!parseConfig("").effects.denseCrowns);
    CHECK(parseConfig("[view3d]\ndense_crowns = 1\n").effects.denseCrowns);
    const settings::IniSetting* row = settings::findSetting("view3d.dense_crowns");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && row->control == settings::Control::Check);
    CHECK(appliesNow("view3d.dense_crowns"));
}

// 3.0.20-beta.61: the models' dump tells a texture's share of holes with a face of it not found in the picture
TEST(foliage_a_pictures_share_of_holes) {
    std::vector<uint32_t> px(100, 0xFF808080u);
    CHECK_EQ(foliage::holesPercent(px.data(), 10, 10), 0);
    for (int i = 0; i < 77; ++i) px[size_t(i)] = 0x00000000u;
    CHECK_EQ(foliage::holesPercent(px.data(), 10, 10), 77);
    px[99] = 0x7F123456u;  // under a half: a hole too
    CHECK_EQ(foliage::holesPercent(px.data(), 10, 10), 78);
    CHECK_EQ(foliage::holesPercent(nullptr, 10, 10), 0);
}

TEST(config_view3d_crown_volume_off_by_default_and_live) {
    CHECK(!parseConfig("").effects.crownVolume);
    CHECK(parseConfig("[view3d]\ncrown_volume = 1\n").effects.crownVolume);
    const settings::IniSetting* row = settings::findSetting("view3d.crown_volume");
    CHECK(row && row->field == settings::Field(&EffectSettings::crownVolume));
}

// 3.0.24-beta.128 (R-SJR7U5 «трава в воздухе»: plates of leaves over a bush on Payon's ridge against the sky): only a
// crown raised on its trunk gets the stood copies ([view3d] crown_volume) - its leaves' bottom kStoodLeastLift over the
// node's own (the boxes' greatest y, y down); a bush's leaves lie on the ground, stood up they rose over its top
TEST(foliage_only_a_trees_crown_is_stood_up) {
    CHECK(!foliage::crownRaised(0.0f, 0.0f));     // a bush: its leaves down to the ground
    CHECK(!foliage::crownRaised(-3.0f, 0.0f));    // a bush on a little stem
    CHECK(foliage::crownRaised(-15.0f, 0.0f));    // a tree: the crown on 15 of trunk
    CHECK(foliage::crownRaised(-46.0f, -40.0f));  // on a ledge 40 up, its crown 6 over its foot
    CHECK(foliage::kStoodLeastLift >= 4.0f && foliage::kStoodLeastLift <= 10.0f);
}

// 3.0.29-beta.19 (the survey 30.12, 13): the anime world's crowns by their outline - a cherry's (its table's row drawn
// here at two sizes), not a fence's nor a whole picture
TEST(foliage_crowns_by_their_outline) {
    const uint64_t row[4] = {0x05110000194c5340ull, 0x0779a580049ca710ull, 0x009a69a2068bba60ull,
                             0x1954851000000000ull};
    for (const int size : {128, 512}) {
        const int part = size / 8, dots = part / 4;  // each part's first rows filled as far as its digit tells
        std::vector<uint32_t> px(size_t(size) * size_t(size), 0u);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                const int i = y / part * 8 + x / part, digit = int(row[i / 16] >> (60 - i % 16 * 4) & 15u);
                const int at = y % part / dots * 4 + x % part / dots;
                if (at < (digit * 16 + 7) / 15) px[size_t(y) * size_t(size) + size_t(x)] = 0xFFF0C0D8u;
            }
        CHECK(foliage::crownPicture(px.data(), size, size));
        CHECK(!foliage::leafy(px.data(), size, size));
    }
    std::vector<uint32_t> bars(128 * 128), whole(128 * 128, 0xFF806040u);
    for (int i = 0; i < 128 * 128; ++i) bars[size_t(i)] = i % 16 < 4 ? 0xFF404040u : 0u;
    CHECK(!foliage::crownPicture(bars.data(), 128, 128));
    CHECK(!foliage::crownPicture(whole.data(), 128, 128));
    CHECK(!foliage::crownPicture(whole.data(), 16, 16));
}

// 3.0.29-beta.22 (the survey 30.12, 25): one green leaf is no crown, a picture of many small ones is
TEST(foliage_one_big_leaf_is_no_crown) {
    std::vector<uint32_t> one(128 * 128, 0u), many(128 * 128, 0u);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const int dx = x - 64, dy = y - 64;
            if (dx * dx + dy * dy < 50 * 50) one[size_t(y * 128 + x)] = 0xFF60A030u;
            if ((x / 8 + y / 8) % 2) many[size_t(y * 128 + x)] = 0xFF60A030u;
        }
    CHECK(foliage::leafy(one.data(), 128, 128));
    CHECK(foliage::leafy(many.data(), 128, 128));
    CHECK(foliage::outlineOf(one.data(), 128, 128) < 6.0f);
    CHECK(!foliage::animeLeaves(one.data(), 128, 128, true, false));
    CHECK(foliage::animeLeaves(many.data(), 128, 128, true, false));
    CHECK(!foliage::animeLeaves(many.data(), 128, 128, true, true));
    CHECK(foliage::outlineOf(nullptr, 8, 8) == 0.0f);
}
