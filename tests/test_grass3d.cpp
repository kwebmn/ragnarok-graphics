// 3.0.19-beta.33 (the owner: «кстати, я так траву в 3д и не увидел»; the 3D view's concept: «объёмная трава с
// цветами»): the 3D view's grass as blades in the world round the eye - their grid, and its switch [view3d] grass
#include "core/config.hpp"
#include "core/grass3d.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(grass3d_grid_round_the_eye) {
    const grass3d::Grid g = grass3d::gridFor(false);
    CHECK(g.side == grass3d::kSide && g.step > 0.0f);
    CHECK(g.clumps() == uint32_t(g.side) * uint32_t(g.side) * uint32_t(g.rings));  // 3.0.20-beta.25: each ring's
    CHECK(g.reachOf(0) > 40.0f && g.reachOf(0) < 80.0f);   // the first ring about the eye
    // 3.0.24-beta.111 (the owner: «огромные стебли, не выглядит как трава, толстые очень» - way Б): a clump of three
    // crossed cards in the first ring, two further off, six vertices a card; a clump about each 0.9 units; under a
    // million vertices a frame (the blades' some 5.5 million)
    CHECK(grass3d::kCardsNear == 3u && grass3d::kCardsFar == 2u && grass3d::kCardVertices == 6u);
    CHECK(g.tuftVertices(0) == 18u && g.tuftVertices(1) == 12u && g.tuftVertices(2) == 12u);
    CHECK(g.vertices() == g.roots() * (18u + 12u * 2u));
    CHECK(g.vertices() < 1000000u && g.step >= 0.8f && g.step <= 1.0f);
    const grass3d::Grid thin = grass3d::gridFor(true);  // a weak card's, keep_fps's: fewer, a little further apart
    CHECK(thin.clumps() * 2u <= g.clumps() && thin.step > g.step);
    CHECK(thin.reach() > 30.0f);
}

TEST(config_view3d_grass_on_by_default_and_live) {
    CHECK(parseConfig("").effects.grass3d);
    CHECK(!parseConfig("[view3d]\ngrass = 0\n").effects.grass3d);
    const settings::IniSetting* row = settings::findSetting("view3d.grass");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && row->control == settings::Control::Check);
    CHECK(appliesNow("view3d.grass"));
    CHECK(!(parseConfig("").effects == parseConfig("[view3d]\ngrass = 0\n").effects));
}

// 3.0.20-beta.25 (R-6YX3UF «трава в 3д режимі трошки далі не видна»: none past some 55 units): rings of roots round
// the eye, each twice as far out, its roots twice as far apart. 3.0.20-beta.27 (R-TBD86F «когда идешь трава двигается
// не естественно»: beta.25's rings had roots of their own and blades twice and four times as wide - a ring's edge went
// along with the eye, and the grass at a place changed its blades as it crossed): a ring takes the half units' cells
// of its own step's corners alone - its roots the nearer rings' roots in the same spots, a level each (the shader's
// bladeLevel); the finer ones grow in round them as the eye nears (bladePresence), a blade's width and height going
// with the distance
TEST(grass3d_rings_reach_further_each_twice_as_sparse) {
    const grass3d::Grid g = grass3d::gridFor(false);
    CHECK(g.rings == grass3d::kRings && g.rings == 3);
    CHECK(g.roots() == uint32_t(g.side) * uint32_t(g.side) && g.clumps() == g.roots() * 3u);  // its rings' roots
    CHECK(g.stepOf(1) == 2.0f * g.step && g.reachOf(1) == 2.0f * g.reachOf(0));
    CHECK(g.reach() == g.reachOf(2) && g.reach() > 200.0f && g.fullTo() * 2.0f == g.reachOf(0));
    const grass3d::Grid thin = grass3d::gridFor(true);  // a weak card's: two rings of fewer roots
    CHECK(thin.rings == 2 && thin.clumps() * 2u < g.clumps() && thin.reach() > 80.0f);
}
